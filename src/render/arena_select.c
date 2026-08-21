#include "render/arena_select.h"
#include "render/ui.h"

#include "arena/arena_def.h"
#include "audio/audio.h"
#include "core/settings.h"
#include "fight/fight.h"
#include "fight/input.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>

/* cursor: 0..ARENA_COUNT-1 = pits, ARENA_COUNT = Rift's Choice */
#define MD_ARENA_SELECT_RIFT (MD_ARENA_COUNT)

static const Color kPanelBg = {10, 11, 14, 235};
static const Color kPanelEdge = {48, 44, 40, 255};
static const Color kTitle = {235, 225, 210, 255};
static const Color kMuted = {150, 145, 138, 220};
static const Color kHint = {170, 160, 148, 210};
static const Color kEmber = {255, 120, 50, 255};
static const Color kEmberHot = {255, 175, 90, 255};
static const Color kMercury = {70, 200, 220, 255};
static const Color kMercuryHot = {120, 230, 245, 255};

static float s_flash = 0.0f;

static int md_arena_select_pick_random(void)
{
    return GetRandomValue(0, MD_ARENA_COUNT - 1);
}

static void md_arena_select_start_fight(MdGame *game, MdArenaId arena)
{
    game->fight.arena_id = (int)md_arena_clamp_id((int)arena);
    game->last_arena_id = game->fight.arena_id;
    game->arena_select.confirmed = true;

    md_settings_apply_to_fight(&game->settings, &game->fight);
    md_fight_reset_match(&game->fight);
    game->fight.arena_id = (int)md_arena_clamp_id((int)arena);
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_PLAYER], game->fight.selected_weapon);
    md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_RIVAL], game->fight.rival_weapon);
    game->scene = MD_SCENE_FIGHT;
    s_flash = 0.0f;
}

void md_arena_select_init(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->arena_select.cursor = game->last_arena_id;
    if (game->arena_select.cursor < 0 || game->arena_select.cursor > MD_ARENA_SELECT_RIFT) {
        game->arena_select.cursor = 0;
    }
    game->arena_select.rifts_choice = false;
    game->arena_select.confirmed = false;
    s_flash = 0.0f;
}

void md_arena_select_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    MdArenaSelectState *as = &game->arena_select;
    int max_count = MD_ARENA_SELECT_RIFT + 1; /* pits + Rift's Choice */

    if (md_input_menu_navigate(&as->cursor, max_count, 1)) {
        md_audio_play(MD_SFX_UI_MOVE);
    }

    as->rifts_choice = (as->cursor == MD_ARENA_SELECT_RIFT);

    if (md_input_menu_confirm()) {
        MdArenaId pick;
        if (as->rifts_choice) {
            pick = (MdArenaId)md_arena_select_pick_random();
        } else {
            pick = md_arena_clamp_id(as->cursor);
        }
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_arena_select_start_fight(game, pick);
        return;
    }

    /* Back / B → arms. Esc → Hub is owned by game.c — do not handle here. */
    if (md_input_menu_back()) {
        md_audio_play(MD_SFX_UI_MOVE);
        game->scene = MD_SCENE_WEAPON_SELECT;
    }

    if (s_flash > 0.0f) {
        s_flash -= GetFrameTime();
    }
}

void md_arena_select_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    const MdArenaSelectState *as = &game->arena_select;
    const int sw = GetScreenWidth();
    const int sh = GetScreenHeight();
    const float t = (float)GetTime();
    const float pulse = 0.5f + 0.5f * sinf(t * 2.4f);
    const float ember_line = 0.55f + 0.45f * sinf(t * 3.1f);

    DrawRectangle(0, 0, sw, sh, kPanelBg);
    DrawRectangleLinesEx((Rectangle){18.0f, 18.0f, (float)(sw - 36), (float)(sh - 36)}, 2.0f,
                         kPanelEdge);
    DrawRectangle(0, 0, sw, 8, Fade(kEmber, 0.12f + 0.06f * pulse));
    DrawRectangle(0, sh - 8, sw, 8, Fade(kMercury, 0.10f + 0.05f * pulse));

    const char *brand = "MIRROR DUEL";
    md_ui_text(brand, (sw - md_ui_measure(brand, 18)) / 2, 28, 18, Fade(kMuted, 0.85f));

    const char *title = "CHOOSE YOUR PIT";
    int title_size = 48;
    int tw = md_ui_measure(title, title_size);
    int title_x = (sw - tw) / 2;
    int title_y = 52;
    DrawRectangle(title_x, title_y + title_size + 6, tw, 3, Fade(kEmber, 0.35f + 0.45f * ember_line));
    DrawRectangle(title_x + (int)(tw * 0.15f), title_y + title_size + 6, (int)(tw * 0.70f), 3,
                  Fade(kEmberHot, 0.55f + 0.40f * ember_line));
    md_ui_text(title, title_x + 1, title_y + 1, title_size, Fade(BLACK, 0.45f));
    md_ui_text(title, title_x, title_y, title_size, kTitle);

    const char *subtitle = "The floor changes the duel — pick the wound";
    md_ui_text(subtitle, (sw - md_ui_measure(subtitle, 18)) / 2, 118, 18, kMuted);

    /* Arms chip — what you already locked in the armory. */
    {
        const char *arm_name = "Arm";
        MdWeaponId wid = game->fight.selected_weapon;
        if ((int)wid >= 0 && (int)wid < MD_WEAPON_COUNT) {
            static const char *wn[MD_WEAPON_COUNT] = {
                "Ember Blades", "Rift Glaive", "Cinder Bow", "Mercury Shield"
            };
            arm_name = wn[wid];
        }
        char chip[96];
        snprintf(chip, sizeof(chip), "ARMS  ·  %s", arm_name);
        int cw = md_ui_measure(chip, 16) + 28;
        int cx = (sw - cw) / 2;
        int cy = 148;
        DrawRectangle(cx, cy, cw, 26, (Color){22, 18, 16, 230});
        DrawRectangleLinesEx((Rectangle){(float)cx, (float)cy, (float)cw, 26.0f}, 1.0f,
                             Fade(kEmber, 0.50f + 0.25f * pulse));
        md_ui_text(chip, cx + 14, cy + 5, 16, kEmberHot);
    }

    /* Vertical pit list — compact rows when 6 pits + Rift won't fit 720p. */
    {
        const char *sec = "PITS";
        int sx = (sw - md_ui_measure(sec, 14)) / 2;
        md_ui_text(sec, sx, 178, 14, Fade(kMuted, 0.90f));
        DrawRectangle(sx - 40, 186, 28, 1, Fade(kEmber, 0.35f));
        DrawRectangle(sx + md_ui_measure(sec, 14) + 12, 186, 28, 1, Fade(kMercury, 0.35f));
    }
    int list_y = 196;
    int list_bottom = sh - 88;
    int avail = list_bottom - list_y;
    int row_h = 72;
    int list_h = MD_ARENA_COUNT * row_h + row_h + 12; /* pits + rift + gap */
    if (list_h > avail && avail > 200) {
        row_h = (avail - 12) / (MD_ARENA_COUNT + 1);
        if (row_h > 72) {
            row_h = 72;
        }
        if (row_h < 48) {
            row_h = 48;
        }
        list_h = MD_ARENA_COUNT * row_h + row_h + 12;
    }
    if (list_y + list_h > list_bottom) {
        list_y = list_bottom - list_h;
        if (list_y < 170) {
            list_y = 170;
        }
    }

    const int row_body = row_h - ((row_h >= 64) ? 10 : 8);
    const int name_sz = (row_h >= 64) ? 24 : 20;
    const int tag_sz = (row_h >= 64) ? 16 : 14;
    const int name_off = (row_h >= 64) ? 12 : 6;
    const int tag_off = (row_h >= 64) ? 40 : 26;

    const int row_w = (sw > 900) ? 640 : (sw - 96);
    const int row_x = (sw - row_w) / 2;

    for (int i = 0; i < MD_ARENA_COUNT; ++i) {
        const MdArenaDef *d = md_arena_get((MdArenaId)i);
        bool sel = (as->cursor == i);
        int y = list_y + i * row_h;
        int lift = sel ? (int)(1.0f + 1.5f * pulse) : 0;
        y -= lift;

        /* Accent strip: Twin Moats dual warm/cool, Shard Garden mercury-lean. */
        Color edge = (Color){42, 38, 36, 200};
        Color sel_edge = Fade(kEmber, 0.75f + 0.25f * pulse);
        Color bar = kEmber;
        Color bar_hi = Fade(kEmberHot, 0.40f + 0.35f * pulse);
        if (i == (int)MD_ARENA_TWIN_MOATS) {
            edge = (Color){48, 40, 38, 210};
            sel_edge = Fade(kEmberHot, 0.55f + 0.20f * pulse);
            bar = (Color){255, 140, 70, 255};
            bar_hi = Fade(kMercury, 0.35f + 0.30f * pulse);
        } else if (i == (int)MD_ARENA_SHARD_GARDEN) {
            edge = (Color){36, 44, 48, 210};
            sel_edge = Fade(kMercury, 0.70f + 0.25f * pulse);
            bar = kMercury;
            bar_hi = Fade(kMercuryHot, 0.40f + 0.35f * pulse);
        }

        DrawRectangle(row_x, y, row_w, row_body, sel ? (Color){28, 24, 22, 250} : (Color){16, 15, 18, 230});
        DrawRectangleLinesEx((Rectangle){(float)row_x, (float)y, (float)row_w, (float)row_body},
                             sel ? 2.5f : 1.0f, sel ? sel_edge : edge);
        if (sel) {
            DrawRectangle(row_x, y, 6, row_body, bar);
            DrawRectangle(row_x + 6, y, row_w - 6, 2, bar_hi);
        }

        char idx[4];
        idx[0] = (char)('1' + i);
        idx[1] = '\0';
        Color name_c = sel ? ((i == (int)MD_ARENA_SHARD_GARDEN) ? kMercuryHot : kEmberHot) : kTitle;
        Color tag_c = sel ? kHint : Fade(kMuted, 0.90f);
        md_ui_text(idx, row_x + 20, y + name_off, 20, sel ? name_c : kMuted);
        md_ui_text(d->name, row_x + 48, y + name_off, name_sz, name_c);
        md_ui_text(d->tagline, row_x + 48, y + tag_off, tag_sz, tag_c);
    }

    /* Rift's Choice — mercury accent, set apart. */
    {
        bool rift_sel = (as->cursor == MD_ARENA_SELECT_RIFT);
        int y = list_y + MD_ARENA_COUNT * row_h + 8;
        int lift = rift_sel ? (int)(1.0f + 1.5f * pulse) : 0;
        y -= lift;

        DrawRectangle(row_x, y, row_w, row_body,
                      rift_sel ? (Color){16, 22, 26, 250} : (Color){14, 16, 20, 230});
        DrawRectangleLinesEx((Rectangle){(float)row_x, (float)y, (float)row_w, (float)row_body},
                             rift_sel ? 2.5f : 1.0f,
                             rift_sel ? Fade(kMercury, 0.75f + 0.25f * pulse)
                                      : (Color){36, 44, 48, 200});
        if (rift_sel) {
            DrawRectangle(row_x, y, 6, row_body, kMercury);
            DrawRectangle(row_x + 6, y, row_w - 6, 2, Fade(kMercuryHot, 0.40f + 0.35f * pulse));
        }

        Color name_c = rift_sel ? kMercuryHot : (Color){180, 200, 210, 230};
        Color tag_c = rift_sel ? Fade(kMercury, 0.90f) : Fade(kMuted, 0.85f);
        md_ui_text("?", row_x + 22, y + name_off, 22, rift_sel ? kMercuryHot : kMuted);
        md_ui_text("Rift's Choice", row_x + 48, y + name_off, name_sz, name_c);
        md_ui_text("The mirror picks the wound.", row_x + 48, y + tag_off, tag_sz, tag_c);
    }

    /* Selected detail whisper. */
    {
        const char *detail_name;
        const char *detail_tag;
        Color accent = kEmberHot;
        if (as->cursor == MD_ARENA_SELECT_RIFT) {
            detail_name = "Rift's Choice";
            detail_tag = "Any of the six pits — chance decides";
            accent = kMercuryHot;
        } else {
            const MdArenaDef *d = md_arena_get(md_arena_clamp_id(as->cursor));
            detail_name = d->name;
            detail_tag = d->tagline;
            if (as->cursor == (int)MD_ARENA_SHARD_GARDEN) {
                accent = kMercuryHot;
            } else if (as->cursor == (int)MD_ARENA_TWIN_MOATS) {
                accent = kEmberHot;
            }
        }
        int dy = list_bottom - 8;
        if (dy < list_y + list_h + 4) {
            dy = list_y + list_h + 4;
        }
        md_ui_text(detail_name, (sw - md_ui_measure(detail_name, 22)) / 2, dy, 22, accent);
        md_ui_text(detail_tag, (sw - md_ui_measure(detail_tag, 15)) / 2, dy + 26, 15, Fade(kHint, 0.85f));
    }

    /* Footer — confirm fight, back to arms; Esc·Hub matches armory. */
    const int footer_h = 56;
    int ly = sh - footer_h - 16;
    DrawRectangle(40, ly, sw - 80, footer_h, (Color){16, 15, 18, 230});
    DrawRectangleLinesEx((Rectangle){40.0f, (float)ly, (float)(sw - 80), (float)footer_h}, 1.0f,
                         (Color){55, 50, 46, 220});

    md_ui_text("Enter · A  enter the pit", 56, ly + 10, 16, kEmberHot);
    md_ui_text("Back · B  return to arms", 56, ly + 30, 15, Fade(kEmberHot, 0.88f));
    md_ui_text("Esc · Hub", sw / 2 - md_ui_measure("Esc · Hub", 15) / 2, ly + 18, 15, Fade(kMuted, 0.95f));
}
