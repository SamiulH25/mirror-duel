#include "render/stats.h"

#include "core/mastery.h"
#include "core/profile.h"
#include "fight/input.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <stdio.h>

void md_stats_open(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    game->scene_before_controls = game->scene;
    game->scene = MD_SCENE_STATS;
}

void md_stats_update(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    if (md_input_menu_back() || md_input_menu_confirm()) {
        MdScene ret = game->scene_before_controls;
        if (ret == MD_SCENE_STATS || ret == MD_SCENE_BOOT) {
            ret = MD_SCENE_MENU;
        }
        game->scene = ret;
    }
}

void md_stats_draw(const MdGame *game)
{
    if (game == NULL) {
        return;
    }
    const MdProfile *p = &game->profile;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();
    DrawRectangle(0, 0, sw, sh, (Color){8, 9, 12, 230});
    DrawText("CHRONICLE", (sw - MeasureText("CHRONICLE", 36)) / 2, 64, 36,
             (Color){255, 175, 90, 255});

    char line[128];
    int y = 140;
    snprintf(line, sizeof(line), "Duels          %u", p->matches_played);
    DrawText(line, sw / 2 - 140, y, 22, (Color){210, 200, 190, 240});
    y += 32;
    snprintf(line, sizeof(line), "Wins / Losses  %u / %u", p->matches_won, p->matches_lost);
    DrawText(line, sw / 2 - 140, y, 22, (Color){210, 200, 190, 240});
    y += 32;
    float wr = (p->matches_played > 0)
                   ? (100.0f * (float)p->matches_won / (float)p->matches_played)
                   : 0.0f;
    snprintf(line, sizeof(line), "Win rate       %.0f%%", wr);
    DrawText(line, sw / 2 - 140, y, 22, (Color){210, 200, 190, 240});
    y += 32;
    snprintf(line, sizeof(line), "Ring-outs      %u", p->ring_outs_caused);
    DrawText(line, sw / 2 - 140, y, 22, (Color){210, 200, 190, 240});
    y += 32;
    int fav = md_profile_favorite_weapon(p);
    MdWeaponId fav_w = (MdWeaponId)fav;
    const char *fav_title = md_mastery_title(fav_w, p);
    snprintf(line, sizeof(line), "Favorite arm   %s", md_weapon_name(fav_w));
    DrawText(line, sw / 2 - 140, y, 22, (Color){120, 210, 230, 240});
    y += 28;
    snprintf(line, sizeof(line), "               %s", fav_title);
    DrawText(line, sw / 2 - 140, y, 18, (Color){255, 175, 95, 220});
    if (md_mastery_has_apex_nick(p, fav_w)) {
        DrawText(" · nick", sw / 2 - 140 + MeasureText(line, 18), y, 16,
                 (Color){110, 210, 230, 200});
    }
    y += 36;
    snprintf(line, sizeof(line), "Legend         %s", md_legend_name(md_profile_legend(p)));
    DrawText(line, sw / 2 - 140, y, 22, (Color){255, 185, 90, 245});

    DrawText("Esc · Confirm  return", (sw - MeasureText("Esc · Confirm  return", 16)) / 2, sh - 48,
             16, (Color){150, 145, 138, 220});
}
