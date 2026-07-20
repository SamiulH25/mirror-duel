#include "render/arena.h"

#include "raylib.h"

#include <stddef.h>

/* Obsidian / void palette */
static const Color kStone = {28, 26, 30, 255};
static const Color kStoneDeep = {16, 14, 18, 255};
static const Color kRim = {210, 200, 190, 255};
static const Color kEmber = {255, 110, 42, 255};
static const Color kEmberHot = {255, 180, 70, 255};
static const Color kCyan = {70, 210, 230, 255};
static const Color kCyanCold = {40, 140, 180, 255};

static void md_arena_draw_disk(float radius)
{
    /* Slightly recessed body + raised lip for thickness read. */
    DrawCylinder((Vector3){0.0f, -0.22f, 0.0f}, radius, radius, 0.28f, 64, kStone);
    DrawCylinder((Vector3){0.0f, -0.42f, 0.0f}, radius * 0.98f, radius * 0.92f, 0.22f, 48, kStoneDeep);

    /* Thin bright rim sitting just above the deck. */
    DrawCylinderWires((Vector3){0.0f, 0.02f, 0.0f}, radius, radius, 0.04f, 64, kRim);
    DrawCircle3D((Vector3){0.0f, 0.03f, 0.0f}, radius, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, kRim);
    DrawCircle3D((Vector3){0.0f, 0.035f, 0.0f}, radius * 0.992f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kRim, 0.45f));
}

static void md_arena_crack_seg(Vector3 a, Vector3 b, Color warm, Color cool, bool use_warm)
{
    Color c = use_warm ? warm : cool;
    Color cSoft = use_warm ? Fade(kEmberHot, 0.55f) : Fade(kCyanCold, 0.55f);

    a.y = 0.04f;
    b.y = 0.04f;
    DrawLine3D(a, b, c);
    DrawCylinderEx(a, b, 0.035f, 0.02f, 6, Fade(c, 0.85f));
    DrawLine3D((Vector3){a.x, 0.06f, a.z}, (Vector3){b.x, 0.06f, b.z}, cSoft);
}

static void md_arena_draw_cracks(float radius)
{
    /* Hand-authored rift veins — warm on one half, cold accents opposite. */
    const float r = radius * 0.92f;

    /* Ember primary veins (NE / center) */
    md_arena_crack_seg((Vector3){0.0f, 0.0f, 0.0f}, (Vector3){r * 0.55f, 0.0f, r * 0.35f}, kEmber, kCyan, true);
    md_arena_crack_seg((Vector3){r * 0.55f, 0.0f, r * 0.35f}, (Vector3){r * 0.88f, 0.0f, r * 0.18f}, kEmber, kCyan, true);
    md_arena_crack_seg((Vector3){r * 0.28f, 0.0f, r * 0.18f}, (Vector3){r * 0.42f, 0.0f, r * 0.62f}, kEmber, kCyan, true);
    md_arena_crack_seg((Vector3){-r * 0.12f, 0.0f, r * 0.08f}, (Vector3){-r * 0.48f, 0.0f, r * 0.55f}, kEmber, kCyan, true);
    md_arena_crack_seg((Vector3){-r * 0.48f, 0.0f, r * 0.55f}, (Vector3){-r * 0.72f, 0.0f, r * 0.78f}, kEmber, kCyan, true);

    /* Cold mercury veins (SW opposite) */
    md_arena_crack_seg((Vector3){0.0f, 0.0f, 0.0f}, (Vector3){-r * 0.50f, 0.0f, -r * 0.40f}, kEmber, kCyan, false);
    md_arena_crack_seg((Vector3){-r * 0.50f, 0.0f, -r * 0.40f}, (Vector3){-r * 0.85f, 0.0f, -r * 0.22f}, kEmber, kCyan, false);
    md_arena_crack_seg((Vector3){-r * 0.22f, 0.0f, -r * 0.15f}, (Vector3){-r * 0.15f, 0.0f, -r * 0.70f}, kEmber, kCyan, false);
    md_arena_crack_seg((Vector3){r * 0.18f, 0.0f, -r * 0.10f}, (Vector3){r * 0.62f, 0.0f, -r * 0.48f}, kEmber, kCyan, false);
    md_arena_crack_seg((Vector3){r * 0.62f, 0.0f, -r * 0.48f}, (Vector3){r * 0.80f, 0.0f, -r * 0.72f}, kEmber, kCyan, false);

    /* Soft core glow at rift nexus */
    DrawSphere((Vector3){0.0f, 0.05f, 0.0f}, 0.18f, Fade(kEmberHot, 0.35f));
    DrawSphere((Vector3){0.0f, 0.05f, 0.0f}, 0.10f, Fade(kCyan, 0.40f));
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

    for (int i = 0; i < n; i++) {
        Color body = (i & 1) ? Fade(kStone, 0.70f) : Fade(kStoneDeep, 0.80f);
        Color edge = (i % 3 == 0) ? Fade(kEmber, 0.35f) : Fade(kCyanCold, 0.30f);
        DrawCubeV(positions[i], sizes[i], body);
        DrawCubeWiresV(positions[i], sizes[i], edge);
    }
}

void md_arena_draw(const MdFightState *fight)
{
    float radius = MD_ARENA_RADIUS;
    if (fight != NULL && fight->arena_radius > 0.5f) {
        radius = fight->arena_radius;
    }

    md_arena_draw_shards();
    md_arena_draw_disk(radius);
    md_arena_draw_cracks(radius);

    /* Soft under-glow ring into the void */
    DrawCircle3D((Vector3){0.0f, -0.55f, 0.0f}, radius * 1.08f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kEmber, 0.18f));
    DrawCircle3D((Vector3){0.0f, -0.70f, 0.0f}, radius * 1.20f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kCyanCold, 0.12f));
}
