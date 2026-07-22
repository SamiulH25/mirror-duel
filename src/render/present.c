#include "render/present.h"

#include "audio/audio.h"

#include <math.h>
#include <stddef.h>
#include <string.h>

/* Wall-clock beat lengths (seconds). */
static const float MD_PRESENT_STAREDOWN_DUR = 1.55f;
static const float MD_PRESENT_KO_DUR = 1.10f;
static const float MD_PRESENT_RINGOUT_DUR = 1.40f;
static const float MD_PRESENT_REFORM_DUR = 1.00f;
static const float MD_PRESENT_BANNER_DUR = 0.60f;

static const float MD_PRESENT_KO_SCALE = 0.22f;
static const float MD_PRESENT_RINGOUT_SCALE = 0.42f;

static const float MD_PRESENT_KO_ZOOM = 0.72f;
static const float MD_PRESENT_RINGOUT_ZOOM = 0.52f;
static const float MD_PRESENT_STARE_ZOOM = 0.20f;
static const float MD_PRESENT_REFORM_ZOOM = 0.18f;

static const float MD_PRESENT_RINGOUT_FALL_SPEED = 10.5f;
static const float MD_PRESENT_RINGOUT_OUTWARD = 2.6f;

static void md_present_set_fighting(MdPresentState *p)
{
    p->phase = MD_PRESENT_FIGHTING;
    p->timer = 0.0f;
    p->time_scale = 1.0f;
    p->cam_zoom = 0.0f;
    p->focus_fighter = -1;
    p->skip_requested = false;
}

static void md_present_begin_banner(MdFightState *fight)
{
    MdPresentState *p = &fight->present;
    p->phase = MD_PRESENT_ROUND_BANNER;
    p->timer = MD_PRESENT_BANNER_DUR;
    p->time_scale = 1.0f;
    p->cam_zoom = 0.08f;
    /* Keep last focus (winner or fallen) for a soft hold. */
    p->skip_requested = false;
}

void md_present_reset(MdPresentState *p)
{
    if (p == NULL) {
        return;
    }
    memset(p, 0, sizeof(*p));
    p->phase = MD_PRESENT_NONE;
    p->time_scale = 1.0f;
    p->focus_fighter = -1;
}

void md_present_begin_staredown(MdFightState *fight)
{
    if (fight == NULL) {
        return;
    }
    MdPresentState *p = &fight->present;
    p->phase = MD_PRESENT_STAREDOWN;
    p->timer = MD_PRESENT_STAREDOWN_DUR;
    p->time_scale = 1.0f;
    p->cam_zoom = MD_PRESENT_STARE_ZOOM;
    p->focus_fighter = -1;
    p->skip_requested = false;

    /* Idle facing each other at round start positions. */
    fight->fighters[MD_FIGHTER_PLAYER].velocity = (Vector3){0.0f, 0.0f, 0.0f};
    fight->fighters[MD_FIGHTER_RIVAL].velocity = (Vector3){0.0f, 0.0f, 0.0f};
    fight->fighters[MD_FIGHTER_PLAYER].facing_yaw = 0.0f;
    fight->fighters[MD_FIGHTER_RIVAL].facing_yaw = PI;
}

void md_present_begin_ko(MdFightState *fight, int focus_fighter)
{
    if (fight == NULL) {
        return;
    }
    MdPresentState *p = &fight->present;
    p->phase = MD_PRESENT_KO_SLOWMO;
    p->timer = MD_PRESENT_KO_DUR;
    p->time_scale = MD_PRESENT_KO_SCALE;
    /* RF7: Descent KO leans in slightly harder for trailer-readable ceremony. */
    p->cam_zoom = fight->rift_run_active ? (MD_PRESENT_KO_ZOOM + 0.10f) : MD_PRESENT_KO_ZOOM;
    if (p->cam_zoom > 0.92f) {
        p->cam_zoom = 0.92f;
    }
    p->focus_fighter = focus_fighter;
    p->skip_requested = false;
    fight->round_end_timer = 0.0f;
    if (fight->rift_run_active && 0.55f > fight->camera_shake) {
        fight->camera_shake = 0.55f;
    }
}

void md_present_begin_ringout(MdFightState *fight, int fallen_fighter)
{
    if (fight == NULL) {
        return;
    }
    MdPresentState *p = &fight->present;
    p->phase = MD_PRESENT_RINGOUT;
    p->timer = MD_PRESENT_RINGOUT_DUR;
    p->time_scale = MD_PRESENT_RINGOUT_SCALE;
    p->cam_zoom = MD_PRESENT_RINGOUT_ZOOM;
    p->focus_fighter = fallen_fighter;
    p->skip_requested = false;
    fight->round_end_timer = 0.0f;

    if (fallen_fighter >= 0 && fallen_fighter < MD_MAX_FIGHTERS) {
        MdFighter *f = &fight->fighters[fallen_fighter];
        f->velocity.x *= 0.25f;
        f->velocity.z *= 0.25f;
        f->velocity.y = -MD_PRESENT_RINGOUT_FALL_SPEED;
    }
}

void md_present_begin_reform(MdFightState *fight)
{
    if (fight == NULL) {
        return;
    }
    MdPresentState *p = &fight->present;
    p->phase = MD_PRESENT_REFORM;
    p->timer = MD_PRESENT_REFORM_DUR;
    p->time_scale = 1.0f;
    p->cam_zoom = MD_PRESENT_REFORM_ZOOM;
    p->focus_fighter = (int)MD_FIGHTER_RIVAL;
    p->skip_requested = false;
    md_audio_play(MD_SFX_REFORM);
}

void md_present_begin_timeup(MdFightState *fight)
{
    if (fight == NULL) {
        return;
    }
    md_present_begin_banner(fight);
    fight->present.focus_fighter = fight->round_winner;
}

bool md_present_blocks_gameplay(const MdPresentState *p)
{
    if (p == NULL) {
        return false;
    }
    switch (p->phase) {
    case MD_PRESENT_STAREDOWN:
    case MD_PRESENT_KO_SLOWMO:
    case MD_PRESENT_RINGOUT:
    case MD_PRESENT_REFORM:
    case MD_PRESENT_ROUND_BANNER:
        return true;
    case MD_PRESENT_FIGHTING:
    case MD_PRESENT_NONE:
    default:
        return false;
    }
}

bool md_present_should_hold_round(const MdPresentState *p)
{
    if (p == NULL) {
        return false;
    }
    switch (p->phase) {
    case MD_PRESENT_KO_SLOWMO:
    case MD_PRESENT_RINGOUT:
    case MD_PRESENT_ROUND_BANNER:
    case MD_PRESENT_REFORM:
        return true;
    default:
        return false;
    }
}

void md_present_request_skip(MdPresentState *p)
{
    if (p == NULL) {
        return;
    }
    if (p->phase == MD_PRESENT_STAREDOWN || p->phase == MD_PRESENT_REFORM ||
        p->phase == MD_PRESENT_KO_SLOWMO || p->phase == MD_PRESENT_RINGOUT) {
        p->skip_requested = true;
    }
}

float md_present_update(MdFightState *fight, float real_dt)
{
    if (fight == NULL) {
        return real_dt;
    }

    MdPresentState *p = &fight->present;
    if (real_dt < 0.0f) {
        real_dt = 0.0f;
    }
    if (real_dt > 0.1f) {
        real_dt = 0.1f;
    }

    /* Visual ring-out fall (owned by present, not combat integrate). */
    if (p->phase == MD_PRESENT_RINGOUT && p->focus_fighter >= 0 &&
        p->focus_fighter < MD_MAX_FIGHTERS) {
        MdFighter *fallen = &fight->fighters[p->focus_fighter];
        float fall = MD_PRESENT_RINGOUT_FALL_SPEED * real_dt;
        if (fallen->velocity.y < 0.0f) {
            fall = -fallen->velocity.y * real_dt;
        }
        fallen->position.y -= fall;
        /* Drift slightly outward while falling. */
        float hx = fallen->position.x;
        float hz = fallen->position.z;
        float horiz = sqrtf(hx * hx + hz * hz);
        if (horiz > 0.05f) {
            float push = MD_PRESENT_RINGOUT_OUTWARD * real_dt;
            fallen->position.x += (hx / horiz) * push;
            fallen->position.z += (hz / horiz) * push;
        }
    }

    if (p->skip_requested) {
        p->skip_requested = false;
        if (p->phase == MD_PRESENT_STAREDOWN) {
            md_present_set_fighting(p);
            return real_dt * p->time_scale;
        }
        if (p->phase == MD_PRESENT_KO_SLOWMO || p->phase == MD_PRESENT_RINGOUT) {
            md_present_begin_banner(fight);
            return real_dt * p->time_scale;
        }
        if (p->phase == MD_PRESENT_REFORM) {
            md_present_reset(p);
            return real_dt * p->time_scale;
        }
    }

    if (p->timer > 0.0f) {
        p->timer -= real_dt;
        if (p->timer < 0.0f) {
            p->timer = 0.0f;
        }
    }

    if (p->timer <= 0.0f) {
        switch (p->phase) {
        case MD_PRESENT_STAREDOWN:
            md_present_set_fighting(p);
            break;
        case MD_PRESENT_KO_SLOWMO:
        case MD_PRESENT_RINGOUT:
            md_present_begin_banner(fight);
            break;
        case MD_PRESENT_ROUND_BANNER: {
            int need = fight->rounds_to_win > 0 ? fight->rounds_to_win : MD_ROUNDS_TO_WIN_DEFAULT;
            bool end_match = fight->match_over;
            if (!end_match && fight->round_winner == (int)MD_FIGHTER_PLAYER &&
                fight->player_wins + 1 >= need) {
                end_match = true;
            } else if (!end_match && fight->round_winner == (int)MD_FIGHTER_RIVAL &&
                       fight->rival_wins + 1 >= need) {
                end_match = true;
            }
            if (end_match) {
                md_present_reset(p);
            } else {
                md_present_begin_reform(fight);
            }
            break;
        }
        case MD_PRESENT_REFORM:
            /* Hold released — fight awards / resets, then starts next staredown. */
            md_present_reset(p);
            break;
        case MD_PRESENT_FIGHTING:
        case MD_PRESENT_NONE:
        default:
            break;
        }
    }

    float scale = p->time_scale;
    if (scale < 0.05f) {
        scale = 0.05f;
    }
    if (scale > 1.0f) {
        scale = 1.0f;
    }
    return real_dt * scale;
}
