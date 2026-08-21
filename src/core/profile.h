#ifndef MIRROR_DUEL_PROFILE_H
#define MIRROR_DUEL_PROFILE_H

#include "core/types.h"

#define MD_PROFILE_PATH "saves/profile.md"

void md_profile_init(MdProfile *p); /* defaults */
bool md_profile_load(MdProfile *p);
bool md_profile_save(const MdProfile *p);

/* Legend from chronicle (SPARK..INFERNO). */
MdLegendStage md_profile_legend(const MdProfile *p);
const char *md_legend_name(MdLegendStage stage);       /* "SPARK" */
const char *md_awakening_title(int awakening_0_to_3);  /* "ECHO" */

/* Call once when a live (non-frozen) match ends. */
void md_profile_on_match_end(MdProfile *p, const MdFightState *fight);

/* Fill chronicle line: "SPARK faces ECHO · 7 duels in the rift" */
void md_profile_chronicle(const MdProfile *p, int rival_awakening, char *out, int out_cap);

/* One-shot hub whispers; sets menu.whisper + timer if newly earned. */
void md_profile_maybe_whisper(MdGame *game);

int md_profile_favorite_weapon(const MdProfile *p); /* 0..3 by win counts */

/* P14 tallies — facet/arena counters only; no chronicle side effects.
 * opp_arch: MdFacetArchetype or -1; arena_id: MdArenaId or -1. */
void md_profile_record_match(MdProfile *p, int opp_arch, int arena_id, bool player_won);

/* The rival face that still beats you: most-played archetype (3+ duels),
 * ranked by player loss pct. False when no archetype has 3+ duels. */
bool md_profile_nemesis(const MdProfile *p, int *out_arch, int *out_loss_pct, int *out_games);

/* Letter from Tomorrow — rare hub whisper naming a facet you haven't met yet.
 * ~12% per call, at most once per day. Returns false silently otherwise. */
bool md_letter_tomorrow(const MdProfile *p, char *out, int out_n);

#endif /* MIRROR_DUEL_PROFILE_H */
