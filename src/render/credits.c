#include "render/credits.h"

#include "audio/audio.h"
#include "core/version.h"
#include "fight/input.h"
#include "render/menu.h"

#include "raylib.h"
#include "render/palette.h"

#include <math.h>
#include <stdio.h>

/* Match Hub palette — Obsidian Rift */
static const Color kEmberHot = MD_COL_HOT_HI;
static const Color kEmber = MD_COL_HOT;
static const Color kMercurySoft = MD_COL_COLD_HI;
static const Color kStone = {170, 165, 158, 255};
static const Color kStoneDim = {110, 108, 104, 255};

static void md_credits_draw_brand_split(int cx, int y, int size, float alpha)
{
    if (alpha <= 0.01f) {
        return;
    }
    const char *left = "MIRROR";
    const char *right = " DUEL";
    int lw = MeasureText(left, size);
    int rw = MeasureText(right, size);
    int total = lw + rw;
    int x = cx - total / 2;

    DrawText(left, x + 2, y + 2, size, Fade(BLACK, alpha * 0.45f));
    DrawText(right, x + lw + 2, y + 2, size, Fade(BLACK, alpha * 0.45f));
    DrawText(left, x, y, size, Fade(kEmberHot, alpha));
    DrawText(right, x + lw, y, size, Fade(kMercurySoft, alpha));

    int rule_y = y + size + 10;
    int rule_w = total + 24;
    int rule_x = cx - rule_w / 2;
    DrawRectangle(rule_x, rule_y, rule_w, 2, Fade(MD_COL_PAPER, alpha * 0.50f));
    DrawRectangle(rule_x, rule_y, rule_w / 3, 2, Fade(kEmber, alpha * 0.65f));
}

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
    /* Esc returns to Hub via md_game_handle_input. Backspace / B also leave. */
    if (md_input_menu_back()) {
        md_audio_play(MD_SFX_UI_CONFIRM);
        game->scene = MD_SCENE_MENU;
        return;
    }
    /* Confirm replays the ceremonial boot splash, then Hub. */
    if (md_input_menu_confirm()) {
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_menu_begin_boot(game);
    }
}

void md_credits_draw(const MdGame *game)
{
    (void)game;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    int cx = sw / 2;
    float t = (float)GetTime();
    float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.4f));

    DrawRectangle(0, 0, sw, sh, (Color){8, 7, 10, 236});
    /* Soft vignette corners */
    DrawRectangle(0, 0, sw, sh / 7, (Color){4, 5, 8, 90});
    DrawRectangle(0, sh - sh / 7, sw, sh / 7, (Color){4, 5, 8, 90});

    int brand_size = (sw > 1400) ? 52 : 42;
    float brand_a = 0.88f + 0.12f * breath;
    md_credits_draw_brand_split(cx, sh / 2 - 130, brand_size, brand_a);

    char ver[64];
    snprintf(ver, sizeof(ver), "v%s — %s", MD_VERSION_STRING, MD_VERSION_CODENAME);
    int vw = MeasureText(ver, 18);
    DrawText(ver, (sw - vw) / 2, sh / 2 - 130 + brand_size + 22, 18,
             Fade(kMercurySoft, 0.55f + 0.35f * breath));

    static const char *lines[] = {
        "A 1v1 arena fighter with a hand-rolled mirror rival.",
        "Built in C11 + raylib. No shops. No ranked. Just the rift.",
        "",
        "Thank you for stepping onto the plate.",
    };
    int y = sh / 2 - 8;
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); ++i) {
        int lw = MeasureText(lines[i], 18);
        DrawText(lines[i], (sw - lw) / 2, y, 18, Fade(kStone, 0.88f));
        y += 26;
    }

    y += 18;
    float cta = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.0f));
    const char *replay = "Confirm — Replay splash";
    int rw = MeasureText(replay, 18);
    DrawText(replay, (sw - rw) / 2, y, 18, Fade(kEmberHot, 0.55f + 0.40f * cta));
    y += 28;
    const char *back = "Esc — return to Hub";
    int bw = MeasureText(back, 16);
    DrawText(back, (sw - bw) / 2, y, 16, Fade(kStoneDim, 0.80f));
}
