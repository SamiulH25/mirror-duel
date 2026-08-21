#ifndef MIRROR_DUEL_DAILY_H
#define MIRROR_DUEL_DAILY_H

#include "core/types.h"

#include <stdbool.h>
#include <stdint.h>

/* P14 daily rite — one modifier per calendar day, derived from the date.
 * mod 1 lowgrav-dash · 2 twin-meter · 3 hush · 4 livingfloor · 5 mirrored-spawn */

uint32_t md_daily_today_yyyymmdd(void); /* local calendar day, 0 on failure */

void md_daily_boot_roll(MdProfile *p); /* call once at boot; marks today rolled */
int md_daily_modifier(const MdProfile *p); /* 1..5, or 0 on a stale day */
const char *md_daily_name(int mod);        /* diegetic label, "" when none */

/* Stamp the day's modifier onto a fight about to begin. */
void md_daily_apply(const MdProfile *p, MdFightState *f);

/* First result of a fresh day: win -> streak++, loss -> streak = 1.
 * Same-day replays leave the streak alone. */
void md_daily_record_result(MdProfile *p, bool player_won);

#endif /* MIRROR_DUEL_DAILY_H */
