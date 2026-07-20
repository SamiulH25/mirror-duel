#include "arena/arena_def.h"

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* The Cage — tighter walled KO pit.
 * Circular WALLED_DISK clamp is the sealed rim (rim_lethal=false → no ring-out).
 * Short diagonal stubs at the corners add bump geography without blocking the
 * east–west spawn lane or fighting the outer clamp. */
#define MD_CAGE_RADIUS 12.5f

static const MdArenaWallSeg s_cage_walls[] = {
    /* NW / NE / SW / SE corner ribs (~radius 8.5, clear of clamp at ~11.9). */
    {-7.4f, 6.6f, -6.6f, 7.4f, 0.40f},
    {6.6f, 7.4f, 7.4f, 6.6f, 0.40f},
    {-7.4f, -6.6f, -6.6f, -7.4f, 0.40f},
    {6.6f, -7.4f, 7.4f, -6.6f, 0.40f},
};

static const MdArenaDef s_cage = {
    .id = MD_ARENA_CAGE,
    .name = "The Cage",
    .tagline = "Iron rim. Nowhere to fall — only to finish.",
    .floor = MD_FLOOR_WALLED_DISK,
    .outer_radius = MD_CAGE_RADIUS,
    .rim_lethal = false,
    .rim_margin = 0.35f,
    .spawn_player = {-4.5f, 0.0f, 0.0f},
    .spawn_rival = {4.5f, 0.0f, 0.0f},
    .facing_player = 0.0f,
    .facing_rival = MD_PI,
    .wall_count = (int)(sizeof(s_cage_walls) / sizeof(s_cage_walls[0])),
    .walls = s_cage_walls,
    .hole_count = 0,
    .holes = NULL,
    .bridge_count = 0,
    .bridges = NULL,
    .spawn_pad_radius = 0.0f,
};

const MdArenaDef *md_arena_def_cage(void)
{
    return &s_cage;
}
