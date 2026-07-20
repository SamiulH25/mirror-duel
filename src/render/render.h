#ifndef MIRROR_DUEL_RENDER_H
#define MIRROR_DUEL_RENDER_H

#include "core/types.h"

void md_render_init(MdGame *game);
void md_render_shutdown(void);
void md_render_frame(const MdGame *game);
void md_render_arena(const MdFightState *fight);
void md_render_fighter(const MdFighter *f, int awakening_stage);
void md_render_fighter_ex(const MdFighter *f, int awakening_stage, float plating_pulse);

#endif /* MIRROR_DUEL_RENDER_H */
