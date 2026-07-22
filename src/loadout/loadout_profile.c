#include "loadout/loadout_profile.h"

#include <string.h>

static const MdPartId MD_STARTER_BLUEPRINTS[] = {
    MD_PART_HEAD_SCANNER,
    MD_PART_CORE_LIGHT,
    MD_PART_CORE_MID,
    MD_PART_CORE_HEAVY,
    MD_PART_ARMS_STANDARD,
    MD_PART_LEGS_BIPED,
    MD_PART_LEGS_REVERSE,
    MD_PART_LEGS_QUAD,
    MD_PART_LEGS_TANK,
    MD_PART_GEN_STANDARD,
    MD_PART_BOOST_STANDARD,
    MD_PART_FCS_STANDARD,
    MD_PART_SUPPORT_NONE,
    MD_PART_WPN_BLADES_L,
    MD_PART_WPN_BLADES_R,
    MD_PART_WPN_GLAIVE_L,
    MD_PART_WPN_GLAIVE_R,
    MD_PART_WPN_BOW_L,
    MD_PART_WPN_BOW_R,
    MD_PART_WPN_SHIELD_L,
    MD_PART_WPN_SHIELD_R,
};

static bool md_profile_has_blueprint(const MdProfile *p, MdPartId id)
{
    if (p == NULL || id == MD_PART_INVALID) {
        return false;
    }
    for (int i = 0; i < p->blueprint_count; ++i) {
        if (p->blueprints[i] == id) {
            return true;
        }
    }
    return false;
}

bool md_profile_part_owned_or_starter(MdPartId id)
{
    for (size_t i = 0; i < sizeof(MD_STARTER_BLUEPRINTS) / sizeof(MD_STARTER_BLUEPRINTS[0]); ++i) {
        if (MD_STARTER_BLUEPRINTS[i] == id) {
            return true;
        }
    }
    return false;
}

int md_part_unlock_act(MdPartId id)
{
    switch (id) {
    case MD_PART_ARMS_STABILIZER:
    case MD_PART_WPN_SCATTER_L:
    case MD_PART_WPN_SCATTER_R:
    case MD_PART_WPN_CANNON_L:
    case MD_PART_WPN_CANNON_R:
    case MD_PART_GEN_BOOST_COIL:
    case MD_PART_FCS_HEAT_SINK:
    case MD_PART_SUPPORT_RADAR:
        return 2;
    case MD_PART_ARMS_RESPONSE:
    case MD_PART_WPN_PILE_L:
    case MD_PART_WPN_PILE_R:
    case MD_PART_BOOST_SURGE:
    case MD_PART_SUPPORT_REFORM:
    case MD_PART_SUPPORT_COOLING:
        return 2;
    case MD_PART_ARMS_HEAVY:
    case MD_PART_WPN_MISSILE_L:
    case MD_PART_WPN_MISSILE_R:
    case MD_PART_WPN_ARC_L:
    case MD_PART_WPN_ARC_R:
    case MD_PART_SUPPORT_AMMO:
    case MD_PART_SUPPORT_REACTIVE:
        return 3;
    default:
        return 1;
    }
}

void md_profile_blueprint_init_starter(MdProfile *p)
{
    if (p == NULL) {
        return;
    }
    p->blueprint_count = 0;
    for (size_t i = 0; i < sizeof(MD_STARTER_BLUEPRINTS) / sizeof(MD_STARTER_BLUEPRINTS[0]); ++i) {
        md_profile_unlock_part(p, MD_STARTER_BLUEPRINTS[i]);
    }
    md_loadout_default(&p->garage_loadout);
    for (int i = 0; i < MD_PROFILE_BUILD_SLOTS; ++i) {
        md_loadout_default(&p->build_slots[i]);
    }
}

bool md_profile_owns_part(const MdProfile *p, MdPartId id)
{
    if (md_profile_part_owned_or_starter(id)) {
        return true;
    }
    return md_profile_has_blueprint(p, id);
}

bool md_profile_unlock_part(MdProfile *p, MdPartId id)
{
    if (p == NULL || !md_part_id_valid(id)) {
        return false;
    }
    if (md_profile_has_blueprint(p, id)) {
        return false;
    }
    if (p->blueprint_count >= MD_PROFILE_BLUEPRINT_MAX) {
        return false;
    }
    p->blueprints[p->blueprint_count++] = id;
    return true;
}

static bool md_loadout_part_equipped_elsewhere(const MdMechLoadout *draft, MdPartSlot slot,
                                               MdPartId id)
{
    if (draft == NULL) {
        return false;
    }
    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        if (i == (int)slot) {
            continue;
        }
        if (draft->slot[i] == id) {
            return true;
        }
    }
    return false;
}

static bool md_profile_part_compatible_draft(const MdProfile *p, MdPartSlot slot, MdPartId id,
                                             const MdMechLoadout *draft)
{
    if (!md_profile_owns_part(p, id)) {
        return false;
    }
    const MdPartDef *def = md_part_def(id);
    if (def == NULL || def->slot != slot) {
        return false;
    }
    if (draft == NULL) {
        return true;
    }
    if (md_loadout_part_equipped_elsewhere(draft, slot, id)) {
        return false;
    }
    MdMechLoadout trial = *draft;
    trial.slot[slot] = id;
    return md_loadout_validate(&trial, NULL, 0) == MD_LOADOUT_OK;
}

int md_profile_enumerate_owned_compatible(const MdProfile *p, MdPartSlot slot,
                                          const MdMechLoadout *draft, MdPartId *out, int cap)
{
    if (p == NULL || out == NULL || cap <= 0 || slot < 0 || slot >= MD_PART_SLOT_COUNT) {
        return 0;
    }
    int n = 0;
    int count = md_part_catalog_count();
    for (int i = 0; i < count && n < cap; ++i) {
        MdPartId id = md_part_catalog_id(i);
        const MdPartDef *def = md_part_def(id);
        if (def == NULL || def->slot != slot) {
            continue;
        }
        if (!md_profile_part_compatible_draft(p, slot, id, draft)) {
            continue;
        }
        out[n++] = id;
    }
    return n;
}

bool md_profile_save_garage_loadout(MdProfile *p, const MdMechLoadout *loadout)
{
    if (p == NULL || loadout == NULL) {
        return false;
    }
    MdMechLoadout trial = *loadout;
    md_profile_clamp_garage_build(p, &trial);
    if (md_loadout_validate(&trial, NULL, 0) != MD_LOADOUT_OK) {
        return false;
    }
    p->garage_loadout = trial;
    return true;
}

void md_profile_load_garage_loadout(const MdProfile *p, MdMechLoadout *out)
{
    if (p == NULL || out == NULL) {
        return;
    }
    *out = p->garage_loadout;
    md_loadout_clamp(out);
}

bool md_profile_save_build_slot(MdProfile *p, int slot_index, const MdMechLoadout *loadout)
{
    if (p == NULL || loadout == NULL || slot_index < 0 || slot_index >= MD_PROFILE_BUILD_SLOTS) {
        return false;
    }
    MdMechLoadout trial = *loadout;
    md_profile_clamp_garage_build(p, &trial);
    if (md_loadout_validate(&trial, NULL, 0) != MD_LOADOUT_OK) {
        return false;
    }
    p->build_slots[slot_index] = trial;
    return true;
}

void md_profile_load_build_slot(const MdProfile *p, int slot_index, MdMechLoadout *out)
{
    if (p == NULL || out == NULL || slot_index < 0 || slot_index >= MD_PROFILE_BUILD_SLOTS) {
        return;
    }
    *out = p->build_slots[slot_index];
    md_loadout_clamp(out);
}

void md_profile_clamp_garage_build(MdProfile *p, MdMechLoadout *io)
{
    if (io == NULL) {
        return;
    }
    md_loadout_clamp(io);
    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        if (!md_profile_owns_part(p, io->slot[i])) {
            io->slot[i] = md_part_default_for_slot((MdPartSlot)i);
        }
    }
    if (md_loadout_validate(io, NULL, 0) != MD_LOADOUT_OK) {
        md_loadout_default(io);
        if (p != NULL) {
            for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
                if (!md_profile_owns_part(p, io->slot[i])) {
                    io->slot[i] = md_part_default_for_slot((MdPartSlot)i);
                }
            }
        }
    }
}
