#ifndef MIRROR_DUEL_INPUT_H
#define MIRROR_DUEL_INPUT_H

#include "core/types.h"

typedef enum MdInputDevice {
    MD_INPUT_DEVICE_KEYBOARD = 0,
    MD_INPUT_DEVICE_GAMEPAD = 1
} MdInputDevice;

typedef struct MdPlayerInput {
    MdIntent intent;
    Vector2 aim; /* normalized XZ aim; length 0 = no explicit aim */
    bool has_aim;
    MdInputDevice device;
} MdPlayerInput;

/* Poll player input for the fight scene. */
MdPlayerInput md_input_poll_player(void);

/* Last device that sent meaningful input (for HUD hints). */
MdInputDevice md_input_last_device(void);
bool md_input_gamepad_connected(void);

/* Weapon select / menus — returns true if confirm pressed this frame. */
bool md_input_menu_navigate(int *cursor, int count, int grid_cols);
bool md_input_menu_confirm(void);

#endif /* MIRROR_DUEL_INPUT_H */
