#include "audio/audio.h"

#include "raylib.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define MD_AUDIO_SR 22050
#define MD_PI 3.14159265358979323846f

static Sound s_sfx[MD_SFX_COUNT];
static Sound s_bed;
static Sound s_hub_bed;
static bool s_ready;
static bool s_muted;
static float s_bed_vol;       /* requested fight-bed level */
static float s_hub_vol;       /* requested hub-bed level (0 or soft) */
static float s_vol_master = 1.0f;
static float s_vol_sfx = 1.0f;
static float s_vol_bed = 1.0f;
static float s_vol_ui = 1.0f;
static bool s_bed_playing;
static bool s_hub_playing;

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
    SetSoundVolume(s_hub_bed, s_muted ? 0.0f : (master * s_vol_bed * s_hub_vol));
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

/* Soft edge fades so looping beds don't click. */
static float md_loop_edge(float t, float dur, float fade)
{
    float edge = 1.0f;
    if (t < fade) {
        edge = t / fade;
    } else if (t > dur - fade) {
        edge = (dur - t) / fade;
    }
    return md_clampf(edge, 0.0f, 1.0f);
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
    /* Crisp impact: transient click + warm body + short grit — not a sine beep. */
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
    /* Weight + crack: sub thud, mid punch, noisy shatter. */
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
    /* Metallic parry: inharmonic clang + grit, short ring. */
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
    /* Air whoosh: band-shaped noise with rising then falling tone. */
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
    /* Blade / air slash: downward sweep + noise whip. */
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
    /* Dramatic fall: descending body, sub weight, grit bloom. */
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
    /* Fall off the rift: descending tone, wind, deep rumble. */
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
    /* Soft crystal confirm — fifth dyad, gentle decay. */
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
    /* Quiet cursor tick — short, muted, not a toy beep. */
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
    /* Rematerialize: rising shimmer + soft sparkle. */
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
    /* Match-over sting: ascending ember/mercury triad, short and confident. */
    Wave w = md_wave_alloc(0.70f);
    short *buf = (short *)w.data;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float env = md_env_exp(t, 0.70f, 0.02f);
        /* Staggered note onsets feel like a tiny fanfare, not a chord pad. */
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
    /* Brand peak: split ember (warm low) / mercury (cool high) reveal. */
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
    /* Facet birth: glass chime stack, rising into a held sparkle. */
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

static Sound md_gen_bed(void)
{
    /* Fight bed: low pulse + faint tension — slightly more present than hub. */
    Wave w = md_wave_alloc(2.0f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xBED0u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float hum = sinf(2.0f * MD_PI * 55.0f * t);
        float hum2 = sinf(2.0f * MD_PI * 82.5f * t) * 0.38f;
        float pulse = 1.0f + 0.12f * sinf(2.0f * MD_PI * 0.55f * t);
        float tension = sinf(2.0f * MD_PI * 110.0f * t) * 0.12f * (0.5f + 0.5f * sinf(2.0f * MD_PI * 0.22f * t));
        float haze = md_noise(&rng) * 0.035f;
        float edge = md_loop_edge(t, 2.0f, 0.05f);
        buf[i] = md_to_s16(edge * ((0.048f * (hum + hum2) + tension) * pulse + haze));
    }
    return md_sound_from_wave(&w);
}

static Sound md_gen_hub_bed(void)
{
    /* Hub ambience: softer, airier, cooler — quiet room tone for menus. */
    Wave w = md_wave_alloc(3.0f);
    short *buf = (short *)w.data;
    unsigned int rng = 0xA0B3D1u;
    for (unsigned int i = 0; i < w.frameCount; ++i) {
        float t = (float)i / (float)MD_AUDIO_SR;
        float drone = sinf(2.0f * MD_PI * 73.0f * t);
        float air = sinf(2.0f * MD_PI * 146.0f * t) * 0.28f;
        float cool = sinf(2.0f * MD_PI * 219.0f * t) * 0.12f;
        float drift = 1.0f + 0.10f * sinf(2.0f * MD_PI * 0.18f * t);
        float haze = md_noise(&rng) * 0.028f;
        float edge = md_loop_edge(t, 3.0f, 0.08f);
        buf[i] = md_to_s16(edge * (0.032f * (drone + air + cool) * drift + haze));
    }
    return md_sound_from_wave(&w);
}

static void md_audio_stop_hub(void)
{
    if (s_hub_playing) {
        StopSound(s_hub_bed);
        s_hub_playing = false;
    }
    s_hub_vol = 0.0f;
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
    s_bed = md_gen_bed();
    s_hub_bed = md_gen_hub_bed();

    s_muted = false;
    s_bed_vol = 0.0f;
    s_hub_vol = 0.0f;
    s_bed_playing = false;
    s_hub_playing = false;
    s_ready = true;
    md_audio_apply_mute_volumes();
}

void md_audio_shutdown(void)
{
    if (!s_ready) {
        return;
    }

    StopSound(s_bed);
    StopSound(s_hub_bed);
    for (int i = 0; i < MD_SFX_COUNT; ++i) {
        StopSound(s_sfx[i]);
        UnloadSound(s_sfx[i]);
        memset(&s_sfx[i], 0, sizeof(s_sfx[i]));
    }
    UnloadSound(s_bed);
    UnloadSound(s_hub_bed);
    memset(&s_bed, 0, sizeof(s_bed));
    memset(&s_hub_bed, 0, sizeof(s_hub_bed));
    CloseAudioDevice();

    s_ready = false;
    s_muted = false;
    s_bed_vol = 0.0f;
    s_hub_vol = 0.0f;
    s_bed_playing = false;
    s_hub_playing = false;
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
    /* Ember: warmer / slightly lower. Mercury: cooler / slightly higher. */
    SetSoundPitch(s_sfx[id], ember ? 0.90f : 1.10f);
    PlaySound(s_sfx[id]);
}

void md_audio_set_muted(bool muted)
{
    s_muted = muted;
    md_audio_apply_mute_volumes();
    if (s_muted && s_ready) {
        StopSound(s_bed);
        StopSound(s_hub_bed);
        s_bed_playing = false;
        s_hub_playing = false;
    } else if (s_ready) {
        if (s_bed_vol > 0.001f && !IsSoundPlaying(s_bed)) {
            PlaySound(s_bed);
            s_bed_playing = true;
        } else if (s_hub_vol > 0.001f && !IsSoundPlaying(s_hub_bed)) {
            PlaySound(s_hub_bed);
            s_hub_playing = true;
        }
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
    if (s_bed_vol > 0.001f) {
        /* Fight bed owns the channel — hush hub. */
        md_audio_stop_hub();
    }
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

void md_audio_set_hub_bed(bool active)
{
    if (!s_ready) {
        return;
    }

    if (!active) {
        md_audio_stop_hub();
        md_audio_apply_mute_volumes();
        return;
    }

    /* Don't layer under an active fight bed. */
    if (s_bed_vol > 0.001f) {
        md_audio_stop_hub();
        md_audio_apply_mute_volumes();
        return;
    }

    s_hub_vol = 0.08f;
    md_audio_apply_mute_volumes();

    if (s_muted) {
        if (s_hub_playing) {
            StopSound(s_hub_bed);
            s_hub_playing = false;
        }
        return;
    }

    if (!IsSoundPlaying(s_hub_bed)) {
        PlaySound(s_hub_bed);
        s_hub_playing = true;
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
