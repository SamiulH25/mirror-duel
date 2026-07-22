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
    /* RF5: filed run loadout for Bay 7 dogtag wall / rematch */
    bool loadout_filed;
    int frame; /* MdFrameClass */
    int hardpoint_l;
    int hardpoint_r;
    int active_hardpoint;
    int systems_mask;
    MdMechLoadout mech_loadout;
    bool mech_canonical;
} MdRiftGhost;

const MdMutationDef *md_riftrun_mut_def(MdMutationId id);
const char *md_riftrun_mut_name(MdMutationId id);
const char *md_riftrun_mut_blurb(MdMutationId id);

void md_riftrun_init(MdRiftRunState *rr);
void md_riftrun_load_meta(MdRiftRunState *rr);
bool md_riftrun_unlocked(const MdProfile *profile);
bool md_riftrun_begin(MdGame *game, MdWeaponId player_weapon);
bool md_riftrun_begin_loadout(MdGame *game, const MdMechLoadout *loadout);
void md_riftrun_abort_to_hub(MdGame *game);
bool md_riftrun_on_match_over(MdGame *game);
void md_riftrun_generate_offers(MdRiftRunState *rr);
void md_riftrun_generate_hangar_offers(MdRiftRunState *rr);
bool md_riftrun_pick_offer(MdGame *game, int offer_index);
bool md_riftrun_pick_blueprint(MdGame *game, int salvage_index);
int md_riftrun_unowned_salvage_count(const MdRiftRunState *rr, const MdProfile *profile);
bool md_riftrun_advance_node(MdGame *game); /* RF1: Continue without draft */
void md_riftrun_apply_to_fight(MdGame *game);
void md_riftrun_tick(MdGame *game, float dt);
bool md_riftrun_stack_has(const MdRiftRunState *rr, MdMutationId id);
int md_riftrun_rage_stacks(const MdRiftRunState *rr);
void md_riftrun_make_title(const MdRiftRunState *rr, bool cleared, char *out, int cap);
const char *md_riftrun_node_label(int node); /* Contact / Draft tease / Prime */
/* RF4 Acts: 1 = nodes 1–3, 2 = 4–6, 3 = 7–8, 4 = Prime (node 9). */
int md_riftrun_act_for_node(int node);
float md_riftrun_copy_fidelity(int node); /* 0..1 cold-copy / habit pressure */
const char *md_riftrun_hangar_name(MdHangarOfferId id);
const char *md_riftrun_hangar_blurb(MdHangarOfferId id);
const char *md_riftrun_hangar_slot_label(MdHangarOfferId id); /* FRAME / HARDPOINT / SYSTEMS */
const char *md_riftrun_frame_name(MdFrameClass frame);
bool md_riftrun_has_system(const MdRiftRunState *rr, int flag);
const char *md_riftrun_mut_kind_label(MdMutKind kind); /* LAW / KIT / IMPRINT / SYSTEMS */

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
