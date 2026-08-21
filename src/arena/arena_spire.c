#include "arena/arena_def.h"

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* Spire Walk — cross of bridges over void.
 * Wide east-west lane for dueling; narrower north-south spurs for flank bets.
 * Overlap at origin forms a fightable hub; spawn pads keep openers safe. */
static const MdArenaBridge s_spire_bridges[] = {
    /* East-west main span (dueling lane) */
    {.ax = -12.0f, .az = 0.0f, .bx = 12.0f, .bz = 0.0f, .half_width = 2.35f},
    /* North spur (riskier) */
    {.ax = 0.0f, .az = -1.2f, .bx = 0.0f, .bz = -11.0f, .half_width = 1.55f},
    /* South spur (riskier) */
    {.ax = 0.0f, .az = 1.2f, .bx = 0.0f, .bz = 11.0f, .half_width = 1.55f},
};

/* P14 — Rift vent mid main span: the stone breathes upward here and a
 * dash rides the exhale (+45% boost). */
static const MdArenaZone s_spire_zones[] = {
    {.pos = {4.0f, 0.0f, 0.0f}, .radius = 1.6f, .kind = MD_ZONE_VENT},
};

static const MdArenaDef s_spire = {
    .id = MD_ARENA_SPIRE_WALK,
    .name = "Spire Walk",
    .tagline = "Narrow stone over nothing. One step wrong ends it.",
    .floor = MD_FLOOR_BRIDGES,
    .outer_radius = MD_ARENA_RADIUS,
    .rim_lethal = true,
    .rim_margin = 0.35f,
    /* On the main span, clear of the hub scramble. */
    .spawn_player = {-8.0f, 0.0f, 0.0f},
    .spawn_rival = {8.0f, 0.0f, 0.0f},
    .facing_player = 0.0f,
    .facing_rival = MD_PI,
    .wall_count = 0,
    .walls = NULL,
    .hole_count = 0,
    .holes = NULL,
    .bridge_count = 3,
    .bridges = s_spire_bridges,
    .spawn_pad_radius = 2.2f,
    .zone_count = (int)(sizeof(s_spire_zones) / sizeof(s_spire_zones[0])),
    .zones = s_spire_zones,
};

const MdArenaDef *md_arena_def_spire_walk(void)
{
    return &s_spire;
}
