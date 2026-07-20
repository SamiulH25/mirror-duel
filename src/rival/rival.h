#ifndef MIRROR_DUEL_RIVAL_H
#define MIRROR_DUEL_RIVAL_H

#include "core/types.h"

/* Persistent learning rival: records player demos, imitates between rounds. */

#define MD_RIVAL_SAVE_PATH "saves/rival.mdweights"
#define MD_RIVAL_AWAKENING_MAX 3

void md_rival_init(void);
void md_rival_shutdown(void);

/* Wipe weights + buffer (Shatter Rival). */
void md_rival_shatter(void);

/* Blend scripted fallback with learned policy. */
MdIntent md_rival_decide(const MdFightState *fight, const MdIntent *scripted);

/* Record a player demo sample (call each fight tick). */
void md_rival_record_player(const MdFightState *fight, const MdIntent *player_intent);

/* Imitation SGD after a round ends. */
void md_rival_on_round_end(void);

/* Persist weights after a match. */
void md_rival_on_match_end(void);

int md_rival_awakening(void);          /* 0..3 */
float md_rival_policy_trust(void);     /* 0..1 blend weight toward net */
uint64_t md_rival_samples_seen(void);
float md_rival_last_accuracy(void);    /* 0..1, last train eval */

#endif /* MIRROR_DUEL_RIVAL_H */
