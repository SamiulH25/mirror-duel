#ifndef MIRROR_DUEL_ARENA_LIVING_FLOOR_H
#define MIRROR_DUEL_ARENA_LIVING_FLOOR_H

#include "arena/arena_def.h"

/* P14 — Living Floor. When armed, the first KO of a match tears the deck:
 * Classic gains a fresh center hole (r 1.7); Hollow Crown's well widens
 * by +0.6 instead. Other pits stay solid. The lead calls enable when a
 * living-floor bout starts and reset between matches. */

/* Arm/disarm the floor. Enabling clears any tear; disabling clears all. */
void md_arena_livingfloor_enable(bool on);

/* Close the tear (keep armed state) — call between matches. */
void md_arena_livingfloor_reset(void);

/* Feed every KO. The first one after enable/reset opens the floor. */
void md_arena_livingfloor_notify_ko(void);

/* Extra growth for the def hole at the origin (Hollow Crown only).
 * Returns 0.0 while dormant. Collision AND render must add this. */
float md_arena_livingfloor_widen(const MdArenaDef *def);

/* Fresh torn hole (Classic only). Returns false while dormant.
 * Collision AND render must subtract it when true. */
bool md_arena_livingfloor_extra_hole(const MdArenaDef *def, MdArenaHole *out);

/* True once the floor has torn open (any pit). Render uses the rising
 * edge to time its crack-flash; collision never needs this. */
bool md_arena_livingfloor_torn(void);

#endif /* MIRROR_DUEL_ARENA_LIVING_FLOOR_H */
