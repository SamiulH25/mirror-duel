#ifndef MIRROR_DUEL_WEAPONS_H
#define MIRROR_DUEL_WEAPONS_H

#include "core/types.h"

typedef struct MdWeaponDef {
    MdWeaponId id;
    const char *name;
    const char *tagline;
    const char *controls_hint; /* short player-facing line */
    float move_speed_mul;
    float dash_speed_mul;
    float block_strength; /* 1 default; shield > 1 */
    float meter_on_hit;
    float meter_on_block; /* shield gains more */
} MdWeaponDef;

const MdWeaponDef *md_weapon_def(MdWeaponId id);
const char *md_weapon_name(MdWeaponId id);

/* Apply def multipliers / clear attack to a fighter. */
void md_weapon_apply_to_fighter(MdFighter *f, MdWeaponId id);

/* Fill attack state from weapon + kind. Returns false if invalid. */
bool md_weapon_build_attack(MdWeaponId weapon, MdAttackKind kind, MdAttackState *out);

#endif /* MIRROR_DUEL_WEAPONS_H */
