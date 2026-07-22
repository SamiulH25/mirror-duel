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
    MD_SFX_RADIO, /* RF7: short Corps radio chirp / static */
    MD_SFX_COUNT
} MdSfxId;

/* Scene playlist — one unique composition per major surface.
 * Enum / file IDs stay stable; Redline feeling names live in docs/RF_PHASES.md (S5).
 * Quick map: HUB→Bay 7 · RIFT_LOBBY→brief · RIFT_FIGHT→descent · RIFT_DRAFT→field strip. */
typedef enum MdMusicId {
    MD_MUSIC_NONE = 0,
    MD_MUSIC_BOOT,           /* Corps seal / cold boot */
    MD_MUSIC_HUB,            /* Bay 7 muddy hangar brief */
    MD_MUSIC_ARMORY,         /* hardpoint issue bay */
    MD_MUSIC_TRIALS,         /* deferred gym (file kept) */
    MD_MUSIC_RIFT_LOBBY,     /* Descent brief / sortie lobby */
    MD_MUSIC_RIFT_DRAFT,     /* Field-Strip / Bay draft */
    MD_MUSIC_FIGHT,          /* deferred Hub duel bed */
    MD_MUSIC_FIGHT_FACET,    /* deferred scar invite */
    MD_MUSIC_FIGHT_PRACTICE, /* deferred practice */
    MD_MUSIC_FIGHT_PAST,     /* deferred Dropped Kit */
    MD_MUSIC_RIFT_FIGHT,     /* Descent contact floors (surplus→lab) */
    MD_MUSIC_RESULTS,        /* after-action terminal */
    MD_MUSIC_PAUSE,          /* Abort Sortie overlay */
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

/* Pick playlist id from current scene + fight flags. */
MdMusicId md_audio_pick_music(const MdGame *game);

/* P8: apply MdSettings volume channels (master/sfx/bed/ui). */
void md_audio_apply_volumes(const MdSettings *s);

#endif /* MIRROR_DUEL_AUDIO_H */
