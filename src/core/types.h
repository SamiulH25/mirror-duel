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
    MD_SCENE_BOOT = 0,       /* short brand splash → MENU */
    MD_SCENE_MENU,           /* M7 Rift Hub */
    MD_SCENE_WEAPON_SELECT,
    MD_SCENE_FIGHT,
    MD_SCENE_MATCH_OVER,
    MD_SCENE_CONTROLS,       /* remappable bindings */
    MD_SCENE_PAUSE,          /* soft pause over fight */
    MD_SCENE_COUNT
} MdScene;

/* Ember Legend (player) — diegetic titles, never show as XP. */
typedef enum MdLegendStage {
    MD_LEGEND_SPARK = 0,
    MD_LEGEND_KINDLED = 1,
    MD_LEGEND_BLAZE = 2,
    MD_LEGEND_INFERNO = 3
} MdLegendStage;

typedef enum MdMenuEntry {
    MD_MENU_DUEL = 0,
    MD_MENU_PAST_SELF,
    MD_MENU_CONTROLS,
    MD_MENU_SHATTER,
    MD_MENU_QUIT,
    MD_MENU_ENTRY_COUNT
} MdMenuEntry;

typedef enum MdPauseEntry {
    MD_PAUSE_RESUME = 0,
    MD_PAUSE_HUB,
    MD_PAUSE_QUIT,
    MD_PAUSE_ENTRY_COUNT
} MdPauseEntry;

typedef enum MdPresentPhase {
    MD_PRESENT_NONE = 0,
    MD_PRESENT_STAREDOWN,   /* pre-round stare */
    MD_PRESENT_FIGHTING,    /* normal combat */
    MD_PRESENT_KO_SLOWMO,   /* finishing blow slow-mo */
    MD_PRESENT_RINGOUT,     /* fall into rift */
    MD_PRESENT_REFORM,      /* between-round rival reform */
    MD_PRESENT_ROUND_BANNER /* brief KO/RING OUT hold */
} MdPresentPhase;

typedef struct MdPresentState {
    MdPresentPhase phase;
    float timer;          /* counts down current beat */
    float time_scale;     /* 1 = normal, <1 slow-mo */
    float cam_zoom;       /* 0 = default, >0 punch-in */
    int focus_fighter;    /* -1 none, else MdFighterId for camera bias */
    bool skip_requested;  /* player mashed to skip stare/reform */
} MdPresentState;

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
    MdWeaponId selected_weapon; /* player weapon */
    MdWeaponId rival_weapon;    /* rival weapon (equals selected unless asymmetric) */
    bool asymmetric_weapons;    /* true = independent kits */
    bool frozen_rival;          /* true = use snapshot net; no learning this match */
    int rival_awakening;        /* 0..3 visual stage from learning rival */
    int player_legend;          /* 0..3 Ember Legend stage (MdLegendStage) */
    MdPresentState present;     /* M5 cinematic beats */
} MdFightState;

typedef struct MdWeaponSelectState {
    int cursor;       /* 0..3 player weapon cursor */
    int rival_cursor; /* 0..3 rival weapon (asymmetric) */
    int focus;        /* 0 = player row, 1 = rival row when asymmetric */
    bool asymmetric;  /* toggle on select screen */
    bool confirmed;
} MdWeaponSelectState;

typedef struct MdMenuState {
    int cursor;              /* MdMenuEntry */
    bool shatter_confirm;    /* second press required for Shatter */
    float boot_timer;        /* splash countdown when arriving from BOOT */
    float whisper_timer;     /* one-shot hub whisper display */
    char whisper[96];
} MdMenuState;

typedef struct MdPauseState {
    int cursor; /* MdPauseEntry */
} MdPauseState;

/* Lightweight local chronicle — no name entry. */
typedef struct MdProfile {
    uint32_t matches_played;
    uint32_t matches_won;
    uint32_t matches_lost;
    bool apex_beaten;          /* won a match vs APEX awakening rival */
    bool whisper_inferno_seen;
    bool whisper_apex_seen;
    int last_weapon;           /* MdWeaponId */
} MdProfile;

typedef struct MdGame {
    MdScene scene;
    MdScene scene_before_controls; /* return target after MD_SCENE_CONTROLS */
    MdScene scene_before_pause;    /* should be FIGHT */
    MdFightState fight;
    MdWeaponSelectState weapon_select;
    MdMenuState menu;
    MdPauseState pause;
    MdProfile profile;
    Camera3D camera;
    uint64_t tick;
    bool quit;
} MdGame;

#endif /* MIRROR_DUEL_TYPES_H */
