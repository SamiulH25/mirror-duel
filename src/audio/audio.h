#ifndef MIRROR_DUEL_AUDIO_H
#define MIRROR_DUEL_AUDIO_H

#include "core/types.h"
#include <stdbool.h>

/* M5 audio — procedural one-shots + light bed via raylib. */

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

void md_audio_init(void);
void md_audio_shutdown(void);

void md_audio_play(MdSfxId id);
void md_audio_play_hit(bool heavy, bool blocked, bool ember);
void md_audio_set_muted(bool muted);
bool md_audio_is_muted(void);

/* Soft loop bed while fighting (volume 0..1 request; scaled by settings). */
void md_audio_set_bed(float volume);

/* Quieter hub ambience when not in a duel (mutually exclusive with fight bed). */
void md_audio_set_hub_bed(bool active);

/* P8: apply MdSettings volume channels (master/sfx/bed/ui). */
void md_audio_apply_volumes(const MdSettings *s);

#endif /* MIRROR_DUEL_AUDIO_H */
