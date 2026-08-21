#include "render/trials_ui.h"
#include "render/ui.h"

#include "audio/audio.h"
#include "core/settings.h"
#include "fight/fight.h"
#include "fight/input.h"
#include "render/menu.h"
#include "rival/rival.h"
#include "trial/trial.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>

/* Obsidian Rift panel — match arena_select / weapon_select. */
static const Color kPanelBg = {10, 11, 14, 235};
static const Color kPanelEdge = {48, 44, 40, 255};
static const Color kTitle = {235, 225, 210, 255};
static const Color kMuted = {150, 145, 138, 220};
static const Color kHint = {170, 160, 148, 210};
static const Color kEmber = {255, 120, 50, 255};
static const Color kEmberHot = {255, 175, 90, 255};
static const Color kMercury = {70, 200, 220, 255};
static const Color kMercuryHot = {120, 230, 245, 255};

void md_trials_ui_open(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->scene_before_controls = MD_SCENE_MENU;
    game->trial_select.cursor = 0;
    game->scene = MD_SCENE_TRIALS;
}

static void md_trials_ui_start(MdGame *game, MdTrialId id)
{
    const MdTrialDef *def = md_trial_get(id);
    md_rival_end_facet();
    md_rival_set_frozen(false);
    game->fight.frozen_rival = false;
    game->fight.facet_duel = false;
    game->fight.practice_mode = false;
    game->fight.tutorial_active = false;

    md_settings_apply_to_fight(&game->settings, &game->fight);
    md_trial_apply_to_fight(def, &game->fight);

    if (def->force_asymmetric) {
        game->fight.selected_weapon = def->player_weapon;
        game->fight.rival_weapon = def->rival_weapon;
        game->fight.asymmetric_weapons = true;
    } else {
        MdWeaponId w = (MdWeaponId)game->profile.last_weapon;
        if (w < 0 || w >= MD_WEAPON_COUNT) {
            w = MD_WEAPON_EMBER_BLADES;
        }
        game->fight.selected_weapon = w;
        game->fight.rival_weapon = w;
        game->fight.asymmetric_weapons = false;
    }

    game->last_arena_id = game->fight.arena_id;
    md_fight_reset_match(&game->fight);
    /* Re-apply trial after reset (reset preserves trial_active / trial_id). */
    md_trial_apply_to_fight(def, &game->fight);
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_PLAYER], game->fight.selected_weapon);
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_RIVAL], game->fight.rival_weapon);
    game->scene = MD_SCENE_FIGHT;
}

void md_trials_ui_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    int cur = game->trial_select.cursor;
    if (md_input_menu_navigate(&cur, MD_TRIAL_COUNT, 1)) {
        game->trial_select.cursor = cur;
        md_audio_play(MD_SFX_UI_MOVE);
    }
    if (md_input_menu_confirm()) {
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_trials_ui_start(game, (MdTrialId)game->trial_select.cursor);
        return;
    }
    if (md_input_menu_back()) {
        md_audio_play(MD_SFX_UI_MOVE);
        md_menu_init(game);
    }
}

void md_trials_ui_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float t = (float)GetTime();
    const float pulse = 0.5f + 0.5f * sinf(t * 2.4f);
    const float ember_line = 0.55f + 0.45f * sinf(t * 3.1f);
    const bool all_sealed = md_trial_all_cleared(&game->trials);

    DrawRectangle(0, 0, sw, sh, kPanelBg);
    DrawRectangleLinesEx((Rectangle){18.0f, 18.0f, (float)(sw - 36), (float)(sh - 36)}, 2.0f,
                         kPanelEdge);
    DrawRectangle(0, 0, sw, 8, Fade(kEmber, 0.12f + 0.06f * pulse));
    DrawRectangle(0, sh - 8, sw, 8,
                  Fade(all_sealed ? kMercury : kMercury, 0.10f + 0.05f * pulse));

    const char *brand = "MIRROR DUEL";
    md_ui_text(brand, (sw - md_ui_measure(brand, 18)) / 2, 28, 18, Fade(kMuted, 0.85f));

    const char *title = "RIFT TRIALS";
    int title_size = 42;
    int tw = md_ui_measure(title, title_size);
    int title_x = (sw - tw) / 2;
    int title_y = 52;
    DrawRectangle(title_x, title_y + title_size + 6, tw, 3, Fade(kEmber, 0.35f + 0.45f * ember_line));
    DrawRectangle(title_x + (int)(tw * 0.15f), title_y + title_size + 6, (int)(tw * 0.70f), 3,
                  Fade(kEmberHot, 0.55f + 0.40f * ember_line));
    md_ui_text(title, title_x + 1, title_y + 1, title_size, Fade(BLACK, 0.45f));
    md_ui_text(title, title_x, title_y, title_size, kTitle);

    const char *subtitle = all_sealed ? "Five seals held. The rift is quiet."
                                      : "Five seals. No shortcuts.";
    md_ui_text(subtitle, (sw - md_ui_measure(subtitle, 18)) / 2, 112, 18, all_sealed ? Fade(kMercuryHot, 0.90f) : kMuted);

    /* Progress chip. */
    {
        char chip[40];
        snprintf(chip, sizeof(chip), "%d / %d SEALED", game->trials.clear_count, MD_TRIAL_COUNT);
        int cw = md_ui_measure(chip, 16) + 28;
        int cx = (sw - cw) / 2;
        int cy = 140;
        DrawRectangle(cx, cy, cw, 26, (Color){18, 16, 14, 230});
        DrawRectangleLinesEx((Rectangle){(float)cx, (float)cy, (float)cw, 26.0f}, 1.0f,
                             all_sealed ? Fade(kMercury, 0.55f + 0.30f * pulse)
                                        : Fade(kEmber, 0.45f + 0.25f * pulse));
        md_ui_text(chip, cx + 14, cy + 5, 16, all_sealed ? kMercuryHot : kEmberHot);
    }

    const int row_x = 56;
    const int row_w = sw - 112;
    const int row_h = 58;
    float y = 184.0f;

    for (int i = 0; i < MD_TRIAL_COUNT; ++i) {
        const MdTrialDef *d = md_trial_get((MdTrialId)i);
        bool sel = (game->trial_select.cursor == i);
        bool done = game->trials.cleared[i];

        DrawRectangle(row_x, (int)y, row_w, row_h - 8, (Color){16, 14, 12, sel ? 230 : 200});
        DrawRectangleLinesEx((Rectangle){(float)row_x, y, (float)row_w, (float)(row_h - 8)},
                             sel ? 2.5f : 1.0f,
                             sel ? (done ? Fade(kMercury, 0.75f + 0.25f * pulse)
                                         : Fade(kEmber, 0.75f + 0.25f * pulse))
                                 : (Color){42, 38, 36, 200});

        if (sel) {
            Color bar = done ? kMercury : kEmber;
            DrawRectangle(row_x, (int)y, 6, row_h - 8, bar);
            DrawRectangle(row_x + 6, (int)y, row_w - 6, 2,
                          Fade(done ? kMercuryHot : kEmberHot, 0.40f + 0.35f * pulse));
        }

        char idx[8];
        snprintf(idx, sizeof(idx), "%d", i + 1);
        Color name_c = sel ? (done ? kMercuryHot : kEmberHot) : (done ? Fade(kMercuryHot, 0.85f) : kTitle);
        Color tag_c = sel ? kHint : Fade(kMuted, 0.90f);
        md_ui_text(idx, row_x + 20, (int)y + 10, 20, sel ? name_c : kMuted);
        md_ui_text(d->name, row_x + 48, (int)y + 8, 22, name_c);
        md_ui_text(d->tagline, row_x + 48, (int)y + 32, 15, tag_c);

        if (done) {
            const char *seal = "SEALED";
            int sw_seal = md_ui_measure(seal, 16);
            int sx = row_x + row_w - sw_seal - 20;
            int sy = (int)y + 16;
            DrawRectangle(sx - 10, sy - 4, sw_seal + 20, 24, (Color){12, 20, 24, 220});
            DrawRectangleLinesEx((Rectangle){(float)(sx - 10), (float)(sy - 4), (float)(sw_seal + 20), 24.0f},
                                 1.0f, Fade(kMercury, 0.55f + 0.25f * pulse));
            md_ui_text(seal, sx, sy, 16, Fade(kMercuryHot, 0.90f + 0.10f * pulse));
        }

        y += (float)row_h;
    }

    int ly = sh - 70;
    md_ui_text("Enter · A  enter the trial", 56, ly + 10, 16, kEmberHot);
    md_ui_text("Esc · B  return to Hub", 56, ly + 30, 15, Fade(kEmberHot, 0.88f));
    md_ui_text("Rules bind the bout — not the mirror's memory.", 56, ly + 50, 14, Fade(kMuted, 0.90f));
}
