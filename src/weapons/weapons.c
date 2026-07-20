#include "weapons/weapons.h"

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
    },
};

/* timings + combat values — single source used by build_attack */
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
    .knockback = 2.0f, /* pull-in overrides velocity */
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
    .timing = {0.0f, 0.04f, 0.30f}, /* charge handled separately; active fires bolt */
    .damage = 7.0f,                 /* scaled 7→20 by charge */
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

static const MdAttackDef *md_weapon_attack_def(MdWeaponId weapon, MdAttackKind kind)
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
    default:
        break;
    }
    return NULL;
}

/* Used by combat.c for phase transitions (not in public header). */
float md_weapon_phase_duration(MdWeaponId weapon, MdAttackKind kind, MdAttackPhase phase);

float md_weapon_phase_duration(MdWeaponId weapon, MdAttackKind kind, MdAttackPhase phase)
{
    const MdAttackDef *def = md_weapon_attack_def(weapon, kind);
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
        return 0.85f; /* bow heavy max charge */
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

void md_weapon_apply_to_fighter(MdFighter *f, MdWeaponId id)
{
    if (f == NULL) {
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
    const MdAttackDef *def = md_weapon_attack_def(weapon, kind);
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
