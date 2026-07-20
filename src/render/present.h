#ifndef MIRROR_DUEL_PRESENT_H
#define MIRROR_DUEL_PRESENT_H

#include "core/types.h"

/* M5 cinematic beats: stare-down, KO slow-mo, ring-out, rival reform. */

void md_present_reset(MdPresentState *p);
void md_present_begin_staredown(MdFightState *fight);
void md_present_begin_ko(MdFightState *fight, int focus_fighter);
void md_present_begin_ringout(MdFightState *fight, int fallen_fighter);
void md_present_begin_reform(MdFightState *fight);
void md_present_begin_timeup(MdFightState *fight); /* round timer expired → banner */

/* Returns scaled dt for sim (slow-mo). Updates timers / phase transitions. */
float md_present_update(MdFightState *fight, float real_dt);

bool md_present_blocks_gameplay(const MdPresentState *p); /* no player/AI control */
bool md_present_should_hold_round(const MdPresentState *p); /* delay award/reset */

void md_present_request_skip(MdPresentState *p); /* stare / reform / KO / ring-out */

#endif /* MIRROR_DUEL_PRESENT_H */
