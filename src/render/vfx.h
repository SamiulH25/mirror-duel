#ifndef MIRROR_DUEL_VFX_H
#define MIRROR_DUEL_VFX_H

#include "core/types.h"

/* Render-side juice: sparks, slash arcs, projectiles, finishers, camera punch. */

void md_vfx_draw(const MdFightState *fight);
void md_vfx_apply_camera(MdGame *game); /* punch/shake from fight.camera_shake */

#endif /* MIRROR_DUEL_VFX_H */
