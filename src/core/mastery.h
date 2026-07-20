#ifndef MIRROR_DUEL_MASTERY_H
#define MIRROR_DUEL_MASTERY_H

#include "core/types.h"

/* Per-weapon mastery titles from wins-with-weapon (diegetic, no XP bar). */
const char *md_mastery_title(MdWeaponId weapon, const MdProfile *p);

/* True if this arm has beaten an APEX rival (Armory nick). */
bool md_mastery_has_apex_nick(const MdProfile *p, MdWeaponId weapon);

/* Call on live match end when player wins vs APEX with a weapon. */
void md_mastery_on_apex_win(MdProfile *p, MdWeaponId weapon);

int md_mastery_tier(MdWeaponId weapon, const MdProfile *p); /* 0..3 */

#endif /* MIRROR_DUEL_MASTERY_H */
