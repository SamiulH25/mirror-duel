#include "arena/arena_def.h"

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* Shard Garden — fractured pads over void (bridge network). */
static const MdArenaBridge s_garden_bridges[] = {
    {-9.0f, 0.0f, 9.0f, 0.0f, 1.9f},
    {0.0f, -9.0f, 0.0f, 9.0f, 1.9f},
    {-6.5f, -6.5f, 6.5f, 6.5f, 1.45f},
    {-6.5f, 6.5f, 6.5f, -6.5f, 1.45f},
    {-4.0f, 4.0f, -4.0f, -4.0f, 1.55f},
    {4.0f, 4.0f, 4.0f, -4.0f, 1.55f},
};

static const MdArenaDef s_garden = {
    .id = MD_ARENA_SHARD_GARDEN,
    .name = "Shard Garden",
    .tagline = "Broken panes. Every step is a bet.",
    .floor = MD_FLOOR_BRIDGES,
    .outer_radius = MD_ARENA_RADIUS,
    .rim_lethal = true,
    .rim_margin = 0.35f,
    .spawn_player = {-7.0f, 0.0f, 0.0f},
    .spawn_rival = {7.0f, 0.0f, 0.0f},
    .facing_player = 0.0f,
    .facing_rival = MD_PI,
    .wall_count = 0,
    .walls = NULL,
    .hole_count = 0,
    .holes = NULL,
    .bridge_count = 6,
    .bridges = s_garden_bridges,
    .spawn_pad_radius = 2.1f,
};

const MdArenaDef *md_arena_def_shard_garden(void)
{
    return &s_garden;
}
