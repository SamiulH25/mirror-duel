#include "render/stats.h"
#include "render/ui.h"
#include "core/daily.h"
#include "core/mastery.h"
#include "core/profile.h"
#include "core/wager.h"
#include "facet/facet.h"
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

/* Rival-exchange status line (set from game input handling). */
static char s_exchange_msg[96];

void md_stats_set_exchange_msg(const char *msg)
{
    if (msg != NULL) {
        snprintf(s_exchange_msg, sizeof(s_exchange_msg), "%s", msg);
    } else {
        s_exchange_msg[0] = '\0';
    }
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
    md_ui_text("CHRONICLE", (sw - md_ui_measure("CHRONICLE", 36)) / 2, 64, 36, (Color){255, 175, 90, 255});

    char line[128];
    int y = 140;
    snprintf(line, sizeof(line), "Duels          %u", p->matches_played);
    md_ui_text(line, sw / 2 - 140, y, 22, (Color){210, 200, 190, 240});
    y += 32;
    snprintf(line, sizeof(line), "Wins / Losses  %u / %u", p->matches_won, p->matches_lost);
    md_ui_text(line, sw / 2 - 140, y, 22, (Color){210, 200, 190, 240});
    y += 32;
    float wr = (p->matches_played > 0)
                   ? (100.0f * (float)p->matches_won / (float)p->matches_played)
                   : 0.0f;
    snprintf(line, sizeof(line), "Win rate       %.0f%%", wr);
    md_ui_text(line, sw / 2 - 140, y, 22, (Color){210, 200, 190, 240});
    y += 32;
    snprintf(line, sizeof(line), "Ring-outs      %u", p->ring_outs_caused);
    md_ui_text(line, sw / 2 - 140, y, 22, (Color){210, 200, 190, 240});
    y += 32;
    int fav = md_profile_favorite_weapon(p);
    MdWeaponId fav_w = (MdWeaponId)fav;
    const char *fav_title = md_mastery_title(fav_w, p);
    snprintf(line, sizeof(line), "Favorite arm   %s", md_weapon_name(fav_w));
    md_ui_text(line, sw / 2 - 140, y, 22, (Color){120, 210, 230, 240});
    y += 28;
    snprintf(line, sizeof(line), "               %s", fav_title);
    md_ui_text(line, sw / 2 - 140, y, 18, (Color){255, 175, 95, 220});
    if (md_mastery_has_apex_nick(p, fav_w)) {
        md_ui_text(" · nick", sw / 2 - 140 + md_ui_measure(line, 18), y, 16, (Color){110, 210, 230, 200});
    }
    y += 36;
    snprintf(line, sizeof(line), "Legend         %s", md_legend_name(md_profile_legend(p)));
    md_ui_text(line, sw / 2 - 140, y, 22, (Color){255, 185, 90, 245});
    y += 40;

    /* Nemesis — the archetype that beats you most. */
    int n_arch = -1, n_pct = 0, n_games = 0;
    const char *nem_line;
    if (md_profile_nemesis(p, &n_arch, &n_pct, &n_games)) {
        char nem[64];
        snprintf(nem, sizeof(nem), "%s", md_facet_archetype_title((MdFacetArchetype)n_arch));
        char nem_line_buf[160];
        snprintf(nem_line_buf, sizeof(nem_line_buf),
                 "Nemesis        %s · takes %d%% of %d bouts", nem, n_pct, n_games);
        nem_line = nem_line_buf;
    } else {
        snprintf(line, sizeof(line), "Nemesis        none yet");
        nem_line = line;
    }
    md_ui_text(nem_line, sw / 2 - 140, y, 20, (Color){200, 120, 140, 235});
    y += 30;
    int streak = p->daily_streak;
    int mod = md_daily_modifier(p);
    if (mod > 0) {
        snprintf(line, sizeof(line), "Today's rift   %s · streak %d",
                 md_daily_name(mod), streak);
    } else if (streak > 0) {
        snprintf(line, sizeof(line), "Rift streak    %d", streak);
    }
    md_ui_text(line, sw / 2 - 140, y, 18, (Color){150, 210, 230, 220});
    y += 34;

    /* Wager flavor. */
    snprintf(line, sizeof(line), "Stakes         %s (%u won)",
             md_wager_flavor(p->ember_stakes_won), p->ember_stakes_won);
    md_ui_text(line, sw / 2 - 140, y, 18, (Color){255, 175, 95, 220});
    y += 34;

    /* Style Exchange. */
    md_ui_text("[E] copy rival   [I] open a stranger's code",
               sw / 2 - 140, y, 16, (Color){150, 220, 240, 220});
    y += 24;
    if (s_exchange_msg[0] != '\0') {
        md_ui_text(s_exchange_msg, sw / 2 - 140, y, 15,
                   Fade((Color){150, 220, 240, 255}, 0.75f));
    }
    md_ui_text("Esc · Confirm  return", (sw - md_ui_measure("Esc · Confirm  return", 16)) / 2,
               sh - 48, 16, (Color){150, 145, 138, 220});
}
