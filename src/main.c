#include "audio/audio.h"
#include "core/game.h"
#include "core/settings.h"
#include "core/types.h"
#include "core/version.h"

#include "raylib.h"

#include <stdbool.h>
#include <stdio.h>

/* Load assets/icon.png from cwd or next to the executable (packaged dist/). */
static void md_apply_window_icon(void)
{
    char beside[512];
    const char *app_dir = GetApplicationDirectory();
    const char *paths[3];
    int count = 0;

    paths[count++] = "assets/icon.png";
    if (app_dir != NULL && app_dir[0] != '\0') {
        snprintf(beside, sizeof(beside), "%sassets/icon.png", app_dir);
        paths[count++] = beside;
    }
    paths[count++] = "icon.png";

    for (int i = 0; i < count; i++) {
        if (!FileExists(paths[i])) {
            continue;
        }
        Image icon = LoadImage(paths[i]);
        if (icon.data != NULL) {
            ImageFormat(&icon, PIXELFORMAT_UNCOMPRESSED_R8G8B8A8);
            SetWindowIcon(icon);
            UnloadImage(icon);
            return;
        }
    }
}

int main(void)
{
    const int screen_w = MD_WINDOWED_WIDTH;
    const int screen_h = MD_WINDOWED_HEIGHT;

    char title[64];
    snprintf(title, sizeof(title), "Mirror Duel %s", MD_VERSION_STRING);
    /* MSAA smooths primitive edges (also applies to post-fx targets); VSync avoids tear. */
    SetConfigFlags(FLAG_MSAA_4X_HINT | FLAG_VSYNC_HINT);
    InitWindow(screen_w, screen_h, title);
    md_apply_window_icon();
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
        md_audio_update();
    }

    md_game_shutdown(&game);
    CloseWindow();
    return 0;
}
