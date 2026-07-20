#ifndef MIRROR_DUEL_SETTINGS_H
#define MIRROR_DUEL_SETTINGS_H

#include "core/types.h"

#define MD_SETTINGS_PATH "saves/settings.cfg"

/* Windowed design resolution; fullscreen uses the monitor's native mode. */
#define MD_WINDOWED_WIDTH 1280
#define MD_WINDOWED_HEIGHT 720

void md_settings_init_defaults(MdSettings *s);
bool md_settings_load(MdSettings *s);
bool md_settings_save(const MdSettings *s);
void md_settings_apply_display(const MdSettings *s);
int md_settings_rounds_to_win(const MdSettings *s);
float md_settings_hp_max(const MdSettings *s);

/* Push match defaults onto a fight (rounds / hp / timer). Safe to call before reset. */
void md_settings_apply_to_fight(const MdSettings *s, MdFightState *fight);

#endif /* MIRROR_DUEL_SETTINGS_H */
