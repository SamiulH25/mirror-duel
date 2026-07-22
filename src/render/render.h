#ifndef MIRROR_DUEL_RENDER_H
#define MIRROR_DUEL_RENDER_H

#include "core/types.h"

void md_render_init(MdGame *game);
void md_render_shutdown(void);
void md_render_frame(const MdGame *game);
void md_render_arena(const MdFightState *fight);
void md_render_fighter(const MdFighter *f, int awakening_stage);
/* plating_pulse: 0..1 reform plating glow. reduce_flash softens hit-stun flicker.
 * cold_copy: RF4 0..1 polymer sheen + late paint drift toward hot-trace (Descent). */
void md_render_fighter_ex(const MdFighter *f, int awakening_stage, float plating_pulse,
                          bool reduce_flash, float cold_copy);

#endif /* MIRROR_DUEL_RENDER_H */
