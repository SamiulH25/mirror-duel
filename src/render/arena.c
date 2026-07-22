#include "render/arena.h"

#include "arena/arena_def.h"
#include "render/palette.h"

#include "raylib.h"
#include "rlgl.h"

#include <math.h>
#include <stddef.h>

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* Redline range — concrete, rust weld, fluorescent wash (no neon rift). */
static const Color kStone = MD_COL_STONE;
static const Color kStoneDeep = MD_COL_STONE_DEEP;
static const Color kRim = MD_COL_RIM;
static const Color kEmber = MD_COL_RUST;
static const Color kEmberHot = MD_COL_HOT_HI;
static const Color kCyan = MD_COL_STEEL;
static const Color kCyanCold = MD_COL_COLD;

#define MD_ARENA_DRIFT_COUNT 28
#define MD_ARENA_SUCK_COUNT 36

/* Fight-deck elevation — one walk surface; decals sit on staggered steps above it. */
#define MD_DECK_TOP 0.10f
#define MD_DECK_SLAB_H 0.14f
#define MD_DECK_Y_CENTER (MD_DECK_TOP - MD_DECK_SLAB_H * 0.5f)

static float md_arena_deck_decal_y(int layer)
{
    return MD_DECK_TOP + 0.006f + (float)layer * 0.014f;
}

/* Flat bridge deck — DrawCylinderEx with half_width as radius puts end-caps
 * facing the camera on N/S spans and reads as a giant disc. Cubes stay flat. */
static void md_arena_draw_bridge_box(float ax, float az, float bx, float bz, float y,
                                     float half_w, float thick, Color color)
{
    float dx = bx - ax;
    float dz = bz - az;
    float len = sqrtf(dx * dx + dz * dz);
    if (len < 0.05f || half_w < 0.05f) {
        return;
    }
    float cx = 0.5f * (ax + bx);
    float cz = 0.5f * (az + bz);
    float yaw_deg = atan2f(dx, dz) * (180.0f / MD_PI);

    rlPushMatrix();
    rlTranslatef(cx, y, cz);
    rlRotatef(yaw_deg, 0.0f, 1.0f, 0.0f);
    DrawCube((Vector3){0.0f, 0.0f, 0.0f}, half_w * 2.0f, thick, len, color);
    rlPopMatrix();
}

/* Descent clearance tiers — unique geometry kits, not only floor tint. */
typedef enum {
    MD_DESCENT_KIT_NONE = 0,
    MD_DESCENT_KIT_SURPLUS = 1, /* Act I: nodes 1-3 */
    MD_DESCENT_KIT_STRIP = 2,   /* Act II: nodes 4-6 */
    MD_DESCENT_KIT_CLEAN = 3,   /* Act III: nodes 7-8 */
} MdDescentKit;

static MdDescentKit md_arena_descent_kit(const MdFightState *fight, MdArenaId aid)
{
    if (fight == NULL || !fight->rift_run_active || fight->rr_descent_node <= 0) {
        return MD_DESCENT_KIT_NONE;
    }
    if (aid == MD_ARENA_SPIRE_WALK || aid == MD_ARENA_SHARD_GARDEN) {
        return MD_DESCENT_KIT_NONE;
    }
    int node = fight->rr_descent_node;
    if (node >= 7) {
        return MD_DESCENT_KIT_CLEAN;
    }
    if (node >= 4) {
        return MD_DESCENT_KIT_STRIP;
    }
    return MD_DESCENT_KIT_SURPLUS;
}

/* Fake top-down light — brighter cap, darker skirt (V9). Skip accent caps on flat slabs. */
static void md_arena_draw_lit_cube(Vector3 center, float w, float h, float d, Color base)
{
    DrawCube(center, w, h, d, base);
    if (h < 0.22f) {
        return;
    }
    Color top = (Color){(unsigned char)(base.r + 26 > 255 ? 255 : base.r + 26),
                        (unsigned char)(base.g + 22 > 255 ? 255 : base.g + 22),
                        (unsigned char)(base.b + 16 > 255 ? 255 : base.b + 16), base.a};
    Color skirt = (Color){(unsigned char)(base.r > 26 ? base.r - 24 : 0),
                          (unsigned char)(base.g > 26 ? base.g - 24 : 0),
                          (unsigned char)(base.b > 22 ? base.b - 20 : 0), base.a};
    DrawCube((Vector3){center.x, center.y + h * 0.42f, center.z}, w * 0.96f, h * 0.14f, d * 0.96f,
             top);
    DrawCube((Vector3){center.x, center.y - h * 0.44f, center.z}, w * 0.98f, h * 0.10f, d * 0.98f,
             skirt);
}

/* Chain-link fence segment — wire grid on a vertical quad. */
static void md_arena_draw_chainlink_wall(float cx, float cz, float span, float height, bool along_x,
                                         Color wire, Color post)
{
    float half = span * 0.5f;
    int posts = (int)(span / 1.8f);
    if (posts < 3) {
        posts = 3;
    }
    for (int i = 0; i <= posts; ++i) {
        float u = -half + (float)i * (span / (float)posts);
        float px = along_x ? cx + u : cx;
        float pz = along_x ? cz : cz + u;
        md_arena_draw_lit_cube((Vector3){px, height * 0.5f, pz}, 0.10f, height, 0.10f, post);
    }
    int wires_v = (int)(height / 0.45f);
    if (wires_v < 4) {
        wires_v = 4;
    }
    for (int v = 1; v < wires_v; ++v) {
        float y = (float)v * (height / (float)wires_v);
        if (along_x) {
            DrawLine3D((Vector3){cx - half, y, cz}, (Vector3){cx + half, y, cz}, wire);
        } else {
            DrawLine3D((Vector3){cx, y, cz - half}, (Vector3){cx, y, cz + half}, wire);
        }
    }
    int wires_h = (int)(span / 0.55f);
    for (int h = 1; h < wires_h; ++h) {
        float u = -half + (float)h * (span / (float)wires_h);
        if (along_x) {
            DrawLine3D((Vector3){cx + u, 0.05f, cz}, (Vector3){cx + u, height, cz}, wire);
        } else {
            DrawLine3D((Vector3){cx, 0.05f, cz + u}, (Vector3){cx, height, cz + u}, wire);
        }
    }
}

/* Act I — surplus bay: chain-link perimeter, olive bulkhead, shelving. */
static void md_arena_draw_descent_surplus_backdrop(float radius, float t)
{
    float wall_r = radius + 2.8f;
    float wall_h = 3.6f;
    Color wire = Fade(MD_COL_STEEL, 0.65f);
    Color post = MD_COL_OLIVE;
    Color bulk = (Color){52, 56, 42, 255};

    md_arena_draw_chainlink_wall(0.0f, -wall_r, wall_r * 1.6f, wall_h, true, wire, post);
    md_arena_draw_chainlink_wall(-wall_r, 0.0f, wall_r * 1.6f, wall_h, false, wire, post);
    md_arena_draw_chainlink_wall(wall_r, 0.0f, wall_r * 1.6f, wall_h, false, wire, post);

    /* Rear bulkhead — surplus storage bay */
    md_arena_draw_lit_cube((Vector3){0.0f, wall_h * 0.48f, -wall_r - 0.6f}, wall_r * 3.2f, wall_h,
                           0.35f, bulk);
    md_arena_draw_lit_cube((Vector3){-wall_r * 0.55f, 1.4f, -wall_r - 0.2f}, 2.4f, 2.8f, 0.55f,
                           Fade(MD_COL_MUD, 0.90f));
    md_arena_draw_lit_cube((Vector3){wall_r * 0.50f, 1.2f, -wall_r - 0.2f}, 2.0f, 2.4f, 0.50f,
                           Fade(MD_COL_RUST, 0.85f));

    /* Overhead fluoro stub — muddy wash */
    float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.05f));
    for (int i = -1; i <= 1; ++i) {
        float z = (float)i * 2.6f;
        DrawCube((Vector3){0.0f, wall_h + 0.4f, z - wall_r * 0.3f}, 8.0f, 0.10f, 0.45f,
                 Fade(MD_COL_COLD_HI, 0.35f * breath));
        DrawCube((Vector3){0.0f, wall_h + 0.25f, z - wall_r * 0.3f}, 7.2f, 0.06f, 0.30f,
                 Fade(MD_COL_COLD_HI, 0.18f * breath));
    }
}

/* Act II — strip range: corrugated panels, berm, lane markers. */
static void md_arena_draw_descent_strip_backdrop(float radius, float t)
{
    (void)t;
    float wall_r = radius + 2.6f;
    float wall_h = 3.8f;
    Color panel = (Color){78, 74, 66, 255};
    Color rib = MD_COL_STEEL;

    /* Corrugated side walls — vertical rib cubes */
    for (int side = -1; side <= 1; side += 2) {
        float x = (float)side * wall_r;
        for (int i = 0; i < 14; ++i) {
            float z = -wall_r * 0.9f + (float)i * (wall_r * 1.8f / 13.0f);
            bool out = (i & 1) == 0;
            float rib_x = x + (float)side * (out ? 0.14f : 0.04f);
            md_arena_draw_lit_cube((Vector3){rib_x, wall_h * 0.5f, z}, 0.22f, wall_h, 0.38f,
                                   out ? rib : panel);
        }
        md_arena_draw_lit_cube((Vector3){x, wall_h * 0.5f, 0.0f}, 0.30f, wall_h, wall_r * 2.0f,
                               Fade(panel, 0.55f));
    }

    /* Rear berm — earth + sandbags */
    md_arena_draw_lit_cube((Vector3){0.0f, 0.55f, -wall_r - 0.8f}, wall_r * 2.8f, 1.1f, 1.4f,
                           MD_COL_MUD);
    for (int i = -3; i <= 3; ++i) {
        float sx = (float)i * 1.1f;
        md_arena_draw_lit_cube((Vector3){sx, 0.35f, -wall_r - 0.35f}, 0.85f, 0.55f, 0.55f,
                               Fade(MD_COL_OLIVE, 0.80f));
    }

    /* Target silhouettes on berm — humanoid cutouts */
    static const float kTargetX[] = {-2.8f, 0.0f, 2.6f};
    for (int i = 0; i < 3; ++i) {
        float tx = kTargetX[i];
        float tz = -wall_r - 0.5f + (float)i * 0.05f;
        Color tgt = Fade(MD_COL_STONE_DEEP, 0.92f);
        md_arena_draw_lit_cube((Vector3){tx, 1.55f, tz}, 0.55f, 1.1f, 0.08f, tgt);
        md_arena_draw_lit_cube((Vector3){tx, 2.35f, tz}, 0.38f, 0.38f, 0.08f, tgt);
        md_arena_draw_lit_cube((Vector3){tx - 0.28f, 1.0f, tz}, 0.22f, 0.65f, 0.06f, tgt);
        md_arena_draw_lit_cube((Vector3){tx + 0.28f, 1.0f, tz}, 0.22f, 0.65f, 0.06f, tgt);
        DrawCube((Vector3){tx, 1.55f, tz + 0.06f}, 0.18f, 0.18f, 0.02f, MD_COL_HOT_HI);
    }
}

/* Act III — clean-room shaft: dark vertical shaft, fluoro tubes, sterile walls. */
static void md_arena_draw_descent_clean_backdrop(float radius, float t)
{
    float wall_r = radius + 2.4f;
    float shaft_h = 7.5f;
    Color shaft = MD_COL_STONE_DEEP;
    Color wall = (Color){48, 52, 50, 255};
    float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.12f));

    /* Dark shaft void behind the pad */
    md_arena_draw_lit_cube((Vector3){0.0f, shaft_h * 0.5f, -wall_r - 1.2f}, wall_r * 3.4f, shaft_h,
                           1.8f, shaft);
    md_arena_draw_lit_cube((Vector3){-wall_r - 0.9f, shaft_h * 0.5f, 0.0f}, 1.2f, shaft_h,
                           wall_r * 2.6f, shaft);
    md_arena_draw_lit_cube((Vector3){wall_r + 0.9f, shaft_h * 0.5f, 0.0f}, 1.2f, shaft_h,
                           wall_r * 2.6f, shaft);

    /* Sterile inner wall panels */
    md_arena_draw_lit_cube((Vector3){0.0f, 2.8f, -wall_r - 0.15f}, wall_r * 2.6f, 5.6f, 0.25f, wall);
    md_arena_draw_lit_cube((Vector3){-wall_r - 0.05f, 2.8f, 0.0f}, 0.25f, 5.6f, wall_r * 2.2f, wall);
    md_arena_draw_lit_cube((Vector3){wall_r + 0.05f, 2.8f, 0.0f}, 0.25f, 5.6f, wall_r * 2.2f, wall);

    /* Fluorescent tube quads on walls */
    Color tube = Fade(MD_COL_COLD_HI, 0.50f + 0.30f * breath);
    Color tube_dim = Fade(MD_COL_COLD, 0.25f + 0.15f * breath);
    for (int i = -2; i <= 2; ++i) {
        float z = (float)i * 2.2f;
        DrawCube((Vector3){-wall_r + 0.18f, 4.2f, z}, 0.08f, 1.6f, 0.22f, tube);
        DrawCube((Vector3){-wall_r + 0.22f, 4.2f, z}, 0.04f, 1.4f, 0.14f, tube_dim);
        DrawCube((Vector3){wall_r - 0.18f, 4.2f, z}, 0.08f, 1.6f, 0.22f, tube);
        DrawCube((Vector3){wall_r - 0.22f, 4.2f, z}, 0.04f, 1.4f, 0.14f, tube_dim);
    }
    for (int i = -1; i <= 1; ++i) {
        float x = (float)i * 3.5f;
        DrawCube((Vector3){x, 4.5f, -wall_r + 0.18f}, 1.8f, 0.08f, 0.22f, tube);
        DrawCube((Vector3){x, 4.45f, -wall_r + 0.22f}, 1.6f, 0.04f, 0.14f, tube_dim);
    }

    /* Shaft ceiling slab — darker overhang */
    md_arena_draw_lit_cube((Vector3){0.0f, shaft_h + 0.2f, 0.0f}, wall_r * 3.0f, 0.35f, wall_r * 2.8f,
                           Fade(MD_COL_STONE, 0.95f));
}

static void md_arena_draw_descent_backdrop(MdDescentKit kit, float radius, float t)
{
    switch (kit) {
    case MD_DESCENT_KIT_SURPLUS:
        md_arena_draw_descent_surplus_backdrop(radius, t);
        break;
    case MD_DESCENT_KIT_STRIP:
        md_arena_draw_descent_strip_backdrop(radius, t);
        break;
    case MD_DESCENT_KIT_CLEAN:
        md_arena_draw_descent_clean_backdrop(radius, t);
        break;
    default:
        break;
    }
}

/* Act I props — hazard tape posts, stacked crates, diesel stains. */
static void md_arena_draw_descent_surplus_props(float radius, float pulse)
{
    Color tape = Fade(MD_COL_HOT_HI, 0.75f);
    Color tape_blk = Fade(MD_COL_STONE_DEEP, 0.80f);
    Color crate = (Color){72, 58, 40, 255};

    /* Corner crate stacks */
    static const float kCrates[][2] = {{-0.72f, 0.68f}, {0.75f, 0.62f}, {-0.68f, -0.55f}};
    for (int i = 0; i < 3; ++i) {
        float cx = kCrates[i][0] * radius;
        float cz = kCrates[i][1] * radius;
        for (int layer = 0; layer < 2; ++layer) {
            float y = 0.35f + (float)layer * 0.55f;
            float s = 0.85f - (float)layer * 0.12f;
            md_arena_draw_lit_cube((Vector3){cx, y, cz}, s, s * 0.9f, s * 0.85f, crate);
        }
    }

    /* Hazard tape bollards at rim */
    for (int i = 0; i < 8; ++i) {
        float ang = (float)i * (MD_PI * 2.0f / 8.0f) + 0.2f;
        float x = cosf(ang) * radius * 0.92f;
        float z = sinf(ang) * radius * 0.92f;
        md_arena_draw_lit_cube((Vector3){x, 0.45f, z}, 0.14f, 0.90f, 0.14f, MD_COL_OLIVE);
        DrawCube((Vector3){x, 0.82f, z}, 0.28f, 0.06f, 0.28f, (i & 1) ? tape : tape_blk);
    }

    /* Diesel stain decals */
    DrawCircle3D((Vector3){-radius * 0.22f, md_arena_deck_decal_y(3), radius * 0.18f}, 1.4f,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(MD_COL_MUD, 0.55f + 0.10f * pulse));
    DrawCircle3D((Vector3){radius * 0.30f, md_arena_deck_decal_y(4), -radius * 0.12f}, 1.0f,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(MD_COL_RUST, 0.45f + 0.08f * pulse));
    DrawCircle3D((Vector3){0.1f * radius, md_arena_deck_decal_y(5), 0.35f * radius}, 0.7f,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(MD_COL_MUD, 0.40f + 0.06f * pulse));
}

/* Act II props — shell casings on rim, lane paint, brass glint. */
static void md_arena_draw_descent_strip_props(float radius, float pulse)
{
    (void)pulse;
    Color brass = MD_COL_HOT_HI;

    /* Spent shell casings scattered on rim kickboard */
    for (int i = 0; i < 22; ++i) {
        float seed = (float)i * 1.37f;
        float ang = seed * 2.4f;
        float rad = radius * (0.88f + 0.08f * fmodf(seed, 1.0f));
        float x = cosf(ang) * rad;
        float z = sinf(ang) * rad;
        DrawCube((Vector3){x, md_arena_deck_decal_y(1), z}, 0.06f, 0.10f, 0.06f, Fade(brass, 0.70f));
        DrawCube((Vector3){x + 0.03f, md_arena_deck_decal_y(2), z + 0.02f}, 0.04f, 0.06f, 0.04f,
                 Fade(MD_COL_RUST, 0.55f));
    }

    /* Firing lane chevrons toward berm */
    for (int c = -2; c <= 2; ++c) {
        float z = -radius * (0.25f + (float)(c + 2) * 0.12f);
        DrawCube((Vector3){0.0f, md_arena_deck_decal_y(1), z}, 0.8f, 0.022f, 0.12f, Fade(MD_COL_PAPER, 0.35f));
        DrawCube((Vector3){-0.35f, md_arena_deck_decal_y(1), z - 0.18f}, 0.35f, 0.022f, 0.10f,
                 Fade(MD_COL_PAPER, 0.28f));
        DrawCube((Vector3){0.35f, md_arena_deck_decal_y(1), z - 0.18f}, 0.35f, 0.022f, 0.10f,
                 Fade(MD_COL_PAPER, 0.28f));
    }
}

/* Act III props — sterile strip lanes, polymer floor wash. */
static void md_arena_draw_descent_clean_props(float radius, float t, float lab)
{
    float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.05f));
    Color lane = Fade(MD_COL_PAPER, 0.14f + 0.18f * lab);
    Color poly = Fade(MD_COL_STEEL, 0.05f + 0.08f * lab);
    Color fluoro = Fade(MD_COL_COLD_HI, (0.06f + 0.10f * lab) * breath);

    DrawCircle3D((Vector3){0.0f, 2.6f, 0.0f}, radius * 0.88f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 fluoro);
    DrawCircle3D((Vector3){0.0f, md_arena_deck_decal_y(3), 0.0f}, radius * 0.96f,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, poly);

    for (int s = -3; s <= 3; ++s) {
        float u = (float)s * (radius * 0.22f);
        DrawCube((Vector3){-radius * 0.85f, md_arena_deck_decal_y(1), u}, radius * 1.7f, 0.022f, 0.06f,
                 lane);
        DrawCube((Vector3){u, md_arena_deck_decal_y(1), -radius * 0.85f}, 0.06f, 0.022f, radius * 1.7f,
                 lane);
    }

    DrawCircle3D((Vector3){0.0f, md_arena_deck_decal_y(4), radius * 0.82f}, 1.1f,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(MD_COL_COLD, 0.12f + 0.10f * lab));
}

static void md_arena_draw_descent_kit_props(MdDescentKit kit, float radius, float t, float pulse,
                                            float lab)
{
    switch (kit) {
    case MD_DESCENT_KIT_SURPLUS:
        md_arena_draw_descent_surplus_props(radius, pulse);
        break;
    case MD_DESCENT_KIT_STRIP:
        md_arena_draw_descent_strip_props(radius, pulse);
        break;
    case MD_DESCENT_KIT_CLEAN:
        md_arena_draw_descent_clean_props(radius, t, lab);
        break;
    default:
        break;
    }
}

/* Hollow ring — NEVER use DrawCylinder for a "ring" (it fills solid caps). */
static void md_arena_draw_hollow_ring(float y, float radius, float tube_r, int segs, Color color)
{
    if (radius < 0.5f || segs < 8) {
        return;
    }
    for (int i = 0; i < segs; ++i) {
        float a0 = (float)i * (2.0f * MD_PI / (float)segs);
        float a1 = (float)(i + 1) * (2.0f * MD_PI / (float)segs);
        Vector3 p0 = {cosf(a0) * radius, y, sinf(a0) * radius};
        Vector3 p1 = {cosf(a1) * radius, y, sinf(a1) * radius};
        DrawCylinderEx(p0, p1, tube_r, tube_r, 5, color);
    }
}

static void md_arena_draw_disk(float radius)
{
    /*
     * CRITICAL: Do NOT use DrawCylinder for the fight deck.
     * Raylib's cylinder top-cap winding is backface-culled from our overhead
     * camera, so the whole arena vanished into the clear color (black void).
     * Flat cubes always show their top face.
     *
     * One concrete slab at MD_DECK_TOP — no stacked coplanar lids (z-fight fix).
     */
    Color deck = (Color){92, 84, 68, 255};       /* lit concrete */
    Color deck_inner = (Color){110, 100, 80, 255};
    Color under = (Color){48, 42, 34, 255};
    Color rail = (Color){140, 132, 112, 255};
    float d = radius * 2.0f;
    float wear_y = md_arena_deck_decal_y(0);
    float grid_y = md_arena_deck_decal_y(1);
    float rim_y = md_arena_deck_decal_y(2);

    DrawCube((Vector3){0.0f, MD_DECK_Y_CENTER - 0.14f, 0.0f}, d * 1.02f, 0.28f, d * 1.02f, under);
    DrawCube((Vector3){0.0f, MD_DECK_Y_CENTER, 0.0f}, d, MD_DECK_SLAB_H, d, deck);
    DrawCube((Vector3){0.0f, wear_y, 0.0f}, d * 0.90f, 0.018f, d * 0.90f, deck_inner);
    DrawCubeWires((Vector3){0.0f, rim_y, 0.0f}, d, 0.012f, d, Fade(rail, 0.85f));

    /* Outer kickboard ring — readable silhouette against void */
    md_arena_draw_hollow_ring(MD_DECK_TOP + 0.02f, radius * 0.98f, 0.12f, 48, rail);
    md_arena_draw_hollow_ring(MD_DECK_TOP + 0.14f, radius * 0.98f, 0.08f, 40, Fade(MD_COL_RUST, 0.70f));
    DrawCircle3D((Vector3){0.0f, rim_y, 0.0f}, radius * 0.99f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_PAPER, 0.45f));

    /* Grid ticks so the pad always reads as a surface */
    for (int i = -3; i <= 3; ++i) {
        float u = (float)i * (radius * 0.22f);
        DrawCube((Vector3){0.0f, grid_y, u}, d * 0.88f, 0.016f, 0.06f, Fade(MD_COL_STEEL, 0.35f));
        DrawCube((Vector3){u, grid_y, 0.0f}, 0.06f, 0.016f, d * 0.88f, Fade(MD_COL_STEEL, 0.35f));
    }
}

static void md_arena_crack_seg(Vector3 a, Vector3 b, Color warm, Color cool, bool use_warm,
                               float pulse)
{
    Color c = use_warm ? warm : cool;
    Color cSoft = use_warm ? Fade(MD_COL_RUST, 0.45f) : Fade(MD_COL_STEEL, 0.45f);
    float glow = 0.55f + 0.20f * pulse; /* weld bead read, not neon breath */

    a.y = md_arena_deck_decal_y(0);
    b.y = md_arena_deck_decal_y(0);
    DrawLine3D(a, b, Fade(c, glow));
    DrawCylinderEx(a, b, 0.028f, 0.018f, 5, Fade(c, 0.75f * glow));
    DrawLine3D((Vector3){a.x, md_arena_deck_decal_y(1), a.z}, (Vector3){b.x, md_arena_deck_decal_y(1), b.z},
               Fade(cSoft, glow * 0.7f));
}

static void md_arena_draw_cracks(float radius, float pulse)
{
    /* Deck weld seams / scored concrete — rust vs steel, no lava/cyan nexus. */
    const float r = radius * 0.92f;

    md_arena_crack_seg((Vector3){0.0f, 0.0f, 0.0f}, (Vector3){r * 0.55f, 0.0f, r * 0.35f}, kEmber,
                       kCyan, true, pulse);
    md_arena_crack_seg((Vector3){r * 0.55f, 0.0f, r * 0.35f}, (Vector3){r * 0.88f, 0.0f, r * 0.18f},
                       kEmber, kCyan, true, pulse);
    md_arena_crack_seg((Vector3){r * 0.28f, 0.0f, r * 0.18f}, (Vector3){r * 0.42f, 0.0f, r * 0.62f},
                       kEmber, kCyan, true, pulse);
    md_arena_crack_seg((Vector3){-r * 0.12f, 0.0f, r * 0.08f}, (Vector3){-r * 0.48f, 0.0f, r * 0.55f},
                       kEmber, kCyan, true, pulse);
    md_arena_crack_seg((Vector3){-r * 0.48f, 0.0f, r * 0.55f}, (Vector3){-r * 0.72f, 0.0f, r * 0.78f},
                       kEmber, kCyan, true, pulse);

    md_arena_crack_seg((Vector3){0.0f, 0.0f, 0.0f}, (Vector3){-r * 0.50f, 0.0f, -r * 0.40f}, kEmber,
                       kCyan, false, pulse);
    md_arena_crack_seg((Vector3){-r * 0.50f, 0.0f, -r * 0.40f},
                       (Vector3){-r * 0.85f, 0.0f, -r * 0.22f}, kEmber, kCyan, false, pulse);
    md_arena_crack_seg((Vector3){-r * 0.22f, 0.0f, -r * 0.15f},
                       (Vector3){-r * 0.15f, 0.0f, -r * 0.70f}, kEmber, kCyan, false, pulse);
    md_arena_crack_seg((Vector3){r * 0.18f, 0.0f, -r * 0.10f}, (Vector3){r * 0.62f, 0.0f, -r * 0.48f},
                       kEmber, kCyan, false, pulse);
    md_arena_crack_seg((Vector3){r * 0.62f, 0.0f, -r * 0.48f}, (Vector3){r * 0.80f, 0.0f, -r * 0.72f},
                       kEmber, kCyan, false, pulse);

    /* Center hatch scuff — flat plate, not glowing orbs. */
    DrawCube((Vector3){0.0f, md_arena_deck_decal_y(0), 0.0f}, 0.55f, 0.022f, 0.55f,
             Fade(MD_COL_STEEL, 0.55f + 0.15f * pulse));
    DrawCubeWires((Vector3){0.0f, md_arena_deck_decal_y(0), 0.0f}, 0.55f, 0.022f, 0.55f,
                  Fade(MD_COL_RIM, 0.40f));
}

static void md_arena_draw_shards(void)
{
    /* Cheap floating debris — static placements, slight size variety. */
    static const Vector3 positions[] = {
        {22.0f, 6.0f, -18.0f},  {-26.0f, 9.0f, 12.0f},  {18.0f, 14.0f, 24.0f},
        {-20.0f, 4.5f, -28.0f}, {30.0f, 11.0f, 6.0f},   {-32.0f, 16.0f, -8.0f},
        {8.0f, 20.0f, -30.0f},  {-12.0f, 7.0f, 32.0f},  {28.0f, 3.0f, -22.0f},
        {-24.0f, 13.0f, 26.0f}, {36.0f, 8.0f, 16.0f},   {-38.0f, 5.0f, -14.0f},
    };
    static const Vector3 sizes[] = {
        {1.4f, 0.5f, 0.9f}, {0.8f, 1.6f, 0.6f}, {1.1f, 0.7f, 1.3f},
        {0.6f, 0.9f, 1.5f}, {1.8f, 0.4f, 0.7f}, {0.5f, 1.2f, 0.8f},
        {1.0f, 1.0f, 0.5f}, {0.7f, 0.6f, 1.4f}, {1.3f, 0.35f, 1.0f},
        {0.9f, 1.4f, 0.55f},{1.6f, 0.6f, 0.8f}, {0.55f, 0.8f, 1.2f},
    };
    const int n = (int)(sizeof(positions) / sizeof(positions[0]));
    float t = (float)GetTime();

    for (int i = 0; i < n; i++) {
        float bob = sinf(t * 0.55f + (float)i * 1.3f) * 0.35f;
        Vector3 p = positions[i];
        p.y += bob;
        Color body = (i & 1) ? Fade(kStone, 0.70f) : Fade(kStoneDeep, 0.80f);
        Color edge = (i % 3 == 0) ? Fade(kEmber, 0.35f) : Fade(kCyanCold, 0.30f);
        DrawCubeV(p, sizes[i], body);
        DrawCubeWiresV(p, sizes[i], edge);
    }
}

/* Dust / grit flecks above the deck (no bloom orbs). */
static void md_arena_draw_drift_particles(float radius, float t)
{
    for (int i = 0; i < MD_ARENA_DRIFT_COUNT; i++) {
        float seed = (float)i * 2.618f;
        float orbit = fmodf(t * (0.08f + fmodf(seed * 0.13f, 0.12f)) + seed, 1.0f);
        float ang = seed * 1.7f + t * (0.15f + fmodf(seed, 0.25f));
        float rad = radius * (0.15f + 0.70f * fmodf(seed * 0.37f, 1.0f));
        float y = 0.25f + 1.2f * fabsf(sinf(orbit * PI)) + 0.15f * sinf(t * 1.4f + seed);
        bool warm = (i & 1) == 0;
        Color c = warm ? MD_COL_MUD : MD_COL_STEEL;
        float a = 0.18f + 0.22f * (1.0f - fabsf(orbit * 2.0f - 1.0f));
        Vector3 p = {cosf(ang) * rad, y, sinf(ang) * rad};
        float sz = 0.04f;
        DrawCube(p, sz, sz * 0.6f, sz, Fade(c, a));
    }
}

/* Rim dust falling into the shaft — grit, not neon suck. */
static void md_arena_draw_suck_particles(float radius, float t)
{
    for (int i = 0; i < MD_ARENA_SUCK_COUNT; i++) {
        float seed = (float)i * 1.913f;
        float life = fmodf(t * (0.35f + fmodf(seed * 0.07f, 0.25f)) + seed * 0.31f, 1.0f);
        float ang0 = seed * 2.1f;
        float swirl = ang0 + life * 2.8f + t * 0.4f;
        float rad = radius * (1.02f - life * 0.55f);
        float y = 0.12f - life * 1.6f;
        bool warm = (i % 3) != 0;
        Color c = warm ? MD_COL_RUST : MD_COL_STEEL;
        float a = (1.0f - life) * 0.40f;
        Vector3 p = {cosf(swirl) * rad, y, sinf(swirl) * rad};
        float sz = 0.035f + (1.0f - life) * 0.04f;
        DrawCube(p, sz, sz, sz, Fade(c, a));
    }
}

/* Hollow Crown — service shaft: oil stain + rust lip, no energy hearth. */
static void md_arena_draw_crown_well(const MdArenaHole *h, float pulse, float t)
{
    float r = h->radius;
    Vector3 c = {h->cx, 0.0f, h->cz};
    (void)pulse;

    /* Cut the deck: nested concrete shaft into black. */
    DrawCylinder((Vector3){c.x, -0.05f, c.z}, r, r, 0.12f, 40, (Color){14, 12, 10, 255});
    DrawCylinder((Vector3){c.x, -0.70f, c.z}, r * 0.98f, r * 0.88f, 0.75f, 36, kStoneDeep);
    DrawCylinder((Vector3){c.x, -1.55f, c.z}, r * 0.86f, r * 0.55f, 1.05f, 28,
                 (Color){12, 10, 8, 255});
    DrawCylinder((Vector3){c.x, -2.40f, c.z}, r * 0.50f, r * 0.18f, 0.95f, 20,
                 (Color){8, 6, 5, 255});

    /* Raised iron lip + hazard paint ticks. */
    float lip_y = md_arena_deck_decal_y(2);
    DrawCylinderWires((Vector3){c.x, lip_y, c.z}, r * 1.02f, r * 1.02f, 0.10f, 40, MD_COL_STEEL);
    DrawCircle3D((Vector3){c.x, lip_y, c.z}, r * 1.01f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_STEEL, 0.55f));
    DrawCircle3D((Vector3){c.x, md_arena_deck_decal_y(3), c.z}, r * 1.06f, (Vector3){1.0f, 0.0f, 0.0f},
                 90.0f, Fade(MD_COL_OLIVE, 0.18f));

    /* Oil film lower in the shaft — flat discs, not glowing orbs. */
    DrawCircle3D((Vector3){c.x, -0.45f, c.z}, r * 0.78f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade((Color){28, 24, 18, 255}, 0.55f));
    DrawCircle3D((Vector3){c.x, -0.95f, c.z}, r * 0.50f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade((Color){18, 14, 10, 255}, 0.70f));
    DrawCube((Vector3){c.x, -1.20f, c.z}, 0.55f, 0.12f, 0.55f, Fade(MD_COL_RUST, 0.40f));

    /* Debris grit falling in — cubes, not energy motes. */
    for (int i = 0; i < 12; i++) {
        float seed = (float)i * 1.73f;
        float life = fmodf(t * (0.22f + fmodf(seed * 0.09f, 0.2f)) + seed, 1.0f);
        float ang = seed * 2.4f + life * 1.2f;
        float rad = r * (0.90f - life * 0.70f);
        float y = 0.06f - life * 2.0f;
        Color ccol = (i & 1) ? MD_COL_STEEL : MD_COL_RUST;
        float a = (1.0f - life) * 0.45f;
        float sz = 0.04f + (1.0f - life) * 0.035f;
        DrawCube((Vector3){c.x + cosf(ang) * rad, y, c.z + sinf(ang) * rad}, sz, sz, sz,
                 Fade(ccol, a));
    }
}

/* Spire Walk — planked bridge beam over void. */
static void md_arena_draw_spire_bridge(const MdArenaBridge *b, float pulse, float t)
{
    float dx = b->bx - b->ax;
    float dz = b->bz - b->az;
    float len = sqrtf(dx * dx + dz * dz);
    if (len < 0.05f) {
        return;
    }
    float px = -dz / len;
    float pz = dx / len;
    float hw = b->half_width;

    /* Flat stacked decks (no fat cylinder caps facing the camera). */
    md_arena_draw_bridge_box(b->ax, b->az, b->bx, b->bz, -0.10f, hw * 1.02f, 0.16f, kStoneDeep);
    md_arena_draw_bridge_box(b->ax, b->az, b->bx, b->bz, 0.00f, hw, 0.10f, kStone);
    md_arena_draw_bridge_box(b->ax, b->az, b->bx, b->bz, 0.06f, hw * 0.94f, 0.06f,
                             (Color){34, 31, 36, 255});

    /* Cross-planks. */
    int n = (int)(len / 0.78f);
    if (n < 2) {
        n = 2;
    }
    for (int i = 0; i <= n; i++) {
        float u = (float)i / (float)n;
        float x = b->ax + dx * u;
        float z = b->az + dz * u;
        float wobble = 0.012f * sinf(t * 1.1f + (float)i * 0.7f);
        Vector3 p0 = {x - px * hw * 0.96f, 0.05f + wobble, z - pz * hw * 0.96f};
        Vector3 p1 = {x + px * hw * 0.96f, 0.05f + wobble, z + pz * hw * 0.96f};
        Color plank = (i & 1) ? (Color){38, 35, 40, 255} : (Color){24, 22, 26, 255};
        DrawCylinderEx(p0, p1, 0.07f, 0.06f, 4, plank);
        if ((i % 3) == 0) {
            DrawLine3D(p0, p1, Fade(kRim, 0.18f + 0.08f * pulse));
        }
    }

    /* Rust / steel edge rails — painted pipe, not energy. */
    Vector3 e0a = {b->ax + px * hw, 0.06f, b->az + pz * hw};
    Vector3 e0b = {b->bx + px * hw, 0.06f, b->bz + pz * hw};
    Vector3 e1a = {b->ax - px * hw, 0.06f, b->az - pz * hw};
    Vector3 e1b = {b->bx - px * hw, 0.06f, b->bz - pz * hw};
    DrawLine3D(e0a, e0b, Fade(MD_COL_RUST, 0.40f + 0.12f * pulse));
    DrawLine3D(e1a, e1b, Fade(MD_COL_STEEL, 0.35f + 0.10f * pulse));
    DrawCylinderEx(e0a, e0b, 0.03f, 0.025f, 4, Fade(MD_COL_RUST, 0.55f));
    DrawCylinderEx(e1a, e1b, 0.03f, 0.025f, 4, Fade(MD_COL_STEEL, 0.50f));
}

static void md_arena_draw_spire_void(float radius, float pulse, float t)
{
    /* Dusty void under the cross — no glowing hearths. */
    DrawCircle3D((Vector3){0.0f, -0.55f, 0.0f}, radius * 1.10f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_OLIVE, 0.10f + 0.04f * pulse));
    DrawCircle3D((Vector3){0.0f, -0.95f, 0.0f}, radius * 0.85f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_RUST, 0.08f + 0.04f * pulse));
    DrawCircle3D((Vector3){0.0f, -1.35f, 0.0f}, radius * 1.20f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade((Color){8, 7, 6, 255}, 0.60f));
    DrawCube((Vector3){0.0f, -1.35f, 0.0f}, 0.9f, 0.15f, 0.9f, Fade(MD_COL_STONE_DEEP, 0.55f));

    /* Grit flecks drifting under the bridges. */
    for (int i = 0; i < 18; i++) {
        float seed = (float)i * 2.17f;
        float ang = seed + t * (0.10f + fmodf(seed, 0.2f));
        float rad = radius * (0.25f + 0.70f * fmodf(seed * 0.41f, 1.0f));
        float y = -0.35f - 1.4f * fmodf(seed * 0.33f, 1.0f) + 0.15f * sinf(t + seed);
        Color c = (i & 1) ? MD_COL_STEEL : MD_COL_RUST;
        float a = 0.14f + 0.08f * (0.5f + 0.5f * sinf(t * 1.1f + seed));
        float sz = 0.05f + 0.03f * fmodf(seed, 1.0f);
        DrawCube((Vector3){cosf(ang) * rad, y, sinf(ang) * rad}, sz, sz, sz, Fade(c, a));
    }
}

static void md_arena_draw_spawn_pad(Vector3 p, float radius, Color accent, float pulse)
{
    if (radius < 0.2f) {
        return;
    }
    float d = radius * 2.0f;
    float pad_y = md_arena_deck_decal_y(1);
    DrawCube((Vector3){p.x, pad_y, p.z}, d * 0.92f, 0.020f, d * 0.92f, (Color){78, 70, 56, 255});
    DrawCubeWires((Vector3){p.x, md_arena_deck_decal_y(2), p.z}, d * 0.92f, 0.012f, d * 0.92f,
                  Fade(accent, 0.55f + 0.25f * pulse));
}

/* Twin Moats — paired wells with a soft diagonal read between them. */
static void md_arena_draw_moats_pair(const MdArenaDef *def, float pulse, float t)
{
    if (def == NULL || def->hole_count < 2) {
        return;
    }

    const MdArenaHole *a = &def->holes[0];
    const MdArenaHole *b = &def->holes[1];

    /* Diagonal seam between moats — spacing identity without changing collision. */
    Vector3 p0 = {a->cx, md_arena_deck_decal_y(0), a->cz};
    Vector3 p1 = {b->cx, md_arena_deck_decal_y(0), b->cz};
    DrawLine3D(p0, p1, Fade(kRim, 0.22f + 0.10f * pulse));
    DrawCylinderEx(p0, p1, 0.04f, 0.03f, 6, Fade(kStoneDeep, 0.85f));

    float mx = 0.5f * (a->cx + b->cx);
    float mz = 0.5f * (a->cz + b->cz);
    /* Survey marker plate between moats — painted steel, not nexus orb. */
    DrawCube((Vector3){mx, md_arena_deck_decal_y(1), mz}, 0.35f, 0.06f, 0.35f, Fade(MD_COL_STEEL, 0.70f));
    DrawCubeWires((Vector3){mx, md_arena_deck_decal_y(1), mz}, 0.35f, 0.06f, 0.35f,
                  Fade(MD_COL_RUST, 0.55f));

    /* Paired outer accents: rust lip A, olive lip B. */
    DrawCircle3D((Vector3){a->cx, md_arena_deck_decal_y(2), a->cz}, a->radius * 1.12f,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(MD_COL_RUST, 0.22f + 0.08f * pulse));
    DrawCircle3D((Vector3){b->cx, md_arena_deck_decal_y(2), b->cz}, b->radius * 1.12f,
                 (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(MD_COL_OLIVE, 0.22f + 0.08f * pulse));

    /* Short paired ticks along the diagonal — twin-wound read. */
    float dx = b->cx - a->cx;
    float dz = b->cz - a->cz;
    float len = sqrtf(dx * dx + dz * dz);
    if (len > 0.1f) {
        float nx = -dz / len;
        float nz = dx / len;
        for (int i = 1; i <= 3; ++i) {
            float u = (float)i / 4.0f;
            float x = a->cx + dx * u;
            float z = a->cz + dz * u;
            float tick = 0.55f + 0.08f * sinf(t * 1.8f + (float)i);
            Color c = (i & 1) ? MD_COL_RUST : MD_COL_STEEL;
            DrawLine3D((Vector3){x - nx * tick, md_arena_deck_decal_y(1), z - nz * tick},
                       (Vector3){x + nx * tick, md_arena_deck_decal_y(1), z + nz * tick},
                       Fade(c, 0.28f + 0.12f * pulse));
        }
    }
}

/* Soft diagonal cracks — less radial drama than Crown, more twin-axis. */
static void md_arena_draw_moats_cracks(float radius, float pulse)
{
    const float r = radius * 0.90f;
    /* Diagonal primary (aligned with moat axis) */
    md_arena_crack_seg((Vector3){-r * 0.72f, 0.0f, r * 0.42f}, (Vector3){-r * 0.18f, 0.0f, r * 0.10f},
                       kEmber, kCyan, true, pulse);
    md_arena_crack_seg((Vector3){r * 0.18f, 0.0f, -r * 0.10f}, (Vector3){r * 0.72f, 0.0f, -r * 0.42f},
                       kEmber, kCyan, false, pulse);
    /* Soft cross-axis veins */
    md_arena_crack_seg((Vector3){-r * 0.55f, 0.0f, -r * 0.48f}, (Vector3){-r * 0.10f, 0.0f, -r * 0.08f},
                       kEmber, kCyan, false, pulse);
    md_arena_crack_seg((Vector3){r * 0.10f, 0.0f, r * 0.08f}, (Vector3){r * 0.55f, 0.0f, r * 0.48f},
                       kEmber, kCyan, true, pulse);
    md_arena_crack_seg((Vector3){-r * 0.35f, 0.0f, r * 0.70f}, (Vector3){-r * 0.08f, 0.0f, r * 0.22f},
                       kEmber, kCyan, true, pulse);
    md_arena_crack_seg((Vector3){r * 0.08f, 0.0f, -r * 0.22f}, (Vector3){r * 0.35f, 0.0f, -r * 0.70f},
                       kEmber, kCyan, false, pulse);
}

/* Shard Garden — jagged bridge pane over void (Spire plank adapted). */
static void md_arena_draw_garden_bridge(const MdArenaBridge *b, float pulse, float t, int idx)
{
    float dx = b->bx - b->ax;
    float dz = b->bz - b->az;
    float len = sqrtf(dx * dx + dz * dz);
    if (len < 0.05f) {
        return;
    }
    float px = -dz / len;
    float pz = dx / len;
    float hw = b->half_width;
    bool warm_rail = (idx % 2) == 0;

    /* Flat decks — avoid fat CylinderEx end-caps. */
    md_arena_draw_bridge_box(b->ax, b->az, b->bx, b->bz, -0.10f, hw * 1.00f, 0.14f, kStoneDeep);
    md_arena_draw_bridge_box(b->ax, b->az, b->bx, b->bz, 0.00f, hw * 0.96f, 0.08f,
                             (Color){26, 24, 28, 255});
    md_arena_draw_bridge_box(b->ax, b->az, b->bx, b->bz, 0.05f, hw * 0.88f, 0.05f,
                             (Color){32, 29, 34, 255});

    /* Jagged shard plates — uneven width / height along the span. */
    int n = (int)(len / 0.62f);
    if (n < 3) {
        n = 3;
    }
    if (n > 18) {
        n = 18; /* keep draw budget bounded */
    }
    for (int i = 0; i <= n; i++) {
        float u = (float)i / (float)n;
        float x = b->ax + dx * u;
        float z = b->az + dz * u;
        float jagged = 0.78f + 0.22f * fabsf(sinf((float)i * 2.3f + (float)idx * 0.9f));
        float wobble = 0.018f * sinf(t * 1.35f + (float)i * 0.95f + (float)idx);
        float half = hw * jagged * 0.98f;
        Vector3 p0 = {x - px * half, 0.05f + wobble, z - pz * half};
        Vector3 p1 = {x + px * half, 0.05f + wobble * 0.7f, z + pz * half};
        Color plate = (i & 1) ? (Color){40, 36, 42, 255} : (Color){22, 20, 24, 255};
        float thick = 0.045f + 0.035f * fmodf((float)(i + idx) * 0.37f, 1.0f);
        DrawCylinderEx(p0, p1, thick, thick * 0.75f, 3, plate);
        if ((i % 2) == 0) {
            Color chip = warm_rail ? MD_COL_RUST : MD_COL_STEEL;
            DrawLine3D(p0, p1, Fade(chip, 0.16f + 0.10f * pulse));
        }
        /* Occasional broken corner flecks — scrap cubes. */
        if ((i % 4) == 1) {
            Vector3 tip = {x + px * half * 1.08f, 0.07f + wobble, z + pz * half * 1.08f};
            DrawCube(tip, 0.08f, 0.06f, 0.08f,
                     Fade(warm_rail ? MD_COL_HOT_HI : MD_COL_STEEL, 0.40f + 0.10f * pulse));
        }
    }

    /* Broken edge rails — discontinuous, more scrap than neon. */
    Vector3 e0a = {b->ax + px * hw, 0.06f, b->az + pz * hw};
    Vector3 e0b = {b->bx + px * hw, 0.06f, b->bz + pz * hw};
    Vector3 e1a = {b->ax - px * hw, 0.06f, b->az - pz * hw};
    Vector3 e1b = {b->bx - px * hw, 0.06f, b->bz - pz * hw};
    Color rail_a = warm_rail ? MD_COL_RUST : MD_COL_STEEL;
    Color rail_b = warm_rail ? MD_COL_STEEL : MD_COL_RUST;
    DrawLine3D(e0a, e0b, Fade(rail_a, 0.28f + 0.12f * pulse));
    DrawLine3D(e1a, e1b, Fade(rail_b, 0.26f + 0.10f * pulse));

    /* Segmented rail dashes instead of continuous Spire cylinders. */
    for (int s = 0; s < 5; ++s) {
        float u0 = (float)s / 5.0f;
        float u1 = u0 + 0.12f;
        if (u1 > 1.0f) {
            u1 = 1.0f;
        }
        Vector3 r0 = {e0a.x + (e0b.x - e0a.x) * u0, 0.07f, e0a.z + (e0b.z - e0a.z) * u0};
        Vector3 r1 = {e0a.x + (e0b.x - e0a.x) * u1, 0.07f, e0a.z + (e0b.z - e0a.z) * u1};
        Vector3 s0 = {e1a.x + (e1b.x - e1a.x) * u0, 0.07f, e1a.z + (e1b.z - e1a.z) * u0};
        Vector3 s1 = {e1a.x + (e1b.x - e1a.x) * u1, 0.07f, e1a.z + (e1b.z - e1a.z) * u1};
        DrawCylinderEx(r0, r1, 0.025f, 0.02f, 3, Fade(warm_rail ? MD_COL_HOT_HI : MD_COL_COLD, 0.50f));
        DrawCylinderEx(s0, s1, 0.025f, 0.02f, 3, Fade(warm_rail ? MD_COL_COLD : MD_COL_HOT_HI, 0.45f));
    }
}

static void md_arena_draw_garden_void(float radius, float pulse, float t)
{
    /* Fractured void under the panes — mud wash, no energy beds. */
    DrawCircle3D((Vector3){0.0f, -0.50f, 0.0f}, radius * 1.12f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_OLIVE, 0.09f + 0.04f * pulse));
    DrawCircle3D((Vector3){0.0f, -0.88f, 0.0f}, radius * 0.78f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_RUST, 0.09f + 0.04f * pulse));
    DrawCircle3D((Vector3){0.0f, -1.15f, 0.0f}, radius * 0.48f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_STEEL, 0.07f + 0.03f * pulse));
    DrawCircle3D((Vector3){0.0f, -1.40f, 0.0f}, radius * 1.22f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade((Color){6, 5, 4, 255}, 0.60f));

    /* Scrap crates in the void — garden beds become junk piles. */
    DrawCube((Vector3){-2.4f, -1.35f, 1.8f}, 0.55f, 0.22f, 0.45f, Fade(MD_COL_RUST, 0.45f));
    DrawCube((Vector3){2.6f, -1.45f, -1.6f}, 0.48f, 0.18f, 0.40f, Fade(MD_COL_STEEL, 0.40f));
    DrawCube((Vector3){0.0f, -1.55f, 0.0f}, 0.35f, 0.14f, 0.35f, Fade(MD_COL_STONE_DEEP, 0.55f));

    /* Grit motes. */
    for (int i = 0; i < 16; i++) {
        float seed = (float)i * 2.41f;
        float ang = seed + t * (0.08f + fmodf(seed, 0.18f));
        float rad = radius * (0.20f + 0.72f * fmodf(seed * 0.39f, 1.0f));
        float y = -0.30f - 1.5f * fmodf(seed * 0.29f, 1.0f) + 0.14f * sinf(t * 1.1f + seed);
        Color c = (i % 3 == 0) ? MD_COL_HOT_HI : ((i & 1) ? MD_COL_STEEL : MD_COL_RUST);
        float a = 0.12f + 0.08f * (0.5f + 0.5f * sinf(t * 1.2f + seed));
        float sz = 0.045f + 0.025f * fmodf(seed, 1.0f);
        DrawCube((Vector3){cosf(ang) * rad, y, sinf(ang) * rad}, sz, sz, sz, Fade(c, a));
    }
}

void md_arena_draw(const MdFightState *fight)
{
    float radius = MD_ARENA_RADIUS;
    if (fight != NULL && fight->arena_radius > 0.5f) {
        radius = fight->arena_radius;
    }

    MdArenaId aid = MD_ARENA_CLASSIC;
    const MdArenaDef *def = NULL;
    if (fight != NULL) {
        aid = md_arena_clamp_id(fight->arena_id);
        def = md_arena_get(aid);
        if (def != NULL) {
            radius = def->outer_radius;
        }
    }

    float t = (float)GetTime();
    float crack_pulse = 0.5f + 0.5f * sinf(t * 2.2f);

    MdDescentKit descent_kit = md_arena_descent_kit(fight, aid);
    if (descent_kit != MD_DESCENT_KIT_NONE) {
        md_arena_draw_descent_backdrop(descent_kit, radius, t);
    }

    md_arena_draw_shards();

    if (aid == MD_ARENA_SPIRE_WALK && def != NULL) {
        md_arena_draw_spire_void(radius, crack_pulse, t);
        for (int i = 0; i < def->bridge_count; ++i) {
            md_arena_draw_spire_bridge(&def->bridges[i], crack_pulse, t);
        }
        md_arena_draw_spawn_pad(def->spawn_player, def->spawn_pad_radius, kEmber, crack_pulse);
        md_arena_draw_spawn_pad(def->spawn_rival, def->spawn_pad_radius, kCyan, crack_pulse);
    } else if (aid == MD_ARENA_SHARD_GARDEN && def != NULL) {
        md_arena_draw_garden_void(radius, crack_pulse, t);
        for (int i = 0; i < def->bridge_count; ++i) {
            md_arena_draw_garden_bridge(&def->bridges[i], crack_pulse, t, i);
        }
        md_arena_draw_spawn_pad(def->spawn_player, def->spawn_pad_radius, kEmber, crack_pulse);
        md_arena_draw_spawn_pad(def->spawn_rival, def->spawn_pad_radius, kCyan, crack_pulse);
    } else if (aid == MD_ARENA_HOLLOW_CROWN && def != NULL && def->hole_count > 0) {
        md_arena_draw_disk(radius);
        for (int i = 0; i < def->hole_count; ++i) {
            md_arena_draw_crown_well(&def->holes[i], crack_pulse, t);
        }
        md_arena_draw_cracks(radius, crack_pulse);
        md_arena_draw_spawn_pad(def->spawn_player, def->spawn_pad_radius, kEmber, crack_pulse);
        md_arena_draw_spawn_pad(def->spawn_rival, def->spawn_pad_radius, kCyan, crack_pulse);
    } else if (aid == MD_ARENA_TWIN_MOATS && def != NULL && def->hole_count > 0) {
        md_arena_draw_disk(radius);
        for (int i = 0; i < def->hole_count; ++i) {
            md_arena_draw_crown_well(&def->holes[i], crack_pulse, t);
        }
        md_arena_draw_moats_pair(def, crack_pulse, t);
        md_arena_draw_moats_cracks(radius, crack_pulse);
        md_arena_draw_spawn_pad(def->spawn_player, def->spawn_pad_radius, kEmber, crack_pulse);
        md_arena_draw_spawn_pad(def->spawn_rival, def->spawn_pad_radius, kCyan, crack_pulse);
    } else if (aid == MD_ARENA_CAGE) {
        /* Iron cage — cube deck (no culled cylinder lid) + visible bars. */
        static const Color kIron = {70, 68, 62, 255};
        static const Color kIronDark = {48, 46, 42, 255};
        static const Color kIronHi = {120, 116, 104, 255};
        static const Color kIronRust = {90, 62, 42, 255};

        md_arena_draw_disk(radius);
        DrawCube((Vector3){0.0f, md_arena_deck_decal_y(3), 0.0f}, radius * 1.9f, 0.018f, radius * 1.9f,
                 Fade(kIronDark, 0.40f));

        md_arena_draw_cracks(radius * 0.88f, crack_pulse * 0.75f);

        const int bar_count = 32;
        const float bar_r = radius - 0.18f;
        const float bar_h = 3.55f;
        const float rail_mid_y = bar_h * 0.48f;
        const float rail_top_y = bar_h - 0.08f;

        for (int i = 0; i < bar_count; ++i) {
            float ang = (float)i * (2.0f * 3.14159265f / (float)bar_count);
            float x = cosf(ang) * bar_r;
            float z = sinf(ang) * bar_r;
            bool post = (i % 4) == 0;
            float r0 = post ? 0.16f : 0.09f;
            float r1 = post ? 0.13f : 0.075f;
            Color bar_c = post ? kIron : kIronDark;
            DrawCylinderEx((Vector3){x, 0.0f, z}, (Vector3){x, bar_h, z}, r0, r1, 6, bar_c);
            if (post) {
                DrawCube((Vector3){x, 0.08f, z}, r0 * 3.0f, 0.14f, r0 * 3.0f, kIronHi);
                DrawCube((Vector3){x, bar_h - 0.05f, z}, r1 * 2.8f, 0.12f, r1 * 2.8f, kIronHi);
            }
            /* Thin ember kiss on every other bar — heat of the slugfest. */
            if ((i & 1) == 0) {
                DrawCylinderEx((Vector3){x, 0.15f, z}, (Vector3){x, 0.55f, z}, r0 * 0.55f,
                               r0 * 0.35f, 4, Fade(kEmber, 0.22f + 0.10f * crack_pulse));
            }
        }

        /* Horizontal rails — mid band + top ring. */
        for (int i = 0; i < bar_count; ++i) {
            float a0 = (float)i * (2.0f * 3.14159265f / (float)bar_count);
            float a1 = (float)(i + 1) * (2.0f * 3.14159265f / (float)bar_count);
            Vector3 p0 = {cosf(a0) * bar_r, rail_mid_y, sinf(a0) * bar_r};
            Vector3 p1 = {cosf(a1) * bar_r, rail_mid_y, sinf(a1) * bar_r};
            Vector3 t0 = {cosf(a0) * bar_r, rail_top_y, sinf(a0) * bar_r};
            Vector3 t1 = {cosf(a1) * bar_r, rail_top_y, sinf(a1) * bar_r};
            DrawCylinderEx(p0, p1, 0.06f, 0.06f, 4, kIron);
            DrawCylinderEx(t0, t1, 0.08f, 0.08f, 5, kIronHi);
            /* Lower kick-rail near the deck. */
            Vector3 k0 = {cosf(a0) * bar_r, 0.42f, sinf(a0) * bar_r};
            Vector3 k1 = {cosf(a1) * bar_r, 0.42f, sinf(a1) * bar_r};
            DrawCylinderEx(k0, k1, 0.05f, 0.05f, 4, kIronRust);
        }

        /* Heavy top ring — hollow tube only. DrawCylinder would fill a solid lid
         * that occludes the entire pit from the duel camera. */
        md_arena_draw_hollow_ring(rail_top_y, bar_r, 0.11f, bar_count, kIron);
        md_arena_draw_hollow_ring(rail_top_y + 0.10f, bar_r + 0.04f, 0.07f, bar_count, kIronHi);
        DrawCircle3D((Vector3){0.0f, rail_top_y + 0.14f, 0.0f}, bar_r, (Vector3){1.0f, 0.0f, 0.0f},
                     90.0f, Fade(kEmber, 0.10f + 0.08f * crack_pulse));

        /* Interior corner ribs — match collision stubs in arena_cage.c. */
        if (def != NULL) {
            for (int i = 0; i < def->wall_count; ++i) {
                const MdArenaWallSeg *w = &def->walls[i];
                float mx = 0.5f * (w->ax + w->bx);
                float mz = 0.5f * (w->az + w->bz);
                float rib_h = 2.1f;
                DrawCylinderEx((Vector3){mx, 0.0f, mz}, (Vector3){mx, rib_h, mz}, 0.28f, 0.22f, 8,
                               kIronDark);
                DrawCube((Vector3){mx, 0.10f, mz}, 0.80f, 0.16f, 0.80f, kIron);
                DrawCube((Vector3){mx, rib_h - 0.05f, mz}, 0.60f, 0.14f, 0.60f, kIronHi);
                DrawCylinderEx((Vector3){w->ax, 0.55f, w->az}, (Vector3){w->bx, 0.55f, w->bz}, 0.07f,
                               0.07f, 4, kIronRust);
            }
        }
    } else {
        md_arena_draw_disk(radius);
        md_arena_draw_cracks(radius, crack_pulse);
        /* Bay Pad rim is already drawn inside md_arena_draw_disk. */
    }

    /* Bridge floors own their void motes; sealed pads skip rim suck. */
    if (aid != MD_ARENA_SPIRE_WALK && aid != MD_ARENA_SHARD_GARDEN) {
        md_arena_draw_drift_particles(radius, t);
        bool lethal_rim = (def != NULL) ? def->rim_lethal : true;
        if (aid != MD_ARENA_CAGE && lethal_rim) {
            md_arena_draw_suck_particles(radius, t);
        }
    }

    /* Soft under-deck wash — mud/rust, not neon void. */
    DrawCircle3D((Vector3){0.0f, -0.55f, 0.0f}, radius * 1.08f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_RUST, 0.14f + 0.05f * crack_pulse));
    DrawCircle3D((Vector3){0.0f, -0.70f, 0.0f}, radius * 1.20f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_OLIVE, 0.10f + 0.04f * crack_pulse));

    /* RF7: Descent environment kits — unique walls/props per Act (nodes 1-3 / 4-6 / 7-8). */
    if (descent_kit != MD_DESCENT_KIT_NONE) {
        float deep = 0.0f;
        float lab = 0.0f;
        if (fight != NULL) {
            deep = fight->rr_copy_fidelity;
            if (deep < 0.0f) {
                deep = 0.0f;
            }
            if (deep > 1.0f) {
                deep = 1.0f;
            }
            int node = fight->rr_descent_node;
            float band = 0.0f;
            if (node >= 7) {
                band = 0.85f;
            } else if (node >= 4) {
                band = 0.45f;
            } else {
                band = 0.12f;
            }
            lab = deep > band ? deep : band;
            if (fight->rr_prime_equal) {
                lab = 1.0f;
            }
        }
        float surplus = 1.0f - lab;

        if (descent_kit == MD_DESCENT_KIT_SURPLUS && surplus > 0.08f) {
            /* Hazard tape chevrons + olive deck wash — surplus bay floor skin. */
            Color olive = Fade(MD_COL_OLIVE, 0.10f + 0.10f * surplus);
            Color tape = Fade(MD_COL_HOT_HI, 0.22f + 0.18f * surplus);
            Color tape_blk = Fade(MD_COL_STONE_DEEP, 0.28f + 0.20f * surplus);
            DrawCircle3D((Vector3){0.0f, md_arena_deck_decal_y(4), 0.0f}, radius * 0.94f,
                         (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, olive);
            for (int s = -2; s <= 2; ++s) {
                float z = (float)s * (radius * 0.28f);
                Vector3 a = {-radius * 0.78f, md_arena_deck_decal_y(5), z};
                Vector3 b = {radius * 0.78f, md_arena_deck_decal_y(5), z};
                DrawCylinderEx(a, b, 0.06f, 0.05f, 4, tape);
                DrawCylinderEx((Vector3){a.x, md_arena_deck_decal_y(6), a.z + 0.14f},
                               (Vector3){b.x, md_arena_deck_decal_y(6), b.z + 0.14f}, 0.04f, 0.035f,
                               4, tape_blk);
            }
            static const float kTick[4][2] = {
                {0.62f, 0.62f}, {-0.62f, 0.62f}, {0.62f, -0.62f}, {-0.62f, -0.62f}};
            for (int i = 0; i < 4; ++i) {
                float tx = kTick[i][0] * radius;
                float tz = kTick[i][1] * radius;
                DrawCube((Vector3){tx, md_arena_deck_decal_y(5), tz}, 0.55f, 0.022f, 0.12f,
                         Fade(tape, 0.55f));
                DrawCube((Vector3){tx, md_arena_deck_decal_y(5), tz}, 0.12f, 0.022f, 0.55f,
                         Fade(tape, 0.55f));
            }
        }

        md_arena_draw_descent_kit_props(descent_kit, radius, t, crack_pulse, lab);
    }

    /* RF5: Prime Draft chamber — briefing-room equal lighting (fluorescent wash). */
    if (fight != NULL && fight->rr_prime_equal) {
        float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.15f));
        Color fluoro = Fade((Color){210, 205, 190, 255}, 0.10f + 0.06f * breath);
        Color strip = Fade((Color){180, 190, 200, 255}, 0.14f + 0.08f * breath);
        DrawCircle3D((Vector3){0.0f, 2.8f, 0.0f}, radius * 0.92f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     fluoro);
        DrawCircle3D((Vector3){0.0f, md_arena_deck_decal_y(6), 0.0f}, radius * 0.96f,
                     (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade((Color){200, 198, 185, 255}, 0.08f + 0.04f * breath));
        /* Equal pads under both frames — same weight, same light. */
        DrawCircle3D((Vector3){-4.2f, md_arena_deck_decal_y(7), 0.0f}, 1.55f,
                     (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, strip);
        DrawCircle3D((Vector3){4.2f, md_arena_deck_decal_y(7), 0.0f}, 1.55f,
                     (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, strip);
    }

    /* Staredown: brighter rim so the arena holds the eye before FIGHT. */
    if (fight != NULL && fight->present.phase == MD_PRESENT_STAREDOWN) {
        float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.4f));
        float zoom_hint = fight->present.cam_zoom;
        if (zoom_hint < 0.0f) {
            zoom_hint = 0.0f;
        }
        if (zoom_hint > 1.0f) {
            zoom_hint = 1.0f;
        }
        float presence = 0.85f + 0.35f * zoom_hint;
        DrawCylinderWires((Vector3){0.0f, md_arena_deck_decal_y(8), 0.0f}, radius * 1.01f,
                          radius * 1.01f, 0.08f, 64,
                          Fade(WHITE, (0.40f + 0.45f * breath) * presence));
        DrawCircle3D((Vector3){0.0f, md_arena_deck_decal_y(9), 0.0f}, radius * 1.005f,
                     (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(kEmberHot, (0.48f + 0.40f * breath) * presence));
        DrawCircle3D((Vector3){0.0f, md_arena_deck_decal_y(10), 0.0f}, radius * 0.72f,
                     (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(MD_COL_PAPER, (0.10f + 0.12f * breath) * presence));
    }
}

void md_arena_draw_overlay(void)
{
    /* Light edge wash only — heavy vignette was eating the whole fight plate. */
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float t = (float)GetTime();
    float pulse = 0.5f + 0.5f * sinf(t * 1.6f);
    Color void_edge = {18, 16, 12, (unsigned char)(36.0f + 10.0f * pulse)};
    Color rust_edge = {56, 32, 16, (unsigned char)(28.0f + 8.0f * pulse)};
    Color olive_edge = {24, 28, 18, (unsigned char)(22.0f + 6.0f * pulse)};

    int band = sh / 14;
    if (band < 28) {
        band = 28;
    }
    DrawRectangle(0, 0, sw, band, void_edge);
    DrawRectangle(0, sh - band, sw, band, void_edge);
    int side = sw / 18;
    if (side < 22) {
        side = 22;
    }
    DrawRectangle(0, 0, side, sh, void_edge);
    DrawRectangle(sw - side, 0, side, sh, void_edge);

    DrawRectangle(0, 0, sw, 5, rust_edge);
    DrawRectangle(0, sh - 5, sw, 5, olive_edge);
}
