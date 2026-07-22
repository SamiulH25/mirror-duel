#ifndef MIRROR_DUEL_RIFTRUN_H
#define MIRROR_DUEL_RIFTRUN_H

#include "core/types.h"

#include <stdbool.h>
#include <stdint.h>

typedef enum MdMutKind {
    MD_MUT_KIND_RULE = 0,
    MD_MUT_KIND_KIT,
    MD_MUT_KIND_RIVAL,
    MD_MUT_KIND_BOON
} MdMutKind;

typedef struct MdMutationDef {
    MdMutationId id;
    MdMutKind kind;
    const char *name;
    const char *blurb;
    bool next_only;
    bool stackable;
} MdMutationDef;

typedef struct MdRiftGhost {
    bool occupied;
    int id;
    int nodes_reached;
    bool cleared;
    int weapon;
    uint32_t seed;
    char title[40];
    char weights_path[96];
    MdMutationId mutations[MD_RIFTRUN_STACK_MAX];
    int mutation_count;
} MdRiftGhost;

const MdMutationDef *md_riftrun_mut_def(MdMutationId id);
const char *md_riftrun_mut_name(MdMutationId id);
const char *md_riftrun_mut_blurb(MdMutationId id);

void md_riftrun_init(MdRiftRunState *rr);
void md_riftrun_load_meta(MdRiftRunState *rr);
bool md_riftrun_unlocked(const MdProfile *profile);
bool md_riftrun_begin(MdGame *game, MdWeaponId player_weapon);
void md_riftrun_abort_to_hub(MdGame *game);
bool md_riftrun_on_match_over(MdGame *game);
void md_riftrun_generate_offers(MdRiftRunState *rr);
bool md_riftrun_pick_offer(MdGame *game, int offer_index);
void md_riftrun_apply_to_fight(MdGame *game);
void md_riftrun_tick(MdGame *game, float dt);
bool md_riftrun_stack_has(const MdRiftRunState *rr, MdMutationId id);
int md_riftrun_rage_stacks(const MdRiftRunState *rr);
void md_riftrun_make_title(const MdRiftRunState *rr, bool cleared, char *out, int cap);

int md_riftrun_ghost_count(void);
const MdRiftGhost *md_riftrun_ghost_at(int index);
bool md_riftrun_begin_ghost(MdGame *game, int ghost_index);
void md_riftrun_save_active(const MdRiftRunState *rr);
bool md_riftrun_crash_save_exists(void);
bool md_riftrun_continue(MdGame *game); /* resume crash save into fight/draft */
bool md_riftrun_try_resume(MdGame *game); /* boot whisper only */
void md_riftrun_clear_active_save(void);

/* Combat hooks — fight stamps only; return true if damage should KO. */
bool md_riftrun_filter_damage(MdFightState *fight, float *damage, int attacker_id);

#endif /* MIRROR_DUEL_RIFTRUN_H */
