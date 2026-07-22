#include "render/menu.h"

#include "audio/audio.h"
#include "core/game.h"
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
#include "render/palette.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

/* Obsidian / Bay 7 palette (Redline Sector surface) */
static const Color kEmber = MD_COL_HOT;
static const Color kEmberHot = MD_COL_HOT_HI;
static const Color kMercury = MD_COL_COLD;
static const Color kMercurySoft = MD_COL_COLD_HI;
static const Color kStone = {170, 165, 158, 255};
static const Color kStoneDim = {110, 108, 104, 255};

/* Ceremonial splash — hold the seal, then settle into Bay 7. */
static const float kBootSpan = 2.85f;
static const float kBootRise = 0.55f;
static const float kBootFadeOut = 0.55f;
static const float kHubEnterSpan = 0.55f;

/* RF6: Bay 7 verbs — Descent CTA, invite-only Imprint Scar, Purge Echo Line.
 * Gym modes stay in enum/handlers but stay hidden from primary nav.
 * Order is explicit so DESCENT stays the top CTA even when a scar invites. */
static const MdMenuEntry kBay7PrimaryOrder[] = {
    MD_MENU_RIFT_RUN,   /* Descent — default verb */
    MD_MENU_FACE_FACET, /* Imprint Scar — invite only */
    MD_MENU_SHATTER,    /* Purge Echo Line */
    MD_MENU_SETTINGS,
    MD_MENU_CONTROLS,
    MD_MENU_CREDITS,
    MD_MENU_QUIT,
};
static const int kBay7PrimaryOrderCount =
    (int)(sizeof(kBay7PrimaryOrder) / sizeof(kBay7PrimaryOrder[0]));

static bool md_menu_scar_invite_open(const MdGame *game)
{
    if (game == NULL) {
        return false;
    }
    int slot = game->facets.invite_slot;
    return slot >= 0 && slot < MD_FACET_MAX && game->facets.slots[slot].occupied;
}

static bool md_menu_entry_primary(const MdGame *game, MdMenuEntry e)
{
    switch (e) {
    case MD_MENU_RIFT_RUN:
    case MD_MENU_SETTINGS:
    case MD_MENU_CONTROLS:
    case MD_MENU_CREDITS:
    case MD_MENU_SHATTER:
    case MD_MENU_QUIT:
        return true;
    case MD_MENU_FACE_FACET:
        return md_menu_scar_invite_open(game);
    default:
        return false;
    }
}

static int md_menu_primary_count(const MdGame *game)
{
    int n = 0;
    for (int i = 0; i < kBay7PrimaryOrderCount; ++i) {
        if (md_menu_entry_primary(game, kBay7PrimaryOrder[i])) {
            n += 1;
        }
    }
    return n;
}

/* Compact index 0..primary_count-1 ↔ MdMenuEntry (Bay 7 order). */
static MdMenuEntry md_menu_primary_at(const MdGame *game, int compact)
{
    int seen = 0;
    for (int i = 0; i < kBay7PrimaryOrderCount; ++i) {
        MdMenuEntry e = kBay7PrimaryOrder[i];
        if (!md_menu_entry_primary(game, e)) {
            continue;
        }
        if (seen == compact) {
            return e;
        }
        seen += 1;
    }
    return MD_MENU_RIFT_RUN;
}

static int md_menu_primary_index(const MdGame *game, MdMenuEntry e)
{
    int seen = 0;
    for (int i = 0; i < kBay7PrimaryOrderCount; ++i) {
        MdMenuEntry row = kBay7PrimaryOrder[i];
        if (!md_menu_entry_primary(game, row)) {
            continue;
        }
        if (row == e) {
            return seen;
        }
        seen += 1;
    }
    return 0;
}

static bool md_menu_nav_primary(const MdGame *game, int *entry_cursor)
{
    if (entry_cursor == NULL) {
        return false;
    }
    int count = md_menu_primary_count(game);
    if (count <= 0) {
        return false;
    }
    int compact = md_menu_primary_index(game, (MdMenuEntry)*entry_cursor);
    if (!md_input_menu_navigate(&compact, count, 1)) {
        return false;
    }
    *entry_cursor = (int)md_menu_primary_at(game, compact);
    return true;
}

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
    /* Corps stencil wordmark — no neon bloom. */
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
    int rule_w = total + 28;
    int rule_x = cx - rule_w / 2;
    DrawRectangle(rule_x, rule_y, rule_w, 2, Fade(MD_COL_PAPER, alpha * 0.55f));
    DrawRectangle(rule_x, rule_y, rule_w / 3, 2, Fade(kEmber, alpha * 0.70f));
}

/* Corps paperwork panel — laminated card with mud stain and fold crease. */
static void md_menu_draw_paper_panel(int x, int y, int w, int h, float alpha, bool stamped)
{
    if (alpha <= 0.02f) {
        return;
    }
    Color paper = Fade(MD_COL_PAPER, 0.82f * alpha);
    Color shadow = Fade(MD_COL_STONE_DEEP, 0.55f * alpha);
    Color edge = Fade(MD_COL_MUD, 0.70f * alpha);
    Color crease = Fade(MD_COL_STEEL, 0.35f * alpha);

    DrawRectangle(x + 3, y + 3, w, h, shadow);
    DrawRectangle(x, y, w, h, paper);
    DrawRectangleLinesEx((Rectangle){(float)x, (float)y, (float)w, (float)h}, 1.0f, edge);
    /* Fold crease — upper-left dog-ear */
    DrawLineEx((Vector2){(float)x + 2.0f, (float)y + (float)h * 0.35f},
               (Vector2){(float)x + (float)w * 0.42f, (float)y + 2.0f}, 1.0f, crease);
    /* Mud smudge corner */
    DrawRectangle(x + w - 18, y + h - 10, 14, 6, Fade(MD_COL_MUD, 0.25f * alpha));
    if (stamped) {
        int stamp_x = x + w - 52;
        int stamp_y = y + 8;
        DrawRectangleLinesEx((Rectangle){(float)stamp_x, (float)stamp_y, 44.0f, 18.0f}, 1.5f,
                             Fade(MD_COL_RUST, 0.55f * alpha));
        DrawText("APPROVED", stamp_x + 4, stamp_y + 2, 10, Fade(MD_COL_RUST, 0.50f * alpha));
    }
}

/* Stencil label — tracked military type with overspray shadow. */
static void md_menu_draw_stencil_label(const char *text, int x, int y, int size, Color ink, float alpha)
{
    if (text == NULL || alpha <= 0.02f) {
        return;
    }
    Color shadow = Fade(MD_COL_STONE_DEEP, alpha * 0.65f);
    Color fill = Fade(ink, alpha);
    DrawText(text, x + 1, y + 1, size, shadow);
    DrawText(text, x, y, size, fill);
    /* Underscore tick — survey mark */
    int tw = MeasureText(text, size);
    DrawRectangle(x, y + size + 2, tw, 1, Fade(MD_COL_STEEL, alpha * 0.45f));
    DrawRectangle(x, y + size + 2, tw / 4, 1, Fade(MD_COL_RUST, alpha * 0.55f));
}

/* Bay 7 hangar signage — stencil placards flanking the frame. */
static void md_menu_draw_bay_signage(int sw, int sh, float hub_a, float t)
{
    if (hub_a < 0.05f) {
        return;
    }
    float breath = 0.70f + 0.30f * (0.5f + 0.5f * sinf(t * 1.25f));

    /* Left placard — clearance level */
    int plate_w = 148;
    int plate_h = 52;
    int left_x = (int)((float)sw * 0.04f);
    if (left_x < 16) {
        left_x = 16;
    }
    int plate_y = (int)((float)sh * 0.14f);
    md_menu_draw_paper_panel(left_x, plate_y, plate_w, plate_h, hub_a, true);
    md_menu_draw_stencil_label("BAY 7", left_x + 10, plate_y + 8, 16, MD_COL_OLIVE, hub_a);
    md_menu_draw_stencil_label("SURPLUS RANGE", left_x + 10, plate_y + 28, 12, MD_COL_STEEL,
                               hub_a * 0.90f);

    /* Right placard — hazard advisory */
    int right_x = sw - left_x - plate_w;
    md_menu_draw_paper_panel(right_x, plate_y, plate_w, plate_h, hub_a, false);
    md_menu_draw_stencil_label("LIVE FIRE", right_x + 10, plate_y + 8, 14, MD_COL_RUST,
                               hub_a * breath);
    md_menu_draw_stencil_label("EYE PRO REQ", right_x + 10, plate_y + 28, 11, MD_COL_MUD,
                               hub_a * 0.85f);

    /* Overhead bay number — large stencil on upper wall */
    const char *bay_num = "07";
    int num_size = (sw > 1400) ? 72 : 56;
    int num_w = MeasureText(bay_num, num_size);
    int num_x = sw / 2 - num_w / 2;
    int num_y = (int)((float)sh * 0.02f);
    if (num_y < 8) {
        num_y = 8;
    }
    DrawText(bay_num, num_x + 2, num_y + 2, num_size, Fade(MD_COL_STONE_DEEP, hub_a * 0.35f));
    DrawText(bay_num, num_x, num_y, num_size, Fade(MD_COL_MUD, hub_a * 0.22f));
}

/* Depth cues — corner brackets and floor perspective lines into the hangar. */
static void md_menu_draw_depth_cues(int sw, int sh, float hub_a)
{
    if (hub_a < 0.05f) {
        return;
    }
    Color bracket = Fade(MD_COL_STEEL, hub_a * 0.50f);
    Color line = Fade(MD_COL_MUD, hub_a * 0.30f);
    int len = (sw > 1400) ? 48 : 36;
    int thick = 2;

    /* Corner L-brackets — frame the 3D hangar stage */
    DrawRectangle(0, 0, len, thick, bracket);
    DrawRectangle(0, 0, thick, len, bracket);
    DrawRectangle(sw - len, 0, len, thick, bracket);
    DrawRectangle(sw - thick, 0, thick, len, bracket);
    DrawRectangle(0, sh - thick, len, thick, bracket);
    DrawRectangle(0, sh - len, thick, len, bracket);
    DrawRectangle(sw - len, sh - thick, len, thick, bracket);
    DrawRectangle(sw - thick, sh - len, thick, len, bracket);

    /* Perspective floor lines converging toward center-bottom */
    int van_x = sw / 2;
    int van_y = (int)((float)sh * 0.62f);
    int margin = sw / 8;
    DrawLineEx((Vector2){(float)margin, (float)sh}, (Vector2){(float)van_x, (float)van_y}, 1.0f,
               line);
    DrawLineEx((Vector2){(float)(sw - margin), (float)sh}, (Vector2){(float)van_x, (float)van_y},
               1.0f, line);
    DrawLineEx((Vector2){(float)(sw / 2 - margin), (float)sh},
               (Vector2){(float)van_x, (float)van_y + 20.0f}, 1.0f, Fade(MD_COL_STEEL, hub_a * 0.18f));
    DrawLineEx((Vector2){(float)(sw / 2 + margin), (float)sh},
               (Vector2){(float)van_x, (float)van_y + 20.0f}, 1.0f, Fade(MD_COL_STEEL, hub_a * 0.18f));
}

/* Corps after-action header strip — paperwork band under brand. */
static void md_menu_draw_header_strip(int sw, int y, int h, float hub_a)
{
    if (hub_a < 0.05f) {
        return;
    }
    int strip_w = (sw > 1400) ? 520 : 420;
    int strip_x = (sw - strip_w) / 2;
    md_menu_draw_paper_panel(strip_x, y, strip_w, h, hub_a * 0.75f, false);
    DrawRectangle(strip_x + 8, y + h - 4, strip_w - 16, 2, Fade(MD_COL_RUST, hub_a * 0.40f));
}

static void md_menu_draw_soft_veil(int sw, int sh, unsigned char alpha)
{
    /* Edge-only darkening — mid-frame must keep hangar + Frames visible. */
    if (alpha < 8) {
        return;
    }
    Color edge = {10, 9, 8, alpha};
    int band = sh / 7;
    if (band < 48) {
        band = 48;
    }
    DrawRectangle(0, 0, sw, band, edge);
    DrawRectangle(0, sh - band, sw, band, edge);
    int side = sw / 12;
    if (side < 28) {
        side = 28;
    }
    DrawRectangle(0, 0, side, sh, edge);
    DrawRectangle(sw - side, 0, side, sh, edge);

    /* Thin bottom CTA strip — leave mid-frame open for twins */
    int strip_h = sh / 4;
    DrawRectangle(0, sh - strip_h, sw, strip_h, (Color){12, 11, 9, (unsigned char)(alpha / 3 + 16)});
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

/* Soft lattice plate for Imprint Scar shelf — defeated = cracked / dimmer. */
static void md_menu_draw_scar_plate(float cx, float cy, float scale, bool defeated, bool invited,
                                    bool scarred, float t)
{
    float a = defeated ? 0.42f : 0.82f;
    if (scarred) {
        a *= 0.88f;
    }
    Color plate = Fade(kMercurySoft, a);
    Color rim = Fade(kMercury, a * (invited ? 0.95f : 0.70f));
    Color grid = Fade((Color){20, 28, 34, 255}, a * 0.90f);

    float rx = 11.0f * scale;
    float ry = 14.0f * scale;

    if (invited && !defeated) {
        float breath = 0.35f + 0.25f * (0.5f + 0.5f * sinf(t * 2.1f));
        DrawEllipse((int)cx, (int)cy, rx + 4.0f * scale, ry + 4.0f * scale, Fade(kEmber, breath));
    }

    DrawEllipse((int)cx, (int)cy, rx + 1.5f * scale, ry + 1.5f * scale, rim);
    DrawEllipse((int)cx, (int)cy, rx, ry, plate);
    /* Lattice grid — science underneath, not a magic sigil */
    DrawLineEx((Vector2){cx - rx * 0.55f, cy - ry * 0.35f},
               (Vector2){cx + rx * 0.55f, cy - ry * 0.35f}, 1.0f * scale, grid);
    DrawLineEx((Vector2){cx - rx * 0.55f, cy}, (Vector2){cx + rx * 0.55f, cy}, 1.0f * scale, grid);
    DrawLineEx((Vector2){cx - rx * 0.55f, cy + ry * 0.35f},
               (Vector2){cx + rx * 0.55f, cy + ry * 0.35f}, 1.0f * scale, grid);
    DrawLineEx((Vector2){cx - rx * 0.25f, cy - ry * 0.55f},
               (Vector2){cx - rx * 0.25f, cy + ry * 0.55f}, 1.0f * scale, grid);
    DrawLineEx((Vector2){cx + rx * 0.25f, cy - ry * 0.55f},
               (Vector2){cx + rx * 0.25f, cy + ry * 0.55f}, 1.0f * scale, grid);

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

/* RF6: Imprint Scar shelf — owned facets as lattice plates (invite-only rematch). */
static void md_menu_draw_scar_shelf(const MdGame *game, int sw, int sh, float t, float hub_a)
{
    if (game == NULL || !md_facet_any_owned(&game->facets) || hub_a < 0.05f) {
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

    const char *hdr = "IMPRINT SCARS";
    int hw = MeasureText(hdr, 12);
    DrawText(hdr, (int)wall_x - hw / 2, (int)(start_y - 22.0f * scale), 12,
             Fade(kStoneDim, 0.85f * hub_a));

    bool scarred = game->profile.shatter_scar;
    for (int i = 0; i < n; ++i) {
        int slot = owned[i];
        const MdFacetSlot *s = &game->facets.slots[slot];
        bool invited = (slot == game->facets.invite_slot);
        float cy = start_y + (float)i * gap;
        md_menu_draw_scar_plate(wall_x, cy, scale, s->defeated, invited, scarred, t);
    }
}

/* RF6: Dogtag board — after-action echo titles (magnets, not trophies). */
static void md_menu_draw_dogtag_board(const MdGame *game, int sw, int sh, float hub_a)
{
    if (game == NULL || hub_a < 0.05f) {
        return;
    }
    int n = md_riftrun_ghost_count();
    float board_x = (float)sw * 0.78f;
    if (board_x < (float)sw - 280.0f) {
        board_x = (float)sw - 280.0f;
    }
    float board_y = (float)sh * 0.22f;
    int board_w = 240;
    int board_h = 28 + (n > 0 ? (n < 6 ? n : 6) * 28 : 24);

    DrawRectangle((int)board_x - 8, (int)board_y - 8, board_w + 16, board_h + 16,
                  Fade((Color){18, 16, 14, 255}, 0.72f * hub_a));
    md_menu_draw_paper_panel((int)board_x - 4, (int)board_y - 4, board_w + 8, board_h + 8,
                             hub_a * 0.65f, false);
    DrawRectangleLinesEx(
        (Rectangle){board_x - 8.0f, board_y - 8.0f, (float)(board_w + 16), (float)(board_h + 16)},
        1.0f, Fade(kStoneDim, 0.55f * hub_a));

    const char *hdr = "DOGTAG BOARD";
    DrawText(hdr, (int)board_x, (int)board_y, 14, Fade(kEmber, 0.80f * hub_a));
    DrawText("ECHO COPIES", (int)board_x, (int)board_y + 16, 12, Fade(kStoneDim, 0.90f * hub_a));

    if (n <= 0) {
        DrawText("No copies filed", (int)board_x, (int)board_y + 40, 14,
                 Fade(kStoneDim, 0.70f * hub_a));
        return;
    }

    int show = n < 6 ? n : 6;
    for (int i = 0; i < show; ++i) {
        const MdRiftGhost *g = md_riftrun_ghost_at(i);
        if (g == NULL || !g->occupied) {
            continue;
        }
        int ty = (int)board_y + 40 + i * 28;
        /* Metal dogtag plate */
        DrawRectangle((int)board_x, ty, board_w - 8, 22, Fade((Color){42, 44, 40, 255}, 0.90f * hub_a));
        DrawRectangleLinesEx((Rectangle){board_x, (float)ty, (float)(board_w - 8), 22.0f}, 1.0f,
                             Fade(kMercury, 0.35f * hub_a));
        DrawCircle((int)board_x + 8, ty + 11, 3.0f, Fade(kStoneDim, 0.80f * hub_a)); /* magnet hole */
        char row[48];
        snprintf(row, sizeof(row), "%s", g->title);
        DrawText(row, (int)board_x + 18, ty + 4, 14,
                 Fade(g->cleared ? kMercurySoft : kStone, 0.92f * hub_a));
    }
    if (n > 6) {
        char more[24];
        snprintf(more, sizeof(more), "+%d filed", n - 6);
        DrawText(more, (int)board_x, (int)board_y + 40 + show * 28, 12,
                 Fade(kStoneDim, 0.75f * hub_a));
    }
}

void md_menu_init(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->menu.cursor = MD_MENU_RIFT_RUN; /* RF0: Descent is the default verb */
    game->menu.shatter_confirm = false;
    game->menu.boot_timer = 0.0f;
    game->menu.hub_enter = 1.0f; /* instant Bay 7 when not arriving from splash */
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

    /* Presence fade when Bay 7 arrives from boot (or Credits replay). */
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

    /* Snap off deferred gym rows if a stale cursor lands there. */
    if (!md_menu_entry_primary(game, (MdMenuEntry)game->menu.cursor)) {
        game->menu.cursor = MD_MENU_RIFT_RUN;
    }

    int cursor = game->menu.cursor;
    if (md_menu_nav_primary(game, &cursor)) {
        game->menu.cursor = cursor;
        game->menu.shatter_confirm = false;
        md_audio_play(MD_SFX_UI_MOVE);
    }

    /* [ ] cycles Imprint Scar invite among owned scars (Left/Right stay menu nav). */
    if (md_menu_scar_invite_open(game)) {
        if (IsKeyPressed(KEY_LEFT_BRACKET)) {
            if (md_facet_cycle_invite(&game->facets, -1)) {
                md_facet_collection_save(&game->facets);
                md_audio_play(MD_SFX_UI_MOVE);
            }
        } else if (IsKeyPressed(KEY_RIGHT_BRACKET)) {
            if (md_facet_cycle_invite(&game->facets, +1)) {
                md_facet_collection_save(&game->facets);
                md_audio_play(MD_SFX_UI_MOVE);
            }
        }
    }

    if (!md_input_menu_confirm()) {
        return;
    }

    /* Refuse confirm on deferred primary verbs (handlers remain for later phases). */
    if (!md_menu_entry_primary(game, (MdMenuEntry)game->menu.cursor)) {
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
            snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                     "Purge live echo. Scars remain.");
            game->menu.whisper_timer = 4.5f;
            break;
        }
        /* RF6: Purge Echo Line — wipe live echo; Imprint Scars + dogtags stay. */
        md_rival_shatter();
        game->fight.rival_awakening = 0;
        md_rival_end_facet();
        game->fight.facet_duel = false;
        if (md_facet_any_owned(&game->facets) || md_riftrun_ghost_count() > 0) {
            game->profile.shatter_scar = true;
            md_profile_save(&game->profile);
        }
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "The lattice does not forget. You only silence the live copy.");
        game->menu.whisper_timer = 5.0f;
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
        const char *tag = "REDLINE SECTOR";
        int tw = MeasureText(tag, 18);
        DrawText(tag, (sw - tw) / 2, below, 18,
                 Fade((Color){155, 160, 165, 255}, a * 0.62f * pulse));

        char ver[72];
        snprintf(ver, sizeof(ver), "v%s  ·  %s", MD_VERSION_STRING, MD_VERSION_CODENAME);
        int vw = MeasureText(ver, 14);
        DrawText(ver, (sw - vw) / 2, below + 26, 14,
                 Fade(kMercurySoft, a * 0.42f * (0.75f + 0.25f * pulse)));
        return;
    }

    /* Bay 7 presence — ease in after boot. */
    float he = game->menu.hub_enter;
    if (he < 0.0f) {
        he = 0.0f;
    }
    if (he > 1.0f) {
        he = 1.0f;
    }
    float hub_a = he * he * (3.0f - 2.0f * he); /* smoothstep */

    /* Shatter scar: lighter bay veil — keep hangar readable. */
    unsigned char veil = game->profile.shatter_scar ? (unsigned char)48 : (unsigned char)28;
    veil = (unsigned char)((float)veil * (0.55f + 0.45f * hub_a));
    md_menu_draw_soft_veil(sw, sh, veil);
    md_menu_draw_depth_cues(sw, sh, hub_a);
    if (game->profile.shatter_scar) {
        DrawRectangle(0, sh / 5, sw, (sh * 3) / 5, (Color){8, 7, 6, (unsigned char)(18.0f * hub_a)});
    }

    /* Brand — breathing hero signal */
    float brand_breath = 0.88f + 0.12f * (0.5f + 0.5f * sinf(t * 1.35f));
    int brand_size = (sw > 1400) ? 64 : 52;
    int brand_y = (int)(sh * 0.07f);
    if (brand_y < 36) {
        brand_y = 36;
    }
    md_menu_draw_brand_split(cx, brand_y, brand_size, hub_a * brand_breath);
    md_menu_draw_bay_signage(sw, sh, hub_a, t);

    /* Scars owned: lattice glyph under the brand rule. */
    if (md_facet_any_owned(&game->facets)) {
        md_menu_draw_memory_glyph(cx, brand_y + brand_size + 18, hub_a, t);
    }

    /* After-action terminal header under brand */
    char chronicle[128];
    md_profile_chronicle(&game->profile, game->fight.rival_awakening, chronicle, (int)sizeof(chronicle));
    int chron_y = brand_y + brand_size + 22;
    if (md_facet_any_owned(&game->facets)) {
        chron_y += 16;
    }
    md_menu_draw_header_strip(sw, chron_y - 6, 58, hub_a);
    {
        const char *bay = "BAY 7  ·  DETACHMENT BRD-14  ·  AFTER-ACTION";
        int bw = MeasureText(bay, 16);
        DrawText(bay, (sw - bw) / 2, chron_y, 16, Fade(kStoneDim, 0.90f * hub_a));
        chron_y += 20;
        const char *sector = "REDLINE SECTOR";
        int swt = MeasureText(sector, 14);
        DrawText(sector, (sw - swt) / 2, chron_y, 14, Fade(kEmber, 0.55f * hub_a));
        chron_y += 22;
    }
    int cw = MeasureText(chronicle, 18);
    DrawText(chronicle, (sw - cw) / 2, chron_y, 18, Fade(kStone, 0.88f * hub_a));

    /* Imprint Scar shelf (left) + dogtag board (right). */
    md_menu_draw_scar_shelf(game, sw, sh, t, hub_a);
    md_menu_draw_dogtag_board(game, sw, sh, hub_a);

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
                 Fade(kMercurySoft, fade * breath * hub_a));
    }

    /* Soft first-run hint — one line near the menu, never blocks. */
    if (!game->profile.tutorial_done && md_riftrun_ghost_count() <= 0) {
        float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.7f));
        const char *tip = "Dogtag board empty.  DESCENT opens the shaft  ·  Esc aborts a sortie";
        int tip_w = MeasureText(tip, 16);
        int tip_y = chron_y + ((game->menu.whisper_timer > 0.0f) ? 56 : 30);
        DrawText(tip, (sw - tip_w) / 2, tip_y, 16, Fade(kEmber, (0.50f + 0.35f * breath) * hub_a));
    } else if (md_riftrun_ghost_count() > 0 && !game->profile.whisper_dogtag_seen) {
        /* Tip drawn until maybe_whisper fires; then dogtag flag clears this. */
        float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 1.7f));
        const char *tip = "First dogtag on the wall — rematch as Echo Copies from DESCENT";
        int tip_w = MeasureText(tip, 16);
        int tip_y = chron_y + ((game->menu.whisper_timer > 0.0f) ? 56 : 30);
        DrawText(tip, (sw - tip_w) / 2, tip_y, 16, Fade(kMercurySoft, (0.50f + 0.35f * breath) * hub_a));
    }

    /* Purge confirm subtext — Directive 14-C */
    if (game->menu.shatter_confirm && (MdMenuEntry)game->menu.cursor == MD_MENU_SHATTER) {
        const char *confirm = "Confirm PURGE ECHO LINE  ·  Behavioral scars persist per Directive 14-C";
        int conf_w = MeasureText(confirm, 14);
        DrawText(confirm, (sw - conf_w) / 2, sh - 56, 14, Fade(kMercurySoft, 0.85f * hub_a));
    }

    /* Menu stack — Descent CTA + invite Scar + Purge + Settings/Controls/Credits/Quit. */
    static const char *labels[MD_MENU_ENTRY_COUNT] = {
        "DUEL", "Past Self", "Imprint Scar", "Facet Fusion", "Trials", "DESCENT", "Practice",
        "Settings", "Controls", "Chronicle", "Credits", "Purge Echo Line", "Quit"
    };

    float cta_pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf(t * 2.4f));
    const int row_h = 26;
    const int descent_gap = 34;
    int primary_n = md_menu_primary_count(game);
    int stack_bottom = sh - 28;
    int stack_y = stack_bottom - (primary_n - 1) * row_h - descent_gap;
    int chron_clear = chron_y + (!game->profile.tutorial_done ? 78 : 56);
    if (game->menu.shatter_confirm) {
        chron_clear += 8;
    }
    if (stack_y < chron_clear) {
        /* Prefer compressing toward the bottom over covering twins. */
        stack_y = chron_clear;
    }

    int draw_i = 0;
    for (int oi = 0; oi < kBay7PrimaryOrderCount; ++oi) {
        int i = (int)kBay7PrimaryOrder[oi];
        if (!md_menu_entry_primary(game, (MdMenuEntry)i)) {
            continue;
        }
        bool sel = (i == game->menu.cursor);
        bool disabled = (i == MD_MENU_RIFT_RUN && !md_riftrun_unlocked(&game->profile));
        bool primary = (i == MD_MENU_RIFT_RUN);
        bool purge = (i == MD_MENU_SHATTER);
        bool scar = (i == MD_MENU_FACE_FACET);

        const char *label = labels[i];
        char scar_label[64];
        if (scar && md_menu_scar_invite_open(game)) {
            MdFacetArchetype arch = game->facets.slots[game->facets.invite_slot].arch;
            snprintf(scar_label, sizeof(scar_label), "Imprint Scar  ·  %s",
                     md_facet_archetype_title(arch));
            label = scar_label;
        }
        if (purge && game->menu.shatter_confirm && sel) {
            label = "Confirm Purge";
        }
        int size = primary ? (sel ? 34 : 30) : (sel ? 22 : 18);
        int lw = MeasureText(label, size);
        int x = (sw - lw) / 2;
        /* DESCENT at stack top; secondary rows step tightly under it. */
        int y = (draw_i == 0) ? stack_y : (stack_y + descent_gap + (draw_i - 1) * row_h);

        Color c;
        if (disabled) {
            c = Fade((Color){70, 72, 76, 160}, hub_a);
        } else if (primary) {
            float glow = sel ? (0.75f + 0.25f * cta_pulse) : (0.55f + 0.20f * cta_pulse);
            c = Fade(kEmberHot, glow * hub_a);
            if (sel) {
                /* Laminated sortie card behind DESCENT CTA */
                md_menu_draw_paper_panel(x - 24, y - 8, lw + 48, size + 20, hub_a * 0.55f, true);
                DrawText(label, x - 1, y + 1, size, Fade(kEmber, (0.35f + 0.25f * cta_pulse) * hub_a));
                DrawRectangle(x - 18, y + size + 6, lw + 36, 2,
                              Fade(kEmber, (0.40f + 0.35f * cta_pulse) * hub_a));
            }
        } else if (purge && sel) {
            c = Fade((Color){255, 150, 120, 255}, 0.95f * hub_a);
            DrawRectangle(x - 14, y + size / 2 - 1, 6, 3, Fade((Color){255, 120, 90, 255}, 0.70f * hub_a));
        } else if (scar && sel) {
            c = Fade(kMercurySoft, 0.95f * hub_a);
            DrawRectangle(x - 14, y + size / 2 - 1, 6, 3, Fade(kMercury, 0.70f * hub_a));
        } else if (sel) {
            c = Fade(kStone, 0.95f * hub_a);
            DrawRectangle(x - 14, y + size / 2 - 1, 6, 3, Fade(kMercury, 0.70f * hub_a));
        } else {
            c = Fade(kStoneDim, 0.75f * hub_a);
        }

        DrawText(label, x, y, size, c);
        draw_i += 1;
    }
}
