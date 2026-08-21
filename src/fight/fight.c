#include "fight/fight.h"

#include "arena/arena_collision.h"
#include "arena/arena_def.h"
#include "audio/audio.h"
#include "facet/facet.h"
#include "fight/combat.h"
#include "fight/aim.h"
#include "fight/input.h"
#include "render/present.h"
#include "rival/rival.h"
#include "trial/trial.h"
#include "weapons/weapons.h"

#include "raymath.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* --- Movement / dash tuning ---------------------------------------------- */
static const float MD_FIGHTER_RADIUS = 0.6f;
static const float MD_FIGHTER_HP = 100.0f;
static const float MD_MAX_SPEED = 8.0f;
/* Inertia: was accel 48 / friction 28 (near-instant). Lower = weightier coast.
 * Twin-stick aim stays independent of velocity, so momentum plays well.
 * Rim/bridges get extra friction below so Spire doesn't become an ice rink. */
static const float MD_ACCEL = 30.0f;
static const float MD_FRICTION = 16.0f;
static const float MD_FRICTION_RIM = 28.0f;      /* bite harder near lethal lip */
static const float MD_FRICTION_OVERSPEED = 42.0f; /* dump post-dash carry fast */
static const float MD_RIM_FRICTION_BAND = 3.2f;
static const float MD_DASH_SPEED = 22.0f;
static const float MD_DASH_DURATION = 0.2f;
static const float MD_DASH_COOLDOWN = 0.7f;
static const float MD_MOVE_EPS = 0.01f;
static const float MD_FACING_TURN_RATE = 14.0f;
/* Slight shuffle during startup/active/recovery — not full twin-stick strafe. */
static const float MD_ATTACK_CRAWL_MOVE_MUL = 0.28f;
static const float MD_BOW_CHARGE_MOVE_MUL = 0.35f;

/* Rival AI ranges */
static const float MD_AI_LIGHT_RANGE = 2.0f;
static const float MD_AI_HEAVY_RANGE = 3.2f;
static const float MD_AI_BLOCK_RANGE = 2.6f;
static const float MD_AI_BOW_IDEAL_MIN = 5.0f;
static const float MD_AI_BOW_IDEAL_MAX = 8.0f;
static const float MD_AI_SHIELD_BASH_RANGE = 2.0f;

/* Mind Games (P14) — feints, parries, daily-mod feel shifts. */
static const float MD_FEINT_COOLDOWN = 1.2f;
static const float MD_FEINT_DISTANCE = 0.6f;
static const float MD_FEINT_TIME = 0.12f;
static const float MD_FEINT_WINDUP_FRAC = 0.55f; /* heavy past 55% of windup */
static const float MD_FEINT_VFX_STRENGTH = 0.35f; /* faint slash — the tell */
static const float MD_PARRY_WINDOW_FRAC = 0.40f;  /* first 40% of startup */
static const float MD_PARRY_STAGGER = 0.5f;
static const float MD_PARRY_METER = 40.0f;
static const float MD_PARRY_REACH_SLACK = 0.4f;
static const float MD_DAILY_LOWGRAV_DASH_MUL = 1.35f;
static const float MD_DAILY_LOWGRAV_GLIDE = 0.5f; /* s of slick footing */
static const float MD_DAILY_LOWGRAV_FRICTION_MUL = 0.8f;

static float md_approach_angle(float current, float target, float max_delta)
{
    float diff = target - current;
    while (diff > PI) {
        diff -= 2.0f * PI;
    }
    while (diff < -PI) {
        diff += 2.0f * PI;
    }
    if (diff > max_delta) {
        diff = max_delta;
    } else if (diff < -max_delta) {
        diff = -max_delta;
    }
    return current + diff;
}

static bool md_fighter_attacking(const MdFighter *f)
{
    return f->attack.phase != MD_PHASE_NONE && f->attack.phase != MD_PHASE_CHARGE;
}

static bool md_fighter_stun_locked(const MdFighter *f)
{
    return f->hit_stun > 0.0f || f->block_stun > 0.0f;
}

/* No new attacks / dash / block — hitstun or mid-swing commit. */
static bool md_fighter_action_locked(const MdFighter *f)
{
    if (md_fighter_stun_locked(f)) {
        return true;
    }
    return md_fighter_attacking(f);
}

/* P14 Mind Games — transient per-fighter state kept file-local so the frozen
 * types.h contract stays untouched (one live MdFightState per process). */
typedef struct MdMindState {
    float glide_left; /* feint nudge distance remaining */
    float glide_dx;
    float glide_dz;
    float lowg_left; /* low-grav day: slick footing window after a dash */
    bool parried;    /* this fighter's current startup was already parried */
} MdMindState;

static MdMindState s_mind[MD_MAX_FIGHTERS];

static void md_mind_reset(void)
{
    memset(s_mind, 0, sizeof(s_mind));
}

static void md_fight_push_slash_vfx(MdFightState *fight, const MdFighter *f, float strength);

static void md_mind_start_feint(MdFightState *fight, MdFighter *f)
{
    /* Faint slash first — it borrows the heavy's reach before the cancel. */
    md_fight_push_slash_vfx(fight, f, MD_FEINT_VFX_STRENGTH);
    memset(&f->attack, 0, sizeof(f->attack)); /* heavy cancelled, no hitbox */
    MdMindState *mind = &s_mind[(int)f->id];
    mind->glide_left = MD_FEINT_DISTANCE;
    mind->glide_dx = cosf(f->facing_yaw);
    mind->glide_dz = sinf(f->facing_yaw);
    fight->feint_cd = MD_FEINT_COOLDOWN;
}

/* Light tap while the other fighter is still winding up: turn their swing
 * into a stumble. Returns true when the tap became a parry. */
static bool md_mind_try_parry(MdFightState *fight, MdFighter *f)
{
    if (fight == NULL || fight->feint_cd > 0.0f) {
        return false;
    }
    MdFighter *attacker = &fight->fighters[1 - (int)f->id];
    if (!md_combat_startup_in_first(attacker, MD_PARRY_WINDOW_FRAC) ||
        s_mind[(int)attacker->id].parried) {
        return false;
    }
    float dx = attacker->position.x - f->position.x;
    float dz = attacker->position.z - f->position.z;
    if (sqrtf(dx * dx + dz * dz) > attacker->attack.reach + MD_PARRY_REACH_SLACK) {
        return false;
    }

    s_mind[(int)attacker->id].parried = true;
    attacker->hit_stun = MD_PARRY_STAGGER; /* stagger: hit-stun path, no knockback */
    memset(&attacker->attack, 0, sizeof(attacker->attack));
    md_combat_add_meter(f, md_combat_meter_gain(fight, MD_PARRY_METER));

    Vector3 mid = {(f->position.x + attacker->position.x) * 0.5f,
                   f->position.y + 1.0f,
                   (f->position.z + attacker->position.z) * 0.5f};
    Vector3 dir = {cosf(f->facing_yaw), 0.0f, sinf(f->facing_yaw)};
    md_combat_push_vfx(fight, MD_VFX_PARRY, mid, dir, 1.35f, f->ember_team);
    /* Same metal ring a clash makes. */
    md_audio_play_hit(true, true, f->ember_team);
    md_input_rumble(fight->rumble_enabled, 0.25f, 0.55f, 0.12f);
    return true;
}

static void md_fighter_reset(MdFighter *f, MdFighterId id, Vector3 position, float facing_yaw,
                             bool ember_team, float hp_max)
{
    memset(f, 0, sizeof(*f));
    f->id = id;
    f->position = position;
    f->velocity = (Vector3){0.0f, 0.0f, 0.0f};
    f->facing_yaw = facing_yaw;
    f->radius = MD_FIGHTER_RADIUS;

    if (hp_max < 1.0f) {
        hp_max = MD_FIGHTER_HP;
    }
    f->hp = hp_max;
    f->hp_max = hp_max;
    f->move_speed_mul = 1.0f;
    f->dash_speed_mul = 1.0f;
    f->block_strength = 1.0f;
    f->finisher_meter = 0.0f;
    f->dash_cooldown = 0.0f;
    f->dash_timer = 0.0f;
    f->hit_stun = 0.0f;
    f->block_stun = 0.0f;
    f->blocking = false;
    f->on_arena = true;
    f->ember_team = ember_team;
    memset(&f->attack, 0, sizeof(f->attack));
}

void md_fight_reset_round(MdFightState *fight)
{
    int player_wins = fight->player_wins;
    int rival_wins = fight->rival_wins;
    bool match_over = fight->match_over;
    int match_winner = fight->match_winner;
    MdWeaponId selected = fight->selected_weapon;
    MdWeaponId rival_w = fight->rival_weapon;
    bool asymmetric = fight->asymmetric_weapons;
    bool frozen = fight->frozen_rival;
    bool practice = fight->practice_mode;
    bool practice_inf = fight->practice_infinite_hp;
    bool tutorial = fight->tutorial_active;
    int tut_step = fight->tutorial_step;
    float tut_tip = fight->tutorial_tip_timer;
    bool facet_duel = fight->facet_duel;
    int facet_slot = fight->facet_slot;
    int facet_arch = fight->facet_arch;
    bool fusion_active = fight->fusion_active;
    int fusion_len = fight->fusion_len;
    int fusion_index = fight->fusion_index;
    int fusion_queue[MD_FACET_MAX];
    memcpy(fusion_queue, fight->fusion_queue, sizeof(fusion_queue));
    MdMatchHabits habits = fight->habits;
    bool trial_active = fight->trial_active;
    int trial_id = fight->trial_id;
    bool rift_run_active = fight->rift_run_active;
    bool ghost_rematch = fight->ghost_rematch;
    bool rr_no_block = fight->rr_no_block;
    bool rr_no_dash = fight->rr_no_dash;
    bool rr_heavy_only = fight->rr_heavy_only;
    bool rr_light_only = fight->rr_light_only;
    bool rr_shared_hp = fight->rr_shared_hp;
    bool rr_sudden = fight->rr_sudden;
    bool rr_lip_law = fight->rr_lip_law;
    bool rr_sudden_armed = fight->rr_sudden_armed;
    bool rr_weapon_swapped = fight->rr_weapon_swapped;
    bool rr_swap_armed = fight->rr_swap_armed;
    float rr_shared_hp_val = fight->rr_shared_hp_val;
    float rr_shared_hp_max = fight->rr_shared_hp_max;
    float rr_dash_cd_mul = fight->rr_dash_cd_mul;
    float rr_arena_radius_mul = fight->rr_arena_radius_mul;
    float rr_meter_start = fight->rr_meter_start;
    float rr_hp_start_frac = fight->rr_hp_start_frac;
    int practice_drill = fight->practice_drill;
    int rounds_to_win = fight->rounds_to_win > 0 ? fight->rounds_to_win : MD_ROUNDS_TO_WIN_DEFAULT;
    float hp_max = fight->hp_max_setting > 1.0f ? fight->hp_max_setting : MD_FIGHTER_HP;
    float time_limit = fight->round_time_limit;
    int arena_id = fight->arena_id;

    const MdArenaDef *arena = md_arena_get(md_arena_clamp_id(arena_id));
    Vector3 spawn_p = md_arena_spawn(arena, MD_FIGHTER_PLAYER);
    Vector3 spawn_r = md_arena_spawn(arena, MD_FIGHTER_RIVAL);
    float face_p = md_arena_spawn_facing(arena, MD_FIGHTER_PLAYER);
    float face_r = md_arena_spawn_facing(arena, MD_FIGHTER_RIVAL);

    /* Mirrored-spawn day: both fighters start from the other's corner. */
    if (fight->daily_mod == 5) {
        Vector3 swap_p = spawn_p;
        spawn_p = spawn_r;
        spawn_r = swap_p;
        float swap_f = face_p;
        face_p = face_r;
        face_r = swap_f;
    }

    md_fighter_reset(&fight->fighters[MD_FIGHTER_PLAYER], MD_FIGHTER_PLAYER, spawn_p, face_p, true,
                     hp_max);
    md_fighter_reset(&fight->fighters[MD_FIGHTER_RIVAL], MD_FIGHTER_RIVAL, spawn_r, face_r, false,
                     hp_max);

    fight->selected_weapon = selected;
    fight->asymmetric_weapons = asymmetric;
    fight->frozen_rival = frozen;
    fight->practice_mode = practice;
    fight->practice_infinite_hp = practice_inf;
    fight->tutorial_active = tutorial;
    fight->tutorial_step = tut_step;
    fight->tutorial_tip_timer = tut_tip;
    fight->facet_duel = facet_duel;
    fight->facet_slot = facet_slot;
    fight->facet_arch = facet_arch;
    fight->fusion_active = fusion_active;
    fight->fusion_len = fusion_len;
    fight->fusion_index = fusion_index;
    memcpy(fight->fusion_queue, fusion_queue, sizeof(fight->fusion_queue));
    fight->habits = habits;
    fight->trial_active = trial_active;
    fight->trial_id = trial_id;
    fight->rift_run_active = rift_run_active;
    fight->ghost_rematch = ghost_rematch;
    fight->rr_no_block = rr_no_block;
    fight->rr_no_dash = rr_no_dash;
    fight->rr_heavy_only = rr_heavy_only;
    fight->rr_light_only = rr_light_only;
    fight->rr_shared_hp = rr_shared_hp;
    fight->rr_sudden = rr_sudden;
    fight->rr_lip_law = rr_lip_law;
    fight->rr_sudden_armed = false;
    fight->rr_weapon_swapped = rr_weapon_swapped;
    fight->rr_swap_armed = rr_swap_armed && !rr_weapon_swapped;
    fight->rr_shared_hp_val = rr_shared_hp_val;
    fight->rr_shared_hp_max = rr_shared_hp_max;
    fight->rr_lip_timer = 0.0f;
    fight->rr_rival_lip_timer = 0.0f;
    fight->rr_sudden_elapsed = 0.0f;
    fight->rr_dash_cd_mul = rr_dash_cd_mul > 0.05f ? rr_dash_cd_mul : 1.0f;
    fight->rr_arena_radius_mul = rr_arena_radius_mul > 0.05f ? rr_arena_radius_mul : 1.0f;
    fight->rr_meter_start = rr_meter_start;
    fight->rr_hp_start_frac = rr_hp_start_frac > 0.05f ? rr_hp_start_frac : 1.0f;
    (void)rr_sudden_armed;
    fight->practice_drill = practice_drill;
    fight->rounds_to_win = rounds_to_win;
    fight->hp_max_setting = hp_max;
    fight->round_time_limit = time_limit;
    fight->round_time_left = time_limit;
    fight->arena_id = (int)md_arena_clamp_id(arena_id);
    if (!asymmetric || rival_w < 0 || rival_w >= MD_WEAPON_COUNT) {
        rival_w = selected;
    }
    fight->rival_weapon = rival_w;
    md_weapon_apply_to_fighter(&fight->fighters[MD_FIGHTER_PLAYER], selected);
    md_weapon_apply_to_fighter(&fight->fighters[MD_FIGHTER_RIVAL], rival_w);

    fight->arena_radius = (arena != NULL) ? arena->outer_radius : MD_ARENA_RADIUS;
    if (fight->rr_arena_radius_mul > 0.05f && fight->rr_arena_radius_mul < 0.999f) {
        fight->arena_radius *= fight->rr_arena_radius_mul;
    }
    fight->round_over = false;
    fight->ring_out_fighter = -1;
    fight->ko_fighter = -1;
    fight->round_winner = -1;
    fight->hitstop_timer = 0.0f;
    fight->camera_shake = 0.0f;
    fight->round_end_timer = 0.0f;
    fight->vfx_count = 0;
    memset(fight->vfx, 0, sizeof(fight->vfx));
    memset(fight->projectiles, 0, sizeof(fight->projectiles));

    md_mind_reset();
    fight->feint_cd = 0.0f;

    fight->player_wins = player_wins;
    fight->rival_wins = rival_wins;
    fight->match_over = match_over;
    fight->match_winner = match_winner;
    fight->rival_awakening = md_rival_awakening();

    if (fight->rr_shared_hp) {
        float shared_max = fight->rr_shared_hp_max > 1.0f ? fight->rr_shared_hp_max : hp_max;
        float frac = fight->rr_hp_start_frac > 0.05f ? fight->rr_hp_start_frac : 1.0f;
        fight->rr_shared_hp_max = shared_max;
        fight->rr_shared_hp_val = shared_max * frac;
        fight->fighters[MD_FIGHTER_PLAYER].hp = fight->rr_shared_hp_val;
        fight->fighters[MD_FIGHTER_RIVAL].hp = fight->rr_shared_hp_val;
        fight->fighters[MD_FIGHTER_PLAYER].hp_max = shared_max;
        fight->fighters[MD_FIGHTER_RIVAL].hp_max = shared_max;
    } else if (fight->rr_hp_start_frac > 0.05f && fight->rr_hp_start_frac < 0.999f) {
        float start = hp_max * fight->rr_hp_start_frac;
        fight->fighters[MD_FIGHTER_PLAYER].hp = start;
        fight->fighters[MD_FIGHTER_RIVAL].hp = start;
    }
    if (fight->rr_meter_start > 0.0f) {
        fight->fighters[MD_FIGHTER_PLAYER].finisher_meter = fight->rr_meter_start;
    }

    if (!match_over) {
        md_present_begin_staredown(fight);
    } else {
        md_present_reset(&fight->present);
    }
}

void md_fight_reset_match(MdFightState *fight)
{
    fight->player_wins = 0;
    fight->rival_wins = 0;
    fight->match_over = false;
    fight->match_winner = -1;
    md_habits_reset(&fight->habits);
    md_fight_reset_round(fight);
}

void md_fight_init(MdFightState *fight)
{
    memset(fight, 0, sizeof(*fight));
    fight->selected_weapon = MD_WEAPON_EMBER_BLADES;
    fight->rival_weapon = MD_WEAPON_EMBER_BLADES;
    fight->rounds_to_win = MD_ROUNDS_TO_WIN_DEFAULT;
    fight->hp_max_setting = MD_FIGHTER_HP;
    fight->shake_scale = 1.0f;
    fight->rumble_enabled = false;
    fight->reduce_flash = false;
    md_fight_reset_match(fight);
}

MdIntent md_intent_idle(void)
{
    MdIntent intent;
    memset(&intent, 0, sizeof(intent));
    return intent;
}

void md_fight_apply_intent(MdFightState *fight, MdFighter *f, const MdIntent *intent, float dt)
{
    MdIntent local = *intent;
    if (fight != NULL) {
        if (fight->rr_no_block) {
            local.block = false;
        }
        if (fight->rr_no_dash) {
            local.dash = false;
        }
        if (fight->rr_heavy_only) {
            local.light = false;
        }
        if (fight->rr_light_only) {
            local.heavy = false;
            local.heavy_held = false;
            local.finisher = false;
        }
    }
    intent = &local;

    Vector2 move = intent->move;
    float move_len = Vector2Length(move);
    if (move_len > 1.0f) {
        move = Vector2Scale(move, 1.0f / move_len);
        move_len = 1.0f;
    }

    bool locked = md_fighter_action_locked(f);
    bool charging = (f->attack.phase == MD_PHASE_CHARGE);
    MdAttackPhase phase_before = f->attack.phase;

    /* Attacks first — a tap must not be eaten by held block. */
    bool fight_live = (fight != NULL);
    bool feinted = false;
    if (fight_live && !md_fighter_stun_locked(f) && intent->light &&
        fight->feint_cd <= 0.0f &&
        md_combat_heavy_charging_past(f, MD_FEINT_WINDUP_FRAC)) {
        /* Mind Games: cancel a committed heavy into a feint — all bluff, no bite. */
        md_mind_start_feint(fight, f);
        feinted = true;
    }
    if (feinted) {
        if (f->id == MD_FIGHTER_PLAYER) {
            md_input_consume_combat_edge(MD_ATK_LIGHT);
        }
    } else if (!locked && !charging) {
        if (intent->finisher) {
            f->blocking = false;
            md_combat_try_start_attack(fight, f, MD_ATK_FINISHER);
        } else if (intent->light) {
            f->blocking = false;
            if (!md_mind_try_parry(fight, f)) {
                md_combat_try_start_attack(fight, f, MD_ATK_LIGHT);
            } else if (f->id == MD_FIGHTER_PLAYER) {
                md_input_consume_combat_edge(MD_ATK_LIGHT);
            }
        } else if (intent->heavy) {
            f->blocking = false;
            md_combat_try_start_attack(fight, f, MD_ATK_HEAVY);
        }
    }

    /* Player: consume buffered edge only when the attack actually started. */
    if (f->id == MD_FIGHTER_PLAYER && phase_before == MD_PHASE_NONE &&
        (f->attack.phase == MD_PHASE_STARTUP || f->attack.phase == MD_PHASE_CHARGE)) {
        md_input_consume_combat_edge(f->attack.kind);
    }

    /* Block while held and not attacking / in hitstun. */
    if (f->attack.phase == MD_PHASE_NONE || f->attack.phase == MD_PHASE_CHARGE) {
        locked = md_fighter_action_locked(f);
        charging = (f->attack.phase == MD_PHASE_CHARGE);
        if (!locked && !charging && intent->block) {
            f->blocking = true;
        } else if (f->attack.phase == MD_PHASE_NONE && f->hit_stun <= 0.0f) {
            f->blocking = intent->block && f->block_stun <= 0.0f;
        } else if (f->attack.phase != MD_PHASE_NONE && f->attack.phase != MD_PHASE_CHARGE) {
            f->blocking = false;
        }
    } else {
        f->blocking = false;
    }

    /* Bow charge release: signal via hit_landed before update_attack. */
    if (f->attack.phase == MD_PHASE_CHARGE && !intent->heavy_held) {
        f->attack.hit_landed = true;
    }

    locked = md_fighter_action_locked(f);
    charging = (f->attack.phase == MD_PHASE_CHARGE);
    bool stunned = md_fighter_stun_locked(f);
    bool swinging = md_fighter_attacking(f);
    MdMindState *mind = &s_mind[(int)f->id];
    bool lowgrav_day = (fight != NULL && fight->daily_mod == 1);
    if (mind->lowg_left > 0.0f) {
        mind->lowg_left -= dt;
        if (mind->lowg_left < 0.0f) {
            mind->lowg_left = 0.0f;
        }
    }

    float move_mul = f->move_speed_mul;
    if (move_mul < 0.05f) {
        move_mul = 1.0f;
    }
    if (charging) {
        move_mul *= MD_BOW_CHARGE_MOVE_MUL;
    } else if (swinging) {
        move_mul *= MD_ATTACK_CRAWL_MOVE_MUL;
    }
    float dash_mul = f->dash_speed_mul;
    if (dash_mul < 0.05f) {
        dash_mul = 1.0f;
    }
    float max_speed = MD_MAX_SPEED * move_mul;
    float dash_speed = MD_DASH_SPEED * dash_mul;
    /* Low-gravity day and pit floors that give back push the dash harder. */
    if (lowgrav_day) {
        dash_speed *= MD_DAILY_LOWGRAV_DASH_MUL;
    }
    dash_speed *= (1.0f + md_arena_zone_dash_boost(f->position));

    /* Start dash if requested and available. */
    if (!locked && !charging && intent->dash && f->dash_cooldown <= 0.0f && f->dash_timer <= 0.0f) {
        Vector2 dash_dir;
        if (move_len > MD_MOVE_EPS) {
            dash_dir = move;
        } else {
            dash_dir.x = cosf(f->facing_yaw);
            dash_dir.y = sinf(f->facing_yaw);
        }
        f->velocity.x = dash_dir.x * dash_speed;
        f->velocity.y = 0.0f;
        f->velocity.z = dash_dir.y * dash_speed;
        f->dash_timer = MD_DASH_DURATION;
        f->dash_cooldown = MD_DASH_COOLDOWN;
        if (fight != NULL && f->id == MD_FIGHTER_PLAYER && fight->rr_dash_cd_mul > 0.05f &&
            fight->rr_dash_cd_mul < 0.999f) {
            f->dash_cooldown *= fight->rr_dash_cd_mul;
        }
        f->facing_yaw = atan2f(dash_dir.y, dash_dir.x);
        f->blocking = false;
        md_audio_play(MD_SFX_DASH);
        if (lowgrav_day) {
            mind->lowg_left = MD_DAILY_LOWGRAV_GLIDE;
        }
    }

    if (f->dash_timer > 0.0f) {
        Vector2 dash_vel = {f->velocity.x, f->velocity.z};
        float dash_len = Vector2Length(dash_vel);
        if (dash_len > MD_MOVE_EPS) {
            dash_vel = Vector2Scale(Vector2Normalize(dash_vel), dash_speed);
            f->velocity.x = dash_vel.x;
            f->velocity.z = dash_vel.y;
        }
        f->dash_timer -= dt;
        if (f->dash_timer < 0.0f) {
            f->dash_timer = 0.0f;
        }
    } else {
        float accel = MD_ACCEL;
        /* Hit/block stun still plants feet; swings allow a slow crawl. */
        if (stunned) {
            accel = 0.0f;
            move_len = 0.0f;
        } else if (swinging || charging) {
            /* Crawl should still answer the stick — don't add molasses on top. */
            accel *= 1.35f;
        }

        float arena = fight->arena_radius > 1.0f ? fight->arena_radius : MD_ARENA_RADIUS;
        float self_r =
            sqrtf(f->position.x * f->position.x + f->position.z * f->position.z);
        bool near_rim = self_r > (arena - MD_RIM_FRICTION_BAND);

        if (move_len > MD_MOVE_EPS) {
            Vector2 desired = Vector2Scale(move, max_speed);
            Vector2 vel_xz = {f->velocity.x, f->velocity.z};
            /* Near rim: kill outward accel so inertia can't push you off as easily. */
            if (near_rim && self_r > 1e-3f) {
                Vector2 radial = {f->position.x / self_r, f->position.z / self_r};
                float out = desired.x * radial.x + desired.y * radial.y;
                if (out > 0.0f) {
                    desired.x -= radial.x * out;
                    desired.y -= radial.y * out;
                }
            }
            Vector2 delta = Vector2Subtract(desired, vel_xz);
            float delta_len = Vector2Length(delta);
            float max_step = accel * dt;
            if (delta_len > max_step && delta_len > 0.0f) {
                delta = Vector2Scale(delta, max_step / delta_len);
            }
            f->velocity.x += delta.x;
            f->velocity.z += delta.y;

            /* Player facing handled by aim module; rivals still turn with movement. */
            if (f->id != MD_FIGHTER_PLAYER) {
                float target_yaw = atan2f(move.y, move.x);
                f->facing_yaw = md_approach_angle(f->facing_yaw, target_yaw, MD_FACING_TURN_RATE * dt);
            }
        } else {
            Vector2 vel_xz = {f->velocity.x, f->velocity.z};
            float speed = Vector2Length(vel_xz);
            float friction = MD_FRICTION;
            if (stunned) {
                friction *= 1.35f;
            } else if (speed > max_speed * 1.15f) {
                /* Post-dash overspeed: dump carry so dash stays a commit, not a skate. */
                friction = MD_FRICTION_OVERSPEED;
            } else if (near_rim) {
                friction = MD_FRICTION_RIM;
            }
            /* Pit floor give-back + low-grav day: footing stays slick a beat. */
            friction *= md_arena_zone_friction_mult(f->position);
            if (mind->lowg_left > 0.0f) {
                friction *= MD_DAILY_LOWGRAV_FRICTION_MUL;
            }
            float friction_step = friction * dt;
            if (speed <= friction_step) {
                f->velocity.x = 0.0f;
                f->velocity.z = 0.0f;
            } else {
                float scale = (speed - friction_step) / speed;
                f->velocity.x *= scale;
                f->velocity.z *= scale;
            }
        }
    }

    /* Feint drift: fixed forward slide, stick-independent. */
    if (mind->glide_left > 0.0f) {
        float step = (MD_FEINT_DISTANCE / MD_FEINT_TIME) * dt;
        if (step > mind->glide_left) {
            step = mind->glide_left;
        }
        f->position.x += mind->glide_dx * step;
        f->position.z += mind->glide_dz * step;
        mind->glide_left -= step;
    }

    f->velocity.y = 0.0f;
}

static bool md_facing_toward(const MdFighter *from, const MdFighter *to)
{
    Vector2 to_other = {
        to->position.x - from->position.x,
        to->position.z - from->position.z
    };
    float dist = Vector2Length(to_other);
    if (dist < MD_MOVE_EPS) {
        return true;
    }
    to_other = Vector2Normalize(to_other);
    Vector2 face = {cosf(from->facing_yaw), sinf(from->facing_yaw)};
    return Vector2DotProduct(face, to_other) > 0.25f;
}

static MdIntent md_rival_drill_intent(const MdFightState *fight)
{
    const MdFighter *rival = &fight->fighters[MD_FIGHTER_RIVAL];
    const MdFighter *player = &fight->fighters[MD_FIGHTER_PLAYER];
    MdIntent intent = md_intent_idle();

    Vector2 to_player = {
        player->position.x - rival->position.x,
        player->position.z - rival->position.z
    };
    float dist = Vector2Length(to_player);
    Vector2 toward = {0.0f, 0.0f};
    if (dist > MD_MOVE_EPS) {
        toward = Vector2Normalize(to_player);
        intent.move = toward;
    }

    if (md_fighter_action_locked(rival)) {
        intent.move = (Vector2){0.0f, 0.0f};
        return intent;
    }

    int roll = rand() % 100;
    int drill = fight->practice_drill;

    if (drill == MD_DRILL_TEACH_BLOCK) {
        /* Walk into mid-range and hold block — player practices breakers / patience. */
        if (dist > 3.2f) {
            intent.move = toward;
            if (dist > 5.5f && roll < 10) {
                intent.dash = true;
            }
        } else {
            intent.move = (Vector2){0.0f, 0.0f};
            intent.block = true;
        }
        return intent;
    }

    if (drill == MD_DRILL_TEACH_DASH) {
        /* Dash-heavy locomotion; almost no buttons — practice anti-dash / spacing. */
        if (dist > 2.4f && roll < 42) {
            intent.dash = true;
            intent.move = toward;
        } else if (dist < 1.8f && roll < 35) {
            intent.dash = true;
            intent.move = Vector2Scale(toward, -1.0f);
        } else {
            intent.move = toward;
        }
        return intent;
    }

    if (drill == MD_DRILL_BREAK_RUSH) {
        /* Aggressive lights + dashes — player practices breaking the rush. */
        if (dist > 4.5f) {
            intent.move = toward;
            if (roll < 38) {
                intent.dash = true;
            } else if (roll < 48) {
                intent.light = true;
            }
        } else if (dist > 2.0f) {
            intent.move = toward;
            if (roll < 40) {
                intent.light = true;
            } else if (roll < 55) {
                intent.dash = true;
            }
        } else {
            if (roll < 55) {
                intent.light = true;
            } else if (roll < 68) {
                intent.dash = true;
                intent.move = toward;
            }
        }
        return intent;
    }

    return intent;
}

static MdIntent md_rival_combat_intent(const MdFightState *fight)
{
    if (fight->practice_mode && fight->practice_drill > MD_DRILL_OFF &&
        fight->practice_drill < MD_DRILL_COUNT) {
        return md_rival_drill_intent(fight);
    }

    const MdFighter *rival = &fight->fighters[MD_FIGHTER_RIVAL];
    const MdFighter *player = &fight->fighters[MD_FIGHTER_PLAYER];
    MdIntent intent = md_intent_idle();
    MdWeaponId weapon = rival->weapon;

    Vector2 to_player = {
        player->position.x - rival->position.x,
        player->position.z - rival->position.z
    };
    float dist = Vector2Length(to_player);
    Vector2 away = {0.0f, 0.0f};
    if (dist > MD_MOVE_EPS) {
        intent.move = Vector2Normalize(to_player);
        away = Vector2Scale(intent.move, -1.0f);
    }

    if (md_fighter_action_locked(rival) || rival->attack.phase == MD_PHASE_CHARGE) {
        /* Plant through swing / stun / charge — crawl is for the player feel test. */
        intent.move = (Vector2){0.0f, 0.0f};
        if (rival->attack.phase == MD_PHASE_CHARGE) {
            intent.heavy_held = true;
        }
        return intent;
    }

    bool player_swinging_at_me =
        player->attack.phase == MD_PHASE_ACTIVE &&
        md_facing_toward(player, rival) &&
        dist < MD_AI_BLOCK_RANGE;

    int roll = rand() % 100;

    /* Finisher when meter full and in a reasonable window. */
    if (rival->finisher_meter >= MD_FINISHER_METER_MAX && roll < 12 && dist < 6.5f) {
        intent.finisher = true;
        return intent;
    }

    if (weapon == MD_WEAPON_CINDER_BOW) {
        /* Never shoot while strafing away — facing follows move and bolts go wide.
         * Near the rim, kite tangentially instead of dashing into the void. */
        float arena = fight->arena_radius > 1.0f ? fight->arena_radius : MD_ARENA_RADIUS;
        float self_r =
            sqrtf(rival->position.x * rival->position.x + rival->position.z * rival->position.z);
        bool near_rim = self_r > (arena - 5.2f);
        Vector2 kite = away;
        if (near_rim && Vector2Length(away) > 0.05f && self_r > 1e-3f) {
            Vector2 radial = {rival->position.x / self_r, rival->position.z / self_r};
            float od = away.x * radial.x + away.y * radial.y;
            kite.x = away.x - radial.x * fmaxf(od, 0.0f) - radial.x * 0.35f;
            kite.y = away.y - radial.y * fmaxf(od, 0.0f) - radial.y * 0.35f;
            float kl = Vector2Length(kite);
            if (kl < 0.12f) {
                kite.x = -radial.y;
                kite.y = radial.x;
            } else {
                kite = Vector2Scale(kite, 1.0f / kl);
            }
        }

        if (dist < MD_AI_BOW_IDEAL_MIN) {
            intent.move = kite;
            if (roll < 40 && !near_rim) {
                intent.dash = true;
            } else if (roll < 55 && dist > 2.2f) {
                /* Only poke if not hugging — still face toward via aim snap. */
                intent.light = true;
                intent.move = (Vector2){0.0f, 0.0f};
            }
        } else if (dist > MD_AI_BOW_IDEAL_MAX) {
            if (roll < 38) {
                intent.light = true;
                intent.move = (Vector2){0.0f, 0.0f};
            } else if (roll < 48) {
                intent.heavy = true;
                intent.heavy_held = true;
                intent.move = (Vector2){0.0f, 0.0f};
            }
            /* else keep closing (default move toward) */
        } else {
            /* Ideal band: plant and shoot; kite only between shots. */
            if (roll < 36) {
                intent.light = true;
                intent.move = (Vector2){0.0f, 0.0f};
            } else if (roll < 48) {
                intent.heavy = true;
                intent.heavy_held = true;
                intent.move = (Vector2){0.0f, 0.0f};
            } else if (roll < 58) {
                intent.move = kite;
                if (!near_rim) {
                    intent.dash = true;
                }
            } else if (roll < 72) {
                intent.move = kite;
            }
        }
        return intent;
    }

    if (weapon == MD_WEAPON_MERCURY_SHIELD) {
        if (player_swinging_at_me && roll < 45) {
            intent.block = true;
            return intent;
        }
        if (player->attack.phase == MD_PHASE_STARTUP && dist < MD_AI_BLOCK_RANGE && roll < 28) {
            intent.block = true;
            return intent;
        }
        if (dist < MD_AI_SHIELD_BASH_RANGE) {
            if (roll < 48) {
                intent.light = true; /* bash */
            } else if (roll < 68) {
                intent.heavy = true; /* guard-break */
            } else if (roll < 78) {
                intent.block = true;
            }
        } else if (dist < MD_AI_HEAVY_RANGE) {
            if (roll < 22) {
                intent.heavy = true;
            } else if (roll < 42) {
                intent.light = true;
            } else if (roll < 52) {
                intent.block = true;
            }
        } else if (dist > 5.0f && roll < 14) {
            intent.dash = true;
        }
        return intent;
    }

    /* Blades / glaive: range-based. Glaive tip overshoots face-hugs — use sweep/space. */
    float light_range = MD_AI_LIGHT_RANGE;
    float heavy_range = MD_AI_HEAVY_RANGE;
    if (weapon == MD_WEAPON_RIFT_GLAIVE) {
        if (dist < 1.45f) {
            if (player_swinging_at_me && roll < 40) {
                intent.block = true;
                return intent;
            }
            if (roll < 38) {
                intent.heavy = true; /* wide sweep covers close */
            } else if (roll < 58) {
                /* Space out — but don't dash toward the rim. */
                float arena = fight->arena_radius > 1.0f ? fight->arena_radius : MD_ARENA_RADIUS;
                float self_r = sqrtf(rival->position.x * rival->position.x +
                                     rival->position.z * rival->position.z);
                intent.move = away;
                if (self_r < arena - 5.2f) {
                    intent.dash = true;
                }
            } else if (roll < 68) {
                intent.block = true;
            }
            return intent;
        }
        light_range = 2.85f; /* tip sweet spot */
        heavy_range = 3.15f; /* don't schedule heavies into empty air */
    }

    if (player_swinging_at_me && roll < 45) {
        intent.block = true;
        return intent;
    }

    if (dist < light_range) {
        if (roll < 28) {
            intent.light = true;
        } else if (roll < 34) {
            intent.block = true;
        }
    } else if (dist < heavy_range) {
        if (roll < 14) {
            intent.heavy = true;
        } else if (roll < 22) {
            intent.light = true;
        }
    } else if (dist > 5.5f && roll < 8) {
        intent.dash = true;
    }

    return intent;
}

static void md_fight_push_slash_vfx(MdFightState *fight, const MdFighter *f, float strength)
{
    Vector3 dir = {cosf(f->facing_yaw), 0.0f, sinf(f->facing_yaw)};
    float reach = f->attack.reach > 0.1f ? f->attack.reach : 1.8f;
    Vector3 pos = {
        f->position.x + dir.x * reach * 0.45f,
        f->position.y + 1.0f,
        f->position.z + dir.z * reach * 0.45f
    };
    md_combat_push_vfx(fight, MD_VFX_SLASH, pos, dir, strength, f->ember_team);
}

/* Burst at a fallen / KO body — soft-cap friendly (sparks + one spectacle). */
static void md_fight_push_ceremony_burst(MdFightState *fight, const MdFighter *f, bool ko)
{
    if (fight == NULL || f == NULL) {
        return;
    }
    Vector3 pos = {f->position.x, f->position.y + 1.0f, f->position.z};
    Vector3 up = {0.0f, 1.0f, 0.0f};
    Vector3 out = {f->position.x, 0.0f, f->position.z};
    float olen = sqrtf(out.x * out.x + out.z * out.z);
    if (olen > 0.05f) {
        out.x /= olen;
        out.z /= olen;
    } else {
        out = (Vector3){1.0f, 0.0f, 0.0f};
    }

    if (ko) {
        md_combat_push_vfx(fight, MD_VFX_FINISHER, pos, up, 1.55f, f->ember_team);
        md_combat_push_vfx(fight, MD_VFX_SPARK, pos, out, 1.6f, f->ember_team);
        md_combat_push_vfx(fight, MD_VFX_SPARK, pos, (Vector3){-out.x, 0.0f, -out.z}, 1.25f,
                           f->ember_team);
    } else {
        md_combat_push_vfx(fight, MD_VFX_AOE_RING, (Vector3){pos.x, 0.1f, pos.z}, out, 1.35f,
                           f->ember_team);
        md_combat_push_vfx(fight, MD_VFX_SPARK, pos, out, 1.45f, f->ember_team);
        md_combat_push_vfx(fight, MD_VFX_SPARK, pos, up, 1.1f, f->ember_team);
    }
}

static void md_fight_award_round_if_needed(MdFightState *fight)
{
    /* Trial rules: deny illegal outcomes before any score increment. */
    if (fight->trial_active && !md_trial_filter_round_win(fight)) {
        md_fight_reset_round(fight);
        return;
    }

    int need = fight->rounds_to_win > 0 ? fight->rounds_to_win : MD_ROUNDS_TO_WIN_DEFAULT;
    if (fight->round_winner == (int)MD_FIGHTER_PLAYER) {
        fight->player_wins += 1;
        if (fight->player_wins >= need) {
            fight->match_over = true;
            fight->match_winner = (int)MD_FIGHTER_PLAYER;
            return;
        }
    } else if (fight->round_winner == (int)MD_FIGHTER_RIVAL) {
        fight->rival_wins += 1;
        if (fight->rival_wins >= need) {
            fight->match_over = true;
            fight->match_winner = (int)MD_FIGHTER_RIVAL;
            return;
        }
    }

    md_fight_reset_round(fight);
}

static void md_fight_trigger_ring_out(MdFightState *fight, MdFighterId fallen)
{
    if (fight->round_over) {
        return;
    }
    fight->round_over = true;
    fight->ring_out_fighter = (int)fallen;
    fight->round_winner = (int)(1 - fallen);
    fight->round_end_timer = 0.0f;
    if (fallen == MD_FIGHTER_RIVAL) {
        fight->habits.ring_outs_by_player += 1;
    }
    md_audio_play(MD_SFX_RINGOUT);
    md_input_rumble(fight->rumble_enabled, 0.45f, 0.75f, 0.22f);
    if (fallen >= 0 && fallen < MD_MAX_FIGHTERS) {
        md_fight_push_ceremony_burst(fight, &fight->fighters[fallen], false);
    }
    if (0.70f > fight->camera_shake) {
        fight->camera_shake = 0.70f;
    }
    md_present_begin_ringout(fight, (int)fallen);
}

static void md_fight_trigger_timeout(MdFightState *fight)
{
    if (fight->round_over) {
        return;
    }
    float ha = fight->fighters[MD_FIGHTER_PLAYER].hp;
    float hb = fight->fighters[MD_FIGHTER_RIVAL].hp;
    fight->round_over = true;
    fight->ko_fighter = -1;
    fight->ring_out_fighter = -1;
    if (ha > hb + 0.01f) {
        fight->round_winner = (int)MD_FIGHTER_PLAYER;
    } else if (hb > ha + 0.01f) {
        fight->round_winner = (int)MD_FIGHTER_RIVAL;
    } else {
        fight->round_winner = -1; /* draw — neither pip advances */
    }
    fight->round_end_timer = 0.0f;
    fight->round_time_left = 0.0f;
    md_present_begin_timeup(fight);
}

/* Advance soft tutorial tips: time + matching player intent. */
static void md_fight_update_tutorial(MdFightState *fight, const MdIntent *player_intent, float dt)
{
    if (!fight->tutorial_active || player_intent == NULL) {
        return;
    }
    if (fight->present.phase != MD_PRESENT_FIGHTING) {
        return;
    }

    const int tip_count = 7; /* move, dash, light, heavy, block, finisher, rim */
    if (fight->tutorial_step >= tip_count) {
        return;
    }

    bool satisfied = false;
    switch (fight->tutorial_step) {
    case 0:
        satisfied = (Vector2Length(player_intent->move) > 0.20f);
        break;
    case 1:
        satisfied = player_intent->dash;
        break;
    case 2:
        satisfied = player_intent->light;
        break;
    case 3:
        satisfied = player_intent->heavy || player_intent->heavy_held;
        break;
    case 4:
        satisfied = player_intent->block;
        break;
    case 5:
        satisfied = player_intent->finisher;
        break;
    case 6:
        /* Rim tip: hold briefly while still on the disk. */
        satisfied = fight->fighters[MD_FIGHTER_PLAYER].on_arena && fight->tutorial_tip_timer > 2.2f;
        break;
    default:
        break;
    }

    fight->tutorial_tip_timer += dt;
    if (satisfied || fight->tutorial_tip_timer >= 4.0f) {
        fight->tutorial_step += 1;
        fight->tutorial_tip_timer = 0.0f;
    }
}

void md_fight_update(MdFightState *fight, float dt, const Camera3D *camera)
{
    static bool s_trained_this_round = false;

    fight->rival_awakening = md_rival_awakening();

    /* Mash light/heavy/finisher to skip KO / ring-out cinema (stare uses confirm in game). */
    {
        MdPresentPhase phase = fight->present.phase;
        if (phase == MD_PRESENT_KO_SLOWMO || phase == MD_PRESENT_RINGOUT) {
            MdPlayerInput skip_in =
                md_input_poll_player(camera, fight->fighters[MD_FIGHTER_PLAYER].position);
            if (skip_in.intent.light || skip_in.intent.heavy || skip_in.intent.finisher) {
                md_present_request_skip(&fight->present);
            }
        }
    }

    /* Cinematic clock uses wall dt; returns scaled dt for combat sim. */
    float sim_dt = md_present_update(fight, dt);

    /* Hitstop: pause sim, only age VFX (wall clock). */
    if (fight->hitstop_timer > 0.0f) {
        fight->hitstop_timer -= dt;
        if (fight->hitstop_timer < 0.0f) {
            fight->hitstop_timer = 0.0f;
        }
        md_combat_update_vfx(fight, dt);
        return;
    }

    if (fight->round_over) {
        bool can_train = !fight->practice_mode && !fight->frozen_rival && !fight->facet_duel &&
                         !fight->trial_active;
        if (fight->rift_run_active) {
            can_train = !fight->practice_mode && !fight->frozen_rival && !fight->ghost_rematch;
        }
        if (!s_trained_this_round && can_train) {
            md_rival_on_round_end();
            fight->rival_awakening = md_rival_awakening();
            s_trained_this_round = true;
        }
        md_combat_update_vfx(fight, dt);
        if (fight->match_over) {
            return;
        }
        /* Hold award/reset through KO / ring-out / banner / reform beats. */
        if (md_present_should_hold_round(&fight->present)) {
            return;
        }
        if (fight->round_end_timer > 0.0f) {
            fight->round_end_timer -= dt;
            if (fight->round_end_timer > 0.0f) {
                return;
            }
            fight->round_end_timer = 0.0f;
        }
        md_fight_award_round_if_needed(fight);
        s_trained_this_round = false;
        return;
    }

    s_trained_this_round = false;

    /* Stare-down / reform: idle both fighters; no player or AI intent. */
    if (md_present_blocks_gameplay(&fight->present)) {
        md_input_clear_combat_edges();
        for (int i = 0; i < MD_MAX_FIGHTERS; ++i) {
            MdFighter *f = &fight->fighters[i];
            f->velocity.x = 0.0f;
            f->velocity.z = 0.0f;
            f->velocity.y = 0.0f;
            f->blocking = false;
        }
        md_combat_update_vfx(fight, sim_dt);
        return;
    }

    MdPlayerInput player_in =
        md_input_poll_player(camera, fight->fighters[MD_FIGHTER_PLAYER].position);
    MdIntent intents[MD_MAX_FIGHTERS];
    intents[MD_FIGHTER_PLAYER] = player_in.intent;

    bool can_record = !fight->practice_mode && !fight->facet_duel && !fight->frozen_rival &&
                      !fight->trial_active;
    if (fight->rift_run_active) {
        can_record = !fight->practice_mode && !fight->frozen_rival && !fight->ghost_rematch;
    }
    if (can_record) {
        md_habits_sample(&fight->habits, fight, &player_in.intent);
    }

    MdIntent scripted = md_rival_combat_intent(fight);
    intents[MD_FIGHTER_RIVAL] = md_rival_decide(fight, &scripted);
    /* Live mirror / Rift Run — Past Self / facet / practice / trials never record demos. */
    if (can_record) {
        md_rival_record_player(fight, &player_in.intent);
    }

    md_fight_update_tutorial(fight, &player_in.intent, sim_dt);

    /* Round timer — only while live fighting (present fighting, not hitstop/cinema). */
    if (fight->round_time_limit > 0.0f && fight->present.phase == MD_PRESENT_FIGHTING) {
        fight->round_time_left -= sim_dt;
        if (fight->round_time_left <= 0.0f) {
            fight->round_time_left = 0.0f;
            md_fight_trigger_timeout(fight);
            md_combat_update_vfx(fight, sim_dt);
            return;
        }
    }

    MdFighter *player = &fight->fighters[MD_FIGHTER_PLAYER];
    MdFighter *rival = &fight->fighters[MD_FIGHTER_RIVAL];

    /* Twin-stick: mouse / right-stick aim owns facing. Soft assist only when
     * keyboard has no explicit aim (legacy fallback). */
    md_aim_update_facing(player, fight, &player_in, sim_dt);
    if (player_in.device == MD_INPUT_DEVICE_KEYBOARD && !player_in.has_aim) {
        if (player_in.intent.finisher) {
            md_aim_assist_on_attack(player, rival, MD_ATK_FINISHER);
        } else if (player_in.intent.light) {
            md_aim_assist_on_attack(player, rival, MD_ATK_LIGHT);
        } else if (player_in.intent.heavy) {
            md_aim_assist_on_attack(player, rival, MD_ATK_HEAVY);
        }
    }

    /* Rival snaps to player when committing an attack or holding a bow charge. */
    {
        const MdIntent *ri = &intents[MD_FIGHTER_RIVAL];
        if (rival->attack.phase == MD_PHASE_CHARGE) {
            md_aim_assist_on_attack(rival, player, MD_ATK_HEAVY);
        } else if (ri->finisher) {
            md_aim_assist_on_attack(rival, player, MD_ATK_FINISHER);
        } else if (ri->light) {
            md_aim_assist_on_attack(rival, player, MD_ATK_LIGHT);
        } else if (ri->heavy || ri->heavy_held) {
            md_aim_assist_on_attack(rival, player, MD_ATK_HEAVY);
        }
    }

    /* Rival continuing a charge: keep heavy_held while AI wants it. */
    if (fight->fighters[MD_FIGHTER_RIVAL].attack.phase == MD_PHASE_CHARGE) {
        if (!intents[MD_FIGHTER_RIVAL].heavy_held) {
            intents[MD_FIGHTER_RIVAL].heavy_held = true;
        }
        /* Occasionally release early (scripted-style) if trust is still low. */
        if (md_rival_policy_trust() < 0.5f && (rand() % 100) < 4) {
            intents[MD_FIGHTER_RIVAL].heavy_held = false;
        }
    }

    /* Mind Games: feint/parry cooldown ticks only while live fighting. */
    if (fight->feint_cd > 0.0f) {
        fight->feint_cd -= sim_dt;
        if (fight->feint_cd < 0.0f) {
            fight->feint_cd = 0.0f;
        }
    }

    MdAttackPhase prev_phase[MD_MAX_FIGHTERS];
    for (int i = 0; i < MD_MAX_FIGHTERS; ++i) {
        prev_phase[i] = fight->fighters[i].attack.phase;
    }

    for (int i = 0; i < MD_MAX_FIGHTERS; ++i) {
        MdFighter *f = &fight->fighters[i];
        md_fight_apply_intent(fight, f, &intents[i], sim_dt);

        if (prev_phase[i] == MD_PHASE_NONE &&
            (f->attack.phase == MD_PHASE_STARTUP || f->attack.phase == MD_PHASE_CHARGE)) {
            float strength = (f->attack.kind == MD_ATK_HEAVY || f->attack.kind == MD_ATK_FINISHER)
                                 ? 1.1f
                                 : 0.75f;
            if (!f->attack.is_projectile || f->attack.phase == MD_PHASE_STARTUP) {
                md_fight_push_slash_vfx(fight, f, strength);
                md_audio_play(MD_SFX_SWING);
            }

            /* Fresh swing — one parry chance per startup instance. */
            s_mind[i].parried = false;
        }

        if (f->dash_cooldown > 0.0f) {
            f->dash_cooldown -= sim_dt;
            if (f->dash_cooldown < 0.0f) {
                f->dash_cooldown = 0.0f;
            }
        }

        if (f->hit_stun > 0.0f) {
            f->hit_stun -= sim_dt;
            if (f->hit_stun < 0.0f) {
                f->hit_stun = 0.0f;
            }
        }
        if (f->block_stun > 0.0f) {
            f->block_stun -= sim_dt;
            if (f->block_stun < 0.0f) {
                f->block_stun = 0.0f;
            }
        }

        /* Update attacks before integrate so finisher lunge / charge release apply this tick. */
        MdAttackPhase before = f->attack.phase;
        md_combat_update_attack(fight, f, sim_dt);
        if (before == MD_PHASE_STARTUP && f->attack.phase == MD_PHASE_ACTIVE) {
            float strength = (f->attack.kind == MD_ATK_HEAVY || f->attack.kind == MD_ATK_FINISHER)
                                 ? 1.0f
                                 : 0.7f;
            md_fight_push_slash_vfx(fight, f, strength);
        }

        f->position.x += f->velocity.x * sim_dt;
        f->position.y = 0.0f;
        f->position.z += f->velocity.z * sim_dt;

        const MdArenaDef *arena = md_arena_get(md_arena_clamp_id(fight->arena_id));
        md_arena_resolve_walls(arena, &f->position.x, &f->position.z, &f->velocity.x, &f->velocity.z,
                               f->radius);
        if (md_arena_should_fall(arena, f->position.x, f->position.z)) {
            f->on_arena = false;
            md_fight_trigger_ring_out(fight, f->id);
            break;
        }
    }

    if (!fight->round_over) {
        md_combat_resolve_hits(fight);
        if (fight->ko_fighter >= 0 && fight->present.phase == MD_PRESENT_FIGHTING) {
            int focus = fight->round_winner;
            if (focus < 0) {
                focus = 1 - fight->ko_fighter;
            }
            if (fight->ko_fighter < MD_MAX_FIGHTERS) {
                md_fight_push_ceremony_burst(fight, &fight->fighters[fight->ko_fighter], true);
            }
            md_present_begin_ko(fight, focus);
        }
        md_combat_update_projectiles(fight, sim_dt);
        if (fight->ko_fighter >= 0 && fight->present.phase == MD_PRESENT_FIGHTING) {
            int focus = fight->round_winner;
            if (focus < 0) {
                focus = 1 - fight->ko_fighter;
            }
            if (fight->ko_fighter < MD_MAX_FIGHTERS) {
                md_fight_push_ceremony_burst(fight, &fight->fighters[fight->ko_fighter], true);
            }
            md_present_begin_ko(fight, focus);
        }
    }

    if (fight->practice_mode && fight->practice_infinite_hp) {
        for (int i = 0; i < MD_MAX_FIGHTERS; ++i) {
            MdFighter *f = &fight->fighters[i];
            if (f->hp_max > 0.0f) {
                f->hp = f->hp_max;
            }
        }
    }

    md_combat_update_vfx(fight, sim_dt);
}
