#ifndef MIRROR_DUEL_MLP_H
#define MIRROR_DUEL_MLP_H

#include <stdbool.h>
#include <stdint.h>

/* Two-head MLP: obs -> h1(ReLU) -> h2(ReLU) -> move logits | button logits.
 * Hand-rolled SGD + cross-entropy. No external ML libs. */

#define MD_NN_INPUT 42 /* RF2: +hard_swap_open + active_hardpoint */
#define MD_NN_HIDDEN 64
#define MD_NN_MOVE_CLASSES 9  /* idle + 8 dirs */
#define MD_NN_BTN_CLASSES 7   /* none, light, heavy, dash, block, finisher, hard_swap */

#define MD_NN_MAGIC 0x4D445231u /* 'MDR1' */

typedef struct MdMlp {
    /* Layer 1: input -> hidden */
    float w1[MD_NN_HIDDEN][MD_NN_INPUT];
    float b1[MD_NN_HIDDEN];
    /* Layer 2: hidden -> hidden */
    float w2[MD_NN_HIDDEN][MD_NN_HIDDEN];
    float b2[MD_NN_HIDDEN];
    /* Heads */
    float w_move[MD_NN_MOVE_CLASSES][MD_NN_HIDDEN];
    float b_move[MD_NN_MOVE_CLASSES];
    float w_btn[MD_NN_BTN_CLASSES][MD_NN_HIDDEN];
    float b_btn[MD_NN_BTN_CLASSES];
} MdMlp;

typedef struct MdMlpScratch {
    float h1[MD_NN_HIDDEN];
    float h2[MD_NN_HIDDEN];
    float move_logits[MD_NN_MOVE_CLASSES];
    float btn_logits[MD_NN_BTN_CLASSES];
    float move_prob[MD_NN_MOVE_CLASSES];
    float btn_prob[MD_NN_BTN_CLASSES];
} MdMlpScratch;

void md_mlp_init_random(MdMlp *net, uint32_t seed);
void md_mlp_forward(const MdMlp *net, const float *x, MdMlpScratch *s);

/* One SGD step on a single labeled sample. Returns total CE loss. */
float md_mlp_train_sample(MdMlp *net, const float *x, int move_label, int btn_label, float lr);

/* Softmax argmax helpers. */
int md_mlp_argmax(const float *v, int n);
void md_mlp_softmax(const float *logits, float *prob, int n);

bool md_mlp_save(const MdMlp *net, const char *path);
bool md_mlp_load(MdMlp *net, const char *path);

#endif /* MIRROR_DUEL_MLP_H */
