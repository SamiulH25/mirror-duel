#include "render/menu.h"
#include "render/ui.h"

#include "audio/audio.h"
#include "core/game.h"
#include "core/daily.h"
#include "core/wager.h"
#include "core/profile.h"
#include "core/settings.h"
#include "core/version.h"
#include "facet/facet.h"
#include "fight/fight.h"
#include "fight/input.h"
#include "nn/mlp.h"
#include "render/controls.h"
#include "render/credits.h"
#include "render/settings_ui.h"
#include "render/stats.h"
#include "render/trials_ui.h"
#include "render/riftrun_ui.h"
#include "render/weapon_select.h"
#include "rival/rival.h"
#include "riftrun/riftrun.h"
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

/* Ceremonial splash — hold the seal, then settle into Hub. */
static const float kBootSpan = 2.85f;
static const float kBootRise = 0.55f;
static const float kBootFadeOut = 0.55f;
static const float kHubEnterSpan = 0.55f;

static Texture2D s_boot_seal;
static bool s_boot_seal_ok = false;

static void md_menu_unload_boot_seal(void)
{
    if (s_boot_seal_ok) {
        UnloadTexture(s_boot_seal);
        s_boot_seal = (Texture2D){0};
        s_boot_seal_ok = false;
    }
}

/* Fail soft — splash still works without the seal. */
static void md_menu_try_load_boot_seal(void)
{
    md_menu_unload_boot_seal();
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
    for (int i = 0; i < count; ++i) {
        if (!FileExists(paths[i])) {
            continue;
        }
        Texture2D tex = LoadTexture(paths[i]);
        if (tex.id > 0) {
            s_boot_seal = tex;
            s_boot_seal_ok = true;
            return;
        }
    }
}

static float md_menu_boot_alpha(float boot_timer, float boot_span)
{
    if (boot_span < 0.05f) {
        boot_span = 0.05f;
    }
    float elapsed = boot_span - boot_timer;
    if (elapsed < 0.0f) {
        elapsed = 0.0f;
    }
    /* Rise, hold the brand, soft settle into hub. */
    float rise = elapsed / kBootRise;
    if (rise > 1.0f) {
        rise = 1.0f;
    }
    float fade_out = 1.0f;
    if (boot_timer < kBootFadeOut) {
        fade_out = boot_timer / kBootFadeOut;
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
    int lw = md_ui_measure(left, size);
    int rw = md_ui_measure(right, size);
    int total = lw + rw;
    int x = cx - total / 2;

    Color ember = Fade(kEmberHot, alpha);
    Color merc = Fade(kMercurySoft, alpha);
    Color glow_e = Fade(kEmber, alpha * 0.42f);
    Color glow_m = Fade(kMercury, alpha * 0.38f);

    /* Ember / mercury bloom — dual offset for a heavier seal on the wordmark */
    md_ui_text(left, x - 3, y + 3, size, Fade(kEmber, alpha * 0.22f));
    md_ui_text(right, x + lw + 3, y + 3, size, Fade(kMercury, alpha * 0.20f));
    md_ui_text(left, x - 2, y + 2, size, glow_e);
    md_ui_text(right, x + lw + 2, y + 2, size, glow_m);
    md_ui_text(left, x, y, size, ember);
    md_ui_text(right, x + lw, y, size, merc);

    /* Thin rift rule under the brand */
    int rule_y = y + size + 10;
    int rule_w = total + 28;
    int rule_x = cx - rule_w / 2;
    DrawRectangle(rule_x, rule_y, rule_w / 2, 2, Fade(kEmber, alpha * 0.62f));
    DrawRectangle(rule_x + rule_w / 2, rule_y, rule_w / 2, 2, Fade(kMercury, alpha * 0.58f));
}

static void md_menu_draw_soft_veil(int sw, int sh, unsigned char alpha)
{
    /* Edge-only darkening so the rift and twins stay readable — never full-bleed opaque. */
    if (alpha < 8) {
        return;
    }
    Color edge = {4, 5, 8, alpha};
    int band = sh / 5;
    if (band < 64) {
        band = 64;
    }
    DrawRectangle(0, 0, sw, band, edge);
    DrawRectangle(0, sh - band, sw, band, edge);
    int side = sw / 9;
    if (side < 40) {
        side = 40;
    }
    DrawRectangle(0, 0, side, sh, edge);
    DrawRectangle(sw - side, 0, side, sh, edge);

    /* Soft corner vignette — denser than the band alone */
    unsigned char v = (unsigned char)(alpha / 2 + 18);
    if (v > 8) {
        int corner = (sw < sh ? sw : sh) / 5;
        if (corner < 80) {
            corner = 80;
        }
        DrawRectangle(0, 0, corner, corner, (Color){3, 4, 7, v});
        DrawRectangle(sw - corner, 0, corner, corner, (Color){3, 4, 7, v});
        DrawRectangle(0, sh - corner, corner, corner, (Color){3, 4, 7, v});
        DrawRectangle(sw - corner, sh - corner, corner, corner, (Color){3, 4, 7, v});
    }

    /* Bottom CTA reading strip — translucent, leaves mid-frame open for twins */
    int strip_h = sh / 3;
    DrawRectangle(0, sh - strip_h, sw, strip_h, (Color){6, 7, 10, (unsigned char)(alpha / 2 + 24)});
}

/* Boot-only soft radial falloff — keeps the seal centered in darkness. */
static void md_menu_draw_boot_vignette(int sw, int sh, float alpha)
{
    if (alpha <= 0.02f) {
        return;
    }
    unsigned char a = (unsigned char)(55.0f + 70.0f * alpha);
    int band = sh / 4;
    DrawRectangle(0, 0, sw, band, (Color){2, 3, 5, a});
    DrawRectangle(0, sh - band, sw, band, (Color){2, 3, 5, a});
    int side = sw / 6;
    DrawRectangle(0, 0, side, sh, (Color){2, 3, 5, (unsigned char)(a * 3 / 4)});
    DrawRectangle(sw - side, 0, side, sh, (Color){2, 3, 5, (unsigned char)(a * 3 / 4)});
}

/* Tiny mercury diamond under the brand — mute-test memory when facets exist. */
static void md_menu_draw_memory_glyph(int cx, int cy, float alpha, float t)
{
    if (alpha <= 0.02f) {
        return;
    }
    float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.6f));
    float a = alpha * (0.40f + 0.35f * breath);
    float s = 1.0f;
    Vector2 top = {(float)cx, (float)cy - 8.0f * s};
    Vector2 right = {(float)cx + 6.0f * s, (float)cy};
    Vector2 bot = {(float)cx, (float)cy + 8.0f * s};
    Vector2 left = {(float)cx - 6.0f * s, (float)cy};
    Color merc = Fade(kMercury, a);
    Color soft = Fade(kMercurySoft, a * 0.55f);
    DrawLineEx(top, right, 1.6f, merc);
    DrawLineEx(right, bot, 1.6f, merc);
    DrawLineEx(bot, left, 1.6f, merc);
    DrawLineEx(left, top, 1.6f, merc);
    DrawLineEx((Vector2){cx, cy - 3.0f}, (Vector2){cx, cy + 3.0f}, 1.0f, soft);
}

/* Soft mercury mask for Portrait Wall — defeated = cracked / dimmer. Shatter scars, never erases. */
static void md_menu_draw_mercury_mask(float cx, float cy, float scale, bool defeated, bool invited,
                                      bool scarred, float t, float fade)
{
    float a = (defeated ? 0.42f : 0.82f) * fade;
    if (scarred) {
        a *= 0.88f;
    }
    Color plate = Fade(kMercurySoft, a);
    Color rim = Fade(kMercury, a * (invited ? 0.95f : 0.70f));
    Color void_c = Fade((Color){12, 16, 22, 255}, a * 0.90f);

    float rx = 11.0f * scale;
    float ry = 14.0f * scale;

    if (invited && !defeated) {
        float breath = (0.35f + 0.25f * (0.5f + 0.5f * sinf(t * 2.1f))) * fade;
        DrawEllipse((int)cx, (int)cy, rx + 4.0f * scale, ry + 4.0f * scale, Fade(kEmber, breath));
    }

    DrawEllipse((int)cx, (int)cy, rx + 1.5f * scale, ry + 1.5f * scale, rim);
    DrawEllipse((int)cx, (int)cy, rx, ry, plate);
    /* Eye voids — simple mercury mask silhouette */
    float eye_y = cy - 2.0f * scale;
    float eye_dx = 4.0f * scale;
    float eye_rx = 2.2f * scale;
    float eye_ry = 2.8f * scale;
    DrawEllipse((int)(cx - eye_dx), (int)eye_y, eye_rx, eye_ry, void_c);
    DrawEllipse((int)(cx + eye_dx), (int)eye_y, eye_rx, eye_ry, void_c);
    /* Soft mouth slit */
    DrawRectangle((int)(cx - 3.0f * scale), (int)(cy + 4.5f * scale), (int)(6.0f * scale),
                  (int)(1.4f * scale), void_c);

    if (defeated || scarred) {
        Color crack = Fade((Color){40, 48, 58, 255}, defeated ? 0.85f : 0.45f);
        DrawLineEx((Vector2){cx - rx * 0.55f, cy - ry * 0.35f},
                   (Vector2){cx + rx * 0.15f, cy + ry * 0.55f}, 1.2f * scale, crack);
        DrawLineEx((Vector2){cx + rx * 0.10f, cy - ry * 0.50f},
                   (Vector2){cx + rx * 0.45f, cy + ry * 0.10f}, 1.0f * scale, crack);
        if (defeated) {
            DrawLineEx((Vector2){cx - rx * 0.20f, cy + ry * 0.15f},
                       (Vector2){cx - rx * 0.55f, cy + ry * 0.60f}, 1.0f * scale, crack);
        }
    }
}

static void md_menu_draw_portrait_wall(const MdGame *game, int sw, int sh, float t, float hub_a)
{
    if (game == NULL || !md_facet_any_owned(&game->facets)) {
        return;
    }

    int owned[MD_FACET_MAX];
    int n = 0;
    for (int i = 0; i < MD_FACET_MAX; ++i) {
        if (game->facets.slots[i].occupied) {
            owned[n++] = i;
        }
    }
    if (n <= 0) {
        return;
    }

    float scale = (sw > 1400) ? 1.35f : 1.10f;
    float gap = 36.0f * scale;
    float wall_x = (float)sw * 0.055f;
    if (wall_x < 36.0f) {
        wall_x = 36.0f;
    }
    float mid_y = (float)sh * 0.42f;
    float start_y = mid_y - 0.5f * (float)(n - 1) * gap;

    bool scarred = game->profile.shatter_scar;
    for (int i = 0; i < n; ++i) {
        int slot = owned[i];
        const MdFacetSlot *s = &game->facets.slots[slot];
        bool invited = (slot == game->facets.invite_slot);
        float cy = start_y + (float)i * gap;
        md_menu_draw_mercury_mask(wall_x, cy, scale, s->defeated, invited, scarred, t, hub_a);
        /* Name the face so a lone mask reads as collection slot, not a glitch. */
        if (!s->defeated && s->title[0] != '\0') {
            int tw = md_ui_measure(s->title, 11);
            md_ui_text(s->title, (int)wall_x - tw / 2, (int)(cy + 18.0f * scale), 11,
                       Fade(kMercurySoft, 0.60f * hub_a));
        }
    }
}

static bool md_menu_face_facet_lr_pressed(int *out_dir)
{
    int dir = 0;
    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        dir = -1;
    }
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        dir = 1;
    }
    if (md_input_gamepad_connected()) {
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) {
            dir = -1;
        }
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) {
            dir = 1;
        }
        float lx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        float ly = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
        static int s_stick_lr_cd = 0;
        if (s_stick_lr_cd > 0) {
            s_stick_lr_cd -= 1;
        } else if (fabsf(lx) > 0.55f && fabsf(lx) >= fabsf(ly)) {
            dir = (lx > 0.0f) ? 1 : -1;
            s_stick_lr_cd = 12;
        }
    }
    if (out_dir != NULL) {
        *out_dir = dir;
    }
    return dir != 0;
}

static bool md_menu_nav_vertical(int *cursor, int count)
{
    if (cursor == NULL || count <= 0) {
        return false;
    }
    int c = *cursor;
    bool moved = false;
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        c -= 1;
        moved = true;
    }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        c += 1;
        moved = true;
    }
    if (md_input_gamepad_connected()) {
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP)) {
            c -= 1;
            moved = true;
        }
        if (IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) {
            c += 1;
            moved = true;
        }
        float ly = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
        static int s_stick_cd = 0;
        if (s_stick_cd > 0) {
            s_stick_cd -= 1;
        } else if (fabsf(ly) > 0.55f) {
            c += (ly > 0.0f) ? 1 : -1;
            moved = true;
            s_stick_cd = 12;
        }
    }
    if (!moved) {
        return false;
    }
    while (c < 0) {
        c += count;
    }
    while (c >= count) {
        c -= count;
    }
    *cursor = c;
    return true;
}

void md_menu_init(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->menu.cursor = MD_MENU_DUEL;
    game->menu.shatter_confirm = false;
    game->menu.boot_timer = 0.0f;
    game->menu.hub_enter = 1.0f; /* instant Hub when not arriving from splash */
    game->fight.rival_awakening = md_rival_awakening();
    game->fight.player_legend = (int)md_profile_legend(&game->profile);
    game->riftrun.ended = false;
    if (game->profile.riftrun_cleared) {
        game->riftrun.boons_unlocked = true;
    }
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
    game->menu.boot_timer = kBootSpan;
    game->menu.hub_enter = 0.0f;
    md_menu_try_load_boot_seal();
}

void md_menu_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    if (game->scene == MD_SCENE_BOOT) {
        /* Brand peak after rise completes — fire sting once per boot. */
        static bool s_splash_sting_played = false;
        float elapsed = kBootSpan - game->menu.boot_timer;
        if (game->menu.boot_timer > kBootSpan - 0.05f) {
            s_splash_sting_played = false;
        }
        if (!s_splash_sting_played && elapsed >= kBootRise) {
            s_splash_sting_played = true;
            md_audio_play(MD_SFX_SPLASH);
        }
        game->menu.boot_timer -= GetFrameTime();
        if (game->menu.boot_timer <= 0.0f || md_input_menu_confirm() || IsKeyPressed(KEY_ESCAPE)) {
            game->menu.boot_timer = 0.0f;
            game->menu.hub_enter = 0.0f; /* soft fade into Hub */
            md_menu_unload_boot_seal();
            game->scene = MD_SCENE_MENU;
        }
        return;
    }

    /* Presence fade when Hub arrives from boot (or Credits replay). */
    if (game->menu.hub_enter < 1.0f) {
        game->menu.hub_enter += GetFrameTime() / kHubEnterSpan;
        if (game->menu.hub_enter > 1.0f) {
            game->menu.hub_enter = 1.0f;
        }
    }

    if (game->menu.whisper_timer > 0.0f) {
        game->menu.whisper_timer -= GetFrameTime();
        if (game->menu.whisper_timer < 0.0f) {
            game->menu.whisper_timer = 0.0f;
        }
    }

    int cursor = game->menu.cursor;
    /* Choice: Left/Right on Face Facet cycles invite_slot among owned facets.
     * Crystallize still sets invite to the latest born; cycling is optional. */
    if (cursor == MD_MENU_FACE_FACET && md_facet_owned_count(&game->facets) > 1) {
        int lr = 0;
        if (md_menu_face_facet_lr_pressed(&lr)) {
            if (md_facet_cycle_invite(&game->facets, lr)) {
                md_audio_play(MD_SFX_UI_MOVE);
            }
        }
        if (md_menu_nav_vertical(&cursor, MD_MENU_ENTRY_COUNT)) {
            game->menu.cursor = cursor;
            game->menu.shatter_confirm = false;
            md_audio_play(MD_SFX_UI_MOVE);
        }
    } else if (md_input_menu_navigate(&cursor, MD_MENU_ENTRY_COUNT, 1)) {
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
        md_rival_end_facet();
        md_rival_set_frozen(false);
        game->fight.frozen_rival = false;
        game->fight.facet_duel = false;
        game->fight.facet_slot = -1;
        game->fight.facet_arch = (int)MD_FACET_NONE;
        game->fight.practice_mode = false;
        game->fight.practice_infinite_hp = false;
        game->fight.practice_drill = MD_DRILL_OFF;
        /* First bout teaches the rift until skipped or finished. */
        if (!game->profile.tutorial_done) {
            game->fight.tutorial_active = true;
            game->fight.tutorial_step = 0;
            game->fight.tutorial_tip_timer = 0.0f;
        } else {
            game->fight.tutorial_active = false;
            game->fight.tutorial_step = 0;
            game->fight.tutorial_tip_timer = 0.0f;
        }
        md_settings_apply_to_fight(&game->settings, &game->fight);
        md_weapon_select_init(game);
        game->scene = MD_SCENE_WEAPON_SELECT;
        break;
    case MD_MENU_PAST_SELF:
        if (!md_rival_has_snapshot()) {
            break; /* greyed — no confirm SFX */
        }
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_rival_end_facet();
        md_rival_set_frozen(true);
        game->fight.frozen_rival = true;
        game->fight.facet_duel = false;
        game->fight.facet_slot = -1;
        game->fight.facet_arch = (int)MD_FACET_NONE;
        {
            MdWeaponId w = (MdWeaponId)game->profile.last_weapon;
            if (w < 0 || w >= MD_WEAPON_COUNT) {
                w = MD_WEAPON_EMBER_BLADES;
            }
            game->fight.selected_weapon = w;
            game->fight.rival_weapon = w;
            game->fight.asymmetric_weapons = false;
            game->fight.practice_mode = false;
            game->fight.practice_infinite_hp = false;
            game->fight.practice_drill = MD_DRILL_OFF;
            game->fight.tutorial_active = false;
            md_settings_apply_to_fight(&game->settings, &game->fight);
            md_fight_reset_match(&game->fight);
            game->fight.selected_weapon = w;
            game->fight.rival_weapon = w;
            md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_PLAYER], w);
            md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_RIVAL], w);
        }
        game->scene = MD_SCENE_FIGHT;
        break;
    case MD_MENU_FACE_FACET: {
        int slot = game->facets.invite_slot;
        if (slot < 0 || slot >= MD_FACET_MAX || !game->facets.slots[slot].occupied) {
            break;
        }
        MdMlp facet_net;
        if (!md_facet_load_weights(&game->facets.slots[slot], &facet_net)) {
            break;
        }
        if (!md_rival_begin_facet(&facet_net)) {
            break;
        }
        md_audio_play(MD_SFX_UI_CONFIRM);
        game->fight.frozen_rival = true;
        game->fight.facet_duel = true;
        game->fight.facet_slot = slot;
        game->fight.facet_arch = (int)game->facets.slots[slot].arch;
        game->facets.active_slot = slot;
        game->facets.pending_arch = (int)MD_FACET_NONE;
        {
            MdWeaponId w = (MdWeaponId)game->facets.slots[slot].weapon;
            if (w < 0 || w >= MD_WEAPON_COUNT) {
                w = (MdWeaponId)game->profile.last_weapon;
            }
            if (w < 0 || w >= MD_WEAPON_COUNT) {
                w = MD_WEAPON_EMBER_BLADES;
            }
            game->fight.selected_weapon = w;
            game->fight.rival_weapon = w;
            game->fight.asymmetric_weapons = false;
            game->fight.practice_mode = false;
            game->fight.practice_infinite_hp = false;
            game->fight.practice_drill = MD_DRILL_OFF;
            game->fight.tutorial_active = false;
            if (game->facets.slots[slot].arena_id >= 0) {
                game->fight.arena_id = game->facets.slots[slot].arena_id;
            }
            md_settings_apply_to_fight(&game->settings, &game->fight);
            md_fight_reset_match(&game->fight);
            game->fight.facet_duel = true;
            game->fight.facet_slot = slot;
            game->fight.facet_arch = (int)game->facets.slots[slot].arch;
            game->fight.frozen_rival = true;
            game->fight.selected_weapon = w;
            game->fight.rival_weapon = w;
            md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_PLAYER], w);
            md_weapon_apply_to_fighter(&game->fight.fighters[MD_FIGHTER_RIVAL], w);
        }
        game->scene = MD_SCENE_FIGHT;
        break;
    }
    case MD_MENU_FUSION:
        if (md_facet_owned_count(&game->facets) < 2) {
            break;
        }
        md_audio_play(MD_SFX_UI_CONFIRM);
        if (!md_game_begin_fusion(game)) {
            break;
        }
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "Fusion — crack every mask");
        game->menu.whisper_timer = 3.5f;
        break;
    case MD_MENU_TRIALS:
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_trials_ui_open(game);
        break;
    case MD_MENU_RIFT_RUN:
        if (!md_riftrun_unlocked(&game->profile)) {
            break;
        }
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_riftrun_ui_open(game);
        break;
    case MD_MENU_PRACTICE:
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_rival_set_frozen(false);
        game->fight.frozen_rival = false;
        game->fight.practice_mode = true;
        game->fight.practice_infinite_hp = false;
        game->fight.practice_drill = MD_DRILL_OFF;
        game->fight.tutorial_active = false;
        game->fight.tutorial_step = 0;
        game->fight.tutorial_tip_timer = 0.0f;
        md_settings_apply_to_fight(&game->settings, &game->fight);
        md_weapon_select_init(game);
        game->scene = MD_SCENE_WEAPON_SELECT;
        break;
    case MD_MENU_SETTINGS:
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_settings_ui_open(game);
        break;
    case MD_MENU_CONTROLS:
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_controls_open(game);
        break;
    case MD_MENU_STATS:
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_stats_open(game);
        break;
    case MD_MENU_CREDITS:
        md_audio_play(MD_SFX_UI_CONFIRM);
        md_credits_open(game);
        break;
    case MD_MENU_SHATTER:
        md_audio_play(MD_SFX_UI_CONFIRM);
        if (!game->menu.shatter_confirm) {
            game->menu.shatter_confirm = true;
            break;
        }
        md_rival_shatter();
        game->fight.rival_awakening = 0;
        md_rival_end_facet();
        game->fight.facet_duel = false;
        /* Facets remain as scars; Hub goes darker. */
        if (md_facet_any_owned(&game->facets)) {
            game->profile.shatter_scar = true;
            md_profile_save(&game->profile);
            snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                     "The live mirror breaks. Memory stays.");
            game->menu.whisper_timer = 4.5f;
        }
        /* Ember Legend stays — profile chronicle is untouched. */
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
        float a = md_menu_boot_alpha(game->menu.boot_timer, kBootSpan);
        md_menu_draw_soft_veil(sw, sh, (unsigned char)(48.0f + 55.0f * a));
        md_menu_draw_boot_vignette(sw, sh, a);

        int brand_size = (sw > 1400) ? 80 : 64;
        int brand_y = sh / 2 - brand_size / 2 - 36;
        md_menu_draw_brand_split(cx, brand_y, brand_size, a);

        /* Seal under the wordmark — small, ceremonial. */
        int below = brand_y + brand_size + 18;
        if (s_boot_seal_ok && a > 0.05f) {
            float seal_px = (sw > 1400) ? 72.0f : 56.0f;
            float scale = seal_px / (float)(s_boot_seal.width > 0 ? s_boot_seal.width : 1);
            float dw = (float)s_boot_seal.width * scale;
            float dh = (float)s_boot_seal.height * scale;
            Rectangle src = {0, 0, (float)s_boot_seal.width, (float)s_boot_seal.height};
            Rectangle dst = {(float)cx - dw * 0.5f, (float)below, dw, dh};
            DrawTexturePro(s_boot_seal, src, dst, (Vector2){0, 0}, 0.0f,
                           Fade(WHITE, a * 0.92f));
            below += (int)dh + 14;
        } else {
            below += 10;
        }

        float pulse = 0.50f + 0.50f * (0.5f + 0.5f * sinf(t * 1.8f));
        const char *tag = "OBSIDIAN RIFT";
        int tw = md_ui_measure(tag, 18);
        md_ui_text(tag, (sw - tw) / 2, below, 18, Fade((Color){155, 160, 165, 255}, a * 0.62f * pulse));

        char ver[72];
        snprintf(ver, sizeof(ver), "v%s  ·  %s", MD_VERSION_STRING, MD_VERSION_CODENAME);
        int vw = md_ui_measure(ver, 14);
        md_ui_text(ver, (sw - vw) / 2, below + 26, 14, Fade(kMercurySoft, a * 0.42f * (0.75f + 0.25f * pulse)));
        return;
    }

    /* Hub presence — ease in after boot. */
    float he = game->menu.hub_enter;
    if (he < 0.0f) {
        he = 0.0f;
    }
    if (he > 1.0f) {
        he = 1.0f;
    }
    float hub_a = he * he * (3.0f - 2.0f * he); /* smoothstep */

    /* Shatter scar: darker hub veil (obsidian, not purple). */
    unsigned char veil = game->profile.shatter_scar ? (unsigned char)108 : (unsigned char)72;
    veil = (unsigned char)((float)veil * (0.55f + 0.45f * hub_a));
    md_menu_draw_soft_veil(sw, sh, veil);
    if (game->profile.shatter_scar) {
        DrawRectangle(0, sh / 5, sw, (sh * 3) / 5, (Color){3, 4, 7, (unsigned char)(42.0f * hub_a)});
    }

    /* Brand — breathing hero signal */
    float brand_breath = 0.88f + 0.12f * (0.5f + 0.5f * sinf(t * 1.35f));
    int brand_size = (sw > 1400) ? 64 : 52;
    int brand_y = (int)(sh * 0.07f);
    if (brand_y < 36) {
        brand_y = 36;
    }
    md_menu_draw_brand_split(cx, brand_y, brand_size, hub_a * brand_breath);

    /* Facets owned: mercury glyph under the brand rule (not a text wall). */
    if (md_facet_any_owned(&game->facets)) {
        md_menu_draw_memory_glyph(cx, brand_y + brand_size + 18, hub_a, t);
    }

    /* Chronicle under brand */
    char chronicle[128];
    md_profile_chronicle(&game->profile, game->fight.rival_awakening, chronicle, (int)sizeof(chronicle));
    int chron_y = brand_y + brand_size + 22;
    if (md_facet_any_owned(&game->facets)) {
        chron_y += 16;
    }
    int cw = md_ui_measure(chronicle, 18);
    md_ui_text(chronicle, (sw - cw) / 2, chron_y, 18, Fade(kStone, 0.88f * hub_a));

    /* Daily Mirror tag — today's modifier + streak, quiet under the chronicle. */
    {
        int mod = md_daily_modifier(&game->profile);
        if (mod > 0 && game->profile.daily_streak >= 0) {
            char daily[96];
            snprintf(daily, sizeof(daily), "TODAY'S RIFT  ·  %s  ·  streak %d",
                     md_daily_name(mod), game->profile.daily_streak);
            int dw = md_ui_measure(daily, 14);
            md_ui_text(daily, (sw - dw) / 2, sh - 352, 14,
                       Fade((Color){150, 210, 230, 255}, 0.80f * hub_a));
        }
    }

    /* Letter from Tomorrow — rare foreshadow whisper, once a day at most. */
    {
        static bool s_letter_tried = false;
        if (!s_letter_tried && t > 4.0f) {
            s_letter_tried = true;
            char letter[96];
            if (md_letter_tomorrow(&game->profile, letter, (int)sizeof(letter))) {
                MdGame *mut = (MdGame *)game; /* whisper is presentation state */
                snprintf(mut->menu.whisper, sizeof(mut->menu.whisper), "%s", letter);
                mut->menu.whisper_timer = 5.0f;
            }
        }
    }
    /* Portrait Wall — owned facets as mercury masks along the left edge (no stats grid). */
    md_menu_draw_portrait_wall(game, sw, sh, t, hub_a);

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
        int ww = md_ui_measure(game->menu.whisper, 20);
        md_ui_text(game->menu.whisper, (sw - ww) / 2, chron_y + 28, 20, Fade(kMercurySoft, fade * breath * hub_a));
    }

    /* Soft first-run hint — one line near the menu, never blocks. */
    if (!game->profile.tutorial_done) {
        float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.7f));
        const char *tip = "New to the rift?  DUEL opens a short lesson  ·  Esc in stare skips";
        int tip_w = md_ui_measure(tip, 16);
        int tip_y = chron_y + ((game->menu.whisper_timer > 0.0f) ? 56 : 30);
        md_ui_text(tip, (sw - tip_w) / 2, tip_y, 16, Fade(kEmber, (0.50f + 0.35f * breath) * hub_a));
    }

    /* Menu stack — bottom-anchored so rows clear the mid-frame twins. */
    static const char *labels[MD_MENU_ENTRY_COUNT] = {
        "DUEL", "Past Self", "Face Facet", "Facet Fusion", "Trials", "Rift Run", "Practice",
        "Settings", "Controls", "Chronicle", "Credits", "Shatter Rival", "Quit"
    };

    float cta_pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.4f));
    const int row_h = 24;
    const int duel_gap = 34;
    int stack_bottom = sh - 28;
    int stack_y = stack_bottom - (MD_MENU_ENTRY_COUNT - 1) * row_h - duel_gap;
    int chron_clear = chron_y + (!game->profile.tutorial_done ? 78 : 56);
    if (stack_y < chron_clear) {
        /* Prefer compressing toward the bottom over covering twins. */
        stack_y = chron_clear;
    }

    bool facet_invite = md_facet_any_owned(&game->facets) && game->facets.invite_slot >= 0 &&
                        game->facets.invite_slot < MD_FACET_MAX &&
                        game->facets.slots[game->facets.invite_slot].occupied;
    bool facet_fresh = game->facets.pending_arch != (int)MD_FACET_NONE;

    for (int i = 0; i < MD_MENU_ENTRY_COUNT; ++i) {
        bool sel = (i == game->menu.cursor);
        bool disabled = (i == MD_MENU_PAST_SELF && !md_rival_has_snapshot()) ||
                        (i == MD_MENU_FACE_FACET && !md_facet_any_owned(&game->facets)) ||
                        (i == MD_MENU_FUSION && md_facet_owned_count(&game->facets) < 2) ||
                        (i == MD_MENU_RIFT_RUN && !md_riftrun_unlocked(&game->profile));
        bool primary = (i == MD_MENU_DUEL);

        const char *label = labels[i];
        char buf[72];
        if (i == MD_MENU_FACE_FACET && facet_invite) {
            snprintf(buf, sizeof(buf), "Face %s",
                     game->facets.slots[game->facets.invite_slot].title);
            label = buf;
        } else if (i == MD_MENU_SHATTER && game->menu.shatter_confirm) {
            snprintf(buf, sizeof(buf), "Confirm Shatter");
            label = buf;
        }

        int size = primary ? (sel ? 34 : 30) : (sel ? 22 : 18);
        int lw = md_ui_measure(label, size);
        int x = (sw - lw) / 2;
        /* DUEL at stack top; secondary rows step tightly under it. */
        int y = primary ? stack_y : (stack_y + duel_gap + (i - 1) * row_h);

        Color c;
        if (disabled) {
            c = Fade((Color){70, 72, 76, 160}, hub_a);
        } else if (i == MD_MENU_FACE_FACET && facet_invite) {
            /* Subtle ember glow on invite row only — never auto-starts a fight. */
            float glow = facet_fresh ? (0.40f + 0.30f * cta_pulse) : (0.22f + 0.14f * cta_pulse);
            if (sel) {
                glow = facet_fresh ? (0.55f + 0.35f * cta_pulse) : (0.38f + 0.22f * cta_pulse);
            }
            md_ui_text(label, x - 1, y + 1, size, Fade(kEmber, glow * 0.55f * hub_a));
            if (sel) {
                DrawRectangle(x - 14, y + size / 2 - 1, 6, 3,
                              Fade(kEmber, (0.55f + 0.25f * cta_pulse) * hub_a));
            }
            c = Fade(facet_fresh ? kEmberHot : kEmber, (0.72f + glow * 0.35f) * hub_a);
            if (sel && md_facet_owned_count(&game->facets) > 1) {
                const char *hint = "< >";
                int hw = md_ui_measure(hint, 14);
                md_ui_text(hint, x + lw + 10, y + (size - 14) / 2, 14, Fade(kStoneDim, 0.65f * hub_a));
                (void)hw;
            }
        } else if (i == MD_MENU_SHATTER && game->menu.shatter_confirm) {
            c = Fade((Color){255, 120, 95, 255}, hub_a);
        } else if (primary) {
            float glow = sel ? (0.75f + 0.25f * cta_pulse) : (0.55f + 0.20f * cta_pulse);
            c = Fade(kEmberHot, glow * hub_a);
            if (sel) {
                /* Ember halo behind DUEL */
                md_ui_text(label, x - 1, y + 1, size, Fade(kEmber, (0.35f + 0.25f * cta_pulse) * hub_a));
                DrawRectangle(x - 18, y + size + 6, lw + 36, 2,
                              Fade(kEmber, (0.40f + 0.35f * cta_pulse) * hub_a));
            }
        } else if (sel) {
            c = Fade(kStone, 0.95f * hub_a);
            DrawRectangle(x - 14, y + size / 2 - 1, 6, 3, Fade(kMercury, 0.70f * hub_a));
        } else {
            c = Fade(kStoneDim, 0.75f * hub_a);
        }

        md_ui_text(label, x, y, size, c);
    }
}
