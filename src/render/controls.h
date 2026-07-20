#ifndef MIRROR_DUEL_CONTROLS_H
#define MIRROR_DUEL_CONTROLS_H

#include "core/types.h"

/* M6 controller / keyboard remapping overlay. */

void md_controls_open(MdGame *game); /* push MD_SCENE_CONTROLS, stash return scene */
void md_controls_update(MdGame *game);
void md_controls_draw(const MdGame *game);

#endif /* MIRROR_DUEL_CONTROLS_H */
