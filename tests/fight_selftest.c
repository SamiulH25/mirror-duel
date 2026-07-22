/* Headless combat integration tests — loadout-derived movement, EN, parity. */

#include "fight/fight_loadout.h"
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

static void expect_near(const char *name, float a, float b, float eps)
{
    if (fabsf(a - b) > eps) {
        fprintf(stderr, "FAIL: %s (got %.4f want %.4f)\n", name, a, b);
        g_fails += 1;
    } else {
        printf("ok: %s\n", name);
    }
}

static MdDerivedStats derive_leg(MdLegType leg)
{
    MdMechLoadout lo;
    MdDerivedStats stats;
    md_loadout_default_leg_build(leg, &lo);
    md_loadout_derive_stats(&lo, &stats);
    return stats;
}

static void test_leg_ordering(void)
{
    MdDerivedStats biped = derive_leg(MD_LEG_BIPED);
    MdDerivedStats reverse = derive_leg(MD_LEG_REVERSE_JOINT);
    MdDerivedStats quad = derive_leg(MD_LEG_QUADRUPED);
    MdDerivedStats tank = derive_leg(MD_LEG_TANK);

    expect_true("reverse faster accel than biped", reverse.accel_mul > biped.accel_mul);
    expect_true("reverse faster dash than biped", reverse.dash_speed_mul > biped.dash_speed_mul);
    expect_true("reverse lower stability", reverse.stability < biped.stability);
    expect_true("quad higher stability than biped", quad.stability > biped.stability);
    expect_true("quad slower turn than biped", quad.turn_mul < biped.turn_mul);
    expect_true("quad better handling", quad.weapon_handling_mul > biped.weapon_handling_mul);
    expect_true("tank highest stability", tank.stability > quad.stability);
    expect_true("tank slowest turn", tank.turn_mul < quad.turn_mul);
    expect_true("tank highest friction", tank.friction_mul > biped.friction_mul);
    expect_true("tank surge thrust", tank.boost_thrust_mul > biped.boost_thrust_mul);
}

static void test_en_economy(void)
{
    MdFighter f;
    MdMechLoadout lo;
    md_loadout_default(&lo);
    memset(&f, 0, sizeof(f));
    md_fight_apply_mech(&f, &lo, 100.0f, 1.0f);

    float full = f.en_current;
    expect_true("starts full", full > 50.0f);
    expect_true("dash consumes", md_fight_try_consume_dash_en(&f));
    expect_true("en reduced", f.en_current < full);
    expect_true("recharge delay armed", f.en_recharge_delay > 0.0f);

    float before = f.en_current;
    md_fight_tick_en(&f, 0.05f);
    expect_near("no recharge during delay", f.en_current, before, 0.001f);

    f.en_recharge_delay = 0.0f;
    md_fight_tick_en(&f, 1.0f);
    expect_true("recharges after delay", f.en_current > before);

    f.en_current = 1.0f;
    expect_true("refuse when empty", !md_fight_try_consume_dash_en(&f));
}

static void test_round_refill(void)
{
    MdFighter f;
    MdMechLoadout lo;
    md_loadout_default(&lo);
    memset(&f, 0, sizeof(f));
    md_fight_apply_mech(&f, &lo, 100.0f, 1.0f);
    md_fight_try_consume_dash_en(&f);
    md_fight_refill_en(&f);
    expect_near("refill restores max", f.en_current, f.en_max, 0.001f);
    expect_near("delay cleared", f.en_recharge_delay, 0.0f, 0.001f);
}

static void test_legacy_default(void)
{
    MdFighter f;
    memset(&f, 0, sizeof(f));
    md_fight_apply_legacy(&f, MD_LOADOUT_FRAME_MID, MD_PART_WPN_EMBER_BLADES,
                          MD_PART_WPN_MERCURY_SHIELD, MD_LOADOUT_SYS_NONE, 100.0f, 1.0f);
    expect_true("legacy applied", f.loadout_applied);
    expect_true("mid frame", f.frame_class == MD_PART_FRAME_MID);
    expect_true("biped default legs", f.leg_type == MD_LEG_BIPED);
    expect_near("mid hp", f.hp_max, 100.0f, 0.5f);
}

static void test_prime_parity_custom(void)
{
    MdMechLoadout lo;
    md_loadout_default(&lo);
    lo.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_HEAVY;
    lo.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_CANNON_L;
    lo.slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_PILE_R;
    lo.slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_REACTIVE;

    MdFighter player;
    MdFighter rival;
    memset(&player, 0, sizeof(player));
    memset(&rival, 0, sizeof(rival));
    md_fight_apply_mech(&player, &lo, 100.0f, 1.0f);
    md_fight_apply_mech(&rival, &lo, 100.0f, 1.0f);

    expect_near("custom ap parity", player.derived.ap, rival.derived.ap, 0.001f);
    expect_near("custom handling parity", player.derived.weapon_handling_mul,
                rival.derived.weapon_handling_mul, 0.001f);
    expect_near("custom block parity", player.derived.block_factor_mul, rival.derived.block_factor_mul,
                0.001f);
    expect_near("custom en parity", player.en_max, rival.en_max, 0.001f);
}

static void test_handling_phase_mul(void)
{
    MdFighter fast;
    MdFighter slow;
    MdMechLoadout lo_fast;
    MdMechLoadout lo_slow;
    md_loadout_default(&lo_fast);
    md_loadout_default(&lo_slow);
    lo_fast.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_RESPONSE;
    lo_fast.slot[MD_PART_SLOT_SUPPORT] = MD_PART_SUPPORT_AMMO;
    lo_slow.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_STANDARD;
    memset(&fast, 0, sizeof(fast));
    memset(&slow, 0, sizeof(slow));
    md_fight_apply_mech(&fast, &lo_fast, 100.0f, 1.0f);
    md_fight_apply_mech(&slow, &lo_slow, 100.0f, 1.0f);
    expect_true("ammo build faster phases",
                md_fight_attack_phase_mul(&fast) < md_fight_attack_phase_mul(&slow));
}

static void test_prime_parity(void)
{
    MdMechLoadout lo;
    md_loadout_from_legacy(MD_LOADOUT_FRAME_HEAVY, MD_PART_WPN_CINDER_BOW, MD_PART_WPN_MERCURY_SHIELD,
                           MD_LOADOUT_HP_LEFT, MD_LOADOUT_SYS_BOOST, &lo);

    MdFighter player;
    MdFighter rival;
    memset(&player, 0, sizeof(player));
    memset(&rival, 0, sizeof(rival));
    md_fight_apply_mech(&player, &lo, 100.0f, 1.0f);
    md_fight_apply_mech(&rival, &lo, 100.0f, 1.0f);

    expect_near("ap parity", player.derived.ap, rival.derived.ap, 0.001f);
    expect_near("move parity", player.derived.move_speed_mul, rival.derived.move_speed_mul, 0.001f);
    expect_near("en max parity", player.en_max, rival.en_max, 0.001f);
    expect_near("hp parity", player.hp_max, rival.hp_max, 0.001f);
    expect_true("leg parity", player.leg_type == rival.leg_type);
}

static void test_prime_full_slot_parity(void)
{
    MdMechLoadout lo;
    md_loadout_default(&lo);
    lo.slot[MD_PART_SLOT_ARMS] = MD_PART_ARMS_HEAVY;
    lo.slot[MD_PART_SLOT_WEAPON_LEFT] = MD_PART_WPN_MISSILE_L;
    lo.slot[MD_PART_SLOT_WEAPON_RIGHT] = MD_PART_WPN_CANNON_R;
    lo.slot[MD_PART_SLOT_FCS] = MD_PART_FCS_HEAT_SINK;
    lo.active_hardpoint = MD_LOADOUT_HP_RIGHT;
    expect_true("full build validates", md_loadout_validate(&lo, NULL, 0) == MD_LOADOUT_OK);

    MdFighter player;
    MdFighter rival;
    memset(&player, 0, sizeof(player));
    memset(&rival, 0, sizeof(rival));
    md_fight_apply_mech(&player, &lo, 100.0f, 1.0f);
    md_fight_apply_mech(&rival, &lo, 100.0f, 1.0f);

    expect_near("full ap parity", player.derived.ap, rival.derived.ap, 0.001f);
    expect_near("full def parity", player.derived.defense, rival.derived.defense, 0.001f);
    expect_near("full stab parity", player.derived.stability, rival.derived.stability, 0.001f);
    expect_near("full mass parity", player.derived.total_mass, rival.derived.total_mass, 0.001f);
    expect_near("full en cap parity", player.en_max, rival.en_max, 0.001f);
    expect_near("full turn parity", player.derived.turn_mul, rival.derived.turn_mul, 0.001f);
    expect_near("full friction parity", player.derived.friction_mul, rival.derived.friction_mul,
                0.001f);
    expect_true("full leg parity", player.leg_type == rival.leg_type);
    expect_true("full frame parity", player.frame_class == rival.frame_class);
    expect_true("full loadout slot parity",
                memcmp(player.loadout.slot, rival.loadout.slot, sizeof(player.loadout.slot)) == 0);
}

static void test_boost_coil_dash_cd(void)
{
    MdMechLoadout lo;
    md_loadout_default(&lo);
    lo.slot[MD_PART_SLOT_GENERATOR] = MD_PART_GEN_BOOST_COIL;
    MdDerivedStats stats;
    md_loadout_derive_stats(&lo, &stats);
    expect_near("boost coil dash cd", stats.dash_cd_mul, 0.70f, 0.001f);

    MdFighter f;
    memset(&f, 0, sizeof(f));
    md_fight_apply_mech(&f, &lo, 100.0f, 1.0f);
    expect_near("fight dash cd from parts", md_fight_dash_cooldown_base(&f), 0.70f * 0.7f, 0.02f);
}

static void test_damage_scaling(void)
{
    MdFighter light;
    MdFighter heavy;
    MdFighter tank;
    MdMechLoadout lo_l;
    MdMechLoadout lo_h;
    MdMechLoadout lo_t;
    md_loadout_from_legacy(MD_LOADOUT_FRAME_LIGHT, MD_PART_WPN_EMBER_BLADES,
                           MD_PART_WPN_MERCURY_SHIELD, MD_LOADOUT_HP_LEFT, MD_LOADOUT_SYS_NONE,
                           &lo_l);
    md_loadout_from_legacy(MD_LOADOUT_FRAME_HEAVY, MD_PART_WPN_EMBER_BLADES,
                           MD_PART_WPN_MERCURY_SHIELD, MD_LOADOUT_HP_LEFT, MD_LOADOUT_SYS_NONE,
                           &lo_h);
    md_loadout_default_leg_build(MD_LEG_TANK, &lo_t);
    memset(&light, 0, sizeof(light));
    memset(&heavy, 0, sizeof(heavy));
    memset(&tank, 0, sizeof(tank));
    md_fight_apply_mech(&light, &lo_l, 100.0f, 1.0f);
    md_fight_apply_mech(&heavy, &lo_h, 100.0f, 1.0f);
    md_fight_apply_mech(&tank, &lo_t, 100.0f, 1.0f);

    float raw = 10.0f;
    float out_light = md_fight_scale_outgoing_damage(&light, raw);
    float out_heavy = md_fight_scale_outgoing_damage(&heavy, raw);
    expect_true("heavy hits harder", out_heavy > out_light);

    float kb_biped = md_fight_scale_knockback(&heavy, &light, raw);
    float kb_tank = md_fight_scale_knockback(&heavy, &tank, raw);
    expect_true("tank stability reduces knockback", kb_tank < kb_biped);

    float in_tank = md_fight_scale_incoming_damage(&tank, raw);
    float in_biped = md_fight_scale_incoming_damage(&light, raw);
    expect_true("tank defense reduces damage", in_tank < in_biped);
}

int main(void)
{
    test_leg_ordering();
    test_en_economy();
    test_round_refill();
    test_legacy_default();
    test_prime_parity();
    test_prime_parity_custom();
    test_prime_full_slot_parity();
    test_boost_coil_dash_cd();
    test_handling_phase_mul();
    test_damage_scaling();

    if (g_fails != 0) {
        fprintf(stderr, "%d test(s) failed\n", g_fails);
        return 1;
    }
    printf("all fight tests passed\n");
    return 0;
}
