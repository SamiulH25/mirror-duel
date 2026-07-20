#ifndef MIRROR_DUEL_GAME_H
#define MIRROR_DUEL_GAME_H

#include "types.h"

void md_game_init(MdGame *game);
void md_game_shutdown(MdGame *game);
void md_game_fixed_update(MdGame *game, float dt);
void md_game_render(const MdGame *game);
void md_game_handle_input(MdGame *game);

/* P12: start Facet Fusion gauntlet (needs ≥2 owned facets). Returns false if unavailable. */
bool md_game_begin_fusion(MdGame *game);

#endif /* MIRROR_DUEL_GAME_H */
