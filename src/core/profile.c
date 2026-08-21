#include "core/profile.h"

#include "arena/arena_def.h"
#include "core/daily.h"
#include "core/mastery.h"
#include "facet/facet.h"
#include "rival/rival.h"
#include "trial/trial.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include "core/fsutil.h"

/* Save-key arity + count-sync guards — bump the format strings alongside. */
_Static_assert(MD_PROFILE_FACET_MAX == MD_FACET_ARCHETYPE_COUNT,
               "profile facet slots must track MdFacetArchetype");
_Static_assert(MD_PROFILE_FACET_MAX == 8, "facet_games save key writes 8 values");
_Static_assert(MD_PROFILE_ARENA_MAX == MD_ARENA_COUNT,
               "profile arena slots must track MdArenaId");
_Static_assert(MD_PROFILE_ARENA_MAX == 7, "arena_games save key writes 7 values");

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
    unsigned ring = 0, tut = 0;
    unsigned vw[MD_WEAPON_COUNT] = {0};
    int last_w = 0;
    int n = fscanf(f,
                   "matches %u\nwins %u\nlosses %u\napex_beaten %u\nwhisper_inferno %u\nwhisper_apex %u\nlast_weapon %d\n",
                   &matches, &wins, &losses, &apex, &wi, &wa, &last_w);
    if (n >= 3) {
        /* Optional P8 trailer fields — ignore if absent. */
        fscanf(f, "ring_outs %u\ntutorial_done %u\nweapon_wins %u %u %u %u\n",
               &ring, &tut, &vw[0], &vw[1], &vw[2], &vw[3]);
        unsigned fc = 0, tr = 0, ss = 0;
        fscanf(f, "remembers_crack %u\nremembers_regard %u\nshatter_scar %u\n", &fc, &tr, &ss);
        unsigned nicks = 0;
        fscanf(f, "apex_nicks %u\n", &nicks);
        unsigned wt = 0;
        fscanf(f, "whisper_trials %u\n", &wt);
        unsigned rr_clear = 0, rr_whisper = 0;
        fscanf(f, "riftrun_cleared %u\nwhisper_riftrun %u\n", &rr_clear, &rr_whisper);
        /* Optional P14 trailer — every key absent on old saves; locals stay 0. */
        unsigned dlast = 0, dres = 0, dstreak = 0, warm = 0, ember = 0;
        unsigned fg[MD_FACET_ARCHETYPE_COUNT] = {0}, fw[MD_FACET_ARCHETYPE_COUNT] = {0};
        unsigned ag[MD_PROFILE_ARENA_MAX] = {0}, aw[MD_PROFILE_ARENA_MAX] = {0};
        fscanf(f, "daily_last %u\ndaily_result %u\ndaily_streak %u\n", &dlast, &dres, &dstreak);
        fscanf(f, "wager_armed %u\nember_stakes_won %u\n", &warm, &ember);
        fscanf(f, "facet_games %u %u %u %u %u %u %u %u\n",
               &fg[0], &fg[1], &fg[2], &fg[3], &fg[4], &fg[5], &fg[6], &fg[7]);
        fscanf(f, "facet_wins %u %u %u %u %u %u %u %u\n",
               &fw[0], &fw[1], &fw[2], &fw[3], &fw[4], &fw[5], &fw[6], &fw[7]);
        fscanf(f, "arena_games %u %u %u %u %u %u %u\n",
               &ag[0], &ag[1], &ag[2], &ag[3], &ag[4], &ag[5], &ag[6]);
        fscanf(f, "arena_wins %u %u %u %u %u %u %u\n",
               &aw[0], &aw[1], &aw[2], &aw[3], &aw[4], &aw[5], &aw[6]);
        p->daily_last_yyyymmdd = dlast;
        p->daily_result_yyyymmdd = dres;
        p->daily_streak = (int)dstreak;
        p->wager_armed = warm != 0 ? 1 : 0;
        p->ember_stakes_won = ember;
        for (int i = 0; i < MD_FACET_ARCHETYPE_COUNT; ++i) {
            p->facet_games[i] = fg[i];
            p->facet_wins[i] = fw[i];
        }
        for (int i = 0; i < MD_PROFILE_ARENA_MAX; ++i) {
            p->arena_games[i] = ag[i];
            p->arena_wins[i] = aw[i];
        }
        p->remembers_first_crack = fc != 0;
        p->remembers_twin_regard = tr != 0;
        p->shatter_scar = ss != 0;
        p->apex_nicks = nicks;
        p->whisper_trials_sealed = wt != 0;
        p->riftrun_cleared = rr_clear != 0;
        p->whisper_riftrun_seen = rr_whisper != 0;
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
            "ring_outs %u\ntutorial_done %u\nweapon_wins %u %u %u %u\n"
            "remembers_crack %u\nremembers_regard %u\nshatter_scar %u\n"
            "apex_nicks %u\n"
            "whisper_trials %u\n"
            "riftrun_cleared %u\nwhisper_riftrun %u\n"
            "daily_last %u\ndaily_result %u\ndaily_streak %d\n"
            "wager_armed %u\nember_stakes_won %u\n"
            "facet_games %u %u %u %u %u %u %u %u\n"
            "facet_wins %u %u %u %u %u %u %u %u\n"
            "arena_games %u %u %u %u %u %u %u\n"
            "arena_wins %u %u %u %u %u %u %u\n",
            p->matches_played, p->matches_won, p->matches_lost,
            p->apex_beaten ? 1u : 0u, p->whisper_inferno_seen ? 1u : 0u,
            p->whisper_apex_seen ? 1u : 0u, p->last_weapon,
            p->ring_outs_caused, p->tutorial_done ? 1u : 0u,
            p->weapon_wins[0], p->weapon_wins[1], p->weapon_wins[2], p->weapon_wins[3],
            p->remembers_first_crack ? 1u : 0u, p->remembers_twin_regard ? 1u : 0u,
            p->shatter_scar ? 1u : 0u, p->apex_nicks,
            p->whisper_trials_sealed ? 1u : 0u,
            p->riftrun_cleared ? 1u : 0u, p->whisper_riftrun_seen ? 1u : 0u,
            p->daily_last_yyyymmdd, p->daily_result_yyyymmdd, p->daily_streak,
            p->wager_armed ? 1u : 0u, p->ember_stakes_won,
            p->facet_games[0], p->facet_games[1], p->facet_games[2], p->facet_games[3],
            p->facet_games[4], p->facet_games[5], p->facet_games[6], p->facet_games[7],
            p->facet_wins[0], p->facet_wins[1], p->facet_wins[2], p->facet_wins[3],
            p->facet_wins[4], p->facet_wins[5], p->facet_wins[6], p->facet_wins[7],
            p->arena_games[0], p->arena_games[1], p->arena_games[2],
            p->arena_games[3], p->arena_games[4], p->arena_games[5], p->arena_games[6],
            p->arena_wins[0], p->arena_wins[1], p->arena_wins[2],
            p->arena_wins[3], p->arena_wins[4], p->arena_wins[5], p->arena_wins[6]);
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

/* --- P14 pit tallies ---------------------------------------------------- */

void md_profile_record_match(MdProfile *p, int opp_arch, int arena_id, bool player_won)
{
    if (p == NULL) {
        return;
    }
    if (opp_arch > (int)MD_FACET_NONE && opp_arch < MD_FACET_ARCHETYPE_COUNT) {
        p->facet_games[opp_arch] += 1;
        if (player_won) {
            p->facet_wins[opp_arch] += 1;
        }
    }
    if (arena_id >= 0 && arena_id < MD_PROFILE_ARENA_MAX) {
        p->arena_games[arena_id] += 1;
        if (player_won) {
            p->arena_wins[arena_id] += 1;
        }
    }
}

bool md_profile_nemesis(const MdProfile *p, int *out_arch, int *out_loss_pct, int *out_games)
{
    if (p == NULL) {
        return false;
    }
    int best = -1;
    int best_pct = 0;
    uint32_t best_games = 0;
    for (int a = 1; a < MD_FACET_ARCHETYPE_COUNT; ++a) {
        uint32_t games = p->facet_games[a];
        if (games < 3) {
            continue;
        }
        uint32_t losses = games - p->facet_wins[a];
        int pct = (int)((losses * 100u + games / 2u) / games); /* rounded */
        if (best == -1 || pct > best_pct || (pct == best_pct && games > best_games)) {
            best = a;
            best_pct = pct;
            best_games = games;
        }
    }
    if (best == -1) {
        return false;
    }
    if (out_arch != NULL) {
        *out_arch = best;
    }
    if (out_loss_pct != NULL) {
        *out_loss_pct = best_pct;
    }
    if (out_games != NULL) {
        *out_games = (int)best_games;
    }
    return true;
}

/* --- Letter from Tomorrow ----------------------------------------------- */

static uint32_t md_letter_rng_state;
static uint32_t md_letter_shown_day; /* once per day, per sitting */

static uint32_t md_letter_next(void)
{
    uint32_t s = md_letter_rng_state;
    s ^= s << 13;
    s ^= s >> 17;
    s ^= s << 5;
    md_letter_rng_state = s != 0 ? s : 1u;
    return s;
}

bool md_letter_tomorrow(const MdProfile *p, char *out, int out_n)
{
    if (p == NULL || out == NULL || out_n <= 0) {
        return false;
    }
    uint32_t today = md_daily_today_yyyymmdd();
    if (today == 0 || md_letter_shown_day == today) {
        return false;
    }
    if (md_letter_rng_state == 0) {
        md_letter_rng_state = (uint32_t)time(NULL) | 1u;
    }
    if (md_letter_next() % 100u >= 12u) { /* ~12 in 100 calls */
        return false;
    }
    /* Which faces has the player not met? Ask the portrait wall on disk. */
    MdFacetCollection fc;
    md_facet_collection_init(&fc);
    md_facet_collection_load(&fc);
    bool owned[MD_FACET_ARCHETYPE_COUNT] = {false};
    for (int i = 0; i < MD_FACET_MAX; ++i) {
        if (fc.slots[i].occupied && fc.slots[i].arch > (int)MD_FACET_NONE &&
            fc.slots[i].arch < MD_FACET_ARCHETYPE_COUNT) {
            owned[fc.slots[i].arch] = true;
        }
    }
    const char *candidates[MD_FACET_ARCHETYPE_COUNT];
    int n_cand = 0;
    for (int a = 1; a < MD_FACET_ARCHETYPE_COUNT; ++a) {
        if (!owned[a]) {
            candidates[n_cand++] = md_facet_archetype_title((MdFacetArchetype)a);
        }
    }
    if (n_cand == 0) {
        return false; /* every face met — the rift stays quiet */
    }
    const char *title = candidates[md_letter_next() % (uint32_t)n_cand];
    const char *name = title; /* titles may carry "The " — never say it twice */
    if (strncmp(title, "The ", 4) == 0) {
        name = title + 4;
    }
    snprintf(out, (size_t)out_n, "When you become The %s...", name);
    md_letter_shown_day = today;
    return true;
}
