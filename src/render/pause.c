#include "render/pause.h"

#include "audio/audio.h"
#include "fight/input.h"
#include "render/menu.h"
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
    int tw = MeasureText(title, 36);
    DrawText(title, (sw - tw) / 2 + 1, sh / 2 - 96 + 1, 36, Fade(BLACK, 0.45f));
    DrawText(title, (sw - tw) / 2, sh / 2 - 96, 36, kTitle);

    static const char *labels[MD_PAUSE_ENTRY_COUNT] = {"RESUME", "MOVES", "RIFT HUB", "QUIT"};
    for (int i = 0; i < MD_PAUSE_ENTRY_COUNT; ++i) {
        bool sel = (i == game->pause.cursor);
        Color c = sel ? kEmberHot : (Color){190, 180, 170, 220};
        int size = sel ? 26 : 20;
        int lw = MeasureText(labels[i], size);
        int y = sh / 2 - 36 + i * 34;
        if (sel) {
            DrawRectangle((sw - lw) / 2 - 18, y + 4, 4, size - 4, Fade(kEmber, 0.70f + 0.25f * pulse));
        }
        DrawText(labels[i], (sw - lw) / 2, y, size, c);
    }

    if (game->pause.show_moves) {
        DrawRectangle(sw / 2 - 220, sh / 2 - 140, 440, 280, (Color){10, 11, 14, 245});
        DrawRectangleLinesEx((Rectangle){(float)(sw / 2 - 220), (float)(sh / 2 - 140), 440, 280}, 1.5f,
                             kEmber);
        DrawText("MOVES", sw / 2 - MeasureText("MOVES", 28) / 2, sh / 2 - 120, 28, kEmberHot);
        const MdFighter *pf = &game->fight.fighters[MD_FIGHTER_PLAYER];
        const char *wname = "Weapon";
        /* Keep self-contained — names mirrored from kits. */
        static const char *wn[4] = {"Ember Blades", "Rift Glaive", "Cinder Bow", "Mercury Shield"};
        static const char *hints[4] = {
            "Light slash · Heavy cross · Finisher spiral",
            "Light thrust · Heavy sweep · Finisher vault",
            "Light shot · Hold heavy charge · Finisher rain",
            "Light bash · Heavy stab · Strong block · Finisher blast",
        };
        int wi = (int)pf->weapon;
        if (wi < 0 || wi >= 4) {
            wi = 0;
        }
        wname = wn[wi];
        DrawText(wname, sw / 2 - MeasureText(wname, 22) / 2, sh / 2 - 70, 22, kTitle);
        DrawText(hints[wi], sw / 2 - MeasureText(hints[wi], 16) / 2, sh / 2 - 30, 16, kMuted);
        DrawText("Esc closes moves", sw / 2 - MeasureText("Esc closes moves", 16) / 2, sh / 2 + 100, 16,
                 Fade(kMuted, 0.9f));
    }

    const char *hint = "Esc · Back  resume";
    DrawText(hint, (sw - MeasureText(hint, 16)) / 2, sh / 2 + 110, 16, Fade(kMuted, 0.95f));
}
