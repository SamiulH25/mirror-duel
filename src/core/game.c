#include "core/game.h"

#include "fight/fight.h"
#include "fight/input.h"
#include "render/render.h"
#include "render/weapon_select.h"
#include "rival/rival.h"

#include "raylib.h"

#include <string.h>

static void md_game_sync_selected_weapon(MdGame *game)
{
    MdWeaponId id = game->fight.selected_weapon;
    if (id < 0 || id >= MD_WEAPON_COUNT) {
        id = MD_WEAPON_EMBER_BLADES;
        game->fight.selected_weapon = id;
    }
    game->fight.fighters[MD_FIGHTER_PLAYER].weapon = id;
    game->fight.fighters[MD_FIGHTER_RIVAL].weapon = id;
}

void md_game_init(MdGame *game)
{
    memset(game, 0, sizeof(*game));
    game->scene = MD_SCENE_WEAPON_SELECT;
    game->tick = 0;
    game->quit = false;

    md_rival_init();
    md_fight_init(&game->fight);
    game->fight.rival_awakening = md_rival_awakening();
    md_weapon_select_init(game);
    md_render_init(game);
}

void md_game_shutdown(MdGame *game)
{
    md_rival_shutdown();
    md_render_shutdown();
    (void)game;
}

void md_game_fixed_update(MdGame *game, float dt)
{
    if (game->scene == MD_SCENE_FIGHT) {
        /* Fight module owns hitstop pause; always tick so the timer can decay. */
        md_fight_update(&game->fight, dt);

        if (game->fight.match_over) {
            md_rival_on_match_end();
            game->scene = MD_SCENE_MATCH_OVER;
        }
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
    if (WindowShouldClose() || IsKeyPressed(KEY_ESCAPE)) {
        game->quit = true;
        return;
    }

    switch (game->scene) {
    case MD_SCENE_WEAPON_SELECT:
        md_weapon_select_update(game);
        /* Shatter Rival — wipe learned weights. */
        if (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE) ||
            (md_input_gamepad_connected() &&
             IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT))) {
            md_rival_shatter();
            game->fight.rival_awakening = 0;
        }
        break;

    case MD_SCENE_FIGHT:
        if (IsKeyPressed(KEY_R)) {
            if (game->fight.round_over) {
                md_fight_reset_round(&game->fight);
            } else {
                /* Soft reset: restart the current round mid-fight. */
                md_fight_reset_round(&game->fight);
            }
            md_game_sync_selected_weapon(game);
        }
        break;

    case MD_SCENE_MATCH_OVER:
        /* R / Enter / A = rematch same weapon; W / Tab / Y = change loadout. */
        if (IsKeyPressed(KEY_R) || IsKeyPressed(KEY_ENTER) ||
            (md_input_gamepad_connected() &&
             IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_DOWN))) {
            md_fight_reset_match(&game->fight);
            md_game_sync_selected_weapon(game);
            game->scene = MD_SCENE_FIGHT;
        } else if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_TAB) ||
                   (md_input_gamepad_connected() &&
                    IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_UP))) {
            md_weapon_select_init(game);
            game->scene = MD_SCENE_WEAPON_SELECT;
        }
        break;

    default:
        break;
    }

    /* Player intent is applied inside the fight module each tick. */
}
