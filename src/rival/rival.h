#ifndef MIRROR_DUEL_RIVAL_H
#define MIRROR_DUEL_RIVAL_H

#include "core/types.h"
#include "nn/mlp.h"

/* Persistent learning rival: records player demos, imitates between rounds. */

#define MD_RIVAL_SAVE_PATH "saves/rival_v2.mdweights"
#define MD_RIVAL_SNAPSHOT_PATH "saves/rival_snapshot.mdweights"
#define MD_RIVAL_AWAKENING_MAX 3

void md_rival_init(void);
void md_rival_shutdown(void);

/* Wipe weights + buffer (Shatter Rival). Also clears snapshot. */
void md_rival_shatter(void);

/* M6: frozen snapshot ("Rematch Past Self"). */
void md_rival_capture_snapshot(void); /* copy live weights → snapshot file */
bool md_rival_has_snapshot(void);
void md_rival_set_frozen(bool frozen); /* decide/train gate; true = past-self mode */
bool md_rival_is_frozen(void);

/* P10: facet duel uses a separate policy slot — does not clobber Past Self snapshot. */
bool md_rival_begin_facet(const MdMlp *facet_net);
void md_rival_end_facet(void);
bool md_rival_is_facet(void);
const MdMlp *md_rival_live_net(void); /* for crystallize copy */

/* Blend scripted fallback with learned policy. */
MdIntent md_rival_decide(const MdFightState *fight, const MdIntent *scripted);

/* Record a player demo sample (call each fight tick). */
void md_rival_record_player(const MdFightState *fight, const MdIntent *player_intent);

/* Imitation SGD after a round ends. */
void md_rival_on_round_end(void);

/* Persist weights after a match. */
void md_rival_on_match_end(void);

/* Isolated Rift Run brain — does not touch live/snapshot/facet. */
void md_rival_begin_run(uint32_t seed);
void md_rival_end_run(void);
bool md_rival_run_active(void);
void md_rival_run_set_learn_mul(int mul); /* 0 silence, 1 normal, 2 flood */
void md_rival_run_set_script_only(bool on);
void md_rival_run_set_trust_bonus(float bonus);
bool md_rival_run_save_ghost_weights(const char *path);
bool md_rival_run_load_ghost_weights(const char *path);
void md_rival_run_steal_burst(void);

int md_rival_awakening(void);          /* 0..3 */
float md_rival_policy_trust(void);     /* 0..1 blend weight toward net */
uint64_t md_rival_samples_seen(void);
float md_rival_last_accuracy(void);    /* 0..1, last train eval */

#endif /* MIRROR_DUEL_RIVAL_H */
