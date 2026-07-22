#include "fight/aim.h"

#include "raymath.h"

#include <math.h>
#include <stddef.h>

static const float MD_MOVE_EPS = 0.01f;
static const float MD_AIM_IDLE_TURN = 8.0f;
static const float MD_AIM_SNAP_MAX_RAD = (52.0f * 3.14159265f / 180.0f);
static const float MD_MELEE_FORGIVE_BASE = 0.22f;
static const float MD_MELEE_FORGIVE_MAX = 0.42f;
static const float MD_PROJ_HOMING_DEG = 4.5f;       /* player max turn per second */
static const float MD_PROJ_HOMING_RIVAL_DEG = 2.2f; /* weaker rival lead so bolts can still miss */

static float md_angle_diff(float a, float b)
{
    float d = b - a;
    while (d > 3.14159265f) {
        d -= 2.0f * 3.14159265f;
    }
    while (d < -3.14159265f) {
        d += 2.0f * 3.14159265f;
    }
    return d;
}

static float md_yaw_to_target(const MdFighter *from, const MdFighter *to)
{
    float dx = to->position.x - from->position.x;
    float dz = to->position.z - from->position.z;
    return atan2f(dz, dx);
}

static float md_xz_dist(const MdFighter *a, const MdFighter *b)
{
    float dx = a->position.x - b->position.x;
    float dz = a->position.z - b->position.z;
    return sqrtf(dx * dx + dz * dz);
}

static float md_aim_max_range(MdWeaponId weapon, MdAttackKind kind)
{
    switch (weapon) {
    case MD_WEAPON_RIFT_GLAIVE:
        return (kind == MD_ATK_HEAVY) ? 4.2f : 3.6f;
    case MD_WEAPON_CINDER_BOW:
        return 12.0f;
    case MD_WEAPON_MERCURY_SHIELD:
        return (kind == MD_ATK_HEAVY) ? 2.6f : 2.0f;
    case MD_WEAPON_EMBER_BLADES:
    default:
        if (kind == MD_ATK_FINISHER) {
            return 3.2f;
        }
        if (kind == MD_ATK_HEAVY) {
            return 2.8f;
        }
        return 2.4f;
    }
}

static float md_approach_angle(float current, float target, float max_delta)
{
    float diff = md_angle_diff(current, target);
    if (diff > max_delta) {
        diff = max_delta;
    } else if (diff < -max_delta) {
        diff = -max_delta;
    }
    return current + diff;
}

void md_aim_update_facing(MdFighter *player, const MdFightState *fight, const MdPlayerInput *input,
                          float dt)
{
    if (player == NULL || fight == NULL || input == NULL) {
        return;
    }

    const MdFighter *rival = &fight->fighters[MD_FIGHTER_RIVAL];

    /* Twin-stick aim (mouse or right stick) always owns facing. */
    if (input->has_aim && Vector2Length(input->aim) > 0.05f) {
        player->facing_yaw = atan2f(input->aim.y, input->aim.x);
        return;
    }

    /* Move direction sets facing when moving (no explicit aim). */
    if (Vector2Length(input->intent.move) > 0.12f) {
        player->facing_yaw = atan2f(input->intent.move.y, input->intent.move.x);
        return;
    }

    /* Soft idle track toward rival when keyboard has no mouse aim yet. */
    if (input->device == MD_INPUT_DEVICE_KEYBOARD) {
        float dist = md_xz_dist(player, rival);
        if (dist < 10.0f && dist > MD_MOVE_EPS) {
            float target = md_yaw_to_target(player, rival);
            player->facing_yaw =
                md_approach_angle(player->facing_yaw, target, MD_AIM_IDLE_TURN * dt);
        }
    }
}

void md_aim_assist_on_attack_frac(MdFighter *attacker, const MdFighter *defender, MdAttackKind kind,
                                  float rival_snap01)
{
    if (attacker == NULL || defender == NULL || kind == MD_ATK_NONE) {
        return;
    }

    float dist = md_xz_dist(attacker, defender);
    float max_range = md_aim_max_range(attacker->weapon, kind);
    if (dist > max_range + attacker->radius + defender->radius) {
        return;
    }

    float target_yaw = md_yaw_to_target(attacker, defender);

    /* Rival: Hub = full snap; Descent = partial (style copy, not aimbot). */
    if (attacker->id != MD_FIGHTER_PLAYER) {
        float snap = rival_snap01;
        if (snap < 0.0f) {
            snap = 0.0f;
        }
        if (snap > 1.0f) {
            snap = 1.0f;
        }
        if (snap >= 0.999f) {
            attacker->facing_yaw = target_yaw;
        } else {
            float delta = md_angle_diff(attacker->facing_yaw, target_yaw) * snap;
            attacker->facing_yaw += delta;
        }
        return;
    }

    float diff = fabsf(md_angle_diff(attacker->facing_yaw, target_yaw));
    if (diff <= MD_AIM_SNAP_MAX_RAD) {
        attacker->facing_yaw = target_yaw;
    } else if (diff <= MD_AIM_SNAP_MAX_RAD * 1.35f) {
        /* Partial snap for near-misses — pulls you most of the way. */
        float pull = 1.0f - (diff - MD_AIM_SNAP_MAX_RAD) / (MD_AIM_SNAP_MAX_RAD * 0.35f);
        if (pull < 0.0f) {
            pull = 0.0f;
        }
        if (pull > 1.0f) {
            pull = 1.0f;
        }
        float delta = md_angle_diff(attacker->facing_yaw, target_yaw) * pull;
        attacker->facing_yaw += delta;
    }
}

void md_aim_assist_on_attack(MdFighter *attacker, const MdFighter *defender, MdAttackKind kind)
{
    md_aim_assist_on_attack_frac(attacker, defender, kind, 1.0f);
}

float md_aim_melee_forgiveness_radius(const MdFighter *attacker, const MdFighter *defender)
{
    if (attacker == NULL || defender == NULL || attacker->id != MD_FIGHTER_PLAYER) {
        return 0.0f;
    }

    float dist = md_xz_dist(attacker, defender);
    float t = 1.0f - (dist / 3.5f);
    if (t < 0.0f) {
        t = 0.0f;
    }
    if (t > 1.0f) {
        t = 1.0f;
    }
    return MD_MELEE_FORGIVE_BASE + t * (MD_MELEE_FORGIVE_MAX - MD_MELEE_FORGIVE_BASE);
}

void md_aim_projectile_homing(MdProjectile *proj, const MdFighter *target, float dt)
{
    if (proj == NULL || target == NULL || !proj->alive) {
        return;
    }

    float dx = target->position.x - proj->position.x;
    float dz = target->position.z - proj->position.z;
    float dist = sqrtf(dx * dx + dz * dz);
    if (dist < 0.5f || dist > 14.0f) {
        return;
    }

    float desired_yaw = atan2f(dz, dx);
    float speed = sqrtf(proj->velocity.x * proj->velocity.x + proj->velocity.z * proj->velocity.z);
    if (speed < 0.5f) {
        return;
    }

    float turn_deg = (proj->owner == MD_FIGHTER_PLAYER) ? MD_PROJ_HOMING_DEG : MD_PROJ_HOMING_RIVAL_DEG;
    float cur_yaw = atan2f(proj->velocity.z, proj->velocity.x);
    float max_turn = turn_deg * 3.14159265f / 180.0f * dt;
    float new_yaw = md_approach_angle(cur_yaw, desired_yaw, max_turn);
    proj->velocity.x = cosf(new_yaw) * speed;
    proj->velocity.z = sinf(new_yaw) * speed;
}
