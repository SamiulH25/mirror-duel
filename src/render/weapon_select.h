#ifndef MIRROR_DUEL_WEAPON_SELECT_H
#define MIRROR_DUEL_WEAPON_SELECT_H

#include "core/types.h"

void md_weapon_select_init(MdGame *game);
void md_weapon_select_update(MdGame *game); /* input + confirm → start match */
void md_weapon_select_draw(const MdGame *game);

#endif /* MIRROR_DUEL_WEAPON_SELECT_H */
