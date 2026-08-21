#include "render/vfx.h"

#include "fight/combat.h"

#include "raylib.h"
#include "raymath.h"

#include <math.h>
#include <stddef.h>

/* Match md_render_init camera so shake never permanently drifts. */
#define MD_CAM_BASE_X 0.0f
#define MD_CAM_BASE_Y 26.0f
#define MD_CAM_BASE_Z 20.0f
#define MD_CAM_BASE_FOVY 42.0f

/* Action cam: follow player-biased focus with smooth lag; punch in on dash. */
#define MD_ACTION_FOLLOW 5.5f
#define MD_ACTION_POS_FOLLOW 4.2f
#define MD_ACTION_PLAYER_BIAS 0.72f
#define MD_ACTION_TRACK 0.55f /* how much focus pulls camera XY */
#define MD_ACTION_DASH_ZOOM_IN 14.0f
#define MD_ACTION_DASH_ZOOM_OUT 5.0f
#define MD_ACTION_DASH_ZOOM_MAX 0.55f

/* KO camera: on the transition into a round-ending beat the camera takes a
 * short low orbit punch around the fighters before easing home. */
#define MD_KO_CAM_DURATION 0.75f
#define MD_KO_CAM_RADIUS_FROM 8.0f
#define MD_KO_CAM_RADIUS_TO 6.0f
#define MD_KO_CAM_FOVY_DIP 4.0f
#define MD_KO_CAM_HEIGHT 9.0f
#define MD_KO_CAM_SWEEP 0.7f

/* Wall splats nudge the camera on their own, without a combat shake event. */
#define MD_SPLAT_SHAKE_AMP 0.2f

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
#define MD_VFX_LIFE_PARRY 0.35f
#define MD_VFX_LIFE_WALL_SPLAT 0.50f

static Vector3 s_cam_base_pos;
static Vector3 s_cam_base_target;
static int s_cam_base_ready;
static Vector3 s_action_target;
static Vector3 s_action_pos;
static float s_action_dash_zoom;
static int s_action_ready;
static int s_ko_prev_phase; /* MdPresentPhase last frame — KO beat entry edge */
static float s_ko_cam_timer;

static Color md_vfx_team_hot(bool ember)
{
    /* Ember orange vs mercury cyan — pushed apart for spark readability. */
    return ember ? (Color){255, 145, 42, 255} : (Color){70, 235, 250, 255};
}

static Color md_vfx_team_core(bool ember)
{
    return ember ? (Color){255, 78, 18, 255} : (Color){35, 175, 230, 255};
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

static void md_vfx_draw_spark(const MdVfxEvent *e, float life01)
{
    Color hot = md_vfx_team_hot(e->ember);
    Color core = md_vfx_team_core(e->ember);
    float s = md_vfx_clampf(e->strength, 0.35f, 2.5f);
    float fade = life01;
    Vector3 n = md_vfx_dir_or_forward(e->direction);
    Vector3 pos = e->position;
    pos.y += 0.15f;

    DrawSphere(pos, 0.14f * s * fade, Fade(core, 0.90f * fade));
    DrawSphere(pos, 0.26f * s * fade, Fade(hot, 0.42f * fade));

    int rays = (s > 1.1f) ? 9 : 7;
    for (int i = 0; i < rays; i++) {
        float a = (float)i * (2.0f * PI / (float)rays) + e->life * 9.0f;
        float px = cosf(a);
        float pz = sinf(a);
        /* Bias burst along contact normal. */
        Vector3 tip = {pos.x + (n.x * 0.40f + px * 0.62f) * s * fade,
                       pos.y + 0.15f + fabsf(sinf(a * 1.7f)) * 0.28f * s,
                       pos.z + (n.z * 0.40f + pz * 0.62f) * s * fade};
        DrawLine3D(pos, tip, Fade(hot, 0.82f * fade));
        DrawSphere(tip, 0.050f * s * fade, Fade(core, 0.78f * fade));
    }
}

static void md_vfx_draw_slash(const MdVfxEvent *e, float life01)
{
    Color hot = md_vfx_team_hot(e->ember);
    Color core = md_vfx_team_core(e->ember);
    float s = md_vfx_clampf(e->strength, 0.4f, 2.2f);
    float fade = life01;
    Vector3 fwd = md_vfx_dir_or_forward(e->direction);
    Vector3 pos = e->position;
    pos.y += 1.0f;

    Vector3 tip = {pos.x + fwd.x * 1.6f * s, pos.y + 0.05f, pos.z + fwd.z * 1.6f * s};
    DrawCylinderEx(pos, tip, 0.18f * s * fade, 0.02f, 8, Fade(hot, 0.55f * fade));
    DrawCylinderEx(pos, tip, 0.06f * s * fade, 0.01f, 6, Fade(core, 0.90f * fade));

    /* Short arc sweep left/right of facing. */
    Vector3 side = {-fwd.z, 0.0f, fwd.x};
    for (int i = -3; i <= 3; i++) {
        float t = (float)i / 3.0f;
        float ang = t * 0.85f;
        float ca = cosf(ang);
        float sa = sinf(ang);
        Vector3 p = {pos.x + (fwd.x * ca + side.x * sa) * 1.35f * s,
                     pos.y + 0.08f * (1.0f - fabsf(t)),
                     pos.z + (fwd.z * ca + side.z * sa) * 1.35f * s};
        DrawSphere(p, 0.05f * s * fade, Fade(hot, 0.65f * fade));
        DrawLine3D(pos, p, Fade(core, 0.40f * fade));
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

    DrawSphere(pos, 0.40f * s * fade, Fade(WHITE, 0.62f * fade * wa));
    DrawSphere(pos, 0.62f * s * fade, Fade((Color){200, 230, 255, 255}, 0.30f * fade * wa));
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
    float s = md_vfx_clampf(e->strength, 0.6f, 3.0f) * 1.50f;
    float fade = life01;
    float wa = flash_mul;
    Vector3 pos = e->position;
    pos.y += 1.1f;

    DrawSphere(pos, 0.32f * s * fade, Fade(WHITE, 0.88f * fade * wa));
    DrawSphere(pos, 0.60f * s * fade, Fade(md_vfx_team_hot(true), 0.42f * fade));
    DrawSphere(pos, 0.78f * s * fade, Fade(md_vfx_team_hot(false), 0.36f * fade));
    DrawCircle3D(pos, 1.15f * s * fade, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(WHITE, 0.45f * fade * wa));

    for (int i = 0; i < 12; i++) {
        float a = (float)i * (2.0f * PI / 12.0f) + e->life * 16.0f;
        Vector3 tip = {pos.x + cosf(a) * 1.65f * s * fade, pos.y + sinf(a * 2.0f) * 0.42f * s,
                       pos.z + sinf(a) * 1.65f * s * fade};
        Color c = (i & 1) ? md_vfx_team_hot(true) : md_vfx_team_hot(false);
        DrawLine3D(pos, tip, Fade(c, 0.90f * fade));
        DrawSphere(tip, 0.08f * s * fade, Fade(c, 0.80f * fade));
    }
}

/* White-gold radial burst — clean "you read them" read: 12 spokes plus an
 * expanding ring whose edge carries the parrier's team tint. */
static void md_vfx_draw_parry(const MdVfxEvent *e, float life01, float flash_mul)
{
    Color hot = md_vfx_team_hot(e->ember);
    Color core = md_vfx_team_core(e->ember);
    Color gold = (Color){255, 205, 110, 255};
    float s = md_vfx_clampf(e->strength, 0.5f, 2.5f);
    float fade = life01;
    float grow = 1.0f - fade; /* expands as life drains */
    float wa = flash_mul;
    Vector3 pos = e->position;
    pos.y += 1.0f;

    DrawSphere(pos, 0.22f * s * fade, Fade(WHITE, 0.85f * fade * wa));
    DrawSphere(pos, 0.45f * s * fade, Fade(gold, 0.35f * fade));

    for (int i = 0; i < 12; i++) {
        float a = (float)i * (2.0f * PI / 12.0f) + grow * 0.9f;
        float len = (0.9f + grow * 1.9f) * s;
        Vector3 tip = {pos.x + cosf(a) * len, pos.y + sinf(a * 2.0f) * 0.18f * s,
                       pos.z + sinf(a) * len};
        DrawLine3D(pos, tip, Fade(gold, 0.90f * fade));
        DrawSphere(tip, 0.06f * s * fade, Fade(WHITE, 0.70f * fade * wa));
    }

    /* Team-tinted edge ring sweeping outward on the deck plane. */
    DrawCircle3D((Vector3){pos.x, pos.y, pos.z}, (0.7f + grow * 2.1f) * s,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(hot, 0.55f * fade));
}

/* Gray dust ring on the wall plane plus team-tinted sparks flung back off
 * the contact point (Cage wall impact). */
static void md_vfx_draw_wall_splat(const MdVfxEvent *e, float life01)
{
    Color hot = md_vfx_team_hot(e->ember);
    Color core = md_vfx_team_core(e->ember);
    Color dust = {150, 148, 142, 255};
    float s = md_vfx_clampf(e->strength, 0.5f, 2.5f);
    float fade = life01;
    float grow = 1.0f - fade;
    Vector3 pos = e->position;
    Vector3 n = md_vfx_dir_or_forward(e->direction);
    Vector3 side = {-n.z, 0.0f, n.x};

    DrawCircle3D(pos, (0.5f + grow * 1.6f) * s, (Vector3){n.z, 0.0f, -n.x}, 90.0f,
                 Fade(dust, 0.50f * fade));
    DrawCircle3D(pos, (0.8f + grow * 2.2f) * s, (Vector3){n.z, 0.0f, -n.x}, 90.0f,
                 Fade(dust, 0.28f * fade));

    for (int i = 0; i < 8; i++) {
        float a = (float)i * (2.0f * PI / 8.0f) + e->life * 7.0f;
        float spread = ((i & 1) ? 0.55f : -0.45f) * s;
        float reach = (0.45f + grow * 0.85f) * s;
        Vector3 tip = {pos.x + n.x * reach * 0.45f + side.x * spread + cosf(a) * 0.22f * s,
                       pos.y + 0.12f + fabsf(sinf(a * 1.3f)) * 0.30f * s * fade,
                       pos.z + n.z * reach * 0.45f + side.z * spread + sinf(a) * 0.22f * s};
        DrawLine3D(pos, tip, Fade(hot, 0.80f * fade));
        DrawSphere(tip, 0.05f * s * fade, Fade(core, 0.70f * fade));
    }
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
    float orb = body_r * (0.35f + charge * 0.85f) * pulse;

    DrawSphere(hands, orb * 0.45f, Fade(WHITE, 0.55f + charge * 0.35f));
    DrawSphere(hands, orb, Fade(core, 0.70f));
    DrawSphere(hands, orb * 1.55f, Fade(hot, 0.22f + charge * 0.20f));

    /* Side hand sparks + string glow. */
    Vector3 side = {-fz, 0.0f, fx};
    Vector3 left = {hands.x + side.x * body_r * 0.85f, hands.y, hands.z + side.z * body_r * 0.85f};
    Vector3 right = {hands.x - side.x * body_r * 0.85f, hands.y, hands.z - side.z * body_r * 0.85f};
    DrawSphere(left, orb * 0.35f, Fade(hot, 0.45f));
    DrawSphere(right, orb * 0.35f, Fade(hot, 0.45f));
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
        /* Tier-3 mastery: slightly gold-warm ready aura. */
        hot = (Color){255, 195, 90, 255};
        core = (Color){255, 140, 50, 255};
    }
    float body_r = (f->radius > 0.05f) ? f->radius : 0.55f;
    float t = (float)GetTime();
    float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 6.5f));
    Vector3 center = {f->position.x, f->position.y + body_r * 1.6f, f->position.z};
    if (center.y < body_r * 1.6f) {
        center.y = body_r * 1.6f;
    }

    DrawSphere(center, body_r * 1.35f * pulse, Fade(hot, 0.10f * pulse));
    DrawCircle3D((Vector3){f->position.x, 0.08f, f->position.z}, body_r * (1.4f + 0.25f * pulse),
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(core, 0.35f * pulse));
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

    /* Energy reads additively: overlapping glows sum to hot cores instead of
     * z-fighting alpha sheets; the tonemapper keeps the sum in range. */
    BeginBlendMode(BLEND_ADDITIVE);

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
        case MD_VFX_PARRY:
            md_vfx_draw_parry(e, md_vfx_life01(e, MD_VFX_LIFE_PARRY), flash_mul);
            break;
        case MD_VFX_WALL_SPLAT:
            md_vfx_draw_wall_splat(e, md_vfx_life01(e, MD_VFX_LIFE_WALL_SPLAT));
            break;
        default:
            break;
        }
    }

    md_vfx_draw_live_projectiles(fight);
    md_vfx_draw_attack_telegraphs(fight, player_mastery_tier);
    EndBlendMode();
}

void md_vfx_draw_mastery_idle(const MdFighter *f, int mastery_tier)
{
    if (f == NULL || mastery_tier < 3) {
        return;
    }

    float body_r = (f->radius > 0.05f) ? f->radius : 0.55f;
    float t = (float)GetTime();
    float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.8f));
    Color ember = (Color){255, 160, 70, 255};
    Color gold = (Color){255, 200, 110, 255};
    float cx = f->position.x;
    float cz = f->position.z;
    float base_y = f->position.y;
    if (base_y < 0.0f) {
        base_y = 0.0f;
    }

    BeginBlendMode(BLEND_ADDITIVE);
    DrawCircle3D((Vector3){cx, base_y + 0.06f, cz}, body_r * (1.15f + 0.12f * breath),
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(ember, 0.18f + 0.12f * breath));
    DrawCircle3D((Vector3){cx, base_y + 0.07f, cz}, body_r * (0.55f + 0.08f * breath),
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(gold, 0.22f + 0.14f * breath));
    DrawSphere((Vector3){cx, base_y + body_r * 0.35f, cz}, body_r * 0.18f * breath,
               Fade(gold, 0.12f + 0.08f * breath));
    EndBlendMode();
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

    /* KO camera arming: edge-detect the transition out of live fighting into
     * a round-ending present beat (static prev-phase, file style). */
    MdPresentPhase phase = game->fight.present.phase;
    bool ko_beat = (phase == MD_PRESENT_KO_SLOWMO || phase == MD_PRESENT_RINGOUT ||
                    phase == MD_PRESENT_ROUND_BANNER);
    if (ko_beat && s_ko_prev_phase == MD_PRESENT_FIGHTING && s_ko_cam_timer <= 0.0f) {
        s_ko_cam_timer = game->fight.reduce_flash ? (MD_KO_CAM_DURATION * 0.5f)
                                                  : MD_KO_CAM_DURATION;
    }
    s_ko_prev_phase = phase;

    /* Wall splats add their own brief nudge — display-only, never fed back
     * into the combat shake accumulator above. */
    const MdFightState *fight = &game->fight;
    int vfx_n = (fight->vfx_count < MD_MAX_VFX) ? fight->vfx_count : MD_MAX_VFX;
    for (int i = 0; i < vfx_n; i++) {
        const MdVfxEvent *e = &fight->vfx[i];
        if (e->kind == MD_VFX_WALL_SPLAT && e->life > 0.0f) {
            display += MD_SPLAT_SHAKE_AMP * md_vfx_life01(e, MD_VFX_LIFE_WALL_SPLAT) *
                       game->settings.shake_scale;
        }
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

    if (s_ko_cam_timer > 0.0f) {
        /* KO orbit: low sweep around the fighters' midpoint, radius easing in,
         * fovy dips and returns. reduce_flash halves duration and intensity.
         * No state is written, so the pose after the window is the untouched
         * base pose — same contract as the shake path. */
        float dur = game->fight.reduce_flash ? (MD_KO_CAM_DURATION * 0.5f)
                                             : MD_KO_CAM_DURATION;
        float inten = game->fight.reduce_flash ? 0.5f : 1.0f;
        float p = 1.0f - md_vfx_clampf(s_ko_cam_timer / dur, 0.0f, 1.0f);
        const MdFighter *ko_p = &game->fight.fighters[MD_FIGHTER_PLAYER];
        const MdFighter *ko_r = &game->fight.fighters[MD_FIGHTER_RIVAL];
        Vector3 mid = {(ko_p->position.x + ko_r->position.x) * 0.5f, 1.0f,
                       (ko_p->position.z + ko_r->position.z) * 0.5f};
        float a0 = atan2f(s_cam_base_pos.z - mid.z, s_cam_base_pos.x - mid.x);
        float a = a0 + MD_KO_CAM_SWEEP * p;
        float radius = MD_KO_CAM_RADIUS_FROM +
                       (MD_KO_CAM_RADIUS_TO - MD_KO_CAM_RADIUS_FROM) * p * inten;

        pos = (Vector3){mid.x + cosf(a) * radius, MD_KO_CAM_HEIGHT,
                        mid.z + sinf(a) * radius};
        target = mid;
        fovy = MD_CAM_BASE_FOVY - MD_KO_CAM_FOVY_DIP * inten * sinf(PI * p);

        s_ko_cam_timer -= dt;
        if (s_ko_cam_timer < 0.0f) {
            s_ko_cam_timer = 0.0f;
        }
    } else if (action_scene && !cinema && present->phase == MD_PRESENT_FIGHTING) {
        const MdFighter *player = &game->fight.fighters[MD_FIGHTER_PLAYER];
        const MdFighter *rival = &game->fight.fighters[MD_FIGHTER_RIVAL];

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
            s_action_ready = 1;
        }

        float follow = 1.0f - expf(-MD_ACTION_FOLLOW * dt);
        float pos_follow = 1.0f - expf(-MD_ACTION_POS_FOLLOW * dt);
        s_action_target = Vector3Lerp(s_action_target, desired_target, follow);
        s_action_pos = Vector3Lerp(s_action_pos, desired_pos, pos_follow);

        float dash_want = (player->dash_timer > 0.0f) ? 1.0f : 0.0f;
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
