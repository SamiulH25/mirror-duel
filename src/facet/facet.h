#ifndef MIRROR_DUEL_FACET_H
#define MIRROR_DUEL_FACET_H

#include "core/types.h"
#include "nn/mlp.h"

#include <stdbool.h>

#define MD_FACET_DIR "saves/facets"
#define MD_FACET_INDEX_PATH "saves/facets/index.md"

void md_facet_collection_init(MdFacetCollection *c);
bool md_facet_collection_load(MdFacetCollection *c);
bool md_facet_collection_save(const MdFacetCollection *c);

const char *md_facet_archetype_title(MdFacetArchetype arch);
const char *md_facet_archetype_whisper(MdFacetArchetype arch);

void md_habits_reset(MdMatchHabits *h);
void md_habits_sample(MdMatchHabits *h, const MdFightState *fight, const MdIntent *player_intent);

/* After a live match: maybe crystallize from live rival net + habits. */
MdFacetArchetype md_facet_maybe_crystallize(MdFacetCollection *c, const MdMlp *live_net,
                                            const MdFightState *fight, const MdMatchHabits *habits,
                                            const MdProfile *profile);

int md_facet_find_slot(const MdFacetCollection *c, MdFacetArchetype arch);
bool md_facet_load_weights(const MdFacetSlot *slot, MdMlp *out);
bool md_facet_save_weights(const MdFacetSlot *slot, const MdMlp *net);
bool md_facet_any_owned(const MdFacetCollection *c);
int md_facet_owned_count(const MdFacetCollection *c);

/* Mark invite facet defeated after a player win (Portrait Wall). */
void md_facet_mark_defeated(MdFacetCollection *c, int slot);

/* Hub: cycle invite_slot among occupied facets (dir ±1). Persists index. */
bool md_facet_cycle_invite(MdFacetCollection *c, int dir);

/* P12 Facet Fusion: fill out_slots[0..out_n) with occupied slot indices in stable order.
 * Returns count (0 if fewer than 2 owned). */
int md_facet_build_fusion_queue(const MdFacetCollection *c, int *out_slots, int out_cap);

#endif /* MIRROR_DUEL_FACET_H */
