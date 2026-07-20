#ifndef MIRROR_DUEL_TYPES_H
#define MIRROR_DUEL_TYPES_H

#include "raylib.h"
#include <stdbool.h>
#include <stdint.h>

#define MD_TICK_HZ 60
#define MD_TICK_DT (1.0f / (float)MD_TICK_HZ)
#define MD_ARENA_RADIUS 14.0f
#define MD_MAX_FIGHTERS 2
#define MD_MAX_VFX 48
#define MD_MAX_PROJECTILES 16
#define MD_ROUNDS_TO_WIN 3 /* best of 5 */
#define MD_WEAPON_COUNT 4
#define MD_FINISHER_METER_MAX 100.0f

typedef enum MdScene {
    MD_SCENE_BOOT = 0,
    MD_SCENE_WEAPON_SELECT,
    MD_SCENE_FIGHT,
    MD_SCENE_MATCH_OVER,
    MD_SCENE_COUNT
} MdScene;

typedef enum MdFighterId {
    MD_FIGHTER_PLAYER = 0,
    MD_FIGHTER_RIVAL = 1
} MdFighterId;

typedef enum MdWeaponId {
    MD_WEAPON_EMBER_BLADES = 0,
    MD_WEAPON_RIFT_GLAIVE = 1,
    MD_WEAPON_CINDER_BOW = 2,
    MD_WEAPON_MERCURY_SHIELD = 3
} MdWeaponId;

typedef enum MdAttackKind {
    MD_ATK_NONE = 0,
    MD_ATK_LIGHT,
    MD_ATK_HEAVY,
    MD_ATK_FINISHER
} MdAttackKind;

typedef enum MdAttackPhase {
    MD_PHASE_NONE = 0,
    MD_PHASE_STARTUP,
    MD_PHASE_ACTIVE,
    MD_PHASE_RECOVERY,
    MD_PHASE_CHARGE /* bow heavy charge */
} MdAttackPhase;

typedef enum MdVfxKind {
    MD_VFX_SPARK = 0,
    MD_VFX_SLASH,
    MD_VFX_BLOCK_FLASH,
    MD_VFX_CLASH,
    MD_VFX_PROJECTILE_TRAIL,
    MD_VFX_FINISHER,
    MD_VFX_AOE_RING
} MdVfxKind;

typedef struct MdIntent {
    Vector2 move; /* normalized desired move, length <= 1 */
    bool dash;
    bool light;
    bool heavy;
    bool block;
    bool finisher;
    bool heavy_held; /* bow charge */
} MdIntent;

typedef struct MdAttackState {
    MdAttackKind kind;
    MdAttackPhase phase;
    float phase_timer;
    float damage;
    float reach;
    float arc_half_rad;
    float hitbox_radius;
    bool hit_landed;
    bool is_projectile; /* light/heavy spawn projectile instead of melee hitbox */
    bool is_aoe;        /* finisher rain / blast */
    float aoe_radius;
    float knockback;
    float hit_stun;
    float hitstop;
    float shake;
} MdAttackState;

typedef struct MdProjectile {
    bool alive;
    Vector3 position;
    Vector3 velocity;
    float radius;
    float damage;
    float life;
    float knockback;
    float hit_stun;
    int owner; /* MdFighterId */
    bool ember;
    bool heavy; /* charged bolt */
} MdProjectile;

typedef struct MdFighter {
    MdFighterId id;
    MdWeaponId weapon;
    Vector3 position;
    Vector3 velocity;
    float facing_yaw; /* 0 = +X */
    float radius;
    float hp;
    float hp_max;
    float move_speed_mul;
    float dash_speed_mul;
    float dash_cooldown;
    float dash_timer;
    float hit_stun;
    float block_stun;
    float finisher_meter; /* 0..MD_FINISHER_METER_MAX */
    float block_strength; /* 1 = normal, >1 stronger (shield) */
    bool blocking;
    bool on_arena;
    bool ember_team;
    MdAttackState attack;
} MdFighter;

typedef struct MdVfxEvent {
    MdVfxKind kind;
    Vector3 position;
    Vector3 direction;
    float life;
    float strength;
    bool ember;
} MdVfxEvent;

typedef struct MdFightState {
    MdFighter fighters[MD_MAX_FIGHTERS];
    MdProjectile projectiles[MD_MAX_PROJECTILES];
    float arena_radius;
    bool round_over;
    bool match_over;
    int ring_out_fighter;
    int ko_fighter;
    int round_winner;
    int match_winner;
    int player_wins;
    int rival_wins;
    float hitstop_timer;
    float camera_shake;
    float round_end_timer;
    MdVfxEvent vfx[MD_MAX_VFX];
    int vfx_count;
    MdWeaponId selected_weapon; /* mirrored to both fighters */
    int rival_awakening;        /* 0..3 visual stage from learning rival */
} MdFightState;

typedef struct MdWeaponSelectState {
    int cursor; /* 0..3 */
    bool confirmed;
} MdWeaponSelectState;

typedef struct MdGame {
    MdScene scene;
    MdFightState fight;
    MdWeaponSelectState weapon_select;
    Camera3D camera;
    uint64_t tick;
    bool quit;
} MdGame;

#endif /* MIRROR_DUEL_TYPES_H */
