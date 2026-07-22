#ifndef MIRROR_DUEL_PARTS_H
#define MIRROR_DUEL_PARTS_H

#include <stdbool.h>
#include <stdint.h>

/* Stable part IDs — explicit values; catalog order is not the contract. */
typedef uint32_t MdPartId;

#define MD_PART_INVALID 0u

#define MD_PART_WEAPON_COUNT 9

/* Mirror MdWeaponId values from core/types.h without including it. */
#define MD_PART_WPN_EMBER_BLADES 0
#define MD_PART_WPN_RIFT_GLAIVE 1
#define MD_PART_WPN_CINDER_BOW 2
#define MD_PART_WPN_MERCURY_SHIELD 3
#define MD_PART_WPN_PILE_DRIVER 4
#define MD_PART_WPN_AUTOCANNON 5
#define MD_PART_WPN_SCATTERGUN 6
#define MD_PART_WPN_MICRO_MISSILE 7
#define MD_PART_WPN_ARC_EMITTER 8

/* Head */
#define MD_PART_HEAD_SCANNER 100u

/* Core chassis */
#define MD_PART_CORE_LIGHT 200u
#define MD_PART_CORE_MID 201u
#define MD_PART_CORE_HEAVY 202u

/* Arm chassis (handling / mount rails) */
#define MD_PART_ARMS_STANDARD 300u
#define MD_PART_ARMS_STABILIZER 301u
#define MD_PART_ARMS_RESPONSE 302u
#define MD_PART_ARMS_HEAVY 303u

/* Leg architectures */
#define MD_PART_LEGS_BIPED 400u
#define MD_PART_LEGS_REVERSE 401u
#define MD_PART_LEGS_QUAD 402u
#define MD_PART_LEGS_TANK 403u

/* Generator */
#define MD_PART_GEN_STANDARD 500u
#define MD_PART_GEN_BOOST_COIL 501u

/* Booster */
#define MD_PART_BOOST_STANDARD 600u
#define MD_PART_BOOST_SURGE 601u

/* FCS */
#define MD_PART_FCS_STANDARD 700u
#define MD_PART_FCS_HEAT_SINK 701u

/* Left hardpoint weapons */
#define MD_PART_WPN_BLADES_L 800u
#define MD_PART_WPN_GLAIVE_L 801u
#define MD_PART_WPN_BOW_L 802u
#define MD_PART_WPN_SHIELD_L 803u
#define MD_PART_WPN_PILE_L 804u
#define MD_PART_WPN_CANNON_L 805u
#define MD_PART_WPN_SCATTER_L 806u
#define MD_PART_WPN_MISSILE_L 807u
#define MD_PART_WPN_ARC_L 808u

/* Right hardpoint weapons */
#define MD_PART_WPN_BLADES_R 810u
#define MD_PART_WPN_GLAIVE_R 811u
#define MD_PART_WPN_BOW_R 812u
#define MD_PART_WPN_SHIELD_R 813u
#define MD_PART_WPN_PILE_R 814u
#define MD_PART_WPN_CANNON_R 815u
#define MD_PART_WPN_SCATTER_R 816u
#define MD_PART_WPN_MISSILE_R 817u
#define MD_PART_WPN_ARC_R 818u

/* Support unit */
#define MD_PART_SUPPORT_NONE 900u
#define MD_PART_SUPPORT_RADAR 901u
#define MD_PART_SUPPORT_REFORM 902u
#define MD_PART_SUPPORT_COOLING 903u
#define MD_PART_SUPPORT_AMMO 904u
#define MD_PART_SUPPORT_REACTIVE 905u

typedef enum MdPartSlot {
    MD_PART_SLOT_HEAD = 0,
    MD_PART_SLOT_CORE,
    MD_PART_SLOT_ARMS,
    MD_PART_SLOT_LEGS,
    MD_PART_SLOT_GENERATOR,
    MD_PART_SLOT_BOOSTER,
    MD_PART_SLOT_FCS,
    MD_PART_SLOT_WEAPON_LEFT,
    MD_PART_SLOT_WEAPON_RIGHT,
    MD_PART_SLOT_SUPPORT,
    MD_PART_SLOT_COUNT
} MdPartSlot;

typedef enum MdCoreFrameClass {
    MD_PART_FRAME_LIGHT = 0,
    MD_PART_FRAME_MID = 1,
    MD_PART_FRAME_HEAVY = 2
} MdCoreFrameClass;

typedef enum MdLegType {
    MD_LEG_BIPED = 0,
    MD_LEG_REVERSE_JOINT,
    MD_LEG_QUADRUPED,
    MD_LEG_TANK,
    MD_LEG_TYPE_COUNT
} MdLegType;

/* Mount / compatibility tags — bitflags for arms and weapons. */
typedef uint32_t MdMountTag;

#define MD_MOUNT_NONE 0u
#define MD_MOUNT_MELEE (1u << 0)
#define MD_MOUNT_BALLISTIC (1u << 1)
#define MD_MOUNT_ENERGY (1u << 2)
#define MD_MOUNT_SHIELD (1u << 3)
#define MD_MOUNT_HEAVY (1u << 4)
#define MD_MOUNT_EXPLOSIVE (1u << 5)

typedef struct MdPartStatMods {
    float ap_mul;
    float defense_mul;
    float stability_mul;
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
    float load_limit_add;
    float en_capacity_add;
    float en_output_add;
    float en_recharge_mul;
} MdPartStatMods;

typedef struct MdPartDef {
    MdPartId id;
    MdPartSlot slot;
    const char *name;
    const char *description;
    float mass;
    float en_load;
    MdPartStatMods mods;
    MdMountTag mount_tags;    /* weapon: required mount; arms: provided mounts */
    MdMountTag compatibility; /* reserved for cross-slot rules */
    MdLegType leg_type;       /* meaningful for legs; MD_LEG_BIPED otherwise */
    const char *visual_profile;
    int weapon_link; /* MdWeaponId when slot is a weapon part; else -1 */
} MdPartDef;

const MdPartDef *md_part_def(MdPartId id);
const char *md_part_slot_name(MdPartSlot slot);
MdPartId md_part_default_for_slot(MdPartSlot slot);
MdPartId md_part_for_weapon(int weapon_id, MdPartSlot weapon_slot);
int md_part_weapon_link(MdPartId id);
MdPartId md_part_clamp_slot(MdPartSlot slot, MdPartId id);
MdLegType md_part_leg_type(MdPartId legs_id);
MdCoreFrameClass md_part_core_frame_class(MdPartId core_id);
bool md_part_id_valid(MdPartId id);
int md_part_catalog_count(void);
MdPartId md_part_catalog_id(int index);

#endif /* MIRROR_DUEL_PARTS_H */
