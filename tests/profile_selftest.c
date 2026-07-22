/* Headless profile / blueprint / salvage unit tests (no raylib). */

#include "core/types.h"
#include "loadout/loadout.h"
#include "loadout/loadout_profile.h"
#include "parts/parts.h"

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

static void test_starter_ownership(void)
{
    MdProfile p;
    memset(&p, 0, sizeof(p));
    md_profile_blueprint_init_starter(&p);
    expect_true("owns biped", md_profile_owns_part(&p, MD_PART_LEGS_BIPED));
    expect_true("owns reverse", md_profile_owns_part(&p, MD_PART_LEGS_REVERSE));
    expect_true("owns quad", md_profile_owns_part(&p, MD_PART_LEGS_QUAD));
    expect_true("owns tank", md_profile_owns_part(&p, MD_PART_LEGS_TANK));
    expect_true("owns blades L", md_profile_owns_part(&p, MD_PART_WPN_BLADES_L));
    expect_true("not heavy arms starter", !md_profile_owns_part(&p, MD_PART_ARMS_HEAVY));
    expect_true("not missile starter", !md_profile_owns_part(&p, MD_PART_WPN_MISSILE_L));

    const MdLegType legs[] = {MD_LEG_BIPED, MD_LEG_REVERSE_JOINT, MD_LEG_QUADRUPED, MD_LEG_TANK};
    for (int i = 0; i < 4; ++i) {
        MdMechLoadout lo;
        md_loadout_default_leg_build(legs[i], &lo);
        md_profile_clamp_garage_build(&p, &lo);
        char label[64];
        snprintf(label, sizeof(label), "starter leg build %d valid", i);
        expect_true(label, md_loadout_validate(&lo, NULL, 0) == MD_LOADOUT_OK);
    }
}

static void test_unlock_and_unknown(void)
{
    MdProfile p;
    memset(&p, 0, sizeof(p));
    md_profile_blueprint_init_starter(&p);
    expect_true("unlock new", md_profile_unlock_part(&p, MD_PART_ARMS_HEAVY));
    expect_true("owns after unlock", md_profile_owns_part(&p, MD_PART_ARMS_HEAVY));
    expect_true("dup unlock rejected", !md_profile_unlock_part(&p, MD_PART_ARMS_HEAVY));

    MdMechLoadout lo = p.garage_loadout;
    lo.slot[MD_PART_SLOT_ARMS] = 99999u;
    md_profile_clamp_garage_build(&p, &lo);
    expect_true("unknown clamped", md_part_id_valid(lo.slot[MD_PART_SLOT_ARMS]));
    expect_true("clamp validates", md_loadout_validate(&lo, NULL, 0) == MD_LOADOUT_OK);
}

static void test_garage_roundtrip(void)
{
    MdProfile p;
    memset(&p, 0, sizeof(p));
    md_profile_blueprint_init_starter(&p);
    MdMechLoadout src;
    md_loadout_default_leg_build(MD_LEG_TANK, &src);
    expect_true("save garage", md_profile_save_garage_loadout(&p, &src));
    MdMechLoadout dst;
    md_profile_load_garage_loadout(&p, &dst);
    expect_true("tank legs preserved", dst.slot[MD_PART_SLOT_LEGS] == MD_PART_LEGS_TANK);
    expect_true("garage validates", md_loadout_validate(&dst, NULL, 0) == MD_LOADOUT_OK);
}

static void test_invalid_fallback(void)
{
    MdProfile p;
    memset(&p, 0, sizeof(p));
    md_profile_blueprint_init_starter(&p);
    MdMechLoadout bad;
    md_loadout_default(&bad);
    bad.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_HEAVY;
    bad.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_MISSILE_L;
    bad.slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_CANNON_R;
    md_profile_clamp_garage_build(&p, &bad);
    expect_true("invalid build clamped valid",
                md_loadout_validate(&bad, NULL, 0) == MD_LOADOUT_OK);
}

static void test_salvage_track_logic(void)
{
    MdProfile p;
    memset(&p, 0, sizeof(p));
    md_profile_blueprint_init_starter(&p);
    expect_true("scatter not owned", !md_profile_owns_part(&p, MD_PART_WPN_SCATTER_L));
    md_profile_unlock_part(&p, MD_PART_WPN_SCATTER_L);
    expect_true("scatter owned after file", md_profile_owns_part(&p, MD_PART_WPN_SCATTER_L));
}

static void test_enumerate_compatible(void)
{
    MdProfile p;
    memset(&p, 0, sizeof(p));
    md_profile_blueprint_init_starter(&p);
    MdMechLoadout draft;
    md_loadout_default(&draft);
    MdPartId out[32];
    int n = md_profile_enumerate_owned_compatible(&p, MD_PART_SLOT_LEGS, &draft, out, 32);
    expect_true("four leg choices", n == 4);
}

static void test_blueprint_unlock_once(void)
{
    MdProfile p;
    memset(&p, 0, sizeof(p));
    md_profile_blueprint_init_starter(&p);
    expect_true("first unlock", md_profile_unlock_part(&p, MD_PART_WPN_SCATTER_L));
    expect_true("owned after file", md_profile_owns_part(&p, MD_PART_WPN_SCATTER_L));
    expect_true("dup unlock blocked", !md_profile_unlock_part(&p, MD_PART_WPN_SCATTER_L));
    int before = p.blueprint_count;
    expect_true("blueprint added", md_profile_unlock_part(&p, MD_PART_WPN_PILE_L));
    expect_true("blueprint count incremented", p.blueprint_count == before + 1);
}

int main(void)
{
    test_starter_ownership();
    test_unlock_and_unknown();
    test_garage_roundtrip();
    test_invalid_fallback();
    test_salvage_track_logic();
    test_enumerate_compatible();
    test_blueprint_unlock_once();

    if (g_fails != 0) {
        fprintf(stderr, "%d test(s) failed\n", g_fails);
        return 1;
    }
    printf("all profile tests passed\n");
    return 0;
}
