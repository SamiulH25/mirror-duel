#ifndef MIRROR_DUEL_RIFTRUN_UI_H
#define MIRROR_DUEL_RIFTRUN_UI_H

#include "core/types.h"

void md_riftrun_ui_open(MdGame *game);
void md_riftrun_ui_update(MdGame *game);
void md_riftrun_ui_draw(const MdGame *game);

void md_riftrun_draft_update(MdGame *game);
void md_riftrun_draft_draw(const MdGame *game);

#endif /* MIRROR_DUEL_RIFTRUN_UI_H */
