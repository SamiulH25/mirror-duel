#include "render/garage.h"

#include "audio/audio.h"
#include "core/profile.h"
#include "fight/input.h"
#include "loadout/loadout_profile.h"
#include "render/mech_assembly.h"
#include "render/mech_render.h"
#include "riftrun/riftrun.h"

#include "raylib.h"
#include "render/palette.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const Color kPanelBg = {12, 13, 16, 245};
static const Color kPanelEdge = {48, 44, 40, 255};
static const Color kTitle = {235, 225, 210, 255};
static const Color kMuted = {150, 145, 138, 220};
static const Color kHint = {170, 160, 148, 210};
static const Color kStamp = MD_COL_STEEL;
static const Color kWarn = MD_COL_HOT;

static const int kSlotRowH = 22;
static const int kSlotVisible = 10;
static const int kPartVisible = 12;

static MdPartId s_owned_buf[48];

static void md_garage_refresh_owned(const MdGame *game, MdPartSlot slot, int *count)
{
    *count = md_profile_enumerate_owned_compatible(&game->profile, slot, &game->garage.draft,
                                                   s_owned_buf, (int)sizeof(s_owned_buf) /
                                                                      (int)sizeof(s_owned_buf[0]));
    if (*count <= 0) {
        s_owned_buf[0] = md_part_default_for_slot(slot);
        *count = 1;
    }
}

static void md_garage_draw_stat_line(int x, int y, const char *label, float value, const char *unit,
                                     Color c)
{
    char buf[64];
    snprintf(buf, sizeof(buf), "%s  %.1f%s", label, value, unit != NULL ? unit : "");
    DrawText(buf, x, y, 14, c);
}

static void md_garage_draw_delta(int x, int y, const char *label, float delta, const char *unit)
{
    char buf[48];
    if (fabsf(delta) < 0.05f) {
        snprintf(buf, sizeof(buf), "%s  —", label);
        DrawText(buf, x, y, 12, Fade(kMuted, 0.85f));
        return;
    }
    snprintf(buf, sizeof(buf), "%s  %+.1f%s", label, delta, unit != NULL ? unit : "");
    Color c = delta > 0.0f ? MD_COL_HOT_HI : MD_COL_COLD_HI;
    DrawText(buf, x, y, 12, c);
}

static void md_garage_apply_and_start(MdGame *game)
{
    MdGarageState *g = &game->garage;
    char reason[96];
    if (md_loadout_validate(&g->draft, reason, (int)sizeof(reason)) != MD_LOADOUT_OK) {
        return;
    }
    md_profile_save_garage_loadout(&game->profile, &g->draft);
    md_profile_save(&game->profile);
    g->confirmed = true;
    if (g->pending_descent) {
        game->riftrun.pending_armory = false;
        md_riftrun_begin_loadout(game, &g->draft);
        return;
    }
    game->scene = MD_SCENE_MENU;
}

void md_garage_init(MdGame *game, bool for_descent)
{
    if (game == NULL) {
        return;
    }
    MdGarageState *g = &game->garage;
    memset(g, 0, sizeof(*g));
    md_profile_load_garage_loadout(&game->profile, &g->draft);
    md_profile_clamp_garage_build(&game->profile, &g->draft);
    g->slot_cursor = 0;
    g->part_cursor = 0;
    g->build_slot = 0;
    g->focus = 0;
    g->slot_scroll = 0;
    g->part_scroll = 0;
    g->preview_yaw = 0.35f;
    g->pending_descent = for_descent;
    g->confirmed = false;
}

void md_garage_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    MdGarageState *g = &game->garage;
    int owned_n = 0;
    MdPartSlot slot = (MdPartSlot)g->slot_cursor;
    md_garage_refresh_owned(game, slot, &owned_n);
    float dt = GetFrameTime();

    /* Slow auto-rotation on inspection bay; manual override with Q/E when browsing slots. */
    if (g->focus == 0) {
        g->preview_yaw += dt * 0.22f;
        if (IsKeyDown(KEY_Q)) {
            g->preview_yaw -= dt * 1.6f;
        }
        if (IsKeyDown(KEY_E)) {
            g->preview_yaw += dt * 1.6f;
        }
    } else {
        g->preview_yaw += dt * 0.12f;
    }

    if (g->focus == 0) {
        int cursor = g->slot_cursor;
        if (md_input_menu_navigate(&cursor, MD_PART_SLOT_COUNT, 1)) {
            md_audio_play(MD_SFX_UI_MOVE);
            g->slot_cursor = cursor;
            g->part_cursor = 0;
            g->part_scroll = 0;
            for (int i = 0; i < owned_n; ++i) {
                if (s_owned_buf[i] == g->draft.slot[g->slot_cursor]) {
                    g->part_cursor = i;
                    break;
                }
            }
            if (g->slot_cursor < g->slot_scroll) {
                g->slot_scroll = g->slot_cursor;
            }
            if (g->slot_cursor >= g->slot_scroll + kSlotVisible) {
                g->slot_scroll = g->slot_cursor - kSlotVisible + 1;
            }
        }
        if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_ENTER) ||
            (md_input_gamepad_connected() &&
             IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))) {
            g->focus = 1;
            md_audio_play(MD_SFX_UI_MOVE);
        }
    } else {
        int cursor = g->part_cursor;
        if (md_input_menu_navigate(&cursor, owned_n, 1)) {
            md_audio_play(MD_SFX_UI_MOVE);
            g->part_cursor = cursor;
            if (cursor < g->part_scroll) {
                g->part_scroll = cursor;
            }
            if (cursor >= g->part_scroll + kPartVisible) {
                g->part_scroll = cursor - kPartVisible + 1;
            }
        }
        if (cursor >= 0 && cursor < owned_n) {
            g->draft.slot[slot] = s_owned_buf[cursor];
        }
        if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_BACKSPACE) ||
            (md_input_gamepad_connected() &&
             IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT))) {
            g->focus = 0;
            md_audio_play(MD_SFX_UI_MOVE);
        }
    }

    if (IsKeyPressed(KEY_B) &&
        (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
        int next = (g->build_slot + 1) % MD_PROFILE_BUILD_SLOTS;
        md_profile_save_build_slot(&game->profile, g->build_slot, &g->draft);
        g->build_slot = next;
        md_profile_load_build_slot(&game->profile, g->build_slot, &g->draft);
        md_profile_clamp_garage_build(&game->profile, &g->draft);
        md_audio_play(MD_SFX_UI_CONFIRM);
    }
    if (IsKeyPressed(KEY_V) &&
        (IsKeyDown(KEY_LEFT_CONTROL) || IsKeyDown(KEY_RIGHT_CONTROL))) {
        md_profile_load_build_slot(&game->profile, g->build_slot, &g->draft);
        md_profile_clamp_garage_build(&game->profile, &g->draft);
        md_audio_play(MD_SFX_UI_MOVE);
    }

    if (md_input_menu_confirm() && g->focus == 0) {
        char reason[96];
        if (md_loadout_validate(&g->draft, reason, (int)sizeof(reason)) == MD_LOADOUT_OK) {
            md_audio_play(MD_SFX_UI_CONFIRM);
            md_garage_apply_and_start(game);
        } else {
            md_audio_play(MD_SFX_UI_MOVE);
        }
    }
}

void md_garage_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    const MdGarageState *g = &game->garage;
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float t = (float)GetTime();
    const float pulse = 0.5f + 0.5f * sinf(t * 2.2f);

    const int left_w = 300;
    const int right_w = 300;
    const int preview_x = left_w + 8;
    const int preview_w = sw - left_w - right_w - 24;
    const int preview_y = 72;
    const int preview_h = sh - preview_y - 184;

    /* Paperwork panels — edges only; center is open for 3D bay. */
    DrawRectangle(0, 0, left_w, sh, Fade(kPanelBg, 0.92f));
    DrawRectangle(sw - right_w, 0, right_w, sh, Fade(kPanelBg, 0.92f));
    DrawRectangle(0, sh - 168, sw, 168, Fade(kPanelBg, 0.94f));
    DrawRectangleLinesEx((Rectangle){8.0f, 8.0f, (float)(left_w - 16), (float)(sh - 16)}, 1.5f,
                         kPanelEdge);
    DrawRectangleLinesEx(
        (Rectangle){(float)(sw - right_w + 8), 8.0f, (float)(right_w - 16), (float)(sh - 16)}, 1.5f,
        kPanelEdge);
    DrawRectangleLinesEx((Rectangle){(float)preview_x, (float)preview_y, (float)preview_w,
                                   (float)preview_h},
                         2.0f, kPanelEdge);

    const char *title =
        g->pending_descent ? "FRAME ASSEMBLY  ·  DESCENT SORTIE" : "FRAME ASSEMBLY  ·  BAY 7";
    DrawText("REDLINE SECTOR", 20, 16, 14, Fade(kStamp, 0.90f));
    DrawText(title, 20, 34, 22, kTitle);
    DrawText("Corps inspection sheet — hardpoint filing", 20, 58, 13, kMuted);

    DrawText("HARDPOINT SLOTS", 20, 88, 13, kStamp);
    DrawText("Q/E rotate bay", preview_x + 8, preview_y - 18, 12, Fade(kMuted, 0.85f));

    /* Slot column with scroll */
    int slot_y0 = 108;
    for (int vi = 0; vi < kSlotVisible; ++vi) {
        int i = g->slot_scroll + vi;
        if (i >= MD_PART_SLOT_COUNT) {
            break;
        }
        int slot_y = slot_y0 + vi * kSlotRowH;
        bool hot = (g->focus == 0 && g->slot_cursor == i);
        const MdPartDef *def = md_part_def(g->draft.slot[i]);
        const char *slot_name = md_part_slot_name((MdPartSlot)i);
        char row[96];
        snprintf(row, sizeof(row), "%-11s %s", slot_name, def != NULL ? def->name : "—");
        if (hot) {
            DrawRectangle(12, slot_y - 2, left_w - 24, kSlotRowH, (Color){28, 26, 24, 230});
            DrawRectangle(12, slot_y - 2, 3, kSlotRowH, kStamp);
        }
        DrawText(row, 20, slot_y, 14, hot ? kTitle : kHint);
    }

    /* Owned parts — right panel, scrollable */
    int owned_n = 0;
    MdPartSlot active_slot = (MdPartSlot)g->slot_cursor;
    md_garage_refresh_owned(game, active_slot, &owned_n);
    int part_x = sw - right_w + 16;
    DrawText("CORPS ISSUE FITTINGS", part_x, 88, 13, kStamp);
  int part_y0 = 108;
    for (int vi = 0; vi < kPartVisible; ++vi) {
        int i = g->part_scroll + vi;
        if (i >= owned_n) {
            break;
        }
        int part_y = part_y0 + vi * kSlotRowH;
        const MdPartDef *def = md_part_def(s_owned_buf[i]);
        bool hot = (g->focus == 1 && g->part_cursor == i);
        bool equipped = (g->draft.slot[active_slot] == s_owned_buf[i]);
        if (hot) {
            DrawRectangle(part_x - 4, part_y - 2, right_w - 28, kSlotRowH, (Color){24, 22, 20, 220});
        }
        Color c = equipped ? kTitle : kHint;
        if (hot) {
            c = kTitle;
        }
        DrawText(def != NULL ? def->name : "?", part_x, part_y, 14, c);
        if (equipped) {
            DrawText("EQUIPPED", part_x + 120, part_y, 12, kStamp);
        }
    }

    /* 3D inspection bay preview */
    BeginScissorMode(preview_x, preview_y, preview_w, preview_h);
    ClearBackground((Color){28, 26, 24, 255});
    Camera3D cam = {0};
    cam.position = (Vector3){sinf(g->preview_yaw) * 5.2f, 2.8f, cosf(g->preview_yaw) * 5.2f};
    cam.target = (Vector3){0.0f, 1.1f, 0.0f};
    cam.up = (Vector3){0.0f, 1.0f, 0.0f};
    cam.fovy = 34.0f;
    cam.projection = CAMERA_PERSPECTIVE;
    BeginMode3D(cam);
    DrawCube((Vector3){0.0f, 1.8f, -2.2f}, preview_w * 0.01f, 3.6f, 0.12f, Fade(MD_COL_OLIVE, 0.35f));
    MdDerivedStats stats;
    md_loadout_derive_stats(&g->draft, &stats);
    md_mech_render_preview(&g->draft, &stats, g->preview_yaw + PI * 0.5f, t, true);
    EndMode3D();
    EndScissorMode();

    DrawText("LIVE INSPECTION", preview_x + 8, preview_y + preview_h - 22, 12,
             Fade(kStamp, 0.85f));

    /* Derived stats + highlight delta */
    MdDerivedStats base_stats;
    MdMechLoadout preview_lo = g->draft;
    char reason[96];
    MdLoadoutStatus st = md_loadout_derive_stats(&g->draft, &stats);
    bool valid = (st == MD_LOADOUT_OK &&
                  md_loadout_validate(&g->draft, reason, (int)sizeof(reason)) == MD_LOADOUT_OK);

    MdPartId highlight = 0;
    if (g->focus == 1 && g->part_cursor >= 0 && g->part_cursor < owned_n) {
        highlight = s_owned_buf[g->part_cursor];
    }
    preview_lo.slot[active_slot] = g->draft.slot[active_slot];
    md_loadout_derive_stats(&preview_lo, &base_stats);
    if (highlight != 0 && highlight != g->draft.slot[active_slot]) {
        preview_lo.slot[active_slot] = highlight;
        md_loadout_derive_stats(&preview_lo, &stats);
    }

    int stat_x = 20;
    int stat_y = sh - 156;
    DrawRectangle(stat_x - 8, stat_y - 12, sw - 40, 148, (Color){18, 17, 16, 235});
    DrawRectangleLinesEx(
        (Rectangle){(float)(stat_x - 8), (float)(stat_y - 12), (float)(sw - 40), 148.0f}, 1.0f,
        kPanelEdge);
    DrawText("DERIVED SPEC", stat_x, stat_y - 4, 14, kStamp);

    if (st == MD_LOADOUT_OK || highlight != 0) {
        const char *leg_name = md_mech_leg_architecture_name(stats.leg_type);
        DrawText(leg_name, stat_x + 480, stat_y - 4, 14, kStamp);

        float mass_pct = stats.load_limit > 0.01f ? stats.total_mass / stats.load_limit : 0.0f;
        if (mass_pct < 0.0f) {
            mass_pct = 0.0f;
        }
        if (mass_pct > 1.0f) {
            mass_pct = 1.0f;
        }
        md_garage_draw_stat_line(stat_x, stat_y + 18, "MASS", stats.total_mass, NULL, kHint);
        md_garage_draw_stat_line(stat_x + 120, stat_y + 18, "LIMIT", stats.load_limit, NULL,
                                 kHint);
        md_garage_draw_stat_line(stat_x + 260, stat_y + 18, "EN CAP", stats.en_capacity, NULL,
                                 kHint);
        md_garage_draw_stat_line(stat_x + 400, stat_y + 18, "EN LOAD", stats.en_load, NULL,
                                 kHint);

        int bar_x = stat_x + 500;
        DrawText("LOAD", bar_x, stat_y + 18, 11, kMuted);
        DrawRectangle(bar_x + 42, stat_y + 20, 120, 8, (Color){30, 28, 24, 230});
        Color load_c = mass_pct > 1.0f ? kWarn : MD_COL_HOT;
        DrawRectangle(bar_x + 42, stat_y + 20, (int)(120.0f * mass_pct), 8, load_c);

        float en_pct = stats.en_capacity > 0.01f ? stats.en_load / stats.en_capacity : 0.0f;
        DrawText("EN", bar_x, stat_y + 34, 11, kMuted);
        DrawRectangle(bar_x + 42, stat_y + 36, 120, 8, (Color){30, 28, 24, 230});
        DrawRectangle(bar_x + 42, stat_y + 36, (int)(120.0f * en_pct), 8, MD_COL_STEEL);

        md_garage_draw_stat_line(stat_x, stat_y + 40, "AP", stats.ap, NULL, kHint);
        md_garage_draw_stat_line(stat_x + 120, stat_y + 40, "DEF", stats.defense, NULL, kHint);
        md_garage_draw_stat_line(stat_x + 260, stat_y + 40, "STAB", stats.stability, NULL, kHint);
        md_garage_draw_stat_line(stat_x + 400, stat_y + 40, "MOB", stats.move_speed_mul, "x",
                                 kHint);

        if (highlight != 0 && highlight != g->draft.slot[active_slot]) {
            DrawText("HIGHLIGHT DELTA", stat_x, stat_y + 64, 12, kStamp);
            md_garage_draw_delta(stat_x, stat_y + 82, "MASS", stats.total_mass - base_stats.total_mass,
                                 NULL);
            md_garage_draw_delta(stat_x + 110, stat_y + 82, "AP", stats.ap - base_stats.ap, NULL);
            md_garage_draw_delta(stat_x + 200, stat_y + 82, "DEF", stats.defense - base_stats.defense,
                                 NULL);
            md_garage_draw_delta(stat_x + 300, stat_y + 82, "EN", stats.en_load - base_stats.en_load,
                                 NULL);
            md_garage_draw_delta(stat_x + 400, stat_y + 82, "MOB",
                                 stats.move_speed_mul - base_stats.move_speed_mul, "x");
        }
    }
    if (!valid) {
        DrawText(reason, stat_x, stat_y + 96, 16, kWarn);
        DrawText("INVALID — cannot confirm sortie", stat_x, stat_y + 118, 14, kWarn);
    } else {
        DrawText("VALID — ready for filing", stat_x, stat_y + 96, 14,
                 Fade(kStamp, 0.85f + 0.15f * pulse));
    }

    char footer[200];
    snprintf(footer, sizeof(footer),
             "Up/Down slot · Right parts · Q/E rotate · Enter confirm · Esc cancel · Ctrl+B preset %d · Ctrl+V load",
             g->build_slot + 1);
    DrawText(footer, 20, sh - 28, 13, kMuted);
}
