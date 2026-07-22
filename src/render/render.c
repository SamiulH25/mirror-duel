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
    static const char *names[MD_WEAPON_COUNT] = {
        "Ember Blades",
        "Rift Glaive",
        "Cinder Bow",
        "Mercury Shield",
    };
    if ((int)id < 0 || (int)id >= MD_WEAPON_COUNT) {
        return names[0];
    }
    return names[id];
}

/* Camera: angled top-down, perspective, locked on arena origin. */
#define MD_CAM_POS_X 0.0f
#define MD_CAM_POS_Y 26.0f
#define MD_CAM_POS_Z 20.0f
#define MD_CAM_FOVY 42.0f

static const Color kClear = {12, 11, 9, 255}; /* dusty bay black, not rift void */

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

/* Crude weapon silhouettes — readable at arena camera distance. */
static void md_render_draw_weapon(const MdFighter *f, float cx, float cz, float mid_y,
                                  float hand_y, float radius, float fx, float fz, float sx,
                                  float sz, Color rim, Color accent)
{
    Vector3 grip = {cx + fx * radius * 0.95f, hand_y, cz + fz * radius * 0.95f};

    switch (f->weapon) {
    case MD_WEAPON_EMBER_BLADES: {
        /* Dual short blades offset left/right of facing. */
        for (int side = -1; side <= 1; side += 2) {
            float ox = sx * (float)side * radius * 0.75f;
            float oz = sz * (float)side * radius * 0.75f;
            Vector3 hilt = {grip.x + ox, mid_y + radius * 0.05f, grip.z + oz};
            Vector3 tip = {hilt.x + fx * radius * 2.0f, hilt.y + radius * 0.15f,
                           hilt.z + fz * radius * 2.0f};
            DrawCylinderEx(hilt, tip, radius * 0.12f, 0.02f, 6, rim);
            DrawLine3D(hilt, tip, accent);
            DrawCube(hilt, radius * 0.22f, radius * 0.22f, radius * 0.22f, accent);
        }
        break;
    }
    case MD_WEAPON_RIFT_GLAIVE: {
        /* Long pole with a flat tip blade. */
        Vector3 butt = {cx - fx * radius * 0.9f, mid_y - radius * 0.2f, cz - fz * radius * 0.9f};
        Vector3 tip = {cx + fx * radius * 3.6f, mid_y + radius * 0.25f, cz + fz * radius * 3.6f};
        DrawCylinderEx(butt, tip, radius * 0.10f, radius * 0.07f, 6, rim);
        Vector3 blade_a = {tip.x - fx * radius * 0.35f + sx * radius * 0.45f, tip.y,
                           tip.z - fz * radius * 0.35f + sz * radius * 0.45f};
        Vector3 blade_b = {tip.x - fx * radius * 0.35f - sx * radius * 0.45f, tip.y,
                           tip.z - fz * radius * 0.35f - sz * radius * 0.45f};
        DrawCylinderEx(blade_a, tip, radius * 0.06f, 0.01f, 5, accent);
        DrawCylinderEx(blade_b, tip, radius * 0.06f, 0.01f, 5, accent);
        DrawCube(tip, radius * 0.22f, radius * 0.18f, radius * 0.28f, accent);
        break;
    }
    case MD_WEAPON_CINDER_BOW: {
        /* Recurve bow arc in front of the body. */
        Vector3 bow = {cx + fx * radius * 1.15f, mid_y, cz + fz * radius * 1.15f};
        Vector3 top = {bow.x + sx * radius * 0.15f, mid_y + radius * 1.35f,
                       bow.z + sz * radius * 0.15f};
        Vector3 bot = {bow.x - sx * radius * 0.15f, mid_y - radius * 1.15f,
                       bow.z - sz * radius * 0.15f};
        Vector3 mid_limb = {bow.x + fx * radius * 0.55f, mid_y, bow.z + fz * radius * 0.55f};
        DrawCylinderEx(bot, mid_limb, radius * 0.07f, radius * 0.09f, 5, rim);
        DrawCylinderEx(mid_limb, top, radius * 0.09f, radius * 0.07f, 5, rim);
        DrawLine3D(top, bot, Fade(accent, 0.85f)); /* string */
        DrawCube(mid_limb, radius * 0.18f, radius * 0.18f, radius * 0.18f, accent);
        break;
    }
    case MD_WEAPON_MERCURY_SHIELD: {
        /* Boxy riot plate + short stabbing tip (not energy disc). */
        Vector3 disc = {cx + fx * radius * 1.35f, mid_y + radius * 0.1f, cz + fz * radius * 1.35f};
        DrawCube(disc, radius * 0.22f, radius * 1.35f, radius * 1.15f, Fade(MD_COL_STEEL, 0.75f));
        DrawCubeWires(disc, radius * 0.22f, radius * 1.35f, radius * 1.15f, Fade(accent, 0.90f));
        DrawCube((Vector3){disc.x + fx * radius * 0.08f, disc.y, disc.z + fz * radius * 0.08f},
                 radius * 0.10f, radius * 0.95f, radius * 0.80f, Fade(rim, 0.55f));
        Vector3 tip = {disc.x + fx * radius * 1.1f, disc.y, disc.z + fz * radius * 1.1f};
        DrawCylinderEx(disc, tip, radius * 0.10f, 0.02f, 5, accent);
        break;
    }
    default: {
        Vector3 nose = {cx + fx * radius * 0.9f, mid_y, cz + fz * radius * 0.9f};
        Vector3 tip = {cx + fx * (radius * 2.4f), mid_y, cz + fz * (radius * 2.4f)};
        DrawCylinderEx(nose, tip, radius * 0.18f, 0.02f, 6, rim);
        DrawLine3D(nose, tip, accent);
        break;
    }
    }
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
    if (f == NULL) {
        return;
    }

    float radius = (f->radius > 0.05f) ? f->radius : 0.55f;
    float height = radius * 3.2f;
    float cx = f->position.x;
    float cz = f->position.z;
    float base_y = f->position.y;

    int stage = awakening_stage;
    if (stage < 0) {
        stage = 0;
    }
    if (stage > 3) {
        stage = 3;
    }
    if (plating_pulse < 0.0f) {
        plating_pulse = 0.0f;
    }
    if (plating_pulse > 1.0f) {
        plating_pulse = 1.0f;
    }
    if (cold_copy < 0.0f) {
        cold_copy = 0.0f;
    }
    if (cold_copy > 1.0f) {
        cold_copy = 1.0f;
    }

    /* Team materials: hot-trace (dirty amber) vs cold-copy (gray-green steel). */
    Color body;
    Color rim;
    Color accent;
    if (f->ember_team) {
        body = (Color){(unsigned char)(48 + stage * 6), (unsigned char)(40 + stage * 4),
                       (unsigned char)(28 + stage * 2), 255};
        rim = MD_COL_HOT;
        accent = MD_COL_HOT_HI;
        if (plating_pulse > 0.01f) {
            rim = (Color){(unsigned char)((float)rim.r + (40.0f) * plating_pulse),
                          (unsigned char)((float)rim.g + (30.0f) * plating_pulse),
                          (unsigned char)((float)rim.b + (10.0f) * plating_pulse), 255};
        }
    } else {
        body = (Color){(unsigned char)(36 + stage * 4), (unsigned char)(42 + stage * 5),
                       (unsigned char)(40 + stage * 4), 255};
        rim = MD_COL_COLD;
        accent = MD_COL_COLD_HI;
        if (cold_copy > 0.02f) {
            Color poly_body = MD_COL_STEEL;
            Color poly_rim = MD_COL_COLD_HI;
            float cc = cold_copy;
            body = (Color){(unsigned char)((float)body.r * (1.0f - cc * 0.55f) + (float)poly_body.r * cc * 0.55f),
                           (unsigned char)((float)body.g * (1.0f - cc * 0.55f) + (float)poly_body.g * cc * 0.55f),
                           (unsigned char)((float)body.b * (1.0f - cc * 0.55f) + (float)poly_body.b * cc * 0.55f),
                           255};
            rim = (Color){(unsigned char)((float)rim.r * (1.0f - cc) + (float)poly_rim.r * cc),
                          (unsigned char)((float)rim.g * (1.0f - cc) + (float)poly_rim.g * cc),
                          (unsigned char)((float)rim.b * (1.0f - cc) + (float)poly_rim.b * cc), 255};
            float pulse_floor = 0.12f + cc * 0.20f;
            plating_pulse = plating_pulse > pulse_floor ? plating_pulse : pulse_floor;

            if (cc > 0.55f) {
                float drift = (cc - 0.55f) / 0.45f;
                if (drift > 1.0f) {
                    drift = 1.0f;
                }
                Color ember_rim = MD_COL_HOT;
                rim = (Color){(unsigned char)((float)rim.r * (1.0f - drift * 0.35f) +
                                              (float)ember_rim.r * drift * 0.35f),
                              (unsigned char)((float)rim.g * (1.0f - drift * 0.35f) +
                                              (float)ember_rim.g * drift * 0.35f),
                              (unsigned char)((float)rim.b * (1.0f - drift * 0.35f) +
                                              (float)ember_rim.b * drift * 0.35f),
                              255};
            }
        }
    }

    /* Hit-stun: brief red flash / flicker on the body. */
    if (f->hit_stun > 0.0f) {
        float flicker = 0.55f + 0.45f * fabsf(sinf((float)GetTime() * 48.0f));
        if (reduce_flash) {
            flicker *= 0.35f;
        }
        Color hurt = (Color){180, 40, 35, 255};
        body = (Color){(unsigned char)((float)body.r * (1.0f - flicker) + (float)hurt.r * flicker),
                       (unsigned char)((float)body.g * (1.0f - flicker) + (float)hurt.g * flicker),
                       (unsigned char)((float)body.b * (1.0f - flicker) + (float)hurt.b * flicker),
                       255};
        rim = reduce_flash ? (Color){220, 110, 95, 255} : (Color){255, 90, 80, 255};
    }

    /* ACTIVE attack: brighter rim. */
    if (f->attack.phase == MD_PHASE_ACTIVE) {
        rim = (Color){(unsigned char)((rim.r + 255) / 2), (unsigned char)((rim.g + 255) / 2),
                      (unsigned char)((rim.b + 220) / 2), 255};
        accent = reduce_flash ? (Color){240, 230, 210, 255} : WHITE;
    }

    /* Facing / weapon axes: yaw 0 faces +X. */
    float fx = cosf(f->facing_yaw);
    float fz = sinf(f->facing_yaw);
    float sx = -fz; /* left */
    float sz = fx;
    float mid_y = base_y + height * 0.45f;
    float hand_y = base_y + height * 0.52f;

    /* Dash afterimage — boxy chassis ghosts (dust trail, not neon capsules). */
    if (f->dash_timer > 0.0f) {
        float spd = sqrtf(f->velocity.x * f->velocity.x + f->velocity.z * f->velocity.z);
        if (spd > 0.5f) {
            float inv = 1.0f / spd;
            float bx = -f->velocity.x * inv;
            float bz = -f->velocity.z * inv;
            Color trail = f->ember_team ? MD_COL_HOT : MD_COL_COLD;
            for (int g = 1; g <= 3; g++) {
                float back = (float)g * 0.50f;
                float fade = (1.0f - (float)g * 0.28f) * 0.35f;
                Vector3 gp = {cx + bx * back, base_y + height * 0.45f, cz + bz * back};
                DrawCube(gp, radius * 0.9f, height * 0.55f, radius * 0.7f, Fade(trail, fade));
            }
        }
    }

    /* Primary silhouette: boxy Frame chassis (not capsule + glowing orb). */
    {
        Color plate = body;
        Color edge = Fade(rim, 0.85f);
        float torso_h = height * 0.55f;
        float torso_y = base_y + height * 0.42f;
        /* Legs / lower block */
        DrawCube((Vector3){cx + sx * radius * 0.28f, base_y + height * 0.18f,
                           cz + sz * radius * 0.28f},
                 radius * 0.42f, height * 0.36f, radius * 0.42f, Fade(body, 0.95f));
        DrawCube((Vector3){cx - sx * radius * 0.28f, base_y + height * 0.18f,
                           cz - sz * radius * 0.28f},
                 radius * 0.42f, height * 0.36f, radius * 0.42f, Fade(body, 0.95f));
        /* Hip skirt */
        DrawCube((Vector3){cx, base_y + height * 0.28f, cz}, radius * 1.25f, radius * 0.36f,
                 radius * 0.85f, plate);
        DrawCubeWires((Vector3){cx, base_y + height * 0.28f, cz}, radius * 1.25f, radius * 0.36f,
                      radius * 0.85f, edge);
        /* Torso block */
        DrawCube((Vector3){cx, torso_y, cz}, radius * 1.05f, torso_h, radius * 0.85f, plate);
        DrawCubeWires((Vector3){cx, torso_y, cz}, radius * 1.05f, torso_h, radius * 0.85f, edge);
        /* Chest slab */
        DrawCube((Vector3){cx + fx * radius * 0.42f, base_y + height * 0.48f,
                           cz + fz * radius * 0.42f},
                 radius * 0.95f, radius * 1.05f, radius * 0.32f, Fade(body, 0.90f));
        DrawCubeWires((Vector3){cx + fx * radius * 0.42f, base_y + height * 0.48f,
                                cz + fz * radius * 0.42f},
                      radius * 0.95f, radius * 1.05f, radius * 0.32f, Fade(rim, 0.60f));
        /* Cockpit block (box, not orb) */
        DrawCube((Vector3){cx + fx * radius * 0.15f, base_y + height * 0.78f,
                           cz + fz * radius * 0.15f},
                 radius * 0.72f, radius * 0.55f, radius * 0.62f, Fade(accent, 0.55f));
        DrawCubeWires((Vector3){cx + fx * radius * 0.15f, base_y + height * 0.78f,
                                cz + fz * radius * 0.15f},
                      radius * 0.72f, radius * 0.55f, radius * 0.62f, edge);
        /* Pauldrons */
        float sy = base_y + height * 0.62f;
        DrawCube((Vector3){cx + sx * radius * 1.05f, sy, cz + sz * radius * 1.05f},
                 radius * 0.78f, radius * 0.42f, radius * 0.62f, plate);
        DrawCubeWires((Vector3){cx + sx * radius * 1.05f, sy, cz + sz * radius * 1.05f},
                      radius * 0.78f, radius * 0.42f, radius * 0.62f, edge);
        DrawCube((Vector3){cx - sx * radius * 1.05f, sy, cz - sz * radius * 1.05f},
                 radius * 0.78f, radius * 0.42f, radius * 0.62f, plate);
        DrawCubeWires((Vector3){cx - sx * radius * 1.05f, sy, cz - sz * radius * 1.05f},
                      radius * 0.78f, radius * 0.42f, radius * 0.62f, edge);
        /* Hardpoint rail stubs */
        float hy = base_y + height * 0.52f;
        DrawCube((Vector3){cx + sx * radius * 1.45f, hy, cz + sz * radius * 1.45f},
                 radius * 0.55f, radius * 0.22f, radius * 0.22f, Fade(rim, 0.75f));
        DrawCube((Vector3){cx - sx * radius * 1.45f, hy, cz - sz * radius * 1.45f},
                 radius * 0.55f, radius * 0.22f, radius * 0.22f, Fade(rim, 0.75f));
        /* Exhaust vent (hot-trace only) — recessed cube, not glow orb */
        if (f->ember_team) {
            DrawCube((Vector3){cx + fx * radius * 0.55f, base_y + height * 0.38f,
                               cz + fz * radius * 0.55f},
                     radius * 0.28f, radius * 0.18f, radius * 0.22f,
                     Fade(accent, 0.50f + plating_pulse * 0.25f));
        }
        /* Armor stages: extra plates / vents — no aura spheres */
        if (stage >= 1) {
            DrawCube((Vector3){cx - fx * radius * 0.35f, base_y + height * 0.55f,
                               cz - fz * radius * 0.35f},
                     radius * 0.55f, radius * 0.70f, radius * 0.22f, Fade(body, 0.88f));
        }
        if (stage >= 2) {
            DrawCube((Vector3){cx, base_y + height * 0.92f, cz}, radius * 0.45f, radius * 0.22f,
                     radius * 0.45f, Fade(rim, 0.55f));
        }
        if (stage >= 3) {
            DrawCubeWires((Vector3){cx, torso_y, cz}, radius * 1.25f, torso_h * 1.08f,
                          radius * 1.05f, Fade(accent, 0.45f));
        }
    }

    md_render_draw_weapon(f, cx, cz, mid_y, hand_y, radius, fx, fz, sx, sz, rim, accent);

    /* Soft contact shadow on the deck */
    DrawCircle3D((Vector3){cx, 0.04f, cz}, radius * 1.15f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(BLACK, 0.45f));

    /* Blocking: steel plate disc (not cyan energy). */
    if (f->blocking) {
        Vector3 disc = {cx + fx * (radius * 1.55f), mid_y + radius * 0.15f, cz + fz * (radius * 1.55f)};
        float boost = (f->weapon == MD_WEAPON_MERCURY_SHIELD) ? 1.15f : 1.0f;
        DrawCube(disc, radius * 0.15f * boost, radius * 1.1f * boost, radius * 1.1f * boost,
                 Fade(MD_COL_STEEL, 0.55f));
        DrawCubeWires(disc, radius * 0.15f * boost, radius * 1.1f * boost, radius * 1.1f * boost,
                      Fade(MD_COL_RIM, 0.80f));
    }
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

    DrawText("MIRROR DUEL", 24, 16, 22, (Color){230, 222, 210, 245});

    /* Round pips — first to fight->rounds_to_win. */
    int rounds = fight->rounds_to_win > 0 ? fight->rounds_to_win : MD_ROUNDS_TO_WIN_DEFAULT;
    char first_to[32];
    snprintf(first_to, sizeof(first_to), "FIRST TO %d", rounds);
    DrawText(first_to, 24, 44, 15, (Color){185, 172, 158, 230});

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
            DrawText(node, sw - 24 - nw, 64, 13, (Color){255, 150, 80, 200});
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

    md_render_draw_pips(24, 74, fight->player_wins, rounds, ember_on, ember_off);
    md_render_draw_pips(sw - 24 - (rounds - 1) * 20, 74, fight->rival_wins, rounds, merc_on,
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
        Color tc = (secs <= 5) ? (Color){255, 160, 70, 250} : (Color){210, 200, 185, 230};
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
                             Fade((Color){255, 160, 70, 255}, 0.45f + 0.40f * fp));
        DrawText(badge, chip_x + 14, chip_y + 4, 18,
                 Fade((Color){255, 185, 95, 255}, 0.85f + 0.15f * fp));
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
    int y = 96;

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
    MdWeaponId weapon_id = fight->selected_weapon;
    if ((int)a->weapon >= 0 && (int)a->weapon < MD_WEAPON_COUNT) {
        weapon_id = a->weapon;
    }
    const char *weapon_name = md_hud_weapon_name(weapon_id);
    int weapon_x = left_x;
    if (md_mastery_has_apex_nick(&game->profile, weapon_id)) {
        float np = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));
        md_render_draw_mercury_glyph_2d(left_x + 8, y + 44, 0.85f, 0.40f + 0.25f * np);
        weapon_x = left_x + 22;
    }
    DrawText(weapon_name, weapon_x, y + 34, 20, (Color){255, 175, 95, 245});
    {
        const char *mastery = md_mastery_title(weapon_id, &game->profile);
        DrawText(mastery, left_x, y + 56, 14, (Color){200, 160, 110, 210});
    }
    if (fight->hard_swap_enabled && (fight->rift_run_active || fight->ghost_rematch)) {
        /* RF2: laminated-spec loadout card — Corps stencil, not freeform HUD chrome. */
        const char *lname = md_hud_weapon_name(fight->hardpoint[0]);
        const char *rname = md_hud_weapon_name(fight->hardpoint[1]);
        const int card_x = left_x - 4;
        const int card_y = y + 70;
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
        Color l_col = fight->active_hardpoint == 0 ? (Color){255, 190, 90, 245}
                                                   : (Color){140, 150, 130, 200};
        Color r_col = fight->active_hardpoint == 1 ? (Color){255, 190, 90, 245}
                                                   : (Color){140, 150, 130, 200};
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
            DrawRectangle(card_x, strip_y, (int)((float)strip_w * frac), 14,
                          (Color){255, 140, 55, 240});
            DrawRectangleLinesEx(
                (Rectangle){(float)card_x, (float)strip_y, (float)strip_w, 14.0f}, 1.0f,
                (Color){255, 170, 80, 220});
            DrawText("FRAME OPEN  ·  Q/Y CANCEL", card_x + 6, strip_y + 1, 11,
                     (Color){255, 230, 190, 245});
        } else if (fight->hard_swap_cd > 0.0f) {
            float cd_frac = fight->hard_swap_cd / MD_HARD_SWAP_CD;
            if (cd_frac > 1.0f) {
                cd_frac = 1.0f;
            }
            DrawRectangle(card_x, strip_y, strip_w, 14, (Color){18, 24, 28, 230});
            DrawRectangle(card_x, strip_y, (int)((float)strip_w * (1.0f - cd_frac)), 14,
                          (Color){70, 120, 130, 200});
            DrawText("HARD-SWAP  ·  COOLING", card_x + 6, strip_y + 1, 11,
                     (Color){150, 200, 210, 220});
        } else {
            DrawRectangle(card_x, strip_y, strip_w, 14, (Color){18, 22, 18, 220});
            DrawText("HARD-SWAP  ·  Q / Y  READY", card_x + 6, strip_y + 1, 11,
                     (Color){170, 190, 150, 210});
        }
    }

    if (fight->asymmetric_weapons) {
        MdWeaponId rival_weapon_id = fight->rival_weapon;
        if ((int)b->weapon >= 0 && (int)b->weapon < MD_WEAPON_COUNT) {
            rival_weapon_id = b->weapon;
        }
        const char *rival_weapon_name = md_hud_weapon_name(rival_weapon_id);
        int rww = MeasureText(rival_weapon_name, 20);
        DrawText(rival_weapon_name, right_x + bar_w - rww, y + 34, 20,
                 (Color){110, 220, 235, 245});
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
    int meter_y = y + 76;
    if (fight->hard_swap_enabled && (fight->rift_run_active || fight->ghost_rematch)) {
        meter_y = y + 146;
    }
    DrawText("FINISHER", left_x, meter_y, 15, (Color){200, 190, 175, 220});
    DrawRectangle(left_x - 1, meter_y + 19, meter_w + 2, meter_h + 2, (Color){28, 22, 18, 220});
    DrawRectangle(left_x, meter_y + 20, meter_w, meter_h, (Color){32, 28, 26, 230});
    Color meter_fill = (meter_pct >= 1.0f) ? (Color){255, 200, 90, 245} : (Color){255, 125, 50, 235};
    if (meter_pct >= 1.0f) {
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 7.0f));
        meter_fill = (Color){255, (unsigned char)(185.0f + 55.0f * pulse),
                             (unsigned char)(75.0f + 55.0f * pulse), 255};
        DrawRectangle(left_x - 5, meter_y + 15, meter_w + 10, meter_h + 10,
                      Fade((Color){255, 190, 80, 255}, 0.22f * pulse));
        DrawRectangleLinesEx(
            (Rectangle){(float)(left_x - 3), (float)(meter_y + 17), (float)(meter_w + 6),
                        (float)(meter_h + 6)},
            1.5f, Fade((Color){255, 210, 120, 255}, 0.55f + 0.40f * pulse));
        const char *ready = "READY";
        int rsz = 18;
        int rw = MeasureText(ready, rsz);
        int rx = left_x + meter_w - rw;
        DrawRectangle(rx - 8, meter_y - 2, rw + 16, rsz + 4,
                      Fade((Color){40, 24, 12, 255}, 0.70f + 0.20f * pulse));
        DrawText(ready, rx, meter_y, rsz,
                 Fade((Color){255, 220, 130, 255}, 0.75f + 0.25f * pulse));
    }
    DrawRectangle(left_x, meter_y + 20, (int)(meter_w * meter_pct), meter_h, meter_fill);
    if (meter_pct > 0.02f) {
        DrawRectangle(left_x, meter_y + 20, (int)(meter_w * meter_pct), 3,
                      Fade((Color){255, 220, 160, 255}, meter_pct >= 1.0f ? 0.65f : 0.40f));
    }
    DrawRectangleLines(left_x, meter_y + 20, meter_w, meter_h,
                       (meter_pct >= 1.0f) ? (Color){255, 205, 115, 245}
                                           : (Color){95, 70, 48, 220});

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
            eyebrow_c = Fade((Color){255, 175, 90, 255}, 0.85f + 0.15f * pulse);
        } else if (rival_won) {
            eyebrow = rift_mode ? "FRAME DOWN" : "DEFEAT";
            eyebrow_c = Fade((Color){110, 200, 220, 255}, 0.85f + 0.15f * pulse);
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
            wc = (Color){255, 150, 60, 255};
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
        DrawText(rn, arms_x + pn_w + vs_w, arms_y, asz, (Color){100, 220, 235, 250});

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
                c = Fade((Color){255, 190, 95, 255}, 0.88f + 0.12f * pulse);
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
                banner = (Color){120, 210, 235, 250};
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
                DrawText(tip, tx, ty, tfs, (Color){255, 190, 100, 245});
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
            c = (Color){255, 200, 120, 250};
        } else if (fight->ring_out_fighter >= 0 || phase == MD_PRESENT_RINGOUT) {
            msg = fight->rift_run_active ? "RANGE OUT" : "RING OUT";
            c = (Color){120, 210, 235, 250};
        } else if (fight->round_time_limit > 0.01f && fight->round_time_left <= 0.01f &&
                   fight->ko_fighter < 0 && fight->ring_out_fighter < 0) {
            msg = "TIME";
            c = (Color){255, 190, 100, 250};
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
    if (!hub && game->fight.rr_prime_equal) {
        /* RF5 briefing-chamber void — cooler fluorescent wash, less abyss. */
        ClearBackground((Color){14, 15, 18, 255});
    } else {
        ClearBackground(kClear);
    }

    BeginMode3D(game->camera);
    /* Hub: ghost last pit behind the twins (swap arena_id for draw only). */
    int saved_arena_id = -1;
    if (hub) {
        MdGame *mut = (MdGame *)game;
        saved_arena_id = mut->fight.arena_id;
        mut->fight.arena_id = (int)md_arena_clamp_id(game->last_arena_id);
    }
    md_render_arena(&game->fight);
    if (hub && saved_arena_id >= 0) {
        ((MdGame *)game)->fight.arena_id = saved_arena_id;
    }

    /* Hub showcase: idle twins facing across the rift with gentle breath. */
    MdFighter hub_twins[MD_MAX_FIGHTERS];
    const MdFighter *draw_src = game->fight.fighters;
    if (hub) {
        float ht = (float)GetTime();
        float breath_l = sinf(ht * 1.55f) * 0.07f;
        float breath_r = sinf(ht * 1.55f + 0.9f) * 0.07f;
        hub_twins[MD_FIGHTER_PLAYER] = game->fight.fighters[MD_FIGHTER_PLAYER];
        hub_twins[MD_FIGHTER_RIVAL] = game->fight.fighters[MD_FIGHTER_RIVAL];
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

        /* RF6: muddy hangar read — mud scuffs + floor tape on Bay 7 deck. */
        {
            Color mud = Fade((Color){48, 38, 28, 255}, 0.55f);
            Color mud_dark = Fade((Color){28, 22, 16, 255}, 0.65f);
            Color tape = Fade((Color){180, 150, 60, 255}, 0.40f);
            DrawCircle3D((Vector3){-2.4f, 0.045f, 1.8f}, 1.1f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, mud);
            DrawCircle3D((Vector3){1.6f, 0.045f, -2.2f}, 0.85f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         mud_dark);
            DrawCircle3D((Vector3){3.2f, 0.045f, 2.0f}, 0.55f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, mud);
            DrawCircle3D((Vector3){-3.8f, 0.045f, -1.4f}, 0.7f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         mud_dark);
            /* Sparring pit = marked floor tape, not a cathedral */
            DrawLine3D((Vector3){-6.0f, 0.06f, -3.5f}, (Vector3){6.0f, 0.06f, -3.5f}, tape);
            DrawLine3D((Vector3){-6.0f, 0.06f, 3.5f}, (Vector3){6.0f, 0.06f, 3.5f}, tape);
            DrawLine3D((Vector3){-6.0f, 0.06f, -3.5f}, (Vector3){-6.0f, 0.06f, 3.5f}, tape);
            DrawLine3D((Vector3){6.0f, 0.06f, -3.5f}, (Vector3){6.0f, 0.06f, 3.5f}, tape);
        }

        /* RF6: locked lab door beat — biometric scratch marks, never opens. */
        {
            Color door = (Color){22, 24, 28, 255};
            Color frame = (Color){55, 58, 62, 255};
            Color scratch = Fade((Color){90, 100, 110, 255}, 0.70f);
            Color led = Fade((Color){255, 140, 40, 255},
                             0.45f + 0.40f * (0.5f + 0.5f * sinf(ht * 2.2f)));
            /* Door slab at bay rear */
            DrawCube((Vector3){0.0f, 2.2f, -9.2f}, 3.2f, 4.4f, 0.18f, door);
            DrawCubeWires((Vector3){0.0f, 2.2f, -9.2f}, 3.2f, 4.4f, 0.18f, frame);
            DrawCube((Vector3){0.0f, 2.2f, -9.2f}, 3.6f, 4.8f, 0.08f, Fade(frame, 0.55f));
            /* Biometric panel + amber LED */
            DrawCube((Vector3){1.35f, 2.0f, -9.05f}, 0.35f, 0.55f, 0.12f, (Color){30, 32, 36, 255});
            DrawSphere((Vector3){1.35f, 2.25f, -8.95f}, 0.06f, led);
            /* Scratch marks on the lock */
            DrawLine3D((Vector3){1.15f, 1.85f, -9.0f}, (Vector3){1.55f, 2.15f, -9.0f}, scratch);
            DrawLine3D((Vector3){1.20f, 2.10f, -9.0f}, (Vector3){1.50f, 1.80f, -9.0f}, scratch);
            DrawLine3D((Vector3){1.10f, 1.95f, -9.0f}, (Vector3){1.58f, 2.00f, -9.0f}, scratch);
        }

        /* Shatter scar: darker veil + cracked floor hint behind the twins. */
        if (game->profile.shatter_scar) {
            DrawCircle3D((Vector3){0.0f, 0.04f, 0.0f}, 7.2f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade((Color){4, 5, 8, 255}, 0.42f));
            DrawCircle3D((Vector3){0.0f, 0.05f, 0.0f}, 5.4f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade((Color){10, 12, 16, 255}, 0.28f));
            Color crack = Fade((Color){38, 46, 56, 255}, 0.70f);
            Color crack_deep = Fade((Color){18, 22, 28, 255}, 0.85f);
            DrawLine3D((Vector3){-3.2f, 0.07f, 1.4f}, (Vector3){0.6f, 0.07f, -2.1f}, crack);
            DrawLine3D((Vector3){-1.1f, 0.07f, 2.4f}, (Vector3){2.8f, 0.07f, -0.4f}, crack_deep);
            DrawLine3D((Vector3){0.2f, 0.07f, 1.8f}, (Vector3){1.6f, 0.07f, -1.6f}, crack);
            DrawLine3D((Vector3){-2.4f, 0.07f, -1.2f}, (Vector3){3.1f, 0.07f, 0.9f}, crack_deep);
            DrawLine3D((Vector3){-0.4f, 0.07f, -2.6f}, (Vector3){-2.0f, 0.07f, 0.3f}, crack);
        }

        /* Facets owned: subtle Corps stencil under the twins. */
        if (md_facet_any_owned(&game->facets)) {
            float gbreath = 0.45f + 0.55f * (0.5f + 0.5f * sinf(ht * 1.35f));
            Color merc = Fade(MD_COL_COLD, 0.20f + 0.12f * gbreath);
            Color merc_soft = Fade(MD_COL_OLIVE, 0.14f + 0.10f * gbreath);
            DrawCircle3D((Vector3){0.0f, 0.06f, 0.0f}, 1.15f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         merc_soft);
            DrawCircle3D((Vector3){0.0f, 0.07f, 0.0f}, 0.55f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         merc);
            DrawLine3D((Vector3){0.0f, 0.08f, -0.85f}, (Vector3){0.55f, 0.08f, 0.0f}, merc);
            DrawLine3D((Vector3){0.55f, 0.08f, 0.0f}, (Vector3){0.0f, 0.08f, 0.85f}, merc);
            DrawLine3D((Vector3){0.0f, 0.08f, 0.85f}, (Vector3){-0.55f, 0.08f, 0.0f}, merc);
            DrawLine3D((Vector3){-0.55f, 0.08f, 0.0f}, (Vector3){0.0f, 0.08f, -0.85f}, merc);
        }

        /* RF6: cold-copy ghost silhouettes on the dogtag wall (right bay). */
        {
            int gn = md_riftrun_ghost_count();
            int show = gn < 4 ? gn : 4;
            for (int gi = 0; gi < show; ++gi) {
                float gx = 7.4f;
                float gz = -2.4f + (float)gi * 1.55f;
                float gy = 1.1f;
                float breath = 0.08f * sinf(ht * 1.1f + (float)gi);
                Color ghost_rim = Fade(MD_COL_COLD_HI, 0.28f + 0.08f * (0.5f + 0.5f * sinf(ht * 1.6f + gi)));
                Color ghost_body = Fade(MD_COL_COLD, 0.32f);
                DrawCube((Vector3){gx, gy + breath, gz}, 0.55f, 1.6f, 0.35f, ghost_body);
                DrawCubeWires((Vector3){gx, gy + breath, gz}, 0.55f, 1.6f, 0.35f, ghost_rim);
                DrawCube((Vector3){gx, gy + 1.05f + breath, gz}, 0.28f, 0.28f, 0.28f, ghost_rim);
            }
        }

        /* Hot-trace player pad vs cold-copy twin pad — dust rings, not neon. */
        float glow = 0.55f + 0.45f * (0.5f + 0.5f * sinf(ht * 1.4f));
        DrawCircle3D((Vector3){-4.6f, 0.05f, 0.35f}, 1.35f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(MD_COL_HOT, 0.16f + 0.10f * glow));
        DrawCircle3D((Vector3){4.6f, 0.05f, -0.35f}, 1.35f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade(MD_COL_COLD, 0.14f + 0.08f * glow));
    }

    float reform_pulse = 0.0f;
    if (!hub && game->fight.present.phase == MD_PRESENT_REFORM) {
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
        md_render_fighter_ex(&draw_src[i], stage, pulse, game->fight.reduce_flash, cold);
    }
    /* RF2: sustained open-frame telegraph while Hard-Swap strips the arm. */
    if (!hub && game->fight.hard_swap_enabled && game->fight.hard_swap_open > 0.0f) {
        const MdFighter *p = &draw_src[MD_FIGHTER_PLAYER];
        float frac = game->fight.hard_swap_open /
                     (game->fight.hard_swap_open_max > 0.05f ? game->fight.hard_swap_open_max
                                                             : MD_HARD_SWAP_OPEN_DUR);
        if (frac < 0.0f) {
            frac = 0.0f;
        }
        if (frac > 1.0f) {
            frac = 1.0f;
        }
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 14.0f));
        Color amber = MD_COL_HOT_HI;
        Color steel = MD_COL_STEEL;
        float cx = p->position.x;
        float cz = p->position.z;
        float by = p->position.y;
        float r = (p->radius > 0.05f) ? p->radius : 0.55f;
        /* Exposed chassis band — amber rim where plating is open. */
        DrawCircle3D((Vector3){cx, by + 0.08f, cz}, r * (1.35f + 0.25f * pulse),
                     (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(amber, 0.35f + 0.25f * frac));
        DrawCube((Vector3){cx, by + r * 1.4f, cz}, r * 0.35f * pulse, r * 0.18f * pulse,
                 r * 0.35f * pulse, Fade(steel, 0.30f + 0.20f * frac));
        /* Side hatch gaps */
        float yaw = p->facing_yaw;
        Vector3 right = {-sinf(yaw), 0.0f, cosf(yaw)};
        Vector3 g0 = {cx - right.x * r * 0.9f, by + r * 1.1f, cz - right.z * r * 0.9f};
        Vector3 g1 = {cx + right.x * r * 0.9f, by + r * 1.1f, cz + right.z * r * 0.9f};
        DrawCube(g0, 0.14f + 0.04f * pulse, 0.10f, 0.14f + 0.04f * pulse, Fade(amber, 0.55f * frac));
        DrawCube(g1, 0.14f + 0.04f * pulse, 0.10f, 0.14f + 0.04f * pulse, Fade(amber, 0.55f * frac));
    }
    if (!hub) {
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
        md_arena_draw_overlay();
        md_menu_draw(game);
    } else if (game->scene == MD_SCENE_WEAPON_SELECT) {
        md_weapon_select_draw(game);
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
