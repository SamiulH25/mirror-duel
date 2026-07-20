#include "arena/arena_def.h"

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* Hollow Crown — donut rim around a center well.
 * Well ~3.5 leaves a thick fightable annulus; spawns sit mid-rim with pads
 * so dash-in from spawn cannot soft-lock into the void. */
static const MdArenaHole s_crown_holes[] = {
    {.cx = 0.0f, .cz = 0.0f, .radius = 3.5f},
};

static const MdArenaDef s_crown = {
    .id = MD_ARENA_HOLLOW_CROWN,
    .name = "Hollow Crown",
    .tagline = "A well at the heart. Keep the rim — or join the void.",
    .floor = MD_FLOOR_DISK_HOLE,
    .outer_radius = MD_ARENA_RADIUS,
    .rim_lethal = true,
    .rim_margin = 0.35f,
    /* Mid-rim: ~3.5m from well lip, ~7m from outer void. */
    .spawn_player = {-7.0f, 0.0f, 0.0f},
    .spawn_rival = {7.0f, 0.0f, 0.0f},
    .facing_player = 0.0f,
    .facing_rival = MD_PI,
    .wall_count = 0,
    .walls = NULL,
    .hole_count = 1,
    .holes = s_crown_holes,
    .bridge_count = 0,
    .bridges = NULL,
    .spawn_pad_radius = 1.6f,
};

const MdArenaDef *md_arena_def_hollow_crown(void)
{
    return &s_crown;
}
