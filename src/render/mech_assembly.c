#include "render/mech_assembly.h"

#include <math.h>
#include <string.h>

const char *md_mech_leg_architecture_name(MdLegType leg)
{
    switch (leg) {
    case MD_LEG_BIPED:
        return "BIPED WALKER";
    case MD_LEG_REVERSE_JOINT:
        return "REVERSE-JOINT";
    case MD_LEG_QUADRUPED:
        return "QUADRUPED";
    case MD_LEG_TANK:
        return "TREAD HULL";
    default:
        return "UNKNOWN";
    }
}

const char *md_mech_visual_profile(MdPartId part_id)
{
    const MdPartDef *def = md_part_def(part_id);
    if (def == NULL || def->visual_profile == NULL) {
        return "unknown";
    }
    return def->visual_profile;
}

const char *md_mech_support_label(MdPartId support_id)
{
    const MdPartDef *def = md_part_def(support_id);
    if (def == NULL) {
        return "NONE";
    }
    return def->name;
}

void md_mech_core_vis_from_profile(const char *profile, MdMechCoreVis *out)
{
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->torso_w = 1.12f;
    out->torso_h = 0.58f;
    out->torso_d = 0.90f;
    out->hip_w = 1.30f;
    out->hip_h = 0.38f;
    if (profile == NULL) {
        return;
    }
    if (strcmp(profile, "core_light") == 0) {
        out->torso_w = 0.98f;
        out->torso_h = 0.52f;
        out->torso_d = 0.78f;
        out->hip_w = 1.12f;
        out->hip_h = 0.30f;
    } else if (strcmp(profile, "core_heavy") == 0) {
        out->torso_w = 1.28f;
        out->torso_h = 0.66f;
        out->torso_d = 1.02f;
        out->hip_w = 1.42f;
        out->hip_h = 0.44f;
    }
}

void md_mech_arm_vis_from_profile(const char *profile, MdMechArmVis *out)
{
    if (out == NULL) {
        return;
    }
    memset(out, 0, sizeof(*out));
    out->pauldron_w = 0.82f;
    out->pauldron_h = 0.48f;
    out->rail_len = 0.62f;
    out->rail_bulk = 0.26f;
    if (profile == NULL) {
        return;
    }
    if (strcmp(profile, "arms_stabilizer") == 0) {
        out->pauldron_w = 0.92f;
        out->pauldron_h = 0.52f;
        out->rail_len = 0.70f;
        out->rail_bulk = 0.30f;
    } else if (strcmp(profile, "arms_response") == 0) {
        out->pauldron_w = 0.72f;
        out->pauldron_h = 0.40f;
        out->rail_len = 0.56f;
        out->rail_bulk = 0.22f;
    } else if (strcmp(profile, "arms_heavy") == 0) {
        out->pauldron_w = 1.02f;
        out->pauldron_h = 0.56f;
        out->rail_len = 0.78f;
        out->rail_bulk = 0.34f;
    }
}

int md_mech_weapon_from_part(MdPartId weapon_part)
{
    const MdPartDef *def = md_part_def(weapon_part);
    if (def == NULL ||
        (def->slot != MD_PART_SLOT_WEAPON_LEFT && def->slot != MD_PART_SLOT_WEAPON_RIGHT)) {
        return -1;
    }
    return md_part_weapon_link(weapon_part);
}

bool md_mech_mount_xform(MdPartId arms_id, bool left_hand, float radius, float height, float cx,
                         float cz, float base_y, float fx, float fz, float sx, float sz,
                         bool active_hand, bool stowed, float hard_swap_open,
                         MdMechMountXform *out)
{
    if (out == NULL) {
        return false;
    }
    memset(out, 0, sizeof(*out));
    out->left_hand = left_hand;
    const char *arm_profile = md_mech_visual_profile(arms_id);
    MdMechArmVis av;
    md_mech_arm_vis_from_profile(arm_profile, &av);

    float side = left_hand ? 1.0f : -1.0f;
    float ox = sx * side;
    float oz = sz * side;
    float reach = radius * (1.12f + av.rail_len * 0.65f);
    float hy = base_y + height * 0.54f;

    out->rail_len = radius * av.rail_len;
    out->rail_bulk = radius * av.rail_bulk;
    out->mount_x = cx + ox * reach;
    out->mount_y = hy;
    out->mount_z = cz + oz * reach;

    out->stow_yaw = 0.0f;
    out->stow_pitch = 0.0f;
    out->dim_mul = 1.0f;

    if (stowed && !active_hand) {
        out->stow_yaw = side * 0.55f;
        out->stow_pitch = -0.35f;
        out->mount_y -= radius * 0.12f;
        out->mount_x -= fx * radius * 0.18f;
        out->mount_z -= fz * radius * 0.18f;
        out->dim_mul = 0.82f;
    }

    if (hard_swap_open > 0.01f) {
        float open = hard_swap_open > 1.0f ? 1.0f : hard_swap_open;
        out->stow_yaw += side * open * 0.85f;
        out->mount_x += fx * radius * open * 0.22f;
        out->mount_z += fz * radius * open * 0.22f;
        out->mount_y += radius * open * 0.08f;
    }

    (void)active_hand;
    return true;
}

float md_mech_gait_phase(float anim_time, float speed)
{
    float rate = 4.0f + speed * 6.5f;
    if (rate < 1.0f) {
        rate = 1.0f;
    }
    float phase = anim_time * rate;
    return phase - floorf(phase);
}

void md_mech_leg_stride(MdLegType leg, float phase, int leg_index, float speed,
                        float *stride_x, float *lift_y, float *knee_bend)
{
    if (stride_x != NULL) {
        *stride_x = 0.0f;
    }
    if (lift_y != NULL) {
        *lift_y = 0.0f;
    }
    if (knee_bend != NULL) {
        *knee_bend = 0.0f;
    }
    if (speed < 0.05f) {
        return;
    }

    float local = phase;
    if (leg == MD_LEG_QUADRUPED) {
        local = phase + (leg_index % 2 == 0 ? 0.0f : 0.5f);
        if (local >= 1.0f) {
            local -= 1.0f;
        }
        if (leg_index >= 2) {
            local = phase + 0.25f;
            if (local >= 1.0f) {
                local -= 1.0f;
            }
        }
    } else if (leg_index == 1) {
        local = phase + 0.5f;
        if (local >= 1.0f) {
            local -= 1.0f;
        }
    }

    float swing = sinf(local * 6.2831853f);
    float lift = (sinf(local * 6.2831853f) + 1.0f) * 0.5f;
    float amp = 0.08f + speed * 0.06f;

    if (stride_x != NULL) {
        *stride_x = swing * amp;
    }
    if (lift_y != NULL) {
        *lift_y = lift * amp * 0.65f;
    }
    if (knee_bend != NULL) {
        *knee_bend = lift * 0.35f;
        if (leg == MD_LEG_REVERSE_JOINT) {
            *knee_bend = lift * 0.55f;
        }
        if (leg == MD_LEG_TANK) {
            *knee_bend = 0.0f;
        }
    }
}
