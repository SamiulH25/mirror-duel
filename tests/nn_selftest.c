/* Headless self-test for the hand-rolled MLP (no raylib).
 * Build: make test
 */

#include "nn/mlp.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_fails = 0;

static void expect_true(const char *name, int cond)
{
    if (!cond) {
        fprintf(stderr, "FAIL: %s\n", name);
        g_fails += 1;
    } else {
        printf("ok: %s\n", name);
    }
}

static void fill_obs_rule(float *obs, int pattern)
{
    memset(obs, 0, sizeof(float) * MD_NN_INPUT);
    /* Pattern A: opp to the +X side → move east + light */
    if (pattern == 0) {
        obs[0] = 0.8f; /* rel_x */
        obs[4] = 0.5f; /* dist */
    } else {
        /* Pattern B: opp to the -X side → move west + block */
        obs[0] = -0.8f;
        obs[4] = 0.5f;
    }
}

int main(void)
{
    MdMlp net;
    md_mlp_init_random(&net, 42u);

    /* Train on a tiny deterministic imitation task. */
    const int epochs = 400;
    float loss_acc = 0.0f;
    for (int e = 0; e < epochs; ++e) {
        for (int p = 0; p < 2; ++p) {
            float obs[MD_NN_INPUT];
            fill_obs_rule(obs, p);
            int move = (p == 0) ? 3 : 7; /* east / west */
            int btn = (p == 0) ? 1 : 4;  /* light / block */
            loss_acc += md_mlp_train_sample(&net, obs, move, btn, 0.05f);
        }
    }
    loss_acc /= (float)(epochs * 2);
    printf("avg train loss: %.4f\n", loss_acc);

    MdMlpScratch s;
    float obs[MD_NN_INPUT];
    int correct = 0;
    for (int p = 0; p < 2; ++p) {
        fill_obs_rule(obs, p);
        md_mlp_forward(&net, obs, &s);
        int pm = md_mlp_argmax(s.move_prob, MD_NN_MOVE_CLASSES);
        int pb = md_mlp_argmax(s.btn_prob, MD_NN_BTN_CLASSES);
        int want_m = (p == 0) ? 3 : 7;
        int want_b = (p == 0) ? 1 : 4;
        printf("pattern %d -> move %d (want %d) btn %d (want %d)\n", p, pm, want_m, pb, want_b);
        if (pm == want_m && pb == want_b) {
            correct += 1;
        }
    }
    expect_true("imitation converges both patterns", correct == 2);
    expect_true("loss decreased below 0.6", loss_acc < 0.6f);

    /* Save / load round-trip. */
    const char *path = "saves/test_nn.mdweights";
#ifdef _WIN32
    _mkdir("saves");
#else
    system("mkdir -p saves");
#endif
    expect_true("save weights", md_mlp_save(&net, path));

    MdMlp loaded;
    memset(&loaded, 0, sizeof(loaded));
    expect_true("load weights", md_mlp_load(&loaded, path));

    fill_obs_rule(obs, 0);
    MdMlpScratch a, b;
    md_mlp_forward(&net, obs, &a);
    md_mlp_forward(&loaded, obs, &b);
    float diff = 0.0f;
    for (int i = 0; i < MD_NN_MOVE_CLASSES; ++i) {
        diff += fabsf(a.move_logits[i] - b.move_logits[i]);
    }
    for (int i = 0; i < MD_NN_BTN_CLASSES; ++i) {
        diff += fabsf(a.btn_logits[i] - b.btn_logits[i]);
    }
    printf("save/load logit diff: %.6f\n", diff);
    expect_true("save/load preserves logits", diff < 1e-4f);

    /* Softmax sanity. */
    float logits[3] = {1.0f, 2.0f, 3.0f};
    float prob[3];
    md_mlp_softmax(logits, prob, 3);
    float sum = prob[0] + prob[1] + prob[2];
    expect_true("softmax sums to 1", fabsf(sum - 1.0f) < 1e-5f);
    expect_true("softmax argmax last", md_mlp_argmax(prob, 3) == 2);

    if (g_fails == 0) {
        printf("\nALL TESTS PASSED\n");
        return 0;
    }
    fprintf(stderr, "\n%d TEST(S) FAILED\n", g_fails);
    return 1;
}
