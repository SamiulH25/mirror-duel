#include "render/weapon_select.h"

#include "fight/fight.h"
#include "fight/input.h"

#include "raylib.h"

#include <stddef.h>

/* Local copy tables matching MdWeaponId — self-contained if weapons.c is absent. */
typedef struct MdWeaponSelectCopy {
    const char *name;
    const char *tagline;
    const char *controls_hint;
} MdWeaponSelectCopy;

static const MdWeaponSelectCopy kWeaponCopy[MD_WEAPON_COUNT] = {
    {
        "Ember Blades",
        "Aggressive infighter. Dash in, cut deep.",
        "Light slash · Heavy cross · Finisher twin spiral",
    },
    {
        "Rift Glaive",
        "Mid-range control. Poke, sweep, edge threat.",
        "Light thrust · Heavy sweep · Finisher vault strike",
    },
    {
        "Cinder Bow",
        "Keepaway and punish. Space is your weapon.",
        "Light shot · Heavy charge · Finisher ember rain",
    },
    {
        "Mercury Shield",
        "Counter-punch. Bait, block, boom.",
        "Light bash · Heavy stab · Strong block · Finisher blast",
    },
};

static const Color kPanelBg = {10, 11, 14, 235};
static const Color kPanelEdge = {48, 44, 40, 255};
static const Color kTitle = {235, 225, 210, 255};
static const Color kMuted = {160, 150, 140, 220};
static const Color kHint = {200, 190, 175, 230};
static const Color kEmber = {255, 120, 48, 255};
static const Color kEmberHot = {255, 185, 90, 255};
static const Color kCardBg = {22, 20, 24, 245};
static const Color kCardIdle = {55, 50, 46, 220};
static const Color kCardText = {220, 212, 200, 255};

/* Brief flash before transitioning into the fight. */
static float s_confirm_flash = 0.0f;
static bool s_confirm_pending = false;

static const MdWeaponSelectCopy *md_weapon_select_copy(int index)
{
    if (index < 0 || index >= MD_WEAPON_COUNT) {
        return &kWeaponCopy[0];
    }
    return &kWeaponCopy[index];
}

static void md_weapon_select_apply_and_start(MdGame *game)
{
    MdWeaponId id = (MdWeaponId)game->weapon_select.cursor;
    if (id < 0 || id >= MD_WEAPON_COUNT) {
        id = MD_WEAPON_EMBER_BLADES;
        game->weapon_select.cursor = (int)id;
    }

    game->weapon_select.confirmed = true;
    game->fight.selected_weapon = id;
    md_fight_reset_match(&game->fight);
    game->fight.selected_weapon = id;
    game->fight.fighters[MD_FIGHTER_PLAYER].weapon = id;
    game->fight.fighters[MD_FIGHTER_RIVAL].weapon = id;
    game->scene = MD_SCENE_FIGHT;

    s_confirm_flash = 0.0f;
    s_confirm_pending = false;
}

void md_weapon_select_init(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    game->weapon_select.cursor = 0;
    game->weapon_select.confirmed = false;
    s_confirm_flash = 0.0f;
    s_confirm_pending = false;
}

void md_weapon_select_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    if (s_confirm_pending) {
        s_confirm_flash -= GetFrameTime();
        if (s_confirm_flash <= 0.0f) {
            md_weapon_select_apply_and_start(game);
        }
        return;
    }

    int cursor = game->weapon_select.cursor;
    md_input_menu_navigate(&cursor, MD_WEAPON_COUNT, 2);
    game->weapon_select.cursor = cursor;

    if (md_input_menu_confirm()) {
        s_confirm_pending = true;
        s_confirm_flash = 0.14f;
    }
}

void md_weapon_select_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }

    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const int cursor = game->weapon_select.cursor;
    const MdWeaponSelectCopy *sel = md_weapon_select_copy(cursor);

    /* Full-screen dark overlay — Obsidian Rift panel. */
    DrawRectangle(0, 0, sw, sh, kPanelBg);
    DrawRectangleLinesEx((Rectangle){18.0f, 18.0f, (float)(sw - 36), (float)(sh - 36)}, 2.0f,
                         kPanelEdge);

    const char *title = "CHOOSE YOUR ARM";
    int title_size = 42;
    int tw = MeasureText(title, title_size);
    DrawText(title, (sw - tw) / 2, 48, title_size, kTitle);

    DrawText("Mirrored loadout — rival takes the same arm", (sw - MeasureText("Mirrored loadout — rival takes the same arm", 18)) / 2,
             98, 18, kMuted);

    /* 2x2 card grid. */
    const int cols = 2;
    const int rows = 2;
    const int card_w = 420;
    const int card_h = 150;
    const int gap_x = 28;
    const int gap_y = 24;
    const int grid_w = cols * card_w + (cols - 1) * gap_x;
    const int grid_h = rows * card_h + (rows - 1) * gap_y;
    const int origin_x = (sw - grid_w) / 2;
    const int origin_y = 150;

    for (int i = 0; i < MD_WEAPON_COUNT; i++) {
        int col = i % cols;
        int row = i / cols;
        int x = origin_x + col * (card_w + gap_x);
        int y = origin_y + row * (card_h + gap_y);
        bool hot = (i == cursor);
        const MdWeaponSelectCopy *copy = md_weapon_select_copy(i);

        DrawRectangle(x, y, card_w, card_h, kCardBg);
        DrawRectangleLinesEx((Rectangle){(float)x, (float)y, (float)card_w, (float)card_h},
                             hot ? 3.0f : 1.5f, hot ? kEmber : kCardIdle);

        if (hot) {
            DrawRectangle(x, y, 6, card_h, kEmber);
            DrawRectangle(x + 6, y, card_w - 6, 3, Fade(kEmberHot, 0.85f));
        }

        char index_label[4];
        index_label[0] = (char)('1' + i);
        index_label[1] = '\0';
        DrawText(index_label, x + 22, y + 18, 22, hot ? kEmberHot : kMuted);
        DrawText(copy->name, x + 52, y + 18, 28, hot ? kEmberHot : kCardText);
        DrawText(copy->tagline, x + 22, y + 62, 18, kMuted);
        DrawText(copy->controls_hint, x + 22, y + 100, 16, hot ? kHint : Fade(kHint, 0.65f));
    }

    /* Selected detail strip. */
    int detail_y = origin_y + grid_h + 28;
    DrawText(sel->name, (sw - MeasureText(sel->name, 26)) / 2, detail_y, 26, kEmberHot);
    DrawText(sel->tagline, (sw - MeasureText(sel->tagline, 18)) / 2, detail_y + 34, 18, kHint);

    /* Shared controls legend — always visible. */
    const int legend_h = 108;
    int ly = sh - legend_h - 28;
    DrawRectangle(40, ly, sw - 80, legend_h, (Color){16, 15, 18, 250});
    DrawRectangleLinesEx((Rectangle){40.0f, (float)ly, (float)(sw - 80), (float)legend_h}, 1.5f,
                         (Color){70, 62, 54, 255});

    DrawText("SELECT  Left/Right · A/D · 1–4  |  D-pad · LB/RB", 60, ly + 12, 18, kHint);
    DrawText("CONFIRM  Enter · Space · J  |  A button", 60, ly + 38, 18, kEmberHot);
    DrawText("SHATTER RIVAL  Delete / Backspace  (wipe what it learned)", 60, ly + 64, 18,
             (Color){255, 140, 120, 230});
    const char *fight_kb =
        "KEYBOARD  WASD | Shift | J/K/L | Space | soft aim";
    const char *fight_pad =
        "GAMEPAD  L-move | R-aim | RB dash | A/B/X/Y";
    int flw = MeasureText(fight_kb, 15);
    DrawText(fight_kb, sw - 60 - flw, ly + 28, 15, kHint);
    flw = MeasureText(fight_pad, 15);
    DrawText(fight_pad, sw - 60 - flw, ly + 52, 15, Fade(kEmberHot, 0.9f));

    if (s_confirm_pending && s_confirm_flash > 0.0f) {
        float t = s_confirm_flash / 0.14f;
        if (t < 0.0f) {
            t = 0.0f;
        }
        if (t > 1.0f) {
            t = 1.0f;
        }
        unsigned char a = (unsigned char)(180.0f * t);
        DrawRectangle(0, 0, sw, sh, (Color){255, 200, 140, a});
    }
}
