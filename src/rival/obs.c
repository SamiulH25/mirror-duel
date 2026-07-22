#include "rival/obs.h"

#include "raymath.h"
#include "weapons/weapons.h"

#include <math.h>
#include <string.h>

static float md_clampf(float v, float lo, float hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static void md_one_hot(float *dst, int n, int index)
{
    for (int i = 0; i < n; ++i) {
        dst[i] = 0.0f;
    }
    if (index >= 0 && index < n) {
        dst[index] = 1.0f;
    }
}

static int md_phase_index(MdAttackPhase p)
{
    switch (p) {
    case MD_PHASE_STARTUP:
        return 1;
    case MD_PHASE_ACTIVE:
        return 2;
    case MD_PHASE_RECOVERY:
        return 3;
    case MD_PHASE_CHARGE:
        return 4;
    case MD_PHASE_NONE:
    default:
        return 0;
    }
}

float md_obs_fighter_dist(const MdFighter *a, const MdFighter *b)
{
    if (a == NULL || b == NULL) {
        return 0.0f;
    }
    float dx = b->position.x - a->position.x;
    float dz = b->position.z - a->position.z;
    return sqrtf(dx * dx + dz * dz);
}

float md_obs_weapon_light_reach(MdWeaponId weapon)
{
    weapon = md_weapon_clamp(weapon);
    /* Obs reach uses archetype bands so rival nets stay stable when catalog grows.
     * Mapping (md_weapon_obs_archetype):
     *   MELEE_PRESSURE — blades, pile driver
     *   POLEARM        — glaive, arc emitter
     *   RANGED         — bow, autocannon, scattergun, micro-missile
     *   SHIELD         — mercury shield */
    switch (md_weapon_obs_archetype(weapon)) {
    case MD_WPN_OBS_POLEARM:
        return 2.9f;
    case MD_WPN_OBS_RANGED:
        return 9.0f;
    case MD_WPN_OBS_SHIELD:
        return 1.75f;
    case MD_WPN_OBS_MELEE_PRESSURE:
    default:
        return 1.8f;
    }
}

float md_obs_weapon_heavy_reach(MdWeaponId weapon)
{
    weapon = md_weapon_clamp(weapon);
    switch (md_weapon_obs_archetype(weapon)) {
    case MD_WPN_OBS_POLEARM:
        return 3.1f;
    case MD_WPN_OBS_RANGED:
        return 10.0f;
    case MD_WPN_OBS_SHIELD:
        return 2.15f;
    case MD_WPN_OBS_MELEE_PRESSURE:
    default:
        return 2.3f;
    }
}

void md_obs_build(const MdFightState *fight, const MdFighter *self, const MdFighter *opp,
                  float out[MD_NN_INPUT])
{
    memset(out, 0, sizeof(float) * MD_NN_INPUT);
    if (fight == NULL || self == NULL || opp == NULL) {
        return;
    }

    float arena = fight->arena_radius > 1.0f ? fight->arena_radius : MD_ARENA_RADIUS;
    float inv_a = 1.0f / arena;

    float dx = opp->position.x - self->position.x;
    float dz = opp->position.z - self->position.z;
    float dist = sqrtf(dx * dx + dz * dz);
    float inv_d = (dist > 1e-3f) ? (1.0f / dist) : 0.0f;

    float rel_x = dx * inv_a;
    float rel_z = dz * inv_a;
    float rel_vx = (opp->velocity.x - self->velocity.x) / 22.0f;
    float rel_vz = (opp->velocity.z - self->velocity.z) / 22.0f;

    float self_r = sqrtf(self->position.x * self->position.x + self->position.z * self->position.z);
    float edge_clear = md_clampf(1.0f - (self_r * inv_a), 0.0f, 1.0f);
    float edge_danger = md_clampf((self_r - (arena - 3.5f)) / 3.5f, 0.0f, 1.0f);
    float outward_x = 0.0f;
    float outward_z = 0.0f;
    if (self_r > 1e-3f) {
        outward_x = self->position.x / self_r;
        outward_z = self->position.z / self_r;
    }

    /* Ego-frame bearing: forward = facing, right = perpendicular. */
    float fx = cosf(self->facing_yaw);
    float fz = sinf(self->facing_yaw);
    float rx = -fz;
    float rz = fx;
    float bearing_fwd = (dx * fx + dz * fz) * inv_d; /* 1 = opp dead ahead */
    float bearing_right = (dx * rx + dz * rz) * inv_d;

    float light_r = md_obs_weapon_light_reach(self->weapon);
    float heavy_r = md_obs_weapon_heavy_reach(self->weapon);
    float in_light = (dist <= light_r + self->radius + opp->radius) ? 1.0f : 0.0f;
    float in_heavy = (dist <= heavy_r + self->radius + opp->radius) ? 1.0f : 0.0f;
    float too_far = (dist > heavy_r + 2.5f) ? 1.0f : 0.0f;
    float opp_swinging =
        (opp->attack.phase == MD_PHASE_STARTUP || opp->attack.phase == MD_PHASE_ACTIVE) ? 1.0f
                                                                                         : 0.0f;

    int i = 0;
    /* 0-5 spatial */
    out[i++] = md_clampf(rel_x, -1.5f, 1.5f);
    out[i++] = md_clampf(rel_z, -1.5f, 1.5f);
    out[i++] = md_clampf(rel_vx, -1.5f, 1.5f);
    out[i++] = md_clampf(rel_vz, -1.5f, 1.5f);
    out[i++] = md_clampf(dist / arena, 0.0f, 1.5f);
    out[i++] = edge_clear;
    /* 6-9 facing + ego bearing to opponent (the "why I'm attacking" cue) */
    out[i++] = fx;
    out[i++] = fz;
    out[i++] = md_clampf(bearing_fwd, -1.0f, 1.0f);
    out[i++] = md_clampf(bearing_right, -1.0f, 1.0f);
    /* 10-15 vitals / resources */
    out[i++] = self->hp / (self->hp_max > 1.0f ? self->hp_max : 100.0f);
    out[i++] = opp->hp / (opp->hp_max > 1.0f ? opp->hp_max : 100.0f);
    out[i++] = md_clampf(self->dash_cooldown / 0.7f, 0.0f, 1.0f);
    out[i++] = md_clampf(self->finisher_meter / MD_FINISHER_METER_MAX, 0.0f, 1.0f);
    out[i++] = self->blocking ? 1.0f : 0.0f;
    out[i++] = opp->blocking ? 1.0f : 0.0f;
    /* 16-19 range / threat flags */
    out[i++] = in_light;
    out[i++] = in_heavy;
    out[i++] = too_far;
    out[i++] = opp_swinging;
    /* 20-21 edge geometry */
    out[i++] = edge_danger;
    out[i++] = md_clampf(outward_x, -1.0f, 1.0f);
    /* 22 */
    out[i++] = md_clampf(outward_z, -1.0f, 1.0f);
    /* 23-27 self phase */
    float phase_self[5];
    md_one_hot(phase_self, 5, md_phase_index(self->attack.phase));
    for (int k = 0; k < 5; ++k) {
        out[i++] = phase_self[k];
    }
    /* 28-32 opp phase */
    float phase_opp[5];
    md_one_hot(phase_opp, 5, md_phase_index(opp->attack.phase));
    for (int k = 0; k < 5; ++k) {
        out[i++] = phase_opp[k];
    }
    /* 33-36 weapon — legacy 4-class one-hot via explicit archetype map */
    float weapon[MD_WEAPON_LEGACY_COUNT];
    md_one_hot(weapon, MD_WEAPON_LEGACY_COUNT, md_weapon_obs_one_hot_index(self->weapon));
    for (int k = 0; k < MD_WEAPON_LEGACY_COUNT; ++k) {
        out[i++] = weapon[k];
    }
    /* 37-39 stun + incoming bolt flag */
    out[i++] = md_clampf(self->hit_stun / 0.4f, 0.0f, 1.0f);
    out[i++] = md_clampf(opp->hit_stun / 0.4f, 0.0f, 1.0f);
    {
        float incoming = 0.0f;
        for (int p = 0; p < MD_MAX_PROJECTILES; ++p) {
            const MdProjectile *pr = &fight->projectiles[p];
            if (!pr->alive || pr->owner != (int)opp->id) {
                continue;
            }
            float pdx = pr->position.x - self->position.x;
            float pdz = pr->position.z - self->position.z;
            if (pdx * pdx + pdz * pdz < 64.0f) {
                incoming = 1.0f;
                break;
            }
        }
        out[i++] = incoming;
    }
    /* 40-41 RF2 Hard-Swap timing — imprint can learn panic / open-frame later */
    {
        float open01 = 0.0f;
        float active_hp = 0.0f;
        if (fight->hard_swap_enabled && self->id == MD_FIGHTER_PLAYER) {
            float max_o = fight->hard_swap_open_max > 0.05f ? fight->hard_swap_open_max
                                                            : MD_HARD_SWAP_OPEN_DUR;
            open01 = md_clampf(fight->hard_swap_open / max_o, 0.0f, 1.0f);
            active_hp = (fight->active_hardpoint == 1) ? 1.0f : 0.0f;
        } else if (fight->hard_swap_enabled && opp->id == MD_FIGHTER_PLAYER) {
            /* Rival observing player: open-frame on opp is the punish cue. */
            float max_o = fight->hard_swap_open_max > 0.05f ? fight->hard_swap_open_max
                                                            : MD_HARD_SWAP_OPEN_DUR;
            open01 = md_clampf(fight->hard_swap_open / max_o, 0.0f, 1.0f);
            active_hp = (fight->active_hardpoint == 1) ? 1.0f : 0.0f;
        }
        out[i++] = open01;
        out[i++] = active_hp;
    }

    while (i < MD_NN_INPUT) {
        out[i++] = 0.0f;
    }
}

int md_obs_encode_move(Vector2 move)
{
    float len = Vector2Length(move);
    if (len < 0.25f) {
        return 0;
    }
    float ang = atan2f(move.y, move.x);
    float deg = ang * (180.0f / 3.14159265f);
    if (deg < 0.0f) {
        deg += 360.0f;
    }
    int sector = (int)floorf((deg + 22.5f) / 45.0f) % 8;
    static const int map[8] = {3, 2, 1, 8, 7, 6, 5, 4};
    return map[sector];
}

int md_obs_encode_button(const MdIntent *intent)
{
    if (intent == NULL) {
        return MD_BTN_NONE;
    }
    if (intent->hard_swap) {
        return MD_BTN_HARD_SWAP;
    }
    if (intent->finisher) {
        return MD_BTN_FINISHER;
    }
    if (intent->light) {
        return MD_BTN_LIGHT;
    }
    if (intent->heavy || intent->heavy_held) {
        return MD_BTN_HEAVY;
    }
    if (intent->dash) {
        return MD_BTN_DASH;
    }
    if (intent->block) {
        return MD_BTN_BLOCK;
    }
    return MD_BTN_NONE;
}

void md_obs_decode_intent(int move_cls, int btn_cls, MdIntent *out)
{
    memset(out, 0, sizeof(*out));
    if (out == NULL) {
        return;
    }

    static const Vector2 dirs[9] = {
        {0.0f, 0.0f}, {0.0f, 1.0f}, {0.7071f, 0.7071f}, {1.0f, 0.0f}, {0.7071f, -0.7071f},
        {0.0f, -1.0f}, {-0.7071f, -0.7071f}, {-1.0f, 0.0f}, {-0.7071f, 0.7071f},
    };
    if (move_cls < 0 || move_cls > 8) {
        move_cls = 0;
    }
    out->move = dirs[move_cls];

    switch (btn_cls) {
    case MD_BTN_LIGHT:
        out->light = true;
        break;
    case MD_BTN_HEAVY:
        out->heavy = true;
        out->heavy_held = true;
        break;
    case MD_BTN_DASH:
        out->dash = true;
        break;
    case MD_BTN_BLOCK:
        out->block = true;
        break;
    case MD_BTN_FINISHER:
        out->finisher = true;
        break;
    case MD_BTN_HARD_SWAP:
        out->hard_swap = true;
        break;
    default:
        break;
    }
}
