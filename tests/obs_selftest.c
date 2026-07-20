/* Encode/decode + obs size sanity (links fight types via raylib). */
#include "rival/obs.h"
#include "nn/mlp.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static int g_fails;

static void expect(const char *n, int c)
{
    if (!c) {
        fprintf(stderr, "FAIL: %s\n", n);
        g_fails++;
    } else {
        printf("ok: %s\n", n);
    }
}

int main(void)
{
    /* Encode idle / cardinal dirs. */
    expect("idle", md_obs_encode_move((Vector2){0, 0}) == 0);
    expect("east", md_obs_encode_move((Vector2){1, 0}) == 3);
    expect("west", md_obs_encode_move((Vector2){-1, 0}) == 7);
    expect("north_z", md_obs_encode_move((Vector2){0, 1}) == 1);
    expect("south_z", md_obs_encode_move((Vector2){0, -1}) == 5);

    MdIntent in = {0};
    in.light = true;
    expect("btn light", md_obs_encode_button(&in) == MD_BTN_LIGHT);

    MdIntent out;
    md_obs_decode_intent(3, MD_BTN_BLOCK, &out);
    expect("decode east x", fabsf(out.move.x - 1.0f) < 0.01f);
    expect("decode block", out.block);

    /* Obs fill should write all 40 slots without crashing. */
    MdFightState fight;
    memset(&fight, 0, sizeof(fight));
    fight.arena_radius = MD_ARENA_RADIUS;
    MdFighter a = {0}, b = {0};
    a.position = (Vector3){-5, 0, 0};
    b.position = (Vector3){5, 0, 0};
    a.hp = a.hp_max = 100;
    b.hp = b.hp_max = 100;
    a.weapon = MD_WEAPON_EMBER_BLADES;
    float obs[MD_NN_INPUT];
    md_obs_build(&fight, &a, &b, obs);
    float sum = 0;
    for (int i = 0; i < MD_NN_INPUT; ++i) {
        sum += fabsf(obs[i]);
    }
    expect("obs non-trivial", sum > 0.5f);
    expect("MD_NN_INPUT is 40", MD_NN_INPUT == 40);

    if (g_fails) {
        fprintf(stderr, "%d failed\n", g_fails);
        return 1;
    }
    printf("ALL OBS TESTS PASSED\n");
    return 0;
}
