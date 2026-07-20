#ifndef MIRROR_DUEL_AIM_H
#define MIRROR_DUEL_AIM_H

#include "core/types.h"
#include "fight/input.h"

/* Soft aim toward rival when idle (keyboard) or before attacks. */
void md_aim_update_facing(MdFighter *player, const MdFightState *fight, const MdPlayerInput *input,
                          float dt);

/* Snap facing toward rival on attack start if within assist cone (keyboard). */
void md_aim_assist_on_attack(MdFighter *attacker, const MdFighter *defender, MdAttackKind kind);

/* Player-only melee forgiveness + projectile homing (called from combat). */
float md_aim_melee_forgiveness_radius(const MdFighter *attacker, const MdFighter *defender);
void md_aim_projectile_homing(MdProjectile *proj, const MdFighter *target, float dt);

#endif /* MIRROR_DUEL_AIM_H */
