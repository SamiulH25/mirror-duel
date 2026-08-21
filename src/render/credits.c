#include "render/credits.h"
#include "render/ui.h"

#include "audio/audio.h"
#include "core/version.h"
#include "fight/input.h"
#include "render/menu.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>

/* Match Hub palette — Obsidian Rift */
static const Color kEmberHot = {255, 190, 90, 255};
static const Color kEmber = {255, 130, 55, 255};
static const Color kMercury = {80, 210, 230, 255};
static const Color kMercurySoft = {140, 220, 235, 255};
static const Color kStone = {170, 165, 158, 255};
static const Color kStoneDim = {110, 108, 104, 255};

static void md_credits_draw_brand_split(int cx, int y, int size, float alpha)
{
    if (alpha <= 0.01f) {
        return;
    }
    const char *left = "MIRROR";
    const char *right = " DUEL";
    int lw = md_ui_measure(left, size);
    int rw = md_ui_measure(right, size);
    int total = lw + rw;
    int x = cx - total / 2;

    Color ember = Fade(kEmberHot, alpha);
    Color merc = Fade(kMercurySoft, alpha);
    Color glow_e = Fade(kEmber, alpha * 0.40f);
    Color glow_m = Fade(kMercury, alpha * 0.35f);

    md_ui_text(left, x - 2, y + 2, size, glow_e);
    md_ui_text(right, x + lw + 2, y + 2, size, glow_m);
    md_ui_text(left, x, y, size, ember);
    md_ui_text(right, x + lw, y, size, merc);

    int rule_y = y + size + 10;
    int rule_w = total + 24;
    int rule_x = cx - rule_w / 2;
    DrawRectangle(rule_x, rule_y, rule_w / 2, 2, Fade(kEmber, alpha * 0.55f));
    DrawRectangle(rule_x + rule_w / 2, rule_y, rule_w / 2, 2, Fade(kMercury, alpha * 0.50f));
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
    int vw = md_ui_measure(ver, 18);
    md_ui_text(ver, (sw - vw) / 2, sh / 2 - 130 + brand_size + 22, 18, Fade(kMercurySoft, 0.55f + 0.35f * breath));

    static const char *lines[] = {
        "A 1v1 arena fighter with a hand-rolled mirror rival.",
        "Built in C11 + raylib. No shops. No ranked. Just the rift.",
        "",
        "Thank you for stepping onto the plate.",
    };
    int y = sh / 2 - 8;
    for (int i = 0; i < (int)(sizeof(lines) / sizeof(lines[0])); ++i) {
        int lw = md_ui_measure(lines[i], 18);
        md_ui_text(lines[i], (sw - lw) / 2, y, 18, Fade(kStone, 0.88f));
        y += 26;
    }

    y += 18;
    float cta = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.0f));
    const char *replay = "Confirm — Replay splash";
    int rw = md_ui_measure(replay, 18);
    md_ui_text(replay, (sw - rw) / 2, y, 18, Fade(kEmberHot, 0.55f + 0.40f * cta));
    y += 28;
    const char *back = "Esc — return to Hub";
    int bw = md_ui_measure(back, 16);
    md_ui_text(back, (sw - bw) / 2, y, 16, Fade(kStoneDim, 0.80f));
}
