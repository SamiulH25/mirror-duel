#include "arena/arena_def.h"

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

/* Bay Pad — solid walled range floor (no void rim-out).
 * Descent default environment; iron clamp keeps Frames on the deck. */
static const MdArenaDef s_classic = {
    .id = MD_ARENA_CLASSIC,
    .name = "Bay Pad",
    .tagline = "Solid range floor. Finish the contact — the rim won't.",
    .floor = MD_FLOOR_WALLED_DISK,
    .outer_radius = MD_ARENA_RADIUS,
    .rim_lethal = false,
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
