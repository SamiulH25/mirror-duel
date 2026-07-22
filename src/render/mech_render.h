#ifndef MIRROR_DUEL_MECH_RENDER_H
#define MIRROR_DUEL_MECH_RENDER_H

#include "core/types.h"
#include "loadout/loadout.h"

typedef struct MdMechDrawOpts {
    float anim_time;
    int awakening_stage;
    float plating_pulse;
    bool reduce_flash;
    float cold_copy;
    float hard_swap_open;
    bool hard_swap_active;
} MdMechDrawOpts;

typedef struct MdMechDrawPose {
    Vector3 position;
    Vector3 velocity;
    float facing_yaw;
    float radius;
    bool ember_team;
    float hit_stun;
    bool blocking;
    float dash_timer;
    const MdAttackState *attack;
    float en_current;
    float en_max;
} MdMechDrawPose;

void md_mech_draw_opts_default(MdMechDrawOpts *opts);
void md_mech_draw_pose_from_fighter(MdMechDrawPose *pose, const MdFighter *f);

void md_mech_render_draw(const MdMechLoadout *loadout, const MdDerivedStats *stats,
                         const MdMechDrawPose *pose, const MdMechDrawOpts *opts);

void md_mech_render_preview(const MdMechLoadout *loadout, const MdDerivedStats *stats,
                            float preview_yaw, float anim_time, bool ember_team);

void md_mech_render_fighter_ex(const MdFighter *f, int awakening_stage, float plating_pulse,
                               bool reduce_flash, float cold_copy, float hard_swap_open,
                               bool hard_swap_active);

#endif /* MIRROR_DUEL_MECH_RENDER_H */
