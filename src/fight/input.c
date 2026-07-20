#include "fight/input.h"

#include "fight/fight.h"

#include "raylib.h"
#include "raymath.h"

#include <math.h>
#include <string.h>

#define MD_GAMEPAD_INDEX 0
#define MD_STICK_DEADZONE 0.22f
#define MD_AIM_DEADZONE 0.28f
#define MD_STICK_SQUARE 1

static MdInputDevice s_last_device = MD_INPUT_DEVICE_KEYBOARD;

static float md_apply_deadzone(float v, float deadzone)
{
    if (fabsf(v) < deadzone) {
        return 0.0f;
    }
    float sign = (v < 0.0f) ? -1.0f : 1.0f;
    float t = (fabsf(v) - deadzone) / (1.0f - deadzone);
    if (t > 1.0f) {
        t = 1.0f;
    }
    return sign * t;
}

static Vector2 md_read_move_keyboard(void)
{
    Vector2 move = {0.0f, 0.0f};
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) {
        move.y -= 1.0f;
    }
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) {
        move.y += 1.0f;
    }
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) {
        move.x -= 1.0f;
    }
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) {
        move.x += 1.0f;
    }
    return move;
}

static Vector2 md_read_move_gamepad(void)
{
    float lx = md_apply_deadzone(GetGamepadAxisMovement(MD_GAMEPAD_INDEX, GAMEPAD_AXIS_LEFT_X),
                                 MD_STICK_DEADZONE);
    float ly = md_apply_deadzone(GetGamepadAxisMovement(MD_GAMEPAD_INDEX, GAMEPAD_AXIS_LEFT_Y),
                                 MD_STICK_DEADZONE);
    return (Vector2){lx, ly};
}

static Vector2 md_read_aim_gamepad(void)
{
    float rx = md_apply_deadzone(GetGamepadAxisMovement(MD_GAMEPAD_INDEX, GAMEPAD_AXIS_RIGHT_X),
                                 MD_AIM_DEADZONE);
    float ry = md_apply_deadzone(GetGamepadAxisMovement(MD_GAMEPAD_INDEX, GAMEPAD_AXIS_RIGHT_Y),
                                 MD_AIM_DEADZONE);
    Vector2 aim = {rx, ry};
    float len = Vector2Length(aim);
    if (len < 0.05f) {
        return (Vector2){0.0f, 0.0f};
    }
    if (len > 1.0f) {
        aim = Vector2Normalize(aim);
    }
    return aim;
}

static void md_normalize_move(Vector2 *move)
{
    float len = Vector2Length(*move);
    if (len > 1.0f) {
        *move = Vector2Normalize(*move);
    }
}

bool md_input_gamepad_connected(void)
{
    return IsGamepadAvailable(MD_GAMEPAD_INDEX);
}

MdInputDevice md_input_last_device(void)
{
    return s_last_device;
}

MdPlayerInput md_input_poll_player(void)
{
    MdPlayerInput out;
    memset(&out, 0, sizeof(out));
    out.device = s_last_device;

    bool pad = md_input_gamepad_connected();
    Vector2 kb_move = md_read_move_keyboard();
    Vector2 pad_move = {0.0f, 0.0f};
    Vector2 pad_aim = {0.0f, 0.0f};
    bool pad_active = false;

    if (pad) {
        pad_move = md_read_move_gamepad();
        pad_aim = md_read_aim_gamepad();
        pad_active = (Vector2Length(pad_move) > 0.05f) || (Vector2Length(pad_aim) > 0.05f) ||
                     IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_FACE_DOWN) ||
                     IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_FACE_RIGHT) ||
                     IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_FACE_LEFT) ||
                     IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_FACE_UP) ||
                     IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_TRIGGER_1) ||
                     IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_TRIGGER_1) ||
                     IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_TRIGGER_2);
    }

    bool kb_active = (Vector2Length(kb_move) > 0.05f) || IsKeyDown(KEY_LEFT_SHIFT) ||
                     IsKeyDown(KEY_RIGHT_SHIFT) || IsKeyDown(KEY_J) || IsKeyDown(KEY_K) ||
                     IsKeyDown(KEY_L) || IsKeyDown(KEY_SPACE);

    if (pad_active) {
        out.device = MD_INPUT_DEVICE_GAMEPAD;
        s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        out.intent.move = pad_move;
        if (Vector2Length(pad_aim) > 0.05f) {
            out.aim = pad_aim;
            out.has_aim = true;
        }
    } else if (kb_active) {
        out.device = MD_INPUT_DEVICE_KEYBOARD;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        out.intent.move = kb_move;
    } else {
        out.intent.move = (pad && s_last_device == MD_INPUT_DEVICE_GAMEPAD) ? pad_move : kb_move;
        out.device = s_last_device;
        if (pad && Vector2Length(pad_aim) > 0.05f) {
            out.aim = pad_aim;
            out.has_aim = true;
        }
    }

    md_normalize_move(&out.intent.move);

    /* --- Combat: keyboard defaults --- */
    if (IsKeyPressed(KEY_J)) {
        out.intent.light = true;
        if (!pad_active) {
            s_last_device = MD_INPUT_DEVICE_KEYBOARD;
            out.device = MD_INPUT_DEVICE_KEYBOARD;
        }
    }
    if (IsKeyPressed(KEY_K)) {
        out.intent.heavy = true;
        if (!pad_active) {
            s_last_device = MD_INPUT_DEVICE_KEYBOARD;
            out.device = MD_INPUT_DEVICE_KEYBOARD;
        }
    }
    if (IsKeyDown(KEY_K)) {
        out.intent.heavy_held = true;
    }
    if (IsKeyDown(KEY_L)) {
        out.intent.block = true;
    }
    if (IsKeyPressed(KEY_SPACE)) {
        out.intent.finisher = true;
    }
    if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) {
        out.intent.dash = true;
    }

    /* --- Combat: gamepad (Xbox layout via raylib GLFW mapping) --- */
    if (pad) {
        /* A = light, B = heavy, X = block, Y = finisher, RB = dash */
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) {
            out.intent.light = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
            out.device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
            out.intent.heavy = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
            out.device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
            out.intent.heavy_held = true;
        }
        if (IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_FACE_LEFT) ||
            IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) {
            out.intent.block = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
            out.device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_FACE_UP)) {
            out.intent.finisher = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
            out.device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) {
            out.intent.dash = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
            out.device = MD_INPUT_DEVICE_GAMEPAD;
        }
    }

    return out;
}

bool md_input_menu_navigate(int *cursor, int count, int grid_cols)
{
    if (cursor == NULL || count <= 0) {
        return false;
    }

    bool moved = false;
    int c = *cursor;
    int cols = (grid_cols > 0) ? grid_cols : 1;

    if (IsKeyPressed(KEY_LEFT) || IsKeyPressed(KEY_A)) {
        c -= 1;
        moved = true;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
    }
    if (IsKeyPressed(KEY_RIGHT) || IsKeyPressed(KEY_D)) {
        c += 1;
        moved = true;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
    }
    if (IsKeyPressed(KEY_UP) || IsKeyPressed(KEY_W)) {
        c -= cols;
        moved = true;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
    }
    if (IsKeyPressed(KEY_DOWN) || IsKeyPressed(KEY_S)) {
        c += cols;
        moved = true;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
    }

    for (int i = 0; i < count && i < 4; ++i) {
        KeyboardKey key = (KeyboardKey)(KEY_ONE + i);
        if (IsKeyPressed(key)) {
            c = i;
            moved = true;
            s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        }
    }

    if (md_input_gamepad_connected()) {
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_FACE_LEFT)) {
            c -= 1;
            moved = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_FACE_RIGHT)) {
            c += 1;
            moved = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_FACE_UP)) {
            c -= cols;
            moved = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_FACE_DOWN)) {
            c += cols;
            moved = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }

        float lx = GetGamepadAxisMovement(MD_GAMEPAD_INDEX, GAMEPAD_AXIS_LEFT_X);
        float ly = GetGamepadAxisMovement(MD_GAMEPAD_INDEX, GAMEPAD_AXIS_LEFT_Y);
        static int s_stick_cooldown = 0;
        if (s_stick_cooldown > 0) {
            s_stick_cooldown -= 1;
        } else if (fabsf(lx) > 0.55f || fabsf(ly) > 0.55f) {
            if (fabsf(lx) > fabsf(ly)) {
                c += (lx > 0.0f) ? 1 : -1;
            } else {
                c += (ly > 0.0f) ? cols : -cols;
            }
            moved = true;
            s_stick_cooldown = 12;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }

        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) {
            c -= 1;
            moved = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_TRIGGER_1)) {
            c += 1;
            moved = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }
    }

    while (c < 0) {
        c += count;
    }
    while (c >= count) {
        c -= count;
    }
    *cursor = c;
    return moved;
}

bool md_input_menu_confirm(void)
{
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE) || IsKeyPressed(KEY_J)) {
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        return true;
    }
    if (md_input_gamepad_connected() &&
        IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_FACE_DOWN)) {
        s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        return true;
    }
    return false;
}
