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

#endif /* MIRROR_DUEL_COMBAT_H */
