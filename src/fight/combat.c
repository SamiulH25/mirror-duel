#include "fight/combat.h"
#include "fight/aim.h"
#include "fight/input.h"

#include "arena/arena_collision.h"
#include "arena/arena_def.h"
#include "audio/audio.h"
#include "weapons/weapons.h"

#include "raymath.h"

#include <math.h>
#include <string.h>

/* Declared in weapons.c — phase timing source of truth. */
float md_weapon_phase_duration(MdWeaponId weapon, MdAttackKind kind, MdAttackPhase phase);

static const float MD_BLOCK_DAMAGE_SCALE = 0.35f;
static const float MD_GUARD_BREAK_BLOCK_SCALE = 0.70f; /* mercury heavy vs block */
static const float MD_HITBOX_FORWARD = 0.65f;
static const float MD_GLAIVE_SHAFT_NEAR = 0.45f; /* fraction of reach — near hand */
static const float MD_GLAIVE_SHAFT_FAR = 0.95f;  /* tip */
static const int MD_GLAIVE_SHAFT_SAMPLES = 5;
static const float MD_ROUND_END_DELAY = 1.5f;
static const float MD_BOW_MAX_CHARGE = 0.85f;
static const float MD_BOW_LIGHT_SPEED = 18.0f;
static const float MD_BOW_HEAVY_SPEED_MIN = 20.0f;
static const float MD_BOW_HEAVY_SPEED_MAX = 28.0f;
static const float MD_BOW_PROJ_LIFE = 0.95f;
static const float MD_BOW_PROJ_RADIUS = 0.30f;
static const float MD_BLADES_FINISHER_LUNGE = 16.0f;
static const float MD_GLAIVE_PULL_SPEED = 18.0f;
static const float MD_LIGHT_BLOCK_STUN = 0.10f;
static const float MD_HEAVY_BLOCK_STUN = 0.18f;
static const float MD_FINISHER_BLOCK_STUN = 0.22f;

static const float MD_VFX_SPARK_LIFE = 0.26f;
static const float MD_VFX_SLASH_LIFE = 0.16f;
static const float MD_VFX_BLOCK_LIFE = 0.28f;
static const float MD_VFX_CLASH_LIFE = 0.30f;
static const float MD_VFX_TRAIL_LIFE = 0.20f;
static const float MD_VFX_FINISHER_LIFE = 0.50f;
static const float MD_VFX_AOE_LIFE = 0.40f;
static const float MD_VFX_PARRY_LIFE = 0.32f;   /* Mind Games parry burst */
static const float MD_VFX_SPLAT_LIFE = 0.36f;   /* wall-impact dust ring */

/* Impact juice tiers — keep light < heavy < finisher readable without touching weapons.c. */
static const float MD_HIT_SPARK_LIGHT = 0.75f;
static const float MD_HIT_SPARK_HEAVY = 1.15f;
static const float MD_HIT_SPARK_FINISHER = 1.45f;
static const float MD_HIT_SPARK_BLOCK = 0.55f;
static const float MD_KO_SHAKE = 0.92f;
static const float MD_CLASH_HITSTOP = 0.11f;
static const float MD_CLASH_SHAKE = 0.48f;

/* Mind Games wall-splat: a heavy sends them flying — a wall ends the flight. */
static const float MD_SPLAT_SPEED = 6.5f;    /* victim speed that can splat */
static const float MD_SPLAT_STUN = 0.35f;    /* extra stun on impact */
static const float MD_SPLAT_MIN_KILL = 0.75f; /* min u/s eaten by the wall */
static const float MD_SPLAT_STRENGTH = 1.30f;

static Vector3 md_attack_facing_dir(const MdFighter *f)
{
    return (Vector3){cosf(f->facing_yaw), 0.0f, sinf(f->facing_yaw)};
}

static Vector3 md_attack_hitbox_center(const MdFighter *f)
{
    Vector3 dir = md_attack_facing_dir(f);
    /* Glaive light: tip-only at 0.65*reach overshoots face-hugs — bias mid-shaft. */
    float forward = MD_HITBOX_FORWARD;
    if (f->weapon == MD_WEAPON_RIFT_GLAIVE && f->attack.kind == MD_ATK_LIGHT) {
        forward = 0.48f;
    }
    float dist = f->attack.reach * forward;
    return (Vector3){
        f->position.x + dir.x * dist,
        f->position.y + 0.9f,
        f->position.z + dir.z * dist
    };
}

static Vector3 md_aoe_center(const MdFighter *f)
{
    if (f->weapon == MD_WEAPON_CINDER_BOW) {
        Vector3 dir = md_attack_facing_dir(f);
        float dist = (f->attack.reach > 0.1f) ? f->attack.reach : 4.0f;
        return (Vector3){
            f->position.x + dir.x * dist,
            f->position.y + 0.5f,
            f->position.z + dir.z * dist
        };
    }
    /* Mercury blast (and any self-centered AoE): centered on self. */
    return (Vector3){f->position.x, f->position.y + 0.5f, f->position.z};
}

static Vector3 md_fighter_hurt_center(const MdFighter *f)
{
    return (Vector3){f->position.x, f->position.y + 0.9f, f->position.z};
}

static bool md_spheres_overlap(Vector3 a, float ra, Vector3 b, float rb)
{
    float dx = a.x - b.x;
    float dy = a.y - b.y;
    float dz = a.z - b.z;
    float r = ra + rb;
    return (dx * dx + dy * dy + dz * dz) <= (r * r);
}

static float md_xz_dist(Vector3 a, Vector3 b)
{
    float dx = a.x - b.x;
    float dz = a.z - b.z;
    return sqrtf(dx * dx + dz * dz);
}

/* Polearm: sample spheres along the shaft so close-range thrusts still connect. */
static bool md_glaive_shaft_hits(const MdFighter *attacker, const MdFighter *defender, float radius)
{
    Vector3 dir = md_attack_facing_dir(attacker);
    Vector3 body = md_fighter_hurt_center(defender);
    float reach = attacker->attack.reach;
    if (reach < 0.5f) {
        reach = 0.5f;
    }
    for (int i = 0; i < MD_GLAIVE_SHAFT_SAMPLES; ++i) {
        float u = MD_GLAIVE_SHAFT_NEAR +
                  (MD_GLAIVE_SHAFT_FAR - MD_GLAIVE_SHAFT_NEAR) *
                      ((float)i / (float)(MD_GLAIVE_SHAFT_SAMPLES - 1));
        Vector3 c = {
            attacker->position.x + dir.x * reach * u,
            attacker->position.y + 0.9f,
            attacker->position.z + dir.z * reach * u
        };
        if (md_spheres_overlap(c, radius, body, defender->radius)) {
            return true;
        }
    }
    return false;
}

static MdProjectile *md_combat_alloc_projectile(MdFightState *fight)
{
    for (int i = 0; i < MD_MAX_PROJECTILES; ++i) {
        if (!fight->projectiles[i].alive) {
            return &fight->projectiles[i];
        }
    }
    return NULL;
}

static void md_combat_spawn_projectile(MdFightState *fight, MdFighter *f, float speed, bool heavy)
{
    MdProjectile *p = md_combat_alloc_projectile(fight);
    if (p == NULL) {
        return;
    }

    Vector3 dir = md_attack_facing_dir(f);
    memset(p, 0, sizeof(*p));
    p->alive = true;
    p->position = (Vector3){
        f->position.x + dir.x * 1.1f,
        f->position.y + 1.05f,
        f->position.z + dir.z * 1.1f
    };
    p->velocity = (Vector3){dir.x * speed, 0.0f, dir.z * speed};
    p->radius = heavy ? (MD_BOW_PROJ_RADIUS + 0.08f) : MD_BOW_PROJ_RADIUS;
    p->damage = f->attack.damage;
    p->life = MD_BOW_PROJ_LIFE;
    p->knockback = f->attack.knockback;
    p->hit_stun = f->attack.hit_stun;
    p->owner = (int)f->id;
    p->ember = f->ember_team;
    p->heavy = heavy;

    md_combat_push_vfx(fight, MD_VFX_PROJECTILE_TRAIL, p->position, dir,
                       heavy ? 1.0f : 0.65f, f->ember_team);
}

void md_combat_add_meter(MdFighter *f, float amount)
{
    if (f == NULL || amount <= 0.0f) {
        return;
    }
    f->finisher_meter += amount;
    if (f->finisher_meter > MD_FINISHER_METER_MAX) {
        f->finisher_meter = MD_FINISHER_METER_MAX;
    }
}

/* Twin Meter daily mod — every scrap of finisher meter counts double. */
float md_combat_meter_gain(const MdFightState *fight, float amount)
{
    if (fight != NULL && fight->daily_mod == 2) {
        amount *= 2.0f;
    }
    return amount;
}

bool md_combat_heavy_charging_past(const MdFighter *f, float frac)
{
    if (f == NULL || f->attack.kind != MD_ATK_HEAVY) {
        return false;
    }
    if (f->attack.phase == MD_PHASE_CHARGE) {
        return f->attack.phase_timer >= frac * MD_BOW_MAX_CHARGE;
    }
    if (f->attack.phase == MD_PHASE_STARTUP) {
        float full =
            md_weapon_phase_duration(f->weapon, MD_ATK_HEAVY, MD_PHASE_STARTUP);
        return full > 0.0f && f->attack.phase_timer <= (1.0f - frac) * full;
    }
    return false;
}

bool md_combat_startup_in_first(const MdFighter *f, float frac)
{
    if (f == NULL || f->attack.phase != MD_PHASE_STARTUP ||
        f->attack.kind == MD_ATK_NONE) {
        return false;
    }
    float full = md_weapon_phase_duration(f->weapon, f->attack.kind, MD_PHASE_STARTUP);
    return full > 0.0f && f->attack.phase_timer >= (1.0f - frac) * full;
}

/* Lower score = better eviction candidate. Trails/sparks first; protect finishers. */
static int md_vfx_evict_score(const MdVfxEvent *e)
{
    int kind_pri;
    switch (e->kind) {
    case MD_VFX_PROJECTILE_TRAIL:
        kind_pri = 0;
        break;
    case MD_VFX_SPARK:
        kind_pri = 1;
        break;
    case MD_VFX_SLASH:
        kind_pri = 2;
        break;
    case MD_VFX_CLASH:
    case MD_VFX_BLOCK_FLASH:
        kind_pri = 3;
        break;
    case MD_VFX_AOE_RING:
        kind_pri = 4;
        break;
    case MD_VFX_FINISHER:
        kind_pri = 5;
        break;
    default:
        kind_pri = 2;
        break;
    }
    /* Prefer shorter remaining life and weaker strength within the same kind. */
    return kind_pri * 1000 + (int)(e->life * 200.0f) + (int)(e->strength * 40.0f);
}

void md_combat_push_vfx(MdFightState *fight, MdVfxKind kind, Vector3 pos, Vector3 dir,
                        float strength, bool ember)
{
    if (fight == NULL) {
        return;
    }

    float life = MD_VFX_SPARK_LIFE;
    switch (kind) {
    case MD_VFX_SLASH:
        life = MD_VFX_SLASH_LIFE;
        break;
    case MD_VFX_BLOCK_FLASH:
        life = MD_VFX_BLOCK_LIFE;
        break;
    case MD_VFX_CLASH:
        life = MD_VFX_CLASH_LIFE;
        break;
    case MD_VFX_PROJECTILE_TRAIL:
        life = MD_VFX_TRAIL_LIFE;
        break;
    case MD_VFX_FINISHER:
        life = MD_VFX_FINISHER_LIFE;
        break;
    case MD_VFX_AOE_RING:
        life = MD_VFX_AOE_LIFE;
        break;
    case MD_VFX_PARRY:
        life = MD_VFX_PARRY_LIFE;
        break;
    case MD_VFX_WALL_SPLAT:
        life = MD_VFX_SPLAT_LIFE;
        break;
    case MD_VFX_SPARK:
    default:
        life = MD_VFX_SPARK_LIFE;
        break;
    }

    /* Soft-cap: skip low-priority trail spam when the pool is nearly full (busy pits). */
    const bool is_soft_trail = (kind == MD_VFX_PROJECTILE_TRAIL && strength < 0.55f);
    if (is_soft_trail && fight->vfx_count >= MD_MAX_VFX - 8) {
        return;
    }

    MdVfxEvent ev;
    memset(&ev, 0, sizeof(ev));
    ev.kind = kind;
    ev.position = pos;
    ev.direction = dir;
    ev.life = life;
    ev.strength = strength;
    ev.ember = ember;

    if (fight->vfx_count < MD_MAX_VFX) {
        fight->vfx[fight->vfx_count++] = ev;
        return;
    }

    /* Full: prefer replacing oldest/weakest trails before combat-critical FX. */
    int worst = 0;
    int worst_score = md_vfx_evict_score(&fight->vfx[0]);
    for (int i = 1; i < MD_MAX_VFX; ++i) {
        int score = md_vfx_evict_score(&fight->vfx[i]);
        if (score < worst_score) {
            worst_score = score;
            worst = i;
        }
    }

    /* Soft trails never evict finishers / AoE / block flashes — drop the spawn instead. */
    if (is_soft_trail) {
        MdVfxKind wk = fight->vfx[worst].kind;
        if (wk != MD_VFX_PROJECTILE_TRAIL && wk != MD_VFX_SPARK && wk != MD_VFX_SLASH) {
            return;
        }
    }

    fight->vfx[worst] = ev;
}

void md_combat_update_vfx(MdFightState *fight, float dt)
{
    if (fight == NULL || fight->vfx_count <= 0) {
        return;
    }

    int write = 0;
    for (int i = 0; i < fight->vfx_count; ++i) {
        fight->vfx[i].life -= dt;
        if (fight->vfx[i].life > 0.0f) {
            if (write != i) {
                fight->vfx[write] = fight->vfx[i];
            }
            write += 1;
        }
    }
    fight->vfx_count = write;
}

bool md_combat_get_active_hitbox(const MdFighter *f, Vector3 *out_center, float *out_radius)
{
    if (f == NULL || f->attack.phase != MD_PHASE_ACTIVE || f->attack.kind == MD_ATK_NONE) {
        return false;
    }
    if (f->attack.is_projectile) {
        return false;
    }
    if (f->attack.is_aoe) {
        if (out_center != NULL) {
            *out_center = md_aoe_center(f);
        }
        if (out_radius != NULL) {
            *out_radius = f->attack.aoe_radius;
        }
        return true;
    }
    if (out_center != NULL) {
        *out_center = md_attack_hitbox_center(f);
    }
    if (out_radius != NULL) {
        *out_radius = f->attack.hitbox_radius;
    }
    return true;
}

void md_combat_try_start_attack(MdFightState *fight, MdFighter *f, MdAttackKind kind)
{
    (void)fight;
    if (f == NULL || kind == MD_ATK_NONE) {
        return;
    }
    if (f->attack.phase != MD_PHASE_NONE) {
        return;
    }
    if (f->hit_stun > 0.0f || f->block_stun > 0.0f) {
        return;
    }
    if (f->blocking) {
        return;
    }

    if (kind == MD_ATK_FINISHER) {
        if (f->finisher_meter < MD_FINISHER_METER_MAX) {
            return;
        }
    }

    MdAttackState built;
    if (!md_weapon_build_attack(f->weapon, kind, &built)) {
        return;
    }

    if (kind == MD_ATK_FINISHER) {
        f->finisher_meter = 0.0f;
    }

    f->attack = built;
    f->attack.hit_landed = false;
    f->blocking = false;

    if (f->weapon == MD_WEAPON_CINDER_BOW && kind == MD_ATK_HEAVY) {
        f->attack.phase = MD_PHASE_CHARGE;
        f->attack.phase_timer = 0.0f; /* charge elapsed */
        return;
    }

    f->attack.phase = MD_PHASE_STARTUP;
    f->attack.phase_timer = md_weapon_phase_duration(f->weapon, kind, MD_PHASE_STARTUP);

    if (kind == MD_ATK_FINISHER) {
        Vector3 dir = md_attack_facing_dir(f);
        Vector3 pos = {
            f->position.x + dir.x * 1.2f,
            f->position.y + 1.0f,
            f->position.z + dir.z * 1.2f
        };
        if (fight != NULL) {
            md_combat_push_vfx(fight, MD_VFX_FINISHER, pos, dir, 1.2f, f->ember_team);
        }
    }
}

static void md_combat_enter_active(MdFightState *fight, MdFighter *f)
{
    f->attack.phase = MD_PHASE_ACTIVE;
    f->attack.phase_timer = md_weapon_phase_duration(f->weapon, f->attack.kind, MD_PHASE_ACTIVE);
    f->attack.hit_landed = false;

    if (f->attack.is_projectile) {
        float speed = MD_BOW_LIGHT_SPEED;
        bool heavy = (f->attack.kind == MD_ATK_HEAVY);
        if (heavy) {
            float t = f->attack.damage; /* already scaled on release */
            float u = (t - 7.0f) / (20.0f - 7.0f);
            if (u < 0.0f) {
                u = 0.0f;
            }
            if (u > 1.0f) {
                u = 1.0f;
            }
            speed = MD_BOW_HEAVY_SPEED_MIN + u * (MD_BOW_HEAVY_SPEED_MAX - MD_BOW_HEAVY_SPEED_MIN);
        }
        md_combat_spawn_projectile(fight, f, speed, heavy);
        f->attack.hit_landed = true; /* melee resolve skips */
    }

    if (f->attack.is_aoe && fight != NULL) {
        Vector3 center = md_aoe_center(f);
        Vector3 dir = md_attack_facing_dir(f);
        md_combat_push_vfx(fight, MD_VFX_AOE_RING, center, dir,
                           f->attack.aoe_radius * 0.35f, f->ember_team);
    }
}

static void md_combat_release_bow_charge(MdFightState *fight, MdFighter *f)
{
    float t = f->attack.phase_timer / MD_BOW_MAX_CHARGE;
    if (t < 0.0f) {
        t = 0.0f;
    }
    if (t > 1.0f) {
        t = 1.0f;
    }
    f->attack.damage = 7.0f + t * (20.0f - 7.0f);
    f->attack.knockback = 4.0f + t * 4.0f;
    f->attack.hit_stun = 0.16f + t * 0.18f;
    f->attack.hitstop = 0.06f + t * 0.06f;
    f->attack.shake = 0.12f + t * 0.22f;
    md_combat_enter_active(fight, f);
}

void md_combat_update_attack(MdFightState *fight, MdFighter *f, float dt)
{
    if (f == NULL || f->attack.phase == MD_PHASE_NONE) {
        return;
    }

    /* Bow heavy charge: phase_timer = elapsed. Release when fight sets hit_landed
     * (button up) or when charge hits MD_BOW_MAX_CHARGE. */
    if (f->attack.phase == MD_PHASE_CHARGE) {
        /* Blades-style lunge N/A. Charge tick is owned here; release signaled by hit_landed. */
        if (f->attack.hit_landed) {
            f->attack.hit_landed = false;
            md_combat_release_bow_charge(fight, f);
            return;
        }
        f->attack.phase_timer += dt;
        if (f->attack.phase_timer >= MD_BOW_MAX_CHARGE) {
            f->attack.phase_timer = MD_BOW_MAX_CHARGE;
            md_combat_release_bow_charge(fight, f);
        }
        return;
    }

    /* Ember blades finisher: rush forward during startup. */
    if (f->weapon == MD_WEAPON_EMBER_BLADES && f->attack.kind == MD_ATK_FINISHER &&
        f->attack.phase == MD_PHASE_STARTUP) {
        Vector3 dir = md_attack_facing_dir(f);
        f->velocity.x = dir.x * MD_BLADES_FINISHER_LUNGE;
        f->velocity.z = dir.z * MD_BLADES_FINISHER_LUNGE;
    }

    f->attack.phase_timer -= dt;
    while (f->attack.phase_timer <= 0.0f && f->attack.phase != MD_PHASE_NONE &&
           f->attack.phase != MD_PHASE_CHARGE) {
        float leftover = -f->attack.phase_timer;

        switch (f->attack.phase) {
        case MD_PHASE_STARTUP:
            md_combat_enter_active(fight, f);
            break;
        case MD_PHASE_ACTIVE:
            f->attack.phase = MD_PHASE_RECOVERY;
            f->attack.phase_timer =
                md_weapon_phase_duration(f->weapon, f->attack.kind, MD_PHASE_RECOVERY);
            break;
        case MD_PHASE_RECOVERY:
        default:
            memset(&f->attack, 0, sizeof(f->attack));
            return;
        }

        f->attack.phase_timer -= leftover;
    }
}

static bool md_combat_is_guard_break(const MdFighter *attacker)
{
    return attacker->weapon == MD_WEAPON_MERCURY_SHIELD && attacker->attack.kind == MD_ATK_HEAVY;
}

static bool md_combat_is_pull_finisher(const MdFighter *attacker)
{
    return attacker->weapon == MD_WEAPON_RIFT_GLAIVE && attacker->attack.kind == MD_ATK_FINISHER;
}

static Vector3 md_combat_knockback_dir(const MdFighter *attacker, const MdFighter *defender)
{
    Vector3 dir = md_attack_facing_dir(attacker);

    /* Glaive heavy: push sideways + slight toward arena edge (outward from origin). */
    if (attacker->weapon == MD_WEAPON_RIFT_GLAIVE && attacker->attack.kind == MD_ATK_HEAVY) {
        Vector3 outward = {defender->position.x, 0.0f, defender->position.z};
        float olen = sqrtf(outward.x * outward.x + outward.z * outward.z);
        if (olen > 0.15f) {
            outward.x /= olen;
            outward.z /= olen;
        } else {
            outward = dir;
        }
        /* Prefer a lateral component relative to facing. */
        Vector3 side = {-dir.z, 0.0f, dir.x};
        float side_dot = side.x * (defender->position.x - attacker->position.x) +
                         side.z * (defender->position.z - attacker->position.z);
        if (side_dot < 0.0f) {
            side.x = -side.x;
            side.z = -side.z;
        }
        dir.x = dir.x * 0.35f + side.x * 0.45f + outward.x * 0.35f;
        dir.z = dir.z * 0.35f + side.z * 0.45f + outward.z * 0.35f;
        float len = sqrtf(dir.x * dir.x + dir.z * dir.z);
        if (len > 1e-4f) {
            dir.x /= len;
            dir.z /= len;
        }
    }

    return dir;
}

/* Hush rounds drag: every beat of frozen time stretches. */
static float md_hush_hitstop(const MdFightState *fight, float t)
{
    if (fight != NULL && (fight->hush_round || fight->daily_mod == 3)) {
        t *= 1.5f;
    }
    return t;
}

/* Heavy knockback into a wall segment: splat — extra stun, dead carry, dust. */
static void md_combat_wall_splat(MdFightState *fight, MdFighter *defender)
{
    if (fight == NULL) {
        return;
    }
    float pre_x = defender->velocity.x;
    float pre_z = defender->velocity.z;
    float speed = sqrtf(pre_x * pre_x + pre_z * pre_z);
    if (speed <= MD_SPLAT_SPEED) {
        return;
    }
    const MdArenaDef *arena = md_arena_get(md_arena_clamp_id(fight->arena_id));
    if (arena == NULL) {
        return;
    }
    float px = defender->position.x;
    float pz = defender->position.z;
    float vx = pre_x;
    float vz = pre_z;
    md_arena_resolve_walls(arena, &px, &pz, &vx, &vz, defender->radius);
    if (speed - sqrtf(vx * vx + vz * vz) < MD_SPLAT_MIN_KILL) {
        return; /* grazed the wall, not a splat */
    }

    /* Kill the into-wall carry now so the body drops at the stone. */
    defender->velocity.x = vx;
    defender->velocity.z = vz;
    defender->hit_stun += MD_SPLAT_STUN;

    Vector3 contact = {px, 0.9f, pz};
    Vector3 into = {pre_x / speed, 0.0f, pre_z / speed};
    md_combat_push_vfx(fight, MD_VFX_WALL_SPLAT, contact, into, MD_SPLAT_STRENGTH,
                       defender->ember_team);
    md_input_rumble(fight->rumble_enabled, 0.35f, 0.60f, 0.14f);
}

static void md_combat_apply_damage_hit(MdFightState *fight, MdFighter *attacker, MdFighter *defender,
                                       float damage, float knockback, float hit_stun, float hitstop,
                                       float shake, Vector3 dir, Vector3 contact, bool from_projectile)
{
    attacker->attack.hit_landed = true;

    bool blocked = defender->blocking;
    bool guard_break = !from_projectile && md_combat_is_guard_break(attacker);
    bool is_finisher = (attacker->attack.kind == MD_ATK_FINISHER);
    bool is_heavy = (attacker->attack.kind == MD_ATK_HEAVY ||
                     (from_projectile && knockback > 5.0f));
    bool heavy = is_finisher || is_heavy;

    /* Widen hitstop / shake gaps so light → heavy → finisher stay distinct. */
    if (is_finisher) {
        hitstop *= 1.18f;
        shake *= 1.20f;
    } else if (is_heavy) {
        hitstop *= 1.08f;
        shake *= 1.10f;
    } else {
        hitstop *= 0.95f;
        shake *= 0.92f;
    }

    if (blocked) {
        float block_scale = MD_BLOCK_DAMAGE_SCALE;
        if (defender->block_strength > 0.01f) {
            block_scale = MD_BLOCK_DAMAGE_SCALE / defender->block_strength;
        }
        if (guard_break) {
            block_scale = MD_GUARD_BREAK_BLOCK_SCALE;
        }
        damage *= block_scale;

        if (attacker->attack.kind == MD_ATK_FINISHER) {
            defender->block_stun = MD_FINISHER_BLOCK_STUN;
        } else if (attacker->attack.kind == MD_ATK_HEAVY || (from_projectile && knockback > 5.0f)) {
            defender->block_stun = MD_HEAVY_BLOCK_STUN;
        } else {
            defender->block_stun = MD_LIGHT_BLOCK_STUN;
        }

        if (!from_projectile && attacker->attack.phase == MD_PHASE_ACTIVE) {
            attacker->attack.phase = MD_PHASE_RECOVERY;
            attacker->attack.phase_timer =
                md_weapon_phase_duration(attacker->weapon, attacker->attack.kind, MD_PHASE_RECOVERY) *
                0.85f;
        }

        float block_str = is_finisher ? 1.35f : (heavy ? 1.15f : 0.85f);
        md_combat_push_vfx(fight, MD_VFX_BLOCK_FLASH, contact, dir, block_str, attacker->ember_team);
        md_combat_push_vfx(fight, MD_VFX_SPARK, contact, dir, MD_HIT_SPARK_BLOCK, attacker->ember_team);

        /* Shield (and any high meter_on_block) gains meter on blocked incoming. */
        const MdWeaponDef *ddef = md_weapon_def(defender->weapon);
        md_combat_add_meter(defender, md_combat_meter_gain(fight, ddef->meter_on_block));
    } else {
        defender->hit_stun = hit_stun;
        defender->blocking = false;

        if (md_combat_is_pull_finisher(attacker) && !from_projectile) {
            Vector3 toward = {
                attacker->position.x - defender->position.x,
                0.0f,
                attacker->position.z - defender->position.z
            };
            float len = sqrtf(toward.x * toward.x + toward.z * toward.z);
            if (len > 1e-3f) {
                toward.x = (toward.x / len) * MD_GLAIVE_PULL_SPEED;
                toward.z = (toward.z / len) * MD_GLAIVE_PULL_SPEED;
            } else {
                toward = (Vector3){-dir.x * MD_GLAIVE_PULL_SPEED, 0.0f, -dir.z * MD_GLAIVE_PULL_SPEED};
            }
            defender->velocity.x = toward.x;
            defender->velocity.z = toward.z;
        } else {
            defender->velocity.x += dir.x * knockback;
            defender->velocity.z += dir.z * knockback;
        }

        memset(&defender->attack, 0, sizeof(defender->attack));

        if (heavy) {
            md_combat_wall_splat(fight, defender);
        }

        float spark_str = MD_HIT_SPARK_LIGHT;
        if (is_finisher) {
            spark_str = MD_HIT_SPARK_FINISHER;
        } else if (heavy) {
            spark_str = MD_HIT_SPARK_HEAVY;
        }
        md_combat_push_vfx(fight, MD_VFX_SPARK, contact, dir, spark_str, attacker->ember_team);
    }

    if (fight->rift_run_active && fight->rr_heavy_only && !from_projectile &&
        attacker->attack.kind == MD_ATK_LIGHT) {
        damage = 0.0f;
    }
    if (fight->rift_run_active && fight->rr_sudden && fight->rr_sudden_armed && damage > 0.01f &&
        !blocked) {
        damage = 9999.0f;
    }

    if (fight->rift_run_active && fight->rr_shared_hp) {
        fight->rr_shared_hp_val -= damage;
        if (fight->rr_shared_hp_val < 0.0f) {
            fight->rr_shared_hp_val = 0.0f;
        }
        fight->fighters[MD_FIGHTER_PLAYER].hp = fight->rr_shared_hp_val;
        fight->fighters[MD_FIGHTER_RIVAL].hp = fight->rr_shared_hp_val;
        defender->hp = fight->rr_shared_hp_val;
    } else {
        defender->hp -= damage;
        if (defender->hp < 0.0f) {
            defender->hp = 0.0f;
        }
    }

    /* Attacker meter on dealt hit (including chip). */
    const MdWeaponDef *adef = md_weapon_def(attacker->weapon);
    float meter_gain = adef->meter_on_hit;
    if (attacker->attack.kind == MD_ATK_FINISHER) {
        meter_gain = 0.0f; /* already spent */
    }
    md_combat_add_meter(attacker, md_combat_meter_gain(fight, meter_gain));

    md_audio_play_hit(heavy, blocked, attacker->ember_team);

    float stop = md_hush_hitstop(fight, hitstop);
    fight->hitstop_timer = stop;
    if (blocked) {
        shake *= 0.55f;
        fight->hitstop_timer *= 0.75f;
    }
    if (shake > fight->camera_shake) {
        fight->camera_shake = shake;
    }

    {
        float lo = blocked ? 0.12f : (heavy ? 0.35f : 0.22f);
        float hi = blocked ? 0.20f : (heavy ? 0.55f : 0.40f);
        float dur = blocked ? 0.05f : (heavy ? 0.12f : 0.08f);
        md_input_rumble(fight->rumble_enabled, lo, hi, dur);
    }

    if (defender->hp <= 0.0f && !fight->round_over) {
        fight->ko_fighter = (int)defender->id;
        fight->round_winner = (int)attacker->id;
        fight->round_over = true;
        fight->round_end_timer = MD_ROUND_END_DELAY;
        md_audio_play(MD_SFX_KO);
        md_input_rumble(fight->rumble_enabled, 0.55f, 0.85f, 0.28f);
        /* KO flash — white core respects reduce_flash in vfx draw. */
        md_combat_push_vfx(fight, MD_VFX_BLOCK_FLASH, contact, dir, 1.8f, attacker->ember_team);
        md_combat_push_vfx(fight, MD_VFX_SPARK, contact, dir, 1.7f, attacker->ember_team);
        if (MD_KO_SHAKE > fight->camera_shake) {
            fight->camera_shake = MD_KO_SHAKE;
        }
        fight->hitstop_timer = stop > 0.18f ? stop : 0.18f;
    }
}

static void md_combat_apply_melee_hit(MdFightState *fight, MdFighter *attacker, MdFighter *defender)
{
    Vector3 dir = md_combat_knockback_dir(attacker, defender);
    Vector3 hitbox = attacker->attack.is_aoe ? md_aoe_center(attacker) : md_attack_hitbox_center(attacker);
    Vector3 contact = {
        (hitbox.x + defender->position.x) * 0.5f,
        0.9f,
        (hitbox.z + defender->position.z) * 0.5f
    };

    md_combat_apply_damage_hit(fight, attacker, defender, attacker->attack.damage,
                               attacker->attack.knockback, attacker->attack.hit_stun,
                               attacker->attack.hitstop, attacker->attack.shake, dir, contact, false);
}

void md_combat_resolve_hits(MdFightState *fight)
{
    if (fight == NULL || fight->round_over) {
        return;
    }

    /* Mutual ACTIVE melee → clash (cancel both, no damage). */
    {
        MdFighter *a = &fight->fighters[MD_FIGHTER_PLAYER];
        MdFighter *b = &fight->fighters[MD_FIGHTER_RIVAL];
        bool a_ok = a->attack.phase == MD_PHASE_ACTIVE && !a->attack.is_projectile &&
                    !a->attack.is_aoe && !a->attack.hit_landed;
        bool b_ok = b->attack.phase == MD_PHASE_ACTIVE && !b->attack.is_projectile &&
                    !b->attack.is_aoe && !b->attack.hit_landed;
        if (a_ok && b_ok) {
            Vector3 ca, cb;
            float ra = 0.0f, rb = 0.0f;
            bool ha = md_combat_get_active_hitbox(a, &ca, &ra);
            bool hb = md_combat_get_active_hitbox(b, &cb, &rb);
            if (ha && hb && md_spheres_overlap(ca, ra * 1.05f, cb, rb * 1.05f)) {
                Vector3 mid = {(ca.x + cb.x) * 0.5f, 1.05f, (ca.z + cb.z) * 0.5f};
                Vector3 dir = {cb.x - ca.x, 0.0f, cb.z - ca.z};
                float dlen = sqrtf(dir.x * dir.x + dir.z * dir.z);
                if (dlen > 1e-3f) {
                    dir.x /= dlen;
                    dir.z /= dlen;
                } else {
                    dir = (Vector3){1.0f, 0.0f, 0.0f};
                }

                a->attack.phase = MD_PHASE_RECOVERY;
                a->attack.phase_timer =
                    md_weapon_phase_duration(a->weapon, a->attack.kind, MD_PHASE_RECOVERY) * 0.75f;
                a->attack.hit_landed = true;
                b->attack.phase = MD_PHASE_RECOVERY;
                b->attack.phase_timer =
                    md_weapon_phase_duration(b->weapon, b->attack.kind, MD_PHASE_RECOVERY) * 0.75f;
                b->attack.hit_landed = true;

                /* Small reciprocal push so clash reads as a bounce. */
                a->velocity.x -= dir.x * 3.5f;
                a->velocity.z -= dir.z * 3.5f;
                b->velocity.x += dir.x * 3.5f;
                b->velocity.z += dir.z * 3.5f;

                md_combat_push_vfx(fight, MD_VFX_CLASH, mid, dir, 1.55f, a->ember_team);
                md_combat_push_vfx(fight, MD_VFX_SPARK, mid, dir, 1.2f, a->ember_team);
                md_combat_push_vfx(fight, MD_VFX_SPARK, mid, (Vector3){-dir.x, 0.0f, -dir.z}, 1.2f,
                                   b->ember_team);
                fight->hitstop_timer = md_hush_hitstop(fight, MD_CLASH_HITSTOP);
                if (MD_CLASH_SHAKE > fight->camera_shake) {
                    fight->camera_shake = MD_CLASH_SHAKE;
                }
                md_input_rumble(fight->rumble_enabled, 0.30f, 0.50f, 0.10f);
                return;
            }
        }
    }

    for (int i = 0; i < MD_MAX_FIGHTERS; ++i) {
        MdFighter *attacker = &fight->fighters[i];
        if (attacker->attack.phase != MD_PHASE_ACTIVE || attacker->attack.hit_landed) {
            continue;
        }
        if (attacker->attack.is_projectile) {
            continue;
        }

        MdFighter *defender = &fight->fighters[1 - i];
        Vector3 body = md_fighter_hurt_center(defender);

        if (attacker->attack.is_aoe) {
            Vector3 center = md_aoe_center(attacker);
            float dist = md_xz_dist(center, defender->position);
            if (dist <= attacker->attack.aoe_radius + defender->radius) {
                md_combat_apply_melee_hit(fight, attacker, defender);
                if (fight->round_over) {
                    return;
                }
            }
            continue;
        }

        Vector3 center = md_attack_hitbox_center(attacker);
        float radius = attacker->attack.hitbox_radius;
        if (attacker->id == MD_FIGHTER_PLAYER) {
            radius += md_aim_melee_forgiveness_radius(attacker, defender);
        }
        bool hit = false;
        if (attacker->weapon == MD_WEAPON_RIFT_GLAIVE && !attacker->attack.is_aoe) {
            hit = md_glaive_shaft_hits(attacker, defender, radius);
        } else {
            hit = md_spheres_overlap(center, radius, body, defender->radius);
        }
        if (hit) {
            md_combat_apply_melee_hit(fight, attacker, defender);
            if (fight->round_over) {
                return;
            }
        }
    }
}

void md_combat_update_projectiles(MdFightState *fight, float dt)
{
    if (fight == NULL) {
        return;
    }

    for (int i = 0; i < MD_MAX_PROJECTILES; ++i) {
        MdProjectile *p = &fight->projectiles[i];
        if (!p->alive) {
            continue;
        }

        p->position.x += p->velocity.x * dt;
        p->position.y += p->velocity.y * dt;
        p->position.z += p->velocity.z * dt;
        p->life -= dt;

        if (p->owner == MD_FIGHTER_PLAYER || p->owner == MD_FIGHTER_RIVAL) {
            int enemy_id = 1 - p->owner;
            if (enemy_id >= 0 && enemy_id < MD_MAX_FIGHTERS && !fight->round_over) {
                md_aim_projectile_homing(p, &fight->fighters[enemy_id], dt);
            }
        }

        if (p->life <= 0.0f) {
            p->alive = false;
            continue;
        }

        /* Soft trail while flying. */
        if (((int)(p->life * 60.0f) % 3) == 0) {
            Vector3 dir = p->velocity;
            float len = sqrtf(dir.x * dir.x + dir.z * dir.z);
            if (len > 1e-3f) {
                dir.x /= len;
                dir.z /= len;
            }
            md_combat_push_vfx(fight, MD_VFX_PROJECTILE_TRAIL, p->position, dir, 0.35f, p->ember);
        }

        if (fight->round_over) {
            continue;
        }

        int enemy_id = 1 - p->owner;
        if (enemy_id < 0 || enemy_id >= MD_MAX_FIGHTERS) {
            continue;
        }
        MdFighter *defender = &fight->fighters[enemy_id];
        MdFighter *attacker = &fight->fighters[p->owner];
        Vector3 body = md_fighter_hurt_center(defender);

        if (md_spheres_overlap(p->position, p->radius, body, defender->radius)) {
            Vector3 dir = {p->velocity.x, 0.0f, p->velocity.z};
            float len = sqrtf(dir.x * dir.x + dir.z * dir.z);
            if (len > 1e-3f) {
                dir.x /= len;
                dir.z /= len;
            } else {
                dir = md_attack_facing_dir(attacker);
            }
            Vector3 contact = {
                (p->position.x + defender->position.x) * 0.5f,
                0.9f,
                (p->position.z + defender->position.z) * 0.5f
            };

            /* Temporarily stamp attack kind for meter / block stun heuristics. */
            MdAttackKind saved_kind = attacker->attack.kind;
            bool saved_landed = attacker->attack.hit_landed;
            attacker->attack.kind = p->heavy ? MD_ATK_HEAVY : MD_ATK_LIGHT;
            attacker->attack.hit_landed = false;

            float hitstop = p->heavy ? 0.10f : 0.05f;
            float shake = p->heavy ? 0.28f : 0.10f;
            md_combat_apply_damage_hit(fight, attacker, defender, p->damage, p->knockback,
                                       p->hit_stun, hitstop, shake, dir, contact, true);

            attacker->attack.kind = saved_kind;
            attacker->attack.hit_landed = saved_landed;
            p->alive = false;

            if (fight->round_over) {
                return;
            }
        }
    }
}
