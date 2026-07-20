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
} MdArenaDef;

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

#endif /* MIRROR_DUEL_ARENA_DEF_H */
