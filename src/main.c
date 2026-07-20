#include "core/game.h"
#include "core/types.h"
#include "core/version.h"

#include "raylib.h"

#include <stdbool.h>
#include <stdio.h>

int main(void)
{
    const int screen_w = 1280;
    const int screen_h = 720;

    char title[64];
    snprintf(title, sizeof(title), "Mirror Duel %s", MD_VERSION_STRING);
    InitWindow(screen_w, screen_h, title);
    /* Esc is owned by scene navigation (Settings/Pause/Hub) — not window close. */
    SetExitKey(KEY_NULL);
    SetTargetFPS(MD_TICK_HZ);

    MdGame game;
    md_game_init(&game);

    /* Fixed timestep with accumulator (canonical Fix Your Timestep style). */
    double previous = GetTime();
    double accumulator = 0.0;
    const double fixed_dt = (double)MD_TICK_DT;

    while (!game.quit) {
        md_game_handle_input(&game);
        if (game.quit) {
            break;
        }

        double now = GetTime();
        double frame_dt = now - previous;
        previous = now;

        /* Spiral-of-death guard: clamp large stalls. */
        if (frame_dt > 0.25) {
            frame_dt = 0.25;
        }

        accumulator += frame_dt;
        while (accumulator >= fixed_dt) {
            md_game_fixed_update(&game, MD_TICK_DT);
            accumulator -= fixed_dt;
        }

        md_game_render(&game);
    }

    md_game_shutdown(&game);
    CloseWindow();
    return 0;
}
