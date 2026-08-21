#ifndef MIRROR_DUEL_STATS_H
#define MIRROR_DUEL_STATS_H

#include "core/types.h"

void md_stats_open(MdGame *game);
void md_stats_update(MdGame *game);
void md_stats_draw(const MdGame *game);

/* Status line shown under the Rival Exchange rows. */
void md_stats_set_exchange_msg(const char *msg);

#endif /* MIRROR_DUEL_STATS_H */
