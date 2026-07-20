#include "render/arena.h"

#include "arena/arena_def.h"

#include "raylib.h"
#include "rlgl.h"

#include <math.h>
#include <stddef.h>

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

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

/* Hollow Crown — deep well shaft + breathing cyan/ember lip. */
static void md_arena_draw_crown_well(const MdArenaHole *h, float pulse, float t)
{
    float r = h->radius;
    Vector3 c = {h->cx, 0.0f, h->cz};

    /* Cut the deck: dark plug then nested shaft into the void. */
    DrawCylinder((Vector3){c.x, -0.05f, c.z}, r, r, 0.12f, 40, (Color){8, 7, 10, 255});
    DrawCylinder((Vector3){c.x, -0.70f, c.z}, r * 0.98f, r * 0.88f, 0.75f, 36, kStoneDeep);
    DrawCylinder((Vector3){c.x, -1.55f, c.z}, r * 0.86f, r * 0.55f, 1.05f, 28,
                 (Color){10, 9, 12, 255});
    DrawCylinder((Vector3){c.x, -2.40f, c.z}, r * 0.50f, r * 0.18f, 0.95f, 20,
                 (Color){6, 5, 8, 255});

    /* Raised stone lip. */
    DrawCylinderWires((Vector3){c.x, 0.06f, c.z}, r * 1.02f, r * 1.02f, 0.10f, 40, kRim);
    DrawCircle3D((Vector3){c.x, 0.05f, c.z}, r * 1.01f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kRim, 0.55f));

    /* Well glow — cyan rim, ember heart below. */
    float breath = 0.55f + 0.45f * pulse;
    DrawCircle3D((Vector3){c.x, 0.04f, c.z}, r, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kCyan, 0.30f + 0.25f * breath));
    DrawCircle3D((Vector3){c.x, 0.03f, c.z}, r * 1.06f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kCyanCold, 0.14f + 0.12f * breath));
    DrawCircle3D((Vector3){c.x, -0.35f, c.z}, r * 0.82f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kEmber, 0.22f + 0.18f * breath));
    DrawCircle3D((Vector3){c.x, -0.85f, c.z}, r * 0.55f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kEmberHot, 0.16f + 0.14f * breath));
    DrawSphere((Vector3){c.x, -1.15f, c.z}, 0.35f + 0.08f * pulse, Fade(kEmberHot, 0.22f + 0.12f * pulse));
    DrawSphere((Vector3){c.x, -1.15f, c.z}, 0.18f + 0.05f * pulse, Fade(kCyan, 0.18f + 0.10f * pulse));

    /* Motives falling into the well. */
    for (int i = 0; i < 14; i++) {
        float seed = (float)i * 1.73f;
        float life = fmodf(t * (0.28f + fmodf(seed * 0.09f, 0.2f)) + seed, 1.0f);
        float ang = seed * 2.4f + life * 1.6f;
        float rad = r * (0.92f - life * 0.75f);
        float y = 0.08f - life * 2.2f;
        Color ccol = (i & 1) ? kCyan : kEmber;
        float a = (1.0f - life) * 0.55f;
        DrawSphere((Vector3){c.x + cosf(ang) * rad, y, c.z + sinf(ang) * rad},
                   0.05f + (1.0f - life) * 0.04f, Fade(ccol, a));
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

    /* Ember/cyan edge rails. */
    Vector3 e0a = {b->ax + px * hw, 0.06f, b->az + pz * hw};
    Vector3 e0b = {b->bx + px * hw, 0.06f, b->bz + pz * hw};
    Vector3 e1a = {b->ax - px * hw, 0.06f, b->az - pz * hw};
    Vector3 e1b = {b->bx - px * hw, 0.06f, b->bz - pz * hw};
    DrawLine3D(e0a, e0b, Fade(kEmber, 0.35f + 0.20f * pulse));
    DrawLine3D(e1a, e1b, Fade(kCyan, 0.30f + 0.18f * pulse));
    DrawCylinderEx(e0a, e0b, 0.03f, 0.025f, 4, Fade(kEmberHot, 0.45f));
    DrawCylinderEx(e1a, e1b, 0.03f, 0.025f, 4, Fade(kCyanCold, 0.40f));
}

static void md_arena_draw_spire_void(float radius, float pulse, float t)
{
    /* Soft void under the cross — rings/spheres only (no solid cylinder lid). */
    DrawCircle3D((Vector3){0.0f, -0.55f, 0.0f}, radius * 1.10f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kCyanCold, 0.10f + 0.06f * pulse));
    DrawCircle3D((Vector3){0.0f, -0.95f, 0.0f}, radius * 0.85f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kEmber, 0.08f + 0.06f * pulse));
    DrawCircle3D((Vector3){0.0f, -1.35f, 0.0f}, radius * 1.20f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade((Color){4, 5, 8, 255}, 0.55f));
    DrawSphere((Vector3){0.0f, -1.4f, 0.0f}, 0.55f + 0.12f * pulse, Fade(kEmberHot, 0.12f + 0.08f * pulse));
    DrawSphere((Vector3){0.0f, -1.4f, 0.0f}, 0.28f, Fade(kCyan, 0.10f + 0.06f * pulse));

    /* Mist motes drifting in the void under the bridges. */
    for (int i = 0; i < 22; i++) {
        float seed = (float)i * 2.17f;
        float ang = seed + t * (0.12f + fmodf(seed, 0.2f));
        float rad = radius * (0.25f + 0.70f * fmodf(seed * 0.41f, 1.0f));
        float y = -0.35f - 1.4f * fmodf(seed * 0.33f, 1.0f) + 0.2f * sinf(t + seed);
        Color c = (i & 1) ? kCyanCold : kEmber;
        float a = 0.12f + 0.10f * (0.5f + 0.5f * sinf(t * 1.3f + seed));
        DrawSphere((Vector3){cosf(ang) * rad, y, sinf(ang) * rad}, 0.08f, Fade(c, a));
    }
}

static void md_arena_draw_spawn_pad(Vector3 p, float radius, Color accent, float pulse)
{
    if (radius < 0.2f) {
        return;
    }
    DrawCylinder((Vector3){p.x, -0.06f, p.z}, radius, radius, 0.10f, 20, kStoneDeep);
    DrawCylinder((Vector3){p.x, 0.01f, p.z}, radius * 0.92f, radius * 0.92f, 0.04f, 18,
                 (Color){32, 30, 34, 255});
    DrawCircle3D((Vector3){p.x, 0.05f, p.z}, radius * 0.95f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(accent, 0.28f + 0.18f * pulse));
    DrawCircle3D((Vector3){p.x, 0.06f, p.z}, radius * 0.55f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(accent, 0.16f + 0.10f * pulse));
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
    Vector3 p0 = {a->cx, 0.045f, a->cz};
    Vector3 p1 = {b->cx, 0.045f, b->cz};
    DrawLine3D(p0, p1, Fade(kRim, 0.22f + 0.10f * pulse));
    DrawCylinderEx(p0, p1, 0.04f, 0.03f, 6, Fade(kStoneDeep, 0.85f));

    float mx = 0.5f * (a->cx + b->cx);
    float mz = 0.5f * (a->cz + b->cz);
    DrawSphere((Vector3){mx, 0.06f, mz}, 0.22f + 0.05f * pulse, Fade(kEmberHot, 0.18f + 0.10f * pulse));
    DrawSphere((Vector3){mx, 0.06f, mz}, 0.12f, Fade(kCyan, 0.16f + 0.08f * pulse));

    /* Paired outer accents: ember on well A, mercury on well B. */
    DrawCircle3D((Vector3){a->cx, 0.055f, a->cz}, a->radius * 1.12f, (Vector3){1.0f, 0.0f, 0.0f},
                 90.0f, Fade(kEmber, 0.18f + 0.14f * pulse));
    DrawCircle3D((Vector3){a->cx, 0.05f, a->cz}, a->radius * 1.20f, (Vector3){1.0f, 0.0f, 0.0f},
                 90.0f, Fade(kEmberHot, 0.08f + 0.06f * pulse));
    DrawCircle3D((Vector3){b->cx, 0.055f, b->cz}, b->radius * 1.12f, (Vector3){1.0f, 0.0f, 0.0f},
                 90.0f, Fade(kCyan, 0.18f + 0.14f * pulse));
    DrawCircle3D((Vector3){b->cx, 0.05f, b->cz}, b->radius * 1.20f, (Vector3){1.0f, 0.0f, 0.0f},
                 90.0f, Fade(kCyanCold, 0.08f + 0.06f * pulse));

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
            Color c = (i & 1) ? kEmber : kCyan;
            DrawLine3D((Vector3){x - nx * tick, 0.05f, z - nz * tick},
                       (Vector3){x + nx * tick, 0.05f, z + nz * tick}, Fade(c, 0.28f + 0.12f * pulse));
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
            Color chip = warm_rail ? kEmber : kCyan;
            DrawLine3D(p0, p1, Fade(chip, 0.16f + 0.10f * pulse));
        }
        /* Occasional broken corner flecks. */
        if ((i % 4) == 1) {
            Vector3 tip = {x + px * half * 1.08f, 0.07f + wobble, z + pz * half * 1.08f};
            DrawSphere(tip, 0.06f, Fade(warm_rail ? kEmberHot : kCyan, 0.35f + 0.15f * pulse));
        }
    }

    /* Broken edge rails — discontinuous, more shard than plank. */
    Vector3 e0a = {b->ax + px * hw, 0.06f, b->az + pz * hw};
    Vector3 e0b = {b->bx + px * hw, 0.06f, b->bz + pz * hw};
    Vector3 e1a = {b->ax - px * hw, 0.06f, b->az - pz * hw};
    Vector3 e1b = {b->bx - px * hw, 0.06f, b->bz - pz * hw};
    Color rail_a = warm_rail ? kEmber : kCyan;
    Color rail_b = warm_rail ? kCyan : kEmber;
    DrawLine3D(e0a, e0b, Fade(rail_a, 0.28f + 0.18f * pulse));
    DrawLine3D(e1a, e1b, Fade(rail_b, 0.26f + 0.16f * pulse));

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
        DrawCylinderEx(r0, r1, 0.025f, 0.02f, 3, Fade(warm_rail ? kEmberHot : kCyanCold, 0.50f));
        DrawCylinderEx(s0, s1, 0.025f, 0.02f, 3, Fade(warm_rail ? kCyanCold : kEmberHot, 0.45f));
    }
}

static void md_arena_draw_garden_void(float radius, float pulse, float t)
{
    /* Fractured void under the panes — rings only, no solid cylinder lid. */
    DrawCircle3D((Vector3){0.0f, -0.50f, 0.0f}, radius * 1.12f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kCyanCold, 0.09f + 0.06f * pulse));
    DrawCircle3D((Vector3){0.0f, -0.88f, 0.0f}, radius * 0.78f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kEmber, 0.09f + 0.07f * pulse));
    DrawCircle3D((Vector3){0.0f, -1.15f, 0.0f}, radius * 0.48f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(kCyan, 0.07f + 0.05f * pulse));
    DrawCircle3D((Vector3){0.0f, -1.40f, 0.0f}, radius * 1.22f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade((Color){3, 4, 7, 255}, 0.60f));

    /* Offset ember / mercury hearths — garden beds in the void. */
    DrawSphere((Vector3){-2.4f, -1.35f, 1.8f}, 0.38f + 0.08f * pulse,
               Fade(kEmberHot, 0.14f + 0.08f * pulse));
    DrawSphere((Vector3){2.6f, -1.45f, -1.6f}, 0.32f + 0.07f * pulse,
               Fade(kCyan, 0.12f + 0.07f * pulse));
    DrawSphere((Vector3){0.0f, -1.55f, 0.0f}, 0.22f, Fade(kEmber, 0.10f + 0.06f * pulse));

    /* Mist motes — keep under Spire's 22. */
    for (int i = 0; i < 18; i++) {
        float seed = (float)i * 2.41f;
        float ang = seed + t * (0.10f + fmodf(seed, 0.18f));
        float rad = radius * (0.20f + 0.72f * fmodf(seed * 0.39f, 1.0f));
        float y = -0.30f - 1.5f * fmodf(seed * 0.29f, 1.0f) + 0.18f * sinf(t * 1.1f + seed);
        Color c = (i % 3 == 0) ? kEmberHot : ((i & 1) ? kCyan : kEmber);
        float a = 0.11f + 0.11f * (0.5f + 0.5f * sinf(t * 1.45f + seed));
        float sz = 0.06f + 0.03f * fmodf(seed, 1.0f);
        DrawSphere((Vector3){cosf(ang) * rad, y, sinf(ang) * rad}, sz, Fade(c, a));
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
        /* Darker iron-stone deck — Obsidian, no bright Classic lip. */
        static const Color kCageStone = {20, 18, 22, 255};
        static const Color kCageDeep = {10, 9, 12, 255};
        static const Color kIron = {46, 44, 50, 255};
        static const Color kIronDark = {28, 26, 32, 255};
        static const Color kIronHi = {78, 74, 82, 255};
        static const Color kIronRust = {58, 42, 36, 255};

        DrawCylinder((Vector3){0.0f, -0.24f, 0.0f}, radius, radius, 0.30f, 64, kCageStone);
        DrawCylinder((Vector3){0.0f, -0.48f, 0.0f}, radius * 0.97f, radius * 0.90f, 0.26f, 48,
                     kCageDeep);
        /* Scorched footing ring under the bars. */
        DrawCylinder((Vector3){0.0f, -0.02f, 0.0f}, radius * 0.995f, radius * 0.94f, 0.08f, 48,
                     kIronDark);
        DrawCircle3D((Vector3){0.0f, 0.02f, 0.0f}, radius * 0.988f, (Vector3){1.0f, 0.0f, 0.0f},
                     90.0f, Fade(kIronHi, 0.35f));

        /* Muted rift cracks — still readable, less open-disk drama. */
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
                /* Base collar + crown cap on structural posts. */
                DrawCylinder((Vector3){x, 0.05f, z}, r0 * 1.55f, r0 * 1.35f, 0.12f, 8, kIronHi);
                DrawCylinder((Vector3){x, bar_h - 0.06f, z}, r1 * 1.4f, r1 * 1.15f, 0.10f, 8,
                             kIronHi);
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
                DrawCylinder((Vector3){mx, 0.08f, mz}, 0.40f, 0.34f, 0.14f, 8, kIron);
                DrawCylinder((Vector3){mx, rib_h - 0.05f, mz}, 0.30f, 0.26f, 0.12f, 8, kIronHi);
                DrawCylinderEx((Vector3){w->ax, 0.55f, w->az}, (Vector3){w->bx, 0.55f, w->bz}, 0.07f,
                               0.07f, 4, kIronRust);
            }
        }
    } else {
        md_arena_draw_disk(radius);
        md_arena_draw_cracks(radius, crack_pulse);
    }

    /* Bridge floors own their void motes; skip deck drift/suck. */
    if (aid != MD_ARENA_SPIRE_WALK && aid != MD_ARENA_SHARD_GARDEN) {
        md_arena_draw_drift_particles(radius, t);
        /* Cage is sealed iron — no void-rim suck. */
        if (aid != MD_ARENA_CAGE) {
            md_arena_draw_suck_particles(radius, t);
        }
    }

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
        float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.4f));
        float zoom_hint = fight->present.cam_zoom;
        if (zoom_hint < 0.0f) {
            zoom_hint = 0.0f;
        }
        if (zoom_hint > 1.0f) {
            zoom_hint = 1.0f;
        }
        float presence = 0.85f + 0.35f * zoom_hint;
        DrawCylinderWires((Vector3){0.0f, 0.05f, 0.0f}, radius * 1.01f, radius * 1.01f, 0.08f, 64,
                          Fade(WHITE, (0.40f + 0.45f * breath) * presence));
        DrawCircle3D((Vector3){0.0f, 0.06f, 0.0f}, radius * 1.005f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(kEmberHot, (0.48f + 0.40f * breath) * presence));
        DrawCircle3D((Vector3){0.0f, 0.07f, 0.0f}, radius * 0.98f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(kCyan, (0.32f + 0.30f * breath) * presence));
        DrawCircle3D((Vector3){0.0f, 0.08f, 0.0f}, radius * 0.72f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(WHITE, (0.12f + 0.18f * breath) * presence));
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
