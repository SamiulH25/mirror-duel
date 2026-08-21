#ifndef MIRROR_DUEL_ARENA_DEF_H
#define MIRROR_DUEL_ARENA_DEF_H

#include "core/types.h"

#include <stdbool.h>

/* P9 — Obsidian Wounds arena data model.
 * Classic must match pre-P9 disk + rim-out behavior exactly. */

typedef enum MdArenaId {
    MD_ARENA_CLASSIC = 0,
    MD_ARENA_CAGE = 1,
    MD_ARENA_HOLLOW_CROWN = 2,
    MD_ARENA_SPIRE_WALK = 3,
    MD_ARENA_TWIN_MOATS = 4,   /* P12 */
    MD_ARENA_SHARD_GARDEN = 5, /* P12 */
    MD_ARENA_ECLIPSE_WELL = 6, /* P14 */
    MD_ARENA_COUNT
} MdArenaId;

typedef enum MdArenaFloorKind {
    MD_FLOOR_DISK = 0,        /* walk inside outer_radius; rim lethal if rim_lethal */
    MD_FLOOR_DISK_HOLE,       /* disk minus circular holes */
    MD_FLOOR_WALLED_DISK,     /* disk with walls; typically rim_lethal = false */
    MD_FLOOR_BRIDGES          /* only bridges (+ spawn pads); void elsewhere */
} MdArenaFloorKind;

typedef struct MdArenaWallSeg {
    float ax, az; /* segment endpoints in XZ */
    float bx, bz;
    float thickness; /* half-thickness push distance; 0.35 default ok */
} MdArenaWallSeg;

typedef struct MdArenaHole {
    float cx, cz;
    float radius;
} MdArenaHole;

typedef struct MdArenaBridge {
    float ax, az;
    float bx, bz;
    float half_width;
} MdArenaBridge;

/* P14 terrain zones — soft floor modifiers baked into the pit data.
 * Query via md_arena_zone_friction_mult / md_arena_zone_dash_boost. */
typedef enum MdArenaZoneKind {
    MD_ZONE_NONE = 0,
    MD_ZONE_SLICK = 1, /* footing loses grip: friction x0.55 */
    MD_ZONE_VENT = 2   /* rift vent underfoot: dash boost +45% */
} MdArenaZoneKind;

typedef struct MdArenaZone {
    Vector3 pos; /* XZ center; y ignored */
    float radius;
    int kind; /* MdArenaZoneKind */
} MdArenaZone;

typedef struct MdArenaDef {
    MdArenaId id;
    const char *name;     /* diegetic title */
    const char *tagline;  /* one short line for select UI */
    MdArenaFloorKind floor;
    float outer_radius;   /* Classic = MD_ARENA_RADIUS */
    bool rim_lethal;      /* fall when leaving outer disk */
    float rim_margin;     /* Classic uses ~0.35 */
    Vector3 spawn_player; /* ember side */
    Vector3 spawn_rival;  /* mercury side */
    float facing_player;  /* yaw */
    float facing_rival;

    int wall_count;
    const MdArenaWallSeg *walls;
    int hole_count;
    const MdArenaHole *holes;
    int bridge_count;
    const MdArenaBridge *bridges;

    /* Soft pads around spawns always walkable (bridges/crown safety). */
    float spawn_pad_radius;

    /* P14 terrain zones — soft floor patches (slick footing, dash vents). */
    int zone_count;
    const MdArenaZone *zones;
} MdArenaDef;

/* P14 arena seasons — palette-only grade applied in render/arena.c.
 * AUTO resolves through a deterministic month hash (arena_registry.c);
 * resulting map for months 1..12: 3 2 2 1 3 3 2 1 3 2 2 1 —
 * ash: Apr Aug Dec | flood: Feb Mar Jul Oct Nov | eclipse: Jan May Jun Sep. */
typedef enum MdArenaSeason {
    MD_ARENA_SEASON_AUTO = 0,
    MD_ARENA_SEASON_ASH = 1,
    MD_ARENA_SEASON_FLOOD = 2,
    MD_ARENA_SEASON_ECLIPSE = 3
} MdArenaSeason;

const MdArenaDef *md_arena_get(MdArenaId id);
const char *md_arena_name(MdArenaId id);
MdArenaId md_arena_clamp_id(int id);

/* Registry hooks — each pit file exports its def. */
const MdArenaDef *md_arena_def_classic(void);
const MdArenaDef *md_arena_def_cage(void);
const MdArenaDef *md_arena_def_hollow_crown(void);
const MdArenaDef *md_arena_def_spire_walk(void);
const MdArenaDef *md_arena_def_twin_moats(void);
const MdArenaDef *md_arena_def_shard_garden(void);
const MdArenaDef *md_arena_def_eclipse_well(void);
void md_arena_set_season(int season);
/* Effective season (AUTO resolved through the month hash). */
int md_arena_season(void);

/* P14 terrain zones — strongest zone at the point wins per kind. */
float md_arena_zone_friction_mult(Vector3 xz); /* 1.0 outside zones */
float md_arena_zone_dash_boost(Vector3 xz);    /* 0.0 outside zones */

#endif /* MIRROR_DUEL_ARENA_DEF_H */
