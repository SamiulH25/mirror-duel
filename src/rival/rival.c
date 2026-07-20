#include "rival/rival.h"

#include "rival/obs.h"
#include "nn/mlp.h"
#include "fight/fight.h"

#include "raymath.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#undef MD_RIVAL_SAVE_PATH
#define MD_RIVAL_SAVE_PATH "saves/rival_v2.mdweights"

#define MD_RIVAL_BUFFER_CAP 4096
#define MD_RIVAL_RECORD_STRIDE 2
#define MD_RIVAL_TRAIN_STEPS 96
#define MD_RIVAL_TRAIN_LR 0.02f
#define MD_RIVAL_EVAL_BATCH 96
#define MD_RIVAL_EDGE_SAFE 2.8f
#define MD_RIVAL_IDLE_KEEP_EVERY 10

typedef struct MdRivalSample {
    float obs[MD_NN_INPUT];
    int move;
    int btn;
    unsigned char weight; /* 1..4 sampling weight */
} MdRivalSample;

typedef struct MdRivalState {
    MdMlp net;
    MdMlp snapshot;
    MdRivalSample buffer[MD_RIVAL_BUFFER_CAP];
    int buffer_count;
    int buffer_write;
    uint64_t samples_seen;
    uint64_t tick;
    uint64_t idle_skip;
    int awakening;
    float trust;
    float last_accuracy;
    float last_loss;
    uint32_t rng;
    bool ready;
    bool has_snapshot;
    bool frozen;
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
    /* Cap trust so scripted locomotion always remains a floor. */
    float trust = 0.10f;

    if (n >= 220 && acc >= 0.20f) {
        stage = 1;
        trust = 0.28f;
    }
    if (n >= 900 && acc >= 0.34f) {
        stage = 2;
        trust = 0.45f;
    }
    if (n >= 2200 && acc >= 0.48f) {
        stage = 3;
        trust = 0.58f;
    }

    g_rival.awakening = stage;
    g_rival.trust = trust;
}

static int md_rival_pick_weighted_index(void)
{
    if (g_rival.buffer_count <= 0) {
        return 0;
    }
    /* Two-pass weighted sample without storing a prefix sum of 4k. */
    int total = 0;
    for (int i = 0; i < g_rival.buffer_count; ++i) {
        total += g_rival.buffer[i].weight > 0 ? g_rival.buffer[i].weight : 1;
    }
    if (total < 1) {
        total = 1;
    }
    int r = (int)(md_rival_rand() % (uint32_t)total);
    for (int i = 0; i < g_rival.buffer_count; ++i) {
        int w = g_rival.buffer[i].weight > 0 ? g_rival.buffer[i].weight : 1;
        r -= w;
        if (r < 0) {
            return i;
        }
    }
    return g_rival.buffer_count - 1;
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
        int idx = md_rival_pick_weighted_index();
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

static void md_rival_push_inward(const MdFighter *self, float arena, MdIntent *intent)
{
    float r = sqrtf(self->position.x * self->position.x + self->position.z * self->position.z);
    if (r < 1e-3f) {
        return;
    }
    Vector2 inward = {-self->position.x / r, -self->position.z / r};
    /* If proposed move points outward, kill that component / replace with inward. */
    float outward_dot = intent->move.x * (self->position.x / r) + intent->move.y * (self->position.z / r);
    if (outward_dot > 0.0f || Vector2Length(intent->move) < 0.1f) {
        intent->move = inward;
    } else {
        /* Blend slightly inward. */
        intent->move.x = intent->move.x * 0.55f + inward.x * 0.45f;
        intent->move.y = intent->move.y * 0.55f + inward.y * 0.45f;
        float len = Vector2Length(intent->move);
        if (len > 1e-3f) {
            intent->move.x /= len;
            intent->move.y /= len;
        }
    }
    /* Dashes near the rim are how it yeets itself off. */
    if (r > arena - MD_RIVAL_EDGE_SAFE - 1.0f) {
        intent->dash = false;
    }
    (void)arena;
}

static void md_rival_sanitize(const MdFightState *fight, const MdIntent *scripted, MdIntent *net)
{
    const MdFighter *self = &fight->fighters[MD_FIGHTER_RIVAL];
    const MdFighter *opp = &fight->fighters[MD_FIGHTER_PLAYER];
    float dist = md_obs_fighter_dist(self, opp);
    float light_r = md_obs_weapon_light_reach(self->weapon) + self->radius + opp->radius;
    float heavy_r = md_obs_weapon_heavy_reach(self->weapon) + self->radius + opp->radius;
    float arena = fight->arena_radius > 1.0f ? fight->arena_radius : MD_ARENA_RADIUS;
    float self_r = sqrtf(self->position.x * self->position.x + self->position.z * self->position.z);
    bool near_edge = self_r > (arena - MD_RIVAL_EDGE_SAFE);

    /* --- Situation: too far to hit — don't stand and mash. --- */
    bool wants_attack = net->light || net->heavy || net->finisher;
    bool in_any_range = dist <= heavy_r + 0.35f;
    bool in_light = dist <= light_r + 0.25f;

    if (wants_attack && !in_any_range) {
        net->light = false;
        net->heavy = false;
        net->heavy_held = false;
        net->finisher = false;
        /* Close the gap using scripted chase if available. */
        if (scripted != NULL && Vector2Length(scripted->move) > 0.1f) {
            net->move = scripted->move;
        } else {
            Vector2 to = {opp->position.x - self->position.x, opp->position.z - self->position.z};
            float len = Vector2Length(to);
            if (len > 1e-3f) {
                net->move = Vector2Scale(to, 1.0f / len);
            }
        }
    }

    /* Heavy only when actually in heavy band (stops glaive/bow nonsense spam). */
    if (net->heavy && dist > heavy_r + 0.5f) {
        net->heavy = false;
        net->heavy_held = false;
        if (in_light) {
            net->light = true;
        }
    }

    /* Finisher needs meter + reasonable range. */
    if (net->finisher) {
        if (self->finisher_meter < MD_FINISHER_METER_MAX || dist > heavy_r + 1.5f) {
            net->finisher = false;
        }
    }

    /* Far away: prefer locomotion from scripted brain, keep net for flavor only. */
    if (dist > heavy_r + 1.75f && scripted != NULL) {
        if (Vector2Length(scripted->move) > 0.1f) {
            net->move = scripted->move;
        }
        if (scripted->dash && dist > 5.0f && !near_edge) {
            net->dash = scripted->dash;
        }
    }

    /* Idle net with enemy in range but no button — inherit a light from scripted. */
    if (in_light && !net->light && !net->heavy && !net->block && !net->finisher &&
        scripted != NULL && scripted->light) {
        if (md_rival_randf() < 0.35f) {
            net->light = true;
        }
    }

    /* Edge safety always wins. */
    if (near_edge) {
        md_rival_push_inward(self, arena, net);
        if (scripted != NULL && Vector2Length(scripted->move) > 0.1f) {
            /* Prefer scripted if it's also not diving off. */
            float od = scripted->move.x * (self->position.x / (self_r + 1e-3f)) +
                       scripted->move.y * (self->position.z / (self_r + 1e-3f));
            if (od <= 0.15f) {
                net->move = scripted->move;
            }
        }
    }
}

void md_rival_init(void)
{
    memset(&g_rival, 0, sizeof(g_rival));
    g_rival.rng = 0x51C0DE51u;
    md_rival_ensure_saves_dir();

    /* v2 obs layout — ignore legacy saves/rival.mdweights. */
    if (md_mlp_load(&g_rival.net, MD_RIVAL_SAVE_PATH)) {
        g_rival.ready = true;
        g_rival.samples_seen = 500;
        g_rival.last_accuracy = 0.28f;
    } else {
        md_mlp_init_random(&g_rival.net, 0xBEEF42u);
        g_rival.ready = true;
        g_rival.samples_seen = 0;
        g_rival.last_accuracy = 0.0f;
    }
    if (md_mlp_load(&g_rival.snapshot, MD_RIVAL_SNAPSHOT_PATH)) {
        g_rival.has_snapshot = true;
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
    g_rival.idle_skip = 0;
    md_mlp_init_random(&g_rival.net, md_rival_rand() ^ 0xBADC0FFEu);
    md_rival_ensure_saves_dir();
    remove(MD_RIVAL_SAVE_PATH);
    remove("saves/rival.mdweights"); /* legacy */
    remove(MD_RIVAL_SNAPSHOT_PATH);
    g_rival.has_snapshot = false;
    g_rival.frozen = false;
    md_rival_recompute_awakening();
}

void md_rival_capture_snapshot(void)
{
    if (!g_rival.ready) {
        return;
    }
    g_rival.snapshot = g_rival.net;
    g_rival.has_snapshot = true;
    md_rival_ensure_saves_dir();
    md_mlp_save(&g_rival.snapshot, MD_RIVAL_SNAPSHOT_PATH);
}

bool md_rival_has_snapshot(void)
{
    return g_rival.has_snapshot;
}

void md_rival_set_frozen(bool frozen)
{
    g_rival.frozen = frozen;
}

bool md_rival_is_frozen(void)
{
    return g_rival.frozen;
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

    const MdFighter *self = &fight->fighters[MD_FIGHTER_RIVAL];
    const MdFighter *opp = &fight->fighters[MD_FIGHTER_PLAYER];
    float dist = md_obs_fighter_dist(self, opp);
    float heavy_r = md_obs_weapon_heavy_reach(self->weapon) + self->radius + opp->radius;
    float arena = fight->arena_radius > 1.0f ? fight->arena_radius : MD_ARENA_RADIUS;
    float self_r = sqrtf(self->position.x * self->position.x + self->position.z * self->position.z);
    bool near_edge = self_r > (arena - MD_RIVAL_EDGE_SAFE);

    /* Near the rim or still very inexperienced: stay on scripted locomotion. */
    float use_net_p = g_rival.trust;
    if (near_edge) {
        use_net_p *= 0.15f;
    }
    if (dist > heavy_r + 2.0f) {
        use_net_p *= 0.35f; /* far away = chase with script, don't invent walks */
    }

    if (md_rival_randf() > use_net_p) {
        MdIntent safe = out;
        if (near_edge) {
            md_rival_push_inward(self, arena, &safe);
        }
        return safe;
    }

    float obs[MD_NN_INPUT];
    md_obs_build(fight, self, opp, obs);

    const MdMlp *policy = (g_rival.frozen && g_rival.has_snapshot) ? &g_rival.snapshot : &g_rival.net;
    MdMlpScratch scratch;
    md_mlp_forward(policy, obs, &scratch);

    int move_cls = md_mlp_argmax(scratch.move_prob, MD_NN_MOVE_CLASSES);
    int btn_cls = md_mlp_argmax(scratch.btn_prob, MD_NN_BTN_CLASSES);

    /* Tiny exploration only on buttons when already in range (never in frozen mode). */
    if (!g_rival.frozen && dist <= heavy_r + 0.5f && md_rival_randf() < 0.04f) {
        btn_cls = (int)(md_rival_rand() % MD_NN_BTN_CLASSES);
    }

    MdIntent net_intent;
    md_obs_decode_intent(move_cls, btn_cls, &net_intent);
    md_rival_sanitize(fight, scripted, &net_intent);

    /* Hybrid: when far, keep scripted move even after sanitize. */
    if (dist > heavy_r + 1.5f && scripted != NULL && Vector2Length(scripted->move) > 0.1f) {
        net_intent.move = scripted->move;
    }

    return net_intent;
}

void md_rival_record_player(const MdFightState *fight, const MdIntent *player_intent)
{
    if (g_rival.frozen) {
        return; /* Rematch Past Self — no new demos */
    }
    if (!g_rival.ready || fight == NULL || player_intent == NULL || fight->round_over) {
        return;
    }

    g_rival.tick += 1;
    if ((g_rival.tick % MD_RIVAL_RECORD_STRIDE) != 0) {
        return;
    }

    const MdFighter *self = &fight->fighters[MD_FIGHTER_PLAYER];
    const MdFighter *opp = &fight->fighters[MD_FIGHTER_RIVAL];
    float dist = md_obs_fighter_dist(self, opp);
    float light_r = md_obs_weapon_light_reach(self->weapon) + self->radius + opp->radius;
    float heavy_r = md_obs_weapon_heavy_reach(self->weapon) + self->radius + opp->radius;

    int move = md_obs_encode_move(player_intent->move);
    int btn = md_obs_encode_button(player_intent);

    /* Don't teach "attack the air": strip out-of-range attack labels. */
    if ((btn == MD_BTN_LIGHT || btn == MD_BTN_HEAVY || btn == MD_BTN_FINISHER) &&
        dist > heavy_r + 0.75f) {
        btn = MD_BTN_NONE;
    }
    if (btn == MD_BTN_HEAVY && dist > heavy_r + 0.35f && dist <= light_r + 0.35f) {
        btn = MD_BTN_LIGHT; /* closer to what actually makes sense */
    }

    bool idle = (move == 0 && btn == MD_BTN_NONE);
    if (idle) {
        g_rival.idle_skip += 1;
        if ((g_rival.idle_skip % MD_RIVAL_IDLE_KEEP_EVERY) != 0) {
            return; /* downsample standing around */
        }
    }

    unsigned char weight = 1;
    if (btn == MD_BTN_LIGHT || btn == MD_BTN_HEAVY || btn == MD_BTN_FINISHER) {
        weight = (dist <= heavy_r + 0.25f) ? 4 : 1;
    } else if (btn == MD_BTN_BLOCK &&
               (opp->attack.phase == MD_PHASE_STARTUP || opp->attack.phase == MD_PHASE_ACTIVE)) {
        weight = 3;
    } else if (move != 0) {
        weight = 2;
    } else if (btn == MD_BTN_DASH) {
        weight = 2;
    }

    MdRivalSample sample;
    memset(&sample, 0, sizeof(sample));
    md_obs_build(fight, self, opp, sample.obs);
    sample.move = move;
    sample.btn = btn;
    sample.weight = weight;

    g_rival.buffer[g_rival.buffer_write] = sample;
    g_rival.buffer_write = (g_rival.buffer_write + 1) % MD_RIVAL_BUFFER_CAP;
    if (g_rival.buffer_count < MD_RIVAL_BUFFER_CAP) {
        g_rival.buffer_count += 1;
    }
    g_rival.samples_seen += 1;
}

void md_rival_on_round_end(void)
{
    if (g_rival.frozen) {
        return; /* frozen past-self does not train */
    }
    if (!g_rival.ready || g_rival.buffer_count < 24) {
        md_rival_recompute_awakening();
        return;
    }

    float loss_sum = 0.0f;
    int steps = MD_RIVAL_TRAIN_STEPS;
    for (int i = 0; i < steps; ++i) {
        int idx = md_rival_pick_weighted_index();
        const MdRivalSample *s = &g_rival.buffer[idx];
        loss_sum += md_mlp_train_sample(&g_rival.net, s->obs, s->move, s->btn, MD_RIVAL_TRAIN_LR);
    }
    g_rival.last_loss = loss_sum / (float)steps;
    g_rival.last_accuracy = md_rival_eval_accuracy(MD_RIVAL_EVAL_BATCH);
    md_rival_recompute_awakening();
}

void md_rival_on_match_end(void)
{
    if (!g_rival.ready || g_rival.frozen) {
        return;
    }
    md_rival_ensure_saves_dir();
    md_mlp_save(&g_rival.net, MD_RIVAL_SAVE_PATH);
    /* Refresh snapshot after a live match so Past Self stays recent. */
    md_rival_capture_snapshot();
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
