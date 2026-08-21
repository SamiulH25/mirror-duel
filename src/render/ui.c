#include "render/ui.h"

#include "render/fontdata.h"

#include <stdlib.h>
#include <string.h>

/* Display cut (stencil) takes over at and above this size; body mono below. */
#define MD_UI_DISPLAY_MIN_SIZE 26

/* Glyph set: ASCII + Latin-1/Latin-A + the punctuation the copy actually
 * uses (dashes, curly quotes, ellipsis, bullet, approx). */
static int s_codepoints[0x160 + 8];
static int s_codepoint_count;

typedef struct MdUiCachedFont {
    int size;
    Font font;
} MdUiCachedFont;

static MdUiCachedFont s_cache_body[24];
static int s_cache_body_n;
static MdUiCachedFont s_cache_display[16];
static int s_cache_display_n;
static bool s_codepoints_ready;

static void md_ui_ensure_codepoints(void)
{
    if (s_codepoints_ready) {
        return;
    }
    int n = 0;
    for (int c = 0x20; c <= 0x17F; c++) {
        s_codepoints[n++] = c;
    }
    static const int extras[] = {0x2013, 0x2014, 0x2018, 0x2019,
                                 0x201C, 0x201D, 0x2026, 0x2248};
    for (size_t i = 0; i < sizeof(extras) / sizeof(extras[0]); i++) {
        s_codepoints[n++] = extras[i];
    }
    s_codepoint_count = n;
    s_codepoints_ready = true;
}

/* Bake an atlas at exactly `size` so DrawTextEx renders 1:1 — no scaling,
 * no blur. Atlases are small (~a few hundred KB); the game uses ~a dozen
 * distinct sizes total. */
static Font md_ui_font_for(int size, bool display)
{
    md_ui_ensure_codepoints();
    MdUiCachedFont *cache = display ? s_cache_display : s_cache_body;
    int *count = display ? &s_cache_display_n : &s_cache_body_n;
    int cap = display ? (int)(sizeof(s_cache_display) / sizeof(s_cache_display[0]))
                      : (int)(sizeof(s_cache_body) / sizeof(s_cache_body[0]));

    for (int i = 0; i < *count; i++) {
        if (cache[i].size == size) {
            return cache[i].font;
        }
    }

    const unsigned char *data;
    int data_len;
    if (display) {
        data = MD_FONT_ALLERTA_TTF;
        data_len = MD_FONT_ALLERTA_TTF_LEN;
    } else {
        data = MD_FONT_PLEXMONO_TTF;
        data_len = MD_FONT_PLEXMONO_TTF_LEN;
    }

    Font f = LoadFontFromMemory(".ttf", (const void *)data, data_len, size,
                                s_codepoints, s_codepoint_count);
    if (IsFontValid(f)) {
        SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
    }

    if (*count < cap) {
        cache[*count].size = size;
        cache[*count].font = f;
        (*count)++;
    }
    return f;
}

static bool md_ui_wants_display(int size)
{
    return size >= MD_UI_DISPLAY_MIN_SIZE;
}

/* Pre-bake the sizes every screen leans on so first use never stalls on a
 * LoadFontFromMemory round trip mid-frame. */
void md_ui_warmup(void)
{
    static const int body_sizes[] = {11, 12, 13, 14, 15, 16, 18, 20, 24};
    static const int display_sizes[] = {26, 36, 48};
    for (size_t i = 0; i < sizeof(body_sizes) / sizeof(body_sizes[0]); i++) {
        md_ui_font_for(body_sizes[i], false);
    }
    for (size_t i = 0; i < sizeof(display_sizes) / sizeof(display_sizes[0]); i++) {
        md_ui_font_for(display_sizes[i], true);
    }
}

static void md_ui_draw(const char *text, int x, int y, int size, Color color)
{
    Font f = md_ui_font_for(size, md_ui_wants_display(size));
    if (!IsFontValid(f)) {
        /* Embedded data missing/corrupt — degrade to raylib default font. */
        DrawText(text, x, y, size, color);
        return;
    }
    DrawTextEx(f, text, (Vector2){(float)x, (float)y}, (float)size, 0.0f, color);
}

void md_ui_text(const char *text, int x, int y, int size, Color color)
{
    if (text == NULL) {
        return;
    }
    int o = (size >= 30) ? 3 : (size >= 16) ? 2 : 1;
    Color sh = {0, 0, 0, 190};
    md_ui_draw(text, x + o, y + o, size, sh);
    md_ui_draw(text, x, y, size, color);
}

void md_ui_text_center(const char *text, int cx, int y, int size, Color color)
{
    if (text == NULL) {
        return;
    }
    md_ui_text(text, cx - md_ui_measure(text, size) / 2, y, size, color);
}

int md_ui_measure(const char *text, int size)
{
    if (text == NULL) {
        return 0;
    }
    Font f = md_ui_font_for(size, md_ui_wants_display(size));
    if (!IsFontValid(f)) {
        return MeasureText(text, size);
    }
    Vector2 v = MeasureTextEx(f, text, (float)size, 0.0f);
    return (int)(v.x + 0.5f);
}

void md_ui_shutdown(void)
{
    for (int i = 0; i < s_cache_body_n; i++) {
        UnloadFont(s_cache_body[i].font);
    }
    for (int i = 0; i < s_cache_display_n; i++) {
        UnloadFont(s_cache_display[i].font);
    }
    s_cache_body_n = 0;
    s_cache_display_n = 0;
}
