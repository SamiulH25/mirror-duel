#include "arena/arena_def.h"

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* Twin Moats — wide ring with two offset wells. */
static const MdArenaHole s_moats_holes[] = {
    {.cx = -4.2f, .cz = 2.4f, .radius = 2.6f},
    {.cx = 4.2f, .cz = -2.4f, .radius = 2.6f},
};

static const MdArenaDef s_moats = {
    .id = MD_ARENA_TWIN_MOATS,
    .name = "Twin Moats",
    .tagline = "Two wells. Diagonal spacing decides.",
    .floor = MD_FLOOR_DISK_HOLE,
    .outer_radius = MD_ARENA_RADIUS,
    .rim_lethal = true,
    .rim_margin = 0.35f,
    .spawn_player = {-6.5f, 0.0f, -3.0f},
    .spawn_rival = {6.5f, 0.0f, 3.0f},
    .facing_player = 0.35f,
    .facing_rival = MD_PI + 0.35f,
    .wall_count = 0,
    .walls = NULL,
    .hole_count = 2,
    .holes = s_moats_holes,
    .bridge_count = 0,
    .bridges = NULL,
    .spawn_pad_radius = 1.6f,
};

const MdArenaDef *md_arena_def_twin_moats(void)
{
    return &s_moats;
}
