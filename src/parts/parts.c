#include "parts/parts.h"

#include <stddef.h>
#include <string.h>

#define MD_PART_WEAPON_NONE (-1)

static const MdPartStatMods MD_MODS_IDENTITY = {
    .ap_mul = 1.0f,
    .defense_mul = 1.0f,
    .stability_mul = 1.0f,
    .move_speed_mul = 1.0f,
    .accel_mul = 1.0f,
    .friction_mul = 1.0f,
    .turn_mul = 1.0f,
    .dash_speed_mul = 1.0f,
    .dash_cd_mul = 1.0f,
    .boost_thrust_mul = 1.0f,
    .boost_cost_mul = 1.0f,
    .boost_recovery_mul = 1.0f,
    .weapon_handling_mul = 1.0f,
    .block_factor_mul = 1.0f,
    .load_limit_add = 0.0f,
    .en_capacity_add = 0.0f,
    .en_output_add = 0.0f,
    .en_recharge_mul = 1.0f,
};

/* Frame tuning on core; biped legs are identity for legacy mid-frame parity. */
static const MdPartStatMods MD_MODS_CORE_LIGHT = {
    .ap_mul = 0.90f,
    .move_speed_mul = 1.12f,
    .accel_mul = 1.18f,
    .friction_mul = 0.88f,
    .turn_mul = 1.14f,
    .dash_speed_mul = 1.08f,
};

static const MdPartStatMods MD_MODS_CORE_HEAVY = {
    .ap_mul = 1.15f,
    .move_speed_mul = 0.88f,
    .accel_mul = 0.76f,
    .friction_mul = 1.24f,
    .turn_mul = 0.80f,
    .dash_speed_mul = 0.92f,
};

static const MdPartStatMods MD_MODS_LEGS_BIPED = MD_MODS_IDENTITY;

static const MdPartStatMods MD_MODS_LEGS_REVERSE = {
    .stability_mul = 0.88f,
    .move_speed_mul = 1.04f,
    .accel_mul = 1.22f,
    .friction_mul = 0.86f,
    .turn_mul = 1.08f,
    .dash_speed_mul = 1.10f,
    .boost_thrust_mul = 1.12f,
    .boost_recovery_mul = 1.15f,
};

static const MdPartStatMods MD_MODS_LEGS_QUAD = {
    .stability_mul = 1.18f,
    .move_speed_mul = 0.96f,
    .accel_mul = 0.94f,
    .friction_mul = 1.08f,
    .turn_mul = 0.82f,
    .weapon_handling_mul = 1.10f,
};

static const MdPartStatMods MD_MODS_LEGS_TANK = {
    .ap_mul = 1.08f,
    .defense_mul = 1.12f,
    .stability_mul = 1.22f,
    .move_speed_mul = 0.84f,
    .accel_mul = 0.72f,
    .friction_mul = 1.28f,
    .turn_mul = 0.68f,
    .dash_speed_mul = 0.90f,
    .boost_thrust_mul = 1.25f,
    .boost_cost_mul = 1.20f,
    .load_limit_add = 18.0f,
};

static const MdPartStatMods MD_MODS_ARMS_STANDARD = {
    .weapon_handling_mul = 1.0f,
    .block_factor_mul = 1.0f,
    .load_limit_add = 42.0f,
};

/* Balanced rail — recoil control for ballistic/shield; lower load ceiling. */
static const MdPartStatMods MD_MODS_ARMS_STABILIZER = {
    .stability_mul = 1.08f,
    .weapon_handling_mul = 1.06f,
    .block_factor_mul = 1.04f,
    .load_limit_add = 36.0f,
};

/* Lightweight high-response — faster handling, lighter load budget. */
static const MdPartStatMods MD_MODS_ARMS_RESPONSE = {
    .stability_mul = 0.94f,
    .move_speed_mul = 1.04f,
    .weapon_handling_mul = 1.12f,
    .block_factor_mul = 0.96f,
    .load_limit_add = 34.0f,
};

/* Heavy recoil-control rails — highest load, best block/recoil stability. */
static const MdPartStatMods MD_MODS_ARMS_HEAVY = {
    .stability_mul = 1.12f,
    .weapon_handling_mul = 1.08f,
    .block_factor_mul = 1.08f,
    .load_limit_add = 52.0f,
};

static const MdPartStatMods MD_MODS_SUPPORT_COOLING = {
    .en_recharge_mul = 1.18f,
    .boost_cost_mul = 0.94f,
};

static const MdPartStatMods MD_MODS_SUPPORT_AMMO = {
    .weapon_handling_mul = 1.10f,
    .dash_cd_mul = 0.92f,
};

static const MdPartStatMods MD_MODS_SUPPORT_REACTIVE = {
    .defense_mul = 1.08f,
    .stability_mul = 1.06f,
    .block_factor_mul = 1.06f,
};

static const MdPartStatMods MD_MODS_FCS_HEAT = {
    .weapon_handling_mul = 1.04f,
};

static const MdPartDef MD_PART_CATALOG[] = {
    {
        .id = MD_PART_HEAD_SCANNER,
        .slot = MD_PART_SLOT_HEAD,
        .name = "Issue Scanner Head",
        .description = "Standard Corps optics and threat stencil.",
        .mass = 4.0f,
        .en_load = 2.0f,
        .mods = MD_MODS_IDENTITY,
        .visual_profile = "head_scanner",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_CORE_LIGHT,
        .slot = MD_PART_SLOT_CORE,
        .name = "Light Core",
        .description = "Thinner chassis plating. Faster stride.",
        .mass = 18.0f,
        .en_load = 6.0f,
        .mods = MD_MODS_CORE_LIGHT,
        .visual_profile = "core_light",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_CORE_MID,
        .slot = MD_PART_SLOT_CORE,
        .name = "Mid Core",
        .description = "Balanced chassis. Corps standard.",
        .mass = 24.0f,
        .en_load = 8.0f,
        .mods = MD_MODS_IDENTITY,
        .visual_profile = "core_mid",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_CORE_HEAVY,
        .slot = MD_PART_SLOT_CORE,
        .name = "Heavy Core",
        .description = "Reinforced torso. Slower, tougher.",
        .mass = 32.0f,
        .en_load = 10.0f,
        .mods = MD_MODS_CORE_HEAVY,
        .visual_profile = "core_heavy",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_ARMS_STANDARD,
        .slot = MD_PART_SLOT_ARMS,
        .name = "Standard Arm Rails",
        .description = "Twin hardpoint rails with balanced handling.",
        .mass = 14.0f,
        .en_load = 3.0f,
        .mods = MD_MODS_ARMS_STANDARD,
        .mount_tags = MD_MOUNT_MELEE | MD_MOUNT_BALLISTIC | MD_MOUNT_ENERGY | MD_MOUNT_SHIELD |
                      MD_MOUNT_HEAVY,
        .visual_profile = "arms_standard",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_ARMS_STABILIZER,
        .slot = MD_PART_SLOT_ARMS,
        .name = "Stabilizer Arm Rails",
        .description = "Heavier rails for sustained fire control.",
        .mass = 18.0f,
        .en_load = 4.0f,
        .mods = MD_MODS_ARMS_STABILIZER,
        .mount_tags = MD_MOUNT_BALLISTIC | MD_MOUNT_SHIELD | MD_MOUNT_HEAVY,
        .visual_profile = "arms_stabilizer",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_ARMS_RESPONSE,
        .slot = MD_PART_SLOT_ARMS,
        .name = "Response Arm Rails",
        .description = "Lightweight rails — fast swaps and handling.",
        .mass = 11.0f,
        .en_load = 2.0f,
        .mods = MD_MODS_ARMS_RESPONSE,
        .mount_tags = MD_MOUNT_MELEE | MD_MOUNT_BALLISTIC | MD_MOUNT_ENERGY,
        .visual_profile = "arms_response",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_ARMS_HEAVY,
        .slot = MD_PART_SLOT_ARMS,
        .name = "Heavy Load Arm Rails",
        .description = "Industrial recoil control and block bracing.",
        .mass = 22.0f,
        .en_load = 5.0f,
        .mods = MD_MODS_ARMS_HEAVY,
        .mount_tags = MD_MOUNT_MELEE | MD_MOUNT_BALLISTIC | MD_MOUNT_ENERGY | MD_MOUNT_SHIELD |
                      MD_MOUNT_HEAVY | MD_MOUNT_EXPLOSIVE,
        .visual_profile = "arms_heavy",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_LEGS_BIPED,
        .slot = MD_PART_SLOT_LEGS,
        .name = "Biped Leg Set",
        .description = "Balanced stride and recovery.",
        .mass = 20.0f,
        .en_load = 5.0f,
        .mods = MD_MODS_LEGS_BIPED,
        .leg_type = MD_LEG_BIPED,
        .visual_profile = "legs_biped",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_LEGS_REVERSE,
        .slot = MD_PART_SLOT_LEGS,
        .name = "Reverse-Joint Leg Set",
        .description = "Burst stride with lower stability.",
        .mass = 19.0f,
        .en_load = 6.0f,
        .mods = MD_MODS_LEGS_REVERSE,
        .leg_type = MD_LEG_REVERSE_JOINT,
        .visual_profile = "legs_reverse",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_LEGS_QUAD,
        .slot = MD_PART_SLOT_LEGS,
        .name = "Quadruped Leg Set",
        .description = "Stable strafe. Slower turning.",
        .mass = 26.0f,
        .en_load = 7.0f,
        .mods = MD_MODS_LEGS_QUAD,
        .leg_type = MD_LEG_QUADRUPED,
        .visual_profile = "legs_quad",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_LEGS_TANK,
        .slot = MD_PART_SLOT_LEGS,
        .name = "Tank Tread Set",
        .description = "Highest load and grounded stability.",
        .mass = 38.0f,
        .en_load = 9.0f,
        .mods = MD_MODS_LEGS_TANK,
        .leg_type = MD_LEG_TANK,
        .visual_profile = "legs_tank",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_GEN_STANDARD,
        .slot = MD_PART_SLOT_GENERATOR,
        .name = "Issue Generator",
        .description = "Baseline EN output for dash and support draw.",
        .mass = 12.0f,
        .en_load = 0.0f,
        .mods = {.en_capacity_add = 100.0f, .en_output_add = 48.0f, .en_recharge_mul = 1.0f},
        .visual_profile = "gen_standard",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_GEN_BOOST_COIL,
        .slot = MD_PART_SLOT_GENERATOR,
        .name = "Boost Coil Generator",
        .description = "Dash cools faster. Corps issue.",
        .mass = 14.0f,
        .en_load = 2.0f,
        .mods =
            {
                .en_capacity_add = 100.0f,
                .en_output_add = 52.0f,
                .dash_cd_mul = 0.70f,
                .en_recharge_mul = 1.05f,
            },
        .visual_profile = "gen_boost",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_BOOST_STANDARD,
        .slot = MD_PART_SLOT_BOOSTER,
        .name = "Standard Booster",
        .description = "Baseline thrust pack.",
        .mass = 8.0f,
        .en_load = 4.0f,
        .mods = MD_MODS_IDENTITY,
        .visual_profile = "boost_standard",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_BOOST_SURGE,
        .slot = MD_PART_SLOT_BOOSTER,
        .name = "Surge Booster",
        .description = "Committed boost surge for heavy builds.",
        .mass = 12.0f,
        .en_load = 16.0f,
        .mods = {.boost_thrust_mul = 1.18f, .boost_cost_mul = 1.12f, .boost_recovery_mul = 0.92f},
        .visual_profile = "boost_surge",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_FCS_STANDARD,
        .slot = MD_PART_SLOT_FCS,
        .name = "Standard FCS",
        .description = "Baseline fire-control stack.",
        .mass = 3.0f,
        .en_load = 2.0f,
        .mods = MD_MODS_IDENTITY,
        .visual_profile = "fcs_standard",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_FCS_HEAT_SINK,
        .slot = MD_PART_SLOT_FCS,
        .name = "Heat Sink FCS",
        .description = "Start contacts at 40% finisher meter.",
        .mass = 4.0f,
        .en_load = 3.0f,
        .mods = MD_MODS_FCS_HEAT,
        .visual_profile = "fcs_heat",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_WPN_BLADES_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Ember Blades (L)",
        .description = "Close pressure melee — left mount.",
        .mass = 10.0f,
        .en_load = 2.0f,
        .mods = {.move_speed_mul = 1.05f, .dash_speed_mul = 1.10f},
        .mount_tags = MD_MOUNT_MELEE,
        .visual_profile = "wpn_blades",
        .weapon_link = MD_PART_WPN_EMBER_BLADES,
    },
    {
        .id = MD_PART_WPN_GLAIVE_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Rift Glaive (L)",
        .description = "Reach sweep — left mount.",
        .mass = 14.0f,
        .en_load = 3.0f,
        .mods = {.move_speed_mul = 0.98f, .dash_speed_mul = 0.95f},
        .mount_tags = MD_MOUNT_MELEE | MD_MOUNT_ENERGY,
        .visual_profile = "wpn_glaive",
        .weapon_link = MD_PART_WPN_RIFT_GLAIVE,
    },
    {
        .id = MD_PART_WPN_BOW_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Cinder Bow (L)",
        .description = "Keepaway bolts — left mount.",
        .mass = 11.0f,
        .en_load = 4.0f,
        .mods = {.move_speed_mul = 1.0f, .dash_speed_mul = 1.05f},
        .mount_tags = MD_MOUNT_BALLISTIC,
        .visual_profile = "wpn_bow",
        .weapon_link = MD_PART_WPN_CINDER_BOW,
    },
    {
        .id = MD_PART_WPN_SHIELD_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Mercury Shield (L)",
        .description = "Strong block — left mount.",
        .mass = 16.0f,
        .en_load = 3.0f,
        .mods = {.move_speed_mul = 0.98f, .block_factor_mul = 1.75f},
        .mount_tags = MD_MOUNT_SHIELD | MD_MOUNT_HEAVY,
        .visual_profile = "wpn_shield",
        .weapon_link = MD_PART_WPN_MERCURY_SHIELD,
    },
    {
        .id = MD_PART_WPN_BLADES_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Ember Blades (R)",
        .description = "Close pressure melee — right mount.",
        .mass = 10.0f,
        .en_load = 2.0f,
        .mods = {.move_speed_mul = 1.05f, .dash_speed_mul = 1.10f},
        .mount_tags = MD_MOUNT_MELEE,
        .visual_profile = "wpn_blades",
        .weapon_link = MD_PART_WPN_EMBER_BLADES,
    },
    {
        .id = MD_PART_WPN_GLAIVE_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Rift Glaive (R)",
        .description = "Reach sweep — right mount.",
        .mass = 14.0f,
        .en_load = 3.0f,
        .mods = {.move_speed_mul = 0.98f, .dash_speed_mul = 0.95f},
        .mount_tags = MD_MOUNT_MELEE | MD_MOUNT_ENERGY,
        .visual_profile = "wpn_glaive",
        .weapon_link = MD_PART_WPN_RIFT_GLAIVE,
    },
    {
        .id = MD_PART_WPN_BOW_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Cinder Bow (R)",
        .description = "Keepaway bolts — right mount.",
        .mass = 11.0f,
        .en_load = 4.0f,
        .mods = {.move_speed_mul = 1.0f, .dash_speed_mul = 1.05f},
        .mount_tags = MD_MOUNT_BALLISTIC,
        .visual_profile = "wpn_bow",
        .weapon_link = MD_PART_WPN_CINDER_BOW,
    },
    {
        .id = MD_PART_WPN_SHIELD_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Mercury Shield (R)",
        .description = "Strong block — right mount.",
        .mass = 16.0f,
        .en_load = 3.0f,
        .mods = {.move_speed_mul = 0.98f, .block_factor_mul = 1.75f},
        .mount_tags = MD_MOUNT_SHIELD | MD_MOUNT_HEAVY,
        .visual_profile = "wpn_shield",
        .weapon_link = MD_PART_WPN_MERCURY_SHIELD,
    },
    {
        .id = MD_PART_WPN_PILE_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Pile Driver (L)",
        .description = "Industrial melee punches — left mount.",
        .mass = 18.0f,
        .en_load = 3.0f,
        .mods = {.move_speed_mul = 0.94f},
        .mount_tags = MD_MOUNT_MELEE | MD_MOUNT_HEAVY,
        .visual_profile = "wpn_pile",
        .weapon_link = MD_PART_WPN_PILE_DRIVER,
    },
    {
        .id = MD_PART_WPN_CANNON_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Autocannon (L)",
        .description = "Sustained fire — left mount.",
        .mass = 15.0f,
        .en_load = 6.0f,
        .mods = {.move_speed_mul = 0.96f},
        .mount_tags = MD_MOUNT_BALLISTIC | MD_MOUNT_HEAVY,
        .visual_profile = "wpn_cannon",
        .weapon_link = MD_PART_WPN_AUTOCANNON,
    },
    {
        .id = MD_PART_WPN_SCATTER_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Scattergun (L)",
        .description = "Close spread — left mount.",
        .mass = 13.0f,
        .en_load = 4.0f,
        .mods = {.move_speed_mul = 1.02f},
        .mount_tags = MD_MOUNT_BALLISTIC,
        .visual_profile = "wpn_scatter",
        .weapon_link = MD_PART_WPN_SCATTERGUN,
    },
    {
        .id = MD_PART_WPN_MISSILE_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Micro-Missile Rack (L)",
        .description = "Explosive salvos — left mount.",
        .mass = 17.0f,
        .en_load = 7.0f,
        .mods = {.move_speed_mul = 0.92f},
        .mount_tags = MD_MOUNT_BALLISTIC | MD_MOUNT_EXPLOSIVE | MD_MOUNT_HEAVY,
        .visual_profile = "wpn_missile",
        .weapon_link = MD_PART_WPN_MICRO_MISSILE,
    },
    {
        .id = MD_PART_WPN_ARC_L,
        .slot = MD_PART_SLOT_WEAPON_LEFT,
        .name = "Arc Emitter (L)",
        .description = "Energy arcs — left mount.",
        .mass = 12.0f,
        .en_load = 5.0f,
        .mods = {.move_speed_mul = 0.97f},
        .mount_tags = MD_MOUNT_ENERGY,
        .visual_profile = "wpn_arc",
        .weapon_link = MD_PART_WPN_ARC_EMITTER,
    },
    {
        .id = MD_PART_WPN_PILE_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Pile Driver (R)",
        .description = "Industrial melee punches — right mount.",
        .mass = 18.0f,
        .en_load = 3.0f,
        .mods = {.move_speed_mul = 0.94f},
        .mount_tags = MD_MOUNT_MELEE | MD_MOUNT_HEAVY,
        .visual_profile = "wpn_pile",
        .weapon_link = MD_PART_WPN_PILE_DRIVER,
    },
    {
        .id = MD_PART_WPN_CANNON_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Autocannon (R)",
        .description = "Sustained fire — right mount.",
        .mass = 15.0f,
        .en_load = 6.0f,
        .mods = {.move_speed_mul = 0.96f},
        .mount_tags = MD_MOUNT_BALLISTIC | MD_MOUNT_HEAVY,
        .visual_profile = "wpn_cannon",
        .weapon_link = MD_PART_WPN_AUTOCANNON,
    },
    {
        .id = MD_PART_WPN_SCATTER_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Scattergun (R)",
        .description = "Close spread — right mount.",
        .mass = 13.0f,
        .en_load = 4.0f,
        .mods = {.move_speed_mul = 1.02f},
        .mount_tags = MD_MOUNT_BALLISTIC,
        .visual_profile = "wpn_scatter",
        .weapon_link = MD_PART_WPN_SCATTERGUN,
    },
    {
        .id = MD_PART_WPN_MISSILE_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Micro-Missile Rack (R)",
        .description = "Explosive salvos — right mount.",
        .mass = 17.0f,
        .en_load = 7.0f,
        .mods = {.move_speed_mul = 0.92f},
        .mount_tags = MD_MOUNT_BALLISTIC | MD_MOUNT_EXPLOSIVE | MD_MOUNT_HEAVY,
        .visual_profile = "wpn_missile",
        .weapon_link = MD_PART_WPN_MICRO_MISSILE,
    },
    {
        .id = MD_PART_WPN_ARC_R,
        .slot = MD_PART_SLOT_WEAPON_RIGHT,
        .name = "Arc Emitter (R)",
        .description = "Energy arcs — right mount.",
        .mass = 12.0f,
        .en_load = 5.0f,
        .mods = {.move_speed_mul = 0.97f},
        .mount_tags = MD_MOUNT_ENERGY,
        .visual_profile = "wpn_arc",
        .weapon_link = MD_PART_WPN_ARC_EMITTER,
    },
    {
        .id = MD_PART_SUPPORT_NONE,
        .slot = MD_PART_SLOT_SUPPORT,
        .name = "No Support Unit",
        .description = "Hardpoint empty.",
        .mass = 0.0f,
        .en_load = 0.0f,
        .mods = MD_MODS_IDENTITY,
        .visual_profile = "support_none",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_SUPPORT_RADAR,
        .slot = MD_PART_SLOT_SUPPORT,
        .name = "Radar Sweep Support",
        .description = "Peek next pit and contact arm.",
        .mass = 5.0f,
        .en_load = 5.0f,
        .mods = MD_MODS_IDENTITY,
        .visual_profile = "support_radar",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_SUPPORT_REFORM,
        .slot = MD_PART_SLOT_SUPPORT,
        .name = "Reform Pack Support",
        .description = "Soft mend between Field Strips.",
        .mass = 7.0f,
        .en_load = 4.0f,
        .mods = MD_MODS_IDENTITY,
        .visual_profile = "support_reform",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_SUPPORT_COOLING,
        .slot = MD_PART_SLOT_SUPPORT,
        .name = "Cooling Loop Support",
        .description = "Faster EN recovery between boost draws.",
        .mass = 6.0f,
        .en_load = 3.0f,
        .mods = MD_MODS_SUPPORT_COOLING,
        .visual_profile = "support_cooling",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_SUPPORT_AMMO,
        .slot = MD_PART_SLOT_SUPPORT,
        .name = "Feeder Rack Support",
        .description = "Reload cadence — faster attack recovery.",
        .mass = 8.0f,
        .en_load = 4.0f,
        .mods = MD_MODS_SUPPORT_AMMO,
        .visual_profile = "support_ammo",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
    {
        .id = MD_PART_SUPPORT_REACTIVE,
        .slot = MD_PART_SLOT_SUPPORT,
        .name = "Reactive Plating Support",
        .description = "Stability and block bracing under fire.",
        .mass = 10.0f,
        .en_load = 5.0f,
        .mods = MD_MODS_SUPPORT_REACTIVE,
        .visual_profile = "support_reactive",
        .weapon_link = MD_PART_WEAPON_NONE,
    },
};

static const MdPartId MD_DEFAULT_SLOT_PARTS[MD_PART_SLOT_COUNT] = {
    MD_PART_HEAD_SCANNER,
    MD_PART_CORE_MID,
    MD_PART_ARMS_STANDARD,
    MD_PART_LEGS_BIPED,
    MD_PART_GEN_STANDARD,
    MD_PART_BOOST_STANDARD,
    MD_PART_FCS_STANDARD,
    MD_PART_WPN_BLADES_L,
    MD_PART_WPN_SHIELD_R,
    MD_PART_SUPPORT_NONE,
};

const MdPartDef *md_part_def(MdPartId id)
{
    if (id == MD_PART_INVALID) {
        return NULL;
    }
    for (size_t i = 0; i < sizeof(MD_PART_CATALOG) / sizeof(MD_PART_CATALOG[0]); ++i) {
        if (MD_PART_CATALOG[i].id == id) {
            return &MD_PART_CATALOG[i];
        }
    }
    return NULL;
}

const char *md_part_slot_name(MdPartSlot slot)
{
    switch (slot) {
    case MD_PART_SLOT_HEAD:
        return "Head";
    case MD_PART_SLOT_CORE:
        return "Core";
    case MD_PART_SLOT_ARMS:
        return "Arms";
    case MD_PART_SLOT_LEGS:
        return "Legs";
    case MD_PART_SLOT_GENERATOR:
        return "Generator";
    case MD_PART_SLOT_BOOSTER:
        return "Booster";
    case MD_PART_SLOT_FCS:
        return "FCS";
    case MD_PART_SLOT_WEAPON_LEFT:
        return "Left Weapon";
    case MD_PART_SLOT_WEAPON_RIGHT:
        return "Right Weapon";
    case MD_PART_SLOT_SUPPORT:
        return "Support";
    default:
        return "Unknown";
    }
}

MdPartId md_part_default_for_slot(MdPartSlot slot)
{
    if (slot < 0 || slot >= MD_PART_SLOT_COUNT) {
        return MD_PART_INVALID;
    }
    return MD_DEFAULT_SLOT_PARTS[slot];
}

static const struct {
    int weapon_id;
    MdPartId left;
    MdPartId right;
} MD_WEAPON_PART_MAP[] = {
    {MD_PART_WPN_EMBER_BLADES, MD_PART_WPN_BLADES_L, MD_PART_WPN_BLADES_R},
    {MD_PART_WPN_RIFT_GLAIVE, MD_PART_WPN_GLAIVE_L, MD_PART_WPN_GLAIVE_R},
    {MD_PART_WPN_CINDER_BOW, MD_PART_WPN_BOW_L, MD_PART_WPN_BOW_R},
    {MD_PART_WPN_MERCURY_SHIELD, MD_PART_WPN_SHIELD_L, MD_PART_WPN_SHIELD_R},
    {MD_PART_WPN_PILE_DRIVER, MD_PART_WPN_PILE_L, MD_PART_WPN_PILE_R},
    {MD_PART_WPN_AUTOCANNON, MD_PART_WPN_CANNON_L, MD_PART_WPN_CANNON_R},
    {MD_PART_WPN_SCATTERGUN, MD_PART_WPN_SCATTER_L, MD_PART_WPN_SCATTER_R},
    {MD_PART_WPN_MICRO_MISSILE, MD_PART_WPN_MISSILE_L, MD_PART_WPN_MISSILE_R},
    {MD_PART_WPN_ARC_EMITTER, MD_PART_WPN_ARC_L, MD_PART_WPN_ARC_R},
};

MdPartId md_part_for_weapon(int weapon_id, MdPartSlot weapon_slot)
{
    if (weapon_id < 0 || weapon_id >= MD_PART_WEAPON_COUNT) {
        weapon_id = MD_PART_WPN_EMBER_BLADES;
    }
    for (size_t i = 0; i < sizeof(MD_WEAPON_PART_MAP) / sizeof(MD_WEAPON_PART_MAP[0]); ++i) {
        if (MD_WEAPON_PART_MAP[i].weapon_id != weapon_id) {
            continue;
        }
        if (weapon_slot == MD_PART_SLOT_WEAPON_LEFT) {
            return MD_WEAPON_PART_MAP[i].left;
        }
        if (weapon_slot == MD_PART_SLOT_WEAPON_RIGHT) {
            return MD_WEAPON_PART_MAP[i].right;
        }
        break;
    }
    return weapon_slot == MD_PART_SLOT_WEAPON_RIGHT ? MD_PART_WPN_SHIELD_R : MD_PART_WPN_BLADES_L;
}

int md_part_weapon_link(MdPartId id)
{
    const MdPartDef *def = md_part_def(id);
    if (def == NULL || def->weapon_link < 0 || def->weapon_link >= MD_PART_WEAPON_COUNT) {
        return MD_PART_WPN_EMBER_BLADES;
    }
    return def->weapon_link;
}

MdPartId md_part_clamp_slot(MdPartSlot slot, MdPartId id)
{
    const MdPartDef *def = md_part_def(id);
    if (def != NULL && def->slot == slot) {
        return id;
    }
    return md_part_default_for_slot(slot);
}

MdLegType md_part_leg_type(MdPartId legs_id)
{
    const MdPartDef *def = md_part_def(legs_id);
    if (def == NULL || def->slot != MD_PART_SLOT_LEGS) {
        return MD_LEG_BIPED;
    }
    return def->leg_type;
}

MdCoreFrameClass md_part_core_frame_class(MdPartId core_id)
{
    switch (core_id) {
    case MD_PART_CORE_LIGHT:
        return MD_PART_FRAME_LIGHT;
    case MD_PART_CORE_HEAVY:
        return MD_PART_FRAME_HEAVY;
    default:
        return MD_PART_FRAME_MID;
    }
}

bool md_part_id_valid(MdPartId id)
{
    return md_part_def(id) != NULL;
}

int md_part_catalog_count(void)
{
    return (int)(sizeof(MD_PART_CATALOG) / sizeof(MD_PART_CATALOG[0]));
}

MdPartId md_part_catalog_id(int index)
{
    if (index < 0 || index >= md_part_catalog_count()) {
        return MD_PART_INVALID;
    }
    return MD_PART_CATALOG[index].id;
}
