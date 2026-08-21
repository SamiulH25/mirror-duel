#ifndef MIRROR_DUEL_AUDIO_H
#define MIRROR_DUEL_AUDIO_H

#include "core/types.h"
#include <stdbool.h>

/* Procedural SFX one-shots + scene playlist Music streams (OGG). */

typedef enum MdSfxId {
    MD_SFX_HIT_LIGHT = 0,
    MD_SFX_HIT_HEAVY,
    MD_SFX_BLOCK,
    MD_SFX_DASH,
    MD_SFX_SWING,
    MD_SFX_KO,
    MD_SFX_RINGOUT,
    MD_SFX_UI_CONFIRM,
    MD_SFX_UI_MOVE,
    MD_SFX_REFORM,
    MD_SFX_VICTORY,
    MD_SFX_SPLASH,
    MD_SFX_CRYSTALLIZE,
    MD_SFX_COUNT
} MdSfxId;

/* Scene playlist — one unique composition per major surface. */
typedef enum MdMusicId {
    MD_MUSIC_NONE = 0,
    MD_MUSIC_BOOT,
    MD_MUSIC_HUB,
    MD_MUSIC_ARMORY,
    MD_MUSIC_TRIALS,
    MD_MUSIC_RIFT_LOBBY,
    MD_MUSIC_RIFT_DRAFT,
    MD_MUSIC_FIGHT,
    MD_MUSIC_FIGHT_FACET,
    MD_MUSIC_FIGHT_PRACTICE,
    MD_MUSIC_FIGHT_PAST,
    MD_MUSIC_RIFT_FIGHT,
    MD_MUSIC_RESULTS,
    MD_MUSIC_PAUSE,
    MD_MUSIC_COUNT
} MdMusicId;

void md_audio_init(void);
void md_audio_shutdown(void);

/* Call every frame so Music streams keep playing. */
void md_audio_update(void);

void md_audio_play(MdSfxId id);
void md_audio_play_hit(bool heavy, bool blocked, bool ember);
void md_audio_set_muted(bool muted);
bool md_audio_is_muted(void);

/* Switch scene playlist track (crossfade). MD_MUSIC_NONE stops music. */
void md_audio_set_music(MdMusicId id);

/* Duck the music bed only — hits and UI stay full. Ramps run smoothly in
 * md_audio_update over fade_s (<= 0 snaps). Ducked target gain is 0;
 * md_audio_unduck restores the normal bed level. */
void md_audio_duck(float fade_s);
void md_audio_unduck(float fade_s);

/* Pick playlist id from current scene + fight flags. */
MdMusicId md_audio_pick_music(const MdGame *game);

/* P8: apply MdSettings volume channels (master/sfx/bed/ui). */
void md_audio_apply_volumes(const MdSettings *s);

#endif /* MIRROR_DUEL_AUDIO_H */
