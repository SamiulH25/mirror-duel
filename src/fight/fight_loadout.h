#ifndef MIRROR_DUEL_FIGHT_LOADOUT_H
#define MIRROR_DUEL_FIGHT_LOADOUT_H

#include "core/types.h"

/* Build default garage loadout for non-Descent modes. */
void md_fight_loadout_default_starter(MdWeaponId primary, MdMechLoadout *out);

/* Apply canonical loadout + derived stats once; sets HP from ap ratio and refills EN. */
void md_fight_apply_mech(MdFighter *f, const MdMechLoadout *loadout, float hp_max_base,
                         float hp_start_frac);

/* Legacy shim: frame / hardpoints / systems_mask → loadout → apply. */
void md_fight_apply_legacy(MdFighter *f, int frame, int hp_l, int hp_r, int systems_mask,
                           float hp_max_base, float hp_start_frac);

/* Sync active weapon id + block strength after Hard-Swap (keeps derived movement). */
void md_fight_sync_weapon(MdFighter *f, MdWeaponId weapon);

void md_fight_refill_en(MdFighter *f);
void md_fight_tick_en(MdFighter *f, float dt);

/* Returns false when dash/boost is refused for insufficient EN. */
bool md_fight_try_consume_dash_en(MdFighter *f);

float md_fight_move_mul(const MdFighter *f);
float md_fight_dash_mul(const MdFighter *f);
float md_fight_accel_mul(const MdFighter *f);
float md_fight_friction_mul(const MdFighter *f);
float md_fight_turn_mul(const MdFighter *f);
float md_fight_attack_crawl_mul(const MdFighter *f);
float md_fight_dash_cooldown_base(const MdFighter *f);

float md_fight_attack_phase_mul(const MdFighter *f);
float md_fight_scale_outgoing_damage(const MdFighter *attacker, float damage);
float md_fight_scale_incoming_damage(const MdFighter *defender, float damage);
float md_fight_scale_knockback(const MdFighter *attacker, const MdFighter *defender, float knockback);
float md_fight_scale_hit_stun(const MdFighter *defender, float hit_stun);

#endif /* MIRROR_DUEL_FIGHT_LOADOUT_H */
