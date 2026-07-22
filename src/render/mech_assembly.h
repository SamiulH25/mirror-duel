#ifndef MIRROR_DUEL_MECH_ASSEMBLY_H
#define MIRROR_DUEL_MECH_ASSEMBLY_H

#include "loadout/loadout.h"
#include "parts/parts.h"

#include <stdbool.h>

typedef struct MdMechMountXform {
    float mount_x;
    float mount_y;
    float mount_z;
    float stow_yaw;
    float stow_pitch;
    float rail_len;
    float rail_bulk;
    float dim_mul;
    bool left_hand;
} MdMechMountXform;

typedef struct MdMechCoreVis {
    float torso_w;
    float torso_h;
    float torso_d;
    float hip_w;
    float hip_h;
} MdMechCoreVis;

typedef struct MdMechArmVis {
    float pauldron_w;
    float pauldron_h;
    float rail_len;
    float rail_bulk;
} MdMechArmVis;

const char *md_mech_leg_architecture_name(MdLegType leg);
const char *md_mech_visual_profile(MdPartId part_id);
const char *md_mech_support_label(MdPartId support_id);

void md_mech_core_vis_from_profile(const char *profile, MdMechCoreVis *out);
void md_mech_arm_vis_from_profile(const char *profile, MdMechArmVis *out);

int md_mech_weapon_from_part(MdPartId weapon_part);
bool md_mech_mount_xform(MdPartId arms_id, bool left_hand, float radius, float height, float cx,
                         float cz, float base_y, float fx, float fz, float sx, float sz,
                         bool active_hand, bool stowed, float hard_swap_open,
                         MdMechMountXform *out);

float md_mech_gait_phase(float anim_time, float speed);
void md_mech_leg_stride(MdLegType leg, float phase, int leg_index, float speed,
                        float *stride_x, float *lift_y, float *knee_bend);

#endif /* MIRROR_DUEL_MECH_ASSEMBLY_H */
