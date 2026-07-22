#ifndef MIRROR_DUEL_LOADOUT_PROFILE_H
#define MIRROR_DUEL_LOADOUT_PROFILE_H

#include "core/types.h"
#include "loadout/loadout.h"

#define MD_PROFILE_SAVE_VERSION 2

void md_profile_blueprint_init_starter(MdProfile *p);
bool md_profile_owns_part(const MdProfile *p, MdPartId id);
bool md_profile_unlock_part(MdProfile *p, MdPartId id);
int md_profile_enumerate_owned_compatible(const MdProfile *p, MdPartSlot slot,
                                          const MdMechLoadout *draft, MdPartId *out, int cap);
bool md_profile_save_garage_loadout(MdProfile *p, const MdMechLoadout *loadout);
void md_profile_load_garage_loadout(const MdProfile *p, MdMechLoadout *out);
bool md_profile_save_build_slot(MdProfile *p, int slot_index, const MdMechLoadout *loadout);
void md_profile_load_build_slot(const MdProfile *p, int slot_index, MdMechLoadout *out);
void md_profile_clamp_garage_build(MdProfile *p, MdMechLoadout *io);
bool md_profile_part_owned_or_starter(MdPartId id);
int md_part_unlock_act(MdPartId id);

#endif /* MIRROR_DUEL_LOADOUT_PROFILE_H */
