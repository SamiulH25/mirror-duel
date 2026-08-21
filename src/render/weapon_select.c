#include "render/weapon_select.h"
#include "render/ui.h"

#include "audio/audio.h"
#include "core/mastery.h"
#include "core/profile.h"
#include "core/settings.h"
#include "fight/fight.h"
#include "fight/input.h"
#include "render/arena_select.h"
#include "rival/rival.h"
#include "riftrun/riftrun.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>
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
static const Color kMercury = {90, 200, 220, 230};
static const Color kMercuryHot = {140, 230, 245, 255};

/* Tiny mercury diamond — Armory nick after beating APEX with this arm. */
static void md_weapon_select_draw_nick(int cx, int cy, float scale, float alpha)
{
    if (alpha <= 0.02f || scale <= 0.01f) {
        return;
    }
    float s = scale;
    Vector2 top = {(float)cx, (float)cy - 5.0f * s};
    Vector2 right = {(float)cx + 4.0f * s, (float)cy};
    Vector2 bot = {(float)cx, (float)cy + 5.0f * s};
    Vector2 left = {(float)cx - 4.0f * s, (float)cy};
    Color merc = Fade(kMercuryHot, alpha);
    Color soft = Fade(kMercury, alpha * 0.55f);
    DrawLineEx(top, right, 1.4f * s, merc);
    DrawLineEx(right, bot, 1.4f * s, merc);
    DrawLineEx(bot, left, 1.4f * s, merc);
    DrawLineEx(left, top, 1.4f * s, merc);
    DrawLineEx(top, bot, 1.0f * s, soft);
}

/* Brief flash before transitioning into the fight. */
static float s_confirm_flash = 0.0f;
static bool s_confirm_pending = false;
static float s_shatter_flash = 0.0f;

static const MdWeaponSelectCopy *md_weapon_select_copy(int index)
{
    if (index < 0 || index >= MD_WEAPON_COUNT) {
        return &kWeaponCopy[0];
    }
    return &kWeaponCopy[index];
}

static MdWeaponId md_weapon_select_clamp_id(int cursor)
{
    if (cursor < 0 || cursor >= MD_WEAPON_COUNT) {
        return MD_WEAPON_EMBER_BLADES;
    }
    return (MdWeaponId)cursor;
}

static void md_weapon_select_apply_and_start(MdGame *game)
{
    MdWeaponSelectState *ws = &game->weapon_select;
    MdWeaponId player_id = md_weapon_select_clamp_id(ws->cursor);
    ws->cursor = (int)player_id;

    MdWeaponId rival_id = player_id;
    if (ws->asymmetric) {
        rival_id = md_weapon_select_clamp_id(ws->rival_cursor);
        ws->rival_cursor = (int)rival_id;
    }

    ws->confirmed = true;
    /* Fresh loadout always fights the live rival — clear past-self freeze. */
    md_rival_set_frozen(false);
    game->fight.frozen_rival = false;
    game->fight.selected_weapon = player_id;
    game->fight.rival_weapon = rival_id;
    game->fight.asymmetric_weapons = ws->asymmetric;
    md_settings_apply_to_fight(&game->settings, &game->fight);
    /* Keep weapons; pit pick is next — unless Rift Run armory. */
    game->fight.selected_weapon = player_id;
    game->fight.rival_weapon = rival_id;
    game->fight.asymmetric_weapons = ws->asymmetric;
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_PLAYER], player_id);
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_RIVAL], rival_id);
    if (game->riftrun.pending_armory) {
        game->riftrun.pending_armory = false;
        md_riftrun_begin(game, player_id);
        s_confirm_flash = 0.0f;
        s_confirm_pending = false;
        return;
    }
    md_arena_select_init(game);
    game->scene = MD_SCENE_ARENA_SELECT;

    s_confirm_flash = 0.0f;
    s_confirm_pending = false;
}

static bool md_weapon_select_toggle_asymmetric(void)
{
    if (IsKeyPressed(KEY_T)) {
        return true;
    }
    if (md_input_gamepad_connected() &&
        IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) {
        return true;
    }
    return false;
}

/* Step back from rival pick → your pick (Tab / gamepad B). Backspace is Shatter. */
static bool md_weapon_select_step_back(void)
{
    if (IsKeyPressed(KEY_TAB)) {
        return true;
    }
    if (md_input_gamepad_connected() &&
        IsGamepadButtonPressed(0, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
        return true;
    }
    return false;
}

void md_weapon_select_init(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    game->weapon_select.cursor = 0;
    game->weapon_select.rival_cursor = 0;
    game->weapon_select.focus = 0;
    game->weapon_select.asymmetric = false;
    game->weapon_select.confirmed = false;
    md_rival_set_frozen(false);
    game->fight.frozen_rival = false;
    s_confirm_flash = 0.0f;
    s_confirm_pending = false;
    s_shatter_flash = 0.0f;
}

void md_weapon_select_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    MdWeaponSelectState *ws = &game->weapon_select;

    if (s_shatter_flash > 0.0f) {
        s_shatter_flash -= GetFrameTime();
        if (s_shatter_flash < 0.0f) {
            s_shatter_flash = 0.0f;
        }
    }

    /* Brief pulse when Shatter is pressed (game.c owns the wipe). */
    if (!game->riftrun.pending_armory &&
        (IsKeyPressed(KEY_DELETE) || IsKeyPressed(KEY_BACKSPACE) ||
         (md_input_gamepad_connected() &&
          IsGamepadButtonPressed(0, GAMEPAD_BUTTON_MIDDLE_RIGHT)))) {
        s_shatter_flash = 0.45f;
    }
    if (s_confirm_pending) {
        s_confirm_flash -= GetFrameTime();
        if (s_confirm_flash <= 0.0f) {
            md_weapon_select_apply_and_start(game);
        }
        return;
    }

    if (!game->riftrun.pending_armory && md_weapon_select_toggle_asymmetric()) {
        ws->asymmetric = !ws->asymmetric;
        ws->focus = 0;
        if (!ws->asymmetric) {
            ws->rival_cursor = ws->cursor;
        }
        md_audio_play(MD_SFX_UI_MOVE);
    }
    if (game->riftrun.pending_armory) {
        ws->asymmetric = false;
        ws->focus = 0;
    }

    if (ws->asymmetric && ws->focus == 1 && md_weapon_select_step_back()) {
        ws->focus = 0;
        md_audio_play(MD_SFX_UI_MOVE);
        return;
    }

    int *active = &ws->cursor;
    if (ws->asymmetric && ws->focus == 1) {
        active = &ws->rival_cursor;
    }
    int cursor = *active;
    if (md_input_menu_navigate(&cursor, MD_WEAPON_COUNT, 2)) {
        md_audio_play(MD_SFX_UI_MOVE);
    }
    *active = cursor;

    if (md_input_menu_confirm()) {
        if (ws->asymmetric && ws->focus == 0) {
            ws->focus = 1;
            md_audio_play(MD_SFX_UI_CONFIRM);
            return;
        }
        s_confirm_pending = true;
        s_confirm_flash = 0.14f;
        md_audio_play(MD_SFX_UI_CONFIRM);
    }
}

void md_weapon_select_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }

    const MdWeaponSelectState *ws = &game->weapon_select;
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const bool asym = ws->asymmetric;
    const int focus = asym ? ws->focus : 0;
    const int active_cursor = (focus == 1) ? ws->rival_cursor : ws->cursor;
    const MdWeaponSelectCopy *sel = md_weapon_select_copy(active_cursor);
    const float t = (float)GetTime();
    const float pulse = 0.5f + 0.5f * sinf(t * 2.4f);
    const float ember_line = 0.55f + 0.45f * sinf(t * 3.1f);
    const Color accent = (focus == 1) ? kMercury : kEmber;
    const Color accent_hot = (focus == 1) ? kMercuryHot : kEmberHot;

    int awakening = game->fight.rival_awakening;
    {
        int live = md_rival_awakening();
        if (live >= 0) {
            awakening = live;
        }
    }
    MdLegendStage legend = md_profile_legend(&game->profile);
    const char *legend_name = md_legend_name(legend);
    const char *awake_name = md_awakening_title(awakening);

    /* Full-screen dark overlay — Obsidian Rift panel. */
    DrawRectangle(0, 0, sw, sh, kPanelBg);
    DrawRectangleLinesEx((Rectangle){18.0f, 18.0f, (float)(sw - 36), (float)(sh - 36)}, 2.0f,
                         kPanelEdge);

    /* Soft vignette corners via edge bars. */
    DrawRectangle(0, 0, sw, 8, Fade(kEmber, 0.12f + 0.06f * pulse));
    DrawRectangle(0, sh - 8, sw, 8, Fade(kMercury, 0.10f + 0.05f * pulse));

    /* Brand + title stack. */
    const char *brand = "MIRROR DUEL";
    int brand_sz = 18;
    md_ui_text(brand, (sw - md_ui_measure(brand, brand_sz)) / 2, 28, brand_sz, Fade(kMuted, 0.85f));

    const char *title = (focus == 1) ? "ARM THE RIVAL" : "CHOOSE YOUR ARM";
    int title_size = 48;
    int tw = md_ui_measure(title, title_size);
    int title_x = (sw - tw) / 2;
    int title_y = 52;
    DrawRectangle(title_x, title_y + title_size + 6, tw, 3, Fade(accent, 0.35f + 0.45f * ember_line));
    DrawRectangle(title_x + (int)(tw * 0.15f), title_y + title_size + 6,
                  (int)(tw * 0.70f), 3, Fade(accent_hot, 0.55f + 0.40f * ember_line));
    md_ui_text(title, title_x + 1, title_y + 1, title_size, Fade(BLACK, 0.45f));
    md_ui_text(title, title_x, title_y, title_size, kTitle);

    const char *subtitle =
        asym ? "Asymmetric kits — you first, then the rival's arm"
             : "Mirrored loadout — rival takes the same arm";
    md_ui_text(subtitle, (sw - md_ui_measure(subtitle, 18)) / 2, 118, 18, kMuted);
    /* Quiet rule under the subtitle — separates brand stack from kit chips. */
    DrawRectangle(sw / 2 - 120, 140, 240, 1, Fade(accent, 0.22f + 0.18f * pulse));

    /* YOU / MIRROR|RIVAL kit chips + optional asymmetric badge. */
    {
        const MdWeaponSelectCopy *you = md_weapon_select_copy(ws->cursor);
        const MdWeaponSelectCopy *kit =
            md_weapon_select_copy(asym ? ws->rival_cursor : ws->cursor);
        const char *kit_label = asym ? "RIVAL" : "MIRROR";

        char you_buf[64];
        char kit_buf[64];
        snprintf(you_buf, sizeof(you_buf), "YOU  ·  %s", you->name);
        snprintf(kit_buf, sizeof(kit_buf), "%s  ·  %s", kit_label, kit->name);

        int you_w = md_ui_measure(you_buf, 16) + 24;
        int kit_w = md_ui_measure(kit_buf, 16) + 24;
        int gap = 16;
        int row_w = you_w + gap + kit_w;
        if (asym) {
            row_w += gap + md_ui_measure("ASYMMETRIC", 16) + 24;
        }
        int row_x = (sw - row_w) / 2;
        int row_y = 142;

        Color you_edge = (focus == 0) ? Fade(kEmber, 0.70f + 0.25f * pulse) : Fade(kEmber, 0.35f);
        Color kit_edge = (focus == 1) ? Fade(kMercury, 0.70f + 0.25f * pulse)
                                      : Fade(kMercury, 0.35f);

        DrawRectangle(row_x, row_y, you_w, 26, (Color){22, 18, 16, 230});
        DrawRectangleLinesEx((Rectangle){(float)row_x, (float)row_y, (float)you_w, 26.0f}, 1.0f,
                             you_edge);
        md_ui_text(you_buf, row_x + 12, row_y + 5, 16, (focus == 0) ? kEmberHot : kMuted);

        int kit_x = row_x + you_w + gap;
        DrawRectangle(kit_x, row_y, kit_w, 26, (Color){16, 20, 24, 230});
        DrawRectangleLinesEx((Rectangle){(float)kit_x, (float)row_y, (float)kit_w, 26.0f}, 1.0f,
                             kit_edge);
        md_ui_text(kit_buf, kit_x + 12, row_y + 5, 16, (focus == 1) ? kMercuryHot : kMuted);

        if (asym) {
            int badge_x = kit_x + kit_w + gap;
            int badge_w = md_ui_measure("ASYMMETRIC", 16) + 24;
            DrawRectangle(badge_x, row_y, badge_w, 26, (Color){28, 22, 18, 235});
            DrawRectangleLinesEx(
                (Rectangle){(float)badge_x, (float)row_y, (float)badge_w, 26.0f}, 1.0f,
                Fade(kEmberHot, 0.55f + 0.30f * pulse));
            md_ui_text("ASYMMETRIC", badge_x + 12, row_y + 5, 16, kEmberHot);
        }
    }

    /* Ember Legend + Rival Awakening chips — diegetic titles, not meters. */
    {
        const char *leg_prefix = "LEGEND  ·  ";
        const char *aw_prefix = "AWAKENING  ·  ";
        int leg_w = md_ui_measure(leg_prefix, 16) + md_ui_measure(legend_name, 16) + 28;
        int aw_w = md_ui_measure(aw_prefix, 16) + md_ui_measure(awake_name, 16) + 28;
        int gap = 14;
        int row_w = leg_w + gap + aw_w;
        int chip_x = (sw - row_w) / 2;
        int chip_y = 174;

        DrawRectangle(chip_x, chip_y, leg_w, 26, (Color){24, 18, 14, 230});
        DrawRectangleLinesEx((Rectangle){(float)chip_x, (float)chip_y, (float)leg_w, 26.0f}, 1.0f,
                             Fade(kEmber, 0.55f + 0.25f * pulse));
        md_ui_text(leg_prefix, chip_x + 12, chip_y + 5, 16, kMuted);
        md_ui_text(legend_name, chip_x + 12 + md_ui_measure(leg_prefix, 16), chip_y + 5, 16, kEmberHot);

        int aw_x = chip_x + leg_w + gap;
        DrawRectangle(aw_x, chip_y, aw_w, 26, (Color){18, 22, 26, 230});
        DrawRectangleLinesEx((Rectangle){(float)aw_x, (float)chip_y, (float)aw_w, 26.0f}, 1.0f,
                             Fade(kMercury, 0.55f + 0.25f * pulse));
        md_ui_text(aw_prefix, aw_x + 12, chip_y + 5, 16, kMuted);
        md_ui_text(awake_name, aw_x + 12 + md_ui_measure(aw_prefix, 16), chip_y + 5, 16, kMercury);
    }

    {
        const char *past_hint = "After a match · F / pad X rematches a frozen past self";
        md_ui_text(past_hint, (sw - md_ui_measure(past_hint, 14)) / 2, 202, 14, Fade(kMercury, 0.80f));
    }

    /* 2x2 card grid. */
    const int cols = 2;
    const int rows = 2;
    const int card_w = 420;
    const int card_h = 140;
    const int gap_x = 28;
    const int gap_y = 20;
    const int grid_w = cols * card_w + (cols - 1) * gap_x;
    const int grid_h = rows * card_h + (rows - 1) * gap_y;
    const int origin_x = (sw - grid_w) / 2;
    const int origin_y = 220;

    for (int i = 0; i < MD_WEAPON_COUNT; i++) {
        int col = i % cols;
        int row = i / cols;
        int x = origin_x + col * (card_w + gap_x);
        int y = origin_y + row * (card_h + gap_y);
        bool hot = (i == active_cursor);
        bool you_pick = (i == ws->cursor);
        bool rival_pick = asym && (i == ws->rival_cursor);
        const MdWeaponSelectCopy *copy = md_weapon_select_copy(i);

        int lift = hot ? (int)(2.0f + 2.0f * pulse) : 0;
        y -= lift;

        DrawRectangle(x, y, card_w, card_h, hot ? (Color){28, 24, 22, 250} : kCardBg);
        DrawRectangleLinesEx((Rectangle){(float)x, (float)y, (float)card_w, (float)card_h},
                             hot ? 3.5f : 1.5f, hot ? accent : kCardIdle);

        if (hot) {
            DrawRectangleLinesEx(
                (Rectangle){(float)(x - 3), (float)(y - 3), (float)(card_w + 6), (float)(card_h + 6)},
                1.0f, Fade(accent_hot, 0.25f + 0.35f * pulse));
            DrawRectangle(x, y, 8, card_h, accent);
            float sweep = fmodf(t * 0.55f, 1.0f);
            int line_x = x + 8 + (int)((float)(card_w - 16) * sweep);
            DrawRectangle(line_x, y + 2, 48, 4, Fade(accent_hot, 0.55f + 0.40f * ember_line));
            DrawRectangle(x + 8, y, card_w - 8, 3, Fade(accent, 0.40f + 0.35f * pulse));
            DrawRectangle(x + 8, y + 3, card_w - 8, card_h - 3, Fade(accent, 0.06f + 0.04f * pulse));
        }

        char index_label[4];
        index_label[0] = (char)('1' + i);
        index_label[1] = '\0';
        md_ui_text(index_label, x + 24, y + 14, 22, hot ? accent_hot : kMuted);
        md_ui_text(copy->name, x + 54, y + 14, 26, hot ? accent_hot : kCardText);

        /* Mastery title under the arm name — diegetic, no XP chrome. */
        {
            const char *title = md_mastery_title((MdWeaponId)i, &game->profile);
            md_ui_text(title, x + 54, y + 42, 15, hot ? Fade(kEmberHot, 0.88f) : Fade(kMuted, 0.80f));
        }
        md_ui_text(copy->tagline, x + 24, y + 64, 16, kMuted);
        md_ui_text(copy->controls_hint, x + 24, y + 98, 14, hot ? kHint : Fade(kHint, 0.65f));

        /* Mercury nick — subtle mark when this arm has beaten APEX. */
        if (md_mastery_has_apex_nick(&game->profile, (MdWeaponId)i)) {
            float nick_a = hot ? (0.70f + 0.25f * pulse) : 0.45f;
            md_weapon_select_draw_nick(x + card_w - 26, y + card_h - 22, hot ? 1.15f : 0.95f,
                                      nick_a);
        }

        /* Locked picks when choosing the other kit. */
        if (asym && !hot) {
            if (you_pick && focus == 1) {
                md_ui_text("YOU", x + card_w - 52, y + 16, 14, Fade(kEmber, 0.85f));
            }
            if (rival_pick && focus == 0) {
                md_ui_text("RIVAL", x + card_w - 68, y + 16, 14, Fade(kMercury, 0.85f));
            }
        }
    }

    /* Selected detail strip — arm name + mastery title. */
    int detail_y = origin_y + grid_h + 16;
    md_ui_text(sel->name, (sw - md_ui_measure(sel->name, 24)) / 2, detail_y, 24, accent_hot);
    {
        MdWeaponId sel_id = md_weapon_select_clamp_id(active_cursor);
        const char *title = md_mastery_title(sel_id, &game->profile);
        int title_sz = 18;
        int title_x = (sw - md_ui_measure(title, title_sz)) / 2;
        md_ui_text(title, title_x, detail_y + 28, title_sz, Fade(kEmberHot, 0.90f));
        if (md_mastery_has_apex_nick(&game->profile, sel_id)) {
            md_weapon_select_draw_nick(title_x - 18, detail_y + 36, 1.0f,
                                      0.55f + 0.30f * pulse);
        }
    }
    md_ui_text(sel->tagline, (sw - md_ui_measure(sel->tagline, 16)) / 2, detail_y + 52, 16, Fade(kHint, 0.92f));

    /* Slim footer — armory actions only (fight binds live on Controls / combat HUD). */
    const int footer_h = 56;
    int ly = sh - footer_h - 16;
    DrawRectangle(40, ly, sw - 80, footer_h, (Color){16, 15, 18, 230});
    DrawRectangleLinesEx((Rectangle){40.0f, (float)ly, (float)(sw - 80), (float)footer_h}, 1.0f,
                         (Color){55, 50, 46, 220});

    md_ui_text("Enter · A  confirm", 56, ly + 10, 16, accent_hot);
    if (game->riftrun.pending_armory) {
        md_ui_text("Rift Run armory — your arm only", 56, ly + 30, 15, Fade(kEmberHot, 0.88f));
        md_ui_text("Esc · cancel run", sw / 2 - md_ui_measure("Esc · cancel run", 15) / 2, ly + 10, 15, Fade(kMuted, 0.95f));
        md_ui_text("C · Controls", sw / 2 - md_ui_measure("C · Controls", 15) / 2, ly + 30, 15, Fade(kMuted, 0.90f));
    } else {
        md_ui_text("T · LB  asymmetric", 56, ly + 30, 15, Fade(kEmberHot, 0.88f));
        md_ui_text("Esc · Hub", sw / 2 - md_ui_measure("Esc · Hub", 15) / 2, ly + 10, 15, Fade(kMuted, 0.95f));
        {
            /* Wager the Edge — armed state reads hot on the footer. */
            const char *wtxt = game->profile.wager_armed ? "W · stake ARMED" : "W · stake ember";
            Color wcol = game->profile.wager_armed ? (Color){255, 190, 90, 255}
                                                   : Fade(kEmberHot, 0.75f);
            md_ui_text(wtxt, sw - 56 - md_ui_measure(wtxt, 15), ly + 38, 14, wcol);
        }
        md_ui_text("C · Controls", sw / 2 - md_ui_measure("C · Controls", 15) / 2, ly + 30, 15, Fade(kMuted, 0.90f));

        {
            Color shatter_c = (Color){255, 140, 120, 220};
            if (s_shatter_flash > 0.0f) {
                float sf = s_shatter_flash / 0.45f;
                shatter_c = (Color){255, (unsigned char)(180.0f + 40.0f * sf),
                                    (unsigned char)(160.0f + 40.0f * sf), 255};
                DrawRectangle(sw - 280, ly + 6, 220, footer_h - 12,
                              Fade((Color){80, 20, 18, 255}, 0.35f * sf));
            }
            const char *shatter = "Del · Shatter";
            md_ui_text(shatter, sw - 56 - md_ui_measure(shatter, 15), ly + 20, 15, shatter_c);
        }
    }

    if (s_confirm_pending && s_confirm_flash > 0.0f) {
        float ft = s_confirm_flash / 0.14f;
        if (ft < 0.0f) {
            ft = 0.0f;
        }
        if (ft > 1.0f) {
            ft = 1.0f;
        }
        unsigned char a = (unsigned char)(180.0f * ft);
        DrawRectangle(0, 0, sw, sh, (Color){255, 200, 140, a});
    }
}
