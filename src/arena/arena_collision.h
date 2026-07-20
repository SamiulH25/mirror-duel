#ifndef MIRROR_DUEL_ARENA_COLLISION_H
#define MIRROR_DUEL_ARENA_COLLISION_H

#include "arena/arena_def.h"

#include <stdbool.h>

/* True if (x,z) is on solid walkable floor (including spawn pads). */
bool md_arena_is_walkable(const MdArenaDef *def, float x, float z);

/* True if standing here should trigger ring-out / fall cinema. */
bool md_arena_should_fall(const MdArenaDef *def, float x, float z);

/* Push position out of wall segments; zeroes outward wall-normal velocity. */
void md_arena_resolve_walls(const MdArenaDef *def, float *x, float *z, float *vx, float *vz,
                            float fighter_radius);

Vector3 md_arena_spawn(const MdArenaDef *def, MdFighterId who);
float md_arena_spawn_facing(const MdArenaDef *def, MdFighterId who);

#endif /* MIRROR_DUEL_ARENA_COLLISION_H */
