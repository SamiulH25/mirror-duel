#ifndef MIRROR_DUEL_WAGER_H
#define MIRROR_DUEL_WAGER_H

#include "core/types.h"

#include <stdbool.h>

/* P14 wagers — arm before a duel; the stake rides until it settles. */

bool md_wager_armed(const MdProfile *p); /* true while a stake is riding */
void md_wager_arm(MdProfile *p);         /* put a stake on the next duel */

/* Call once when the wagered match ends. Disarms; a win banks one ember. */
void md_wager_settle(MdProfile *p, bool won);

/* Diegetic tier label by settled wins: 0 "Unblooded", 1-3 "Ember-Touched",
 * 4+ "Hot-Handed". */
const char *md_wager_flavor(uint32_t stakes_won);

#endif /* MIRROR_DUEL_WAGER_H */
