#include "render/settings_ui.h"
#include "render/ui.h"

#include "arena/arena_def.h"
#include "audio/audio.h"
#include "core/settings.h"
#include "fight/input.h"
#include "render/post.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>

static int s_cursor = 0;

enum {
    MD_SET_ROW_MASTER = 0,
    MD_SET_ROW_SFX,
    MD_SET_ROW_BED,
    MD_SET_ROW_UI,
    MD_SET_ROW_SHAKE,
    MD_SET_ROW_FLASH,
    MD_SET_ROW_FULL,
    MD_SET_ROW_VSYNC,
    MD_SET_ROW_RUMBLE,
    MD_SET_ROW_BESTOF,
    MD_SET_ROW_HP,
    MD_SET_ROW_TIME,
    MD_SET_ROW_GRAIN,
    MD_SET_ROW_CA,
    MD_SET_ROW_VIGN,
    MD_SET_ROW_SEASON,
    MD_SET_ROW_LIVING,
    MD_SET_ROW_COUNT
};

void md_settings_ui_open(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->scene_before_controls = game->scene;
    if (game->scene_before_controls == MD_SCENE_SETTINGS) {
        game->scene_before_controls = MD_SCENE_MENU;
    }
    game->scene = MD_SCENE_SETTINGS;
    s_cursor = 0;
}

void md_settings_ui_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    MdSettings *s = &game->settings;

    /* Vertical list only — Left/Right adjust values, must not move the cursor. */
    bool up = IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W) ||
              (md_input_gamepad_connected() &&
               IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_UP));
    bool down = IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S) ||
                (md_input_gamepad_connected() &&
                 IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_DOWN));

    if (md_input_gamepad_connected()) {
        float ly = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_Y);
        static int s_stick_cooldown = 0;
        if (s_stick_cooldown > 0) {
            s_stick_cooldown -= 1;
        } else if (fabsf(ly) > 0.55f) {
            if (ly < 0.0f) {
                up = true;
            } else {
                down = true;
            }
            s_stick_cooldown = 12;
        }
    }

    if (up) {
        s_cursor -= 1;
        if (s_cursor < 0) {
            s_cursor = MD_SET_ROW_COUNT - 1;
        }
        md_audio_play(MD_SFX_UI_MOVE);
    } else if (down) {
        s_cursor += 1;
        if (s_cursor >= MD_SET_ROW_COUNT) {
            s_cursor = 0;
        }
        md_audio_play(MD_SFX_UI_MOVE);
    }

    bool left = IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A) ||
                (md_input_gamepad_connected() &&
                 IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_LEFT));
    bool right = IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D) ||
                 (md_input_gamepad_connected() &&
                  IsGamepadButtonPressed(0, GAMEPAD_BUTTON_LEFT_FACE_RIGHT));

    if (md_input_gamepad_connected()) {
        float lx = GetGamepadAxisMovement(0, GAMEPAD_AXIS_LEFT_X);
        static int s_stick_x_cooldown = 0;
        if (s_stick_x_cooldown > 0) {
            s_stick_x_cooldown -= 1;
        } else if (fabsf(lx) > 0.55f) {
            if (lx < 0.0f) {
                left = true;
            } else {
                right = true;
            }
            s_stick_x_cooldown = 12;
        }
    }

    if (left || right) {
        float dir = left ? -1.0f : 1.0f;
        switch (s_cursor) {
        case MD_SET_ROW_MASTER:
            s->vol_master += dir * 0.05f;
            break;
        case MD_SET_ROW_SFX:
            s->vol_sfx += dir * 0.05f;
            break;
        case MD_SET_ROW_BED:
            s->vol_bed += dir * 0.05f;
            break;
        case MD_SET_ROW_UI:
            s->vol_ui += dir * 0.05f;
            break;
        case MD_SET_ROW_SHAKE:
            s->shake_scale += dir * 0.05f;
            break;
        case MD_SET_ROW_FLASH:
            s->reduce_flash = !s->reduce_flash;
            break;
        case MD_SET_ROW_FULL:
            s->fullscreen = !s->fullscreen;
            md_settings_apply_display(s);
            break;
        case MD_SET_ROW_VSYNC:
            s->vsync = !s->vsync;
            md_settings_apply_display(s);
            break;
        case MD_SET_ROW_RUMBLE:
            s->rumble = !s->rumble;
            break;
        case MD_SET_ROW_BESTOF:
            if (dir < 0.0f) {
                s->best_of = (s->best_of == 7) ? 5 : (s->best_of == 5) ? 3 : 7;
            } else {
                s->best_of = (s->best_of == 3) ? 5 : (s->best_of == 5) ? 7 : 3;
            }
            break;
        case MD_SET_ROW_HP:
            s->hp_mode = s->hp_mode ? 0 : 1;
            break;
        case MD_SET_ROW_TIME:
            s->time_limit_sec += dir * 15.0f;
            if (s->time_limit_sec < 0.0f) {
                s->time_limit_sec = 0.0f;
            }
            if (s->time_limit_sec > 180.0f) {
                s->time_limit_sec = 180.0f;
            }
            break;
        case MD_SET_ROW_GRAIN:
            s->grade_grain += dir * 0.1f;
            break;
        case MD_SET_ROW_CA:
            s->grade_ca += dir * 0.1f;
            break;
        case MD_SET_ROW_VIGN:
            s->grade_vignette += dir * 0.1f;
            break;
        case MD_SET_ROW_SEASON:
            s->arena_season = ((s->arena_season + (dir < 0.0f ? 3 : 1)) % 4);
            md_arena_set_season(s->arena_season);
            break;
        case MD_SET_ROW_LIVING:
            s->living_floor = s->living_floor ? 0 : 1;
            break;
        default:
            break;
        }
        if (s->vol_master < 0.0f) {
            s->vol_master = 0.0f;
        }
        if (s->vol_master > 1.0f) {
            s->vol_master = 1.0f;
        }
        if (s->vol_sfx < 0.0f) {
            s->vol_sfx = 0.0f;
        }
        if (s->vol_sfx > 1.0f) {
            s->vol_sfx = 1.0f;
        }
        if (s->vol_bed < 0.0f) {
            s->vol_bed = 0.0f;
        }
        if (s->vol_bed > 1.0f) {
            s->vol_bed = 1.0f;
        }
        if (s->vol_ui < 0.0f) {
            s->vol_ui = 0.0f;
        }
        if (s->vol_ui > 1.0f) {
            s->vol_ui = 1.0f;
        }
        if (s->shake_scale < 0.0f) {
            s->shake_scale = 0.0f;
        }
        if (s->shake_scale > 1.0f) {
            s->shake_scale = 1.0f;
        }
        if (s->grade_grain < 0.1f) {
            s->grade_grain = 0.1f;
        }
        if (s->grade_grain > 1.0f) {
            s->grade_grain = 1.0f;
        }
        if (s->grade_ca < 0.0f) {
            s->grade_ca = 0.0f;
        }
        if (s->grade_ca > 1.0f) {
            s->grade_ca = 1.0f;
        }
        if (s->grade_vignette < 0.2f) {
            s->grade_vignette = 0.2f;
        }
        if (s->grade_vignette > 1.0f) {
            s->grade_vignette = 1.0f;
        }
        md_post_set_grade(s->grade_grain, s->grade_ca, s->grade_vignette);
        md_audio_apply_volumes(s);
        md_settings_save(s);
        md_audio_play(MD_SFX_UI_MOVE);
    }

    if (md_input_menu_back()) {
        md_audio_play(MD_SFX_UI_MOVE);
        MdScene ret = game->scene_before_controls;
        if (ret == MD_SCENE_SETTINGS || ret == MD_SCENE_BOOT) {
            ret = MD_SCENE_MENU;
        }
        game->scene = ret;
        md_settings_save(s);
    }
}

/* Extra vertical gap inserted before a section's first row (cumulative with row pitch). */
static int md_settings_row_y(int row_index, int base_y, int row_pitch, int section_gap)
{
    int y = base_y + row_index * row_pitch;
    /* Audio 0–3, Display 4–8, Match 9–11, Screen grade 12–14, Rift 15–16 */
    if (row_index >= MD_SET_ROW_SHAKE) {
        y += section_gap;
    }
    if (row_index >= MD_SET_ROW_BESTOF) {
        y += section_gap;
    }
    if (row_index >= MD_SET_ROW_GRAIN) {
        y += section_gap;
    }
    if (row_index >= MD_SET_ROW_SEASON) {
        y += section_gap;
    }
    return y;
}

static void md_settings_draw_section(int sw, int y, const char *label, Color accent)
{
    int lw = md_ui_measure(label, 14);
    int lx = sw / 2 - 160;
    md_ui_text(label, lx, y, 14, accent);
    DrawRectangle(lx + lw + 12, y + 8, 200, 1, Fade(accent, 0.35f));
}

void md_settings_ui_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    const MdSettings *s = &game->settings;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.0f));

    DrawRectangle(0, 0, sw, sh, (Color){8, 9, 12, 230});
    const char *title = "SETTINGS";
    int title_sz = 36;
    int tw = md_ui_measure(title, title_sz);
    int title_x = (sw - tw) / 2;
    md_ui_text(title, title_x + 1, 49, title_sz, Fade(BLACK, 0.40f));
    md_ui_text(title, title_x, 48, title_sz, (Color){255, 175, 90, 255});
    DrawRectangle(title_x, 48 + title_sz + 4, tw, 2, Fade((Color){255, 160, 70, 255}, 0.45f + 0.25f * pulse));

    static const char *kSeasonNames[4] = {"AUTO", "ASH", "FLOOD", "ECLIPSE"};

    char lines[MD_SET_ROW_COUNT][64];
    snprintf(lines[MD_SET_ROW_MASTER], 64, "Master volume    %.0f%%", s->vol_master * 100.0f);
    snprintf(lines[MD_SET_ROW_SFX], 64, "Hit SFX          %.0f%%", s->vol_sfx * 100.0f);
    snprintf(lines[MD_SET_ROW_BED], 64, "Music            %.0f%%", s->vol_bed * 100.0f);
    snprintf(lines[MD_SET_ROW_UI], 64, "UI sounds        %.0f%%", s->vol_ui * 100.0f);
    snprintf(lines[MD_SET_ROW_SHAKE], 64, "Camera shake     %.0f%%", s->shake_scale * 100.0f);
    snprintf(lines[MD_SET_ROW_FLASH], 64, "Reduce flash     %s", s->reduce_flash ? "ON" : "OFF");
    snprintf(lines[MD_SET_ROW_FULL], 64, "Fullscreen       %s", s->fullscreen ? "ON (native)" : "OFF");
    snprintf(lines[MD_SET_ROW_VSYNC], 64, "VSync            %s", s->vsync ? "ON" : "OFF");
    snprintf(lines[MD_SET_ROW_RUMBLE], 64, "Rumble           %s", s->rumble ? "ON" : "OFF");
    snprintf(lines[MD_SET_ROW_BESTOF], 64, "Best of          %d", s->best_of);
    snprintf(lines[MD_SET_ROW_HP], 64, "HP              %s", s->hp_mode ? "TANK" : "NORMAL");
    if (s->time_limit_sec <= 0.01f) {
        snprintf(lines[MD_SET_ROW_TIME], 64, "Round timer      OFF");
    } else {
        snprintf(lines[MD_SET_ROW_TIME], 64, "Round timer      %.0fs", s->time_limit_sec);
    }
    snprintf(lines[MD_SET_ROW_GRAIN], 64, "Film grain       %.0f%%", s->grade_grain * 100.0f);
    snprintf(lines[MD_SET_ROW_CA], 64, "Edge fringing    %.0f%%", s->grade_ca * 100.0f);
    snprintf(lines[MD_SET_ROW_VIGN], 64, "Corner shade     %.0f%%", s->grade_vignette * 100.0f);
    snprintf(lines[MD_SET_ROW_SEASON], 64, "Arena season     %s", kSeasonNames[s->arena_season % 4]);
    snprintf(lines[MD_SET_ROW_LIVING], 64, "Living floor     %s", s->living_floor ? "ON" : "OFF");

    const int base_y = 118;
    const int row_pitch = 26;
    const int section_gap = 28;
    const Color ember = (Color){255, 160, 70, 230};
    const Color merc = (Color){110, 200, 220, 220};
    const Color stone = (Color){170, 160, 148, 220};
    const Color violet = (Color){190, 160, 220, 220};

    md_settings_draw_section(sw, base_y - 22, "AUDIO", ember);
    md_settings_draw_section(sw, md_settings_row_y(MD_SET_ROW_SHAKE, base_y, row_pitch, section_gap) - 22,
                             "DISPLAY", stone);
    md_settings_draw_section(sw, md_settings_row_y(MD_SET_ROW_BESTOF, base_y, row_pitch, section_gap) - 22,
                             "MATCH", merc);
    md_settings_draw_section(sw, md_settings_row_y(MD_SET_ROW_GRAIN, base_y, row_pitch, section_gap) - 22,
                             "SCREEN", stone);
    md_settings_draw_section(sw, md_settings_row_y(MD_SET_ROW_SEASON, base_y, row_pitch, section_gap) - 22,
                             "RIFT", violet);

    for (int i = 0; i < MD_SET_ROW_COUNT; ++i) {
        bool sel = (i == s_cursor);
        Color c = sel ? (Color){255, 185, 90, 255} : (Color){180, 170, 160, 220};
        int y = md_settings_row_y(i, base_y, row_pitch, section_gap);
        int lx = sw / 2 - 160;
        if (sel) {
            DrawRectangle(lx - 18, y + 2, 4, 16, Fade(ember, 0.80f + 0.20f * pulse));
            DrawRectangle(lx - 10, y - 2, md_ui_measure(lines[i], 20) + 20, 24,
                          Fade((Color){36, 24, 14, 255}, 0.40f));
        }
        md_ui_text(lines[i], lx, y, 20, c);
    }
    md_ui_text("Up/Down select · Left/Right adjust · Esc back",
               (sw - md_ui_measure("Up/Down select · Left/Right adjust · Esc back", 16)) / 2,
               sh - 40, 16, (Color){140, 135, 128, 220});
}
