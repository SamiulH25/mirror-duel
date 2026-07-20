#include "core/game.h"

#include "audio/audio.h"
#include "core/profile.h"
#include "fight/fight.h"
#include "fight/input.h"
#include "render/controls.h"
#include "render/menu.h"
#include "render/pause.h"
#include "render/present.h"
#include "render/render.h"
#include "render/weapon_select.h"
#include "rival/rival.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <string.h>

static void md_game_sync_selected_weapon(MdGame *game)
{
    MdWeaponId player_w = game->fight.selected_weapon;
    if (player_w < 0 || player_w >= MD_WEAPON_COUNT) {
        player_w = MD_WEAPON_EMBER_BLADES;
        game->fight.selected_weapon = player_w;
    }
    MdWeaponId rival_w = game->fight.rival_weapon;
    if (!game->fight.asymmetric_weapons || rival_w < 0 || rival_w >= MD_WEAPON_COUNT) {
        rival_w = player_w;
        game->fight.rival_weapon = rival_w;
    }
    game->fight.fighters[MD_FIGHTER_PLAYER].weapon = player_w;
    game->fight.fighters[MD_FIGHTER_RIVAL].weapon = rival_w;
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_PLAYER], player_w);
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_RIVAL], rival_w);
}

void md_game_init(MdGame *game)
{
    memset(game, 0, sizeof(*game));
    game->tick = 0;
    game->quit = false;

    md_audio_init();
    md_input_bindings_init();
    md_profile_load(&game->profile);
    md_rival_init();
    md_fight_init(&game->fight);
    game->fight.rival_awakening = md_rival_awakening();
    game->fight.player_legend = (int)md_profile_legend(&game->profile);
    md_render_init(game);
    md_menu_begin_boot(game);
}

void md_game_shutdown(MdGame *game)
{
    md_audio_set_bed(0.0f);
    md_profile_save(&game->profile);
    md_rival_shutdown();
    md_render_shutdown();
    md_audio_shutdown();
    (void)game;
}

void md_game_fixed_update(MdGame *game, float dt)
{
    /* Pause freezes the bout; hub/boot/menus do not simulate combat. */
    if (game->scene == MD_SCENE_FIGHT) {
        if (game->fight.frozen_rival != md_rival_is_frozen()) {
            md_rival_set_frozen(game->fight.frozen_rival);
        }

        md_fight_update(&game->fight, dt, &game->camera);
        md_audio_set_bed(0.12f);

        if (game->fight.match_over) {
            md_rival_on_match_end();
            md_profile_on_match_end(&game->profile, &game->fight);
            game->fight.player_legend = (int)md_profile_legend(&game->profile);
            game->fight.rival_awakening = md_rival_awakening();
            game->scene = MD_SCENE_MATCH_OVER;
            md_audio_set_bed(0.0f);
        }
    } else {
        md_audio_set_bed(0.0f);
    }

    game->tick += 1;
    (void)dt;
}

void md_game_render(const MdGame *game)
{
    md_render_frame(game);
}

void md_game_handle_input(MdGame *game)
{
    if (WindowShouldClose()) {
        game->quit = true;
        return;
    }

    if (IsKeyPressed(KEY_ESCAPE)) {
        if (game->scene == MD_SCENE_CONTROLS) {
            if (md_input_bindings_listening()) {
                md_input_bindings_cancel_rebind();
            } else {
                MdScene ret = game->scene_before_controls;
                if (ret == MD_SCENE_CONTROLS || ret == MD_SCENE_BOOT) {
                    ret = MD_SCENE_MENU;
                }
                game->scene = ret;
            }
            return;
        }
        if (game->scene == MD_SCENE_PAUSE) {
            game->scene = MD_SCENE_FIGHT;
            return;
        }
        if (game->scene == MD_SCENE_FIGHT) {
            md_pause_open(game);
            return;
        }
        if (game->scene == MD_SCENE_WEAPON_SELECT || game->scene == MD_SCENE_MATCH_OVER) {
            md_rival_set_frozen(false);
            game->fight.frozen_rival = false;
            md_menu_init(game);
            return;
        }
        if (game->scene == MD_SCENE_MENU || game->scene == MD_SCENE_BOOT) {
            game->quit = true;
            return;
        }
        game->quit = true;
        return;
    }

    if (IsKeyPressed(KEY_M)) {
        md_audio_set_muted(!md_audio_is_muted());
    }

    /* C / Start opens remapping from hub / armory (not mid-fight). */
    if (game->scene != MD_SCENE_CONTROLS && game->scene != MD_SCENE_FIGHT &&
        game->scene != MD_SCENE_PAUSE && game->scene != MD_SCENE_BOOT &&
        (IsKeyPressed(KEY_C) ||
         (md_input_gamepad_connected() &&
          IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_LEFT)))) {
        md_controls_open(game);
        return;
    }

    switch (game->scene) {
    case MD_SCENE_BOOT:
    case MD_SCENE_MENU:
        md_menu_update(game);
        break;

    case MD_SCENE_WEAPON_SELECT:
        md_weapon_select_update(game);
        if (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE) ||
            (md_input_gamepad_connected() &&
             IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT))) {
            md_rival_shatter();
            game->fight.rival_awakening = 0;
            /* Ember Legend stays — profile is untouched. */
        }
        break;

    case MD_SCENE_CONTROLS:
        md_controls_update(game);
        break;

    case MD_SCENE_PAUSE:
        md_pause_update(game);
        break;

    case MD_SCENE_FIGHT: {
        MdPresentPhase phase = game->fight.present.phase;
        if ((phase == MD_PRESENT_STAREDOWN || phase == MD_PRESENT_REFORM) &&
            md_input_menu_confirm()) {
            md_present_request_skip(&game->fight.present);
        }
        if (IsKeyPressed(KEY_R)) {
            md_fight_reset_round(&game->fight);
            md_game_sync_selected_weapon(game);
        }
        break;
    }

    case MD_SCENE_MATCH_OVER:
        /* H / Back = Rift Hub */
        if (IsKeyPressed(KEY_H) || md_input_menu_back() ||
            (md_input_gamepad_connected() &&
             IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT))) {
            md_rival_set_frozen(false);
            game->fight.frozen_rival = false;
            md_menu_init(game);
            break;
        }
        if (IsKeyPressed(KEY_F) ||
            (md_input_gamepad_connected() &&
             IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_LEFT))) {
            if (!md_rival_has_snapshot()) {
                md_rival_capture_snapshot();
            }
            md_rival_set_frozen(true);
            game->fight.frozen_rival = true;
            md_fight_reset_match(&game->fight);
            md_game_sync_selected_weapon(game);
            game->scene = MD_SCENE_FIGHT;
            break;
        }
        if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER) ||
            (md_input_gamepad_connected() &&
             IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))) {
            md_rival_set_frozen(false);
            game->fight.frozen_rival = false;
            md_rival_capture_snapshot();
            md_fight_reset_match(&game->fight);
            md_game_sync_selected_weapon(game);
            game->scene = MD_SCENE_FIGHT;
        } else if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_TAB) ||
                   (md_input_gamepad_connected() &&
                    IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP))) {
            md_rival_set_frozen(false);
            game->fight.frozen_rival = false;
            md_weapon_select_init(game);
            game->scene = MD_SCENE_WEAPON_SELECT;
        }
        break;

    default:
        break;
    }
}
