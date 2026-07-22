/* Headless loadout / parts unit tests (no raylib).
 * Build: make tests/loadout_selftest
 */

#include "loadout/loadout.h"
#include "parts/parts.h"
#include "weapons/weapons.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_fails = 0;

static void expect_true(const char *name, int cond)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        g_fails += 1;
    } else {
        printf("ok: %s\n", name);
    }
}

static void expect_near(const char *name, float a, float b, float eps)
{
    if (fabsf(a - b) > eps) {
        fprintf(stderr, "FAIL: %s (got %.4f want %.4f)\n", name, a, b);
        g_fails += 1;
    } else {
        printf("ok: %s\n", name);
    }
}

static void test_registry_uniqueness(void)
{
    int count = md_part_catalog_count();
    for (int i = 0; i < count; ++i) {
        const MdPartDef *a = md_part_def(MD_PART_HEAD_SCANNER);
        (void)a;
    }
    for (MdPartId id = 100u; id < 920u; ++id) {
        const MdPartDef *def = md_part_def(id);
        if (def == NULL) {
            continue;
        }
        int matches = 0;
        for (MdPartId other = 100u; other < 920u; ++other) {
            const MdPartDef *od = md_part_def(other);
            if (od != NULL && od->id == def->id) {
                matches += 1;
            }
        }
        char label[64];
        snprintf(label, sizeof(label), "unique id %u", id);
        expect_true(label, matches == 1);
    }
}

static void test_weapon_attacks(void)
{
    for (int w = 0; w < MD_WEAPON_COUNT; ++w) {
        MdAttackState atk;
        char label[64];
        snprintf(label, sizeof(label), "weapon %d light", w);
        expect_true(label, md_weapon_build_attack((MdWeaponId)w, MD_ATK_LIGHT, &atk));
        snprintf(label, sizeof(label), "weapon %d heavy", w);
        expect_true(label, md_weapon_build_attack((MdWeaponId)w, MD_ATK_HEAVY, &atk));
        snprintf(label, sizeof(label), "weapon %d finisher", w);
        expect_true(label, md_weapon_build_attack((MdWeaponId)w, MD_ATK_FINISHER, &atk));
    }
}

static void test_arm_mount_compat(void)
{
    MdMechLoadout lo;
    char reason[96];
    md_loadout_default(&lo);
    lo.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_RESPONSE;
    lo.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_SCATTER_L;
    lo.slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_ARC_R;
    expect_true("response + scatter valid",
                md_loadout_validate(&lo, reason, (int)sizeof(reason)) == MD_LOADOUT_OK);

    lo.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_PILE_L;
    expect_true("response rejects heavy pile",
                md_loadout_validate(&lo, reason, (int)sizeof(reason)) == MD_LOADOUT_ERR_MOUNT_MISMATCH);

    md_loadout_default(&lo);
    lo.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_HEAVY;
    lo.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_MISSILE_L;
    lo.slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_CANNON_R;
    expect_true("heavy arms + missile/cannon",
                md_loadout_validate(&lo, reason, (int)sizeof(reason)) == MD_LOADOUT_OK);
}

static void test_support_effects(void)
{
    MdMechLoadout base;
    MdMechLoadout cooled;
    MdDerivedStats sb;
    MdDerivedStats sc;
    md_loadout_default(&base);
    md_loadout_derive_stats(&base, &sb);
    cooled = base;
    cooled.slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_COOLING;
    md_loadout_derive_stats(&cooled, &sc);
    expect_true("cooling raises recharge", sc.en_recharge > sb.en_recharge);

    MdMechLoadout ammo = base;
    ammo.slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_AMMO;
    MdDerivedStats sa;
    md_loadout_derive_stats(&ammo, &sa);
    expect_true("ammo improves handling", sa.weapon_handling_mul > sb.weapon_handling_mul);

    MdMechLoadout react = base;
    react.slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_REACTIVE;
    MdDerivedStats sr;
    md_loadout_derive_stats(&react, &sr);
    expect_true("reactive raises defense", sr.defense > sb.defense);
    expect_true("reactive raises stability", sr.stability > sb.stability);
}

static void test_obs_archetype_map(void)
{
    expect_true("blades melee arch", md_weapon_obs_one_hot_index(MD_WEAPON_EMBER_BLADES) == 0);
    expect_true("pile melee arch", md_weapon_obs_one_hot_index(MD_WEAPON_PILE_DRIVER) == 0);
    expect_true("glaive pole arm", md_weapon_obs_one_hot_index(MD_WEAPON_RIFT_GLAIVE) == 1);
    expect_true("arc pole arm", md_weapon_obs_one_hot_index(MD_WEAPON_ARC_EMITTER) == 1);
    expect_true("bow ranged", md_weapon_obs_one_hot_index(MD_WEAPON_CINDER_BOW) == 2);
    expect_true("cannon ranged", md_weapon_obs_one_hot_index(MD_WEAPON_AUTOCANNON) == 2);
    expect_true("shield defensive", md_weapon_obs_one_hot_index(MD_WEAPON_MERCURY_SHIELD) == 3);
}

static void test_new_build_save_roundtrip(void)
{
    MdMechLoadout src;
    MdMechLoadout dst;
    md_loadout_default(&src);
    src.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_RESPONSE;
    src.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_SCATTER_L;
    src.slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_ARC_R;
    src.slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_COOLING;
    expect_true("custom build validates", md_loadout_validate(&src, NULL, 0) == MD_LOADOUT_OK);

    FILE *f = fopen("saves/riftrun/test_mech_phase3.md", "w");
    expect_true("open write phase3", f != NULL);
    if (f != NULL) {
        fprintf(f, "mech_v 1\nmech_canonical 1\nmech_active %d\n", src.active_hardpoint);
        for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
            fprintf(f, "mech_part %d %u\n", i, src.slot[i]);
        }
        fclose(f);
    }

    memset(&dst, 0, sizeof(dst));
    f = fopen("saves/riftrun/test_mech_phase3.md", "r");
    expect_true("open read phase3", f != NULL);
    if (f != NULL) {
        int ver = 0;
        fscanf(f, "mech_v %d\n", &ver);
        char line[128];
        while (fgets(line, sizeof(line), f) != NULL) {
            if (strncmp(line, "mech_active ", 12) == 0) {
                sscanf(line + 12, "%d", &dst.active_hardpoint);
            } else if (strncmp(line, "mech_part ", 10) == 0) {
                int slot = 0;
                unsigned int part = 0;
                if (sscanf(line + 10, "%d %u", &slot, &part) == 2) {
                    dst.slot[slot] = part;
                }
            }
        }
        fclose(f);
    }
    md_loadout_clamp(&dst);
    expect_true("phase3 roundtrip validates", md_loadout_validate(&dst, NULL, 0) == MD_LOADOUT_OK);
    expect_true("scatter preserved",
                md_part_weapon_link(dst.slot[MD_PART_SLOT_WEAPON_LEFT]) == MD_PART_WPN_SCATTERGUN);
    expect_true("cooling preserved", dst.slot[MD_PART_SLOT_SUPPORT] == MD_PART_SUPPORT_COOLING);
    remove("saves/riftrun/test_mech_phase3.md");
}

static void test_registry_lookup(void)
{
    expect_true("catalog non-empty", md_part_catalog_count() >= 40);
    expect_true("weapon catalog", md_weapon_catalog_count() == MD_WEAPON_COUNT);
    expect_true("head lookup", md_part_def(MD_PART_HEAD_SCANNER) != NULL);
    expect_true("head slot", md_part_def(MD_PART_HEAD_SCANNER)->slot == MD_PART_SLOT_HEAD);
    expect_true("invalid part null", md_part_def(MD_PART_INVALID) == NULL);
    expect_true("unknown id null", md_part_def(99999u) == NULL);
    expect_true("weapon map blades",
                md_part_for_weapon(MD_PART_WPN_EMBER_BLADES, MD_PART_SLOT_WEAPON_LEFT) ==
                    MD_PART_WPN_BLADES_L);
    expect_true("weapon map missile",
                md_part_for_weapon(MD_PART_WPN_MICRO_MISSILE, MD_PART_SLOT_WEAPON_RIGHT) ==
                    MD_PART_WPN_MISSILE_R);
    expect_true("weapon link bow", md_part_weapon_link(MD_PART_WPN_BOW_R) == MD_PART_WPN_CINDER_BOW);
    expect_true("legacy weapon ids stable", MD_PART_WPN_EMBER_BLADES == 0 &&
                                                MD_PART_WPN_MERCURY_SHIELD == 3);
}

static void test_default_leg_builds(void)
{
    MdMechLoadout lo;
    const MdLegType legs[] = {MD_LEG_BIPED, MD_LEG_REVERSE_JOINT, MD_LEG_QUADRUPED, MD_LEG_TANK};
    for (int i = 0; i < 4; ++i) {
        md_loadout_default_leg_build(legs[i], &lo);
        char label[64];
        snprintf(label, sizeof(label), "leg build %d validates", i);
        expect_true(label, md_loadout_validate(&lo, NULL, 0) == MD_LOADOUT_OK);
        MdDerivedStats stats;
        expect_true("derive ok", md_loadout_derive_stats(&lo, &stats) == MD_LOADOUT_OK);
        snprintf(label, sizeof(label), "leg type %d", i);
        expect_true(label, stats.leg_type == legs[i]);
    }
}

static void test_validation_failures(void)
{
    MdMechLoadout lo;
    char reason[96];
    md_loadout_default(&lo);

    lo.slot[MD_PART_SLOT_CORE] = MD_PART_HEAD_SCANNER;
    expect_true("wrong slot rejected",
                md_loadout_validate(&lo, reason, (int)sizeof(reason)) == MD_LOADOUT_ERR_WRONG_SLOT);

    md_loadout_default(&lo);
    lo.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_STABILIZER;
    lo.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_BLADES_L;
    expect_true("mount mismatch",
                md_loadout_validate(&lo, reason, (int)sizeof(reason)) == MD_LOADOUT_ERR_MOUNT_MISMATCH);

    md_loadout_default(&lo);
    lo.slot[MD_PART_SLOT_CORE] = MD_PART_CORE_HEAVY;
    lo.slot[MD_PART_SLOT_LEGS] = MD_PART_LEGS_TANK;
    lo.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_STABILIZER;
    lo.slot[MD_PART_SLOT_BOOSTER] = MD_PART_BOOST_SURGE;
    lo.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_SHIELD_L;
    lo.slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_SHIELD_R;
    lo.slot[MD_PART_SLOT_GENERATOR] = MD_PART_GEN_STANDARD;
    expect_true("overload",
                md_loadout_validate(&lo, reason, (int)sizeof(reason)) == MD_LOADOUT_ERR_OVERLOAD);

    md_loadout_default(&lo);
    lo.slot[MD_PART_SLOT_GENERATOR] = MD_PART_GEN_STANDARD;
    lo.slot[MD_PART_SLOT_BOOSTER] = MD_PART_BOOST_SURGE;
    lo.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_BOW_L;
    lo.slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_BOW_R;
    lo.slot[MD_PART_SLOT_FCS] = MD_PART_FCS_HEAT_SINK;
    lo.slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_RADAR;
    expect_true("en deficit",
                md_loadout_validate(&lo, reason, (int)sizeof(reason)) == MD_LOADOUT_ERR_EN_DEFICIT);

    md_loadout_default(&lo);
    lo.active_hardpoint = 9;
    expect_true("invalid hardpoint",
                md_loadout_validate(&lo, reason, (int)sizeof(reason)) == MD_LOADOUT_ERR_INVALID_HARDPOINT);
}

static void test_deterministic_derivation(void)
{
    MdMechLoadout lo;
    md_loadout_from_legacy(MD_LOADOUT_FRAME_LIGHT, MD_PART_WPN_EMBER_BLADES, MD_PART_WPN_MERCURY_SHIELD,
                           MD_LOADOUT_HP_LEFT, MD_LOADOUT_SYS_BOOST, &lo);
    MdDerivedStats a;
    MdDerivedStats b;
    expect_true("derive a", md_loadout_derive_stats(&lo, &a) == MD_LOADOUT_OK);
    expect_true("derive b", md_loadout_derive_stats(&lo, &b) == MD_LOADOUT_OK);
    expect_near("deterministic ap", a.ap, b.ap, 0.0001f);
    expect_near("deterministic move", a.move_speed_mul, b.move_speed_mul, 0.0001f);
    expect_near("light move mul", a.move_speed_mul, 1.1525f, 0.001f);
    expect_near("light ap", a.ap, 90.0f, 0.001f);
    expect_true("light frame class", a.frame_class == MD_PART_FRAME_LIGHT);
    expect_true("biped legs", a.leg_type == MD_LEG_BIPED);
}

static void test_legacy_roundtrip(void)
{
    MdMechLoadout lo;
    md_loadout_from_legacy(MD_LOADOUT_FRAME_HEAVY, MD_PART_WPN_CINDER_BOW, MD_PART_WPN_RIFT_GLAIVE,
                           MD_LOADOUT_HP_RIGHT, MD_LOADOUT_SYS_HEAT_SINK | MD_LOADOUT_SYS_RADAR, &lo);
    int frame = 0;
    int hp_l = 0;
    int hp_r = 0;
    int active = 0;
    int systems = 0;
    md_loadout_to_legacy(&lo, &frame, &hp_l, &hp_r, &active, &systems);
    expect_true("frame heavy", frame == MD_LOADOUT_FRAME_HEAVY);
    expect_true("hp_l bow", hp_l == MD_PART_WPN_CINDER_BOW);
    expect_true("hp_r glaive", hp_r == MD_PART_WPN_RIFT_GLAIVE);
    expect_true("active right", active == MD_LOADOUT_HP_RIGHT);
    expect_true("heat sink", (systems & MD_LOADOUT_SYS_HEAT_SINK) != 0);
    expect_true("radar", (systems & MD_LOADOUT_SYS_RADAR) != 0);
}

static void test_starter_from_armory(void)
{
    MdMechLoadout lo;
    md_loadout_default_starter(MD_PART_WPN_CINDER_BOW, &lo);
    expect_true("starter validates", md_loadout_validate(&lo, NULL, 0) == MD_LOADOUT_OK);
    expect_true("left bow", md_part_weapon_link(lo.slot[MD_PART_SLOT_WEAPON_LEFT]) ==
                               MD_PART_WPN_CINDER_BOW);
    expect_true("right glaive", md_part_weapon_link(lo.slot[MD_PART_SLOT_WEAPON_RIGHT]) ==
                                    MD_PART_WPN_RIFT_GLAIVE);
}

static void test_save_mech_roundtrip(void)
{
    MdMechLoadout src;
    MdMechLoadout dst;
    md_loadout_from_legacy(MD_LOADOUT_FRAME_MID, MD_PART_WPN_EMBER_BLADES, MD_PART_WPN_MERCURY_SHIELD,
                           MD_LOADOUT_HP_LEFT, MD_LOADOUT_SYS_BOOST | MD_LOADOUT_SYS_REFORM, &src);

    FILE *f = fopen("saves/riftrun/test_mech.md", "w");
    expect_true("open write", f != NULL);
    if (f != NULL) {
        fprintf(f, "mech_v 1\n");
        fprintf(f, "mech_canonical 1\n");
        fprintf(f, "mech_active %d\n", src.active_hardpoint);
        for (int i = 0; i < MD_PART_SLOT_COUNT; ++i) {
            fprintf(f, "mech_part %d %u\n", i, src.slot[i]);
        }
        fclose(f);
    }

    memset(&dst, 0, sizeof(dst));
    bool canonical = false;
    f = fopen("saves/riftrun/test_mech.md", "r");
    expect_true("open read", f != NULL);
    if (f != NULL) {
        int ver = 0;
        fscanf(f, "mech_v %d\n", &ver);
        char line[128];
        while (fgets(line, sizeof(line), f) != NULL) {
            if (strncmp(line, "mech_canonical ", 15) == 0) {
                int flag = 0;
                sscanf(line + 15, "%d", &flag);
                canonical = flag != 0;
            } else if (strncmp(line, "mech_active ", 12) == 0) {
                sscanf(line + 12, "%d", &dst.active_hardpoint);
            } else if (strncmp(line, "mech_part ", 10) == 0) {
                int slot = 0;
                unsigned int part = 0;
                if (sscanf(line + 10, "%d %u", &slot, &part) == 2) {
                    dst.slot[slot] = part;
                }
            }
        }
        fclose(f);
    }

    expect_true("canonical flag", canonical);
    expect_true("roundtrip validates", md_loadout_validate(&dst, NULL, 0) == MD_LOADOUT_OK);
    int systems = 0;
    md_loadout_to_legacy(&dst, NULL, NULL, NULL, NULL, &systems);
    expect_true("boost preserved", (systems & MD_LOADOUT_SYS_BOOST) != 0);
    expect_true("reform preserved", (systems & MD_LOADOUT_SYS_REFORM) != 0);
    remove("saves/riftrun/test_mech.md");
}

int main(void)
{
    test_registry_lookup();
    test_registry_uniqueness();
    test_weapon_attacks();
    test_arm_mount_compat();
    test_support_effects();
    test_obs_archetype_map();
    test_new_build_save_roundtrip();
    test_default_leg_builds();
    test_validation_failures();
    test_deterministic_derivation();
    test_legacy_roundtrip();
    test_starter_from_armory();
    test_save_mech_roundtrip();

    if (g_fails != 0) {
        fprintf(stderr, "%d test(s) failed\n", g_fails);
        return 1;
    }
    printf("all loadout tests passed\n");
    return 0;
}
