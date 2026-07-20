#include "arena/arena_def.h"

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

const MdArenaDef *md_arena_get(MdArenaId id)
{
    switch (md_arena_clamp_id((int)id)) {
    case MD_ARENA_CAGE:
        return md_arena_def_cage();
    case MD_ARENA_HOLLOW_CROWN:
        return md_arena_def_hollow_crown();
    case MD_ARENA_SPIRE_WALK:
        return md_arena_def_spire_walk();
    case MD_ARENA_TWIN_MOATS:
        return md_arena_def_twin_moats();
    case MD_ARENA_SHARD_GARDEN:
        return md_arena_def_shard_garden();
    case MD_ARENA_CLASSIC:
    default:
        return md_arena_def_classic();
    }
}

const char *md_arena_name(MdArenaId id)
{
    const MdArenaDef *d = md_arena_get(id);
    return (d != NULL && d->name != NULL) ? d->name : "Obsidian";
}
