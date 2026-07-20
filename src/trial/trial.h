#ifndef MIRROR_DUEL_TRIAL_H
#define MIRROR_DUEL_TRIAL_H

#include "core/types.h"

#include <stdbool.h>

#define MD_TRIAL_SAVE_PATH "saves/trials.md"

typedef enum MdTrialId {
    MD_TRIAL_RIM_LAW = 0,
    MD_TRIAL_CAGE_HEAT = 1,
    MD_TRIAL_CROWN_CONTROL = 2,
    MD_TRIAL_SPIRE_DARE = 3,
    MD_TRIAL_MIRROR_HANDS = 4,
    MD_TRIAL_ID_COUNT = MD_TRIAL_COUNT
} MdTrialId;

typedef enum MdTrialRule {
    MD_TRIAL_RULE_RINGOUT_ONLY = 0,
    MD_TRIAL_RULE_KO_RACE,
    MD_TRIAL_RULE_WELL_FATAL,
    MD_TRIAL_RULE_NO_PLAYER_FALL,
    MD_TRIAL_RULE_ASYM_PRESET
} MdTrialRule;

typedef struct MdTrialDef {
    MdTrialId id;
    const char *name;
    const char *tagline;
    int arena_id;
    MdTrialRule rule;
    int rounds_to_win;
    bool lock_arena;
    MdWeaponId player_weapon;
    MdWeaponId rival_weapon;
    bool force_asymmetric;
} MdTrialDef;

const MdTrialDef *md_trial_get(MdTrialId id);
const char *md_trial_name(MdTrialId id);

void md_trial_progress_init(MdTrialProgress *p);
bool md_trial_progress_load(MdTrialProgress *p);
bool md_trial_progress_save(const MdTrialProgress *p);

void md_trial_apply_to_fight(const MdTrialDef *def, MdFightState *fight);

/* Called from fight award path before score increments.
 * Returns false when this round outcome must not advance pips (void + reset). */
bool md_trial_filter_round_win(const MdFightState *fight);

/* Match end: Spire reinforce, clear marking, all-sealed whisper. */
void md_trial_on_round_resolved(MdGame *game);
void md_trial_tick(MdGame *game, float dt);
bool md_trial_all_cleared(const MdTrialProgress *p);

#endif /* MIRROR_DUEL_TRIAL_H */
