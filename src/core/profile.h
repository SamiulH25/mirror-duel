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

#endif /* MIRROR_DUEL_PROFILE_H */
