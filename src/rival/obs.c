#include "rival/obs.h"

#include "raymath.h"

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

void md_obs_build(const MdFightState *fight, const MdFighter *self, const MdFighter *opp,
                  float out[MD_NN_INPUT])
{
    memset(out, 0, sizeof(float) * MD_NN_INPUT);
    if (fight == NULL || self == NULL || opp == NULL) {
        return;
    }

    float arena = fight->arena_radius > 1.0f ? fight->arena_radius : MD_ARENA_RADIUS;
    float inv_a = 1.0f / arena;

    float rel_x = (opp->position.x - self->position.x) * inv_a;
    float rel_z = (opp->position.z - self->position.z) * inv_a;
    float rel_vx = (opp->velocity.x - self->velocity.x) / 22.0f;
    float rel_vz = (opp->velocity.z - self->velocity.z) / 22.0f;

    float dist = sqrtf(rel_x * rel_x + rel_z * rel_z);
    float self_r = sqrtf(self->position.x * self->position.x + self->position.z * self->position.z);
    float edge = md_clampf(1.0f - (self_r * inv_a), -1.0f, 1.0f);

    int i = 0;
    out[i++] = md_clampf(rel_x, -1.5f, 1.5f);
    out[i++] = md_clampf(rel_z, -1.5f, 1.5f);
    out[i++] = md_clampf(rel_vx, -1.5f, 1.5f);
    out[i++] = md_clampf(rel_vz, -1.5f, 1.5f);
    out[i++] = md_clampf(dist, 0.0f, 1.5f);
    out[i++] = edge;
    out[i++] = sinf(self->facing_yaw);
    out[i++] = cosf(self->facing_yaw);
    out[i++] = sinf(opp->facing_yaw);
    out[i++] = cosf(opp->facing_yaw);
    out[i++] = self->hp / (self->hp_max > 1.0f ? self->hp_max : 100.0f);
    out[i++] = opp->hp / (opp->hp_max > 1.0f ? opp->hp_max : 100.0f);
    out[i++] = md_clampf(self->dash_cooldown / 0.7f, 0.0f, 1.0f);
    out[i++] = md_clampf(self->dash_timer / 0.2f, 0.0f, 1.0f);
    out[i++] = md_clampf(self->finisher_meter / MD_FINISHER_METER_MAX, 0.0f, 1.0f);
    out[i++] = self->blocking ? 1.0f : 0.0f;
    out[i++] = md_clampf(self->hit_stun / 0.4f, 0.0f, 1.0f);
    out[i++] = md_clampf(opp->hit_stun / 0.4f, 0.0f, 1.0f);

    /* Self attack phase one-hot (5). */
    float phase_self[5];
    md_one_hot(phase_self, 5, md_phase_index(self->attack.phase));
    for (int k = 0; k < 5; ++k) {
        out[i++] = phase_self[k];
    }
    /* Opp attack phase one-hot (5). */
    float phase_opp[5];
    md_one_hot(phase_opp, 5, md_phase_index(opp->attack.phase));
    for (int k = 0; k < 5; ++k) {
        out[i++] = phase_opp[k];
    }
    /* Weapon one-hot (4). */
    float weapon[4];
    md_one_hot(weapon, 4, (int)self->weapon);
    for (int k = 0; k < 4; ++k) {
        out[i++] = weapon[k];
    }

    /* Nearest incoming projectile from opp (or zeros). */
    float best_d = 1e9f;
    float px = 0.0f, pz = 0.0f, pvx = 0.0f, pvz = 0.0f, alive = 0.0f;
    for (int p = 0; p < MD_MAX_PROJECTILES; ++p) {
        const MdProjectile *pr = &fight->projectiles[p];
        if (!pr->alive || pr->owner != (int)opp->id) {
            continue;
        }
        float dx = pr->position.x - self->position.x;
        float dz = pr->position.z - self->position.z;
        float d = dx * dx + dz * dz;
        if (d < best_d) {
            best_d = d;
            px = dx * inv_a;
            pz = dz * inv_a;
            pvx = pr->velocity.x / 28.0f;
            pvz = pr->velocity.z / 28.0f;
            alive = 1.0f;
        }
    }
    out[i++] = md_clampf(px, -1.5f, 1.5f);
    out[i++] = md_clampf(pz, -1.5f, 1.5f);
    out[i++] = md_clampf(pvx, -1.5f, 1.5f);
    out[i++] = md_clampf(pvz, -1.5f, 1.5f);
    out[i++] = alive;

    /* Pad / assert: should be exactly MD_NN_INPUT (40).
     * 18 scalars + 5 + 5 + 4 + 5 = 37... need 3 more. */
    out[i++] = md_clampf(opp->finisher_meter / MD_FINISHER_METER_MAX, 0.0f, 1.0f);
    out[i++] = opp->blocking ? 1.0f : 0.0f;
    out[i++] = (self->attack.kind == MD_ATK_HEAVY) ? 1.0f : 0.0f;

    /* If we somehow under/overflow, zero-fill rest safely. */
    while (i < MD_NN_INPUT) {
        out[i++] = 0.0f;
    }
}

int md_obs_encode_move(Vector2 move)
{
    float len = Vector2Length(move);
    if (len < 0.25f) {
        return 0; /* idle */
    }
    float ang = atan2f(move.y, move.x); /* -pi..pi, 0 = +X */
    /* 8 sectors centered on axis-aligned and diagonal dirs. */
    float deg = ang * (180.0f / 3.14159265f);
    if (deg < 0.0f) {
        deg += 360.0f;
    }
    /* Map: 0°=+X(E)=3, 45°=NE=2, 90°=+Z(N in our move.y? wait)
     * move.x = world X, move.y = world Z.
     * atan2(z,x): 0 = +X, +90 = +Z, 180 = -X, -90/+270 = -Z.
     * Classes: 1=+Z(N), 2=+X+Z(NE), 3=+X(E), 4=+X-Z(SE), 5=-Z(S), 6=-X-Z(SW), 7=-X(W), 8=-X+Z(NW)
     */
    int sector = (int)floorf((deg + 22.5f) / 45.0f) % 8;
    /* sector 0 => around 0° = +X = E = class 3 */
    static const int map[8] = {3, 2, 1, 8, 7, 6, 5, 4};
    return map[sector];
}

int md_obs_encode_button(const MdIntent *intent)
{
    if (intent == NULL) {
        return MD_BTN_NONE;
    }
    /* Priority: finisher > light/heavy press > dash > block hold > none.
     * heavy_held alone (bow charge) counts as heavy. */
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

    /* Class -> unit vector (x,z stored in Vector2). */
    static const Vector2 dirs[9] = {
        {0.0f, 0.0f},   /* idle */
        {0.0f, 1.0f},   /* +Z */
        {0.7071f, 0.7071f},
        {1.0f, 0.0f},   /* +X */
        {0.7071f, -0.7071f},
        {0.0f, -1.0f},  /* -Z */
        {-0.7071f, -0.7071f},
        {-1.0f, 0.0f},  /* -X */
        {-0.7071f, 0.7071f},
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
    case MD_BTN_NONE:
    default:
        break;
    }
}
