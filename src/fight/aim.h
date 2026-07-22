#ifndef MIRROR_DUEL_AIM_H
#define MIRROR_DUEL_AIM_H

#include "core/types.h"
#include "fight/input.h"

/* Twin-stick: mouse / right-stick aim wins; else face move; else soft idle track.
 * Rival gets a full facing snap when committing an attack / bow charge. */
void md_aim_update_facing(MdFighter *player, const MdFightState *fight, const MdPlayerInput *input,
                          float dt);

/* Snap facing toward defender on attack start.
 * rival_snap01: 1 = hard lock (Hub); <1 = style copy (Descent fidelity fairness).
 * Player path ignores rival_snap01 (soft cone). */
void md_aim_assist_on_attack_frac(MdFighter *attacker, const MdFighter *defender, MdAttackKind kind,
                                  float rival_snap01);
void md_aim_assist_on_attack(MdFighter *attacker, const MdFighter *defender, MdAttackKind kind);

/* Melee forgiveness is player-only; projectile homing applies to both (rival weaker). */
float md_aim_melee_forgiveness_radius(const MdFighter *attacker, const MdFighter *defender);
void md_aim_projectile_homing(MdProjectile *proj, const MdFighter *target, float dt);

#endif /* MIRROR_DUEL_AIM_H */
