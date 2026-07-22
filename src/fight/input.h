#ifndef MIRROR_DUEL_INPUT_H
#define MIRROR_DUEL_INPUT_H

#include "core/types.h"

typedef enum MdInputDevice {
    MD_INPUT_DEVICE_KEYBOARD = 0,
    MD_INPUT_DEVICE_GAMEPAD = 1
} MdInputDevice;

/* Remappable combat actions (WASD / sticks / mouse-aim stay fixed). */
typedef enum MdActionBind {
    MD_BIND_DASH = 0,
    MD_BIND_LIGHT,
    MD_BIND_HEAVY,
    MD_BIND_BLOCK,
    MD_BIND_FINISHER,
    MD_BIND_COUNT
} MdActionBind;

typedef struct MdPlayerInput {
    MdIntent intent;
    Vector2 aim; /* world XZ aim direction; length 0 = none */
    bool has_aim;
    MdInputDevice device;
} MdPlayerInput;

/* Poll player input. Pass the active fight camera so move/aim are screen-relative:
 * Right on stick/keyboard = right on screen, Up = up on screen.
 * aim_origin is the player world position used for mouse→plane aim rays. */
MdPlayerInput md_input_poll_player(const Camera3D *camera, Vector3 aim_origin);

MdInputDevice md_input_last_device(void);
bool md_input_gamepad_connected(void);

bool md_input_menu_navigate(int *cursor, int count, int grid_cols);
bool md_input_menu_confirm(void);
bool md_input_menu_back(void); /* Esc already quits globally; use B / Backspace */

/* Call once per rendered frame (before fixed updates). Latches edge presses so
 * light/heavy/finisher survive skipped sim ticks and hitstop. */
void md_input_gather_combat_edges(void);
void md_input_clear_combat_edges(void);
/* After a buffered attack successfully starts, drop that edge. */
void md_input_consume_combat_edge(MdAttackKind kind);

/* M6 bindings — defaults match README; persist to saves/controls.cfg */
void md_input_bindings_init(void);
void md_input_bindings_reset_defaults(void);
bool md_input_bindings_load(void);
bool md_input_bindings_save(void);
const char *md_input_bind_name(MdActionBind action);       /* "Dash" */
const char *md_input_bind_key_label(MdActionBind action);  /* "Left Shift" */
const char *md_input_bind_pad_label(MdActionBind action);  /* "RB" */
const char *md_input_bind_mouse_label(MdActionBind action); /* "LMB" or "" if unbound */
bool md_input_bindings_listening(void);
void md_input_bindings_begin_rebind(MdActionBind action);
void md_input_bindings_cancel_rebind(void);
/* Call each frame while listening; returns true when a new bind is captured. */
bool md_input_bindings_poll_rebind(void);

/* P8: gamepad rumble when enabled (no-op without pad / API). Pass fight->rumble_enabled. */
void md_input_rumble(bool enabled, float left, float right, float seconds);

#endif /* MIRROR_DUEL_INPUT_H */
