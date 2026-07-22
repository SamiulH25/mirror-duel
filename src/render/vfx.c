#include "render/vfx.h"

#include "fight/combat.h"
#include "render/palette.h"

#include "raylib.h"
#include "raymath.h"

#include <math.h>
#include <stddef.h>

/* Match md_render_init camera so shake never permanently drifts. */
#define MD_CAM_BASE_X 0.0f
#define MD_CAM_BASE_Y 26.0f
#define MD_CAM_BASE_Z 20.0f
#define MD_CAM_BASE_FOVY 38.0f

/* Action cam: follow player-biased focus with smooth lag; punch in on dash. */
#define MD_ACTION_FOLLOW 4.0f
#define MD_ACTION_POS_FOLLOW 3.2f
#define MD_ACTION_PLAYER_BIAS 0.72f
#define MD_ACTION_TRACK 0.55f /* how much focus pulls camera XY */
#define MD_ACTION_DASH_ZOOM_IN 14.0f
#define MD_ACTION_DASH_ZOOM_OUT 4.0f
#define MD_ACTION_DASH_ZOOM_MAX 0.55f
#define MD_ACTION_LAND_SETTLE 0.22f /* brief Y dip after dash ends */
#define MD_ACTION_MASS_CAM_SCALE 0.40f
#define MD_ACTION_LEG_CAM_SCALE 0.16f

#define MD_REACH_LIGHT 1.8f
#define MD_REACH_HEAVY 2.3f

/* Expected max remaining-life windows for fade (combat owns spawn life). */
#define MD_VFX_LIFE_SPARK 0.40f
#define MD_VFX_LIFE_SLASH 0.30f
#define MD_VFX_LIFE_BLOCK 0.42f
#define MD_VFX_LIFE_CLASH 0.45f
#define MD_VFX_LIFE_TRAIL 0.28f
#define MD_VFX_LIFE_FINISHER 0.65f
#define MD_VFX_LIFE_AOE 0.55f
#define MD_VFX_LIFE_FIELD_STRIP 0.55f

static Vector3 s_cam_base_pos;
static Vector3 s_cam_base_target;
static int s_cam_base_ready;
static Vector3 s_action_target;
static Vector3 s_action_pos;
static float s_action_dash_zoom;
static float s_action_land_settle;
static int s_action_ready;
static float s_action_was_dashing;

static Color md_vfx_team_hot(bool ember)
{
    /* Hot-trace amber vs cold-copy steel — metal/heat, not energy neon. */
    return ember ? MD_COL_HOT_HI : MD_COL_COLD_HI;
}

static Color md_vfx_team_core(bool ember)
{
    return ember ? MD_COL_RUST : MD_COL_STEEL;
}

static float md_vfx_clampf(float v, float lo, float hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static Vector3 md_vfx_dir_or_forward(Vector3 dir)
{
    float len_sq = dir.x * dir.x + dir.y * dir.y + dir.z * dir.z;
    if (len_sq < 1e-6f) {
        return (Vector3){1.0f, 0.0f, 0.0f};
    }
    float inv = 1.0f / sqrtf(len_sq);
    return (Vector3){dir.x * inv, dir.y * inv, dir.z * inv};
}

static float md_vfx_life01(const MdVfxEvent *e, float window)
{
    if (window < 0.05f) {
        window = 0.05f;
    }
    return md_vfx_clampf(e->life / window, 0.0f, 1.0f);
}

/* Weak fallback so vfx links before combat.c lands; strong def wins. */
__attribute__((weak)) bool md_combat_get_active_hitbox(const MdFighter *f, Vector3 *out_center,
                                                       float *out_radius)
{
    if (f == NULL || f->attack.phase != MD_PHASE_ACTIVE) {
        return false;
    }

    float reach = f->attack.reach;
    if (reach <= 0.05f) {
        reach = (f->attack.kind == MD_ATK_HEAVY) ? MD_REACH_HEAVY : MD_REACH_LIGHT;
    }

    float body_r = (f->radius > 0.05f) ? f->radius : 0.55f;
    float fx = cosf(f->facing_yaw);
    float fz = sinf(f->facing_yaw);
    float mid = body_r + reach * 0.55f;

    if (out_center != NULL) {
        *out_center = (Vector3){f->position.x + fx * mid, f->position.y + 1.05f,
                                f->position.z + fz * mid};
    }
    if (out_radius != NULL) {
        *out_radius = reach * 0.42f;
    }
    return true;
}

static void md_vfx_draw_dust_puff(Vector3 pos, float radius, float fade, float strength)
{
    Vector3 ground = {pos.x, 0.05f, pos.z};
    Color dust = MD_COL_MUD;
    Color grit = MD_COL_STONE;
    float r0 = radius * strength * (0.55f + 0.45f * (1.0f - fade));
    DrawCircle3D(ground, r0, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(dust, 0.42f * fade));
    DrawCircle3D(ground, r0 * 0.72f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(grit, 0.28f * fade));
    Vector3 puff = {pos.x, 0.18f + fade * 0.12f, pos.z};
    DrawSphere(puff, radius * 0.22f * fade, Fade(dust, 0.18f * fade));
}

static void md_vfx_draw_spark(const MdVfxEvent *e, float life01)
{
    Color spark = MD_COL_HOT_HI;
    Color core = MD_COL_RUST;
    Color steel = MD_COL_STEEL;
    float s = md_vfx_clampf(e->strength, 0.35f, 2.5f);
    float fade = life01;
    Vector3 n = md_vfx_dir_or_forward(e->direction);
    Vector3 pos = e->position;
    pos.y += 0.15f;

    DrawSphere(pos, 0.10f * s * fade, Fade(steel, 0.85f * fade));
    DrawSphere(pos, 0.16f * s * fade, Fade(core, 0.75f * fade));

    int rays = (s > 1.1f) ? 7 : 5;
    for (int i = 0; i < rays; i++) {
        float a = (float)i * (2.0f * PI / (float)rays) + e->life * 11.0f;
        float px = cosf(a);
        float pz = sinf(a);
        Vector3 tip = {pos.x + (n.x * 0.35f + px * 0.55f) * s * fade,
                       pos.y + 0.10f + fabsf(sinf(a * 1.7f)) * 0.22f * s,
                       pos.z + (n.z * 0.35f + pz * 0.55f) * s * fade};
        DrawLine3D(pos, tip, Fade(spark, 0.78f * fade));
        DrawSphere(tip, 0.035f * s * fade, Fade(core, 0.70f * fade));
    }

    md_vfx_draw_dust_puff(e->position, 0.55f + s * 0.18f, fade, s);
}

static void md_vfx_draw_slash(const MdVfxEvent *e, float life01)
{
    float s = md_vfx_clampf(e->strength, 0.4f, 2.2f);
    float fade = life01;
    Vector3 fwd = md_vfx_dir_or_forward(e->direction);
    Vector3 pos = e->position;
    pos.y += 0.85f;

    md_vfx_draw_dust_puff(pos, 0.45f + s * 0.15f, fade, s);

    Vector3 side = {-fwd.z, 0.0f, fwd.x};
    for (int i = -2; i <= 2; i++) {
        float t = (float)i / 2.0f;
        Vector3 p = {pos.x + fwd.x * t * 0.55f * s + side.x * t * 0.35f * s, pos.y + 0.08f,
                     pos.z + fwd.z * t * 0.55f * s + side.z * t * 0.35f * s};
        DrawSphere(p, 0.04f * s * fade, Fade(MD_COL_HOT, 0.55f * fade));
        DrawLine3D(pos, p, Fade(MD_COL_STEEL, 0.35f * fade));
    }
}

static void md_vfx_draw_block_flash(const MdVfxEvent *e, float life01, float flash_mul)
{
    float s = md_vfx_clampf(e->strength, 0.4f, 2.2f);
    float fade = life01;
    float wa = flash_mul;
    Vector3 pos = e->position;
    pos.y += 1.0f;
    Vector3 n = md_vfx_dir_or_forward(e->direction);
    Color tint = md_vfx_team_hot(e->ember);

    DrawSphere(pos, 0.40f * s * fade, Fade(WHITE, 0.55f * fade * wa));
    DrawSphere(pos, 0.62f * s * fade, Fade(MD_COL_STEEL, 0.28f * fade * wa));
    DrawSphere(pos, 0.78f * s * fade, Fade(tint, 0.22f * fade));
    DrawCircle3D(pos, 0.82f * s * fade, (Vector3){n.z, 0.0f, -n.x}, 90.0f,
                 Fade(WHITE, 0.78f * fade * wa));
    DrawCircle3D(pos, 1.00f * s * fade, (Vector3){n.z, 0.0f, -n.x}, 90.0f,
                 Fade(tint, 0.45f * fade));
    /* Shield face — short spokes so block reads vs hit sparks. */
    for (int i = 0; i < 6; i++) {
        float a = (float)i * (PI / 3.0f) + e->life * 8.0f;
        Vector3 tip = {pos.x + cosf(a) * 0.95f * s * fade, pos.y + 0.08f,
                       pos.z + sinf(a) * 0.95f * s * fade};
        DrawLine3D(pos, tip, Fade(WHITE, 0.55f * fade * wa));
    }
}

static void md_vfx_draw_clash(const MdVfxEvent *e, float life01, float flash_mul)
{
    float s = md_vfx_clampf(e->strength, 0.6f, 3.0f);
    float fade = life01;
    float wa = flash_mul;
    Vector3 pos = e->position;
    pos.y += 1.0f;

    /* Metal flash — brief white core, no energy bloom. */
    DrawSphere(pos, 0.24f * s * fade, Fade(WHITE, 0.82f * fade * wa));
    DrawSphere(pos, 0.42f * s * fade, Fade(MD_COL_STEEL, 0.45f * fade));
    DrawCircle3D(pos, 0.55f * s * fade, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_RIM, 0.55f * fade * wa));

    int sparks = (s > 1.4f) ? 8 : 6;
    for (int i = 0; i < sparks; i++) {
        float a = (float)i * (2.0f * PI / (float)sparks) + e->life * 14.0f;
        float len = (0.55f + (1.0f - fade) * 0.45f) * s;
        Vector3 tip = {pos.x + cosf(a) * len, pos.y + sinf(a * 2.0f) * 0.18f * s,
                       pos.z + sinf(a) * len};
        Color c = (i & 1) ? MD_COL_HOT_HI : MD_COL_STEEL;
        DrawLine3D(pos, tip, Fade(c, 0.82f * fade));
        DrawSphere(tip, 0.05f * s * fade, Fade(MD_COL_RUST, 0.72f * fade));
    }

    md_vfx_draw_dust_puff(e->position, 0.50f + s * 0.12f, fade, s * 0.85f);
}

/* Small sparks drifting along travel direction (projectile trail event). */
static void md_vfx_draw_projectile_trail(const MdVfxEvent *e, float life01)
{
    Color hot = md_vfx_team_hot(e->ember);
    Color core = md_vfx_team_core(e->ember);
    float s = md_vfx_clampf(e->strength, 0.3f, 2.0f);
    float fade = life01;
    Vector3 fwd = md_vfx_dir_or_forward(e->direction);
    Vector3 pos = e->position;
    if (pos.y < 0.4f) {
        pos.y = 0.85f;
    }

    DrawSphere(pos, 0.08f * s * fade, Fade(core, 0.80f * fade));
    DrawSphere(pos, 0.16f * s * fade, Fade(hot, 0.30f * fade));

    for (int i = 0; i < 5; i++) {
        float t = ((float)i + 0.35f) / 5.0f;
        float wobble = sinf(e->life * 18.0f + (float)i * 1.7f) * 0.12f * s;
        Vector3 side = {-fwd.z, 0.0f, fwd.x};
        Vector3 p = {pos.x - fwd.x * t * 0.85f * s + side.x * wobble,
                     pos.y + 0.05f + (1.0f - t) * 0.08f,
                     pos.z - fwd.z * t * 0.85f * s + side.z * wobble};
        float spark_r = 0.04f * s * fade * (1.0f - t * 0.55f);
        DrawSphere(p, spark_r, Fade(hot, 0.70f * fade * (1.0f - t * 0.4f)));
        DrawLine3D(pos, p, Fade(core, 0.35f * fade));
    }
}

/* Big expanding flash — spectacle for finisher impact. */
static void md_vfx_draw_finisher(const MdVfxEvent *e, float life01, float flash_mul)
{
    Color hot = md_vfx_team_hot(e->ember);
    Color core = md_vfx_team_core(e->ember);
    float s = md_vfx_clampf(e->strength, 0.7f, 3.0f);
    float fade = life01;
    float grow = 1.0f - fade; /* expands as life drains */
    float wa = flash_mul;
    Vector3 pos = e->position;
    pos.y += 1.15f;

    float core_r = (0.45f + grow * 2.4f) * s;
    float glow_r = (0.85f + grow * 3.6f) * s;
    float outer_r = (1.35f + grow * 4.8f) * s;

    DrawSphere(pos, core_r * 0.35f, Fade(WHITE, 0.90f * fade * wa));
    DrawSphere(pos, core_r * 0.70f, Fade(core, 0.75f * fade));
    DrawSphere(pos, glow_r, Fade(hot, 0.28f * fade));
    DrawSphere(pos, outer_r, Fade(hot, 0.10f * fade));

    /* Radial spokes. */
    for (int i = 0; i < 12; i++) {
        float a = (float)i * (2.0f * PI / 12.0f) + grow * 1.2f;
        float len = (1.2f + grow * 3.2f) * s;
        Vector3 tip = {pos.x + cosf(a) * len, pos.y + sinf(a * 3.0f) * 0.45f * s * fade,
                       pos.z + sinf(a) * len};
        DrawLine3D(pos, tip, Fade(hot, 0.85f * fade));
        DrawSphere(tip, 0.10f * s * fade, Fade(core, 0.70f * fade));
    }

    /* Vertical column for silhouette punch. */
    Vector3 loft = {pos.x, pos.y + (1.5f + grow * 2.5f) * s, pos.z};
    DrawCylinderEx(pos, loft, 0.35f * s * fade, 0.02f, 10, Fade(core, 0.45f * fade));
    DrawCircle3D((Vector3){pos.x, 0.06f, pos.z}, (1.0f + grow * 3.5f) * s,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(hot, 0.55f * fade));
}

/* RF2 Hard-Swap field strip — military open-frame, not magic bloom. */
static void md_vfx_draw_field_strip(const MdVfxEvent *e, float life01)
{
    float fade = life01;
    float s = md_vfx_clampf(e->strength, 0.5f, 1.6f);
    Vector3 pos = e->position;
    Color steel = MD_COL_STEEL;
    Color amber = MD_COL_HOT;
    Color bolt = MD_COL_HOT_HI;
    Color olive = MD_COL_OLIVE;

    /* Service stencil on the deck — rectangular Corps mark, not a rune. */
    float half = (0.55f + (1.0f - fade) * 0.35f) * s;
    Vector3 c = {pos.x, 0.05f, pos.z};
    DrawLine3D((Vector3){c.x - half, c.y, c.z - half * 0.55f},
               (Vector3){c.x + half, c.y, c.z - half * 0.55f}, Fade(olive, 0.75f * fade));
    DrawLine3D((Vector3){c.x + half, c.y, c.z - half * 0.55f},
               (Vector3){c.x + half, c.y, c.z + half * 0.55f}, Fade(olive, 0.75f * fade));
    DrawLine3D((Vector3){c.x + half, c.y, c.z + half * 0.55f},
               (Vector3){c.x - half, c.y, c.z + half * 0.55f}, Fade(olive, 0.75f * fade));
    DrawLine3D((Vector3){c.x - half, c.y, c.z + half * 0.55f},
               (Vector3){c.x - half, c.y, c.z - half * 0.55f}, Fade(olive, 0.75f * fade));
    DrawCircle3D(c, half * 1.15f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(amber, 0.22f * fade));

    /* Open plating gap — short steel stubs peeling from the chassis. */
    Vector3 fwd = e->direction;
    float fl = sqrtf(fwd.x * fwd.x + fwd.z * fwd.z);
    if (fl < 1e-3f) {
        fwd = (Vector3){1.0f, 0.0f, 0.0f};
    } else {
        fwd.x /= fl;
        fwd.z /= fl;
    }
    Vector3 right = {-fwd.z, 0.0f, fwd.x};
    Vector3 chest = {pos.x, pos.y, pos.z};
    Vector3 a0 = {chest.x - right.x * 0.35f * s, chest.y + 0.15f, chest.z - right.z * 0.35f * s};
    Vector3 a1 = {chest.x - right.x * 0.55f * s - fwd.x * 0.20f, chest.y + 0.45f,
                  chest.z - right.z * 0.55f * s - fwd.z * 0.20f};
    Vector3 b0 = {chest.x + right.x * 0.35f * s, chest.y + 0.15f, chest.z + right.z * 0.35f * s};
    Vector3 b1 = {chest.x + right.x * 0.55f * s - fwd.x * 0.20f, chest.y + 0.45f,
                  chest.z + right.z * 0.55f * s - fwd.z * 0.20f};
    DrawCylinderEx(a0, a1, 0.06f * s, 0.03f, 5, Fade(steel, 0.85f * fade));
    DrawCylinderEx(b0, b1, 0.06f * s, 0.03f, 5, Fade(steel, 0.85f * fade));

    /* Bolt sparks — brief amber ticks, not orb magic. */
    for (int i = 0; i < 6; i++) {
        float a = (float)i * (2.0f * PI / 6.0f) + (1.0f - fade) * 2.0f;
        float rad = 0.35f + fade * 0.25f;
        Vector3 tip = {chest.x + cosf(a) * rad, chest.y + 0.1f + (float)(i % 3) * 0.12f,
                       chest.z + sinf(a) * rad};
        DrawSphere(tip, 0.04f * s * fade, Fade(bolt, 0.70f * fade));
        DrawLine3D(chest, tip, Fade(amber, 0.55f * fade));
    }
}

/* Ground AoE ring — grows and fades on the deck. */
static void md_vfx_draw_aoe_ring(const MdVfxEvent *e, float life01, float flash_mul)
{
    Color hot = md_vfx_team_hot(e->ember);
    Color core = md_vfx_team_core(e->ember);
    float s = md_vfx_clampf(e->strength, 0.5f, 4.0f);
    float fade = life01;
    float grow = 1.0f - fade;
    float wa = flash_mul;
    Vector3 ground = {e->position.x, 0.06f, e->position.z};

    float r0 = (0.6f + grow * 2.8f) * s;
    float r1 = r0 * 1.12f;
    float r2 = r0 * 0.72f;

    DrawCircle3D(ground, r0, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(hot, 0.85f * fade));
    DrawCircle3D(ground, r1, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(core, 0.45f * fade));
    DrawCircle3D(ground, r2, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(WHITE, 0.35f * fade * wa));

    /* Inner ember/mercury beads on the ring. */
    for (int i = 0; i < 10; i++) {
        float a = (float)i * (2.0f * PI / 10.0f) + grow * 2.5f;
        Vector3 p = {ground.x + cosf(a) * r0, 0.18f + fade * 0.25f, ground.z + sinf(a) * r0};
        DrawSphere(p, 0.08f * s * fade, Fade(core, 0.75f * fade));
    }

    /* Soft volumetric hint above the ring. */
    Vector3 mid = {ground.x, 0.55f + grow * 0.4f, ground.z};
    DrawSphere(mid, r0 * 0.35f, Fade(hot, 0.12f * fade));
}

static void md_vfx_draw_live_projectiles(const MdFightState *fight)
{
    float flash_mul = fight->reduce_flash ? 0.28f : 1.0f;
    for (int i = 0; i < MD_MAX_PROJECTILES; i++) {
        const MdProjectile *p = &fight->projectiles[i];
        if (!p->alive) {
            continue;
        }

        Color hot = md_vfx_team_hot(p->ember);
        Color core = md_vfx_team_core(p->ember);
        float base_r = (p->radius > 0.05f) ? p->radius : 0.18f;
        if (p->heavy) {
            base_r *= 1.65f;
        }

        Vector3 pos = p->position;
        if (pos.y < 0.35f) {
            pos.y = 0.85f;
        }

        /* Glowing core + outer halo. */
        float white_a = (p->heavy ? 0.90f : 0.75f) * flash_mul;
        DrawSphere(pos, base_r * 0.55f, Fade(WHITE, white_a));
        DrawSphere(pos, base_r, Fade(core, 0.85f));
        DrawSphere(pos, base_r * 1.55f, Fade(hot, 0.28f));
        if (p->heavy) {
            DrawSphere(pos, base_r * 2.25f, Fade(hot, 0.12f));
        }

        /* Trail line / beads opposite velocity. */
        Vector3 vel = p->velocity;
        float speed = sqrtf(vel.x * vel.x + vel.y * vel.y + vel.z * vel.z);
        Vector3 back = {1.0f, 0.0f, 0.0f};
        if (speed > 0.05f) {
            float inv = 1.0f / speed;
            back = (Vector3){-vel.x * inv, -vel.y * inv, -vel.z * inv};
        }

        float trail_len = p->heavy ? 2.4f : 1.5f;
        Vector3 tip = {pos.x + back.x * trail_len, pos.y + back.y * trail_len * 0.35f,
                       pos.z + back.z * trail_len};
        DrawLine3D(pos, tip, Fade(hot, 0.70f));
        DrawCylinderEx(pos, tip, base_r * 0.55f, 0.02f, 6, Fade(core, 0.35f));

        int beads = p->heavy ? 6 : 4;
        for (int b = 1; b <= beads; b++) {
            float t = (float)b / (float)(beads + 1);
            Vector3 q = {pos.x + back.x * trail_len * t,
                         pos.y + back.y * trail_len * t * 0.35f + (1.0f - t) * 0.05f,
                         pos.z + back.z * trail_len * t};
            float br = base_r * (0.55f - t * 0.35f);
            DrawSphere(q, br, Fade(hot, 0.55f * (1.0f - t)));
        }
    }
}

static void md_vfx_draw_bow_charge(const MdFighter *f)
{
    if (f == NULL || f->attack.phase != MD_PHASE_CHARGE) {
        return;
    }

    bool ember = f->ember_team;
    Color hot = md_vfx_team_hot(ember);
    Color core = md_vfx_team_core(ember);
    float body_r = (f->radius > 0.05f) ? f->radius : 0.55f;
    float fx = cosf(f->facing_yaw);
    float fz = sinf(f->facing_yaw);
    float cx = f->position.x;
    float cz = f->position.z;
    float base_y = f->position.y;
    if (base_y < 0.0f) {
        base_y = 0.0f;
    }
    float mid_y = base_y + body_r * 1.55f;

    /* phase_timer counts down during charge — treat smaller remaining as fuller. */
    float charge = 1.0f - md_vfx_clampf(f->attack.phase_timer / 1.25f, 0.0f, 1.0f);
    charge = md_vfx_clampf(charge, 0.15f, 1.0f);
    float pulse = 0.85f + 0.15f * sinf((float)GetTime() * 14.0f);

    Vector3 hands = {cx + fx * body_r * 1.35f, mid_y, cz + fz * body_r * 1.35f};
    float charge_sz = body_r * (0.28f + charge * 0.55f) * pulse;

    /* Muzzle heat block — boxy charge, not energy orb. */
    DrawCube(hands, charge_sz * 0.55f, charge_sz * 0.55f, charge_sz * 0.55f,
             Fade(core, 0.70f));
    DrawCubeWires(hands, charge_sz, charge_sz, charge_sz, Fade(hot, 0.55f + charge * 0.25f));

    /* Side hand sparks + string glow. */
    Vector3 side = {-fz, 0.0f, fx};
    Vector3 left = {hands.x + side.x * body_r * 0.85f, hands.y, hands.z + side.z * body_r * 0.85f};
    Vector3 right = {hands.x - side.x * body_r * 0.85f, hands.y, hands.z - side.z * body_r * 0.85f};
    DrawCube(left, charge_sz * 0.28f, charge_sz * 0.28f, charge_sz * 0.28f, Fade(hot, 0.45f));
    DrawCube(right, charge_sz * 0.28f, charge_sz * 0.28f, charge_sz * 0.28f, Fade(hot, 0.45f));
    DrawLine3D(left, right, Fade(core, 0.65f));
    DrawLine3D(left, hands, Fade(hot, 0.40f));
    DrawLine3D(right, hands, Fade(hot, 0.40f));

    /* Aim ribbon forward. */
    Vector3 aim = {hands.x + fx * (1.0f + charge * 1.6f), hands.y,
                   hands.z + fz * (1.0f + charge * 1.6f)};
    DrawCylinderEx(hands, aim, 0.06f * charge, 0.01f, 6, Fade(core, 0.55f));
}

static void md_vfx_draw_finisher_ready_aura(const MdFighter *f, bool mastery_tint)
{
    if (f == NULL || f->finisher_meter < MD_FINISHER_METER_MAX - 0.5f) {
        return;
    }

    Color hot = md_vfx_team_hot(f->ember_team);
    Color core = md_vfx_team_core(f->ember_team);
    if (mastery_tint && f->ember_team) {
        /* Tier-3 mastery: slightly brass-warm ready aura. */
        hot = MD_COL_HOT_HI;
        core = MD_COL_HOT;
    }
    float body_r = (f->radius > 0.05f) ? f->radius : 0.55f;
    float t = (float)GetTime();
    float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 6.5f));
    Vector3 center = {f->position.x, f->position.y + body_r * 1.6f, f->position.z};
    if (center.y < body_r * 1.6f) {
        center.y = body_r * 1.6f;
    }

    /* Exhaust haze ring — flat deck wash, not floating energy orb. */
    DrawCircle3D((Vector3){f->position.x, 0.08f, f->position.z}, body_r * (1.4f + 0.25f * pulse),
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(core, 0.35f * pulse));
    DrawCubeWires(center, body_r * 0.55f * pulse, body_r * 0.55f * pulse, body_r * 0.55f * pulse,
                  Fade(hot, 0.40f * pulse));
}

static void md_vfx_draw_attack_telegraphs(const MdFightState *fight, int player_mastery_tier)
{
    for (int i = 0; i < MD_MAX_FIGHTERS; i++) {
        const MdFighter *f = &fight->fighters[i];
        MdAttackPhase phase = f->attack.phase;

        md_vfx_draw_bow_charge(f);
        bool mastery_tint = (i == MD_FIGHTER_PLAYER && player_mastery_tier >= 3);
        md_vfx_draw_finisher_ready_aura(f, mastery_tint);

        if (phase != MD_PHASE_STARTUP && phase != MD_PHASE_ACTIVE) {
            continue;
        }

        /* Projectile attacks telegraph via charge / projectile draw, not melee volume. */
        if (f->attack.is_projectile && phase == MD_PHASE_ACTIVE) {
            continue;
        }

        bool ember = f->ember_team;
        Color hot = md_vfx_team_hot(ember);
        Color core = md_vfx_team_core(ember);
        float body_r = (f->radius > 0.05f) ? f->radius : 0.55f;
        float fx = cosf(f->facing_yaw);
        float fz = sinf(f->facing_yaw);
        float mid_y = f->position.y + 1.05f;
        if (mid_y < 1.05f) {
            mid_y = 1.05f;
        }

        if (phase == MD_PHASE_STARTUP) {
            Vector3 glow = {f->position.x + fx * body_r * 1.1f, mid_y,
                            f->position.z + fz * body_r * 1.1f};
            DrawSphere(glow, body_r * 0.55f, Fade(hot, 0.22f));
            DrawSphere(glow, body_r * 0.28f, Fade(core, 0.35f));
            continue;
        }

        /* ACTIVE: brighter slash volume from hitbox query (or weak approx). */
        Vector3 center;
        float rad = 0.0f;
        if (md_combat_get_active_hitbox(f, &center, &rad)) {
            DrawSphere(center, rad * 0.95f, Fade(hot, 0.28f));
            DrawSphere(center, rad * 0.45f, Fade(core, 0.45f));
            DrawSphereWires(center, rad, 10, 8, Fade(hot, 0.55f));
        } else {
            float reach = f->attack.reach;
            if (reach <= 0.05f) {
                reach = (f->attack.kind == MD_ATK_HEAVY) ? MD_REACH_HEAVY : MD_REACH_LIGHT;
            }
            Vector3 nose = {f->position.x + fx * body_r * 0.9f, mid_y,
                            f->position.z + fz * body_r * 0.9f};
            Vector3 tip = {f->position.x + fx * (body_r + reach), mid_y,
                           f->position.z + fz * (body_r + reach)};
            DrawCylinderEx(nose, tip, 0.22f, 0.04f, 8, Fade(hot, 0.40f));
            DrawCylinderEx(nose, tip, 0.08f, 0.02f, 6, Fade(core, 0.70f));
        }

        /* AoE finisher telegraph while active. */
        if (f->attack.is_aoe && f->attack.aoe_radius > 0.1f) {
            DrawCircle3D((Vector3){f->position.x, 0.07f, f->position.z}, f->attack.aoe_radius,
                         (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(hot, 0.55f));
            DrawCircle3D((Vector3){f->position.x, 0.07f, f->position.z},
                         f->attack.aoe_radius * 0.85f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade(core, 0.30f));
        }
    }
}

void md_vfx_draw(const MdFightState *fight, int player_mastery_tier)
{
    if (fight == NULL) {
        return;
    }

    int n = fight->vfx_count;
    if (n < 0) {
        n = 0;
    }
    if (n > MD_MAX_VFX) {
        n = MD_MAX_VFX;
    }

    /* reduce_flash: damp white-core alphas; leave colored juice mostly intact. */
    float flash_mul = fight->reduce_flash ? 0.28f : 1.0f;

    for (int i = 0; i < n; i++) {
        const MdVfxEvent *e = &fight->vfx[i];
        if (e->life <= 0.0f) {
            continue;
        }

        switch (e->kind) {
        case MD_VFX_SPARK:
            md_vfx_draw_spark(e, md_vfx_life01(e, MD_VFX_LIFE_SPARK));
            break;
        case MD_VFX_SLASH:
            md_vfx_draw_slash(e, md_vfx_life01(e, MD_VFX_LIFE_SLASH));
            break;
        case MD_VFX_BLOCK_FLASH:
            md_vfx_draw_block_flash(e, md_vfx_life01(e, MD_VFX_LIFE_BLOCK), flash_mul);
            break;
        case MD_VFX_CLASH:
            md_vfx_draw_clash(e, md_vfx_life01(e, MD_VFX_LIFE_CLASH), flash_mul);
            break;
        case MD_VFX_PROJECTILE_TRAIL:
            md_vfx_draw_projectile_trail(e, md_vfx_life01(e, MD_VFX_LIFE_TRAIL));
            break;
        case MD_VFX_FINISHER:
            md_vfx_draw_finisher(e, md_vfx_life01(e, MD_VFX_LIFE_FINISHER), flash_mul);
            break;
        case MD_VFX_AOE_RING:
            md_vfx_draw_aoe_ring(e, md_vfx_life01(e, MD_VFX_LIFE_AOE), flash_mul);
            break;
        case MD_VFX_FIELD_STRIP:
            md_vfx_draw_field_strip(e, md_vfx_life01(e, MD_VFX_LIFE_FIELD_STRIP));
            break;
        default:
            break;
        }
    }

    md_vfx_draw_live_projectiles(fight);
    md_vfx_draw_attack_telegraphs(fight, player_mastery_tier);
}

void md_vfx_draw_mastery_idle(const MdFighter *f, int mastery_tier)
{
    if (f == NULL || mastery_tier < 3) {
        return;
    }

    float body_r = (f->radius > 0.05f) ? f->radius : 0.55f;
    float t = (float)GetTime();
    float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.8f));
    Color ember = MD_COL_HOT;
    Color gold = MD_COL_HOT_HI;
    float cx = f->position.x;
    float cz = f->position.z;
    float base_y = f->position.y;
    if (base_y < 0.0f) {
        base_y = 0.0f;
    }

    DrawCircle3D((Vector3){cx, base_y + 0.06f, cz}, body_r * (1.15f + 0.12f * breath),
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(ember, 0.18f + 0.12f * breath));
    DrawCircle3D((Vector3){cx, base_y + 0.07f, cz}, body_r * (0.55f + 0.08f * breath),
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(gold, 0.22f + 0.14f * breath));
    DrawSphere((Vector3){cx, base_y + body_r * 0.35f, cz}, body_r * 0.18f * breath,
               Fade(gold, 0.12f + 0.08f * breath));
}

void md_vfx_apply_camera(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    if (!s_cam_base_ready) {
        s_cam_base_pos = (Vector3){MD_CAM_BASE_X, MD_CAM_BASE_Y, MD_CAM_BASE_Z};
        s_cam_base_target = (Vector3){0.0f, 0.0f, 0.0f};
        /* Prefer whatever init already set, if sane. */
        if (game->camera.fovy > 1.0f) {
            s_cam_base_pos = game->camera.position;
            s_cam_base_target = game->camera.target;
        }
        s_cam_base_ready = 1;
    }

    float shake = game->fight.camera_shake * game->settings.shake_scale;
    if (shake < 0.0f) {
        shake = 0.0f;
    }

    /* types.h: render decays camera_shake. Apply from a display copy then write back. */
    float display = shake;
    float dt = GetFrameTime();
    if (dt <= 0.0f || dt > 0.1f) {
        dt = MD_TICK_DT;
    }
    game->fight.camera_shake = shake * expf(-10.0f * dt);
    if (game->fight.camera_shake < 0.01f) {
        game->fight.camera_shake = 0.0f;
    }

    float amp = display * 0.45f;
    float t = (float)GetTime();
    float ox = (sinf(t * 63.0f) + 0.45f * sinf(t * 117.0f)) * amp;
    float oy = (cosf(t * 71.0f) * 0.55f) * amp;
    float oz = (sinf(t * 81.0f + 1.3f) + 0.35f * cosf(t * 97.0f)) * amp;

    Vector3 target = s_cam_base_target;
    Vector3 pos = s_cam_base_pos;
    float fovy = MD_CAM_BASE_FOVY;

    const MdPresentState *present = &game->fight.present;
    float zoom = present->cam_zoom;
    if (zoom < 0.0f) {
        zoom = 0.0f;
    }
    if (zoom > 1.0f) {
        zoom = 1.0f;
    }

    bool cinema = (present->focus_fighter >= 0 && present->focus_fighter < MD_MAX_FIGHTERS) ||
                  (zoom > 0.001f && present->phase != MD_PRESENT_FIGHTING);
    bool action_scene = (game->scene == MD_SCENE_FIGHT || game->scene == MD_SCENE_PAUSE ||
                         game->scene == MD_SCENE_MATCH_OVER);

    if (action_scene && !cinema && present->phase == MD_PRESENT_FIGHTING) {
        const MdFighter *player = &game->fight.fighters[MD_FIGHTER_PLAYER];
        const MdFighter *rival = &game->fight.fighters[MD_FIGHTER_RIVAL];
        float mass_cam = 0.0f;
        float leg_cam = 0.0f;
        float shake_mass = 1.0f;
        if (player->loadout_applied) {
            float limit = player->derived.load_limit > 1.0f ? player->derived.load_limit : 100.0f;
            float mass_ratio = player->derived.total_mass / limit;
            if (mass_ratio < 0.55f) {
                mass_ratio = 0.55f;
            }
            if (mass_ratio > 1.15f) {
                mass_ratio = 1.15f;
            }
            mass_cam = (mass_ratio - 0.75f) * MD_ACTION_MASS_CAM_SCALE;
            shake_mass = 1.0f + mass_cam * 0.55f;
            switch (player->leg_type) {
            case MD_LEG_TANK:
                leg_cam = MD_ACTION_LEG_CAM_SCALE;
                break;
            case MD_LEG_QUADRUPED:
                leg_cam = MD_ACTION_LEG_CAM_SCALE * 0.45f;
                break;
            case MD_LEG_REVERSE_JOINT:
                leg_cam = -MD_ACTION_LEG_CAM_SCALE * 0.35f;
                break;
            default:
                break;
            }
        }
        if (game->settings.reduce_flash) {
            shake_mass = 1.0f + (shake_mass - 1.0f) * 0.55f;
        }
        amp *= shake_mass;
        ox *= shake_mass;
        oy *= shake_mass;
        oz *= shake_mass;

        Vector3 desired_target = {
            player->position.x * MD_ACTION_PLAYER_BIAS + rival->position.x * (1.0f - MD_ACTION_PLAYER_BIAS),
            0.85f,
            player->position.z * MD_ACTION_PLAYER_BIAS + rival->position.z * (1.0f - MD_ACTION_PLAYER_BIAS)
        };
        Vector3 desired_pos = {
            s_cam_base_pos.x + desired_target.x * MD_ACTION_TRACK,
            s_cam_base_pos.y,
            s_cam_base_pos.z + desired_target.z * MD_ACTION_TRACK
        };

        if (!s_action_ready) {
            s_action_target = desired_target;
            s_action_pos = desired_pos;
            s_action_dash_zoom = 0.0f;
            s_action_land_settle = 0.0f;
            s_action_ready = 1;
        }

        float follow = 1.0f - expf(-MD_ACTION_FOLLOW * dt);
        float pos_follow = 1.0f - expf(-MD_ACTION_POS_FOLLOW * dt);
        if (mass_cam > 0.001f) {
            float lag = 1.0f / (1.0f + mass_cam);
            follow *= lag;
            pos_follow *= lag;
        }
        s_action_target = Vector3Lerp(s_action_target, desired_target, follow);
        s_action_pos = Vector3Lerp(s_action_pos, desired_pos, pos_follow);

        bool dashing = player->dash_timer > 0.0f;
        if (s_action_was_dashing > 0.5f && !dashing) {
            s_action_land_settle = MD_ACTION_LAND_SETTLE * (1.0f + mass_cam + leg_cam);
        }
        s_action_was_dashing = dashing ? 1.0f : 0.0f;
        if (s_action_land_settle > 0.0f) {
            s_action_land_settle -= dt * 2.8f;
            if (s_action_land_settle < 0.0f) {
                s_action_land_settle = 0.0f;
            }
        }

        float dash_want = dashing ? 1.0f : 0.0f;
        float zoom_rate = (dash_want > s_action_dash_zoom) ? MD_ACTION_DASH_ZOOM_IN
                                                           : MD_ACTION_DASH_ZOOM_OUT;
        float zfollow = 1.0f - expf(-zoom_rate * dt);
        s_action_dash_zoom += (dash_want - s_action_dash_zoom) * zfollow;
        if (s_action_dash_zoom < 0.0f) {
            s_action_dash_zoom = 0.0f;
        }
        if (s_action_dash_zoom > 1.0f) {
            s_action_dash_zoom = 1.0f;
        }

        float action_zoom = s_action_dash_zoom * MD_ACTION_DASH_ZOOM_MAX;
        target = s_action_target;
        pos = s_action_pos;
        if (action_zoom > 0.001f) {
            float pull = action_zoom * 0.38f;
            pos.x = s_action_pos.x + (target.x - s_action_pos.x) * pull;
            pos.y = s_action_pos.y - action_zoom * 6.5f;
            pos.z = s_action_pos.z + (target.z - s_action_pos.z) * pull;
            if (pos.y < 12.0f) {
                pos.y = 12.0f;
            }
            fovy = MD_CAM_BASE_FOVY * (1.0f - action_zoom * 0.28f);
            if (fovy < 28.0f) {
                fovy = 28.0f;
            }
        }

        /* Subtle landing settle — camera dips then recovers after dash ends. */
        if (s_action_land_settle > 0.0f) {
            float settle_t = s_action_land_settle / (MD_ACTION_LAND_SETTLE * (1.0f + mass_cam + leg_cam));
            if (settle_t > 1.0f) {
                settle_t = 1.0f;
            }
            float dip = sinf(settle_t * PI) * (1.35f + mass_cam * 2.2f + leg_cam * 1.4f);
            pos.y -= dip;
            target.y -= dip * 0.25f;
        }
    } else {
        /* Ease action cam back toward base when leaving live fight. */
        if (s_action_ready) {
            float back = 1.0f - expf(-3.0f * dt);
            s_action_target = Vector3Lerp(s_action_target, s_cam_base_target, back);
            s_action_pos = Vector3Lerp(s_action_pos, s_cam_base_pos, back);
            s_action_dash_zoom *= (1.0f - back);
            if (back > 0.95f && Vector3Distance(s_action_pos, s_cam_base_pos) < 0.15f) {
                s_action_ready = 0;
                s_action_dash_zoom = 0.0f;
                s_action_land_settle = 0.0f;
                s_action_was_dashing = 0.0f;
            }
        }

        if (present->focus_fighter >= 0 && present->focus_fighter < MD_MAX_FIGHTERS) {
            const MdFighter *focus = &game->fight.fighters[present->focus_fighter];
            float bias = 0.28f + zoom * 0.42f;
            target.x = s_cam_base_target.x * (1.0f - bias) + focus->position.x * bias;
            target.y = s_cam_base_target.y * (1.0f - bias) + (focus->position.y + 1.0f) * bias * 0.35f;
            target.z = s_cam_base_target.z * (1.0f - bias) + focus->position.z * bias;
        }

        if (zoom > 0.001f) {
            /* Punch in: pull camera toward target and tighten FOV. */
            float pull = zoom * 0.42f;
            pos.x = s_cam_base_pos.x + (target.x - s_cam_base_pos.x) * pull;
            pos.y = s_cam_base_pos.y - zoom * 7.8f;
            pos.z = s_cam_base_pos.z + (target.z - s_cam_base_pos.z) * pull;
            if (pos.y < 11.0f) {
                pos.y = 11.0f;
            }
            fovy = MD_CAM_BASE_FOVY * (1.0f - zoom * 0.34f);
            if (fovy < 26.0f) {
                fovy = 26.0f;
            }
        }
    }

    game->camera.position = (Vector3){pos.x + ox, pos.y + oy, pos.z + oz};
    game->camera.target = (Vector3){target.x + ox * 0.55f, target.y + oy * 0.35f, target.z + oz * 0.55f};
    game->camera.fovy = fovy;
}
