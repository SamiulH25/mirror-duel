#ifndef MIRROR_DUEL_VFX_H
#define MIRROR_DUEL_VFX_H

#include "core/types.h"

/* Render-side juice: sparks, slash arcs, projectiles, finishers, camera punch. */

/* player_mastery_tier: 0..3 — tier 3 warms finisher-ready aura slightly. */
void md_vfx_draw(const MdFightState *fight, int player_mastery_tier);
/* Tiny tier-3 mastery breath under the player's feet. */
void md_vfx_draw_mastery_idle(const MdFighter *f, int mastery_tier);
void md_vfx_apply_camera(MdGame *game); /* punch/shake from fight.camera_shake */

#endif /* MIRROR_DUEL_VFX_H */
