#ifndef MIRROR_DUEL_GARAGE_H
#define MIRROR_DUEL_GARAGE_H

#include "core/types.h"

void md_garage_init(MdGame *game, bool for_descent);
void md_garage_update(MdGame *game);
void md_garage_draw(const MdGame *game);

#endif /* MIRROR_DUEL_GARAGE_H */
