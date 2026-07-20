#ifndef MIRROR_DUEL_STATS_H
#define MIRROR_DUEL_STATS_H

#include "core/types.h"

void md_stats_open(MdGame *game);
void md_stats_update(MdGame *game);
void md_stats_draw(const MdGame *game);

#endif /* MIRROR_DUEL_STATS_H */
