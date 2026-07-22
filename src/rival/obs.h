#ifndef MIRROR_DUEL_OBS_H
#define MIRROR_DUEL_OBS_H

#include "core/types.h"
#include "nn/mlp.h"

/* Observation is always built from `self` fighting `opp` (same layout for
 * recording player demos and rival inference). Features emphasize WHERE the
 * opponent is relative to you — not just that a button was pressed. */

enum {
    MD_BTN_NONE = 0,
    MD_BTN_LIGHT = 1,
    MD_BTN_HEAVY = 2,
    MD_BTN_DASH = 3,
    MD_BTN_BLOCK = 4,
    MD_BTN_FINISHER = 5,
    MD_BTN_HARD_SWAP = 6 /* RF2: panic / commitment Hard-Swap timing */
};

void md_obs_build(const MdFightState *fight, const MdFighter *self, const MdFighter *opp,
                  float out[MD_NN_INPUT]);

/* World-space distance between fighters (XZ). */
float md_obs_fighter_dist(const MdFighter *a, const MdFighter *b);

/* Approx attack reach for filtering demos / sanitizing policy. */
float md_obs_weapon_light_reach(MdWeaponId weapon);
float md_obs_weapon_heavy_reach(MdWeaponId weapon);

int md_obs_encode_move(Vector2 move);
int md_obs_encode_button(const MdIntent *intent);
void md_obs_decode_intent(int move_cls, int btn_cls, MdIntent *out);

#endif /* MIRROR_DUEL_OBS_H */
