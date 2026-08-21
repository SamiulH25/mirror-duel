#include "core/settings.h"

#include "raylib.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "core/fsutil.h"

void md_settings_init_defaults(MdSettings *s)
{
    if (s == NULL) {
        return;
    }
    memset(s, 0, sizeof(*s));
    s->vol_master = 1.0f;
    s->vol_sfx = 1.0f;
    s->vol_bed = 1.0f;
    s->vol_ui = 1.0f;
    s->shake_scale = 1.0f;
    s->reduce_flash = false;
    s->fullscreen = false;
    s->vsync = true;
    s->rumble = true;
    s->best_of = 5;
    s->hp_mode = 0;
    s->time_limit_sec = 0.0f;
    /* P14 presentation + arena options */
    s->grade_grain = 1.0f;
    s->grade_ca = 1.0f;
    s->grade_vignette = 1.0f;
    s->arena_season = 0;
    s->living_floor = 0;
}

bool md_settings_load(MdSettings *s)
{
    if (s == NULL) {
        return false;
    }
    md_settings_init_defaults(s);
    FILE *f = fopen(MD_SETTINGS_PATH, "r");
    if (f == NULL) {
        return false;
    }
    int flash = 0, full = 0, vs = 1, rum = 1, best = 5, hp = 0;
    float master = 1.0f, sfx = 1.0f, bed = 1.0f, ui = 1.0f, shake = 1.0f, tlim = 0.0f;
    /* P14 keys are optional: older saves leave defaults for anything absent. */
    float g_grain = 1.0f, g_ca = 1.0f, g_vig = 1.0f;
    int season = 0, living = 0;
    int n = fscanf(f,
                   "master %f\nsfx %f\nbed %f\nui %f\nshake %f\nflash %d\nfull %d\nvsync %d\nrumble %d\nbest_of %d\nhp_mode %d\ntime %f\n"
                   "grain %f\nca %f\nvign %f\nseason %d\nliving %d\n",
                   &master, &sfx, &bed, &ui, &shake, &flash, &full, &vs, &rum, &best, &hp, &tlim,
                   &g_grain, &g_ca, &g_vig, &season, &living);
    fclose(f);
    if (n < 5) {
        return false;
    }
    s->vol_master = master;
    s->vol_sfx = sfx;
    s->vol_bed = bed;
    s->vol_ui = ui;
    s->shake_scale = shake;
    s->reduce_flash = flash != 0;
    s->fullscreen = full != 0;
    s->vsync = vs != 0;
    s->rumble = rum != 0;
    if (best == 3 || best == 5 || best == 7) {
        s->best_of = best;
    }
    s->hp_mode = (hp != 0) ? 1 : 0;
    if (tlim < 0.0f) {
        tlim = 0.0f;
    }
    s->time_limit_sec = tlim;
    s->grade_grain = (g_grain > 0.05f && g_grain <= 1.0f) ? g_grain : 1.0f;
    s->grade_ca = (g_ca > 0.05f && g_ca <= 1.0f) ? g_ca : 1.0f;
    s->grade_vignette = (g_vig > 0.05f && g_vig <= 1.0f) ? g_vig : 1.0f;
    s->arena_season = (season >= 0 && season <= 3) ? season : 0;
    s->living_floor = (living != 0) ? 1 : 0;
    return true;
}

bool md_settings_save(const MdSettings *s)
{
    if (s == NULL) {
        return false;
    }
    md_mkdir("saves");
    FILE *f = fopen(MD_SETTINGS_PATH, "w");
    if (f == NULL) {
        return false;
    }
    fprintf(f,
            "master %.3f\nsfx %.3f\nbed %.3f\nui %.3f\nshake %.3f\nflash %d\nfull %d\nvsync %d\nrumble %d\nbest_of %d\nhp_mode %d\ntime %.1f\n"
            "grain %.2f\nca %.2f\nvign %.2f\nseason %d\nliving %d\n",
            s->vol_master, s->vol_sfx, s->vol_bed, s->vol_ui, s->shake_scale,
            s->reduce_flash ? 1 : 0, s->fullscreen ? 1 : 0, s->vsync ? 1 : 0, s->rumble ? 1 : 0,
            s->best_of, s->hp_mode, s->time_limit_sec,
            s->grade_grain, s->grade_ca, s->grade_vignette, s->arena_season, s->living_floor);
    fclose(f);
    return true;
}

int md_settings_rounds_to_win(const MdSettings *s)
{
    if (s == NULL) {
        return 3;
    }
    if (s->best_of == 7) {
        return 4;
    }
    if (s->best_of == 5) {
        return 3;
    }
    return 2; /* best of 3 */
}

float md_settings_hp_max(const MdSettings *s)
{
    if (s != NULL && s->hp_mode != 0) {
        return 150.0f; /* tank */
    }
    return 100.0f;
}

void md_settings_apply_display(const MdSettings *s)
{
    if (s == NULL) {
        return;
    }
    if (s->vsync) {
        SetTargetFPS(MD_TICK_HZ);
    } else {
        SetTargetFPS(0);
    }

    /* Native-res borderless fullscreen — avoids blurry 720p stretch.
     * Exclusive ToggleFullscreen keeps the window framebuffer and upscales. */
    const bool want_full = s->fullscreen;

    if (want_full) {
        if (IsWindowFullscreen()) {
            ToggleFullscreen();
        }
        if (!IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
            ToggleBorderlessWindowed();
        }
    } else {
        if (IsWindowState(FLAG_BORDERLESS_WINDOWED_MODE)) {
            ToggleBorderlessWindowed();
        }
        if (IsWindowFullscreen()) {
            ToggleFullscreen();
        }
        /* Restore design window after leaving fullscreen. */
        if (GetScreenWidth() != MD_WINDOWED_WIDTH || GetScreenHeight() != MD_WINDOWED_HEIGHT) {
            SetWindowSize(MD_WINDOWED_WIDTH, MD_WINDOWED_HEIGHT);
        }
    }
}

/* Push match defaults onto a fight (rounds / hp / timer). Safe to call before reset. */
void md_settings_apply_to_fight(const MdSettings *s, MdFightState *fight)
{
    if (fight == NULL) {
        return;
    }
    fight->rounds_to_win = md_settings_rounds_to_win(s);
    fight->hp_max_setting = md_settings_hp_max(s);
    fight->round_time_limit = (s != NULL) ? s->time_limit_sec : 0.0f;
    fight->round_time_left = fight->round_time_limit;
    if (s != NULL) {
        fight->rumble_enabled = s->rumble;
        fight->shake_scale = s->shake_scale;
        fight->reduce_flash = s->reduce_flash;
    } else {
        fight->rumble_enabled = false;
        fight->shake_scale = 1.0f;
        fight->reduce_flash = false;
    }
}
