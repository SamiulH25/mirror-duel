#include "arena/arena_def.h"

#include <time.h>

/* P14 registry-owned arena globals: the season grade and the def the
 * game is currently simulating/drawing (terrain-zone queries are pinned
 * to it so fight code can ask without threading a def pointer). */

static int s_season = MD_ARENA_SEASON_AUTO;
static const MdArenaDef *s_current_def;

void md_arena_set_season(int season)
{
    if (season < MD_ARENA_SEASON_AUTO) {
        season = MD_ARENA_SEASON_AUTO;
    }
    if (season > MD_ARENA_SEASON_ECLIPSE) {
        season = MD_ARENA_SEASON_ECLIPSE;
    }
    s_season = season;
}

/* Deterministic month hash (Knuth multiplicative). Documented mapping,
 * months 1..12 -> ash/flood/eclipse: 1 2 2 1 3 3 2 1 3 2 2 1. */
static int md_arena_auto_season(void)
{
    time_t now = time(NULL);
    const struct tm *tmv = localtime(&now);
    int month = (tmv != NULL) ? (tmv->tm_mon + 1) : 1;
    unsigned hash = ((unsigned)month * 2654435761u) >> 22;
    return (int)(hash % 3u) + 1;
}

int md_arena_season(void)
{
    return (s_season == MD_ARENA_SEASON_AUTO) ? md_arena_auto_season() : s_season;
}

static float md_arena_zone_dist2(const MdArenaZone *z, Vector3 xz)
{
    float dx = xz.x - z->pos.x;
    float dz = xz.z - z->pos.z;
    return dx * dx + dz * dz;
}

float md_arena_zone_friction_mult(Vector3 xz)
{
    const MdArenaDef *def = s_current_def;
    if (def == NULL || def->zone_count <= 0 || def->zones == NULL) {
        return 1.0f;
    }
    float best = 1.0f;
    for (int i = 0; i < def->zone_count; ++i) {
        const MdArenaZone *z = &def->zones[i];
        if (z->kind != MD_ZONE_SLICK || z->radius <= 0.0f) {
            continue;
        }
        if (md_arena_zone_dist2(z, xz) <= z->radius * z->radius) {
            if (best > 0.55f) {
                best = 0.55f; /* strongest slick wins */
            }
        }
    }
    return best;
}

float md_arena_zone_dash_boost(Vector3 xz)
{
    const MdArenaDef *def = s_current_def;
    if (def == NULL || def->zone_count <= 0 || def->zones == NULL) {
        return 0.0f;
    }
    float best = 0.0f;
    for (int i = 0; i < def->zone_count; ++i) {
        const MdArenaZone *z = &def->zones[i];
        if (z->kind != MD_ZONE_VENT || z->radius <= 0.0f) {
            continue;
        }
        if (md_arena_zone_dist2(z, xz) <= z->radius * z->radius) {
            if (best < 0.45f) {
                best = 0.45f; /* strongest vent wins */
            }
        }
    }
    return best;
}

const MdArenaDef *md_arena_get(MdArenaId id)
{
    const MdArenaDef *def;
    switch (md_arena_clamp_id((int)id)) {
    case MD_ARENA_CAGE:
        def = md_arena_def_cage();
        break;
    case MD_ARENA_HOLLOW_CROWN:
        def = md_arena_def_hollow_crown();
        break;
    case MD_ARENA_SPIRE_WALK:
        def = md_arena_def_spire_walk();
        break;
    case MD_ARENA_TWIN_MOATS:
        def = md_arena_def_twin_moats();
        break;
    case MD_ARENA_SHARD_GARDEN:
        def = md_arena_def_shard_garden();
        break;
    case MD_ARENA_ECLIPSE_WELL:
        def = md_arena_def_eclipse_well();
        break;
    case MD_ARENA_CLASSIC:
    default:
        def = md_arena_def_classic();
        break;
    }
    s_current_def = def;
    return def;
}

MdArenaId md_arena_clamp_id(int id)
{
    if (id < 0) {
        return MD_ARENA_CLASSIC;
    }
    if (id >= MD_ARENA_COUNT) {
        return (MdArenaId)(MD_ARENA_COUNT - 1);
    }
    return (MdArenaId)id;
}


const char *md_arena_name(MdArenaId id)
{
    const MdArenaDef *d = md_arena_get(id);
    return (d != NULL && d->name != NULL) ? d->name : "Obsidian";
}
