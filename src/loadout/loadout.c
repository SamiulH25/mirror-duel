#include "loadout/loadout.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static const float MD_BASE_AP = 100.0f;
static const float MD_BASE_DEFENSE = 1.0f;
static const float MD_BASE_STABILITY = 1.0f;
static const float MD_BASE_LOAD_LIMIT = 80.0f;
static const float MD_BASE_EN_CAPACITY = 0.0f;
static const float MD_BASE_EN_OUTPUT = 0.0f;
static const float MD_BASE_EN_RECHARGE = 1.0f;

static int md_loadout_split_pair(int primary)
{
    switch (primary) {
    case MD_PART_WPN_EMBER_BLADES:
        return MD_PART_WPN_MERCURY_SHIELD;
    case MD_PART_WPN_MERCURY_SHIELD:
        return MD_PART_WPN_EMBER_BLADES;
    case MD_PART_WPN_CINDER_BOW:
        return MD_PART_WPN_RIFT_GLAIVE;
    case MD_PART_WPN_RIFT_GLAIVE:
        return MD_PART_WPN_CINDER_BOW;
    case MD_PART_WPN_PILE_DRIVER:
        return MD_PART_WPN_SCATTERGUN;
    case MD_PART_WPN_SCATTERGUN:
        return MD_PART_WPN_PILE_DRIVER;
    case MD_PART_WPN_AUTOCANNON:
        return MD_PART_WPN_ARC_EMITTER;
    case MD_PART_WPN_ARC_EMITTER:
        return MD_PART_WPN_AUTOCANNON;
    case MD_PART_WPN_MICRO_MISSILE:
        return MD_PART_WPN_MERCURY_SHIELD;
    default:
        return MD_PART_WPN_MERCURY_SHIELD;
    }
}

static int md_loadout_core_to_frame(MdCoreFrameClass frame)
{
    switch (frame) {
    case MD_PART_FRAME_LIGHT:
        return MD_LOADOUT_FRAME_LIGHT;
    case MD_PART_FRAME_HEAVY:
        return MD_LOADOUT_FRAME_HEAVY;
    default:
        return MD_LOADOUT_FRAME_MID;
    }
}

static void md_loadout_set_reason(char *reason, int reason_cap, const char *msg)
{
    if (reason == NULL || reason_cap <= 0 || msg == NULL) {
        return;
    }
    snprintf(reason, (size_t)reason_cap, "%s", msg);
}

static MdLoadoutStatus md_loadout_check_slot_part(MdPartSlot slot, MdPartId id, char *reason,
                                                  int reason_cap)
{
    const MdPartDef *def = md_part_def(id);
    if (def == NULL) {
        md_loadout_set_reason(reason, reason_cap, "unknown part id");
        return MD_LOADOUT_ERR_UNKNOWN_PART;
    }
    if (def->slot != slot) {
        md_loadout_set_reason(reason, reason_cap, "part id does not match slot");
        return MD_LOADOUT_ERR_WRONG_SLOT;
    }
    return MD_LOADOUT_OK;
}

static void md_apply_mods(MdDerivedStats *stats, const MdPartStatMods *mods)
{
    if (mods->ap_mul != 0.0f) {
        stats->ap *= mods->ap_mul;
    }
    if (mods->defense_mul != 0.0f) {
        stats->defense *= mods->defense_mul;
    }
    if (mods->stability_mul != 0.0f) {
        stats->stability *= mods->stability_mul;
    }
    if (mods->move_speed_mul != 0.0f) {
        stats->move_speed_mul *= mods->move_speed_mul;
    }
    if (mods->accel_mul != 0.0f) {
        stats->accel_mul *= mods->accel_mul;
    }
    if (mods->friction_mul != 0.0f) {
        stats->friction_mul *= mods->friction_mul;
    }
    if (mods->turn_mul != 0.0f) {
        stats->turn_mul *= mods->turn_mul;
    }
    if (mods->dash_speed_mul != 0.0f) {
        stats->dash_speed_mul *= mods->dash_speed_mul;
    }
    if (mods->dash_cd_mul != 0.0f) {
        stats->dash_cd_mul *= mods->dash_cd_mul;
    }
    if (mods->boost_thrust_mul != 0.0f) {
        stats->boost_thrust_mul *= mods->boost_thrust_mul;
    }
    if (mods->boost_cost_mul != 0.0f) {
        stats->boost_cost_mul *= mods->boost_cost_mul;
    }
    if (mods->boost_recovery_mul != 0.0f) {
        stats->boost_recovery_mul *= mods->boost_recovery_mul;
    }
    if (mods->weapon_handling_mul != 0.0f) {
        stats->weapon_handling_mul *= mods->weapon_handling_mul;
    }
    if (mods->block_factor_mul != 0.0f) {
        stats->block_factor_mul *= mods->block_factor_mul;
    }
    stats->load_limit += mods->load_limit_add;
    stats->en_capacity += mods->en_capacity_add;
    stats->en_output += mods->en_output_add;
    if (mods->en_recharge_mul != 0.0f) {
        stats->en_recharge *= mods->en_recharge_mul;
    }
}

const char *md_loadout_status_string(MdLoadoutStatus status)
{
    switch (status) {
    case MD_LOADOUT_OK:
        return "ok";
    case MD_LOADOUT_ERR_UNKNOWN_PART:
        return "UNKNOWN PART — check filing";
    case MD_LOADOUT_ERR_WRONG_SLOT:
        return "WRONG HARDPOINT SLOT";
    case MD_LOADOUT_ERR_OVERLOAD:
        return "MASS OVER LIMIT";
    case MD_LOADOUT_ERR_EN_DEFICIT:
        return "EN DEFICIT — trim load";
    case MD_LOADOUT_ERR_MOUNT_MISMATCH:
        return "MOUNT TAG MISMATCH";
    case MD_LOADOUT_ERR_INVALID_HARDPOINT:
        return "INVALID SPLIT LOAD";
    default:
        return "error";
    }
}

void md_loadout_default(MdMechLoadout *out)
{
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        out->slot[i] = md_part_default_for_slot((MdPartSlot)i);
    }
    out->active_hardpoint = MD_LOADOUT_HP_LEFT;
}

void md_loadout_default_starter(int primary_weapon, MdMechLoadout *out)
{
    md_loadout_default(out);
    if (primary_weapon < 0 || primary_weapon >= MD_PART_WEAPON_COUNT) {
        primary_weapon = MD_PART_WPN_EMBER_BLADES;
    }
    out->slot[MD_PART_SLOT_WEAPON_LEFT] =
        md_part_for_weapon(primary_weapon, MD_PART_SLOT_WEAPON_LEFT);
    out->slot[MD_PART_SLOT_WEAPON_RIGHT] = md_part_for_weapon(
        (int)md_loadout_split_pair(primary_weapon), MD_PART_SLOT_WEAPON_RIGHT);
    out->active_hardpoint = MD_LOADOUT_HP_LEFT;
}

void md_loadout_default_leg_build(MdLegType leg_type, MdMechLoadout *out)
{
    md_loadout_default(out);
    switch (leg_type) {
    case MD_LEG_REVERSE_JOINT:
        out->slot[MD_PART_SLOT_LEGS] = MD_PART_LEGS_REVERSE;
        out->slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_RESPONSE;
        out->slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_BLADES_L;
        out->slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_GLAIVE_R;
        break;
    case MD_LEG_QUADRUPED:
        out->slot[MD_PART_SLOT_LEGS] = MD_PART_LEGS_QUAD;
        out->slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_STANDARD;
        out->slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_BOW_L;
        out->slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_SCATTER_R;
        break;
    case MD_LEG_TANK:
        out->slot[MD_PART_SLOT_LEGS] = MD_PART_LEGS_TANK;
        out->slot[MD_PART_SLOT_CORE] = MD_PART_CORE_HEAVY;
        out->slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_HEAVY;
        out->slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_SHIELD_L;
        out->slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_BOW_R;
        break;
    default:
        out->slot[MD_PART_SLOT_LEGS] = MD_PART_LEGS_BIPED;
        out->slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_STANDARD;
        break;
    }
}

void md_loadout_clamp(MdMechLoadout *out)
{
    if (out == NULL) {
        return;
    }
    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        out->slot[i] = md_part_clamp_slot((MdPartSlot)i, out->slot[i]);
    }
    if (out->active_hardpoint < 0 || out->active_hardpoint >= MD_LOADOUT_HP_COUNT) {
        out->active_hardpoint = MD_LOADOUT_HP_LEFT;
    }
}

MdLoadoutStatus md_loadout_validate(const MdMechLoadout *loadout, char *reason, int reason_cap)
{
    if (loadout == NULL) {
        md_loadout_set_reason(reason, reason_cap, "null loadout");
        return MD_LOADOUT_ERR_UNKNOWN_PART;
    }
    if (loadout->active_hardpoint < 0 || loadout->active_hardpoint >= MD_LOADOUT_HP_COUNT) {
        md_loadout_set_reason(reason, reason_cap, "active hardpoint out of range");
        return MD_LOADOUT_ERR_INVALID_HARDPOINT;
    }

    MdDerivedStats scratch;
    MdLoadoutStatus st = md_loadout_derive_stats(loadout, &scratch);
    if (st != MD_LOADOUT_OK) {
        md_loadout_set_reason(reason, reason_cap, md_loadout_status_string(st));
        return st;
    }

    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        st = md_loadout_check_slot_part((MdPartSlot)i, loadout->slot[i], reason, reason_cap);
        if (st != MD_LOADOUT_OK) {
            return st;
        }
    }

    if (scratch.total_mass > scratch.load_limit + 0.001f) {
        md_loadout_set_reason(reason, reason_cap, "mass exceeds load limit");
        return MD_LOADOUT_ERR_OVERLOAD;
    }
    if (scratch.en_load > scratch.en_output + 0.001f) {
        md_loadout_set_reason(reason, reason_cap, "en load exceeds generator output");
        return MD_LOADOUT_ERR_EN_DEFICIT;
    }

    const MdPartDef *arms = md_part_def(loadout->slot[MD_PART_SLOT_ARMS]);
    const MdPartDef *left = md_part_def(loadout->slot[MD_PART_SLOT_WEAPON_LEFT]);
    const MdPartDef *right = md_part_def(loadout->slot[MD_PART_SLOT_WEAPON_RIGHT]);
    if (arms != NULL && left != NULL && (arms->mount_tags & left->mount_tags) != left->mount_tags) {
        md_loadout_set_reason(reason, reason_cap, "left weapon mount mismatch");
        return MD_LOADOUT_ERR_MOUNT_MISMATCH;
    }
    if (arms != NULL && right != NULL && (arms->mount_tags & right->mount_tags) != right->mount_tags) {
        md_loadout_set_reason(reason, reason_cap, "right weapon mount mismatch");
        return MD_LOADOUT_ERR_MOUNT_MISMATCH;
    }

    return MD_LOADOUT_OK;
}

MdLoadoutStatus md_loadout_derive_stats(const MdMechLoadout *loadout, MdDerivedStats *out)
{
    if (loadout == NULL || out == NULL) {
        return MD_LOADOUT_ERR_UNKNOWN_PART;
    }

    memset(out, 0, sizeof(*out));
    out->ap = MD_BASE_AP;
    out->defense = MD_BASE_DEFENSE;
    out->stability = MD_BASE_STABILITY;
    out->load_limit = MD_BASE_LOAD_LIMIT;
    out->en_capacity = MD_BASE_EN_CAPACITY;
    out->en_output = MD_BASE_EN_OUTPUT;
    out->en_recharge = MD_BASE_EN_RECHARGE;
    out->move_speed_mul = 1.0f;
    out->accel_mul = 1.0f;
    out->friction_mul = 1.0f;
    out->turn_mul = 1.0f;
    out->dash_speed_mul = 1.0f;
    out->dash_cd_mul = 1.0f;
    out->boost_thrust_mul = 1.0f;
    out->boost_cost_mul = 1.0f;
    out->boost_recovery_mul = 1.0f;
    out->weapon_handling_mul = 1.0f;
    out->block_factor_mul = 1.0f;
    out->frame_class = MD_PART_FRAME_MID;
    out->leg_type = MD_LEG_BIPED;

    for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
        const MdPartDef *def = md_part_def(loadout->slot[i]);
        if (def == NULL) {
            return MD_LOADOUT_ERR_UNKNOWN_PART;
        }
        if (def->slot != (MdPartSlot)i) {
            return MD_LOADOUT_ERR_WRONG_SLOT;
        }
        out->total_mass += def->mass;
        out->en_load += def->en_load;
        md_apply_mods(out, &def->mods);
    }

    const MdPartDef *core = md_part_def(loadout->slot[MD_PART_SLOT_CORE]);
    const MdPartDef *legs = md_part_def(loadout->slot[MD_PART_SLOT_LEGS]);
    if (core != NULL) {
        out->frame_class = md_part_core_frame_class(core->id);
    }
    if (legs != NULL) {
        out->leg_type = legs->leg_type;
    }

    return MD_LOADOUT_OK;
}

void md_loadout_from_legacy(int frame, int hp_l, int hp_r, int active_hp, int systems_mask,
                            MdMechLoadout *out)
{
    md_loadout_default(out);
    switch (frame) {
    case MD_LOADOUT_FRAME_LIGHT:
        out->slot[MD_PART_SLOT_CORE] = MD_PART_CORE_LIGHT;
        break;
    case MD_LOADOUT_FRAME_HEAVY:
        out->slot[MD_PART_SLOT_CORE] = MD_PART_CORE_HEAVY;
        break;
    default:
        out->slot[MD_PART_SLOT_CORE] = MD_PART_CORE_MID;
        break;
    }
    out->slot[MD_PART_SLOT_WEAPON_LEFT] = md_part_for_weapon(hp_l, MD_PART_SLOT_WEAPON_LEFT);
    out->slot[MD_PART_SLOT_WEAPON_RIGHT] = md_part_for_weapon(hp_r, MD_PART_SLOT_WEAPON_RIGHT);
    if (active_hp < 0 || active_hp >= MD_LOADOUT_HP_COUNT) {
        active_hp = MD_LOADOUT_HP_LEFT;
    }
    out->active_hardpoint = active_hp;

    out->slot[MD_PART_SLOT_GENERATOR] = MD_PART_GEN_STANDARD;
    out->slot[MD_PART_SLOT_FCS] = MD_PART_FCS_STANDARD;
    out->slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_NONE;

    if ((systems_mask & MD_LOADOUT_SYS_BOOST) != 0) {
        out->slot[MD_PART_SLOT_GENERATOR] = MD_PART_GEN_BOOST_COIL;
    }
    if ((systems_mask & MD_LOADOUT_SYS_HEAT_SINK) != 0) {
        out->slot[MD_PART_SLOT_FCS] = MD_PART_FCS_HEAT_SINK;
    }
    if ((systems_mask & MD_LOADOUT_SYS_REFORM) != 0) {
        out->slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_REFORM;
    }
    if ((systems_mask & MD_LOADOUT_SYS_RADAR) != 0) {
        out->slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_RADAR;
    }
}

void md_loadout_to_legacy(const MdMechLoadout *loadout, int *frame, int *hp_l, int *hp_r,
                          int *active_hp, int *systems_mask)
{
    if (loadout == NULL) {
        return;
    }
    const MdPartDef *core = md_part_def(loadout->slot[MD_PART_SLOT_CORE]);
    if (frame != NULL) {
        *frame = core != NULL ? md_loadout_core_to_frame(md_part_core_frame_class(core->id))
                              : MD_LOADOUT_FRAME_MID;
    }
    if (hp_l != NULL) {
        int link = md_part_weapon_link(loadout->slot[MD_PART_SLOT_WEAPON_LEFT]);
        *hp_l = link >= 0 && link < MD_PART_WEAPON_COUNT ? link : MD_PART_WPN_EMBER_BLADES;
    }
    if (hp_r != NULL) {
        int link = md_part_weapon_link(loadout->slot[MD_PART_SLOT_WEAPON_RIGHT]);
        *hp_r = link >= 0 && link < MD_PART_WEAPON_COUNT ? link : MD_PART_WPN_MERCURY_SHIELD;
    }
    if (active_hp != NULL) {
        *active_hp = loadout->active_hardpoint;
    }
    if (systems_mask != NULL) {
        int mask = MD_LOADOUT_SYS_NONE;
        if (loadout->slot[MD_PART_SLOT_GENERATOR] == MD_PART_GEN_BOOST_COIL) {
            mask |= MD_LOADOUT_SYS_BOOST;
        }
        if (loadout->slot[MD_PART_SLOT_FCS] == MD_PART_FCS_HEAT_SINK) {
            mask |= MD_LOADOUT_SYS_HEAT_SINK;
        }
        if (loadout->slot[MD_PART_SLOT_SUPPORT] == MD_PART_SUPPORT_REFORM) {
            mask |= MD_LOADOUT_SYS_REFORM;
        }
        if (loadout->slot[MD_PART_SLOT_SUPPORT] == MD_PART_SUPPORT_RADAR) {
            mask |= MD_LOADOUT_SYS_RADAR;
        }
        *systems_mask = mask;
    }
}
