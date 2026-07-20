#ifndef MIRROR_DUEL_PAUSE_H
#define MIRROR_DUEL_PAUSE_H

#include "core/types.h"

/* Soft pause over an active fight. */

void md_pause_open(MdGame *game);
void md_pause_update(MdGame *game);
void md_pause_draw(const MdGame *game);

#endif /* MIRROR_DUEL_PAUSE_H */
