#include "trial/trial.h"

#include "arena/arena_collision.h"
#include "arena/arena_def.h"
#include "core/profile.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "core/fsutil.h"

static const MdTrialDef s_trials[MD_TRIAL_COUNT] = {
    {
        .id = MD_TRIAL_RIM_LAW,
        .name = "Rim Law",
        .tagline = "Classic. Only the void decides.",
        .arena_id = (int)MD_ARENA_CLASSIC,
        .rule = MD_TRIAL_RULE_RINGOUT_ONLY,
        .rounds_to_win = 1,
        .lock_arena = true,
        .player_weapon = MD_WEAPON_EMBER_BLADES,
        .rival_weapon = MD_WEAPON_EMBER_BLADES,
        .force_asymmetric = false,
    },
    {
        .id = MD_TRIAL_CAGE_HEAT,
        .name = "Cage Heat",
        .tagline = "Iron pit. First to two finishes.",
        .arena_id = (int)MD_ARENA_CAGE,
        .rule = MD_TRIAL_RULE_KO_RACE,
        .rounds_to_win = 2,
        .lock_arena = true,
        .player_weapon = MD_WEAPON_EMBER_BLADES,
        .rival_weapon = MD_WEAPON_EMBER_BLADES,
        .force_asymmetric = false,
    },
    {
        .id = MD_TRIAL_CROWN_CONTROL,
        .name = "Crown Control",
        .tagline = "Keep the rim. The well is death.",
        .arena_id = (int)MD_ARENA_HOLLOW_CROWN,
        .rule = MD_TRIAL_RULE_WELL_FATAL,
        .rounds_to_win = 1,
        .lock_arena = true,
        .player_weapon = MD_WEAPON_EMBER_BLADES,
        .rival_weapon = MD_WEAPON_EMBER_BLADES,
        .force_asymmetric = false,
    },
    {
        .id = MD_TRIAL_SPIRE_DARE,
        .name = "Spire Dare",
        .tagline = "Win the bout. Do not fall.",
        .arena_id = (int)MD_ARENA_SPIRE_WALK,
        .rule = MD_TRIAL_RULE_NO_PLAYER_FALL,
        .rounds_to_win = 1,
        .lock_arena = true,
        .player_weapon = MD_WEAPON_EMBER_BLADES,
        .rival_weapon = MD_WEAPON_EMBER_BLADES,
        .force_asymmetric = false,
    },
    {
        .id = MD_TRIAL_MIRROR_HANDS,
        .name = "Mirror Hands",
        .tagline = "Bow against Blades. Same rift, different arms.",
        .arena_id = (int)MD_ARENA_CLASSIC,
        .rule = MD_TRIAL_RULE_ASYM_PRESET,
        .rounds_to_win = 1,
        .lock_arena = true,
        .player_weapon = MD_WEAPON_CINDER_BOW,
        .rival_weapon = MD_WEAPON_EMBER_BLADES,
        .force_asymmetric = true,
    },
};

const MdTrialDef *md_trial_get(MdTrialId id)
{
    int i = (int)id;
    if (i < 0 || i >= MD_TRIAL_COUNT) {
        return &s_trials[0];
    }
    return &s_trials[i];
}

const char *md_trial_name(MdTrialId id)
{
    return md_trial_get(id)->name;
}

void md_trial_progress_init(MdTrialProgress *p)
{
    if (p == NULL) {
        return;
    }
    memset(p, 0, sizeof(*p));
}

bool md_trial_progress_save(const MdTrialProgress *p)
{
    if (p == NULL) {
        return false;
    }
    md_mkdir("saves");
    FILE *f = fopen(MD_TRIAL_SAVE_PATH, "w");
    if (f == NULL) {
        return false;
    }
    fprintf(f, "trials 1\n");
    for (int i = 0; i < MD_TRIAL_COUNT; ++i) {
        fprintf(f, "t%d %u\n", i, p->cleared[i] ? 1u : 0u);
    }
    fclose(f);
    return true;
}

bool md_trial_progress_load(MdTrialProgress *p)
{
    if (p == NULL) {
        return false;
    }
    md_trial_progress_init(p);
    FILE *f = fopen(MD_TRIAL_SAVE_PATH, "r");
    if (f == NULL) {
        return false;
    }
    int ver = 0;
    if (fscanf(f, "trials %d\n", &ver) != 1 || ver < 1) {
        fclose(f);
        return false;
    }
    for (int i = 0; i < MD_TRIAL_COUNT; ++i) {
        int idx = 0;
        unsigned c = 0;
        if (fscanf(f, "t%d %u\n", &idx, &c) != 2) {
            break;
        }
        if (idx >= 0 && idx < MD_TRIAL_COUNT) {
            p->cleared[idx] = c != 0;
        }
    }
    fclose(f);
    p->clear_count = 0;
    for (int i = 0; i < MD_TRIAL_COUNT; ++i) {
        if (p->cleared[i]) {
            p->clear_count += 1;
        }
    }
    return true;
}

void md_trial_apply_to_fight(const MdTrialDef *def, MdFightState *fight)
{
    if (def == NULL || fight == NULL) {
        return;
    }
    fight->trial_active = true;
    fight->trial_id = (int)def->id;
    fight->arena_id = def->arena_id;
    fight->rounds_to_win = def->rounds_to_win > 0 ? def->rounds_to_win : 1;
    fight->practice_mode = false;
    fight->practice_drill = MD_DRILL_OFF;
    fight->facet_duel = false;
    fight->tutorial_active = false;
    if (def->force_asymmetric) {
        fight->asymmetric_weapons = true;
        fight->selected_weapon = def->player_weapon;
        fight->rival_weapon = def->rival_weapon;
    }
}

bool md_trial_all_cleared(const MdTrialProgress *p)
{
    return p != NULL && p->clear_count >= MD_TRIAL_COUNT;
}

bool md_trial_filter_round_win(const MdFightState *fight)
{
    if (fight == NULL || !fight->trial_active) {
        return true;
    }
    /* Draws never advance pips; award path already no-ops. */
    if (fight->round_winner < 0) {
        return true;
    }

    const MdTrialDef *def = md_trial_get((MdTrialId)fight->trial_id);
    switch (def->rule) {
    case MD_TRIAL_RULE_RINGOUT_ONLY:
        /* Rim Law: only the void decides — KO / time-up are void. */
        return fight->ring_out_fighter >= 0;
    case MD_TRIAL_RULE_KO_RACE:
        /* Cage Heat: only finishes count — ring-out / time-up are void. */
        return fight->ko_fighter >= 0;
    case MD_TRIAL_RULE_WELL_FATAL:
    case MD_TRIAL_RULE_NO_PLAYER_FALL:
    case MD_TRIAL_RULE_ASYM_PRESET:
    default:
        return true;
    }
}

static void md_trial_reward_all_sealed(MdGame *game)
{
    if (game == NULL || !md_trial_all_cleared(&game->trials)) {
        return;
    }
    if (game->profile.whisper_trials_sealed) {
        return;
    }
    game->profile.whisper_trials_sealed = true;
    snprintf(game->menu.whisper, sizeof(game->menu.whisper),
             "Five seals. The rift keeps the quiet.");
    game->menu.whisper_timer = 5.5f;
    md_profile_save(&game->profile);
}

void md_trial_on_round_resolved(MdGame *game)
{
    if (game == NULL || !game->fight.trial_active) {
        return;
    }
    const MdTrialDef *def = md_trial_get((MdTrialId)game->fight.trial_id);
    MdFightState *fight = &game->fight;

    /* Spire Dare: player fall = instant match loss (reinforce). */
    if (def->rule == MD_TRIAL_RULE_NO_PLAYER_FALL &&
        fight->ring_out_fighter == (int)MD_FIGHTER_PLAYER) {
        fight->match_over = true;
        fight->match_winner = MD_FIGHTER_RIVAL;
        fight->rival_wins = fight->rounds_to_win > 0 ? fight->rounds_to_win : 1;
    }

    if (fight->match_over && fight->match_winner == MD_FIGHTER_PLAYER) {
        int id = fight->trial_id;
        if (id >= 0 && id < MD_TRIAL_COUNT && !game->trials.cleared[id]) {
            game->trials.cleared[id] = true;
            game->trials.clear_count += 1;
            md_trial_progress_save(&game->trials);
            snprintf(game->menu.whisper, sizeof(game->menu.whisper), "%s — sealed.",
                     md_trial_name((MdTrialId)id));
            game->menu.whisper_timer = 4.5f;
            md_trial_reward_all_sealed(game);
        }
    }
}

void md_trial_tick(MdGame *game, float dt)
{
    (void)dt;
    if (game == NULL || !game->fight.trial_active) {
        return;
    }
    if (game->fight.present.phase != MD_PRESENT_FIGHTING || game->fight.round_over) {
        return;
    }
    const MdTrialDef *def = md_trial_get((MdTrialId)game->fight.trial_id);
    if (def->rule != MD_TRIAL_RULE_WELL_FATAL) {
        return;
    }
    /* Player standing in Hollow Crown hole = loss. */
    const MdArenaDef *arena = md_arena_get(MD_ARENA_HOLLOW_CROWN);
    const MdFighter *p = &game->fight.fighters[MD_FIGHTER_PLAYER];
    if (arena != NULL && md_arena_should_fall(arena, p->position.x, p->position.z)) {
        game->fight.round_over = true;
        game->fight.match_over = true;
        game->fight.match_winner = MD_FIGHTER_RIVAL;
        game->fight.round_winner = MD_FIGHTER_RIVAL;
        game->fight.rival_wins = game->fight.rounds_to_win;
        game->fight.ring_out_fighter = (int)MD_FIGHTER_PLAYER;
    }
}
