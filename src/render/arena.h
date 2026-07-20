#ifndef MIRROR_DUEL_ARENA_H
#define MIRROR_DUEL_ARENA_H

#include "core/types.h"

/* Obsidian Rift stage: disk, rim, cracks, void shards. Call inside Mode3D. */
void md_arena_draw(const MdFightState *fight);
/* Soft 2D vignette / edge wash — call after EndMode3D during fight. */
void md_arena_draw_overlay(void);

#endif /* MIRROR_DUEL_ARENA_H */
