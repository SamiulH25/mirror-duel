#include "weapons/weapons.h"

#include "fight/fight_loadout.h"

#include <stddef.h>
#include <string.h>

typedef struct MdAttackTiming {
    float startup;
    float active;
    float recovery;
} MdAttackTiming;

typedef struct MdAttackDef {
    MdAttackTiming timing;
    float damage;
    float reach;
    float arc_half_rad;
    float hitbox_radius;
    float knockback;
    float hit_stun;
    float hitstop;
    float shake;
    bool is_projectile;
    bool is_aoe;
    float aoe_radius;
} MdAttackDef;

/* Balance bands (comments only):
 * - Light DPS band: 6–10 damage, 0.22–0.42s total cycle before handling.
 * - Heavy band: 14–22 damage, longer startup; must not exceed finisher threat.
 * - Finisher band: 20–30 damage; gated by meter — avoid one-shot from neutral.
 * - Ranged lights: lower damage, higher reach; explosives trade burst for recovery. */

static const MdWeaponDef MD_WEAPON_DEFS[MD_WEAPON_COUNT] = {
    {
        .id = MD_WEAPON_EMBER_BLADES,
        .name = "Ember Blades",
        .tagline = "Close pressure, fast exchanges",
        .controls_hint = "J/K slash · Space spiral rush",
        .move_speed_mul = 1.05f,
        .dash_speed_mul = 1.10f,
        .block_strength = 1.0f,
        .meter_on_hit = 18.0f,
        .meter_on_block = 5.0f,
        .mass = 10.0f,
        .en_load = 2.0f,
        .behavior = MD_WPN_BEH_FINISHER_LUNGE,
        .obs_archetype = MD_WPN_OBS_MELEE_PRESSURE,
    },
    {
        .id = MD_WEAPON_RIFT_GLAIVE,
        .name = "Rift Glaive",
        .tagline = "Poke, sweep, pull them in",
        .controls_hint = "J thrust · K sweep · Space vault pull",
        .move_speed_mul = 0.98f,
        .dash_speed_mul = 0.95f,
        .block_strength = 1.0f,
        .meter_on_hit = 16.0f,
        .meter_on_block = 5.0f,
        .mass = 14.0f,
        .en_load = 3.0f,
        .behavior = MD_WPN_BEH_SHAFT_HITBOX | MD_WPN_BEH_PULL_FINISHER | MD_WPN_BEH_HEAVY_SIDE_KB,
        .obs_archetype = MD_WPN_OBS_POLEARM,
    },
    {
        .id = MD_WEAPON_CINDER_BOW,
        .name = "Cinder Bow",
        .tagline = "Keepaway bolts and rain",
        .controls_hint = "J shot · hold K charge · Space rain",
        .move_speed_mul = 1.0f,
        .dash_speed_mul = 1.05f,
        .block_strength = 1.0f,
        .meter_on_hit = 14.0f,
        .meter_on_block = 4.0f,
        .mass = 11.0f,
        .en_load = 4.0f,
        .behavior = MD_WPN_BEH_HEAVY_CHARGE | MD_WPN_BEH_AOE_FORWARD,
        .obs_archetype = MD_WPN_OBS_RANGED,
    },
    {
        .id = MD_WEAPON_MERCURY_SHIELD,
        .name = "Mercury Shield",
        .tagline = "Bash, break, blast",
        .controls_hint = "J bash · K guard-break · Space blast",
        .move_speed_mul = 0.98f,
        .dash_speed_mul = 1.0f,
        .block_strength = 1.75f,
        .meter_on_hit = 14.0f,
        .meter_on_block = 22.0f,
        .mass = 16.0f,
        .en_load = 3.0f,
        .behavior = MD_WPN_BEH_GUARD_BREAK_HEAVY,
        .obs_archetype = MD_WPN_OBS_SHIELD,
    },
    {
        .id = MD_WEAPON_PILE_DRIVER,
        .name = "Pile Driver",
        .tagline = "Industrial melee — committed punches",
        .controls_hint = "J jab · K slam · Space quake",
        .move_speed_mul = 0.94f,
        .dash_speed_mul = 0.92f,
        .block_strength = 1.05f,
        .meter_on_hit = 17.0f,
        .meter_on_block = 6.0f,
        .mass = 18.0f,
        .en_load = 3.0f,
        .behavior = 0,
        .obs_archetype = MD_WPN_OBS_MELEE_PRESSURE,
    },
    {
        .id = MD_WEAPON_AUTOCANNON,
        .name = "Autocannon",
        .tagline = "Sustained ballistic pressure",
        .controls_hint = "J burst · hold K charge · Space barrage",
        .move_speed_mul = 0.96f,
        .dash_speed_mul = 0.98f,
        .block_strength = 1.0f,
        .meter_on_hit = 12.0f,
        .meter_on_block = 4.0f,
        .mass = 15.0f,
        .en_load = 6.0f,
        .behavior = MD_WPN_BEH_HEAVY_CHARGE | MD_WPN_BEH_AOE_FORWARD,
        .obs_archetype = MD_WPN_OBS_RANGED,
    },
    {
        .id = MD_WEAPON_SCATTERGUN,
        .name = "Scattergun",
        .tagline = "Close spread — space denial",
        .controls_hint = "J buckshot · K wide blast · Space shrapnel",
        .move_speed_mul = 1.02f,
        .dash_speed_mul = 1.0f,
        .block_strength = 0.95f,
        .meter_on_hit = 15.0f,
        .meter_on_block = 4.0f,
        .mass = 13.0f,
        .en_load = 4.0f,
        .behavior = MD_WPN_BEH_AOE_FORWARD,
        .obs_archetype = MD_WPN_OBS_RANGED,
    },
    {
        .id = MD_WEAPON_MICRO_MISSILE,
        .name = "Micro-Missile Rack",
        .tagline = "Explosive salvos — burst then breathe",
        .controls_hint = "J missile · K heavy warhead · Space salvo",
        .move_speed_mul = 0.92f,
        .dash_speed_mul = 0.90f,
        .block_strength = 1.0f,
        .meter_on_hit = 13.0f,
        .meter_on_block = 4.0f,
        .mass = 17.0f,
        .en_load = 7.0f,
        .behavior = MD_WPN_BEH_AOE_FORWARD,
        .obs_archetype = MD_WPN_OBS_RANGED,
    },
    {
        .id = MD_WEAPON_ARC_EMITTER,
        .name = "Arc Emitter",
        .tagline = "Energy arcs — control at mid range",
        .controls_hint = "J arc bolt · K sweep arc · Space discharge",
        .move_speed_mul = 0.97f,
        .dash_speed_mul = 0.96f,
        .block_strength = 1.0f,
        .meter_on_hit = 15.0f,
        .meter_on_block = 5.0f,
        .mass = 12.0f,
        .en_load = 5.0f,
        .behavior = MD_WPN_BEH_SHAFT_HITBOX | MD_WPN_BEH_AOE_FORWARD,
        .obs_archetype = MD_WPN_OBS_POLEARM,
    },
};

static const MdAttackDef MD_ATK_BLADES_LIGHT = {
    .timing = {0.08f, 0.06f, 0.14f},
    .damage = 8.0f,
    .reach = 1.8f,
    .arc_half_rad = 0.70f,
    .hitbox_radius = 0.55f,
    .knockback = 4.5f,
    .hit_stun = 0.15f,
    .hitstop = 0.07f,
    .shake = 0.15f,
};
static const MdAttackDef MD_ATK_BLADES_HEAVY = {
    .timing = {0.18f, 0.10f, 0.34f},
    .damage = 16.0f,
    .reach = 2.3f,
    .arc_half_rad = 0.95f,
    .hitbox_radius = 0.70f,
    .knockback = 7.5f,
    .hit_stun = 0.35f,
    .hitstop = 0.12f,
    .shake = 0.35f,
};
static const MdAttackDef MD_ATK_BLADES_FINISHER = {
    .timing = {0.10f, 0.14f, 0.30f},
    .damage = 28.0f,
    .reach = 2.5f,
    .arc_half_rad = 0.85f,
    .hitbox_radius = 0.80f,
    .knockback = 12.0f,
    .hit_stun = 0.45f,
    .hitstop = 0.16f,
    .shake = 0.55f,
};

static const MdAttackDef MD_ATK_GLAIVE_LIGHT = {
    .timing = {0.10f, 0.08f, 0.15f},
    .damage = 9.0f,
    .reach = 3.4f,
    .arc_half_rad = 0.28f,
    .hitbox_radius = 0.58f,
    .knockback = 5.0f,
    .hit_stun = 0.18f,
    .hitstop = 0.08f,
    .shake = 0.18f,
};
static const MdAttackDef MD_ATK_GLAIVE_HEAVY = {
    .timing = {0.20f, 0.12f, 0.34f},
    .damage = 16.0f,
    .reach = 2.8f,
    .arc_half_rad = 1.45f,
    .hitbox_radius = 0.75f,
    .knockback = 9.0f,
    .hit_stun = 0.38f,
    .hitstop = 0.13f,
    .shake = 0.40f,
};
static const MdAttackDef MD_ATK_GLAIVE_FINISHER = {
    .timing = {0.14f, 0.12f, 0.32f},
    .damage = 22.0f,
    .reach = 3.0f,
    .arc_half_rad = 0.55f,
    .hitbox_radius = 0.70f,
    .knockback = 2.0f,
    .hit_stun = 0.40f,
    .hitstop = 0.14f,
    .shake = 0.48f,
};

static const MdAttackDef MD_ATK_BOW_LIGHT = {
    .timing = {0.05f, 0.03f, 0.28f},
    .damage = 6.0f,
    .reach = 1.0f,
    .arc_half_rad = 0.2f,
    .hitbox_radius = 0.25f,
    .knockback = 3.5f,
    .hit_stun = 0.12f,
    .hitstop = 0.05f,
    .shake = 0.10f,
    .is_projectile = true,
};
static const MdAttackDef MD_ATK_BOW_HEAVY = {
    .timing = {0.0f, 0.04f, 0.30f},
    .damage = 7.0f,
    .reach = 1.0f,
    .arc_half_rad = 0.2f,
    .hitbox_radius = 0.30f,
    .knockback = 6.5f,
    .hit_stun = 0.28f,
    .hitstop = 0.10f,
    .shake = 0.28f,
    .is_projectile = true,
};
static const MdAttackDef MD_ATK_BOW_FINISHER = {
    .timing = {0.22f, 0.16f, 0.36f},
    .damage = 20.0f,
    .reach = 4.0f,
    .arc_half_rad = 0.0f,
    .hitbox_radius = 0.5f,
    .knockback = 5.0f,
    .hit_stun = 0.35f,
    .hitstop = 0.14f,
    .shake = 0.50f,
    .is_aoe = true,
    .aoe_radius = 3.5f,
};

static const MdAttackDef MD_ATK_SHIELD_LIGHT = {
    .timing = {0.08f, 0.08f, 0.14f},
    .damage = 8.0f,
    .reach = 1.75f,
    .arc_half_rad = 0.85f,
    .hitbox_radius = 0.68f,
    .knockback = 6.0f,
    .hit_stun = 0.18f,
    .hitstop = 0.08f,
    .shake = 0.20f,
};
static const MdAttackDef MD_ATK_SHIELD_HEAVY = {
    .timing = {0.15f, 0.10f, 0.32f},
    .damage = 20.0f,
    .reach = 2.15f,
    .arc_half_rad = 0.50f,
    .hitbox_radius = 0.62f,
    .knockback = 8.5f,
    .hit_stun = 0.42f,
    .hitstop = 0.14f,
    .shake = 0.42f,
};
static const MdAttackDef MD_ATK_SHIELD_FINISHER = {
    .timing = {0.20f, 0.14f, 0.36f},
    .damage = 20.0f,
    .reach = 0.0f,
    .arc_half_rad = 0.0f,
    .hitbox_radius = 0.5f,
    .knockback = 10.0f,
    .hit_stun = 0.42f,
    .hitstop = 0.18f,
    .shake = 0.70f,
    .is_aoe = true,
    .aoe_radius = 2.5f,
};

static const MdAttackDef MD_ATK_PILE_LIGHT = {
    .timing = {0.10f, 0.06f, 0.16f},
    .damage = 9.0f,
    .reach = 1.65f,
    .arc_half_rad = 0.45f,
    .hitbox_radius = 0.60f,
    .knockback = 5.5f,
    .hit_stun = 0.16f,
    .hitstop = 0.08f,
    .shake = 0.18f,
};
static const MdAttackDef MD_ATK_PILE_HEAVY = {
    .timing = {0.24f, 0.10f, 0.38f},
    .damage = 19.0f,
    .reach = 2.0f,
    .arc_half_rad = 0.55f,
    .hitbox_radius = 0.72f,
    .knockback = 9.5f,
    .hit_stun = 0.40f,
    .hitstop = 0.14f,
    .shake = 0.42f,
};
static const MdAttackDef MD_ATK_PILE_FINISHER = {
    .timing = {0.18f, 0.12f, 0.40f},
    .damage = 26.0f,
    .reach = 0.0f,
    .arc_half_rad = 0.0f,
    .hitbox_radius = 0.55f,
    .knockback = 11.0f,
    .hit_stun = 0.44f,
    .hitstop = 0.16f,
    .shake = 0.62f,
    .is_aoe = true,
    .aoe_radius = 2.2f,
};

static const MdAttackDef MD_ATK_CANNON_LIGHT = {
    .timing = {0.06f, 0.04f, 0.22f},
    .damage = 5.5f,
    .reach = 1.0f,
    .arc_half_rad = 0.15f,
    .hitbox_radius = 0.22f,
    .knockback = 3.0f,
    .hit_stun = 0.10f,
    .hitstop = 0.04f,
    .shake = 0.08f,
    .is_projectile = true,
};
static const MdAttackDef MD_ATK_CANNON_HEAVY = {
    .timing = {0.0f, 0.05f, 0.32f},
    .damage = 6.5f,
    .reach = 1.0f,
    .arc_half_rad = 0.15f,
    .hitbox_radius = 0.28f,
    .knockback = 5.5f,
    .hit_stun = 0.22f,
    .hitstop = 0.08f,
    .shake = 0.22f,
    .is_projectile = true,
};
static const MdAttackDef MD_ATK_CANNON_FINISHER = {
    .timing = {0.20f, 0.14f, 0.38f},
    .damage = 18.0f,
    .reach = 3.5f,
    .arc_half_rad = 0.0f,
    .hitbox_radius = 0.45f,
    .knockback = 4.5f,
    .hit_stun = 0.32f,
    .hitstop = 0.12f,
    .shake = 0.45f,
    .is_aoe = true,
    .aoe_radius = 3.0f,
};

static const MdAttackDef MD_ATK_SCATTER_LIGHT = {
    .timing = {0.09f, 0.06f, 0.24f},
    .damage = 7.0f,
    .reach = 2.0f,
    .arc_half_rad = 1.10f,
    .hitbox_radius = 0.65f,
    .knockback = 4.0f,
    .hit_stun = 0.14f,
    .hitstop = 0.06f,
    .shake = 0.14f,
};
static const MdAttackDef MD_ATK_SCATTER_HEAVY = {
    .timing = {0.16f, 0.10f, 0.34f},
    .damage = 14.0f,
    .reach = 2.4f,
    .arc_half_rad = 1.35f,
    .hitbox_radius = 0.78f,
    .knockback = 7.0f,
    .hit_stun = 0.30f,
    .hitstop = 0.11f,
    .shake = 0.32f,
};
static const MdAttackDef MD_ATK_SCATTER_FINISHER = {
    .timing = {0.18f, 0.12f, 0.36f},
    .damage = 22.0f,
    .reach = 2.8f,
    .arc_half_rad = 0.0f,
    .hitbox_radius = 0.50f,
    .knockback = 6.0f,
    .hit_stun = 0.36f,
    .hitstop = 0.14f,
    .shake = 0.50f,
    .is_aoe = true,
    .aoe_radius = 2.8f,
};

static const MdAttackDef MD_ATK_MISSILE_LIGHT = {
    .timing = {0.12f, 0.05f, 0.30f},
    .damage = 8.0f,
    .reach = 1.0f,
    .arc_half_rad = 0.2f,
    .hitbox_radius = 0.32f,
    .knockback = 4.5f,
    .hit_stun = 0.14f,
    .hitstop = 0.06f,
    .shake = 0.12f,
    .is_projectile = true,
};
static const MdAttackDef MD_ATK_MISSILE_HEAVY = {
    .timing = {0.22f, 0.08f, 0.38f},
    .damage = 15.0f,
    .reach = 1.0f,
    .arc_half_rad = 0.2f,
    .hitbox_radius = 0.40f,
    .knockback = 7.5f,
    .hit_stun = 0.28f,
    .hitstop = 0.10f,
    .shake = 0.28f,
    .is_projectile = true,
};
static const MdAttackDef MD_ATK_MISSILE_FINISHER = {
    .timing = {0.24f, 0.16f, 0.42f},
    .damage = 24.0f,
    .reach = 3.8f,
    .arc_half_rad = 0.0f,
    .hitbox_radius = 0.55f,
    .knockback = 8.0f,
    .hit_stun = 0.38f,
    .hitstop = 0.16f,
    .shake = 0.58f,
    .is_aoe = true,
    .aoe_radius = 3.2f,
};

static const MdAttackDef MD_ATK_ARC_LIGHT = {
    .timing = {0.08f, 0.06f, 0.20f},
    .damage = 7.0f,
    .reach = 1.0f,
    .arc_half_rad = 0.2f,
    .hitbox_radius = 0.28f,
    .knockback = 3.5f,
    .hit_stun = 0.12f,
    .hitstop = 0.05f,
    .shake = 0.10f,
    .is_projectile = true,
};
static const MdAttackDef MD_ATK_ARC_HEAVY = {
    .timing = {0.18f, 0.10f, 0.32f},
    .damage = 15.0f,
    .reach = 2.6f,
    .arc_half_rad = 1.20f,
    .hitbox_radius = 0.70f,
    .knockback = 7.0f,
    .hit_stun = 0.32f,
    .hitstop = 0.11f,
    .shake = 0.34f,
};
static const MdAttackDef MD_ATK_ARC_FINISHER = {
    .timing = {0.20f, 0.14f, 0.38f},
    .damage = 21.0f,
    .reach = 0.0f,
    .arc_half_rad = 0.0f,
    .hitbox_radius = 0.50f,
    .knockback = 9.0f,
    .hit_stun = 0.40f,
    .hitstop = 0.15f,
    .shake = 0.55f,
    .is_aoe = true,
    .aoe_radius = 2.6f,
};

static const MdAttackDef *md_weapon_attack_table(MdWeaponId weapon, MdAttackKind kind)
{
    switch (weapon) {
    case MD_WEAPON_EMBER_BLADES:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_BLADES_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_BLADES_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_BLADES_FINISHER;
        }
        break;
    case MD_WEAPON_RIFT_GLAIVE:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_GLAIVE_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_GLAIVE_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_GLAIVE_FINISHER;
        }
        break;
    case MD_WEAPON_CINDER_BOW:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_BOW_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_BOW_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_BOW_FINISHER;
        }
        break;
    case MD_WEAPON_MERCURY_SHIELD:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_SHIELD_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_SHIELD_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_SHIELD_FINISHER;
        }
        break;
    case MD_WEAPON_PILE_DRIVER:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_PILE_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_PILE_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_PILE_FINISHER;
        }
        break;
    case MD_WEAPON_AUTOCANNON:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_CANNON_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_CANNON_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_CANNON_FINISHER;
        }
        break;
    case MD_WEAPON_SCATTERGUN:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_SCATTER_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_SCATTER_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_SCATTER_FINISHER;
        }
        break;
    case MD_WEAPON_MICRO_MISSILE:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_MISSILE_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_MISSILE_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_MISSILE_FINISHER;
        }
        break;
    case MD_WEAPON_ARC_EMITTER:
        if (kind == MD_ATK_LIGHT) {
            return &MD_ATK_ARC_LIGHT;
        }
        if (kind == MD_ATK_HEAVY) {
            return &MD_ATK_ARC_HEAVY;
        }
        if (kind == MD_ATK_FINISHER) {
            return &MD_ATK_ARC_FINISHER;
        }
        break;
    default:
        break;
    }
    return NULL;
}

float md_weapon_phase_duration(MdWeaponId weapon, MdAttackKind kind, MdAttackPhase phase);

float md_weapon_phase_duration(MdWeaponId weapon, MdAttackKind kind, MdAttackPhase phase)
{
    const MdAttackDef *def = md_weapon_attack_table(weapon, kind);
    if (def == NULL) {
        return 0.0f;
    }
    switch (phase) {
    case MD_PHASE_STARTUP:
        return def->timing.startup;
    case MD_PHASE_ACTIVE:
        return def->timing.active;
    case MD_PHASE_RECOVERY:
        return def->timing.recovery;
    case MD_PHASE_CHARGE:
        return 0.85f;
    default:
        return 0.0f;
    }
}

const MdWeaponDef *md_weapon_def(MdWeaponId id)
{
    int idx = (int)id;
    if (idx < 0 || idx >= MD_WEAPON_COUNT) {
        idx = 0;
    }
    return &MD_WEAPON_DEFS[idx];
}

const char *md_weapon_name(MdWeaponId id)
{
    return md_weapon_def(id)->name;
}

bool md_weapon_id_valid(MdWeaponId id)
{
    return (int)id >= 0 && (int)id < MD_WEAPON_COUNT;
}

MdWeaponId md_weapon_clamp(MdWeaponId id)
{
    if (!md_weapon_id_valid(id)) {
        return MD_WEAPON_EMBER_BLADES;
    }
    return id;
}

int md_weapon_catalog_count(void)
{
    return MD_WEAPON_COUNT;
}

MdWeaponObsArchetype md_weapon_obs_archetype(MdWeaponId id)
{
    return md_weapon_def(id)->obs_archetype;
}

int md_weapon_obs_one_hot_index(MdWeaponId id)
{
    MdWeaponObsArchetype arch = md_weapon_obs_archetype(id);
    if (arch < MD_WPN_OBS_MELEE_PRESSURE || arch > MD_WPN_OBS_SHIELD) {
        return 0;
    }
    return (int)arch;
}

void md_weapon_apply_to_fighter(MdFighter *f, MdWeaponId id)
{
    if (f == NULL) {
        return;
    }
    id = md_weapon_clamp(id);
    if (f->loadout_applied) {
        md_fight_sync_weapon(f, id);
        return;
    }
    const MdWeaponDef *def = md_weapon_def(id);
    f->weapon = def->id;
    f->move_speed_mul = def->move_speed_mul;
    f->dash_speed_mul = def->dash_speed_mul;
    f->block_strength = def->block_strength;
    memset(&f->attack, 0, sizeof(f->attack));
}

bool md_weapon_build_attack(MdWeaponId weapon, MdAttackKind kind, MdAttackState *out)
{
    if (out == NULL || kind == MD_ATK_NONE) {
        return false;
    }
    weapon = md_weapon_clamp(weapon);
    const MdAttackDef *def = md_weapon_attack_table(weapon, kind);
    if (def == NULL) {
        return false;
    }

    memset(out, 0, sizeof(*out));
    out->kind = kind;
    out->phase = MD_PHASE_NONE;
    out->phase_timer = def->timing.startup;
    out->damage = def->damage;
    out->reach = def->reach;
    out->arc_half_rad = def->arc_half_rad;
    out->hitbox_radius = def->hitbox_radius;
    out->hit_landed = false;
    out->is_projectile = def->is_projectile;
    out->is_aoe = def->is_aoe;
    out->aoe_radius = def->aoe_radius;
    out->knockback = def->knockback;
    out->hit_stun = def->hit_stun;
    out->hitstop = def->hitstop;
    out->shake = def->shake;
    return true;
}
