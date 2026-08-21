#ifndef MIRROR_DUEL_COMBAT_H
#define MIRROR_DUEL_COMBAT_H

#include "core/types.h"

void md_combat_try_start_attack(MdFightState *fight, MdFighter *f, MdAttackKind kind);
void md_combat_update_attack(MdFightState *fight, MdFighter *f, float dt);
void md_combat_resolve_hits(MdFightState *fight);
void md_combat_update_projectiles(MdFightState *fight, float dt);
void md_combat_push_vfx(MdFightState *fight, MdVfxKind kind, Vector3 pos, Vector3 dir,
                        float strength, bool ember);
void md_combat_update_vfx(MdFightState *fight, float dt);
void md_combat_add_meter(MdFighter *f, float amount);

bool md_combat_get_active_hitbox(const MdFighter *f, Vector3 *out_center, float *out_radius);

/* P14 — Mind Games / daily-modifier hooks (fight module internal). */
/* Twin Meter (daily_mod 2): finisher-meter gain doubles. */
float md_combat_meter_gain(const MdFightState *fight, float amount);
/* True while a HEAVY is still winding up past `frac` (0..1) of its charge/startup. */
bool md_combat_heavy_charging_past(const MdFighter *f, float frac);
/* True while an attack sits inside the FIRST `frac` (0..1) of its STARTUP. */
bool md_combat_startup_in_first(const MdFighter *f, float frac);

#endif /* MIRROR_DUEL_COMBAT_H */
