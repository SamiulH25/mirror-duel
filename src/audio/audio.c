#include "audio/audio.h"

#include "raylib.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MD_AUDIO_SR 22050
#define MD_PI 3.14159265358979323846f

static Sound s_sfx[MD_SFX_COUNT];
static Sound s_bed;
static bool s_ready;
static bool s_muted;
static float s_bed_vol;       /* requested bed level from fight */
static float s_vol_master = 1.0f;
static float s_vol_sfx = 1.0f;
static float s_vol_bed = 1.0f;
static float s_vol_ui = 1.0f;
static bool s_bed_playing;

static bool md_audio_is_ui(MdSfxId id)
{
    return id == MD_SFX_UI_CONFIRM || id == MD_SFX_UI_MOVE;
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
    SetSoundVolume(s_bed, s_muted ? 0.0f : (master * s_vol_bed * s_bed_vol));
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
    if (n < 0.0f) {
        return 0.0f;
    }
    if (n > 1.0f) {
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
    Wave w = md_wave_alloc(0.09f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xA11CE5u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.09f, 0.004f);
        float click = sinf(2.0f * MD_PI * 920.0f * t) * expf(-t * 48.0f);
        float body = sinf(2.0f * MD_PI * 210.0f * t) * expf(-t * 28.0f);
        float n = md_noise(&rng) * expf(-t * 55.0f);
        buf[i] = md_to_s16(env * (0.28f * click + 0.22f * body + 0.18f * n));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_hit_heavy(void)
{
    Wave w = md_wave_alloc(0.16f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xBEEF42u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.16f, 0.006f);
        float thud = sinf(2.0f * MD_PI * 88.0f * t) * expf(-t * 14.0f);
        float mid = sinf(2.0f * MD_PI * 160.0f * t + 0.4f) * expf(-t * 20.0f);
        float crack = md_noise(&rng) * expf(-t * 35.0f);
        buf[i] = md_to_s16(env * (0.38f * thud + 0.22f * mid + 0.20f * crack));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_block(void)
{
    Wave w = md_wave_alloc(0.12f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xC1A55u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.12f, 0.002f);
        float clang = sinf(2.0f * MD_PI * 1480.0f * t) * expf(-t * 40.0f);
        float ring = sinf(2.0f * MD_PI * 2200.0f * t) * expf(-t * 55.0f);
        float grit = md_noise(&rng) * expf(-t * 60.0f);
        buf[i] = md_to_s16(env * (0.24f * clang + 0.16f * ring + 0.14f * grit));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_dash(void)
{
    Wave w = md_wave_alloc(0.14f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xDADAu;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float u = t / 0.14f;
        float env = md_env_exp(t, 0.14f, 0.01f);
        float n = md_noise(&rng);
        /* High-pass-ish whoosh: noise shaped by rising then falling band. */
        float tone = sinf(2.0f * MD_PI * (420.0f + 680.0f * u) * t) * (1.0f - u);
        buf[i] = md_to_s16(env * (0.22f * n * (0.35f + 0.65f * (1.0f - u)) + 0.10f * tone));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_swing(void)
{
    Wave w = md_wave_alloc(0.11f);
    short *buf = (short *)w.data;
    unsigned int rng = 0x51146u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float u = t / 0.11f;
        float env = md_env_exp(t, 0.11f, 0.008f);
        float freq = 260.0f + 900.0f * (1.0f - u);
        float slash = sinf(2.0f * MD_PI * freq * t);
        float air = md_noise(&rng) * (0.55f + 0.45f * (1.0f - u));
        buf[i] = md_to_s16(env * (0.16f * slash + 0.20f * air));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_ko(void)
{
    Wave w = md_wave_alloc(0.45f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xC0DEA1u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.45f, 0.02f);
        float freq = 180.0f * expf(-t * 2.2f);
        float boom = sinf(2.0f * MD_PI * freq * t);
        float sub = sinf(2.0f * MD_PI * 55.0f * t) * expf(-t * 3.5f);
        float grit = md_noise(&rng) * expf(-t * 8.0f) * 0.25f;
        buf[i] = md_to_s16(env * (0.30f * boom + 0.22f * sub + grit));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_ringout(void)
{
    Wave w = md_wave_alloc(0.55f);
    short *buf = (short *)w.data;
    unsigned int rng = 0x811601u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.55f, 0.015f);
        float fall = sinf(2.0f * MD_PI * (320.0f * expf(-t * 3.0f)) * t);
        float rumble = sinf(2.0f * MD_PI * 48.0f * t) * expf(-t * 2.0f);
        float wind = md_noise(&rng) * expf(-t * 4.5f);
        buf[i] = md_to_s16(env * (0.18f * fall + 0.24f * rumble + 0.16f * wind));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_ui_confirm(void)
{
    Wave w = md_wave_alloc(0.12f);
    short *buf = (short *)w.data;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.12f, 0.004f);
        float a = sinf(2.0f * MD_PI * 660.0f * t) * expf(-t * 18.0f);
        float b = sinf(2.0f * MD_PI * 990.0f * t) * expf(-t * 22.0f);
        buf[i] = md_to_s16(env * (0.18f * a + 0.14f * b));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_ui_move(void)
{
    Wave w = md_wave_alloc(0.05f);
    short *buf = (short *)w.data;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.05f, 0.002f);
        float tick = sinf(2.0f * MD_PI * 880.0f * t) * expf(-t * 70.0f);
        buf[i] = md_to_s16(env * 0.16f * tick);
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_reform(void)
{
    Wave w = md_wave_alloc(0.35f);
    short *buf = (short *)w.data;
    unsigned int rng = 0x8EF014u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.35f, 0.03f);
        float rise = 220.0f + 480.0f * (t / 0.35f);
        float shimmer = sinf(2.0f * MD_PI * rise * t);
        float spark = md_noise(&rng) * expf(-t * 10.0f) * 0.2f;
        float fifth = sinf(2.0f * MD_PI * rise * 1.5f * t) * 0.45f;
        buf[i] = md_to_s16(env * (0.16f * shimmer + 0.10f * fifth + spark));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_bed(void)
{
    /* Soft looping-friendly hum: low sine + faint noise bed (~2s). */
    Wave w = md_wave_alloc(2.0f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xBED0u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float hum = sinf(2.0f * MD_PI * 55.0f * t);
        float hum2 = sinf(2.0f * MD_PI * 82.5f * t) * 0.35f;
        float drift = sinf(2.0f * MD_PI * 0.35f * t) * 0.15f;
        float haze = md_noise(&rng) * 0.04f;
        /* Mild fade at ends so restarts are less clicky. */
        float edge = 1.0f;
        float fade = 0.04f;
        if (t < fade) {
            edge = t / fade;
        } else if (t > 2.0f - fade) {
            edge = (2.0f - t) / fade;
        }
        buf[i] = md_to_s16(edge * (0.045f * (hum + hum2) * (1.0f + drift) + haze));
    }
    return md_sound_from_wave(&w);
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
    s_bed = md_gen_bed();

    s_muted = false;
    s_bed_vol = 0.0f;
    s_bed_playing = false;
    s_ready = true;
    md_audio_apply_mute_volumes();
}

void md_audio_shutdown(void)
{
    if (!s_ready) {
        return;
    }

    StopSound(s_bed);
    for (int i = 0; i < MD_SFX_COUNT; ++i) {
        StopSound(s_sfx[i]);
        UnloadSound(s_sfx[i]);
        memset(&s_sfx[i], 0, sizeof(s_sfx[i]));
    }
    UnloadSound(s_bed);
    memset(&s_bed, 0, sizeof(s_bed));
    CloseAudioDevice();

    s_ready = false;
    s_muted = false;
    s_bed_vol = 0.0f;
    s_bed_playing = false;
}

void md_audio_play(MdSfxId id)
{
    if (!s_ready || s_muted) {
        return;
    }
    if (id < 0 || id >= MD_SFX_COUNT) {
        return;
    }
    PlaySound(s_sfx[id]);
}

void md_audio_play_hit(bool heavy, bool blocked, bool ember)
{
    (void)ember;
    if (blocked) {
        md_audio_play(MD_SFX_BLOCK);
    } else if (heavy) {
        md_audio_play(MD_SFX_HIT_HEAVY);
    } else {
        md_audio_play(MD_SFX_HIT_LIGHT);
    }
}

void md_audio_set_muted(bool muted)
{
    s_muted = muted;
    md_audio_apply_mute_volumes();
    if (s_muted && s_ready) {
        StopSound(s_bed);
        s_bed_playing = false;
    } else if (s_ready && s_bed_vol > 0.001f && !IsSoundPlaying(s_bed)) {
        PlaySound(s_bed);
        s_bed_playing = true;
    }
}

bool md_audio_is_muted(void)
{
    return s_muted;
}

void md_audio_set_bed(float volume)
{
    if (!s_ready) {
        return;
    }

    s_bed_vol = md_clampf(volume, 0.0f, 1.0f);
    md_audio_apply_mute_volumes();

    if (s_bed_vol <= 0.001f || s_muted) {
        if (s_bed_playing) {
            StopSound(s_bed);
            s_bed_playing = false;
        }
        return;
    }

    if (!IsSoundPlaying(s_bed)) {
        PlaySound(s_bed);
        s_bed_playing = true;
    }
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
