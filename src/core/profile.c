#include "core/profile.h"

#include "core/mastery.h"
#include "facet/facet.h"
#include "loadout/loadout_profile.h"
#include "rival/rival.h"
#include "riftrun/riftrun.h"
#include "trial/trial.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "core/fsutil.h"

void md_profile_init(MdProfile *p)
{
    if (p == NULL) {
        return;
    }
    memset(p, 0, sizeof(*p));
    p->last_weapon = (int)MD_WEAPON_EMBER_BLADES;
    md_profile_blueprint_init_starter(p);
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
    unsigned ring = 0, tut = 0;
    unsigned vw[MD_WEAPON_COUNT];
    memset(vw, 0, sizeof(vw));
    int last_w = 0;
    int n = fscanf(f,
                   "matches %u\nwins %u\nlosses %u\napex_beaten %u\nwhisper_inferno %u\nwhisper_apex %u\nlast_weapon %d\n",
                   &matches, &wins, &losses, &apex, &wi, &wa, &last_w);
    if (n >= 3) {
        fscanf(f, "ring_outs %u\ntutorial_done %u\n", &ring, &tut);
        char wline[192];
        if (fgets(wline, sizeof(wline), f) != NULL && strncmp(wline, "weapon_wins ", 12) == 0) {
            const char *wp = wline + 12;
            for (int i = 0; i < MD_WEAPON_COUNT; ++i) {
                unsigned v = 0;
                if (sscanf(wp, "%u", &v) == 1) {
                    vw[i] = v;
                }
                while (*wp != '\0' && *wp != ' ' && *wp != '\n') {
                    ++wp;
                }
                while (*wp == ' ') {
                    ++wp;
                }
            }
        }
        unsigned fc = 0, tr = 0, ss = 0;
        fscanf(f, "remembers_crack %u\nremembers_regard %u\nshatter_scar %u\n", &fc, &tr, &ss);
        unsigned nicks = 0;
        fscanf(f, "apex_nicks %u\n", &nicks);
        unsigned wt = 0;
        fscanf(f, "whisper_trials %u\n", &wt);
        unsigned rr_clear = 0, rr_whisper = 0;
        fscanf(f, "riftrun_cleared %u\nwhisper_riftrun %u\n", &rr_clear, &rr_whisper);
        unsigned dog = 0, hswap = 0;
        fscanf(f, "whisper_dogtag %u\nwhisper_hardswap %u\n", &dog, &hswap);
        p->remembers_first_crack = fc != 0;
        p->remembers_twin_regard = tr != 0;
        p->shatter_scar = ss != 0;
        p->apex_nicks = nicks;
        p->whisper_trials_sealed = wt != 0;
        p->riftrun_cleared = rr_clear != 0;
        p->whisper_riftrun_seen = rr_whisper != 0;
        p->whisper_dogtag_seen = dog != 0;
        p->whisper_hardswap_seen = hswap != 0;

        /* Phase 4 additive — blueprints and garage (tolerate missing section). */
        {
            int profile_ver = 0;
            long pos = ftell(f);
            if (fscanf(f, "profile_v %d\n", &profile_ver) == 1 && profile_ver >= 2) {
                int bp_count = 0;
                if (fscanf(f, "blueprint_count %d\n", &bp_count) == 1 && bp_count >= 0) {
                    p->blueprint_count = 0;
                    for (int i = 0; i < bp_count && i < MD_PROFILE_BLUEPRINT_MAX; ++i) {
                        unsigned int pid = 0;
                        if (fscanf(f, "blueprint %u\n", &pid) == 1 && md_part_id_valid(pid)) {
                            p->blueprints[p->blueprint_count++] = pid;
                        }
                    }
                }
                char line[128];
                MdMechLoadout garage;
                md_loadout_default(&garage);
                int build_target = -1;
                while (fgets(line, sizeof(line), f) != NULL) {
                    if (strncmp(line, "garage_active ", 14) == 0) {
                        sscanf(line + 14, "%d", &garage.active_hardpoint);
                    } else if (strncmp(line, "garage_part ", 12) == 0) {
                        int slot = 0;
                        unsigned int part = 0;
                        if (sscanf(line + 12, "%d %u", &slot, &part) == 2 && slot >= 0 &&
                            slot < MD_PART_SLOT_COUNT) {
                            garage.slot[slot] = part;
                        }
                    } else if (strncmp(line, "build_slot ", 11) == 0) {
                        sscanf(line + 11, "%d", &build_target);
                    } else if (strncmp(line, "build_active ", 13) == 0 && build_target >= 0 &&
                               build_target < MD_PROFILE_BUILD_SLOTS) {
                        sscanf(line + 13, "%d", &p->build_slots[build_target].active_hardpoint);
                    } else if (strncmp(line, "build_part ", 11) == 0 && build_target >= 0 &&
                               build_target < MD_PROFILE_BUILD_SLOTS) {
                        int slot = 0;
                        unsigned int part = 0;
                        if (sscanf(line + 11, "%d %u", &slot, &part) == 2 && slot >= 0 &&
                            slot < MD_PART_SLOT_COUNT) {
                            p->build_slots[build_target].slot[slot] = part;
                        }
                    }
                }
                md_profile_clamp_garage_build(p, &garage);
                p->garage_loadout = garage;
                for (int b = 0; b < MD_PROFILE_BUILD_SLOTS; ++b) {
                    md_profile_clamp_garage_build(p, &p->build_slots[b]);
                }
            } else {
                fseek(f, pos, SEEK_SET);
            }
        }
    }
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
    p->ring_outs_caused = ring;
    p->tutorial_done = tut != 0;
    for (int i = 0; i < MD_WEAPON_COUNT; ++i) {
        p->weapon_wins[i] = vw[i];
    }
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
    md_mkdir("saves");
    FILE *f = fopen(MD_PROFILE_PATH, "w");
    if (f == NULL) {
        return false;
    }
    fprintf(f,
            "matches %u\nwins %u\nlosses %u\napex_beaten %u\nwhisper_inferno %u\nwhisper_apex %u\nlast_weapon %d\n"
            "ring_outs %u\ntutorial_done %u\nweapon_wins",
            p->matches_played, p->matches_won, p->matches_lost,
            p->apex_beaten ? 1u : 0u, p->whisper_inferno_seen ? 1u : 0u,
            p->whisper_apex_seen ? 1u : 0u, p->last_weapon,
            p->ring_outs_caused, p->tutorial_done ? 1u : 0u);
    for (int i = 0; i < MD_WEAPON_COUNT; ++i) {
        fprintf(f, " %u", p->weapon_wins[i]);
    }
    fprintf(f,
            "\nremembers_crack %u\nremembers_regard %u\nshatter_scar %u\n"
            "apex_nicks %u\n"
            "whisper_trials %u\n"
            "riftrun_cleared %u\nwhisper_riftrun %u\n"
            "whisper_dogtag %u\nwhisper_hardswap %u\n",
            p->remembers_first_crack ? 1u : 0u, p->remembers_twin_regard ? 1u : 0u,
            p->shatter_scar ? 1u : 0u, p->apex_nicks,
            p->whisper_trials_sealed ? 1u : 0u,
            p->riftrun_cleared ? 1u : 0u, p->whisper_riftrun_seen ? 1u : 0u,
            p->whisper_dogtag_seen ? 1u : 0u, p->whisper_hardswap_seen ? 1u : 0u);
    fprintf(f, "profile_v %d\n", MD_PROFILE_SAVE_VERSION);
    fprintf(f, "blueprint_count %d\n", p->blueprint_count);
    for (int i = 0; i < p->blueprint_count; ++i) {
        fprintf(f, "blueprint %u\n", p->blueprints[i]);
    }
    fprintf(f, "garage_active %d\n", p->garage_loadout.active_hardpoint);
    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        fprintf(f, "garage_part %d %u\n", i, p->garage_loadout.slot[i]);
    }
    for (int b = 0; b < MD_PROFILE_BUILD_SLOTS; ++b) {
        fprintf(f, "build_slot %d\n", b);
        fprintf(f, "build_active %d\n", p->build_slots[b].active_hardpoint);
        for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
            fprintf(f, "build_part %d %u\n", i, p->build_slots[b].slot[i]);
        }
    }
    fclose(f);
    return true;
}

MdLegendStage md_profile_legend(const MdProfile *p)
{
    if (p == NULL) {
        return MD_LEGEND_SPARK;
    }
    if (p->matches_won >= 8 || p->apex_beaten) {
        return MD_LEGEND_INFERNO;
    }
    if (p->matches_won >= 3) {
        return MD_LEGEND_BLAZE;
    }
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
    if (fight->practice_mode || fight->trial_active || fight->rift_run_active ||
        fight->ghost_rematch) {
        return;
    }
    /* Facet / Past Self duels still count chronicle lightly but skip live legend path elsewhere. */
    if (fight->frozen_rival && !fight->facet_duel) {
        return;
    }
    if (fight->facet_duel) {
        /* Portrait mark handled by game layer; no live chronicle spam. */
        return;
    }
    p->matches_played += 1;
    if (fight->match_winner == MD_FIGHTER_PLAYER) {
        p->matches_won += 1;
        if (fight->rival_awakening >= 3) {
            p->apex_beaten = true;
            md_mastery_on_apex_win(p, fight->selected_weapon);
        }
        int w = (int)fight->selected_weapon;
        if (w >= 0 && w < MD_WEAPON_COUNT) {
            p->weapon_wins[w] += 1;
        }
    } else if (fight->match_winner == MD_FIGHTER_RIVAL) {
        p->matches_lost += 1;
    }
    if (fight->match_winner == MD_FIGHTER_PLAYER && fight->ring_out_fighter == (int)MD_FIGHTER_RIVAL) {
        p->ring_outs_caused += 1;
    }
    p->last_weapon = (int)fight->selected_weapon;
    if (fight->tutorial_active) {
        p->tutorial_done = true;
    }
    md_profile_save(p);
}

void md_profile_chronicle(const MdProfile *p, int rival_awakening, char *out, int out_cap)
{
    if (out == NULL || out_cap <= 0) {
        return;
    }
    MdLegendStage leg = md_profile_legend(p);
    unsigned duels = p ? p->matches_played : 0;
    int fav = md_profile_favorite_weapon(p);
    const char *title = md_mastery_title((MdWeaponId)fav, p);
    /* Light mastery whisper when the favorite arm has been blooded. */
    if (p != NULL && md_mastery_tier((MdWeaponId)fav, p) >= 1) {
        snprintf(out, (size_t)out_cap, "%s faces %s · %u duels · %s",
                 md_legend_name(leg), md_awakening_title(rival_awakening), duels, title);
    } else {
        snprintf(out, (size_t)out_cap, "%s faces %s · %u duels in the rift",
                 md_legend_name(leg), md_awakening_title(rival_awakening), duels);
    }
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
        return;
    }
    /* P10 Remembers — first facet crack. */
    if (game->facets.first_crack && !game->profile.remembers_first_crack) {
        game->profile.remembers_first_crack = true;
        snprintf(game->menu.whisper, sizeof(game->menu.whisper), "%s",
                 md_facet_archetype_whisper((MdFacetArchetype)game->facets.pending_arch));
        if (game->facets.pending_arch == (int)MD_FACET_NONE && game->facets.invite_slot >= 0) {
            snprintf(game->menu.whisper, sizeof(game->menu.whisper), "%s",
                     md_facet_archetype_whisper(game->facets.slots[game->facets.invite_slot].arch));
        }
        game->menu.whisper_timer = 5.0f;
        md_profile_save(&game->profile);
        return;
    }
    if (md_facet_any_owned(&game->facets) && leg >= MD_LEGEND_KINDLED &&
        !game->profile.remembers_twin_regard) {
        game->profile.remembers_twin_regard = true;
        snprintf(game->menu.whisper, sizeof(game->menu.whisper), "The twins regard each other");
        game->menu.whisper_timer = 4.0f;
        md_profile_save(&game->profile);
        return;
    }
    /* P11 — all five Rift Trials sealed (cosmetic whisper only). */
    if (md_trial_all_cleared(&game->trials) && !game->profile.whisper_trials_sealed) {
        game->profile.whisper_trials_sealed = true;
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "Five seals. The rift keeps the quiet.");
        game->menu.whisper_timer = 5.5f;
        md_profile_save(&game->profile);
        return;
    }
    /* RF8 — first dogtag filed → Echo Copy tip on Bay 7. */
    if (md_riftrun_ghost_count() > 0 && !game->profile.whisper_dogtag_seen) {
        game->profile.whisper_dogtag_seen = true;
        snprintf(game->menu.whisper, sizeof(game->menu.whisper),
                 "First dogtag filed. Echo Copies wait on the wall.");
        game->menu.whisper_timer = 5.0f;
        md_profile_save(&game->profile);
    }
}

int md_profile_favorite_weapon(const MdProfile *p)
{
    if (p == NULL) {
        return (int)MD_WEAPON_EMBER_BLADES;
    }
    int best = 0;
    for (int i = 1; i < MD_WEAPON_COUNT; ++i) {
        if (p->weapon_wins[i] > p->weapon_wins[best]) {
            best = i;
        }
    }
    return best;
}
