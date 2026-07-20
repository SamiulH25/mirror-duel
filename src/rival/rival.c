#include "rival/rival.h"

#include "rival/obs.h"
#include "nn/mlp.h"
#include "fight/fight.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define MD_RIVAL_BUFFER_CAP 4096
#define MD_RIVAL_RECORD_STRIDE 2
#define MD_RIVAL_TRAIN_STEPS 64
#define MD_RIVAL_TRAIN_LR 0.025f
#define MD_RIVAL_EVAL_BATCH 96

typedef struct MdRivalSample {
    float obs[MD_NN_INPUT];
    int move;
    int btn;
} MdRivalSample;

typedef struct MdRivalState {
    MdMlp net;
    MdRivalSample buffer[MD_RIVAL_BUFFER_CAP];
    int buffer_count;
    int buffer_write;
    uint64_t samples_seen;
    uint64_t tick;
    int awakening;
    float trust;
    float last_accuracy;
    float last_loss;
    uint32_t rng;
    bool ready;
} MdRivalState;

static MdRivalState g_rival;

static uint32_t md_rival_rand(void)
{
    uint32_t x = g_rival.rng;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    g_rival.rng = x ? x : 0xA5A5A5A5u;
    return g_rival.rng;
}

static float md_rival_randf(void)
{
    return (md_rival_rand() & 0xFFFFFF) / (float)0xFFFFFF;
}

static void md_rival_ensure_saves_dir(void)
{
    struct stat st;
    if (stat("saves", &st) != 0) {
        mkdir("saves", 0755);
    }
}

static void md_rival_recompute_awakening(void)
{
    float acc = g_rival.last_accuracy;
    uint64_t n = g_rival.samples_seen;
    int stage = 0;
    float trust = 0.12f;

    if (n >= 180 && acc >= 0.18f) {
        stage = 1;
        trust = 0.38f;
    }
    if (n >= 700 && acc >= 0.32f) {
        stage = 2;
        trust = 0.68f;
    }
    if (n >= 1800 && acc >= 0.48f) {
        stage = 3;
        trust = 0.90f;
    }

    g_rival.awakening = stage;
    g_rival.trust = trust;
}

static float md_rival_eval_accuracy(int batch)
{
    if (g_rival.buffer_count <= 0) {
        return 0.0f;
    }
    if (batch > g_rival.buffer_count) {
        batch = g_rival.buffer_count;
    }

    MdMlpScratch scratch;
    int correct = 0;
    for (int i = 0; i < batch; ++i) {
        int idx = (int)(md_rival_rand() % (uint32_t)g_rival.buffer_count);
        const MdRivalSample *s = &g_rival.buffer[idx];
        md_mlp_forward(&g_rival.net, s->obs, &scratch);
        int pm = md_mlp_argmax(scratch.move_prob, MD_NN_MOVE_CLASSES);
        int pb = md_mlp_argmax(scratch.btn_prob, MD_NN_BTN_CLASSES);
        if (pm == s->move && pb == s->btn) {
            correct += 1;
        }
    }
    return (float)correct / (float)batch;
}

void md_rival_init(void)
{
    memset(&g_rival, 0, sizeof(g_rival));
    g_rival.rng = 0x51C0DE51u;
    md_rival_ensure_saves_dir();

    if (md_mlp_load(&g_rival.net, MD_RIVAL_SAVE_PATH)) {
        g_rival.ready = true;
        /* Unknown history after load — assume mid awakening until play trains more. */
        g_rival.samples_seen = 400;
        g_rival.last_accuracy = 0.30f;
    } else {
        md_mlp_init_random(&g_rival.net, 0xBEEF42u);
        g_rival.ready = true;
        g_rival.samples_seen = 0;
        g_rival.last_accuracy = 0.0f;
    }
    md_rival_recompute_awakening();
}

void md_rival_shutdown(void)
{
    if (g_rival.ready) {
        md_rival_ensure_saves_dir();
        md_mlp_save(&g_rival.net, MD_RIVAL_SAVE_PATH);
    }
}

void md_rival_shatter(void)
{
    memset(g_rival.buffer, 0, sizeof(g_rival.buffer));
    g_rival.buffer_count = 0;
    g_rival.buffer_write = 0;
    g_rival.samples_seen = 0;
    g_rival.last_accuracy = 0.0f;
    g_rival.last_loss = 0.0f;
    g_rival.tick = 0;
    md_mlp_init_random(&g_rival.net, md_rival_rand() ^ 0xBADC0FFEu);
    md_rival_ensure_saves_dir();
    remove(MD_RIVAL_SAVE_PATH);
    md_rival_recompute_awakening();
}

MdIntent md_rival_decide(const MdFightState *fight, const MdIntent *scripted)
{
    MdIntent out = md_intent_idle();
    if (scripted != NULL) {
        out = *scripted;
    }
    if (!g_rival.ready || fight == NULL) {
        return out;
    }

    /* Early / shattered rivals mostly use scripted. */
    if (md_rival_randf() > g_rival.trust) {
        return out;
    }

    const MdFighter *self = &fight->fighters[MD_FIGHTER_RIVAL];
    const MdFighter *opp = &fight->fighters[MD_FIGHTER_PLAYER];
    float obs[MD_NN_INPUT];
    md_obs_build(fight, self, opp, obs);

    MdMlpScratch scratch;
    md_mlp_forward(&g_rival.net, obs, &scratch);

    int move_cls = md_mlp_argmax(scratch.move_prob, MD_NN_MOVE_CLASSES);
    int btn_cls = md_mlp_argmax(scratch.btn_prob, MD_NN_BTN_CLASSES);

    /* Light exploration so the policy doesn't freeze on one habit forever. */
    if (md_rival_randf() < 0.06f) {
        move_cls = (int)(md_rival_rand() % MD_NN_MOVE_CLASSES);
    }
    if (md_rival_randf() < 0.05f) {
        btn_cls = (int)(md_rival_rand() % MD_NN_BTN_CLASSES);
    }

    MdIntent net_intent;
    md_obs_decode_intent(move_cls, btn_cls, &net_intent);

    /* Don't waste finisher if meter empty. */
    if (net_intent.finisher && self->finisher_meter < MD_FINISHER_METER_MAX) {
        net_intent.finisher = false;
        if (scripted != NULL && scripted->light) {
            net_intent.light = true;
        }
    }

    return net_intent;
}

void md_rival_record_player(const MdFightState *fight, const MdIntent *player_intent)
{
    if (!g_rival.ready || fight == NULL || player_intent == NULL || fight->round_over) {
        return;
    }

    g_rival.tick += 1;
    if ((g_rival.tick % MD_RIVAL_RECORD_STRIDE) != 0) {
        return;
    }

    const MdFighter *self = &fight->fighters[MD_FIGHTER_PLAYER];
    const MdFighter *opp = &fight->fighters[MD_FIGHTER_RIVAL];

    MdRivalSample sample;
    memset(&sample, 0, sizeof(sample));
    md_obs_build(fight, self, opp, sample.obs);
    sample.move = md_obs_encode_move(player_intent->move);
    sample.btn = md_obs_encode_button(player_intent);

    g_rival.buffer[g_rival.buffer_write] = sample;
    g_rival.buffer_write = (g_rival.buffer_write + 1) % MD_RIVAL_BUFFER_CAP;
    if (g_rival.buffer_count < MD_RIVAL_BUFFER_CAP) {
        g_rival.buffer_count += 1;
    }
    g_rival.samples_seen += 1;
}

void md_rival_on_round_end(void)
{
    if (!g_rival.ready || g_rival.buffer_count < 24) {
        md_rival_recompute_awakening();
        return;
    }

    float loss_sum = 0.0f;
    int steps = MD_RIVAL_TRAIN_STEPS;
    for (int i = 0; i < steps; ++i) {
        int idx = (int)(md_rival_rand() % (uint32_t)g_rival.buffer_count);
        const MdRivalSample *s = &g_rival.buffer[idx];
        loss_sum += md_mlp_train_sample(&g_rival.net, s->obs, s->move, s->btn, MD_RIVAL_TRAIN_LR);
    }
    g_rival.last_loss = loss_sum / (float)steps;
    g_rival.last_accuracy = md_rival_eval_accuracy(MD_RIVAL_EVAL_BATCH);
    md_rival_recompute_awakening();
}

void md_rival_on_match_end(void)
{
    if (!g_rival.ready) {
        return;
    }
    md_rival_ensure_saves_dir();
    md_mlp_save(&g_rival.net, MD_RIVAL_SAVE_PATH);
}

int md_rival_awakening(void)
{
    return g_rival.awakening;
}

float md_rival_policy_trust(void)
{
    return g_rival.trust;
}

uint64_t md_rival_samples_seen(void)
{
    return g_rival.samples_seen;
}

float md_rival_last_accuracy(void)
{
    return g_rival.last_accuracy;
}
