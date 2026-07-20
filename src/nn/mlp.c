#include "nn/mlp.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static uint32_t md_xorshift32(uint32_t *state)
{
    uint32_t x = *state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    *state = x;
    return x;
}

static float md_rand_uniform(uint32_t *state, float lo, float hi)
{
    float u = (md_xorshift32(state) & 0xFFFFFF) / (float)0xFFFFFF;
    return lo + (hi - lo) * u;
}

void md_mlp_init_random(MdMlp *net, uint32_t seed)
{
    if (net == NULL) {
        return;
    }
    memset(net, 0, sizeof(*net));
    if (seed == 0) {
        seed = 0xC0FFEEu;
    }
    uint32_t rng = seed;

    /* He-ish scale for ReLU: ~sqrt(2/fan_in). */
    float s1 = sqrtf(2.0f / (float)MD_NN_INPUT) * 0.5f;
    float s2 = sqrtf(2.0f / (float)MD_NN_HIDDEN) * 0.5f;
    float sm = sqrtf(1.0f / (float)MD_NN_HIDDEN) * 0.5f;

    for (int i = 0; i < MD_NN_HIDDEN; ++i) {
        for (int j = 0; j < MD_NN_INPUT; ++j) {
            net->w1[i][j] = md_rand_uniform(&rng, -s1, s1);
        }
        net->b1[i] = 0.0f;
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            net->w2[i][j] = md_rand_uniform(&rng, -s2, s2);
        }
        net->b2[i] = 0.0f;
    }
    for (int i = 0; i < MD_NN_MOVE_CLASSES; ++i) {
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            net->w_move[i][j] = md_rand_uniform(&rng, -sm, sm);
        }
        net->b_move[i] = 0.0f;
    }
    for (int i = 0; i < MD_NN_BTN_CLASSES; ++i) {
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            net->w_btn[i][j] = md_rand_uniform(&rng, -sm, sm);
        }
        net->b_btn[i] = 0.0f;
    }
}

void md_mlp_softmax(const float *logits, float *prob, int n)
{
    float maxv = logits[0];
    for (int i = 1; i < n; ++i) {
        if (logits[i] > maxv) {
            maxv = logits[i];
        }
    }
    float sum = 0.0f;
    for (int i = 0; i < n; ++i) {
        prob[i] = expf(logits[i] - maxv);
        sum += prob[i];
    }
    if (sum < 1e-12f) {
        sum = 1e-12f;
    }
    for (int i = 0; i < n; ++i) {
        prob[i] /= sum;
    }
}

int md_mlp_argmax(const float *v, int n)
{
    int best = 0;
    for (int i = 1; i < n; ++i) {
        if (v[i] > v[best]) {
            best = i;
        }
    }
    return best;
}

void md_mlp_forward(const MdMlp *net, const float *x, MdMlpScratch *s)
{
    for (int i = 0; i < MD_NN_HIDDEN; ++i) {
        float a = net->b1[i];
        for (int j = 0; j < MD_NN_INPUT; ++j) {
            a += net->w1[i][j] * x[j];
        }
        s->h1[i] = (a > 0.0f) ? a : 0.0f;
    }
    for (int i = 0; i < MD_NN_HIDDEN; ++i) {
        float a = net->b2[i];
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            a += net->w2[i][j] * s->h1[j];
        }
        s->h2[i] = (a > 0.0f) ? a : 0.0f;
    }
    for (int i = 0; i < MD_NN_MOVE_CLASSES; ++i) {
        float a = net->b_move[i];
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            a += net->w_move[i][j] * s->h2[j];
        }
        s->move_logits[i] = a;
    }
    for (int i = 0; i < MD_NN_BTN_CLASSES; ++i) {
        float a = net->b_btn[i];
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            a += net->w_btn[i][j] * s->h2[j];
        }
        s->btn_logits[i] = a;
    }
    md_mlp_softmax(s->move_logits, s->move_prob, MD_NN_MOVE_CLASSES);
    md_mlp_softmax(s->btn_logits, s->btn_prob, MD_NN_BTN_CLASSES);
}

float md_mlp_train_sample(MdMlp *net, const float *x, int move_label, int btn_label, float lr)
{
    if (net == NULL || x == NULL || lr <= 0.0f) {
        return 0.0f;
    }
    if (move_label < 0 || move_label >= MD_NN_MOVE_CLASSES) {
        move_label = 0;
    }
    if (btn_label < 0 || btn_label >= MD_NN_BTN_CLASSES) {
        btn_label = 0;
    }

    MdMlpScratch s;
    md_mlp_forward(net, x, &s);

    float loss = 0.0f;
    float pm = s.move_prob[move_label];
    float pb = s.btn_prob[btn_label];
    if (pm < 1e-8f) {
        pm = 1e-8f;
    }
    if (pb < 1e-8f) {
        pb = 1e-8f;
    }
    loss = -logf(pm) - logf(pb);

    /* Softmax + CE gradient: dL/dlogit_i = p_i - 1[i==y] */
    float d_move[MD_NN_MOVE_CLASSES];
    float d_btn[MD_NN_BTN_CLASSES];
    for (int i = 0; i < MD_NN_MOVE_CLASSES; ++i) {
        d_move[i] = s.move_prob[i];
    }
    d_move[move_label] -= 1.0f;
    for (int i = 0; i < MD_NN_BTN_CLASSES; ++i) {
        d_btn[i] = s.btn_prob[i];
    }
    d_btn[btn_label] -= 1.0f;

    /* Backprop into h2 */
    float dh2[MD_NN_HIDDEN];
    memset(dh2, 0, sizeof(dh2));
    for (int i = 0; i < MD_NN_MOVE_CLASSES; ++i) {
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            dh2[j] += d_move[i] * net->w_move[i][j];
        }
    }
    for (int i = 0; i < MD_NN_BTN_CLASSES; ++i) {
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            dh2[j] += d_btn[i] * net->w_btn[i][j];
        }
    }
    for (int j = 0; j < MD_NN_HIDDEN; ++j) {
        if (s.h2[j] <= 0.0f) {
            dh2[j] = 0.0f;
        }
    }

    /* Update move/btn heads */
    for (int i = 0; i < MD_NN_MOVE_CLASSES; ++i) {
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            net->w_move[i][j] -= lr * d_move[i] * s.h2[j];
        }
        net->b_move[i] -= lr * d_move[i];
    }
    for (int i = 0; i < MD_NN_BTN_CLASSES; ++i) {
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            net->w_btn[i][j] -= lr * d_btn[i] * s.h2[j];
        }
        net->b_btn[i] -= lr * d_btn[i];
    }

    /* Backprop into h1 through W2 */
    float dh1[MD_NN_HIDDEN];
    memset(dh1, 0, sizeof(dh1));
    for (int i = 0; i < MD_NN_HIDDEN; ++i) {
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            dh1[j] += dh2[i] * net->w2[i][j];
        }
    }
    for (int j = 0; j < MD_NN_HIDDEN; ++j) {
        if (s.h1[j] <= 0.0f) {
            dh1[j] = 0.0f;
        }
    }

    /* Update W2/b2 */
    for (int i = 0; i < MD_NN_HIDDEN; ++i) {
        for (int j = 0; j < MD_NN_HIDDEN; ++j) {
            net->w2[i][j] -= lr * dh2[i] * s.h1[j];
        }
        net->b2[i] -= lr * dh2[i];
    }

    /* Update W1/b1 */
    for (int i = 0; i < MD_NN_HIDDEN; ++i) {
        for (int j = 0; j < MD_NN_INPUT; ++j) {
            net->w1[i][j] -= lr * dh1[i] * x[j];
        }
        net->b1[i] -= lr * dh1[i];
    }

    return loss;
}

bool md_mlp_save(const MdMlp *net, const char *path)
{
    if (net == NULL || path == NULL) {
        return false;
    }
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        return false;
    }
    uint32_t magic = MD_NN_MAGIC;
    int32_t dims[4] = {MD_NN_INPUT, MD_NN_HIDDEN, MD_NN_MOVE_CLASSES, MD_NN_BTN_CLASSES};
    bool ok = true;
    ok = ok && fwrite(&magic, sizeof(magic), 1, f) == 1;
    ok = ok && fwrite(dims, sizeof(dims), 1, f) == 1;
    ok = ok && fwrite(net, sizeof(*net), 1, f) == 1;
    fclose(f);
    return ok;
}

bool md_mlp_load(MdMlp *net, const char *path)
{
    if (net == NULL || path == NULL) {
        return false;
    }
    FILE *f = fopen(path, "rb");
    if (f == NULL) {
        return false;
    }
    uint32_t magic = 0;
    int32_t dims[4] = {0};
    bool ok = fread(&magic, sizeof(magic), 1, f) == 1;
    ok = ok && fread(dims, sizeof(dims), 1, f) == 1;
    if (!ok || magic != MD_NN_MAGIC || dims[0] != MD_NN_INPUT || dims[1] != MD_NN_HIDDEN ||
        dims[2] != MD_NN_MOVE_CLASSES || dims[3] != MD_NN_BTN_CLASSES) {
        fclose(f);
        return false;
    }
    ok = fread(net, sizeof(*net), 1, f) == 1;
    fclose(f);
    return ok;
}
