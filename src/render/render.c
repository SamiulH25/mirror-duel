#include "render/render.h"
#include "render/arena.h"
#include "render/controls.h"
#include "render/credits.h"
#include "render/menu.h"
#include "render/palette.h"
#include "render/pause.h"
#include "render/settings_ui.h"
#include "render/stats.h"
#include "render/trials_ui.h"
#include "render/riftrun_ui.h"
#include "render/vfx.h"
#include "render/weapon_select.h"
#include "render/garage.h"
#include "render/mech_assembly.h"
#include "render/mech_render.h"
#include "render/arena_select.h"
#include "arena/arena_def.h"
#include "audio/audio.h"
#include "core/mastery.h"
#include "core/profile.h"
#include "facet/facet.h"
#include "fight/input.h"
#include "rival/rival.h"
#include "riftrun/riftrun.h"
#include "trial/trial.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

/* Present overlays read fight->present only — no link dep on present.c. */

/* Local names matching MdWeaponId — self-contained if weapons.c is absent. */
static const char *md_hud_weapon_name(MdWeaponId id)
{
    if (!md_weapon_id_valid(id)) {
        return md_weapon_name(MD_WEAPON_EMBER_BLADES);
    }
    return md_weapon_name(id);
}

/* Camera: angled top-down, perspective, locked on arena origin. */
#define MD_CAM_POS_X 0.0f
#define MD_CAM_POS_Y 26.0f
#define MD_CAM_POS_Z 20.0f
#define MD_CAM_FOVY 38.0f

static const Color kClear = {38, 34, 28, 255}; /* lit bay air — floor must contrast, not vanish */
static const Color kHubClear = {42, 38, 32, 255}; /* Bay 7 ambient — readable hangar gray */

/* Fluorescent tube light pool — cold wash on deck (palette only). */
static void md_hangar_draw_fluoro_wash(Vector3 center, float width, float depth, float alpha)
{
    DrawCube(center, width, 0.02f, depth, Fade(MD_COL_COLD_HI, alpha));
}

/* Corps paperwork placard — stencil bars on a mud/paper panel. */
static void md_hangar_draw_wall_placard(Vector3 center, float w, float h, float thick,
                                        Color paper, Color ink, Color accent)
{
    DrawCube(center, w, h, thick, paper);
    DrawCube((Vector3){center.x, center.y + h * 0.22f, center.z + thick * 0.55f}, w * 0.78f, 0.06f,
             0.02f, ink);
    DrawCube((Vector3){center.x, center.y - h * 0.05f, center.z + thick * 0.55f}, w * 0.55f, 0.05f,
             0.02f, Fade(ink, 0.80f));
    DrawCube((Vector3){center.x, center.y - h * 0.28f, center.z + thick * 0.55f}, w * 0.38f, 0.04f,
             0.02f, Fade(accent, 0.70f));
    DrawCube((Vector3){center.x, center.y - h * 0.42f, center.z + thick * 0.55f}, w * 0.72f, 0.03f,
             0.02f, Fade(MD_COL_STEEL, 0.55f));
    DrawCube((Vector3){center.x + w * 0.38f, center.y + h * 0.38f, center.z + thick * 0.55f},
             w * 0.18f, h * 0.12f, 0.02f, Fade(MD_COL_RUST, 0.45f));
}

/* Vertical rain drip / leak streak on bulkhead. */
static void md_hangar_draw_drip_line(Vector3 top, float len, float alpha)
{
    DrawCube((Vector3){top.x, top.y - len * 0.5f, top.z}, 0.04f, len, 0.03f,
             Fade(MD_COL_MUD, alpha));
    DrawCube((Vector3){top.x, top.y - len, top.z}, 0.10f, 0.06f, 0.05f, Fade(MD_COL_STONE, alpha * 0.85f));
}

/* Bay 7 hangar shell — walls, truss, fluoro, props, depth fog. Must read as a ROOM. */
static void md_render_draw_bay7_hangar(float t)
{
    Color floor = MD_COL_MUD;
    Color floor_hi = MD_COL_RIM;
    Color wall = MD_COL_OLIVE;
    Color wall_hi = MD_COL_STEEL;
    Color wall_deep = MD_COL_STONE;
    Color beam = MD_COL_RIM;
    float flicker = 0.5f + 0.5f * sinf(t * 1.1f);
    Color fluoro = Fade(MD_COL_COLD_HI, 0.55f + 0.15f * flicker);
    Color rust = MD_COL_RUST;
    Color tape = Fade(MD_COL_HOT_HI, 0.72f);
    Color tape_dark = Fade(MD_COL_RUST, 0.65f);
    Color crate = Fade(MD_COL_MUD, 0.92f);
    Color paper = Fade(MD_COL_PAPER, 0.88f);
    Color haze = Fade(MD_COL_STONE, 0.22f);
    Color haze_deep = Fade(MD_COL_STONE_DEEP, 0.30f);

    /* Concrete deck — large bright plane so the bay isn't black. */
    DrawCube((Vector3){0.0f, -0.08f, 0.0f}, 28.0f, 0.16f, 22.0f, floor);
    DrawCube((Vector3){0.0f, 0.02f, 0.0f}, 24.0f, 0.04f, 18.0f, floor_hi);
    DrawCubeWires((Vector3){0.0f, 0.04f, 0.0f}, 24.0f, 0.02f, 18.0f, Fade(MD_COL_STEEL, 0.55f));

    /* Deck survey grid — Corps range markings. */
    for (int gx = -5; gx <= 5; ++gx) {
        float x = (float)gx * 2.2f;
        DrawLine3D((Vector3){x, 0.05f, -9.0f}, (Vector3){x, 0.05f, 9.0f},
                   Fade(MD_COL_STEEL, 0.18f));
    }
    for (int gz = -4; gz <= 4; ++gz) {
        float z = (float)gz * 2.2f;
        DrawLine3D((Vector3){-11.0f, 0.05f, z}, (Vector3){11.0f, 0.05f, z},
                   Fade(MD_COL_STEEL, 0.14f));
    }

    /* Side walls — olive drab, darker toward rear for depth. */
    DrawCube((Vector3){-12.5f, 3.2f, 0.0f}, 0.35f, 6.4f, 20.0f, wall);
    DrawCube((Vector3){12.5f, 3.2f, 0.0f}, 0.35f, 6.4f, 20.0f, wall);
    DrawCubeWires((Vector3){-12.5f, 3.2f, 0.0f}, 0.35f, 6.4f, 20.0f, wall_hi);
    DrawCubeWires((Vector3){12.5f, 3.2f, 0.0f}, 0.35f, 6.4f, 20.0f, wall_hi);

    /* Rear bulkhead + locked lab door */
    DrawCube((Vector3){0.0f, 3.0f, -10.2f}, 26.0f, 6.0f, 0.40f, wall_deep);
    DrawCube((Vector3){0.0f, 2.2f, -9.9f}, 3.4f, 4.4f, 0.22f, MD_COL_STONE_DEEP);
    DrawCubeWires((Vector3){0.0f, 2.2f, -9.9f}, 3.6f, 4.6f, 0.22f, MD_COL_STEEL);
    DrawCube((Vector3){1.4f, 2.0f, -9.75f}, 0.40f, 0.60f, 0.14f, MD_COL_STONE);
    DrawCube((Vector3){1.4f, 2.25f, -9.65f}, 0.10f, 0.10f, 0.10f,
             Fade(MD_COL_HOT_HI, 0.55f + 0.35f * (0.5f + 0.5f * sinf(t * 2.2f))));

    /* Overhead bay number stencil — block "07" on rear bulkhead. */
    DrawCube((Vector3){-1.1f, 4.6f, -9.78f}, 0.22f, 1.4f, 0.06f, Fade(MD_COL_MUD, 0.55f));
    DrawCube((Vector3){-1.1f, 4.0f, -9.78f}, 0.22f, 0.22f, 0.06f, Fade(MD_COL_MUD, 0.50f));
    DrawCube((Vector3){-1.1f, 3.4f, -9.78f}, 0.22f, 1.4f, 0.06f, Fade(MD_COL_MUD, 0.55f));
    DrawCube((Vector3){1.1f, 4.6f, -9.78f}, 0.22f, 1.4f, 0.06f, Fade(MD_COL_MUD, 0.55f));
    DrawCube((Vector3){1.1f, 4.0f, -9.78f}, 0.22f, 0.22f, 0.06f, Fade(MD_COL_MUD, 0.50f));
    DrawCube((Vector3){1.1f, 3.4f, -9.78f}, 0.22f, 1.4f, 0.06f, Fade(MD_COL_MUD, 0.55f));

    /* Ceiling truss grid — longitudinal + cross beams, wire hatch. */
    for (int i = -3; i <= 3; ++i) {
        float x = (float)i * 3.6f;
        DrawCube((Vector3){x, 6.15f, 0.0f}, 0.22f, 0.22f, 19.5f, beam);
        DrawLine3D((Vector3){x, 6.25f, -9.5f}, (Vector3){x, 6.25f, 9.5f}, Fade(MD_COL_STEEL, 0.35f));
    }
    for (int i = -2; i <= 2; ++i) {
        float z = (float)i * 3.2f;
        DrawCube((Vector3){0.0f, 6.0f, z}, 24.0f, 0.28f, 0.35f, beam);
        DrawLine3D((Vector3){-11.5f, 6.25f, z}, (Vector3){11.5f, 6.25f, z}, Fade(MD_COL_STEEL, 0.40f));
    }
    /* Diagonal truss braces on ceiling corners. */
    DrawLine3D((Vector3){-10.5f, 6.2f, -8.5f}, (Vector3){-8.0f, 5.5f, -6.0f}, Fade(MD_COL_RIM, 0.45f));
    DrawLine3D((Vector3){10.5f, 6.2f, -8.5f}, (Vector3){8.0f, 5.5f, -6.0f}, Fade(MD_COL_RIM, 0.45f));
    DrawLine3D((Vector3){-10.5f, 6.2f, 8.5f}, (Vector3){-8.0f, 5.5f, 6.0f}, Fade(MD_COL_RIM, 0.40f));
    DrawLine3D((Vector3){10.5f, 6.2f, 8.5f}, (Vector3){8.0f, 5.5f, 6.0f}, Fade(MD_COL_RIM, 0.40f));

    /* Fluorescent tubes + cold wash pools on deck. */
    for (int i = -2; i <= 2; ++i) {
        float z = (float)i * 3.2f;
        DrawCube((Vector3){0.0f, 5.72f, z}, 18.0f, 0.10f, 0.50f, fluoro);
        DrawCubeWires((Vector3){0.0f, 5.72f, z}, 18.0f, 0.10f, 0.50f, Fade(MD_COL_COLD, 0.55f));
        md_hangar_draw_fluoro_wash((Vector3){0.0f, 0.07f, z}, 14.0f, 2.4f,
                                    0.14f + 0.06f * flicker);
    }

    /* Support pillars + cross-braces. */
    const float pillar_x[4] = {-8.5f, 8.5f, -8.5f, 8.5f};
    const float pillar_z[4] = {-6.5f, -6.5f, 6.0f, 6.0f};
    for (int p = 0; p < 4; ++p) {
        Vector3 base = {pillar_x[p], 3.0f, pillar_z[p]};
        DrawCube(base, 0.55f, 6.0f, 0.55f, wall_hi);
        DrawLine3D((Vector3){base.x - 0.25f, 5.8f, base.z}, (Vector3){base.x + 0.25f, 4.2f, base.z},
                   Fade(MD_COL_RUST, 0.50f));
    }

    /* Wall signage placards — Corps stencil aesthetic. */
    md_hangar_draw_wall_placard((Vector3){-12.15f, 3.8f, -4.5f}, 0.08f, 1.6f, 1.1f, paper,
                                MD_COL_OLIVE, MD_COL_RUST);
    md_hangar_draw_wall_placard((Vector3){12.15f, 3.6f, 4.8f}, 0.08f, 1.4f, 1.0f, paper, MD_COL_STEEL,
                                MD_COL_RUST);
    md_hangar_draw_wall_placard((Vector3){-4.0f, 4.2f, -9.85f}, 2.2f, 0.9f, 0.06f,
                                Fade(MD_COL_PAPER, 0.75f), MD_COL_OLIVE, MD_COL_RUST);

    /* Rain drip lines on rear bulkhead and side walls. */
    for (int d = 0; d < 6; ++d) {
        float dx = -4.5f + (float)d * 1.8f;
        float drip_a = 0.28f + 0.08f * sinf(t * 0.7f + (float)d * 1.3f);
        md_hangar_draw_drip_line((Vector3){dx, 5.4f, -9.82f}, 1.6f + (float)(d % 3) * 0.4f, drip_a);
    }
    md_hangar_draw_drip_line((Vector3){-12.18f, 5.0f, 2.0f}, 1.2f, 0.24f);
    md_hangar_draw_drip_line((Vector3){12.18f, 4.8f, -1.5f}, 1.4f, 0.26f);

    /* Hazard tape sparring box + diagonal corner stripes. */
    DrawCube((Vector3){0.0f, 0.06f, -3.6f}, 12.2f, 0.04f, 0.14f, tape);
    DrawCube((Vector3){0.0f, 0.06f, 3.6f}, 12.2f, 0.04f, 0.14f, tape);
    DrawCube((Vector3){-6.1f, 0.06f, 0.0f}, 0.14f, 0.04f, 7.2f, tape);
    DrawCube((Vector3){6.1f, 0.06f, 0.0f}, 0.14f, 0.04f, 7.2f, tape);
    for (int c = 0; c < 8; ++c) {
        float seg = -5.4f + (float)c * 1.5f;
        Color stripe = (c % 2 == 0) ? tape : tape_dark;
        DrawCube((Vector3){seg, 0.065f, -3.52f}, 0.65f, 0.03f, 0.08f, stripe);
        DrawCube((Vector3){seg, 0.065f, 3.52f}, 0.65f, 0.03f, 0.08f, stripe);
    }

    /* Surplus crates, drums, tool benches — hangar clutter. */
    DrawCube((Vector3){-9.2f, 0.55f, 4.5f}, 1.8f, 1.1f, 1.2f, crate);
    DrawCube((Vector3){-9.0f, 1.25f, 4.5f}, 1.4f, 0.5f, 0.9f, Fade(rust, 0.85f));
    DrawCube((Vector3){9.0f, 0.45f, 5.0f}, 2.0f, 0.9f, 1.4f, crate);
    DrawCube((Vector3){9.2f, 1.05f, 5.0f}, 1.2f, 0.45f, 1.0f, MD_COL_STEEL);
    DrawCube((Vector3){-9.5f, 0.70f, -3.5f}, 1.5f, 1.4f, 1.5f, Fade(crate, 0.90f));
    DrawCubeWires((Vector3){-9.5f, 0.70f, -3.5f}, 1.5f, 1.4f, 1.5f, Fade(MD_COL_RIM, 0.50f));
    DrawCube((Vector3){-10.8f, 0.35f, -7.2f}, 1.0f, 0.7f, 1.0f, crate);
    DrawCube((Vector3){-10.6f, 0.85f, -7.2f}, 0.8f, 0.5f, 0.8f, Fade(MD_COL_STEEL, 0.80f));
    DrawCube((Vector3){10.5f, 0.40f, -4.8f}, 0.9f, 0.8f, 0.9f, crate);
    DrawCube((Vector3){10.5f, 0.95f, -4.8f}, 0.7f, 0.45f, 0.7f, Fade(rust, 0.75f));
    DrawCube((Vector3){-7.8f, 0.42f, 7.2f}, 2.4f, 0.84f, 0.9f, Fade(MD_COL_STEEL, 0.70f));
    DrawCube((Vector3){7.5f, 0.38f, -7.8f}, 0.75f, 0.75f, 0.75f, Fade(MD_COL_STONE, 0.85f));
    DrawCubeWires((Vector3){7.5f, 0.38f, -7.8f}, 0.75f, 0.75f, 0.75f, Fade(MD_COL_RUST, 0.40f));

    /* Conduit runs along side walls. */
    DrawCube((Vector3){-12.25f, 5.2f, 3.0f}, 0.12f, 0.12f, 8.0f, Fade(MD_COL_STONE, 0.90f));
    DrawCube((Vector3){12.25f, 4.8f, -2.5f}, 0.12f, 0.12f, 7.0f, Fade(MD_COL_STONE, 0.90f));

    /* Mud scuffs on deck */
    DrawCircle3D((Vector3){-2.4f, 0.08f, 1.8f}, 1.1f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_STONE_DEEP, 0.55f));
    DrawCircle3D((Vector3){1.6f, 0.08f, -2.2f}, 0.85f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_STONE_DEEP, 0.60f));
    DrawCircle3D((Vector3){3.2f, 0.08f, 2.0f}, 0.55f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_STONE_DEEP, 0.50f));

    /* Depth fog / atmospheric layering — enclosed muddy bay, not flat void. */
    DrawCube((Vector3){0.0f, 2.8f, -7.5f}, 24.0f, 5.5f, 5.0f, haze_deep);
    DrawCube((Vector3){0.0f, 1.2f, 0.0f}, 26.0f, 2.4f, 20.0f, haze);
    DrawCube((Vector3){0.0f, 4.5f, 0.0f}, 22.0f, 3.0f, 16.0f, Fade(MD_COL_MUD, 0.12f));
    DrawCube((Vector3){0.0f, 0.35f, -5.0f}, 20.0f, 0.7f, 10.0f, Fade(MD_COL_STONE, 0.16f));

    /* Twin pad rings — bright so Frames have a stage */
    float glow = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.4f));
    DrawCircle3D((Vector3){-4.6f, 0.09f, 0.35f}, 1.45f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_HOT_HI, 0.35f + 0.15f * glow));
    DrawCircle3D((Vector3){4.6f, 0.09f, -0.35f}, 1.45f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_COLD_HI, 0.32f + 0.12f * glow));
    DrawCube((Vector3){-4.6f, 0.05f, 0.35f}, 2.4f, 0.06f, 2.4f, Fade(MD_COL_HOT, 0.25f));
    DrawCube((Vector3){4.6f, 0.05f, -0.35f}, 2.4f, 0.06f, 2.4f, Fade(MD_COL_COLD, 0.22f));
}

/* Diegetic facet label — "The Rush" → "THE RUSH". */
static void md_render_facet_title_upper(MdFacetArchetype arch, char *out, int out_n)
{
    const char *src = md_facet_archetype_title(arch);
    if (out == NULL || out_n <= 0) {
        return;
    }
    int i = 0;
    for (; src[i] != '\0' && i < out_n - 1; ++i) {
        unsigned char c = (unsigned char)src[i];
        out[i] = (char)toupper(c);
    }
    out[i] = '\0';
}

/* Tiny Corps stencil diamond — Hub / Match Over memory glyph (no cyan). */
static void md_render_draw_mercury_glyph_2d(int cx, int cy, float scale, float alpha)
{
    if (alpha <= 0.02f || scale <= 0.01f) {
        return;
    }
    float s = scale;
    Vector2 top = {(float)cx, (float)cy - 7.0f * s};
    Vector2 right = {(float)cx + 5.0f * s, (float)cy};
    Vector2 bot = {(float)cx, (float)cy + 7.0f * s};
    Vector2 left = {(float)cx - 5.0f * s, (float)cy};
    Color merc = Fade(MD_COL_COLD_HI, alpha);
    Color soft = Fade(MD_COL_COLD, alpha * 0.55f);
    DrawLineEx(top, right, 1.5f * s, merc);
    DrawLineEx(right, bot, 1.5f * s, merc);
    DrawLineEx(bot, left, 1.5f * s, merc);
    DrawLineEx(left, top, 1.5f * s, merc);
    DrawLineEx(top, bot, 1.0f * s, soft);
    DrawLineEx(left, right, 1.0f * s, soft);
}

void md_render_init(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    game->camera.position = (Vector3){MD_CAM_POS_X, MD_CAM_POS_Y, MD_CAM_POS_Z};
    game->camera.target = (Vector3){0.0f, 0.0f, 0.0f};
    game->camera.up = (Vector3){0.0f, 1.0f, 0.0f};
    game->camera.fovy = MD_CAM_FOVY;
    game->camera.projection = CAMERA_PERSPECTIVE;
}

void md_render_shutdown(void)
{
    /* No GPU resources owned yet (immediate-mode primitives only). */
}

void md_render_arena(const MdFightState *fight)
{
    md_arena_draw(fight);
}

void md_render_fighter(const MdFighter *f, int awakening_stage)
{
    md_render_fighter_ex(f, awakening_stage, 0.0f, false, 0.0f);
}

void md_render_fighter_ex(const MdFighter *f, int awakening_stage, float plating_pulse,
                          bool reduce_flash, float cold_copy)
{
    md_mech_render_fighter_ex(f, awakening_stage, plating_pulse, reduce_flash, cold_copy, 0.0f,
                              false);
}

static void md_render_draw_pips(int x, int y, int filled, int total, Color on, Color off)
{
    const int r = 6;
    const int gap = 20;
    for (int i = 0; i < total; i++) {
        int px = x + i * gap;
        bool lit = (i < filled);
        Color c = lit ? on : off;
        DrawCircle(px, y, (float)(r + 2), Fade(on, lit ? 0.28f : 0.10f));
        DrawCircle(px, y, (float)r, c);
        DrawCircleLines(px, y, (float)(r + 1), Fade(on, lit ? 0.70f : 0.40f));
        if (lit) {
            DrawCircle(px - 1, y - 1, 2.0f, Fade(WHITE, 0.35f));
        }
    }
}

static void md_render_hud(const MdGame *game)
{
    const MdFightState *fight = &game->fight;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    DrawText("REDLINE SECTOR", 24, 16, 22, (Color){230, 222, 210, 245});
    DrawText("MIRROR DUEL", 24, 38, 13, Fade(MD_COL_PAPER, 0.70f));

    /* Round pips — first to fight->rounds_to_win. */
    int rounds = fight->rounds_to_win > 0 ? fight->rounds_to_win : MD_ROUNDS_TO_WIN_DEFAULT;
    char first_to[32];
    snprintf(first_to, sizeof(first_to), "FIRST TO %d", rounds);
    DrawText(first_to, 24, 54, 15, (Color){185, 172, 158, 230});

    /* Pit name — readable corner label during the bout. */
    {
        const char *pit = md_arena_name(md_arena_clamp_id(fight->arena_id));
        int pw = MeasureText(pit, 16);
        DrawText(pit, sw - 24 - pw, 44, 16, (Color){175, 165, 150, 220});
        /* Trial name — quieter second line; no loud badge. */
        if (fight->trial_active && fight->trial_id >= 0 && fight->trial_id < MD_TRIAL_COUNT) {
            const char *tn = md_trial_name((MdTrialId)fight->trial_id);
            int tnw = MeasureText(tn, 13);
            DrawText(tn, sw - 24 - tnw, 64, 13, (Color){160, 140, 115, 175});
        } else if (fight->rift_run_active || fight->ghost_rematch || game->riftrun.active) {
            char node[64];
            if (fight->ghost_rematch) {
                snprintf(node, sizeof(node), "ECHO COPY");
            } else {
                snprintf(node, sizeof(node), "DESCENT · %s %d/%d",
                         md_riftrun_node_label(game->riftrun.node), game->riftrun.node,
                         MD_RIFTRUN_NODES);
            }
            int nw = MeasureText(node, 13);
            DrawText(node, sw - 24 - nw, 64, 13, Fade(MD_COL_HOT, 0.78f));
            if (!fight->ghost_rematch && game->riftrun.contact_callsign[0] != '\0') {
                char cs[48];
                snprintf(cs, sizeof(cs), "CONTACT %s", game->riftrun.contact_callsign);
                int cw = MeasureText(cs, 12);
                DrawText(cs, sw - 24 - cw, 80, 12, Fade(MD_COL_COLD_HI, 0.90f));
            } else if (fight->ghost_rematch) {
                const char *echo = "ECHO COPY REMATCH";
                int ew = MeasureText(echo, 12);
                DrawText(echo, sw - 24 - ew, 80, 12, Fade(MD_COL_COLD_HI, 0.85f));
            }
            /* Node challenge chip + Blacksite stack. */
            int chip_y = 98;
            if (fight->rr_node_challenge != (int)MD_MUT_NONE) {
                const char *ch = md_riftrun_mut_name((MdMutationId)fight->rr_node_challenge);
                char label[48];
                snprintf(label, sizeof(label), "LAW · %s", ch);
                int w = MeasureText(label, 12) + 14;
                int x = sw - 24 - w;
                DrawRectangle(x, chip_y, w, 18, (Color){22, 18, 12, 230});
                DrawRectangle(x, chip_y, 3, 18, MD_COL_HOT);
                DrawText(label, x + 8, chip_y + 2, 12, MD_COL_HOT_HI);
                chip_y += 22;
            }
            if (game->riftrun.stack_count > 0) {
                int x = sw - 24;
                int y = chip_y;
                for (int i = game->riftrun.stack_count - 1; i >= 0 && i >= game->riftrun.stack_count - 6;
                     --i) {
                    const char *nm = md_riftrun_mut_name(game->riftrun.stack[i]);
                    int w = MeasureText(nm, 11) + 10;
                    x -= w;
                    DrawRectangle(x, y, w, 16, (Color){18, 14, 12, 210});
                    DrawText(nm, x + 5, y + 2, 11, (Color){200, 170, 140, 220});
                    x -= 4;
                }
            }
            if (fight->rr_sudden_armed) {
                const char *sd = "CONTACT CLOCK";
                DrawText(sd, (sw - MeasureText(sd, 16)) / 2, 58, 16,
                         Fade((Color){255, 120, 50, 255},
                              0.7f + 0.3f * (0.5f + 0.5f * sinf((float)GetTime() * 5.0f))));
            }
        }
    }

    Color ember_on = MD_COL_HOT_HI;
    ember_on.a = 245;
    Color ember_off = (Color){42, 30, 24, 200};
    Color merc_on = MD_COL_COLD_HI;
    merc_on.a = 245;
    Color merc_off = (Color){28, 32, 28, 200};

    md_render_draw_pips(24, 84, fight->player_wins, rounds, ember_on, ember_off);
    md_render_draw_pips(sw - 24 - (rounds - 1) * 20, 84, fight->rival_wins, rounds, merc_on,
                        merc_off);

    /* RF4 Corps radio whisper — Pattern match / Imprint bleed / Callsign match (static). */
    if (game->menu.whisper_timer > 0.0f && game->menu.whisper[0] != '\0' &&
        (fight->rift_run_active || game->riftrun.active)) {
        float life = game->menu.whisper_timer;
        float alpha = life > 0.5f ? 1.0f : (life / 0.5f);
        float t = (float)GetTime();
        float static_flicker = 0.82f + 0.18f * (0.5f + 0.5f * sinf(t * 37.0f));
        int jitter = ((int)(sinf(t * 53.0f) * 2.4f));
        int ww = MeasureText(game->menu.whisper, 18);
        int bx = (sw - ww) / 2 - 16 + jitter;
        DrawRectangle(bx, sh - 78, ww + 32, 28, Fade((Color){12, 12, 10, 255}, 0.72f * alpha));
        /* Soft static hash lines */
        for (int i = 0; i < 3; ++i) {
            int ly = sh - 76 + i * 8 + ((int)(t * 40.0f + (float)i * 11.0f) % 3);
            DrawRectangle(bx + 4, ly, ww + 24, 1,
                          Fade(MD_COL_COLD, 0.14f * alpha * static_flicker));
        }
        DrawText(game->menu.whisper, (sw - ww) / 2 + jitter, sh - 72, 18,
                 Fade(MD_COL_PAPER, 0.92f * alpha * static_flicker));
    }

    /* Center round timer when enabled in Settings. */
    if (fight->round_time_limit > 0.01f) {
        int secs = (int)ceilf(fight->round_time_left);
        if (secs < 0) {
            secs = 0;
        }
        char tbuf[16];
        snprintf(tbuf, sizeof(tbuf), "%d", secs);
        int tsize = (secs <= 5) ? 36 : 28;
        int twt = MeasureText(tbuf, tsize);
        Color tc = (secs <= 5) ? MD_COL_HOT_HI : (Color){210, 200, 185, 230};
        float pulse = (secs <= 5) ? (0.70f + 0.30f * (0.5f + 0.5f * sinf((float)GetTime() * 6.0f)))
                                  : 1.0f;
        DrawText(tbuf, (sw - twt) / 2, 22, tsize, Fade(tc, pulse));
    }

    /* Practice badge — obvious stakes-off chip (+ optional drill name). */
    if (fight->practice_mode) {
        float fp = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));
        const char *drill_name = NULL;
        switch (fight->practice_drill) {
        case MD_DRILL_TEACH_BLOCK:
            drill_name = "TEACH BLOCK";
            break;
        case MD_DRILL_TEACH_DASH:
            drill_name = "TEACH DASH";
            break;
        case MD_DRILL_BREAK_RUSH:
            drill_name = "BREAK RUSH";
            break;
        default:
            break;
        }
        char badge[48];
        if (drill_name != NULL) {
            snprintf(badge, sizeof(badge), "PRACTICE · %s", drill_name);
        } else {
            snprintf(badge, sizeof(badge), "PRACTICE");
        }
        int bw = MeasureText(badge, 18);
        int chip_w = bw + 28;
        int chip_x = (sw - chip_w) / 2;
        int chip_y = (fight->round_time_limit > 0.01f) ? 58 : 48;
        DrawRectangle(chip_x, chip_y, chip_w, 26, (Color){18, 14, 10, 220});
        DrawRectangleLinesEx((Rectangle){(float)chip_x, (float)chip_y, (float)chip_w, 26.0f}, 1.5f,
                             Fade(MD_COL_HOT, 0.45f + 0.40f * fp));
        DrawText(badge, chip_x + 14, chip_y + 4, 18,
                 Fade(MD_COL_HOT_HI, 0.85f + 0.15f * fp));
        int tip_y = chip_y + 28;
        if (fight->practice_infinite_hp) {
            const char *inf = "INFINITE HP · I";
            int iw = MeasureText(inf, 12);
            DrawText(inf, (sw - iw) / 2, tip_y, 12, Fade((Color){180, 170, 155, 255}, 0.85f));
            tip_y += 14;
        }
        {
            const char *hint = "O / VIEW · CYCLE DRILL";
            int hw = MeasureText(hint, 12);
            DrawText(hint, (sw - hw) / 2, tip_y, 12, Fade((Color){160, 150, 135, 255}, 0.75f));
        }
    }

    /* Thin HP read as shell integrity — no ML chrome. */
    const MdFighter *a = &fight->fighters[MD_FIGHTER_PLAYER];
    const MdFighter *b = &fight->fighters[MD_FIGHTER_RIVAL];
    float a_pct = (a->hp_max > 0.0f) ? (a->hp / a->hp_max) : 0.0f;
    float b_pct = (b->hp_max > 0.0f) ? (b->hp / b->hp_max) : 0.0f;
    if (a_pct < 0.0f) {
        a_pct = 0.0f;
    }
    if (a_pct > 1.0f) {
        a_pct = 1.0f;
    }
    if (b_pct < 0.0f) {
        b_pct = 0.0f;
    }
    if (b_pct > 1.0f) {
        b_pct = 1.0f;
    }

    const int bar_w = 220;
    const int bar_h = 11;
    int left_x = 24;
    int right_x = sw - 24 - bar_w;
    int y = 106;

    if (fight->rr_shared_hp) {
        /* Twin Vein — one shared pool, centered. */
        float shared_pct = (fight->rr_shared_hp_max > 0.0f)
                               ? (fight->rr_shared_hp_val / fight->rr_shared_hp_max)
                               : a_pct;
        if (shared_pct < 0.0f) {
            shared_pct = 0.0f;
        }
        if (shared_pct > 1.0f) {
            shared_pct = 1.0f;
        }
        const int twin_w = 320;
        int twin_x = (sw - twin_w) / 2;
        DrawRectangle(twin_x - 1, y - 1, twin_w + 2, bar_h + 2, (Color){22, 20, 18, 220});
        DrawRectangle(twin_x, y, twin_w, bar_h, (Color){30, 28, 24, 230});
        DrawRectangle(twin_x, y, (int)(twin_w * shared_pct), bar_h, MD_COL_HOT);
        if (shared_pct > 0.02f) {
            DrawRectangle(twin_x, y, (int)(twin_w * shared_pct), 3,
                          Fade(MD_COL_HOT_HI, 0.50f));
        }
        DrawRectangleLines(twin_x, y, twin_w, bar_h, (Color){90, 70, 50, 200});
        const char *twin = "TWIN VEIN";
        DrawText(twin, (sw - MeasureText(twin, 14)) / 2, y + 14, 14, MD_COL_HOT_HI);
    } else {
        /* Hot-trace integrity — dirty amber fill. */
        DrawRectangle(left_x - 1, y - 1, bar_w + 2, bar_h + 2, (Color){28, 22, 18, 220});
        DrawRectangle(left_x, y, bar_w, bar_h, (Color){36, 28, 24, 230});
        DrawRectangle(left_x, y, (int)(bar_w * a_pct), bar_h, MD_COL_HOT);
        if (a_pct > 0.02f) {
            DrawRectangle(left_x, y, (int)(bar_w * a_pct), 3, Fade(MD_COL_HOT_HI, 0.55f));
        }
        DrawRectangleLines(left_x, y, bar_w, bar_h, (Color){90, 55, 35, 200});
        /* Ember Legend title — diegetic stage name, not a meter. */
        const char *legend_label = md_legend_name((MdLegendStage)fight->player_legend);
        DrawText(legend_label, left_x, y + 14, 16, MD_COL_HOT_HI);

        /* Cold-copy integrity — olive/steel fill; drains from the right. */
        DrawRectangle(right_x - 1, y - 1, bar_w + 2, bar_h + 2, (Color){18, 20, 18, 220});
        DrawRectangle(right_x, y, bar_w, bar_h, (Color){26, 30, 26, 230});
        DrawRectangle(right_x + (int)(bar_w * (1.0f - b_pct)), y, (int)(bar_w * b_pct), bar_h,
                      MD_COL_COLD);
        if (b_pct > 0.02f) {
            int bx = right_x + (int)(bar_w * (1.0f - b_pct));
            DrawRectangle(bx, y, (int)(bar_w * b_pct), 3, Fade(MD_COL_COLD_HI, 0.45f));
        }
        DrawRectangleLines(right_x, y, bar_w, bar_h, (Color){55, 70, 55, 200});
    }

    /* EN reservoir — dirty amber when charged, mud gray when depleted/recharging. */
    int en_y = y + 30;
    if (a->loadout_applied && a->en_max > 0.01f) {
        float en_pct = a->en_current / a->en_max;
        if (en_pct < 0.0f) {
            en_pct = 0.0f;
        }
        if (en_pct > 1.0f) {
            en_pct = 1.0f;
        }
        const int en_h = 7;
        DrawText("EN", left_x, en_y - 1, 11, Fade(MD_COL_PAPER, 0.75f));
        int en_bar_x = left_x + 22;
        int en_bar_w = bar_w - 22;
        DrawRectangle(en_bar_x - 1, en_y - 1, en_bar_w + 2, en_h + 2, (Color){22, 20, 18, 220});
        DrawRectangle(en_bar_x, en_y, en_bar_w, en_h, (Color){30, 28, 24, 230});
        Color en_fill = (en_pct <= 0.02f) ? MD_COL_MUD
                        : (a->en_recharge_delay > 0.01f ? MD_COL_STEEL : MD_COL_HOT);
        DrawRectangle(en_bar_x, en_y, (int)(en_bar_w * en_pct), en_h, en_fill);
        if (en_pct <= 0.02f) {
            DrawText("EMPTY", en_bar_x + 4, en_y - 1, 10, Fade(MD_COL_RUST, 0.90f));
        } else if (a->en_recharge_delay > 0.01f) {
            DrawText("RECHARGE", en_bar_x + en_bar_w - MeasureText("RECHARGE", 10) - 2, en_y - 1,
                     10, Fade(MD_COL_STEEL, 0.95f));
        }
    }

    /* Compact frame assembly readout — chassis / mounts / support. */
    if (a->loadout_applied) {
        MdLegType leg = a->leg_type;
        const char *leg_name = md_mech_leg_architecture_name(leg);
        int hp_l = md_mech_weapon_from_part(a->loadout.slot[MD_PART_SLOT_WEAPON_LEFT]);
        int hp_r = md_mech_weapon_from_part(a->loadout.slot[MD_PART_SLOT_WEAPON_RIGHT]);
        const char *wl = md_hud_weapon_name((MdWeaponId)hp_l);
        const char *wr = md_hud_weapon_name((MdWeaponId)hp_r);
        const char *sup = md_mech_support_label(a->loadout.slot[MD_PART_SLOT_SUPPORT]);
        char asm_line[128];
        int active = a->loadout.active_hardpoint;
        snprintf(asm_line, sizeof(asm_line), "%s  ·  L:%s%s  R:%s%s  ·  %s", leg_name, wl,
                 active == 0 ? "*" : "", wr, active == 1 ? "*" : "", sup);
        DrawText(asm_line, left_x, en_y + 12, 11, Fade(MD_COL_PAPER, 0.78f));
    }

    /* Facet duel reads as labeled memory (e.g. THE RUSH) — not awakening chrome. */
    char facet_title[40];
    facet_title[0] = '\0';
    if (fight->facet_duel && fight->facet_arch > (int)MD_FACET_NONE &&
        fight->facet_arch < (int)MD_FACET_ARCHETYPE_COUNT) {
        md_render_facet_title_upper((MdFacetArchetype)fight->facet_arch, facet_title,
                                    (int)sizeof(facet_title));
    }
    const char *rival_label =
        (facet_title[0] != '\0') ? facet_title : md_awakening_title(fight->rival_awakening);
    if (!fight->rr_shared_hp) {
        int tw = MeasureText(rival_label, 16);
        DrawText(rival_label, right_x + bar_w - tw, y + 14, 16,
                 (facet_title[0] != '\0') ? MD_COL_COLD_HI : MD_COL_COLD);
    }

    /* Memory / Past Self chip near rival — diegetic, no ML jargon on facets. */
    bool frozen_hud = fight->frozen_rival || md_rival_is_frozen();
    if (facet_title[0] != '\0') {
        float fp = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.4f));
        const char *badge = facet_title;
        const char *sub = "A SHAPE THE RIFT KEPT";
        int bw = MeasureText(badge, 18);
        int sw_sub = MeasureText(sub, 14);
        int chip_w = (bw > sw_sub ? bw : sw_sub) + 28;
        int chip_x = right_x + bar_w - chip_w;
        int chip_y = y + 34;
        DrawRectangle(chip_x, chip_y, chip_w, 40, (Color){14, 16, 14, 230});
        DrawRectangleLinesEx((Rectangle){(float)chip_x, (float)chip_y, (float)chip_w, 40.0f}, 1.5f,
                             Fade(MD_COL_COLD, 0.45f + 0.40f * fp));
        DrawRectangle(chip_x, chip_y, 4, 40, Fade(MD_COL_COLD_HI, 0.70f + 0.30f * fp));
        DrawText(badge, chip_x + 14, chip_y + 4, 18,
                 Fade(MD_COL_PAPER, 0.85f + 0.15f * fp));
        DrawText(sub, chip_x + 14, chip_y + 22, 14, Fade(MD_COL_COLD_HI, 0.90f));
        md_render_draw_mercury_glyph_2d(chip_x - 14, chip_y + 20, 0.85f, 0.35f + 0.25f * fp);
        if (fight->fusion_active && fight->fusion_len > 0) {
            char fus[40];
            snprintf(fus, sizeof(fus), "FUSION  %d / %d", fight->fusion_index + 1,
                     fight->fusion_len);
            int fw = MeasureText(fus, 14);
            DrawText(fus, chip_x + chip_w - fw, chip_y + 44, 14,
                     Fade(MD_COL_PAPER, 0.85f));
        }
    } else if (frozen_hud) {
        float fp = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.4f));
        const char *badge = "PAST SELF";
        const char *sub = "FROZEN MIRROR · learning off";
        int bw = MeasureText(badge, 18);
        int sw_sub = MeasureText(sub, 14);
        int chip_w = (bw > sw_sub ? bw : sw_sub) + 28;
        int chip_x = right_x + bar_w - chip_w;
        int chip_y = y + 34;
        DrawRectangle(chip_x, chip_y, chip_w, 40, (Color){14, 16, 14, 230});
        DrawRectangleLinesEx((Rectangle){(float)chip_x, (float)chip_y, (float)chip_w, 40.0f}, 1.5f,
                             Fade(MD_COL_COLD, 0.45f + 0.40f * fp));
        DrawRectangle(chip_x, chip_y, 4, 40, Fade(MD_COL_COLD_HI, 0.70f + 0.30f * fp));
        DrawText(badge, chip_x + 14, chip_y + 4, 18,
                 Fade(MD_COL_PAPER, 0.85f + 0.15f * fp));
        DrawText(sub, chip_x + 14, chip_y + 22, 14, Fade(MD_COL_COLD_HI, 0.90f));
    }

    /* Current weapon + mastery whisper + finisher meter. Asymmetric: both kits named. */
    int kit_y = a->loadout_applied ? y + 56 : y + 34;
    MdWeaponId weapon_id = fight->selected_weapon;
    if ((int)a->weapon >= 0 && (int)a->weapon < MD_WEAPON_COUNT) {
        weapon_id = a->weapon;
    }
    const char *weapon_name = md_hud_weapon_name(weapon_id);
    int weapon_x = left_x;
    if (md_mastery_has_apex_nick(&game->profile, weapon_id)) {
        float np = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));
        md_render_draw_mercury_glyph_2d(left_x + 8, kit_y + 10, 0.85f, 0.40f + 0.25f * np);
        weapon_x = left_x + 22;
    }
    DrawText(weapon_name, weapon_x, kit_y, 20, MD_COL_HOT_HI);
    {
        const char *mastery = md_mastery_title(weapon_id, &game->profile);
        DrawText(mastery, left_x, kit_y + 22, 14, (Color){200, 160, 110, 210});
    }
    if (fight->hard_swap_enabled && (fight->rift_run_active || fight->ghost_rematch)) {
        /* RF2: laminated-spec loadout card — Corps stencil, not freeform HUD chrome. */
        const char *lname = md_hud_weapon_name(fight->hardpoint[0]);
        const char *rname = md_hud_weapon_name(fight->hardpoint[1]);
        const int card_x = left_x - 4;
        const int card_y = kit_y + 36;
        const int card_w = 268;
        const int card_h = 54;
        DrawRectangle(card_x, card_y, card_w, card_h, (Color){16, 18, 16, 235});
        DrawRectangleLinesEx(
            (Rectangle){(float)card_x, (float)card_y, (float)card_w, (float)card_h}, 1.5f,
            (Color){90, 110, 85, 210});
        DrawRectangle(card_x, card_y, 3, card_h, (Color){180, 150, 70, 230});
        {
            char hdr[48];
            snprintf(hdr, sizeof(hdr), "FRAME %s  ·  SPLIT",
                     md_riftrun_frame_name(game->riftrun.frame));
            DrawText(hdr, card_x + 10, card_y + 4, 11, (Color){160, 175, 140, 220});
        }

        /* L / R hardpoint rows */
        Color l_col = fight->active_hardpoint == 0 ? MD_COL_HOT_HI : MD_COL_COLD;
        Color r_col = fight->active_hardpoint == 1 ? MD_COL_HOT_HI : MD_COL_COLD;
        char lrow[72];
        char rrow[72];
        snprintf(lrow, sizeof(lrow), "L-ARM  %s%s", lname,
                 fight->active_hardpoint == 0 ? "  ◂ ACTIVE" : "");
        snprintf(rrow, sizeof(rrow), "R-ARM  %s%s", rname,
                 fight->active_hardpoint == 1 ? "  ◂ ACTIVE" : "");
        DrawText(lrow, card_x + 10, card_y + 20, 13, l_col);
        DrawText(rrow, card_x + 10, card_y + 36, 13, r_col);

        /* Hard-Swap telegraph strip under the card */
        const int strip_y = card_y + card_h + 4;
        const int strip_w = card_w;
        float open_max =
            fight->hard_swap_open_max > 0.05f ? fight->hard_swap_open_max : MD_HARD_SWAP_OPEN_DUR;
        if (fight->hard_swap_open > 0.0f) {
            float frac = fight->hard_swap_open / open_max;
            if (frac < 0.0f) {
                frac = 0.0f;
            }
            if (frac > 1.0f) {
                frac = 1.0f;
            }
            DrawRectangle(card_x, strip_y, strip_w, 14, (Color){40, 22, 12, 230});
            DrawRectangle(card_x, strip_y, (int)((float)strip_w * frac), 14, MD_COL_HOT);
            DrawRectangleLinesEx(
                (Rectangle){(float)card_x, (float)strip_y, (float)strip_w, 14.0f}, 1.0f,
                Fade(MD_COL_HOT_HI, 0.85f));
            DrawText("FRAME OPEN  ·  Q/Y CANCEL", card_x + 6, strip_y + 1, 11, MD_COL_PAPER);
        } else if (fight->hard_swap_cd > 0.0f) {
            float cd_frac = fight->hard_swap_cd / MD_HARD_SWAP_CD;
            if (cd_frac > 1.0f) {
                cd_frac = 1.0f;
            }
            DrawRectangle(card_x, strip_y, strip_w, 14, (Color){18, 20, 18, 230});
            DrawRectangle(card_x, strip_y, (int)((float)strip_w * (1.0f - cd_frac)), 14,
                          Fade(MD_COL_COLD, 0.75f));
            DrawText("HARD-SWAP  ·  COOLING", card_x + 6, strip_y + 1, 11, MD_COL_COLD_HI);
        } else {
            DrawRectangle(card_x, strip_y, strip_w, 14, (Color){18, 22, 18, 220});
            DrawText("HARD-SWAP  ·  Q / Y  READY", card_x + 6, strip_y + 1, 11,
                     Fade(MD_COL_COLD_HI, 0.82f));
        }
    }

    if (fight->asymmetric_weapons) {
        MdWeaponId rival_weapon_id = fight->rival_weapon;
        if ((int)b->weapon >= 0 && (int)b->weapon < MD_WEAPON_COUNT) {
            rival_weapon_id = b->weapon;
        }
        const char *rival_weapon_name = md_hud_weapon_name(rival_weapon_id);
        int rww = MeasureText(rival_weapon_name, 20);
        DrawText(rival_weapon_name, right_x + bar_w - rww, y + 34, 20, MD_COL_COLD_HI);
    }

    float meter = a->finisher_meter;
    if (meter < 0.0f) {
        meter = 0.0f;
    }
    if (meter > MD_FINISHER_METER_MAX) {
        meter = MD_FINISHER_METER_MAX;
    }
    float meter_pct = meter / MD_FINISHER_METER_MAX;
    const int meter_w = 220;
    const int meter_h = 12;
    int meter_y = kit_y + 42;
    if (fight->hard_swap_enabled && (fight->rift_run_active || fight->ghost_rematch)) {
        meter_y = kit_y + 112;
    }
    DrawText("FINISHER", left_x, meter_y, 15, (Color){200, 190, 175, 220});
    DrawRectangle(left_x - 1, meter_y + 19, meter_w + 2, meter_h + 2, (Color){28, 22, 18, 220});
    DrawRectangle(left_x, meter_y + 20, meter_w, meter_h, (Color){32, 28, 26, 230});
    Color meter_fill = (meter_pct >= 1.0f) ? MD_COL_HOT_HI : MD_COL_HOT;
    if (meter_pct >= 1.0f) {
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 7.0f));
        meter_fill = Fade(MD_COL_HOT_HI, 0.85f + 0.15f * pulse);
        DrawRectangle(left_x - 5, meter_y + 15, meter_w + 10, meter_h + 10,
                      Fade(MD_COL_HOT, 0.22f * pulse));
        DrawRectangleLinesEx(
            (Rectangle){(float)(left_x - 3), (float)(meter_y + 17), (float)(meter_w + 6),
                        (float)(meter_h + 6)},
            1.5f, Fade(MD_COL_HOT_HI, 0.55f + 0.40f * pulse));
        const char *ready = "READY";
        int rsz = 18;
        int rw = MeasureText(ready, rsz);
        int rx = left_x + meter_w - rw;
        DrawRectangle(rx - 8, meter_y - 2, rw + 16, rsz + 4,
                      Fade((Color){40, 24, 12, 255}, 0.70f + 0.20f * pulse));
        DrawText(ready, rx, meter_y, rsz, Fade(MD_COL_HOT_HI, 0.75f + 0.25f * pulse));
    }
    DrawRectangle(left_x, meter_y + 20, (int)(meter_w * meter_pct), meter_h, meter_fill);
    if (meter_pct > 0.02f) {
        DrawRectangle(left_x, meter_y + 20, (int)(meter_w * meter_pct), 3,
                      Fade(MD_COL_HOT_HI, meter_pct >= 1.0f ? 0.65f : 0.40f));
    }
    DrawRectangleLines(left_x, meter_y + 20, meter_w, meter_h,
                       (meter_pct >= 1.0f) ? MD_COL_HOT_HI : MD_COL_RUST);

    static bool s_victory_sting_played = false;
    if (!(fight->match_over || game->scene == MD_SCENE_MATCH_OVER)) {
        s_victory_sting_played = false;
    }
    if (fight->match_over || game->scene == MD_SCENE_MATCH_OVER) {
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));
        const int cy = sh / 2;
        const bool practice = fight->practice_mode;
        const bool past_ok = !practice && md_rival_has_snapshot();
        const bool player_won = !practice && fight->match_winner == MD_FIGHTER_PLAYER;
        const bool rival_won = !practice && fight->match_winner == MD_FIGHTER_RIVAL;

        /* Victory sting once per results card appearance. */
        if (!s_victory_sting_played) {
            s_victory_sting_played = true;
            if (player_won) {
                md_audio_play(MD_SFX_VICTORY);
            } else if (rival_won) {
                md_audio_play(MD_SFX_KO);
            }
        }

        /* Dim the arena under a heavy curtain — taller band for the results card. */
        DrawRectangle(0, 0, sw, sh, (Color){4, 5, 8, 168});
        DrawRectangle(0, cy - 188, sw, 400, (Color){10, 10, 14, 220});
        Color top_edge = player_won ? ember_on : (rival_won ? merc_on : ember_on);
        Color bot_edge = rival_won ? merc_on : (player_won ? ember_on : merc_on);
        DrawRectangle(0, cy - 188, sw, 4, Fade(top_edge, 0.60f * pulse));
        DrawRectangle(0, cy + 208, sw, 4, Fade(bot_edge, 0.50f * pulse));

        const bool rift_mode = fight->rift_run_active || fight->ghost_rematch ||
                               (game->riftrun.active || game->riftrun.ended);
        const char *eyebrow = practice ? "PRACTICE" : (rift_mode ? "CONTACT CLOSED" : "MATCH OVER");
        Color eyebrow_c = (Color){165, 156, 145, 225};
        if (player_won) {
            eyebrow = rift_mode ? "SORTIE CLEAR" : "VICTORY";
            eyebrow_c = Fade(MD_COL_HOT_HI, 0.85f + 0.15f * pulse);
        } else if (rival_won) {
            eyebrow = rift_mode ? "FRAME DOWN" : "DEFEAT";
            eyebrow_c = Fade(MD_COL_COLD_HI, 0.85f + 0.15f * pulse);
        }
        int ew = MeasureText(eyebrow, 20);
        DrawText(eyebrow, (sw - ew) / 2, cy - 168, 20, eyebrow_c);

        const char *headline = "DRAW";
        const char *sub = rift_mode ? "Neither held the range" : "Neither held the rift";
        Color wc = (Color){200, 190, 178, 235};
        if (practice) {
            headline = "PRACTICE COMPLETE";
            sub = "No scars · the chronicle sleeps";
            wc = (Color){215, 205, 190, 245};
        } else if (player_won) {
            if (rift_mode) {
                headline = "OPERATOR HOLDS";
                sub = fight->rr_prime_equal ? "Prime Draft logged — equal weight"
                                            : "Contact stamped. Descend when ready.";
            } else {
                headline = "EMBER WINS";
                sub = "The rift remembers your fire";
            }
            wc = MD_COL_HOT;
        } else if (rival_won) {
            if (rift_mode) {
                headline = "CONTACT HOLDS";
                sub = "After-action: frame not recovered";
            } else {
                headline = "MERCURY WINS";
                sub = "The mirror claimed this bout";
            }
            wc = MD_COL_COLD_HI;
        }
        int hsz = practice ? 44 : 56;
        int hw = MeasureText(headline, hsz);
        DrawText(headline, (sw - hw) / 2 + 2, cy - 132, hsz, Fade(BLACK, 0.55f));
        DrawText(headline, (sw - hw) / 2, cy - 134, hsz, wc);
        /* Soft paper wash behind the result — no neon bloom. */
        if (!practice) {
            Color wash = player_won ? MD_COL_HOT
                                    : (rival_won ? MD_COL_COLD
                                                 : MD_COL_STEEL);
            DrawRectangle((sw - hw) / 2 - 24, cy - 140, hw + 48, hsz + 16,
                          Fade(wash, 0.10f + 0.04f * pulse));
        }
        /* Crystallize: tiny mercury glyph flash above the result card. */
        if (game->match_over.crystallize_glyph > 0.01f) {
            float life = game->match_over.crystallize_glyph;
            float fade = life / 2.6f;
            if (fade > 1.0f) {
                fade = 1.0f;
            }
            if (life < 0.55f) {
                fade *= life / 0.55f;
            }
            float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 5.5f));
            md_render_draw_mercury_glyph_2d(sw / 2, cy - 172, 1.15f + 0.15f * breath,
                                            fade * (0.55f + 0.40f * breath));
        }
        int swt = MeasureText(sub, 18);
        DrawText(sub, (sw - swt) / 2, cy - 70, 18, (Color){205, 195, 180, 235});

        /* Legend · Awakening — diegetic titles, not XP chrome. */
        const char *leg = md_legend_name((MdLegendStage)fight->player_legend);
        const char *awk = md_awakening_title(fight->rival_awakening);
        const char *dot = "  ·  ";
        int leg_w = MeasureText(leg, 20);
        int dot_w = MeasureText(dot, 20);
        int awk_w = MeasureText(awk, 20);
        int face_x = (sw - (leg_w + dot_w + awk_w)) / 2;
        DrawText(leg, face_x, cy - 40, 20, Fade(ember_on, 0.92f));
        DrawText(dot, face_x + leg_w, cy - 40, 20, (Color){140, 135, 128, 200});
        DrawText(awk, face_x + leg_w + dot_w, cy - 40, 20, Fade(merc_on, 0.92f));

        /* Arms named — ember left, mercury right, with a clear divider. */
        MdWeaponId pw = fight->selected_weapon;
        MdWeaponId rw = fight->rival_weapon;
        if ((int)a->weapon >= 0 && (int)a->weapon < MD_WEAPON_COUNT) {
            pw = a->weapon;
        }
        if ((int)b->weapon >= 0 && (int)b->weapon < MD_WEAPON_COUNT) {
            rw = b->weapon;
        }
        const char *pn = md_hud_weapon_name(pw);
        const char *rn = md_hud_weapon_name(rw);
        const char *vs = "  —  ";
        int asz = 20;
        int pn_w = MeasureText(pn, asz);
        int vs_w = MeasureText(vs, asz);
        int rn_w = MeasureText(rn, asz);
        int arms_w = pn_w + vs_w + rn_w;
        int arms_x = (sw - arms_w) / 2;
        int arms_y = cy - 8;
        DrawRectangle(arms_x - 16, arms_y - 4, arms_w + 32, asz + 10, (Color){14, 14, 18, 180});
        DrawRectangle(arms_x - 16, arms_y - 4, 3, asz + 10, Fade(ember_on, 0.75f));
        DrawRectangle(arms_x + arms_w + 13, arms_y - 4, 3, asz + 10, Fade(merc_on, 0.75f));
        DrawText(pn, arms_x, arms_y, asz, (Color){255, 170, 90, 250});
        DrawText(vs, arms_x + pn_w, arms_y, asz, (Color){130, 125, 118, 210});
        DrawText(rn, arms_x + pn_w + vs_w, arms_y, asz, MD_COL_COLD_HI);

        /* Round pips — ember left, mercury right, centered. */
        int pip_gap = 20;
        int pip_span = (rounds > 1) ? (rounds - 1) * pip_gap : 0;
        int mid_gap = 44;
        int total_span = pip_span * 2 + mid_gap;
        int pip_left = (sw - total_span) / 2;
        md_render_draw_pips(pip_left, cy + 32, fight->player_wins, rounds, ember_on, ember_off);
        md_render_draw_pips(pip_left + pip_span + mid_gap, cy + 32, fight->rival_wins, rounds,
                            merc_on, merc_off);
        DrawText("·", (sw - MeasureText("·", 18)) / 2, cy + 22, 18, (Color){120, 115, 108, 190});

        /* Results actions — mode-filtered list (only reachable choices). */
        static const char *act_names[MD_MATCH_OVER_COUNT] = {
            "Rematch", "Swap arms", "Past Self", "Change arm", "Bay 7", "Next Facet",
            "Field Strip", "Continue Descent", "Abort Sortie"
        };
        const bool fusion_next = fight->fusion_active &&
                                 (fight->fusion_index + 1) < fight->fusion_len;
        const bool rift_active = game->riftrun.active && !game->riftrun.ended;
        const bool rift_ended = game->riftrun.ended;
        const bool rift_draft = game->riftrun.awaiting_draft;
        /* Recompute for action list (eyebrow already used rift_mode above). */
        const bool rift_list = rift_active || rift_ended || fight->rift_run_active ||
                               fight->ghost_rematch;

        MdMatchOverAction opts[MD_MATCH_OVER_COUNT];
        int opt_n = 0;
        if (rift_list) {
            if (rift_draft) {
                opts[opt_n++] = MD_MATCH_OVER_RIFT_DRAFT;
            } else if (rift_active && !rift_ended) {
                opts[opt_n++] = MD_MATCH_OVER_RIFT_NEXT;
            }
            if (rift_active) {
                opts[opt_n++] = MD_MATCH_OVER_RIFT_GIVE_UP;
            }
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        } else if (fight->fusion_active) {
            if (fusion_next) {
                opts[opt_n++] = MD_MATCH_OVER_FUSION_NEXT;
            }
            opts[opt_n++] = MD_MATCH_OVER_REMATCH;
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        } else {
            opts[opt_n++] = MD_MATCH_OVER_REMATCH;
            opts[opt_n++] = MD_MATCH_OVER_SWAP_ARMS;
            if (past_ok) {
                opts[opt_n++] = MD_MATCH_OVER_PAST_SELF;
            }
            opts[opt_n++] = MD_MATCH_OVER_CHANGE_ARM;
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        }
        if (opt_n < 1) {
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        }

        for (int oi = 0; oi < opt_n; ++oi) {
            int i = (int)opts[oi];
            bool sel = (i == game->match_over.cursor);
            bool is_primary = (i == MD_MATCH_OVER_REMATCH || i == MD_MATCH_OVER_RIFT_DRAFT ||
                               i == MD_MATCH_OVER_RIFT_NEXT || i == MD_MATCH_OVER_FUSION_NEXT);
            Color c;
            if (sel) {
                c = Fade(MD_COL_HOT_HI, 0.88f + 0.12f * pulse);
            } else if (is_primary) {
                c = (Color){220, 175, 120, 230};
            } else {
                c = (Color){165, 160, 152, 205};
            }
            int size = sel ? 24 : (is_primary ? 20 : 18);
            int aw = MeasureText(act_names[i], size);
            int ay = cy + 56 + oi * 28;
            if (sel) {
                DrawRectangle((sw - aw) / 2 - 18, ay + 2, 5, size - 2,
                              Fade(ember_on, 0.85f + 0.15f * pulse));
                DrawRectangle((sw - aw) / 2 - 10, ay - 2, aw + 20, size + 6,
                              Fade((Color){40, 24, 12, 255}, 0.35f));
            }
            DrawText(act_names[i], (sw - aw) / 2, ay, size, c);
        }
    } else if (fight->round_over) {
        /* Present owns cinematic banners when its phase is active. */
        MdPresentPhase pp = fight->present.phase;
        bool present_owns =
            (pp == MD_PRESENT_KO_SLOWMO || pp == MD_PRESENT_RINGOUT ||
             pp == MD_PRESENT_ROUND_BANNER || pp == MD_PRESENT_REFORM);
        if (!present_owns) {
            const char *msg = "ROUND OVER";
            Color banner = (Color){240, 230, 220, 245};
            if (fight->ko_fighter >= 0) {
                msg = "KO";
                banner = (Color){255, 200, 120, 250};
            } else if (fight->ring_out_fighter >= 0) {
                msg = "RING OUT";
                banner = MD_COL_COLD_HI;
            }
            int size = 64;
            int mw = MeasureText(msg, size);
            DrawRectangle((sw - mw) / 2 - 28, sh / 2 - 48, mw + 56, 72, (Color){8, 8, 12, 180});
            DrawText(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f));
            DrawText(msg, (sw - mw) / 2, sh / 2 - 30, size, banner);
        }
    } else {
        s_victory_sting_played = false;
    }

    /* Compact corner legend during live combat only (not match-over). */
    if (!fight->match_over && game->scene != MD_SCENE_MATCH_OVER && !fight->round_over) {
        bool pad = (md_input_last_device() == MD_INPUT_DEVICE_GAMEPAD);
        char line1[96];
        char line2[96];
        if (pad) {
            snprintf(line1, sizeof(line1), "L move · R aim · %s dash",
                     md_input_bind_pad_label(MD_BIND_DASH));
            snprintf(line2, sizeof(line2), "%s · %s · %s · %s",
                     md_input_bind_pad_label(MD_BIND_LIGHT),
                     md_input_bind_pad_label(MD_BIND_HEAVY),
                     md_input_bind_pad_label(MD_BIND_BLOCK),
                     md_input_bind_pad_label(MD_BIND_FINISHER));
        } else {
            const char *ml = md_input_bind_mouse_label(MD_BIND_LIGHT);
            const char *mh = md_input_bind_mouse_label(MD_BIND_HEAVY);
            snprintf(line1, sizeof(line1), "WASD · mouse aim · %s dash",
                     md_input_bind_key_label(MD_BIND_DASH));
            if (ml[0] != '\0' && mh[0] != '\0') {
                snprintf(line2, sizeof(line2), "%s/%s · %s/%s · %s · %s",
                         md_input_bind_key_label(MD_BIND_LIGHT), ml,
                         md_input_bind_key_label(MD_BIND_HEAVY), mh,
                         md_input_bind_key_label(MD_BIND_BLOCK),
                         md_input_bind_key_label(MD_BIND_FINISHER));
            } else {
                snprintf(line2, sizeof(line2), "%s · %s · %s · %s",
                         md_input_bind_key_label(MD_BIND_LIGHT),
                         md_input_bind_key_label(MD_BIND_HEAVY),
                         md_input_bind_key_label(MD_BIND_BLOCK),
                         md_input_bind_key_label(MD_BIND_FINISHER));
            }
        }

        int fs = 14;
        int w1 = MeasureText(line1, fs);
        int w2 = MeasureText(line2, fs);
        int box_w = (w1 > w2 ? w1 : w2) + 20;
        if (box_w < 140) {
            box_w = 140;
        }
        int box_h = 40;
        int bx = sw - box_w - 16;
        int by = sh - box_h - 14;
        DrawRectangle(bx, by, box_w, box_h, (Color){8, 8, 10, 170});
        DrawRectangleLinesEx((Rectangle){(float)bx, (float)by, (float)box_w, (float)box_h}, 1.0f,
                             (Color){55, 48, 42, 160});
        DrawText(line1, bx + 10, by + 6, fs, (Color){200, 190, 175, 200});
        DrawText(line2, bx + 10, by + 22, fs, (Color){255, 175, 95, 210});

        /* Tutorial tip strip — bottom-center, above foot controls. */
        if (fight->tutorial_active && fight->present.phase == MD_PRESENT_FIGHTING) {
            static const char *tips[] = {
                "MOVE — WASD / left stick · aim with mouse / right stick",
                "DASH — burst to close or escape",
                "LIGHT — quick strike",
                "HEAVY — charged power (hold for bow)",
                "BLOCK — blunt incoming hits",
                "FINISHER — spend the meter when READY",
                "RIM — stay on the disk or you fall"
            };
            int tip_i = fight->tutorial_step;
            if (tip_i >= 0 && tip_i < (int)(sizeof(tips) / sizeof(tips[0]))) {
                const char *tip = tips[tip_i];
                int tfs = 18;
                int tw = MeasureText(tip, tfs);
                int tx = (sw - tw) / 2;
                int ty = sh - 64;
                DrawRectangle(tx - 16, ty - 6, tw + 32, 32, (Color){10, 8, 6, 190});
                DrawText(tip, tx, ty, tfs, MD_COL_HOT_HI);
            }
        } else if (fight->practice_mode) {
            const char *hint = "R reset round · I infinite HP";
            int hw = MeasureText(hint, 14);
            DrawText(hint, (sw - hw) / 2, sh - 58, 14, (Color){160, 150, 140, 180});
        }
    }
}

/* M5 cinematic text overlays — phase-gated, no present.c link required. */
static void md_render_present_overlays(const MdFightState *fight)
{
    if (fight == NULL) {
        return;
    }

    MdPresentPhase phase = fight->present.phase;
    float timer = fight->present.timer;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    if (phase == MD_PRESENT_STAREDOWN) {
        /* RF5: short dogtag flash tell on Prime — genotype stamp matches yours. */
        if (fight->rr_prime_equal && fight->dogtag_flash > 0.0f) {
            float a = fight->dogtag_flash / 0.22f;
            if (a > 1.0f) {
                a = 1.0f;
            }
            if (a < 0.0f) {
                a = 0.0f;
            }
            DrawRectangle(0, 0, sw, sh, Fade((Color){230, 225, 210, 255}, 0.22f * a));
            const char *tag = "B-07";
            int tw = MeasureText(tag, 48);
            DrawText(tag, (sw - tw) / 2 + 1, sh / 2 - 88, 48, Fade(BLACK, 0.45f * a));
            DrawText(tag, (sw - tw) / 2, sh / 2 - 90, 48,
                     Fade((Color){40, 38, 34, 255}, 0.85f * a));
            const char *sub = "DOGTAG MATCH";
            int swt = MeasureText(sub, 16);
            DrawText(sub, (sw - swt) / 2, sh / 2 - 40, 16,
                     Fade((Color){90, 88, 80, 255}, 0.70f * a));
        }
        /* Timer counts down from ~1.4s; last beat flashes FIGHT. */
        bool fight_flash = (timer <= 0.45f);
        if (fight_flash) {
            float a = 1.0f;
            if (timer < 0.18f) {
                a = timer / 0.18f;
            } else if (timer > 0.32f) {
                a = (0.45f - timer) / 0.13f;
            }
            if (a < 0.0f) {
                a = 0.0f;
            }
            if (a > 1.0f) {
                a = 1.0f;
            }
            const char *msg = "FIGHT";
            int size = 72;
            int mw = MeasureText(msg, size);
            DrawRectangle(0, sh / 2 - 56, sw, 100, Fade((Color){12, 8, 6, 255}, 0.35f * a));
            DrawText(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f * a));
            DrawText(msg, (sw - mw) / 2, sh / 2 - 30, size,
                     Fade((Color){255, 170, 70, 255}, 0.75f + 0.25f * a));
        } else {
            bool frozen = fight->frozen_rival || md_rival_is_frozen();
            bool facet = fight->facet_duel && fight->facet_arch > (int)MD_FACET_NONE;
            bool tutorial = fight->tutorial_active;
            bool prime = fight->rr_prime_equal;
            const char *msg = "…";
            if (facet) {
                msg = md_facet_archetype_title((MdFacetArchetype)fight->facet_arch);
            } else if (prime) {
                msg = "PRIME DRAFT";
            } else if (fight->rift_run_active) {
                msg = "WEAPONS FREE";
            } else if (frozen) {
                msg = "THE PAST SELF FORMS";
            } else if (tutorial) {
                msg = "TUTORIAL";
            }
            int size = (frozen || tutorial || facet || prime || fight->rift_run_active) ? 32 : 56;
            int mw = MeasureText(msg, size);
            float breath = 0.45f + 0.55f * (0.5f + 0.5f * sinf((float)GetTime() * 1.6f));
            Color msg_c = (frozen || facet) ? (Color){140, 220, 235, 255}
                                 : (tutorial ? (Color){255, 175, 90, 255}
                                             : (prime ? (Color){200, 198, 185, 255}
                                                      : (Color){210, 200, 190, 255}));
            DrawText(msg, (sw - mw) / 2, sh / 2 - 36, size, Fade(msg_c, breath));

            /* Pit name once at stare-down — diegetic place, not chrome. */
            {
                const char *pit = prime ? "Briefing Chamber"
                                        : md_arena_name(md_arena_clamp_id(fight->arena_id));
                /* RF7: Descent floors read as military range / lab clearance, not wound myth. */
                if (fight->rift_run_active && !prime && fight->rr_descent_node > 0) {
                    int n = fight->rr_descent_node;
                    if (n <= 3) {
                        pit = "Surplus Range";
                    } else if (n <= 6) {
                        pit = "Clearance Strip";
                    } else {
                        pit = "Clean-Room Deck";
                    }
                }
                int pw = MeasureText(pit, 20);
                DrawText(pit, (sw - pw) / 2, sh / 2 + 4, 20,
                         Fade((Color){200, 185, 165, 255}, 0.55f + 0.35f * breath));
            }

            const char *skip = tutorial ? "confirm / Esc  ·  skip tutorial    or wait for tips"
                                        : "any attack  ·  skip";
            int sk = MeasureText(skip, 16);
            DrawText(skip, (sw - sk) / 2, sh / 2 + 36, 16, Fade((Color){150, 140, 130, 255}, 0.75f));
            if (tutorial) {
                const char *sub = "Wait through the stare to keep guided tips";
                int swt = MeasureText(sub, 14);
                DrawText(sub, (sw - swt) / 2, sh / 2 + 58, 14,
                         Fade((Color){180, 165, 145, 255}, 0.80f));
            } else if (facet) {
                const char *sub = "Frozen facet · learning off";
                int swt = MeasureText(sub, 14);
                DrawText(sub, (sw - swt) / 2, sh / 2 + 58, 14,
                         Fade((Color){140, 200, 215, 255}, 0.85f));
            }
        }
        return;
    }

    if (phase == MD_PRESENT_FIGHTING && timer > 0.0f && timer <= 0.55f) {
        /* Optional FIGHT hold if present.c keeps a short post-stare timer. */
        float a = timer / 0.55f;
        if (a > 1.0f) {
            a = 1.0f;
        }
        const char *msg = "FIGHT";
        int size = 68;
        int mw = MeasureText(msg, size);
        DrawText(msg, (sw - mw) / 2, sh / 2 - 28, size, Fade((Color){255, 175, 80, 255}, a));
        return;
    }

    if (phase == MD_PRESENT_REFORM) {
        float pulse = 0.60f + 0.40f * (0.5f + 0.5f * sinf((float)GetTime() * 3.0f));
        bool frozen = fight->frozen_rival || md_rival_is_frozen();
        bool facet = fight->facet_duel && fight->facet_arch > (int)MD_FACET_NONE;
        const char *msg = fight->rift_run_active ? "FRAME REFORMS" : "THE MIRROR REFORMS";
        if (facet) {
            msg = md_facet_archetype_title((MdFacetArchetype)fight->facet_arch);
        } else if (frozen) {
            msg = "THE PAST SELF FORMS";
        }
        int size = 36;
        int mw = MeasureText(msg, size);
        DrawRectangle(0, sh / 2 - 48, sw, 88, (Color){6, 10, 14, 170});
        DrawRectangle(0, sh / 2 - 48, sw, 2, Fade((Color){80, 200, 220, 255}, 0.55f * pulse));
        DrawRectangle(0, sh / 2 + 38, sw, 2, Fade((Color){80, 200, 220, 255}, 0.35f * pulse));
        DrawText(msg, (sw - mw) / 2 + 1, sh / 2 - 14, size, Fade(BLACK, 0.50f));
        DrawText(msg, (sw - mw) / 2, sh / 2 - 16, size,
                 Fade((Color){140, 220, 235, 255}, 0.80f + 0.20f * pulse));
        return;
    }

    if (phase == MD_PRESENT_KO_SLOWMO || phase == MD_PRESENT_RINGOUT ||
        phase == MD_PRESENT_ROUND_BANNER) {
        const char *msg = "ROUND OVER";
        Color c = (Color){240, 230, 220, 245};
        if (fight->ko_fighter >= 0 || phase == MD_PRESENT_KO_SLOWMO) {
            msg = fight->rift_run_active ? "FRAME KO" : "KO";
            c = MD_COL_HOT_HI;
        } else if (fight->ring_out_fighter >= 0 || phase == MD_PRESENT_RINGOUT) {
            msg = fight->rift_run_active ? "RANGE OUT" : "RING OUT";
            c = MD_COL_COLD_HI;
        } else if (fight->round_time_limit > 0.01f && fight->round_time_left <= 0.01f &&
                   fight->ko_fighter < 0 && fight->ring_out_fighter < 0) {
            msg = "TIME";
            c = MD_COL_HOT;
        }
        int size = (phase == MD_PRESENT_ROUND_BANNER) ? 68 : 56;
        int mw = MeasureText(msg, size);
        float a = (phase == MD_PRESENT_KO_SLOWMO) ? 0.75f : 1.0f;
        DrawText(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f * a));
        DrawText(msg, (sw - mw) / 2, sh / 2 - 30, size, Fade(c, a));
    }
}

void md_render_frame(const MdGame *game)
{
    if (game == NULL) {
        return;
    }

    const bool hub = (game->scene == MD_SCENE_BOOT || game->scene == MD_SCENE_MENU);
    const bool garage_scene = (game->scene == MD_SCENE_GARAGE);

    /* Camera shake mutates presentation state; base pose is restored each frame in vfx. */
    md_vfx_apply_camera((MdGame *)game);

    /* Hub-only: slow camera drift so the rift feels alive behind the brand. */
    if (hub) {
        float ht = (float)GetTime();
        float dx = sinf(ht * 0.14f) * 1.35f;
        float dz = cosf(ht * 0.11f) * 0.95f;
        float dy = sinf(ht * 0.09f) * 0.45f;
        MdGame *mut = (MdGame *)game;
        mut->camera.position.x += dx;
        mut->camera.position.y += dy;
        mut->camera.position.z += dz;
        mut->camera.target.x += dx * 0.25f;
        mut->camera.target.z += dz * 0.20f;
    }

    BeginDrawing();
    if (hub) {
        ClearBackground(kHubClear);
    } else if (garage_scene) {
        ClearBackground((Color){18, 17, 16, 255});
    } else if (game->fight.rr_prime_equal) {
        /* RF5 briefing-chamber void — cooler fluorescent wash, less abyss. */
        ClearBackground((Color){32, 34, 36, 255});
    } else {
        ClearBackground(kClear);
    }

    BeginMode3D(game->camera);
    if (hub) {
        float ht = (float)GetTime();
        md_render_draw_bay7_hangar(ht);
    } else if (!garage_scene) {
        md_render_arena(&game->fight);
    }

    /* Hub showcase: idle twins facing across the bay with gentle breath. */
    MdFighter hub_twins[MD_MAX_FIGHTERS];
    const MdFighter *draw_src = game->fight.fighters;
    if (hub) {
        float ht = (float)GetTime();
        float breath_l = sinf(ht * 1.55f) * 0.07f;
        float breath_r = sinf(ht * 1.55f + 0.9f) * 0.07f;
        hub_twins[MD_FIGHTER_PLAYER] = game->fight.fighters[MD_FIGHTER_PLAYER];
        hub_twins[MD_FIGHTER_RIVAL] = game->fight.fighters[MD_FIGHTER_RIVAL];
        /* Uninitialized hub fighters (radius 0) collapse to invisible — force Frame scale. */
        if (hub_twins[MD_FIGHTER_PLAYER].radius < 0.2f) {
            hub_twins[MD_FIGHTER_PLAYER].radius = 0.60f;
        }
        if (hub_twins[MD_FIGHTER_RIVAL].radius < 0.2f) {
            hub_twins[MD_FIGHTER_RIVAL].radius = 0.60f;
        }
        hub_twins[MD_FIGHTER_PLAYER].position = (Vector3){-4.6f, breath_l, 0.35f};
        hub_twins[MD_FIGHTER_RIVAL].position = (Vector3){4.6f, breath_r, -0.35f};
        /* Twin regard: nudge facing toward each other once earned. */
        float yaw_nudge = game->profile.remembers_twin_regard ? 0.42f : 0.12f;
        hub_twins[MD_FIGHTER_PLAYER].facing_yaw = yaw_nudge;
        hub_twins[MD_FIGHTER_RIVAL].facing_yaw = PI - yaw_nudge;
        hub_twins[MD_FIGHTER_PLAYER].velocity = (Vector3){0.0f, 0.0f, 0.0f};
        hub_twins[MD_FIGHTER_RIVAL].velocity = (Vector3){0.0f, 0.0f, 0.0f};
        hub_twins[MD_FIGHTER_PLAYER].hit_stun = 0.0f;
        hub_twins[MD_FIGHTER_RIVAL].hit_stun = 0.0f;
        hub_twins[MD_FIGHTER_PLAYER].blocking = false;
        hub_twins[MD_FIGHTER_RIVAL].blocking = false;
        hub_twins[MD_FIGHTER_PLAYER].dash_timer = 0.0f;
        hub_twins[MD_FIGHTER_RIVAL].dash_timer = 0.0f;
        hub_twins[MD_FIGHTER_PLAYER].attack.phase = MD_PHASE_NONE;
        hub_twins[MD_FIGHTER_RIVAL].attack.phase = MD_PHASE_NONE;
        hub_twins[MD_FIGHTER_PLAYER].ember_team = true;
        hub_twins[MD_FIGHTER_RIVAL].ember_team = false;
        draw_src = hub_twins;

        /* Locked lab door scratches (door slab drawn in hangar shell). */
        {
            Color scratch = Fade((Color){110, 118, 120, 255}, 0.75f);
            DrawLine3D((Vector3){1.15f, 1.85f, -9.7f}, (Vector3){1.55f, 2.15f, -9.7f}, scratch);
            DrawLine3D((Vector3){1.20f, 2.10f, -9.7f}, (Vector3){1.50f, 1.80f, -9.7f}, scratch);
            DrawLine3D((Vector3){1.10f, 1.95f, -9.7f}, (Vector3){1.58f, 2.00f, -9.7f}, scratch);
        }

        /* Shatter scar: darker veil + cracked floor hint behind the twins. */
        if (game->profile.shatter_scar) {
            DrawCircle3D((Vector3){0.0f, 0.10f, 0.0f}, 7.2f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade((Color){18, 16, 14, 255}, 0.35f));
            Color crack = Fade((Color){70, 62, 48, 255}, 0.80f);
            Color crack_deep = Fade((Color){40, 34, 28, 255}, 0.90f);
            DrawLine3D((Vector3){-3.2f, 0.12f, 1.4f}, (Vector3){0.6f, 0.12f, -2.1f}, crack);
            DrawLine3D((Vector3){-1.1f, 0.12f, 2.4f}, (Vector3){2.8f, 0.12f, -0.4f}, crack_deep);
            DrawLine3D((Vector3){0.2f, 0.12f, 1.8f}, (Vector3){1.6f, 0.12f, -1.6f}, crack);
        }

        /* Facets owned: Corps stencil under the twins. */
        if (md_facet_any_owned(&game->facets)) {
            float gbreath = 0.45f + 0.55f * (0.5f + 0.5f * sinf(ht * 1.35f));
            Color merc = Fade(MD_COL_COLD_HI, 0.35f + 0.15f * gbreath);
            Color merc_soft = Fade(MD_COL_OLIVE, 0.28f + 0.12f * gbreath);
            DrawCircle3D((Vector3){0.0f, 0.11f, 0.0f}, 1.15f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         merc_soft);
            DrawCircle3D((Vector3){0.0f, 0.12f, 0.0f}, 0.55f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         merc);
            DrawLine3D((Vector3){0.0f, 0.13f, -0.85f}, (Vector3){0.55f, 0.13f, 0.0f}, merc);
            DrawLine3D((Vector3){0.55f, 0.13f, 0.0f}, (Vector3){0.0f, 0.13f, 0.85f}, merc);
            DrawLine3D((Vector3){0.0f, 0.13f, 0.85f}, (Vector3){-0.55f, 0.13f, 0.0f}, merc);
            DrawLine3D((Vector3){-0.55f, 0.13f, 0.0f}, (Vector3){0.0f, 0.13f, -0.85f}, merc);
        }

        /* Cold-copy ghost Frames on the dogtag wall (right bay). */
        {
            int gn = md_riftrun_ghost_count();
            int show = gn < 4 ? gn : 4;
            for (int gi = 0; gi < show; ++gi) {
                const MdRiftGhost *ghost = md_riftrun_ghost_at(gi);
                if (ghost == NULL) {
                    continue;
                }
                float gx = 11.8f;
                float gz = -2.4f + (float)gi * 1.55f;
                float breath = 0.08f * sinf(ht * 1.1f + (float)gi);
                MdMechLoadout glo;
                MdDerivedStats gstats;
                if (ghost->mech_canonical) {
                    glo = ghost->mech_loadout;
                } else {
                    md_loadout_from_legacy(ghost->frame, ghost->hardpoint_l, ghost->hardpoint_r,
                                           ghost->active_hardpoint, ghost->systems_mask, &glo);
                }
                md_loadout_derive_stats(&glo, &gstats);
                MdMechDrawPose gpose;
                memset(&gpose, 0, sizeof(gpose));
                gpose.position = (Vector3){gx, breath, gz};
                gpose.facing_yaw = -PI * 0.5f;
                gpose.radius = 0.38f;
                gpose.ember_team = false;
                gpose.en_current = gstats.en_capacity;
                gpose.en_max = gstats.en_capacity > 1.0f ? gstats.en_capacity : 100.0f;
                MdMechDrawOpts gopts;
                md_mech_draw_opts_default(&gopts);
                gopts.anim_time = ht;
                gopts.cold_copy = 0.65f;
                md_mech_render_draw(&glo, &gstats, &gpose, &gopts);
            }
        }
    }

    float reform_pulse = 0.0f;
    if (!hub && !garage_scene && game->fight.present.phase == MD_PRESENT_REFORM) {
        float life = game->fight.present.timer;
        float dur = 1.0f;
        float t01 = (dur > 0.05f) ? (1.0f - life / dur) : 1.0f;
        if (t01 < 0.0f) {
            t01 = 0.0f;
        }
        if (t01 > 1.0f) {
            t01 = 1.0f;
        }
        reform_pulse = 0.35f + 0.65f * (0.5f + 0.5f * sinf((float)GetTime() * 9.0f));
        reform_pulse *= (0.55f + 0.45f * t01);
    }
    if (!garage_scene) {
    for (int i = 0; i < MD_MAX_FIGHTERS; i++) {
        int stage = 0;
        float pulse = 0.0f;
        float cold = 0.0f;
        if (draw_src[i].ember_team) {
            stage = game->fight.player_legend;
            /* RF6 Bay 7: hot-trace player plating (no polymer). */
        } else {
            stage = game->fight.rival_awakening;
            pulse = reform_pulse;
            if (hub) {
                /* RF6: cold-copy twin on the bay wall / idle showcase. */
                cold = 0.55f;
            } else if (game->fight.rift_run_active || game->riftrun.active) {
                cold = game->fight.rr_copy_fidelity;
                if (cold < 0.05f && !game->fight.ghost_rematch) {
                    cold = 0.25f; /* Descent default polymer floor */
                }
                /* Act III silhouette convergence — plating stage rhymes player. */
                if (cold >= 0.75f) {
                    int pl = game->fight.player_legend;
                    float blend = (cold - 0.75f) / 0.25f;
                    if (blend > 1.0f) {
                        blend = 1.0f;
                    }
                    stage = (int)((float)stage * (1.0f - blend) + (float)pl * blend + 0.5f);
                    if (stage > 3) {
                        stage = 3;
                    }
                }
            }
        }
        float hs_open = 0.0f;
        bool hs_active = false;
        if (!hub && i == MD_FIGHTER_PLAYER && game->fight.hard_swap_enabled &&
            game->fight.hard_swap_open > 0.0f) {
            float open_max = game->fight.hard_swap_open_max > 0.05f ? game->fight.hard_swap_open_max
                                                                    : MD_HARD_SWAP_OPEN_DUR;
            hs_open = game->fight.hard_swap_open / open_max;
            hs_active = game->fight.hard_swap_pending;
        } else if (!hub && i == MD_FIGHTER_RIVAL && game->fight.hard_swap_enabled &&
                   game->fight.rival_hard_swap_open > 0.0f) {
            hs_open = game->fight.rival_hard_swap_open / MD_HARD_SWAP_OPEN_DUR;
            hs_active = game->fight.rival_hard_swap_pending;
        }
        md_mech_render_fighter_ex(&draw_src[i], stage, pulse, game->fight.reduce_flash, cold,
                                    hs_open, hs_active);
    }
    }
    if (!hub && !garage_scene) {
        MdWeaponId pw = game->fight.selected_weapon;
        if ((int)draw_src[MD_FIGHTER_PLAYER].weapon >= 0 &&
            (int)draw_src[MD_FIGHTER_PLAYER].weapon < MD_WEAPON_COUNT) {
            pw = draw_src[MD_FIGHTER_PLAYER].weapon;
        }
        int mastery = md_mastery_tier(pw, &game->profile);
        md_vfx_draw(&game->fight, mastery);
        md_vfx_draw_mastery_idle(&draw_src[MD_FIGHTER_PLAYER], mastery);
    }
    EndMode3D();

    if (hub) {
        /* No fight vignette on Bay 7 — it was painting the hangar into a black void. */
        md_menu_draw(game);
    } else if (game->scene == MD_SCENE_WEAPON_SELECT) {
        md_weapon_select_draw(game);
    } else if (game->scene == MD_SCENE_GARAGE) {
        md_garage_draw(game);
    } else if (game->scene == MD_SCENE_ARENA_SELECT) {
        md_arena_select_draw(game);
    } else if (game->scene == MD_SCENE_CONTROLS) {
        md_controls_draw(game);
    } else if (game->scene == MD_SCENE_SETTINGS) {
        md_settings_ui_draw(game);
    } else if (game->scene == MD_SCENE_STATS) {
        md_stats_draw(game);
    } else if (game->scene == MD_SCENE_TRIALS) {
        md_trials_ui_draw(game);
    } else if (game->scene == MD_SCENE_RIFT_RUN) {
        md_riftrun_ui_draw(game);
    } else if (game->scene == MD_SCENE_RIFT_DRAFT) {
        md_riftrun_draft_draw(game);
    } else if (game->scene == MD_SCENE_CREDITS) {
        md_credits_draw(game);
    } else if (game->scene == MD_SCENE_PAUSE) {
        md_arena_draw_overlay();
        md_render_hud(game);
        md_pause_draw(game);
    } else {
        md_arena_draw_overlay();
        md_render_hud(game);
        md_render_present_overlays(&game->fight);
    }
    EndDrawing();
}
