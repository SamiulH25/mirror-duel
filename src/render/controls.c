#include "render/controls.h"
#include "render/ui.h"

#include "audio/audio.h"
#include "fight/input.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>

/* Obsidian Rift panel — match weapon_select (ember accents, dark void). */
static const Color kPanelBg = {10, 11, 14, 240};
static const Color kPanelEdge = {48, 44, 40, 255};
static const Color kTitle = {235, 225, 210, 255};
static const Color kMuted = {160, 150, 140, 220};
static const Color kHint = {200, 190, 175, 230};
static const Color kEmber = {255, 120, 48, 255};
static const Color kEmberHot = {255, 185, 90, 255};
static const Color kMercury = {90, 200, 220, 230};
static const Color kRowBg = {22, 20, 24, 245};
static const Color kRowIdle = {55, 50, 46, 220};

static int s_cursor = 0;

static void md_controls_return(MdGame *game)
{
    MdScene ret = game->scene_before_controls;
    if (ret == MD_SCENE_CONTROLS || ret == MD_SCENE_BOOT || ret == MD_SCENE_PAUSE) {
        ret = MD_SCENE_MENU;
    }
    game->scene = ret;
}

void md_controls_open(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->scene_before_controls = game->scene;
    if (game->scene_before_controls == MD_SCENE_CONTROLS) {
        game->scene_before_controls = MD_SCENE_MENU;
    }
    game->scene = MD_SCENE_CONTROLS;
    s_cursor = 0;
}

void md_controls_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    if (md_input_bindings_listening()) {
        if (md_input_bindings_poll_rebind()) {
            md_input_bindings_save();
            md_audio_play(MD_SFX_UI_CONFIRM);
        }
        /* Esc cancel is owned by game.c; Back/B also cancels. */
        if (md_input_menu_back()) {
            md_input_bindings_cancel_rebind();
            md_audio_play(MD_SFX_UI_MOVE);
        }
        return;
    }

    if (md_input_menu_navigate(&s_cursor, MD_BIND_COUNT, 1)) {
        md_audio_play(MD_SFX_UI_MOVE);
    }

    if (md_input_menu_confirm()) {
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_input_bindings_begin_rebind((MdActionBind)s_cursor);
        return;
    }

    if (IsKeyPressed(KEY_R)) {
        md_input_bindings_reset_defaults();
        md_input_bindings_save();
        md_audio_play(MD_SFX_UI_CONFIRM);
    }

    /* Esc returns via game.c; Backspace / B also leave. */
    if (md_input_menu_back()) {
        md_audio_play(MD_SFX_UI_MOVE);
        md_controls_return(game);
    }
}

void md_controls_draw(const MdGame *game)
{
    (void)game;
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float t = (float)GetTime();
    const float pulse = 0.5f + 0.5f * sinf(t * 2.4f);
    const float ember_line = 0.55f + 0.45f * sinf(t * 3.1f);
    const bool listening = md_input_bindings_listening();

    DrawRectangle(0, 0, sw, sh, kPanelBg);
    DrawRectangleLinesEx((Rectangle){18.0f, 18.0f, (float)(sw - 36), (float)(sh - 36)}, 2.0f,
                         kPanelEdge);
    DrawRectangle(0, 0, sw, 8, Fade(kEmber, 0.12f + 0.06f * pulse));
    DrawRectangle(0, sh - 8, sw, 8, Fade(kMercury, 0.10f + 0.05f * pulse));

    const char *brand = "MIRROR DUEL";
    md_ui_text(brand, (sw - md_ui_measure(brand, 18)) / 2, 36, 18, Fade(kMuted, 0.85f));

    const char *title = "CONTROLS";
    int title_size = 48;
    int tw = md_ui_measure(title, title_size);
    int title_x = (sw - tw) / 2;
    int title_y = 62;
    DrawRectangle(title_x, title_y + title_size + 6, tw, 3, Fade(kEmber, 0.35f + 0.45f * ember_line));
    DrawRectangle(title_x + (int)(tw * 0.15f), title_y + title_size + 6, (int)(tw * 0.70f), 3,
                  Fade(kEmberHot, 0.55f + 0.40f * ember_line));
    md_ui_text(title, title_x + 1, title_y + 1, title_size, Fade(BLACK, 0.45f));
    md_ui_text(title, title_x, title_y, title_size, kTitle);

    md_ui_text("Remap combat binds — WASD / mouse aim / sticks stay fixed", (sw - md_ui_measure("Remap combat binds — WASD / mouse aim / sticks stay fixed", 18)) / 2, 128, 18, kMuted);

    const int row_w = 640;
    const int row_h = 56;
    const int gap = 12;
    const int origin_x = (sw - row_w) / 2;
    const int origin_y = 168;

    for (int i = 0; i < MD_BIND_COUNT; i++) {
        int y = origin_y + i * (row_h + gap);
        bool hot = (i == s_cursor);
        bool row_listen = listening && hot;

        DrawRectangle(origin_x, y, row_w, row_h, hot ? (Color){28, 24, 22, 250} : kRowBg);
        DrawRectangleLinesEx((Rectangle){(float)origin_x, (float)y, (float)row_w, (float)row_h},
                             hot ? 3.0f : 1.5f, hot ? kEmber : kRowIdle);

        if (hot) {
            DrawRectangle(origin_x, y, 8, row_h, kEmber);
            DrawRectangleLinesEx((Rectangle){(float)(origin_x - 3), (float)(y - 3),
                                             (float)(row_w + 6), (float)(row_h + 6)},
                                 1.0f, Fade(kEmberHot, 0.25f + 0.35f * pulse));
            DrawRectangle(origin_x + 8, y, row_w - 8, 3, Fade(kEmber, 0.40f + 0.35f * pulse));
            float sweep = fmodf(t * 0.55f, 1.0f);
            int line_x = origin_x + 8 + (int)((float)(row_w - 16) * sweep);
            DrawRectangle(line_x, y + 2, 40, 3, Fade(kEmberHot, 0.55f + 0.40f * ember_line));
        }

        const char *name = md_input_bind_name((MdActionBind)i);
        md_ui_text(name, origin_x + 28, y + 16, 22, hot ? kEmberHot : kTitle);

        if (row_listen) {
            float blink = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 8.0f));
            const char *listen = "listening…";
            int lw = md_ui_measure(listen, 20);
            md_ui_text(listen, origin_x + row_w - lw - 24, y + 18, 20, Fade(kEmberHot, blink));
        } else {
            char binds[128];
            const char *mouse = md_input_bind_mouse_label((MdActionBind)i);
            if (mouse[0] != '\0') {
                snprintf(binds, sizeof(binds), "%s · %s  /  %s",
                         md_input_bind_key_label((MdActionBind)i), mouse,
                         md_input_bind_pad_label((MdActionBind)i));
            } else {
                snprintf(binds, sizeof(binds), "%s  /  %s",
                         md_input_bind_key_label((MdActionBind)i),
                         md_input_bind_pad_label((MdActionBind)i));
            }
            int bw = md_ui_measure(binds, 20);
            md_ui_text(binds, origin_x + row_w - bw - 24, y + 18, 20, hot ? kHint : Fade(kHint, 0.75f));
        }
    }

    /* Footer legend. */
    const int legend_h = 72;
    int ly = sh - legend_h - 28;
    DrawRectangle(40, ly, sw - 80, legend_h, (Color){16, 15, 18, 250});
    DrawRectangleLinesEx((Rectangle){40.0f, (float)ly, (float)(sw - 80), (float)legend_h}, 1.5f,
                         (Color){70, 62, 54, 255});

    if (listening) {
        md_ui_text("Press a key, mouse button, or gamepad button  ·  Esc / Back cancel", 60, ly + 26, 18, kEmberHot);
    } else {
        md_ui_text("SELECT  Up/Down · W/S  |  CONFIRM  Enter · Space / A", 60, ly + 14, 18, kHint);
        md_ui_text("R reset defaults  ·  Esc / Back return", 60, ly + 42, 18, Fade(kMuted, 0.95f));
    }
}
