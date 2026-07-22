#ifndef MIRROR_DUEL_WEAPONS_H
#define MIRROR_DUEL_WEAPONS_H

#include "core/types.h"

/* Behavior flags — combat reads these instead of weapon-id switches where possible. */
typedef uint32_t MdWeaponBehavior;

#define MD_WPN_BEH_HEAVY_CHARGE (1u << 0)       /* hold-to-charge heavy (bow pattern) */
#define MD_WPN_BEH_FINISHER_LUNGE (1u << 1)   /* rush during finisher startup */
#define MD_WPN_BEH_SHAFT_HITBOX (1u << 2)     /* polearm shaft sampling */
#define MD_WPN_BEH_GUARD_BREAK_HEAVY (1u << 3) /* heavy breaks block */
#define MD_WPN_BEH_PULL_FINISHER (1u << 4)    /* pull opponent on finisher */
#define MD_WPN_BEH_AOE_FORWARD (1u << 5)      /* AoE center ahead of user */
#define MD_WPN_BEH_HEAVY_SIDE_KB (1u << 6)    /* heavy knockback biased sideways */

/* Maps new weapons onto legacy 4-class obs one-hot (indices 0..3). */
typedef enum MdWeaponObsArchetype {
    MD_WPN_OBS_MELEE_PRESSURE = 0, /* blades / pile driver */
    MD_WPN_OBS_POLEARM = 1,        /* glaive / arc sweep */
    MD_WPN_OBS_RANGED = 2,         /* bow / ballistic family */
    MD_WPN_OBS_SHIELD = 3          /* shield / defensive bash */
} MdWeaponObsArchetype;

typedef struct MdWeaponDef {
    MdWeaponId id;
    const char *name;
    const char *tagline;
    const char *controls_hint;
    float move_speed_mul;
    float dash_speed_mul;
    float block_strength;
    float meter_on_hit;
    float meter_on_block;
    float mass;          /* part mass reference for loadout parts */
    float en_load;
    MdWeaponBehavior behavior;
    MdWeaponObsArchetype obs_archetype;
} MdWeaponDef;

const MdWeaponDef *md_weapon_def(MdWeaponId id);
const char *md_weapon_name(MdWeaponId id);
bool md_weapon_id_valid(MdWeaponId id);
MdWeaponId md_weapon_clamp(MdWeaponId id);
int md_weapon_catalog_count(void);

/* Obs dimensionality stays at 4 weapon classes — new ids map explicitly. */
MdWeaponObsArchetype md_weapon_obs_archetype(MdWeaponId id);
int md_weapon_obs_one_hot_index(MdWeaponId id);

/* Apply def multipliers / clear attack to a fighter. */
void md_weapon_apply_to_fighter(MdFighter *f, MdWeaponId id);

/* Fill attack state from weapon + kind. Returns false if invalid. */
bool md_weapon_build_attack(MdWeaponId weapon, MdAttackKind kind, MdAttackState *out);

#endif /* MIRROR_DUEL_WEAPONS_H */
