#ifndef MIRROR_DUEL_LOADOUT_H
#define MIRROR_DUEL_LOADOUT_H

#include "parts/parts.h"

#include <stdbool.h>

/* Legacy frame / hardpoint / systems values mirrored from core/types.h for headless use. */
#define MD_LOADOUT_FRAME_LIGHT 0
#define MD_LOADOUT_FRAME_MID 1
#define MD_LOADOUT_FRAME_HEAVY 2
#define MD_LOADOUT_HP_LEFT 0
#define MD_LOADOUT_HP_RIGHT 1
#define MD_LOADOUT_HP_COUNT 2
#define MD_LOADOUT_SYS_NONE 0
#define MD_LOADOUT_SYS_BOOST (1 << 0)
#define MD_LOADOUT_SYS_HEAT_SINK (1 << 1)
#define MD_LOADOUT_SYS_REFORM (1 << 2)
#define MD_LOADOUT_SYS_RADAR (1 << 3)

typedef struct MdMechLoadout {
    MdPartId slot[MD_PART_SLOT_COUNT];
    int active_hardpoint; /* 0 = left, 1 = right */
} MdMechLoadout;

typedef struct MdDerivedStats {
    float ap;
    float defense;
    float stability;
    float total_mass;
    float load_limit;
    float en_capacity;
    float en_output;
    float en_recharge;
    float en_load;
    float move_speed_mul;
    float accel_mul;
    float friction_mul;
    float turn_mul;
    float dash_speed_mul;
    float dash_cd_mul;
    float boost_thrust_mul;
    float boost_cost_mul;
    float boost_recovery_mul;
    float weapon_handling_mul;
    float block_factor_mul;
    MdCoreFrameClass frame_class;
    MdLegType leg_type;
} MdDerivedStats;

typedef enum MdLoadoutStatus {
    MD_LOADOUT_OK = 0,
    MD_LOADOUT_ERR_UNKNOWN_PART,
    MD_LOADOUT_ERR_WRONG_SLOT,
    MD_LOADOUT_ERR_OVERLOAD,
    MD_LOADOUT_ERR_EN_DEFICIT,
    MD_LOADOUT_ERR_MOUNT_MISMATCH,
    MD_LOADOUT_ERR_INVALID_HARDPOINT
} MdLoadoutStatus;

const char *md_loadout_status_string(MdLoadoutStatus status);

void md_loadout_default(MdMechLoadout *out);
void md_loadout_default_starter(int primary_weapon, MdMechLoadout *out);
void md_loadout_default_leg_build(MdLegType leg_type, MdMechLoadout *out);

MdLoadoutStatus md_loadout_validate(const MdMechLoadout *loadout, char *reason, int reason_cap);
MdLoadoutStatus md_loadout_derive_stats(const MdMechLoadout *loadout, MdDerivedStats *out);

void md_loadout_clamp(MdMechLoadout *out);

void md_loadout_from_legacy(int frame, int hp_l, int hp_r, int active_hp, int systems_mask,
                            MdMechLoadout *out);
void md_loadout_to_legacy(const MdMechLoadout *loadout, int *frame, int *hp_l, int *hp_r,
                          int *active_hp, int *systems_mask);

#endif /* MIRROR_DUEL_LOADOUT_H */
