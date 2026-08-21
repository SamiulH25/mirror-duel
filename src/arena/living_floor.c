#include "arena/living_floor.h"

/* P14 — Living Floor state. Tiny, static, no heap: the tear is a single
 * event per match, resolved lazily per-pit so collision and render share
 * one source of truth (the query functions below). */

#include <stddef.h>

#define MD_LIVINGFLOOR_CLASSIC_HOLE_R 1.7f
#define MD_LIVINGFLOOR_CROWN_WIDEN 0.6f

static bool s_armed;
static bool s_torn;

void md_arena_livingfloor_enable(bool on)
{
    s_armed = on;
    s_torn = false;
}

void md_arena_livingfloor_reset(void)
{
    s_torn = false;
}

void md_arena_livingfloor_notify_ko(void)
{
    if (!s_armed || s_torn) {
        return;
    }
    s_torn = true;
}

float md_arena_livingfloor_widen(const MdArenaDef *def)
{
    if (!s_armed || !s_torn || def == NULL) {
        return 0.0f;
    }
    if (def->id != MD_ARENA_HOLLOW_CROWN) {
        return 0.0f;
    }
    return MD_LIVINGFLOOR_CROWN_WIDEN;
}

bool md_arena_livingfloor_extra_hole(const MdArenaDef *def, MdArenaHole *out)
{
    if (!s_armed || !s_torn || def == NULL || out == NULL) {
        return false;
    }
    if (def->id != MD_ARENA_CLASSIC) {
        return false;
    }
    out->cx = 0.0f;
    out->cz = 0.0f;
    out->radius = MD_LIVINGFLOOR_CLASSIC_HOLE_R;
    return true;
}

bool md_arena_livingfloor_torn(void)
{
    return s_torn;
}
