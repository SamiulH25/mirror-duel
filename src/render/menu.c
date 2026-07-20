#include "render/menu.h"

#include "audio/audio.h"
#include "core/profile.h"
#include "fight/fight.h"
#include "fight/input.h"
#include "render/controls.h"
#include "render/weapon_select.h"
#include "rival/rival.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* Obsidian Rift hub palette */
static const Color kEmber = {255, 130, 55, 255};
static const Color kEmberHot = {255, 190, 90, 255};
static const Color kMercury = {80, 210, 230, 255};
static const Color kMercurySoft = {140, 220, 235, 255};
static const Color kStone = {170, 165, 158, 255};
static const Color kStoneDim = {110, 108, 104, 255};
static float md_menu_boot_alpha(float boot_timer, float boot_span)
{
    if (boot_span < 0.05f) {
        boot_span = 0.05f;
    }
    float elapsed = boot_span - boot_timer;
    if (elapsed < 0.0f) {
        elapsed = 0.0f;
    }
    /* Rise quickly, hold, soft settle into hub. */
    float rise = elapsed / 0.45f;
    if (rise > 1.0f) {
        rise = 1.0f;
    }
    float fade_out = 1.0f;
    if (boot_timer < 0.35f) {
        fade_out = boot_timer / 0.35f;
        if (fade_out < 0.0f) {
            fade_out = 0.0f;
        }
    }
    float a = rise * fade_out;
    /* Ease */
    a = a * a * (3.0f - 2.0f * a);
    return a;
}

static void md_menu_draw_brand_split(int cx, int y, int size, float alpha)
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

    Color ember = Fade(kEmberHot, alpha);
    Color merc = Fade(kMercurySoft, alpha);
    Color glow_e = Fade(kEmber, alpha * 0.35f);
    Color glow_m = Fade(kMercury, alpha * 0.30f);

    /* Soft ember / mercury bloom behind the wordmark */
    DrawText(left, x - 2, y + 2, size, glow_e);
    DrawText(right, x + lw + 2, y + 2, size, glow_m);
    DrawText(left, x, y, size, ember);
    DrawText(right, x + lw, y, size, merc);

    /* Thin rift rule under the brand */
    int rule_y = y + size + 10;
    int rule_w = total + 24;
    int rule_x = cx - rule_w / 2;
    DrawRectangle(rule_x, rule_y, rule_w / 2, 2, Fade(kEmber, alpha * 0.55f));
    DrawRectangle(rule_x + rule_w / 2, rule_y, rule_w / 2, 2, Fade(kMercury, alpha * 0.50f));
}

static void md_menu_draw_soft_veil(int sw, int sh, unsigned char alpha)
{
    /* Edge-only darkening so the rift and twins stay readable — never full-bleed opaque. */
    if (alpha < 8) {
        return;
    }
    Color edge = {4, 5, 8, alpha};
    int band = sh / 6;
    if (band < 56) {
        band = 56;
    }
    DrawRectangle(0, 0, sw, band, edge);
    DrawRectangle(0, sh - band, sw, band, edge);
    int side = sw / 10;
    if (side < 36) {
        side = 36;
    }
    DrawRectangle(0, 0, side, sh, edge);
    DrawRectangle(sw - side, 0, side, sh, edge);

    /* Bottom CTA reading strip — translucent, leaves mid-frame open for twins */
    int strip_h = sh / 3;
    DrawRectangle(0, sh - strip_h, sw, strip_h, (Color){6, 7, 10, (unsigned char)(alpha / 2 + 20)});
}

void md_menu_init(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->menu.cursor = MD_MENU_DUEL;
    game->menu.shatter_confirm = false;
    game->menu.boot_timer = 0.0f;
    game->fight.rival_awakening = md_rival_awakening();
    game->fight.player_legend = (int)md_profile_legend(&game->profile);
    md_profile_maybe_whisper(game);
    game->scene = MD_SCENE_MENU;
}

void md_menu_begin_boot(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    md_menu_init(game);
    game->scene = MD_SCENE_BOOT;
    game->menu.boot_timer = 1.6f;
}

void md_menu_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    if (game->scene == MD_SCENE_BOOT) {
        game->menu.boot_timer -= GetFrameTime();
        if (game->menu.boot_timer <= 0.0f || md_input_menu_confirm() || IsKeyPressed(KEY_ESCAPE)) {
            game->menu.boot_timer = 0.0f;
            game->scene = MD_SCENE_MENU;
        }
        return;
    }

    if (game->menu.whisper_timer > 0.0f) {
        game->menu.whisper_timer -= GetFrameTime();
        if (game->menu.whisper_timer < 0.0f) {
            game->menu.whisper_timer = 0.0f;
        }
    }

    int cursor = game->menu.cursor;
    if (md_input_menu_navigate(&cursor, MD_MENU_ENTRY_COUNT, 1)) {
        game->menu.cursor = cursor;
        game->menu.shatter_confirm = false;
        md_audio_play(MD_SFX_UI_MOVE);
    }

    if (!md_input_menu_confirm()) {
        return;
    }

    switch ((MdMenuEntry)game->menu.cursor) {
    case MD_MENU_DUEL:
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_rival_set_frozen(false);
        game->fight.frozen_rival = false;
        md_weapon_select_init(game);
        game->scene = MD_SCENE_WEAPON_SELECT;
        break;
    case MD_MENU_PAST_SELF:
        if (!md_rival_has_snapshot()) {
            break; /* greyed — no confirm SFX */
        }
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_rival_set_frozen(true);
        game->fight.frozen_rival = true;
        {
            MdWeaponId w = (MdWeaponId)game->profile.last_weapon;
            if (w < 0 || w >= MD_WEAPON_COUNT) {
                w = MD_WEAPON_EMBER_BLADES;
            }
            game->fight.selected_weapon = w;
            game->fight.rival_weapon = w;
            game->fight.asymmetric_weapons = false;
            md_fight_reset_match(&game->fight);
            game->fight.selected_weapon = w;
            game->fight.rival_weapon = w;
            md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_PLAYER], w);
            md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_RIVAL], w);
        }
        game->scene = MD_SCENE_FIGHT;
        break;
    case MD_MENU_CONTROLS:
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_controls_open(game);
        break;
    case MD_MENU_SHATTER:
        md_audio_play(MD_SFX_UI_CONFIRM);
        if (!game->menu.shatter_confirm) {
            game->menu.shatter_confirm = true;
            break;
        }
        md_rival_shatter();
        game->fight.rival_awakening = 0;
        /* Ember Legend stays — profile is untouched. */
        game->menu.shatter_confirm = false;
        break;
    case MD_MENU_QUIT:
        md_audio_play(MD_SFX_UI_CONFIRM);
        game->quit = true;
        break;
    default:
        break;
    }
}

void md_menu_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    int cx = sw / 2;
    float t = (float)GetTime();

    if (game->scene == MD_SCENE_BOOT) {
        const float boot_span = 1.6f;
        float a = md_menu_boot_alpha(game->menu.boot_timer, boot_span);
        /* Light veil only — rift already fills the frame. */
        md_menu_draw_soft_veil(sw, sh, (unsigned char)(40.0f + 50.0f * a));
        int brand_size = (sw > 1400) ? 72 : 56;
        md_menu_draw_brand_split(cx, sh / 2 - brand_size / 2 - 8, brand_size, a);
        float pulse = 0.45f + 0.55f * (0.5f + 0.5f * sinf(t * 2.2f));
        const char *tag = "OBSIDIAN RIFT";
        int tw = MeasureText(tag, 16);
        DrawText(tag, (sw - tw) / 2, sh / 2 + brand_size / 2 + 28, 16,
                 Fade((Color){150, 155, 160, 255}, a * 0.55f * pulse));
        return;
    }

    md_menu_draw_soft_veil(sw, sh, 55);

    /* Brand — hero signal, nothing louder */
    int brand_size = (sw > 1400) ? 64 : 52;
    int brand_y = (int)(sh * 0.07f);
    if (brand_y < 36) {
        brand_y = 36;
    }
    md_menu_draw_brand_split(cx, brand_y, brand_size, 1.0f);

    /* Chronicle under brand */
    char chronicle[128];
    md_profile_chronicle(&game->profile, game->fight.rival_awakening, chronicle, (int)sizeof(chronicle));
    int chron_y = brand_y + brand_size + 22;
    int cw = MeasureText(chronicle, 18);
    DrawText(chronicle, (sw - cw) / 2, chron_y, 18, Fade(kStone, 0.88f));

    /* Whisper — soft mercury breath when earned */
    if (game->menu.whisper_timer > 0.0f && game->menu.whisper[0] != '\0') {
        float life = game->menu.whisper_timer;
        float fade = 1.0f;
        if (life < 0.8f) {
            fade = life / 0.8f;
        } else if (life > 3.7f) {
            fade = (4.5f - life) / 0.8f;
            if (fade > 1.0f) {
                fade = 1.0f;
            }
        }
        float breath = 0.70f + 0.30f * (0.5f + 0.5f * sinf(t * 1.8f));
        int ww = MeasureText(game->menu.whisper, 20);
        DrawText(game->menu.whisper, (sw - ww) / 2, chron_y + 28, 20,
                 Fade(kMercurySoft, fade * breath));
    }

    /* Menu stack — DUEL is the only loud CTA; rest quieter */
    static const char *labels[MD_MENU_ENTRY_COUNT] = {
        "DUEL", "Past Self", "Controls", "Shatter Rival", "Quit"
    };

    float cta_pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.4f));
    int stack_y = (int)(sh * 0.62f);
    if (stack_y < chron_y + 80) {
        stack_y = chron_y + 80;
    }

    for (int i = 0; i < MD_MENU_ENTRY_COUNT; ++i) {
        bool sel = (i == game->menu.cursor);
        bool disabled = (i == MD_MENU_PAST_SELF && !md_rival_has_snapshot());
        bool primary = (i == MD_MENU_DUEL);

        const char *label = labels[i];
        char buf[64];
        if (i == MD_MENU_SHATTER && game->menu.shatter_confirm) {
            snprintf(buf, sizeof(buf), "Confirm Shatter");
            label = buf;
        }

        int size = primary ? (sel ? 36 : 32) : (sel ? 24 : 20);
        int lw = MeasureText(label, size);
        int x = (sw - lw) / 2;
        /* DUEL at stack top; secondary rows step under it. */
        int y = primary ? stack_y : (stack_y + 48 + (i - 1) * 34);

        Color c;
        if (disabled) {
            c = (Color){70, 72, 76, 160};
        } else if (i == MD_MENU_SHATTER && game->menu.shatter_confirm) {
            c = (Color){255, 120, 95, 255};
        } else if (primary) {
            float glow = sel ? (0.75f + 0.25f * cta_pulse) : (0.55f + 0.20f * cta_pulse);
            c = Fade(kEmberHot, glow);
            if (sel) {
                /* Ember halo behind DUEL */
                DrawText(label, x - 1, y + 1, size, Fade(kEmber, 0.35f + 0.25f * cta_pulse));
                DrawRectangle(x - 18, y + size + 6, lw + 36, 2,
                              Fade(kEmber, 0.40f + 0.35f * cta_pulse));
            }
        } else if (sel) {
            c = Fade(kStone, 0.95f);
            DrawRectangle(x - 14, y + size / 2 - 1, 6, 3, Fade(kMercury, 0.70f));
        } else {
            c = Fade(kStoneDim, 0.75f);
        }

        DrawText(label, x, y, size, c);
    }
}
