#ifndef MIRROR_DUEL_MENU_H
#define MIRROR_DUEL_MENU_H

#include "core/types.h"

/* M7 Rift Hub — branded main menu over live arena backdrop. */

void md_menu_init(MdGame *game);          /* enter hub; refresh legend/awakening */
void md_menu_begin_boot(MdGame *game);    /* ceremonial splash then hub */
void md_menu_update(MdGame *game);
void md_menu_draw(const MdGame *game);

#endif /* MIRROR_DUEL_MENU_H */
