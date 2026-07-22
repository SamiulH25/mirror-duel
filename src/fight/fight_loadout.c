#include "fight/fight_loadout.h"

#include "loadout/loadout.h"
#include "weapons/weapons.h"

#include <string.h>

static const float MD_EN_BASE_DASH_COST = 24.0f;
static const float MD_EN_RECHARGE_DELAY = 0.30f;
static const float MD_EN_RECHARGE_SCALE = 0.55f;
static const float MD_DASH_COOLDOWN_BASE = 0.7f;
static const float MD_ATTACK_CRAWL_BASE = 0.28f;

void md_fight_loadout_default_starter(MdWeaponId primary, MdMechLoadout *out)
{
    int wpn = (int)primary;
    if (wpn < 0 || wpn >= MD_WEAPON_COUNT) {
        wpn = MD_WEAPON_EMBER_BLADES;
    }
    md_loadout_default_starter(wpn, out);
}

static void md_fight_apply_derived_hp(MdFighter *f, float hp_max_base, float hp_start_frac)
{
    float frac = hp_start_frac > 0.05f ? hp_start_frac : 1.0f;
    if (frac > 1.0f) {
        frac = 1.0f;
    }
    float hp_mul = f->derived.ap / 100.0f;
    if (hp_mul < 0.5f) {
        hp_mul = 0.5f;
    }
    if (hp_mul > 1.5f) {
        hp_mul = 1.5f;
    }
    f->hp_max = hp_max_base * hp_mul;
    f->hp = f->hp_max * frac;
}

void md_fight_apply_mech(MdFighter *f, const MdMechLoadout *loadout, float hp_max_base,
                         float hp_start_frac)
{
    if (f == NULL || loadout == NULL) {
        return;
    }
    f->loadout = *loadout;
    if (md_loadout_derive_stats(loadout, &f->derived) != MD_LOADOUT_OK) {
        md_loadout_default(&f->loadout);
        md_loadout_derive_stats(&f->loadout, &f->derived);
    }
    f->leg_type = f->derived.leg_type;
    f->frame_class = f->derived.frame_class;
    f->loadout_applied = true;
    md_fight_apply_derived_hp(f, hp_max_base, hp_start_frac);
    md_fight_refill_en(f);
    if (f->weapon >= 0 && f->weapon < MD_WEAPON_COUNT) {
        md_fight_sync_weapon(f, f->weapon);
    }
}

void md_fight_apply_legacy(MdFighter *f, int frame, int hp_l, int hp_r, int systems_mask,
                           float hp_max_base, float hp_start_frac)
{
    MdMechLoadout lo;
    md_loadout_from_legacy(frame, hp_l, hp_r, 0, systems_mask, &lo);
    md_fight_apply_mech(f, &lo, hp_max_base, hp_start_frac);
}

void md_fight_sync_weapon(MdFighter *f, MdWeaponId weapon)
{
    if (f == NULL) {
        return;
    }
    const MdWeaponDef *def = md_weapon_def(weapon);
    f->weapon = def->id;
    if (f->loadout_applied) {
        f->block_strength = def->block_strength * f->derived.block_factor_mul;
    } else {
        f->move_speed_mul = def->move_speed_mul;
        f->dash_speed_mul = def->dash_speed_mul;
        f->block_strength = def->block_strength;
    }
    memset(&f->attack, 0, sizeof(f->attack));
}

void md_fight_refill_en(MdFighter *f)
{
    if (f == NULL) {
        return;
    }
    if (f->loadout_applied) {
        f->en_max = f->derived.en_capacity;
        if (f->en_max < 1.0f) {
            f->en_max = 1.0f;
        }
        f->en_current = f->en_max;
    } else {
        f->en_max = 100.0f;
        f->en_current = f->en_max;
    }
    f->en_recharge_delay = 0.0f;
}

void md_fight_tick_en(MdFighter *f, float dt)
{
    if (f == NULL || !f->loadout_applied || dt <= 0.0f) {
        return;
    }
    if (f->en_recharge_delay > 0.0f) {
        f->en_recharge_delay -= dt;
        if (f->en_recharge_delay < 0.0f) {
            f->en_recharge_delay = 0.0f;
        }
        return;
    }
    float headroom = f->derived.en_output - f->derived.en_load * 0.15f;
    if (headroom < 1.0f) {
        headroom = 1.0f;
    }
    float rate = headroom * f->derived.en_recharge * MD_EN_RECHARGE_SCALE;
    f->en_current += rate * dt;
    if (f->en_current > f->en_max) {
        f->en_current = f->en_max;
    }
}

bool md_fight_try_consume_dash_en(MdFighter *f)
{
    if (f == NULL) {
        return false;
    }
    if (!f->loadout_applied) {
        return true;
    }
    float cost = MD_EN_BASE_DASH_COST * f->derived.boost_cost_mul;
    if (f->en_current + 0.001f < cost) {
        return false;
    }
    f->en_current -= cost;
    if (f->en_current < 0.0f) {
        f->en_current = 0.0f;
    }
    float delay = MD_EN_RECHARGE_DELAY / f->derived.boost_recovery_mul;
    if (delay < 0.05f) {
        delay = 0.05f;
    }
    f->en_recharge_delay = delay;
    return true;
}

float md_fight_move_mul(const MdFighter *f)
{
    if (f != NULL && f->loadout_applied) {
        return f->derived.move_speed_mul;
    }
    float mul = (f != NULL) ? f->move_speed_mul : 1.0f;
    return (mul > 0.05f) ? mul : 1.0f;
}

float md_fight_dash_mul(const MdFighter *f)
{
    if (f != NULL && f->loadout_applied) {
        float mul = f->derived.dash_speed_mul;
        if (f->leg_type == MD_LEG_TANK && f->dash_timer > 0.0f) {
            mul *= f->derived.boost_thrust_mul;
        }
        return mul;
    }
    float mul = (f != NULL) ? f->dash_speed_mul : 1.0f;
    return (mul > 0.05f) ? mul : 1.0f;
}

float md_fight_accel_mul(const MdFighter *f)
{
    if (f != NULL && f->loadout_applied) {
        return f->derived.accel_mul;
    }
    return 1.0f;
}

float md_fight_friction_mul(const MdFighter *f)
{
    if (f != NULL && f->loadout_applied) {
        return f->derived.friction_mul;
    }
    return 1.0f;
}

float md_fight_turn_mul(const MdFighter *f)
{
    if (f != NULL && f->loadout_applied) {
        return f->derived.turn_mul;
    }
    return 1.0f;
}

float md_fight_attack_crawl_mul(const MdFighter *f)
{
    if (f != NULL && f->loadout_applied && f->leg_type == MD_LEG_QUADRUPED) {
        float handling = f->derived.weapon_handling_mul;
        float crawl = MD_ATTACK_CRAWL_BASE * handling;
        if (crawl > 0.42f) {
            crawl = 0.42f;
        }
        if (crawl < MD_ATTACK_CRAWL_BASE) {
            crawl = MD_ATTACK_CRAWL_BASE;
        }
        return crawl;
    }
    return MD_ATTACK_CRAWL_BASE;
}

float md_fight_dash_cooldown_base(const MdFighter *f)
{
    float cd = MD_DASH_COOLDOWN_BASE;
    if (f != NULL && f->loadout_applied) {
        cd *= f->derived.dash_cd_mul;
        if (f->leg_type == MD_LEG_REVERSE_JOINT) {
            cd /= f->derived.boost_recovery_mul;
        }
    }
    return cd;
}

float md_fight_attack_phase_mul(const MdFighter *f)
{
    if (f != NULL && f->loadout_applied) {
        float handling = f->derived.weapon_handling_mul;
        if (handling < 0.75f) {
            handling = 0.75f;
        }
        if (handling > 1.35f) {
            handling = 1.35f;
        }
        /* Higher handling = shorter phase times (faster recovery cadence). */
        return 1.0f / handling;
    }
    return 1.0f;
}

float md_fight_scale_outgoing_damage(const MdFighter *attacker, float damage)
{
    if (attacker == NULL || !attacker->loadout_applied || damage <= 0.0f) {
        return damage;
    }
    return damage * (attacker->derived.ap / 100.0f);
}

float md_fight_scale_incoming_damage(const MdFighter *defender, float damage)
{
    if (defender == NULL || !defender->loadout_applied || damage <= 0.0f) {
        return damage;
    }
    float def = defender->derived.defense;
    if (def < 0.25f) {
        def = 0.25f;
    }
    return damage / def;
}

float md_fight_scale_knockback(const MdFighter *attacker, const MdFighter *defender, float knockback)
{
    if (knockback <= 0.0f) {
        return knockback;
    }
    float kb = knockback;
    if (attacker != NULL && attacker->loadout_applied) {
        kb *= attacker->derived.ap / 100.0f;
    }
    if (defender != NULL && defender->loadout_applied) {
        float stab = defender->derived.stability;
        if (stab < 0.5f) {
            stab = 0.5f;
        }
        kb /= stab;
    }
    return kb;
}

float md_fight_scale_hit_stun(const MdFighter *defender, float hit_stun)
{
    if (defender == NULL || !defender->loadout_applied || hit_stun <= 0.0f) {
        return hit_stun;
    }
    float stab = defender->derived.stability;
    if (stab < 0.5f) {
        stab = 0.5f;
    }
    return hit_stun / stab;
}
