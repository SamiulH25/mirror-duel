#include "render/arena.h"

#include "raylib.h"

#include <math.h>
#include <stddef.h>

/* Obsidian / void palette */
static const Color kStone = {28, 26, 30, 255};
static const Color kStoneDeep = {16, 14, 18, 255};
static const Color kRim = {210, 200, 190, 255};
static const Color kEmber = {255, 110, 42, 255};
static const Color kEmberHot = {255, 180, 70, 255};
static const Color kCyan = {70, 210, 230, 255};
static const Color kCyanCold = {40, 140, 180, 255};

#define MD_ARENA_DRIFT_COUNT 28
#define MD_ARENA_SUCK_COUNT 36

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

static void md_arena_crack_seg(Vector3 a, Vector3 b, Color warm, Color cool, bool use_warm,
                               float pulse)
{
    Color c = use_warm ? warm : cool;
    Color cSoft = use_warm ? Fade(kEmberHot, 0.55f) : Fade(kCyanCold, 0.55f);
    float glow = 0.70f + 0.30f * pulse;

    a.y = 0.04f;
    b.y = 0.04f;
    DrawLine3D(a, b, Fade(c, glow));
    DrawCylinderEx(a, b, 0.035f * (0.9f + 0.15f * pulse), 0.02f, 6, Fade(c, 0.85f * glow));
    DrawLine3D((Vector3){a.x, 0.06f, a.z}, (Vector3){b.x, 0.06f, b.z}, Fade(cSoft, glow));
}

static void md_arena_draw_cracks(float radius, float pulse)
{
    /* Hand-authored rift veins — warm on one half, cold accents opposite. */
    const float r = radius * 0.92f;

    /* Ember primary veins (NE / center) */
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

    /* Cold mercury veins (SW opposite) */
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

    /* Soft core glow at rift nexus — breathes with crack pulse. */
    float core = 0.30f + 0.20f * pulse;
    DrawSphere((Vector3){0.0f, 0.05f, 0.0f}, 0.18f + 0.04f * pulse, Fade(kEmberHot, core));
    DrawSphere((Vector3){0.0f, 0.05f, 0.0f}, 0.10f + 0.03f * pulse, Fade(kCyan, core + 0.05f));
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

/* Soft ember/mercury motes drifting above the deck (time-driven, no heap). */
static void md_arena_draw_drift_particles(float radius, float t)
{
    for (int i = 0; i < MD_ARENA_DRIFT_COUNT; i++) {
        float seed = (float)i * 2.618f;
        float orbit = fmodf(t * (0.08f + fmodf(seed * 0.13f, 0.12f)) + seed, 1.0f);
        float ang = seed * 1.7f + t * (0.15f + fmodf(seed, 0.25f));
        float rad = radius * (0.15f + 0.70f * fmodf(seed * 0.37f, 1.0f));
        float y = 0.35f + 1.8f * fabsf(sinf(orbit * PI)) + 0.25f * sinf(t * 1.4f + seed);
        bool ember = (i & 1) == 0;
        Color c = ember ? kEmberHot : kCyan;
        float a = 0.25f + 0.35f * (1.0f - fabsf(orbit * 2.0f - 1.0f));
        Vector3 p = {cosf(ang) * rad, y, sinf(ang) * rad};
        float sz = ember ? 0.07f : 0.06f;
        DrawSphere(p, sz, Fade(c, a));
        DrawSphere(p, sz * 1.8f, Fade(c, a * 0.35f));
    }
}

/* Ring-edge rift suck — particles spiral inward and fall into the void. */
static void md_arena_draw_suck_particles(float radius, float t)
{
    for (int i = 0; i < MD_ARENA_SUCK_COUNT; i++) {
        float seed = (float)i * 1.913f;
        float life = fmodf(t * (0.35f + fmodf(seed * 0.07f, 0.25f)) + seed * 0.31f, 1.0f);
        float ang0 = seed * 2.1f;
        float swirl = ang0 + life * 2.8f + t * 0.4f;
        float rad = radius * (1.02f - life * 0.55f);
        float y = 0.12f - life * 1.6f;
        bool ember = (i % 3) != 0;
        Color c = ember ? kEmber : kCyanCold;
        float a = (1.0f - life) * (0.45f + 0.40f * (ember ? 1.0f : 0.85f));
        Vector3 p = {cosf(swirl) * rad, y, sinf(swirl) * rad};
        float sz = 0.05f + (1.0f - life) * 0.06f;
        DrawSphere(p, sz, Fade(c, a));
        if ((i & 3) == 0) {
            Vector3 outer = {cosf(ang0) * radius * 1.05f, 0.08f, sinf(ang0) * radius * 1.05f};
            DrawLine3D(outer, p, Fade(c, a * 0.45f));
        }
    }
}

void md_arena_draw(const MdFightState *fight)
{
    float radius = MD_ARENA_RADIUS;
    if (fight != NULL && fight->arena_radius > 0.5f) {
        radius = fight->arena_radius;
    }

    float t = (float)GetTime();
    float crack_pulse = 0.5f + 0.5f * sinf(t * 2.2f);

    md_arena_draw_shards();
    md_arena_draw_disk(radius);
    md_arena_draw_cracks(radius, crack_pulse);
    md_arena_draw_drift_particles(radius, t);
    md_arena_draw_suck_particles(radius, t);

    /* Soft under-glow ring into the void */
    DrawCircle3D((Vector3){0.0f, -0.55f, 0.0f}, radius * 1.08f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kEmber, 0.18f + 0.08f * crack_pulse));
    DrawCircle3D((Vector3){0.0f, -0.70f, 0.0f}, radius * 1.20f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kCyanCold, 0.12f + 0.06f * crack_pulse));

    /* Rim edge glow — subtle suck halo. */
    DrawCircle3D((Vector3){0.0f, 0.04f, 0.0f}, radius * 1.015f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kEmber, 0.12f + 0.10f * crack_pulse));
    DrawCircle3D((Vector3){0.0f, 0.05f, 0.0f}, radius * 1.03f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kCyanCold, 0.08f + 0.08f * crack_pulse));

    /* Staredown: brighter rim so the arena holds the eye before FIGHT. */
    if (fight != NULL && fight->present.phase == MD_PRESENT_STAREDOWN) {
        float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.0f));
        DrawCylinderWires((Vector3){0.0f, 0.05f, 0.0f}, radius * 1.01f, radius * 1.01f, 0.06f, 64,
                          Fade(WHITE, 0.35f + 0.40f * breath));
        DrawCircle3D((Vector3){0.0f, 0.06f, 0.0f}, radius * 1.005f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(kEmberHot, 0.40f + 0.35f * breath));
        DrawCircle3D((Vector3){0.0f, 0.07f, 0.0f}, radius * 0.98f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(kCyan, 0.25f + 0.25f * breath));
    }
}

void md_arena_draw_overlay(void)
{
    /* Cheap fullscreen vignette — soft void edges, no custom shader. */
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float t = (float)GetTime();
    float pulse = 0.5f + 0.5f * sinf(t * 1.6f);
    Color void_edge = {4, 5, 8, (unsigned char)(90.0f + 25.0f * pulse)};
    Color ember_edge = {40, 18, 10, (unsigned char)(28.0f + 12.0f * pulse)};
    Color cyan_edge = {8, 28, 34, (unsigned char)(22.0f + 10.0f * pulse)};

    int band = sh / 7;
    if (band < 48) {
        band = 48;
    }
    DrawRectangle(0, 0, sw, band, void_edge);
    DrawRectangle(0, sh - band, sw, band, void_edge);
    int side = sw / 9;
    if (side < 40) {
        side = 40;
    }
    DrawRectangle(0, 0, side, sh, void_edge);
    DrawRectangle(sw - side, 0, side, sh, void_edge);

    /* Thin ember/cyan edge wash for Obsidian Rift atmosphere. */
    DrawRectangle(0, 0, sw, 6, ember_edge);
    DrawRectangle(0, sh - 6, sw, 6, cyan_edge);
}
