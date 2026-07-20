#include "render/trials_ui.h"

#include "audio/audio.h"
#include "core/settings.h"
#include "fight/fight.h"
#include "fight/input.h"
#include "render/menu.h"
#include "rival/rival.h"
#include "trial/trial.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <stdio.h>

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
    /* Re-apply trial after reset (preserves flags via reset_round — add if needed). */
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
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, (Color){8, 7, 10, 255});
    DrawText("RIFT TRIALS", 48, 36, 36, (Color){255, 160, 70, 255});
    DrawText("Five seals. No shortcuts.", 48, 78, 18, (Color){150, 145, 138, 220});

    float y = 130.0f;
    for (int i = 0; i < MD_TRIAL_COUNT; ++i) {
        const MdTrialDef *d = md_trial_get((MdTrialId)i);
        bool sel = (game->trial_select.cursor == i);
        bool done = game->trials.cleared[i];
        Color c = sel ? (Color){255, 150, 60, 255} : (Color){170, 165, 158, 220};
        if (done) {
            c = sel ? (Color){90, 210, 230, 255} : (Color){100, 160, 170, 200};
        }
        if (sel) {
            DrawRectangle(40, (int)y - 4, sw - 80, 56, (Color){28, 20, 16, 200});
        }
        char line[96];
        snprintf(line, sizeof(line), "%s%s", d->name, done ? "  · sealed" : "");
        DrawText(line, 56, (int)y, 24, c);
        DrawText(d->tagline, 56, (int)y + 28, 16, (Color){120, 118, 112, 200});
        y += 66.0f;
    }

    char foot[64];
    snprintf(foot, sizeof(foot), "%d / %d sealed  ·  Confirm to enter  ·  Back Hub",
             game->trials.clear_count, MD_TRIAL_COUNT);
    DrawText(foot, 48, sh - 48, 18, (Color){120, 115, 110, 200});
}
