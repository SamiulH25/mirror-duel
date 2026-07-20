#include "arena/arena_def.h"

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* Pre-P9 open disk — must stay behavior-identical. */
static const MdArenaDef s_classic = {
    .id = MD_ARENA_CLASSIC,
    .name = "Classic Obsidian",
    .tagline = "Open rift disk. The rim always waits.",
    .floor = MD_FLOOR_DISK,
    .outer_radius = MD_ARENA_RADIUS,
    .rim_lethal = true,
    .rim_margin = 0.35f,
    .spawn_player = {-5.0f, 0.0f, 0.0f},
    .spawn_rival = {5.0f, 0.0f, 0.0f},
    .facing_player = 0.0f,
    .facing_rival = MD_PI,
    .wall_count = 0,
    .walls = NULL,
    .hole_count = 0,
    .holes = NULL,
    .bridge_count = 0,
    .bridges = NULL,
    .spawn_pad_radius = 0.0f,
};

const MdArenaDef *md_arena_def_classic(void)
{
    return &s_classic;
}
