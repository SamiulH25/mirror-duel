#include "audio/audio.h"

#include "raylib.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MD_AUDIO_SR 22050
#define MD_PI 3.14159265358979323846f
#define MD_MUSIC_FADE_SEC 0.35f
#define MD_MUSIC_TARGET_VOL 0.80f

static Sound s_sfx[MD_SFX_COUNT];
static bool s_ready;
static bool s_muted;
static float s_vol_master = 1.0f;
static float s_vol_sfx = 1.0f;
static float s_vol_bed = 1.0f;
static float s_vol_ui = 1.0f;

static Music s_music;
static bool s_music_loaded;
static MdMusicId s_music_id = MD_MUSIC_NONE;
static MdMusicId s_music_want = MD_MUSIC_NONE;
static float s_music_fade;      /* 0..1 volume scale during crossfade */
static int s_music_fade_dir;    /* -1 out, 0 hold, +1 in */
static char s_music_path[512];

/* File IDs unchanged — feeling rename only (see docs/RF_PHASES.md S5). */
static const char *md_music_filename(MdMusicId id)
{
    switch (id) {
    case MD_MUSIC_BOOT:
        return "boot.ogg"; /* Corps seal / cold boot */
    case MD_MUSIC_HUB:
        return "hub.ogg"; /* Bay 7 muddy hangar */
    case MD_MUSIC_ARMORY:
        return "armory.ogg"; /* hardpoint issue bay */
    case MD_MUSIC_TRIALS:
        return "trials.ogg"; /* deferred gym */
    case MD_MUSIC_RIFT_LOBBY:
        return "rift_lobby.ogg"; /* Descent brief / sortie lobby */
    case MD_MUSIC_RIFT_DRAFT:
        return "rift_draft.ogg"; /* Field-Strip / Bay draft */
    case MD_MUSIC_FIGHT:
        return "fight.ogg"; /* deferred Hub duel */
    case MD_MUSIC_FIGHT_FACET:
        return "fight_facet.ogg"; /* deferred scar invite */
    case MD_MUSIC_FIGHT_PRACTICE:
        return "fight_practice.ogg"; /* deferred practice */
    case MD_MUSIC_FIGHT_PAST:
        return "fight_past.ogg"; /* deferred Dropped Kit */
    case MD_MUSIC_RIFT_FIGHT:
        return "rift_fight.ogg"; /* Descent floors surplus→lab */
    case MD_MUSIC_RESULTS:
        return "results.ogg"; /* after-action terminal */
    case MD_MUSIC_PAUSE:
        return "pause.ogg"; /* Abort Sortie overlay */
    default:
        return NULL;
    }
}

static bool md_audio_is_ui(MdSfxId id)
{
    return id == MD_SFX_UI_CONFIRM || id == MD_SFX_UI_MOVE;
}

static float md_clampf(float v, float lo, float hi)
{
    if (v < lo) {
        return lo;
    }
    if (v > hi) {
        return hi;
    }
    return v;
}

static float md_music_out_volume(void)
{
    if (s_muted) {
        return 0.0f;
    }
    return s_vol_master * s_vol_bed * MD_MUSIC_TARGET_VOL * s_music_fade;
}

static void md_audio_apply_mute_volumes(void)
{
    if (!s_ready) {
        return;
    }
    float master = s_muted ? 0.0f : s_vol_master;
    for (int i = 0; i < MD_SFX_COUNT; ++i) {
        float ch = md_audio_is_ui((MdSfxId)i) ? s_vol_ui : s_vol_sfx;
        SetSoundVolume(s_sfx[i], master * ch);
    }
    if (s_music_loaded) {
        SetMusicVolume(s_music, md_music_out_volume());
    }
}

static short md_to_s16(float sample)
{
    sample = md_clampf(sample, -1.0f, 1.0f);
    return (short)(sample * 30000.0f);
}

static float md_noise(unsigned int *state)
{
    *state = *state * 1664525u + 1013904223u;
    return ((float)(*state & 0xFFFFu) / 32768.0f) - 1.0f;
}

static float md_env_exp(float t, float dur, float attack)
{
    if (dur <= 1e-6f) {
        return 0.0f;
    }
    float n = t / dur;
    if (n < 0.0f || n > 1.0f) {
        return 0.0f;
    }
    float a = (attack > 1e-6f) ? md_clampf(t / attack, 0.0f, 1.0f) : 1.0f;
    float release = 1.0f - n;
    release *= release;
    return a * release;
}

static Wave md_wave_alloc(float seconds)
{
    Wave w;
    memset(&w, 0, sizeof(w));
    if (seconds < 0.02f) {
        seconds = 0.02f;
    }
    w.frameCount = (unsigned int)(seconds * (float)MD_AUDIO_SR + 0.5f);
    if (w.frameCount < 64u) {
        w.frameCount = 64u;
    }
    w.sampleRate = MD_AUDIO_SR;
    w.sampleSize = 16;
    w.channels = 1;
    w.data = calloc((size_t)w.frameCount, sizeof(short));
    return w;
}

static Sound md_sound_from_wave(Wave *wave)
{
    Sound s = {0};
    if (wave == NULL || wave->data == NULL) {
        return s;
    }
    s = LoadSoundFromWave(*wave);
    UnloadWave(*wave);
    memset(wave, 0, sizeof(*wave));
    return s;
}

static Sound md_gen_hit_light(void)
{
    Wave w = md_wave_alloc(0.11f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xA11CE5u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.11f, 0.002f);
        float click = sinf(2.0f * MD_PI * (1100.0f - 420.0f * t) * t) * expf(-t * 62.0f);
        float body = sinf(2.0f * MD_PI * 185.0f * t) * expf(-t * 22.0f);
        float partial = sinf(2.0f * MD_PI * 370.0f * t + 0.3f) * expf(-t * 34.0f);
        float n = md_noise(&rng) * expf(-t * 70.0f);
        buf[i] = md_to_s16(env * (0.26f * click + 0.28f * body + 0.12f * partial + 0.16f * n));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_hit_heavy(void)
{
    Wave w = md_wave_alloc(0.20f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xBEEF42u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.20f, 0.004f);
        float thud = sinf(2.0f * MD_PI * (72.0f + 18.0f * expf(-t * 8.0f)) * t) * expf(-t * 11.0f);
        float mid = sinf(2.0f * MD_PI * 148.0f * t + 0.55f) * expf(-t * 16.0f);
        float crack = md_noise(&rng) * expf(-t * 28.0f);
        float bite = sinf(2.0f * MD_PI * (520.0f - 280.0f * t) * t) * expf(-t * 40.0f);
        buf[i] = md_to_s16(env * (0.42f * thud + 0.24f * mid + 0.22f * crack + 0.10f * bite));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_block(void)
{
    Wave w = md_wave_alloc(0.14f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xC1A55u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.14f, 0.0015f);
        float clang = sinf(2.0f * MD_PI * 1320.0f * t) * expf(-t * 36.0f);
        float ring = sinf(2.0f * MD_PI * 1980.0f * t + 0.7f) * expf(-t * 48.0f);
        float odd = sinf(2.0f * MD_PI * 2670.0f * t) * expf(-t * 70.0f);
        float grit = md_noise(&rng) * expf(-t * 55.0f);
        buf[i] = md_to_s16(env * (0.22f * clang + 0.18f * ring + 0.10f * odd + 0.16f * grit));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_dash(void)
{
    Wave w = md_wave_alloc(0.16f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xDADAu;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float u = t / 0.16f;
        float env = md_env_exp(t, 0.16f, 0.012f);
        float n = md_noise(&rng);
        float shape = sinf(MD_PI * u);
        float tone = sinf(2.0f * MD_PI * (380.0f + 920.0f * u) * t) * (1.0f - u * 0.65f);
        float hush = sinf(2.0f * MD_PI * (90.0f + 40.0f * u) * t) * 0.25f;
        buf[i] = md_to_s16(env * (0.28f * n * shape + 0.12f * tone + 0.08f * hush));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_swing(void)
{
    Wave w = md_wave_alloc(0.13f);
    short *buf = (short *)w.data;
    unsigned int rng = 0x51146u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float u = t / 0.13f;
        float env = md_env_exp(t, 0.13f, 0.006f);
        float freq = 300.0f + 1100.0f * (1.0f - u) * (1.0f - u);
        float slash = sinf(2.0f * MD_PI * freq * t);
        float harm = sinf(2.0f * MD_PI * freq * 1.48f * t) * 0.35f;
        float air = md_noise(&rng) * (0.4f + 0.6f * (1.0f - u));
        buf[i] = md_to_s16(env * (0.18f * slash + 0.08f * harm + 0.22f * air));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_ko(void)
{
    Wave w = md_wave_alloc(0.55f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xC0DEA1u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.55f, 0.018f);
        float freq = 210.0f * expf(-t * 2.6f);
        float boom = sinf(2.0f * MD_PI * freq * t);
        float fifth = sinf(2.0f * MD_PI * freq * 1.5f * t) * 0.35f * expf(-t * 4.0f);
        float sub = sinf(2.0f * MD_PI * 48.0f * t) * expf(-t * 2.8f);
        float grit = md_noise(&rng) * expf(-t * 6.5f) * 0.28f;
        buf[i] = md_to_s16(env * (0.28f * boom + 0.12f * fifth + 0.26f * sub + grit));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_ringout(void)
{
    Wave w = md_wave_alloc(0.65f);
    short *buf = (short *)w.data;
    unsigned int rng = 0x811601u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.65f, 0.02f);
        float fall = sinf(2.0f * MD_PI * (380.0f * expf(-t * 2.8f)) * t);
        float airy = sinf(2.0f * MD_PI * (620.0f * expf(-t * 3.4f)) * t) * 0.4f;
        float rumble = sinf(2.0f * MD_PI * 42.0f * t) * expf(-t * 1.8f);
        float wind = md_noise(&rng) * expf(-t * 3.8f);
        buf[i] = md_to_s16(env * (0.16f * fall + 0.10f * airy + 0.26f * rumble + 0.18f * wind));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_ui_confirm(void)
{
    Wave w = md_wave_alloc(0.16f);
    short *buf = (short *)w.data;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.16f, 0.006f);
        float a = sinf(2.0f * MD_PI * 523.25f * t) * expf(-t * 14.0f);
        float b = sinf(2.0f * MD_PI * 784.0f * t) * expf(-t * 16.0f);
        float c = sinf(2.0f * MD_PI * 1046.5f * t) * expf(-t * 22.0f) * 0.35f;
        buf[i] = md_to_s16(env * (0.16f * a + 0.14f * b + 0.08f * c));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_ui_move(void)
{
    Wave w = md_wave_alloc(0.045f);
    short *buf = (short *)w.data;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.045f, 0.0015f);
        float tick = sinf(2.0f * MD_PI * 740.0f * t) * expf(-t * 85.0f);
        float soft = sinf(2.0f * MD_PI * 370.0f * t) * expf(-t * 55.0f) * 0.45f;
        buf[i] = md_to_s16(env * (0.12f * tick + 0.08f * soft));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_reform(void)
{
    Wave w = md_wave_alloc(0.40f);
    short *buf = (short *)w.data;
    unsigned int rng = 0x8EF014u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float u = t / 0.40f;
        float env = md_env_exp(t, 0.40f, 0.028f);
        float rise = 200.0f + 560.0f * u;
        float shimmer = sinf(2.0f * MD_PI * rise * t);
        float fifth = sinf(2.0f * MD_PI * rise * 1.5f * t) * 0.42f;
        float octave = sinf(2.0f * MD_PI * rise * 2.0f * t) * 0.18f * u;
        float spark = md_noise(&rng) * expf(-t * 9.0f) * 0.18f;
        buf[i] = md_to_s16(env * (0.15f * shimmer + 0.10f * fifth + 0.06f * octave + spark));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_victory(void)
{
    Wave w = md_wave_alloc(0.70f);
    short *buf = (short *)w.data;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.70f, 0.02f);
        float n0 = (t < 0.00f) ? 0.0f : sinf(2.0f * MD_PI * 196.0f * t) * expf(-(t - 0.00f) * 5.5f);
        float n1 = (t < 0.08f) ? 0.0f : sinf(2.0f * MD_PI * 247.0f * (t - 0.08f)) * expf(-(t - 0.08f) * 5.0f);
        float n2 = (t < 0.16f) ? 0.0f : sinf(2.0f * MD_PI * 294.0f * (t - 0.16f)) * expf(-(t - 0.16f) * 4.2f);
        float n3 = (t < 0.24f) ? 0.0f : sinf(2.0f * MD_PI * 392.0f * (t - 0.24f)) * expf(-(t - 0.24f) * 3.6f);
        float shimmer = sinf(2.0f * MD_PI * 588.0f * t) * expf(-t * 4.0f) * 0.22f;
        float sub = sinf(2.0f * MD_PI * 98.0f * t) * expf(-t * 3.2f) * 0.35f;
        buf[i] = md_to_s16(env * (0.16f * n0 + 0.15f * n1 + 0.16f * n2 + 0.18f * n3 + shimmer + sub));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_splash(void)
{
    Wave w = md_wave_alloc(0.85f);
    short *buf = (short *)w.data;
    unsigned int rng = 0x5A1A50u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.85f, 0.04f);
        float ember = sinf(2.0f * MD_PI * 165.0f * t) * expf(-t * 2.4f);
        float ember2 = sinf(2.0f * MD_PI * 247.5f * t) * expf(-t * 3.0f) * 0.55f;
        float merc = sinf(2.0f * MD_PI * 415.0f * t + 0.2f) * expf(-t * 2.8f);
        float merc2 = sinf(2.0f * MD_PI * 622.0f * t) * expf(-t * 3.6f) * 0.4f;
        float haze = md_noise(&rng) * expf(-t * 5.5f) * 0.08f;
        float bloom = sinf(2.0f * MD_PI * 82.5f * t) * expf(-t * 2.0f) * 0.3f;
        buf[i] = md_to_s16(env * (0.18f * ember + 0.12f * ember2 + 0.14f * merc + 0.10f * merc2 +
                                   bloom + haze));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_crystallize(void)
{
    Wave w = md_wave_alloc(0.75f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xC9757A1u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.75f, 0.025f);
        float c0 = sinf(2.0f * MD_PI * 880.0f * t) * expf(-t * 4.5f);
        float c1 = (t < 0.06f) ? 0.0f
                               : sinf(2.0f * MD_PI * 1174.0f * (t - 0.06f)) * expf(-(t - 0.06f) * 4.0f);
        float c2 = (t < 0.12f) ? 0.0f
                               : sinf(2.0f * MD_PI * 1318.5f * (t - 0.12f)) * expf(-(t - 0.12f) * 3.5f);
        float glass = sinf(2.0f * MD_PI * 1760.0f * t) * expf(-t * 6.0f) * 0.35f;
        float spark = md_noise(&rng) * expf(-t * 12.0f) * 0.12f;
        buf[i] = md_to_s16(env * (0.14f * c0 + 0.13f * c1 + 0.12f * c2 + glass + spark));
    }
    return md_sound_from_wave(&w);
}

/* RF7: short Corps radio chirp — static burst + mid beep (not a music bed). */
static Sound md_gen_radio(void)
{
    Wave w = md_wave_alloc(0.28f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xB14D10u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.28f, 0.008f);
        float static_burst = md_noise(&rng) * expf(-t * 18.0f);
        float carrier = sinf(2.0f * MD_PI * 780.0f * t) * expf(-t * 9.0f);
        float chirp = (t < 0.04f || t > 0.12f)
                          ? 0.0f
                          : sinf(2.0f * MD_PI * (520.0f + (t - 0.04f) * 1800.0f) * t) *
                                expf(-(t - 0.04f) * 14.0f);
        float click = (t < 0.012f) ? (1.0f - t / 0.012f) * 0.55f : 0.0f;
        buf[i] = md_to_s16(env * (0.22f * static_burst + 0.16f * carrier + 0.20f * chirp + 0.12f * click));
    }
    return md_sound_from_wave(&w);
}

static void md_music_unload(void)
{
    if (!s_music_loaded) {
        return;
    }
    StopMusicStream(s_music);
    UnloadMusicStream(s_music);
    memset(&s_music, 0, sizeof(s_music));
    s_music_loaded = false;
    s_music_id = MD_MUSIC_NONE;
    s_music_path[0] = '\0';
}

static bool md_music_resolve_path(MdMusicId id, char *out, int out_cap)
{
    const char *file = md_music_filename(id);
    if (file == NULL || out == NULL || out_cap < 32) {
        return false;
    }

    static char app_path[512];
    static char cwd_path[512];
    const char *app_dir = GetApplicationDirectory();
    const char *candidates[4];
    int n = 0;

    /* Prefer beside the executable — works even when cwd is elsewhere (AppImage). */
    if (app_dir != NULL && app_dir[0] != '\0') {
        snprintf(app_path, sizeof(app_path), "%sassets/music/%s", app_dir, file);
        candidates[n++] = app_path;
    }

    snprintf(cwd_path, sizeof(cwd_path), "assets/music/%s", file);
    candidates[n++] = cwd_path;

    for (int i = 0; i < n; ++i) {
        if (FileExists(candidates[i])) {
            snprintf(out, out_cap, "%s", candidates[i]);
            return true;
        }
    }
    return false;
}

static bool md_music_load_play(MdMusicId id)
{
    md_music_unload();
    if (id == MD_MUSIC_NONE) {
        return true;
    }

    char path[512];
    if (!md_music_resolve_path(id, path, (int)sizeof(path))) {
        TraceLog(LOG_WARNING, "MUSIC: missing track id=%d (expected assets/music/*.ogg)", (int)id);
        return false;
    }

    Music m = LoadMusicStream(path);
    if (m.frameCount == 0) {
        TraceLog(LOG_WARNING, "MUSIC: failed to load %s", path);
        return false;
    }

    s_music = m;
    s_music_loaded = true;
    s_music_id = id;
    snprintf(s_music_path, sizeof(s_music_path), "%s", path);
    s_music.looping = true;
    PlayMusicStream(s_music);
    SetMusicVolume(s_music, md_music_out_volume());
    TraceLog(LOG_INFO, "MUSIC: playing %s", path);
    return true;
}

void md_audio_init(void)
{
    if (s_ready) {
        return;
    }

    InitAudioDevice();
    if (!IsAudioDeviceReady()) {
        return;
    }

    s_sfx[MD_SFX_HIT_LIGHT] = md_gen_hit_light();
    s_sfx[MD_SFX_HIT_HEAVY] = md_gen_hit_heavy();
    s_sfx[MD_SFX_BLOCK] = md_gen_block();
    s_sfx[MD_SFX_DASH] = md_gen_dash();
    s_sfx[MD_SFX_SWING] = md_gen_swing();
    s_sfx[MD_SFX_KO] = md_gen_ko();
    s_sfx[MD_SFX_RINGOUT] = md_gen_ringout();
    s_sfx[MD_SFX_UI_CONFIRM] = md_gen_ui_confirm();
    s_sfx[MD_SFX_UI_MOVE] = md_gen_ui_move();
    s_sfx[MD_SFX_REFORM] = md_gen_reform();
    s_sfx[MD_SFX_VICTORY] = md_gen_victory();
    s_sfx[MD_SFX_SPLASH] = md_gen_splash();
    s_sfx[MD_SFX_CRYSTALLIZE] = md_gen_crystallize();
    s_sfx[MD_SFX_RADIO] = md_gen_radio();

    s_muted = false;
    s_music_fade = 0.0f;
    s_music_fade_dir = 0;
    s_music_want = MD_MUSIC_NONE;
    s_ready = true;
    md_audio_apply_mute_volumes();
}

void md_audio_shutdown(void)
{
    if (!s_ready) {
        return;
    }

    md_music_unload();
    for (int i = 0; i < MD_SFX_COUNT; ++i) {
        StopSound(s_sfx[i]);
        UnloadSound(s_sfx[i]);
        memset(&s_sfx[i], 0, sizeof(s_sfx[i]));
    }
    CloseAudioDevice();

    s_ready = false;
    s_muted = false;
    s_music_fade = 0.0f;
    s_music_fade_dir = 0;
    s_music_want = MD_MUSIC_NONE;
}

void md_audio_set_music(MdMusicId id)
{
    if (!s_ready) {
        return;
    }

    /* Retry if we wanted a track but never got it loaded (missing file earlier). */
    if (id == s_music_want && (id == MD_MUSIC_NONE || (s_music_loaded && s_music_id == id))) {
        return;
    }
    s_music_want = id;

    if (s_music_loaded && s_music_id == id) {
        s_music_fade = 1.0f;
        s_music_fade_dir = 0;
        SetMusicVolume(s_music, md_music_out_volume());
        return;
    }

    if (s_music_loaded && s_music_fade > 0.02f && id != s_music_id) {
        s_music_fade_dir = -1; /* fade out, then swap in update */
        return;
    }

    /* Nothing playing or already silent — load immediately at full bed level. */
    if (md_music_load_play(id)) {
        s_music_fade = (id == MD_MUSIC_NONE) ? 0.0f : 1.0f;
        s_music_fade_dir = 0;
        SetMusicVolume(s_music, md_music_out_volume());
    } else {
        s_music_fade = 0.0f;
        s_music_fade_dir = 0;
    }
}

void md_audio_update(void)
{
    if (!s_ready) {
        return;
    }

    float dt = GetFrameTime();
    if (dt < 0.0f) {
        dt = 0.0f;
    }
    if (dt > 0.1f) {
        dt = 0.1f;
    }

    if (s_music_fade_dir != 0) {
        float step = (MD_MUSIC_FADE_SEC > 1e-4f) ? (dt / MD_MUSIC_FADE_SEC) : 1.0f;
        s_music_fade += (float)s_music_fade_dir * step;
        if (s_music_fade_dir < 0 && s_music_fade <= 0.0f) {
            s_music_fade = 0.0f;
            s_music_fade_dir = 0;
            if (s_music_want != s_music_id) {
                if (md_music_load_play(s_music_want)) {
                    s_music_fade = (s_music_want == MD_MUSIC_NONE) ? 0.0f : 1.0f;
                }
            }
        } else if (s_music_fade_dir > 0 && s_music_fade >= 1.0f) {
            s_music_fade = 1.0f;
            s_music_fade_dir = 0;
        }
    }

    if (s_music_loaded) {
        UpdateMusicStream(s_music);
        SetMusicVolume(s_music, md_music_out_volume());
        if (!s_muted && s_music_fade > 0.0f && !IsMusicStreamPlaying(s_music)) {
            PlayMusicStream(s_music);
        }
    } else if (s_music_want != MD_MUSIC_NONE && s_music_want != s_music_id) {
        /* Periodic retry if assets appeared after boot (e.g. AppImage copy). */
        static float s_retry_timer;
        s_retry_timer += dt;
        if (s_retry_timer > 1.0f) {
            s_retry_timer = 0.0f;
            if (md_music_load_play(s_music_want)) {
                s_music_fade = 1.0f;
            }
        }
    }
}

MdMusicId md_audio_pick_music(const MdGame *game)
{
    if (game == NULL) {
        return MD_MUSIC_NONE;
    }

    switch (game->scene) {
    case MD_SCENE_BOOT:
        return MD_MUSIC_BOOT;
    case MD_SCENE_MENU:
    case MD_SCENE_CREDITS:
    case MD_SCENE_STATS:
    case MD_SCENE_CONTROLS:
    case MD_SCENE_SETTINGS:
        return MD_MUSIC_HUB;
    case MD_SCENE_WEAPON_SELECT:
    case MD_SCENE_GARAGE:
    case MD_SCENE_ARENA_SELECT:
        return MD_MUSIC_ARMORY;
    case MD_SCENE_TRIALS:
        return MD_MUSIC_TRIALS;
    case MD_SCENE_RIFT_RUN:
        return MD_MUSIC_RIFT_LOBBY;
    case MD_SCENE_RIFT_DRAFT:
        return MD_MUSIC_RIFT_DRAFT;
    case MD_SCENE_PAUSE:
        return MD_MUSIC_PAUSE;
    case MD_SCENE_MATCH_OVER:
        return MD_MUSIC_RESULTS;
    case MD_SCENE_FIGHT: {
        const MdFightState *f = &game->fight;
        if (f->rift_run_active || f->ghost_rematch) {
            return MD_MUSIC_RIFT_FIGHT;
        }
        if (f->facet_duel || f->fusion_active) {
            return MD_MUSIC_FIGHT_FACET;
        }
        if (f->practice_mode) {
            return MD_MUSIC_FIGHT_PRACTICE;
        }
        if (f->frozen_rival) {
            return MD_MUSIC_FIGHT_PAST;
        }
        return MD_MUSIC_FIGHT;
    }
    default:
        return MD_MUSIC_HUB;
    }
}

void md_audio_play(MdSfxId id)
{
    if (!s_ready || s_muted) {
        return;
    }
    if (id < 0 || id >= MD_SFX_COUNT) {
        return;
    }
    SetSoundPitch(s_sfx[id], 1.0f);
    PlaySound(s_sfx[id]);
}

void md_audio_play_hit(bool heavy, bool blocked, bool ember)
{
    if (blocked) {
        md_audio_play(MD_SFX_BLOCK);
        return;
    }
    if (!s_ready || s_muted) {
        return;
    }
    MdSfxId id = heavy ? MD_SFX_HIT_HEAVY : MD_SFX_HIT_LIGHT;
    SetSoundPitch(s_sfx[id], ember ? 0.90f : 1.10f);
    PlaySound(s_sfx[id]);
}

void md_audio_set_muted(bool muted)
{
    s_muted = muted;
    md_audio_apply_mute_volumes();
    if (s_muted && s_ready && s_music_loaded) {
        PauseMusicStream(s_music);
    } else if (s_ready && s_music_loaded && s_music_fade > 0.001f) {
        ResumeMusicStream(s_music);
    }
}

bool md_audio_is_muted(void)
{
    return s_muted;
}

void md_audio_apply_volumes(const MdSettings *s)
{
    if (s == NULL) {
        return;
    }
    s_vol_master = md_clampf(s->vol_master, 0.0f, 1.0f);
    s_vol_sfx = md_clampf(s->vol_sfx, 0.0f, 1.0f);
    s_vol_bed = md_clampf(s->vol_bed, 0.0f, 1.0f);
    s_vol_ui = md_clampf(s->vol_ui, 0.0f, 1.0f);
    md_audio_apply_mute_volumes();
}
