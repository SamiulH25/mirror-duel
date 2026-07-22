#ifndef MIRROR_DUEL_FIGHT_H
#define MIRROR_DUEL_FIGHT_H

#include "core/types.h"

void md_fight_init(MdFightState *fight);
void md_fight_reset_round(MdFightState *fight);
void md_fight_reset_match(MdFightState *fight);
void md_fight_set_mech_loadout(MdFightState *fight, MdFighterId id, const MdMechLoadout *loadout);
void md_fight_apply_intent(MdFightState *fight, MdFighter *f, const MdIntent *intent, float dt);
void md_fight_update(MdFightState *fight, float dt, const Camera3D *camera);
MdIntent md_intent_idle(void);

#endif /* MIRROR_DUEL_FIGHT_H */
