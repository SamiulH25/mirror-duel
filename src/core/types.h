#ifndef MIRROR_DUEL_TYPES_H
#define MIRROR_DUEL_TYPES_H

#include "loadout/loadout.h"
#include "raylib.h"
#include <stdbool.h>
#include <stdint.h>

#define MD_TICK_HZ 60
#define MD_TICK_DT (1.0f / (float)MD_TICK_HZ)
#define MD_ARENA_RADIUS 14.0f
#define MD_MAX_FIGHTERS 2
#define MD_MAX_VFX 48
#define MD_MAX_PROJECTILES 16
#define MD_ROUNDS_TO_WIN_DEFAULT 3 /* best of 5; runtime uses fight.rounds_to_win */
#define MD_ROUNDS_TO_WIN MD_ROUNDS_TO_WIN_DEFAULT /* compat for HUD until wired */
#define MD_WEAPON_COUNT 9
#define MD_WEAPON_LEGACY_COUNT 4 /* obs one-hot + legacy armory picker */
#define MD_FINISHER_METER_MAX 100.0f

typedef enum MdScene {
    MD_SCENE_BOOT = 0,       /* short brand splash → MENU */
    MD_SCENE_MENU,           /* RF0 Bay 7 brief (Descent-first shell) */
    MD_SCENE_WEAPON_SELECT,
    MD_SCENE_GARAGE,         /* Phase 4: full mech assembly (Descent) */
    MD_SCENE_ARENA_SELECT, /* P9 pit pick after armory */
    MD_SCENE_FIGHT,
    MD_SCENE_MATCH_OVER,
    MD_SCENE_CONTROLS,       /* remappable bindings */
    MD_SCENE_SETTINGS,       /* P8 volumes / display / match defaults */
    MD_SCENE_PAUSE,          /* soft pause over fight */
    MD_SCENE_STATS,          /* quiet profile inspect */
    MD_SCENE_TRIALS,         /* P11 Rift Trials list */
    MD_SCENE_RIFT_RUN,       /* Rift Run lobby */
    MD_SCENE_RIFT_DRAFT,     /* between-node mutation draft */
    MD_SCENE_CREDITS,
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
    MD_MENU_DUEL = 0,       /* deferred gym — not Bay 7 primary */
    MD_MENU_PAST_SELF,      /* deferred Dropped Kit — code kept */
    MD_MENU_FACE_FACET,     /* RF6: Imprint Scar — invite-only primary */
    MD_MENU_FUSION,         /* deferred */
    MD_MENU_TRIALS,         /* deferred gym */
    MD_MENU_RIFT_RUN,       /* Descent / Sortie — default verb */
    MD_MENU_PRACTICE,       /* deferred */
    MD_MENU_SETTINGS,
    MD_MENU_CONTROLS,
    MD_MENU_STATS,          /* deferred Chronicle */
    MD_MENU_CREDITS,
    MD_MENU_SHATTER,        /* RF6: Purge Echo Line — Bay 7 procedure */
    MD_MENU_QUIT,
    MD_MENU_ENTRY_COUNT
} MdMenuEntry;

typedef enum MdPauseEntry {
    MD_PAUSE_RESUME = 0,
    MD_PAUSE_MOVES,
    MD_PAUSE_HUB,
    MD_PAUSE_QUIT,
    MD_PAUSE_ENTRY_COUNT
} MdPauseEntry;

typedef enum MdMatchOverAction {
    MD_MATCH_OVER_REMATCH = 0,
    MD_MATCH_OVER_SWAP_ARMS,
    MD_MATCH_OVER_PAST_SELF,
    MD_MATCH_OVER_CHANGE_ARM,
    MD_MATCH_OVER_HUB,
    MD_MATCH_OVER_FUSION_NEXT, /* P12: continue Facet Fusion gauntlet */
    MD_MATCH_OVER_RIFT_DRAFT,  /* Rift Run: open mutation draft */
    MD_MATCH_OVER_RIFT_NEXT,   /* RF1: advance node without draft */
    MD_MATCH_OVER_RIFT_GIVE_UP,
    MD_MATCH_OVER_COUNT
} MdMatchOverAction;

/* Practice Teach/Break drills (Practice only; O / View cycles). */
typedef enum MdPracticeDrill {
    MD_DRILL_OFF = 0,
    MD_DRILL_TEACH_BLOCK = 1, /* rival locks to block — practice the counter */
    MD_DRILL_TEACH_DASH = 2,  /* rival locks to dash — practice anti-dash */
    MD_DRILL_BREAK_RUSH = 3,  /* rival prefers lights + dashes — break the rush */
    MD_DRILL_COUNT = 4
} MdPracticeDrill;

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
    MD_WEAPON_MERCURY_SHIELD = 3,
    /* Phase 3 industrial catalog — stable IDs; legacy 0..3 unchanged. */
    MD_WEAPON_PILE_DRIVER = 4,
    MD_WEAPON_AUTOCANNON = 5,
    MD_WEAPON_SCATTERGUN = 6,
    MD_WEAPON_MICRO_MISSILE = 7,
    MD_WEAPON_ARC_EMITTER = 8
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
    MD_VFX_AOE_RING,
    MD_VFX_FIELD_STRIP /* RF2: Hard-Swap open-frame / arm bolt — military, not magic */
} MdVfxKind;

/* RF2 Hard-Swap timing (Descent). Commitment > spam. */
#define MD_HARD_SWAP_OPEN_DUR 0.55f
#define MD_HARD_SWAP_CD 1.60f
#define MD_HARD_SWAP_CANCEL_CD 0.50f
#define MD_HARD_SWAP_METER_COST 22.0f
#define MD_HARD_SWAP_MOVE_MUL 0.38f
#define MD_HARD_SWAP_VULN_MUL 1.40f /* damage taken while frame open */

typedef struct MdIntent {
    Vector2 move; /* normalized desired move, length <= 1 */
    bool dash;
    bool light;
    bool heavy;
    bool block;
    bool finisher;
    bool heavy_held; /* bow charge */
    bool hard_swap;  /* RF1: Hard-Swap active hardpoint (Descent) */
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
    float move_speed_mul; /* legacy fallback when loadout not applied */
    float dash_speed_mul; /* legacy fallback when loadout not applied */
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
    /* Phase 2 modular mech — canonical combat stats (applied once per round). */
    MdMechLoadout loadout;
    MdDerivedStats derived;
    MdLegType leg_type;
    MdCoreFrameClass frame_class;
    bool loadout_applied;
    float en_current;
    float en_max;
    float en_recharge_delay; /* post-boost lockout before refill */
} MdFighter;

typedef struct MdVfxEvent {
    MdVfxKind kind;
    Vector3 position;
    Vector3 direction;
    float life;
    float strength;
    bool ember;
} MdVfxEvent;

/* P10 habit counters — sampled during live fighting. */
typedef struct MdMatchHabits {
    int dash_presses;
    int light_near;
    int near_ticks; /* player within close range (aggression volume) */
    int heavy_presses;
    int block_ticks;
    int edge_ticks;
    int bow_charge_ticks;
    float dist_sum;
    int samples;
    int ring_outs_by_player;
} MdMatchHabits;

/* P10 Facets — max collection size (also used by fight fusion queue). */
#define MD_FACET_MAX 5

typedef struct MdFightState {
    MdFighter fighters[MD_MAX_FIGHTERS];
    MdProjectile projectiles[MD_MAX_PROJECTILES];
    float arena_radius;
    int arena_id; /* MdArenaId from arena/arena_def.h; 0 = Classic */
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
    bool facet_duel;            /* P10: fighting a crystallized facet (frozen, labeled) */
    int facet_slot;             /* active facet slot index; -1 none */
    int facet_arch;             /* MdFacetArchetype for HUD label */
    bool fusion_active;         /* P12: Facet Fusion gauntlet in progress */
    int fusion_queue[MD_FACET_MAX]; /* occupied slot indices in fight order */
    int fusion_len;             /* 0..MD_FACET_MAX */
    int fusion_index;           /* current queue index; advance on player win */
    MdMatchHabits habits;       /* live match habit counters */
    bool trial_active;          /* P11: structured challenge bout */
    int trial_id;               /* MdTrialId when trial_active */
    bool rift_run_active;       /* Rift Run bout — isolated run-brain learning */
    bool ghost_rematch;         /* Rift Run: facing a saved ghost (no train) */
    /* Rift Run mutation stamps (preserved across round reset while active) */
    bool rr_no_block;
    bool rr_no_dash;
    bool rr_heavy_only;
    bool rr_light_only;
    bool rr_shared_hp;
    bool rr_sudden;
    bool rr_lip_law;
    bool rr_sudden_armed;
    bool rr_weapon_swapped;
    bool rr_swap_armed; /* K_SWAP waiting for mid-match trigger */
    float rr_shared_hp_val;
    float rr_shared_hp_max;
    float rr_lip_timer;
    float rr_dash_cd_mul;     /* player dash cooldown scale; 1 = normal */
    float rr_arena_radius_mul; /* walkable radius scale; 1 = normal */
    float rr_meter_start;     /* finisher meter at round start */
    float rr_hp_start_frac;   /* start HP as fraction of max */
    float rr_sudden_elapsed;  /* fighting time toward Ember Clock */
    float rr_rival_lip_timer; /* Lip Law accumulator for rival */
    float rr_copy_fidelity;   /* RF4: 0..1 cold-copy / habit-rhyme readability */
    bool rr_prime_equal;      /* RF5: Prime Draft — equal-weight mirror of run build */
    int rr_descent_node;      /* RF7: 1..N Descent floor for arena skin (0 = none) */
    int rr_node_challenge;    /* MdMutationId — per-node randomized challenge (0 = clean) */
    float dogtag_flash;       /* RF5: short dogtag tell (staredown / one-frame) */
    /* RF2 dual-arm Hard-Swap (Descent only) */
    bool hard_swap_enabled;
    MdWeaponId hardpoint[2]; /* L / R mounts — Split Load default */
    int active_hardpoint;    /* 0 = L, 1 = R — aim/fire map to this arm */
    float hard_swap_open;    /* >0 = frame open / vulnerable / field strip */
    float hard_swap_open_max; /* duration stamp for HUD telegraph */
    float hard_swap_cd;      /* cooldown after swap or cancel */
    bool hard_swap_pending;  /* swap commits when open expires (cancel clears) */
    /* RF5 Prime: rival mirrors player hardpoints + Hard-Swap */
    MdWeaponId rival_hardpoint[2];
    int rival_active_hardpoint;
    float rival_hard_swap_open;
    float rival_hard_swap_cd;
    bool rival_hard_swap_pending;
    bool practice_mode;         /* P8: no train/profile; reset-friendly */
    bool practice_infinite_hp;  /* P8 practice: I toggles; both fighters top off */
    int practice_drill;         /* P11: MdPracticeDrill — Teach/Break verb lock */
    bool tutorial_active;       /* P8: guided first bout */
    int tutorial_step;          /* 0..n tutorial tip index */
    float tutorial_tip_timer;   /* ages current tip during fighting */
    int rounds_to_win;          /* from settings best_of; default 3 */
    float hp_max_setting;       /* applied on fighter reset */
    float round_time_left;      /* 0 = unused; counts down when > 0 */
    float round_time_limit;     /* copy of settings; 0 = off */
    int rival_awakening;        /* 0..3 visual stage from learning rival */
    int player_legend;          /* 0..3 Ember Legend stage (MdLegendStage) */
    MdPresentState present;     /* M5 cinematic beats */
    /* Phase 2 canonical mech loadouts — survive round reset. */
    MdMechLoadout fighter_mech[MD_MAX_FIGHTERS];
    bool fighter_mech_valid[MD_MAX_FIGHTERS];
    /* P8 a11y juice — copied from MdSettings via md_settings_apply_to_fight */
    bool rumble_enabled;        /* default false until settings applied */
    float shake_scale;          /* default 1; camera may also read settings */
    bool reduce_flash;          /* softens hit / white VFX when true */
} MdFightState;

typedef struct MdWeaponSelectState {
    int cursor;       /* 0..3 player weapon cursor */
    int rival_cursor; /* 0..3 rival weapon (asymmetric) */
    int focus;        /* 0 = player row, 1 = rival row when asymmetric */
    bool asymmetric;  /* toggle on select screen */
    bool confirmed;
} MdWeaponSelectState;

typedef struct MdGarageState {
    MdMechLoadout draft;
    int slot_cursor;   /* MdPartSlot */
    int part_cursor;   /* index into owned-compatible list */
    int build_slot;    /* 0..MD_PROFILE_BUILD_SLOTS-1 saved preset */
    int focus;         /* 0 = slots, 1 = parts */
    int slot_scroll;   /* first visible slot row when scrolling */
    int part_scroll;   /* first visible owned part row */
    float preview_yaw; /* inspection turntable angle */
    bool pending_descent;
    bool confirmed;
} MdGarageState;

typedef struct MdArenaSelectState {
    int cursor;          /* MdArenaId 0..COUNT-1; last = Rift's Choice */
    bool rifts_choice;   /* true when cursor on random */
    bool confirmed;
} MdArenaSelectState;

typedef struct MdTrialSelectState {
    int cursor; /* 0..MD_TRIAL_COUNT-1 */
} MdTrialSelectState;

typedef struct MdRiftLobbyState {
    int cursor; /* 0 Begin, 1 Face Ghosts, 2 Back — or ghost index when browsing */
    int mode;   /* 0 lobby, 1 ghost pick */
} MdRiftLobbyState;

/* Rift Run — full state lives on MdGame; logic in riftrun/ */
/* RF3: full-length Descent (~9 nodes) with hangar upgrade economy. */
#define MD_RIFTRUN_NODES 9
#define MD_RIFTRUN_STACK_MAX 16
#define MD_RIFTRUN_NEXT_MAX 4
#define MD_RIFTRUN_GHOST_MAX 8
#define MD_RIFTRUN_OFFER_COUNT 3

typedef enum MdHardpointSlot {
    MD_HP_LEFT = 0,
    MD_HP_RIGHT = 1,
    MD_HP_COUNT = 2
} MdHardpointSlot;

typedef enum MdFrameClass {
    MD_FRAME_LIGHT = 0,
    MD_FRAME_MID,
    MD_FRAME_HEAVY,
    MD_FRAME_CLASS_COUNT
} MdFrameClass;

/* RF3 Corps-issue systems — run-scoped bitflags (Field Strip). */
typedef enum MdSystemFlag {
    MD_SYS_NONE = 0,
    MD_SYS_BOOST = 1 << 0,     /* dash CD ×0.7 (was Quickstep boon) */
    MD_SYS_HEAT_SINK = 1 << 1, /* start meter 40% (was Kindling) */
    MD_SYS_REFORM = 1 << 2,    /* soft heal between nodes (was Ember Mend) */
    MD_SYS_RADAR = 1 << 3      /* peek next pit + rival arm (was Peek) */
} MdSystemFlag;

/* RF3 hangar Field Strip — Frame / Hardpoint / Systems (not Blacksite). */
typedef enum MdHangarOfferId {
    MD_HANGAR_NONE = 0,
    MD_HANGAR_FRAME_LIGHT,
    MD_HANGAR_FRAME_MID,
    MD_HANGAR_FRAME_HEAVY,
    MD_HANGAR_ARM_BOW,    /* bolt onto RIGHT hardpoint */
    MD_HANGAR_ARM_GLAIVE, /* bolt onto RIGHT hardpoint */
    MD_HANGAR_ARM_SHIELD, /* bolt onto RIGHT hardpoint */
    MD_HANGAR_ARM_BLADES, /* bolt onto LEFT hardpoint */
    MD_HANGAR_SYS_BOOST,
    MD_HANGAR_SYS_HEAT,
    MD_HANGAR_SYS_REFORM,
    MD_HANGAR_SYS_RADAR,
    MD_HANGAR_COUNT
} MdHangarOfferId;

typedef enum MdRiftDraftKind {
    MD_DRAFT_MUTATION = 0, /* Bay / Blacksite mods */
    MD_DRAFT_HANGAR = 1,   /* Field Strip — modular part offers */
    MD_DRAFT_BLUEPRINT = 2 /* Post-clear: file one salvaged blueprint */
} MdRiftDraftKind;

/* Phase 4 — structured Field Strip offer from part registry. */
typedef struct MdPartOffer {
    MdPartSlot slot;
    MdPartId part_id;
    bool valid;
    char invalid_reason[72];
} MdPartOffer;

#define MD_RIFTRUN_SALVAGE_MAX 24

typedef enum MdMutationId {
    MD_MUT_NONE = 0,
    MD_MUT_R_SMALL_RING,
    MD_MUT_R_TOUCH_RIM,
    MD_MUT_R_NO_BLOCK,
    MD_MUT_R_SHARED_HP,
    MD_MUT_R_SUDDEN,
    MD_MUT_R_SHORT_TIMER,
    MD_MUT_R_LOW_HP,
    MD_MUT_R_NO_DASH,
    MD_MUT_K_ASYM,
    MD_MUT_K_SWAP,
    MD_MUT_K_HEAVY_ONLY,
    MD_MUT_K_LIGHT_ONLY,
    MD_MUT_K_LOCK_PIT,
    MD_MUT_K_RIVAL_PICK,
    MD_MUT_V_LEARN_2X,
    MD_MUT_V_LEARN_0,
    MD_MUT_V_STEAL_DEMO,
    MD_MUT_V_RAGE,
    MD_MUT_V_SCRIPT_LOCK,
    MD_MUT_B_HEAL,
    MD_MUT_B_DASH_CD,
    MD_MUT_B_METER,
    MD_MUT_B_SCOUT,
    MD_MUT_R_OPEN_FAULT, /* void-span arenas (bridges/wells) — rare challenge */
    MD_MUT_COUNT
} MdMutationId;

typedef struct MdRiftRunState {
    bool active;
    bool cleared;
    bool ended;
    bool awaiting_draft;
    bool ghost_rematch;
    bool pending_armory; /* weapon select → begin */
    int ghost_face_id;
    uint32_t seed;
    int node; /* 1..MD_RIFTRUN_NODES */
    int nodes_won;
    int best_nodes;
    int clears;
    MdWeaponId player_weapon;
    MdWeaponId rival_weapon;
    bool rival_weapon_set;
    /* RF3 loadout — Frame / Hardpoints / Systems / Blacksite stack */
    MdWeaponId hardpoint[MD_HP_COUNT];
    int active_hardpoint; /* MdHardpointSlot */
    MdFrameClass frame;
    int systems_mask; /* MdSystemFlag bits — run-scoped Corps issue */
    MdRiftDraftKind draft_kind;
    MdHangarOfferId hangar_offers[MD_RIFTRUN_OFFER_COUNT]; /* legacy save compat */
    MdPartOffer part_offers[MD_RIFTRUN_OFFER_COUNT];
    MdPartId salvage_ids[MD_RIFTRUN_SALVAGE_MAX];
    int salvage_count;
    bool awaiting_blueprint_file;
    int blueprint_pick_cursor;
    bool hangar_draft_done; /* legacy / resume; schedule uses node */
    bool pattern_whisper_fired;
    bool finale_whisper_fired; /* RF5 mid-Prime: "You taught it…" */
    char contact_callsign[24];
    MdMutationId stack[MD_RIFTRUN_STACK_MAX]; /* Blacksite mods */
    int stack_count;
    MdMutationId next_only[MD_RIFTRUN_NEXT_MAX];
    int next_only_count;
    MdMutationId offers[MD_RIFTRUN_OFFER_COUNT];
    int draft_cursor;
    int pit_lock_remaining;
    int pit_lock_id;
    int pit_history[MD_RIFTRUN_NODES];
    int pit_history_count;
    bool boons_unlocked; /* unlocks Systems on Field Strip (+ legacy boon pool) */
    bool steal_pending;
    float heal_bank; /* REFORM / B_HEAL remaining applications */
    MdMechLoadout mech_loadout;
    bool mech_canonical; /* true when canonical parts are authoritative on disk */
} MdRiftRunState;

/* P11 progress — I/O in trial/trial.c */
#define MD_TRIAL_COUNT 5
typedef struct MdTrialProgress {
    bool cleared[MD_TRIAL_COUNT];
    int clear_count;
} MdTrialProgress;

typedef struct MdMenuState {
    int cursor;              /* MdMenuEntry */
    bool shatter_confirm;    /* second press required for Shatter */
    float boot_timer;        /* splash countdown when arriving from BOOT */
    float hub_enter;         /* 0→1 soft fade when Hub arrives from boot */
    float whisper_timer;     /* one-shot hub whisper display */
    char whisper[96];
} MdMenuState;

typedef struct MdPauseState {
    int cursor; /* MdPauseEntry */
    bool show_moves; /* Moves panel open from pause */
} MdPauseState;

typedef struct MdMatchOverState {
    int cursor; /* MdMatchOverAction — defaults to REMATCH */
    float crystallize_glyph; /* Remembers: seconds of Match Over mercury flash */
} MdMatchOverState;

#define MD_PROFILE_BLUEPRINT_MAX 64
#define MD_PROFILE_BUILD_SLOTS 3

/* Lightweight local chronicle — no name entry. */
typedef struct MdProfile {
    uint32_t matches_played;
    uint32_t matches_won;
    uint32_t matches_lost;
    uint32_t ring_outs_caused; /* player caused rival ring-out */
    uint32_t weapon_wins[MD_WEAPON_COUNT];
    bool apex_beaten;          /* won a match vs APEX awakening rival */
    bool whisper_inferno_seen;
    bool whisper_apex_seen;
    bool whisper_trials_sealed; /* P11: all five Rift Trials cleared */
    bool riftrun_cleared;       /* cleared a Rift Run once */
    bool whisper_riftrun_seen;
    bool whisper_dogtag_seen;   /* RF8: first dogtag / Echo Copy tip */
    bool whisper_hardswap_seen; /* RF8: Hard-Swap tip on first Descent */
    bool tutorial_done;
    bool remembers_first_crack; /* Remembers beat fired once */
    bool remembers_twin_regard;
    bool shatter_scar;          /* Hub darker after Shatter with facets */
    uint32_t apex_nicks;        /* bit per weapon — Armory nick after APEX win */
    int last_weapon;           /* MdWeaponId */
    /* Phase 4 — persistent blueprints and garage builds (stable MdPartId). */
    int blueprint_count;
    MdPartId blueprints[MD_PROFILE_BLUEPRINT_MAX];
    MdMechLoadout garage_loadout;
    MdMechLoadout build_slots[MD_PROFILE_BUILD_SLOTS];
} MdProfile;

/* P10 Facets — collection embedded on MdGame; I/O in facet/facet.c */

typedef enum MdFacetArchetype {
    MD_FACET_NONE = 0,
    MD_FACET_RUSH = 1,
    MD_FACET_CAMP = 2,
    MD_FACET_EDGE = 3,
    MD_FACET_WALL = 4,
    MD_FACET_LONG_ARM = 5,
    MD_FACET_APEX_SCAR = 6,
    MD_FACET_HOLLOW_ECHO = 7,
    MD_FACET_ARCHETYPE_COUNT
} MdFacetArchetype;

typedef struct MdFacetSlot {
    bool occupied;
    MdFacetArchetype arch;
    char title[40];
    int weapon;
    int arena_id;
    uint32_t born_at_match;
    bool defeated;
    char weights_path[96];
} MdFacetSlot;

typedef struct MdFacetCollection {
    MdFacetSlot slots[MD_FACET_MAX];
    int count;
    int pending_arch;
    int invite_slot;
    int active_slot;
    bool first_crack;
} MdFacetCollection;

/* Persistent options — defaults match pre-P8 feel. Saved via core/settings.c */
typedef struct MdSettings {
    float vol_master;
    float vol_sfx;
    float vol_bed;
    float vol_ui;
    float shake_scale;
    bool reduce_flash;
    bool fullscreen;
    bool vsync;
    bool rumble;
    int best_of;          /* 3, 5, or 7 */
    int hp_mode;          /* 0 normal, 1 tank */
    float time_limit_sec; /* 0 = off */
} MdSettings;

typedef struct MdGame {
    MdScene scene;
    MdScene scene_before_controls; /* return target after CONTROLS/SETTINGS */
    MdScene scene_before_pause;    /* should be FIGHT */
    MdFightState fight;
    MdWeaponSelectState weapon_select;
    MdGarageState garage;
    MdArenaSelectState arena_select;
    MdTrialSelectState trial_select;
    MdRiftLobbyState rift_lobby;
    MdMenuState menu;
    MdPauseState pause;
    MdMatchOverState match_over;
    MdProfile profile;
    MdSettings settings;
    MdFacetCollection facets;
    MdTrialProgress trials;
    MdRiftRunState riftrun;
    int last_arena_id; /* MdArenaId — Hub backdrop hint */
    Camera3D camera;
    uint64_t tick;
    bool quit;
} MdGame;

#endif /* MIRROR_DUEL_TYPES_H */
