/* Headless mech assembly helper tests (no raylib). */

#include "render/mech_assembly.h"
#include "loadout/loadout.h"
#include "parts/parts.h"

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

static void expect_str(const char *name, const char *got, const char *want)
{
    if (got == NULL || want == NULL || strcmp(got, want) != 0) {
        fprintf(stderr, "FAIL: %s (got '%s' want '%s')\n", name, got != NULL ? got : "(null)",
                want != NULL ? want : "(null)");
        g_fails += 1;
    } else {
        printf("ok: %s\n", name);
    }
}

static void test_leg_names(void)
{
    expect_str("biped label", md_mech_leg_architecture_name(MD_LEG_BIPED), "BIPED WALKER");
    expect_str("reverse label", md_mech_leg_architecture_name(MD_LEG_REVERSE_JOINT),
               "REVERSE-JOINT");
    expect_str("quad label", md_mech_leg_architecture_name(MD_LEG_QUADRUPED), "QUADRUPED");
    expect_str("tank label", md_mech_leg_architecture_name(MD_LEG_TANK), "TREAD HULL");
}

static void test_visual_profiles(void)
{
    expect_str("head profile", md_mech_visual_profile(MD_PART_HEAD_SCANNER), "head_scanner");
    expect_str("tank legs profile", md_mech_visual_profile(MD_PART_LEGS_TANK), "legs_tank");
    expect_str("pile driver profile", md_mech_visual_profile(MD_PART_WPN_PILE_L), "wpn_pile");
}

static void test_weapon_link(void)
{
    expect_true("blades link", md_mech_weapon_from_part(MD_PART_WPN_BLADES_L) == MD_PART_WPN_EMBER_BLADES);
    expect_true("cannon link", md_mech_weapon_from_part(MD_PART_WPN_CANNON_R) == MD_PART_WPN_AUTOCANNON);
    expect_true("invalid link", md_mech_weapon_from_part(MD_PART_HEAD_SCANNER) < 0);
}

static void test_core_vis(void)
{
    MdMechCoreVis light;
    MdMechCoreVis heavy;
    md_mech_core_vis_from_profile("core_light", &light);
    md_mech_core_vis_from_profile("core_heavy", &heavy);
    expect_true("heavy wider than light", heavy.torso_w > light.torso_w);
    expect_true("heavy taller than light", heavy.torso_h > light.torso_h);
}

static void test_mount_xform(void)
{
    MdMechMountXform mx;
    expect_true("mount ok",
                md_mech_mount_xform(MD_PART_ARMS_HEAVY, true, 0.6f, 2.2f, 0.0f, 0.0f, 0.0f, 1.0f,
                                    0.0f, -1.0f, 0.0f, true, false, 0.0f, &mx));
    expect_true("left hand flagged", mx.left_hand);
    expect_true("heavy rails longer", mx.rail_len > 0.30f);

    MdMechMountXform stowed;
    md_mech_mount_xform(MD_PART_ARMS_STANDARD, false, 0.6f, 2.2f, 1.0f, 2.0f, 0.0f, 0.0f, 1.0f, 1.0f,
                        0.0f, false, true, 0.0f, &stowed);
    expect_true("stowed dims", stowed.dim_mul < 1.0f);

    MdMechMountXform open;
    md_mech_mount_xform(MD_PART_ARMS_STANDARD, true, 0.6f, 2.2f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f,
                        -1.0f, 0.0f, true, false, 1.0f, &open);
    expect_true("hard swap spreads mount", fabsf(open.mount_x - mx.mount_x) > 0.01f);
}

static void test_gait_phase(void)
{
    float p0 = md_mech_gait_phase(0.0f, 1.0f);
    float p1 = md_mech_gait_phase(0.5f, 1.0f);
    expect_true("phase in range", p0 >= 0.0f && p0 < 1.0f);
    expect_true("phase advances", p1 != p0);
}

int main(void)
{
    test_leg_names();
    test_visual_profiles();
    test_weapon_link();
    test_core_vis();
    test_mount_xform();
    test_gait_phase();
    if (g_fails != 0) {
        fprintf(stderr, "%d test(s) failed\n", g_fails);
        return 1;
    }
    printf("mech_render_selftest: all passed\n");
    return 0;
}
