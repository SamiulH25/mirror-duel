#include "arena/arena_def.h"

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* Eclipse Well — sealed iron ring around a hungry center well.
 * Cage-style wall segments close the ring at ~13.0 (clamp at outer 14.0
 * stays out of reach); the well r 2.2 is lethal from the first breath.
 * rim_lethal = false: the iron decides who leaves, not the rim. */
#define MD_ECLIPSE_RADIUS 14.0f

static const MdArenaWallSeg s_eclipse_walls[] = {
    /* Closed 16-gon iron ring at radius 13.0 (Cage rib style). */
    {13.00f, 0.00f, 12.01f, 4.97f, 0.40f},
    {12.01f, 4.97f, 9.19f, 9.19f, 0.40f},
    {9.19f, 9.19f, 4.97f, 12.01f, 0.40f},
    {4.97f, 12.01f, 0.00f, 13.00f, 0.40f},
    {0.00f, 13.00f, -4.97f, 12.01f, 0.40f},
    {-4.97f, 12.01f, -9.19f, 9.19f, 0.40f},
    {-9.19f, 9.19f, -12.01f, 4.97f, 0.40f},
    {-12.01f, 4.97f, -13.00f, 0.00f, 0.40f},
    {-13.00f, 0.00f, -12.01f, -4.97f, 0.40f},
    {-12.01f, -4.97f, -9.19f, -9.19f, 0.40f},
    {-9.19f, -9.19f, -4.97f, -12.01f, 0.40f},
    {-4.97f, -12.01f, -0.00f, -13.00f, 0.40f},
    {-0.00f, -13.00f, 4.97f, -12.01f, 0.40f},
    {4.97f, -12.01f, 9.19f, -9.19f, 0.40f},
    {9.19f, -9.19f, 12.01f, -4.97f, 0.40f},
    {12.01f, -4.97f, 13.00f, -0.00f, 0.40f},
};

static const MdArenaHole s_eclipse_holes[] = {
    {.cx = 0.0f, .cz = 0.0f, .radius = 2.2f},
};

static const MdArenaDef s_eclipse_well = {
    .id = MD_ARENA_ECLIPSE_WELL,
    .name = "Eclipse Well",
    .tagline = "The iron keeps you in. The well keeps what falls.",
    .floor = MD_FLOOR_WALLED_DISK,
    .outer_radius = MD_ECLIPSE_RADIUS,
    .rim_lethal = false,
    .rim_margin = 0.35f,
    /* Standard spawn lane — clear of the lip by a comfortable dash. */
    .spawn_player = {-5.0f, 0.0f, 0.0f},
    .spawn_rival = {5.0f, 0.0f, 0.0f},
    .facing_player = 0.0f,
    .facing_rival = MD_PI,
    .wall_count = (int)(sizeof(s_eclipse_walls) / sizeof(s_eclipse_walls[0])),
    .walls = s_eclipse_walls,
    .hole_count = 1,
    .holes = s_eclipse_holes,
    .bridge_count = 0,
    .bridges = NULL,
    .spawn_pad_radius = 0.0f,
};

const MdArenaDef *md_arena_def_eclipse_well(void)
{
    return &s_eclipse_well;
}
