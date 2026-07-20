#include "core/profile.h"

#include "rival/rival.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

void md_profile_init(MdProfile *p)
{
    if (p == NULL) {
        return;
    }
    memset(p, 0, sizeof(*p));
    p->last_weapon = (int)MD_WEAPON_EMBER_BLADES;
}

bool md_profile_load(MdProfile *p)
{
    if (p == NULL) {
        return false;
    }
    md_profile_init(p);
    FILE *f = fopen(MD_PROFILE_PATH, "r");
    if (f == NULL) {
        return false;
    }
    unsigned matches = 0, wins = 0, losses = 0, apex = 0, wi = 0, wa = 0;
    int last_w = 0;
    int n = fscanf(f, "matches %u\nwins %u\nlosses %u\napex_beaten %u\nwhisper_inferno %u\nwhisper_apex %u\nlast_weapon %d\n",
                   &matches, &wins, &losses, &apex, &wi, &wa, &last_w);
    fclose(f);
    if (n < 3) {
        return false;
    }
    p->matches_played = matches;
    p->matches_won = wins;
    p->matches_lost = losses;
    p->apex_beaten = apex != 0;
    p->whisper_inferno_seen = wi != 0;
    p->whisper_apex_seen = wa != 0;
    if (last_w >= 0 && last_w < MD_WEAPON_COUNT) {
        p->last_weapon = last_w;
    }
    return true;
}

bool md_profile_save(const MdProfile *p)
{
    if (p == NULL) {
        return false;
    }
    mkdir("saves", 0755);
    FILE *f = fopen(MD_PROFILE_PATH, "w");
    if (f == NULL) {
        return false;
    }
    fprintf(f,
            "matches %u\nwins %u\nlosses %u\napex_beaten %u\nwhisper_inferno %u\nwhisper_apex %u\nlast_weapon %d\n",
            p->matches_played, p->matches_won, p->matches_lost,
            p->apex_beaten ? 1u : 0u, p->whisper_inferno_seen ? 1u : 0u,
            p->whisper_apex_seen ? 1u : 0u, p->last_weapon);
    fclose(f);
    return true;
}

MdLegendStage md_profile_legend(const MdProfile *p)
{
    if (p == NULL) {
        return MD_LEGEND_SPARK;
    }
    /* INFERNO: ≥8 wins OR beat an APEX mirror once */
    if (p->matches_won >= 8 || p->apex_beaten) {
        return MD_LEGEND_INFERNO;
    }
    /* BLAZE: ≥3 match wins */
    if (p->matches_won >= 3) {
        return MD_LEGEND_BLAZE;
    }
    /* KINDLED: ≥3 matches played */
    if (p->matches_played >= 3) {
        return MD_LEGEND_KINDLED;
    }
    return MD_LEGEND_SPARK;
}

const char *md_legend_name(MdLegendStage stage)
{
    switch (stage) {
    case MD_LEGEND_KINDLED:
        return "KINDLED";
    case MD_LEGEND_BLAZE:
        return "BLAZE";
    case MD_LEGEND_INFERNO:
        return "INFERNO";
    case MD_LEGEND_SPARK:
    default:
        return "SPARK";
    }
}

const char *md_awakening_title(int awakening_0_to_3)
{
    if (awakening_0_to_3 >= 3) {
        return "APEX";
    }
    if (awakening_0_to_3 >= 2) {
        return "ECHO";
    }
    if (awakening_0_to_3 >= 1) {
        return "HOLLOW";
    }
    return "MERCURY";
}

void md_profile_on_match_end(MdProfile *p, const MdFightState *fight)
{
    if (p == NULL || fight == NULL) {
        return;
    }
    /* Frozen Past Self bouts do not advance the chronicle. */
    if (fight->frozen_rival) {
        return;
    }
    p->matches_played += 1;
    if (fight->match_winner == MD_FIGHTER_PLAYER) {
        p->matches_won += 1;
        if (fight->rival_awakening >= 3) {
            p->apex_beaten = true;
        }
    } else if (fight->match_winner == MD_FIGHTER_RIVAL) {
        p->matches_lost += 1;
    }
    p->last_weapon = (int)fight->selected_weapon;
    md_profile_save(p);
}

void md_profile_chronicle(const MdProfile *p, int rival_awakening, char *out, int out_cap)
{
    if (out == NULL || out_cap <= 0) {
        return;
    }
    MdLegendStage leg = md_profile_legend(p);
    unsigned duels = p ? p->matches_played : 0;
    snprintf(out, (size_t)out_cap, "%s faces %s · %u duels in the rift",
             md_legend_name(leg), md_awakening_title(rival_awakening), duels);
}

void md_profile_maybe_whisper(MdGame *game)
{
    if (game == NULL) {
        return;
    }
    MdLegendStage leg = md_profile_legend(&game->profile);
    int awake = md_rival_awakening();
    game->fight.rival_awakening = awake;
    game->fight.player_legend = (int)leg;

    if (leg >= MD_LEGEND_INFERNO && !game->profile.whisper_inferno_seen) {
        game->profile.whisper_inferno_seen = true;
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "You finished becoming fire");
        game->menu.whisper_timer = 4.5f;
        md_profile_save(&game->profile);
        return;
    }
    if (awake >= 3 && !game->profile.whisper_apex_seen) {
        game->profile.whisper_apex_seen = true;
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "You finished becoming each other");
        game->menu.whisper_timer = 4.5f;
        md_profile_save(&game->profile);
    }
}
