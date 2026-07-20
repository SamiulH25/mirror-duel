#include "render/credits.h"

#include "audio/audio.h"
#include "core/version.h"
#include "fight/input.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>

void md_credits_open(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->scene_before_controls = MD_SCENE_MENU;
    game->scene = MD_SCENE_CREDITS;
}

void md_credits_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    if (md_input_menu_back() || md_input_menu_confirm() || IsKeyPressed(KEY_ENTER) ||
        IsKeyPressed(KEY_SPACE)) {
        md_audio_play(MD_SFX_UI_CONFIRM);
        game->scene = MD_SCENE_MENU;
    }
}

void md_credits_draw(const MdGame *game)
{
    (void)game;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float t = (float)GetTime();
    float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.4f));

    DrawRectangle(0, 0, sw, sh, (Color){10, 9, 12, 230});

    const char *title = "MIRROR DUEL";
    int tw = MeasureText(title, 42);
    DrawText(title, (sw - tw) / 2, sh / 2 - 120, 42, (Color){255, 120, 48, 255});

    char ver[64];
    snprintf(ver, sizeof(ver), "v%s — %s", MD_VERSION_STRING, MD_VERSION_CODENAME);
    int vw = MeasureText(ver, 20);
    DrawText(ver, (sw - vw) / 2, sh / 2 - 68, 20, Fade((Color){180, 200, 210, 255}, breath));

    static const char *lines[] = {
        "A 1v1 arena fighter with a hand-rolled mirror rival.",
        "Built in C11 + raylib. No shops. No ranked. Just the rift.",
        "",
        "Thank you for stepping onto the plate.",
        "",
        "Esc / Confirm — return to Hub",
    };
    int y = sh / 2 - 20;
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); ++i) {
        int lw = MeasureText(lines[i], 18);
        DrawText(lines[i], (sw - lw) / 2, y, 18, (Color){160, 155, 150, 220});
        y += 26;
    }
}
