#include "render/pause.h"
#include "render/ui.h"

#include "audio/audio.h"
#include "fight/input.h"
#include "render/menu.h"
#include "riftrun/riftrun.h"
#include "rival/rival.h"

#include "raylib.h"

#include <math.h>
#include <string.h>

/* Soft pause — Obsidian Rift curtain (dark void + ember accents). */
static const Color kCurtain = {4, 5, 8, 175};
static const Color kBand = {10, 11, 14, 235};
static const Color kTitle = {235, 225, 210, 255};
static const Color kMuted = {160, 150, 140, 220};
static const Color kEmber = {255, 120, 48, 255};
static const Color kEmberHot = {255, 185, 90, 255};

void md_pause_open(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->scene_before_pause = MD_SCENE_FIGHT;
    game->pause.cursor = MD_PAUSE_RESUME;
    game->scene = MD_SCENE_PAUSE;
}

void md_pause_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    int cursor = game->pause.cursor;
    if (md_input_menu_navigate(&cursor, MD_PAUSE_ENTRY_COUNT, 1)) {
        game->pause.cursor = cursor;
        md_audio_play(MD_SFX_UI_MOVE);
    }

    /* Esc is owned by game.c (resume). Back / B also resume. */
    if (md_input_menu_back()) {
        game->scene = MD_SCENE_FIGHT;
        return;
    }

    if (!md_input_menu_confirm()) {
        return;
    }

    md_audio_play(MD_SFX_UI_CONFIRM);
    switch ((MdPauseEntry)game->pause.cursor) {
    case MD_PAUSE_RESUME:
        game->pause.show_moves = false;
        game->scene = MD_SCENE_FIGHT;
        break;
    case MD_PAUSE_MOVES:
        game->pause.show_moves = !game->pause.show_moves;
        break;
    case MD_PAUSE_HUB:
        game->pause.show_moves = false;
        game->fight.practice_mode = false;
        game->fight.practice_infinite_hp = false;
        game->fight.practice_drill = MD_DRILL_OFF;
        game->fight.tutorial_active = false;
        md_rival_end_facet();
        md_rival_set_frozen(false);
        game->fight.frozen_rival = false;
        game->fight.fusion_active = false;
        game->fight.fusion_len = 0;
        game->fight.fusion_index = 0;
        memset(game->fight.fusion_queue, 0, sizeof(game->fight.fusion_queue));
        game->fight.facet_duel = false;
        game->fight.facet_slot = -1;
        game->fight.facet_arch = (int)MD_FACET_NONE;
        game->facets.active_slot = -1;
        if (game->riftrun.active) {
            md_riftrun_abort_to_hub(game);
        }
        md_menu_init(game);
        break;
    case MD_PAUSE_QUIT:
        game->quit = true;
        break;
    default:
        break;
    }
}

void md_pause_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));

    DrawRectangle(0, 0, sw, sh, kCurtain);
    DrawRectangle(0, sh / 2 - 120, sw, 240, kBand);
    DrawRectangle(0, sh / 2 - 120, sw, 3, Fade(kEmber, 0.50f + 0.25f * pulse));
    DrawRectangle(0, sh / 2 + 117, sw, 3, Fade(kEmber, 0.30f + 0.20f * pulse));

    const char *title = "PAUSED";
    int tw = md_ui_measure(title, 36);
    md_ui_text(title, (sw - tw) / 2 + 1, sh / 2 - 96 + 1, 36, Fade(BLACK, 0.45f));
    md_ui_text(title, (sw - tw) / 2, sh / 2 - 96, 36, kTitle);

    const char *labels[MD_PAUSE_ENTRY_COUNT] = {"RESUME", "MOVES", "RIFT HUB", "QUIT"};
    if (game->riftrun.active && !game->riftrun.ghost_rematch) {
        labels[MD_PAUSE_HUB] = "GIVE UP RUN";
    }
    for (int i = 0; i < MD_PAUSE_ENTRY_COUNT; ++i) {
        bool sel = (i == game->pause.cursor);
        Color c = sel ? kEmberHot : (Color){190, 180, 170, 220};
        int size = sel ? 26 : 20;
        int lw = md_ui_measure(labels[i], size);
        int y = sh / 2 - 36 + i * 34;
        if (sel) {
            DrawRectangle((sw - lw) / 2 - 18, y + 4, 4, size - 4, Fade(kEmber, 0.70f + 0.25f * pulse));
        }
        md_ui_text(labels[i], (sw - lw) / 2, y, size, c);
    }

    if (game->pause.show_moves) {
        const int panel_w = 480;
        const int panel_h = 320;
        const int px = sw / 2 - panel_w / 2;
        const int py = sh / 2 - panel_h / 2;
        DrawRectangle(px, py, panel_w, panel_h, (Color){10, 11, 14, 250});
        DrawRectangleLinesEx((Rectangle){(float)px, (float)py, (float)panel_w, (float)panel_h}, 2.0f,
                             Fade(kEmber, 0.85f));
        DrawRectangle(px, py, panel_w, 3, Fade(kEmberHot, 0.55f + 0.30f * pulse));

        md_ui_text("MOVES", sw / 2 - md_ui_measure("MOVES", 26) / 2, py + 18, 26, kEmberHot);

        const MdFighter *pf = &game->fight.fighters[MD_FIGHTER_PLAYER];
        static const char *wn[4] = {"Ember Blades", "Rift Glaive", "Cinder Bow", "Mercury Shield"};
        /* Per-move blurbs — one line each for scanability. */
        static const char *moves[4][4] = {
            {"Light — slash", "Heavy — cross cut", "Finisher — spiral", NULL},
            {"Light — thrust", "Heavy — sweep", "Finisher — vault", NULL},
            {"Light — shot", "Heavy — hold to charge", "Finisher — rain", NULL},
            {"Light — bash", "Heavy — stab", "Block — strong guard", "Finisher — blast"},
        };
        int wi = (int)pf->weapon;
        if (wi < 0 || wi >= 4) {
            wi = 0;
        }
        const char *wname = wn[wi];
        int wn_sz = 24;
        int wn_w = md_ui_measure(wname, wn_sz);
        int wn_x = (sw - wn_w) / 2;
        int wn_y = py + 56;
        DrawRectangle(wn_x - 14, wn_y - 4, wn_w + 28, wn_sz + 10, (Color){22, 18, 14, 230});
        DrawRectangle(wn_x - 14, wn_y - 4, 3, wn_sz + 10, Fade(kEmber, 0.80f));
        md_ui_text(wname, wn_x, wn_y, wn_sz, kTitle);

        int line_y = py + 108;
        for (int m = 0; m < 4; ++m) {
            const char *blurb = moves[wi][m];
            if (blurb == NULL) {
                break;
            }
            int bw = md_ui_measure(blurb, 18);
            md_ui_text(blurb, (sw - bw) / 2, line_y, 18, (Color){195, 185, 170, 235});
            line_y += 32;
        }

        md_ui_text("Esc closes moves", sw / 2 - md_ui_measure("Esc closes moves", 15) / 2, py + panel_h - 36, 15, Fade(kMuted, 0.90f));
    }

    const char *hint = "Esc · Back  resume";
    md_ui_text(hint, (sw - md_ui_measure(hint, 16)) / 2, sh / 2 + 110, 16, Fade(kMuted, 0.95f));
}
