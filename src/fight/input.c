#include "fight/input.h"

#include "fight/fight.h"

#include "raylib.h"
#include "raymath.h"

#include <math.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "core/fsutil.h"

#define MD_GAMEPAD_INDEX 0
#define MD_STICK_DEADZONE 0.22f
#define MD_AIM_DEADZONE 0.28f

static MdInputDevice s_last_device = MD_INPUT_DEVICE_KEYBOARD;

typedef struct MdBindingSet {
    int key[MD_BIND_COUNT];
    int pad[MD_BIND_COUNT];
} MdBindingSet;

static MdBindingSet s_binds;
static bool s_listening;
static MdActionBind s_listen_action;
static bool s_binds_ready;

/* Edge buffer: IsKeyPressed is one frame only; fixed-step / hitstop can miss it. */
#define MD_INPUT_BUFFER_FRAMES 10
static struct {
    bool light;
    bool heavy;
    bool finisher;
    int light_age;
    int heavy_age;
    int finisher_age;
} s_combat_edges;

static void md_input_bindings_set_defaults(MdBindingSet *b)
{
    b->key[MD_BIND_DASH] = KEY_LEFT_SHIFT;
    b->key[MD_BIND_LIGHT] = KEY_J;
    b->key[MD_BIND_HEAVY] = KEY_K;
    b->key[MD_BIND_BLOCK] = KEY_L;
    b->key[MD_BIND_FINISHER] = KEY_SPACE;
    b->pad[MD_BIND_DASH] = GAMEPAD_BUTTON_RIGHT_TRIGGER_1;
    b->pad[MD_BIND_LIGHT] = GAMEPAD_BUTTON_RIGHT_FACE_DOWN;
    b->pad[MD_BIND_HEAVY] = GAMEPAD_BUTTON_RIGHT_FACE_RIGHT;
    b->pad[MD_BIND_BLOCK] = GAMEPAD_BUTTON_RIGHT_FACE_LEFT;
    b->pad[MD_BIND_FINISHER] = GAMEPAD_BUTTON_RIGHT_FACE_UP;
}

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

/* Screen-space move: +x = screen right, -y = screen up (W), +y = screen down (S). */
static Vector2 md_read_move_keyboard_screen(void)
{
    Vector2 move = {0.0f, 0.0f};
    if (IsKeyDown(KEY_W) || IsKeyDown(KEY_UP)) {
        move.y -= 1.0f; /* up on screen */
    }
    if (IsKeyDown(KEY_S) || IsKeyDown(KEY_DOWN)) {
        move.y += 1.0f; /* down on screen */
    }
    if (IsKeyDown(KEY_A) || IsKeyDown(KEY_LEFT)) {
        move.x -= 1.0f;
    }
    if (IsKeyDown(KEY_D) || IsKeyDown(KEY_RIGHT)) {
        move.x += 1.0f;
    }
    return move;
}

static Vector2 md_read_move_gamepad_screen(void)
{
    float lx = md_apply_deadzone(GetGamepadAxisMovement(MD_GAMEPAD_INDEX, GAMEPAD_AXIS_LEFT_X),
                                 MD_STICK_DEADZONE);
    /* Raylib stick +Y is down; matches our screen-space +y = down. */
    float ly = md_apply_deadzone(GetGamepadAxisMovement(MD_GAMEPAD_INDEX, GAMEPAD_AXIS_LEFT_Y),
                                 MD_STICK_DEADZONE);
    return (Vector2){lx, ly};
}

static Vector2 md_read_aim_gamepad_screen(void)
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

/* Convert screen-space stick (right/down) into world XZ using the fight camera. */
static Vector2 md_screen_to_world_xz(Vector2 screen, const Camera3D *camera)
{
    Vector3 right = {1.0f, 0.0f, 0.0f};
    Vector3 forward = {0.0f, 0.0f, -1.0f}; /* default: screen-up = -Z */

    if (camera != NULL) {
        Vector3 to_target = {
            camera->target.x - camera->position.x,
            0.0f,
            camera->target.z - camera->position.z
        };
        float flen = sqrtf(to_target.x * to_target.x + to_target.z * to_target.z);
        if (flen > 1e-4f) {
            forward.x = to_target.x / flen;
            forward.z = to_target.z / flen;
        }
        /* Right = forward × world-up (Y-up, RH): (-fz, 0, fx) — screen-right. */
        right.x = -forward.z;
        right.z = forward.x;
        float rlen = sqrtf(right.x * right.x + right.z * right.z);
        if (rlen > 1e-4f) {
            right.x /= rlen;
            right.z /= rlen;
        } else {
            right = (Vector3){1.0f, 0.0f, 0.0f};
        }
    }

    /* screen.x = strafe along camera right
     * screen.y = down on screen → move opposite of camera forward */
    Vector2 world = {
        right.x * screen.x + forward.x * (-screen.y),
        right.z * screen.x + forward.z * (-screen.y)
    };
    return world;
}

bool md_input_gamepad_connected(void)
{
    return IsGamepadAvailable(MD_GAMEPAD_INDEX);
}

MdInputDevice md_input_last_device(void)
{
    return s_last_device;
}

void md_input_clear_combat_edges(void)
{
    memset(&s_combat_edges, 0, sizeof(s_combat_edges));
}

void md_input_consume_combat_edge(MdAttackKind kind)
{
    switch (kind) {
    case MD_ATK_LIGHT:
        s_combat_edges.light = false;
        s_combat_edges.light_age = 0;
        break;
    case MD_ATK_HEAVY:
        s_combat_edges.heavy = false;
        s_combat_edges.heavy_age = 0;
        break;
    case MD_ATK_FINISHER:
        s_combat_edges.finisher = false;
        s_combat_edges.finisher_age = 0;
        break;
    default:
        break;
    }
}

void md_input_gather_combat_edges(void)
{
    if (!s_binds_ready) {
        md_input_bindings_set_defaults(&s_binds);
        s_binds_ready = true;
    }

    /* Age out stale buffered presses. */
    if (s_combat_edges.light) {
        s_combat_edges.light_age += 1;
        if (s_combat_edges.light_age > MD_INPUT_BUFFER_FRAMES) {
            s_combat_edges.light = false;
            s_combat_edges.light_age = 0;
        }
    }
    if (s_combat_edges.heavy) {
        s_combat_edges.heavy_age += 1;
        if (s_combat_edges.heavy_age > MD_INPUT_BUFFER_FRAMES) {
            s_combat_edges.heavy = false;
            s_combat_edges.heavy_age = 0;
        }
    }
    if (s_combat_edges.finisher) {
        s_combat_edges.finisher_age += 1;
        if (s_combat_edges.finisher_age > MD_INPUT_BUFFER_FRAMES) {
            s_combat_edges.finisher = false;
            s_combat_edges.finisher_age = 0;
        }
    }

    if (IsKeyPressed(s_binds.key[MD_BIND_LIGHT])) {
        s_combat_edges.light = true;
        s_combat_edges.light_age = 0;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
    }
    if (IsKeyPressed(s_binds.key[MD_BIND_HEAVY])) {
        s_combat_edges.heavy = true;
        s_combat_edges.heavy_age = 0;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
    }
    if (IsKeyPressed(s_binds.key[MD_BIND_FINISHER])) {
        s_combat_edges.finisher = true;
        s_combat_edges.finisher_age = 0;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
    }

    if (md_input_gamepad_connected()) {
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, s_binds.pad[MD_BIND_LIGHT])) {
            s_combat_edges.light = true;
            s_combat_edges.light_age = 0;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, s_binds.pad[MD_BIND_HEAVY])) {
            s_combat_edges.heavy = true;
            s_combat_edges.heavy_age = 0;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, s_binds.pad[MD_BIND_FINISHER])) {
            s_combat_edges.finisher = true;
            s_combat_edges.finisher_age = 0;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        }
    }
}

MdPlayerInput md_input_poll_player(const Camera3D *camera)
{
    if (!s_binds_ready) {
        md_input_bindings_set_defaults(&s_binds);
        s_binds_ready = true;
    }

    MdPlayerInput out;
    memset(&out, 0, sizeof(out));
    out.device = s_last_device;

    bool pad = md_input_gamepad_connected();
    Vector2 kb_screen = md_read_move_keyboard_screen();
    Vector2 pad_screen = {0.0f, 0.0f};
    Vector2 pad_aim_screen = {0.0f, 0.0f};
    bool pad_move_active = false;
    bool pad_aim_active = false;

    if (pad) {
        pad_screen = md_read_move_gamepad_screen();
        pad_aim_screen = md_read_aim_gamepad_screen();
        pad_move_active = Vector2Length(pad_screen) > 0.05f;
        pad_aim_active = Vector2Length(pad_aim_screen) > 0.05f;
    }

    bool kb_move_active = Vector2Length(kb_screen) > 0.05f;
    bool kb_btn_active = IsKeyDown(s_binds.key[MD_BIND_DASH]) ||
                         (s_binds.key[MD_BIND_DASH] == KEY_LEFT_SHIFT && IsKeyDown(KEY_RIGHT_SHIFT)) ||
                         IsKeyDown(s_binds.key[MD_BIND_LIGHT]) ||
                         IsKeyDown(s_binds.key[MD_BIND_HEAVY]) ||
                         IsKeyDown(s_binds.key[MD_BIND_BLOCK]) ||
                         IsKeyDown(s_binds.key[MD_BIND_FINISHER]);

    Vector2 screen_move = {0.0f, 0.0f};

    /* Keyboard movement always wins over stick so a connected pad can't steal WASD. */
    if (kb_move_active) {
        screen_move = kb_screen;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        out.device = MD_INPUT_DEVICE_KEYBOARD;
    } else if (pad_move_active) {
        screen_move = pad_screen;
        s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        out.device = MD_INPUT_DEVICE_GAMEPAD;
    }

    md_normalize_move(&screen_move);
    out.intent.move = md_screen_to_world_xz(screen_move, camera);

    if (pad_aim_active) {
        Vector2 aim_world = md_screen_to_world_xz(pad_aim_screen, camera);
        float alen = Vector2Length(aim_world);
        if (alen > 0.05f) {
            out.aim = Vector2Scale(aim_world, 1.0f / alen);
            out.has_aim = true;
            if (!kb_move_active && !kb_btn_active) {
                s_last_device = MD_INPUT_DEVICE_GAMEPAD;
                out.device = MD_INPUT_DEVICE_GAMEPAD;
            }
        }
    }

    /* --- Combat edges from buffer (gathered once per render frame) --- */
    if (s_combat_edges.light) {
        out.intent.light = true;
        out.device = s_last_device;
    }
    if (s_combat_edges.heavy) {
        out.intent.heavy = true;
        out.device = s_last_device;
    }
    if (s_combat_edges.finisher) {
        out.intent.finisher = true;
        out.device = s_last_device;
    }

    /* Held states (charge / block / dash) — not edge-triggered. */
    if (IsKeyDown(s_binds.key[MD_BIND_HEAVY])) {
        out.intent.heavy_held = true;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        out.device = MD_INPUT_DEVICE_KEYBOARD;
    }
    if (IsKeyDown(s_binds.key[MD_BIND_BLOCK])) {
        out.intent.block = true;
    }
    if (IsKeyDown(s_binds.key[MD_BIND_DASH]) ||
        (s_binds.key[MD_BIND_DASH] == KEY_LEFT_SHIFT && IsKeyDown(KEY_RIGHT_SHIFT))) {
        out.intent.dash = true;
    }

    if (pad) {
        if (IsGamepadButtonDown(MD_GAMEPAD_INDEX, s_binds.pad[MD_BIND_HEAVY])) {
            out.intent.heavy_held = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
            out.device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonDown(MD_GAMEPAD_INDEX, s_binds.pad[MD_BIND_BLOCK]) ||
            IsGamepadButtonDown(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_LEFT_TRIGGER_1)) {
            out.intent.block = true;
            s_last_device = MD_INPUT_DEVICE_GAMEPAD;
            out.device = MD_INPUT_DEVICE_GAMEPAD;
        }
        if (IsGamepadButtonDown(MD_GAMEPAD_INDEX, s_binds.pad[MD_BIND_DASH])) {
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
    /* Do not use KEY_J — that's the default light attack and would eat presses. */
    if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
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

bool md_input_menu_back(void)
{
    if (IsKeyPressed(KEY_BACKSPACE)) {
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        return true;
    }
    if (md_input_gamepad_connected() &&
        IsGamepadButtonPressed(MD_GAMEPAD_INDEX, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT)) {
        s_last_device = MD_INPUT_DEVICE_GAMEPAD;
        return true;
    }
    return false;
}

/* --- M6 remappable bindings (defaults = README). --- */

void md_input_bindings_init(void)
{
    md_input_bindings_set_defaults(&s_binds);
    s_listening = false;
    s_binds_ready = true;
    if (!md_input_bindings_load()) {
        md_input_bindings_save();
    }
}

void md_input_bindings_reset_defaults(void)
{
    md_input_bindings_set_defaults(&s_binds);
    s_listening = false;
}

bool md_input_bindings_load(void)
{
    FILE *f = fopen("saves/controls.cfg", "r");
    if (f == NULL) {
        return false;
    }
    MdBindingSet tmp;
    int n = fscanf(f, "%d %d %d %d %d %d %d %d %d %d",
                   &tmp.key[0], &tmp.key[1], &tmp.key[2], &tmp.key[3], &tmp.key[4],
                   &tmp.pad[0], &tmp.pad[1], &tmp.pad[2], &tmp.pad[3], &tmp.pad[4]);
    fclose(f);
    if (n != 10) {
        return false;
    }
    s_binds = tmp;
    return true;
}

bool md_input_bindings_save(void)
{
    md_mkdir("saves");
    FILE *f = fopen("saves/controls.cfg", "w");
    if (f == NULL) {
        return false;
    }
    fprintf(f, "%d %d %d %d %d %d %d %d %d %d\n",
            s_binds.key[0], s_binds.key[1], s_binds.key[2], s_binds.key[3], s_binds.key[4],
            s_binds.pad[0], s_binds.pad[1], s_binds.pad[2], s_binds.pad[3], s_binds.pad[4]);
    fclose(f);
    return true;
}

const char *md_input_bind_name(MdActionBind action)
{
    static const char *names[MD_BIND_COUNT] = {"Dash", "Light", "Heavy", "Block", "Finisher"};
    if (action < 0 || action >= MD_BIND_COUNT) {
        return "?";
    }
    return names[action];
}

const char *md_input_bind_key_label(MdActionBind action)
{
    static char buf[16];

    if (action < 0 || action >= MD_BIND_COUNT) {
        return "?";
    }
    if (!s_binds_ready) {
        md_input_bindings_set_defaults(&s_binds);
        s_binds_ready = true;
    }
    int k = s_binds.key[action];
    if (k == KEY_LEFT_SHIFT || k == KEY_RIGHT_SHIFT) {
        return "Shift";
    }
    if (k == KEY_LEFT_CONTROL || k == KEY_RIGHT_CONTROL) {
        return "Ctrl";
    }
    if (k == KEY_LEFT_ALT || k == KEY_RIGHT_ALT) {
        return "Alt";
    }
    if (k == KEY_SPACE) {
        return "Space";
    }
    if (k == KEY_ENTER) {
        return "Enter";
    }
    if (k == KEY_TAB) {
        return "Tab";
    }
    if (k == KEY_BACKSPACE) {
        return "Backspace";
    }
    if (k == KEY_UP) {
        return "Up";
    }
    if (k == KEY_DOWN) {
        return "Down";
    }
    if (k == KEY_LEFT) {
        return "Left";
    }
    if (k == KEY_RIGHT) {
        return "Right";
    }
    if (k >= KEY_A && k <= KEY_Z) {
        buf[0] = (char)('A' + (k - KEY_A));
        buf[1] = '\0';
        return buf;
    }
    if (k >= KEY_ZERO && k <= KEY_NINE) {
        buf[0] = (char)('0' + (k - KEY_ZERO));
        buf[1] = '\0';
        return buf;
    }
    if (k >= KEY_F1 && k <= KEY_F12) {
        int n = 1 + (k - KEY_F1);
        if (n >= 10) {
            buf[0] = 'F';
            buf[1] = '1';
            buf[2] = (char)('0' + (n - 10));
            buf[3] = '\0';
        } else {
            buf[0] = 'F';
            buf[1] = (char)('0' + n);
            buf[2] = '\0';
        }
        return buf;
    }
    snprintf(buf, sizeof(buf), "Key%d", k);
    return buf;
}

const char *md_input_bind_pad_label(MdActionBind action)
{
    if (action < 0 || action >= MD_BIND_COUNT) {
        return "?";
    }
    if (!s_binds_ready) {
        md_input_bindings_set_defaults(&s_binds);
        s_binds_ready = true;
    }
    switch (s_binds.pad[action]) {
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_1:
        return "RB";
    case GAMEPAD_BUTTON_RIGHT_TRIGGER_2:
        return "RT";
    case GAMEPAD_BUTTON_RIGHT_FACE_DOWN:
        return "A";
    case GAMEPAD_BUTTON_RIGHT_FACE_RIGHT:
        return "B";
    case GAMEPAD_BUTTON_RIGHT_FACE_LEFT:
        return "X";
    case GAMEPAD_BUTTON_RIGHT_FACE_UP:
        return "Y";
    case GAMEPAD_BUTTON_LEFT_TRIGGER_1:
        return "LB";
    case GAMEPAD_BUTTON_LEFT_TRIGGER_2:
        return "LT";
    case GAMEPAD_BUTTON_LEFT_FACE_UP:
        return "D-Up";
    case GAMEPAD_BUTTON_LEFT_FACE_RIGHT:
        return "D-Right";
    case GAMEPAD_BUTTON_LEFT_FACE_DOWN:
        return "D-Down";
    case GAMEPAD_BUTTON_LEFT_FACE_LEFT:
        return "D-Left";
    default:
        return "Btn";
    }
}

bool md_input_bindings_listening(void)
{
    return s_listening;
}

void md_input_bindings_begin_rebind(MdActionBind action)
{
    if (action < 0 || action >= MD_BIND_COUNT) {
        return;
    }
    s_listen_action = action;
    s_listening = true;
}

void md_input_bindings_cancel_rebind(void)
{
    s_listening = false;
}

bool md_input_bindings_poll_rebind(void)
{
    if (!s_listening) {
        return false;
    }

    /* Skip Esc — reserved to cancel listening (game.c). */
    for (int k = KEY_SPACE; k <= KEY_Z; ++k) {
        if (k == KEY_ESCAPE) {
            continue;
        }
        if (IsKeyPressed(k)) {
            s_binds.key[s_listen_action] = k;
            s_listening = false;
            s_last_device = MD_INPUT_DEVICE_KEYBOARD;
            return true;
        }
    }
    if (IsKeyPressed(KEY_LEFT_SHIFT) || IsKeyPressed(KEY_RIGHT_SHIFT)) {
        s_binds.key[s_listen_action] = KEY_LEFT_SHIFT;
        s_listening = false;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        return true;
    }
    if (IsKeyPressed(KEY_LEFT_CONTROL) || IsKeyPressed(KEY_RIGHT_CONTROL)) {
        s_binds.key[s_listen_action] = KEY_LEFT_CONTROL;
        s_listening = false;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        return true;
    }
    if (IsKeyPressed(KEY_TAB)) {
        s_binds.key[s_listen_action] = KEY_TAB;
        s_listening = false;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        return true;
    }
    if (IsKeyPressed(KEY_ENTER)) {
        s_binds.key[s_listen_action] = KEY_ENTER;
        s_listening = false;
        s_last_device = MD_INPUT_DEVICE_KEYBOARD;
        return true;
    }
    for (int k = KEY_F1; k <= KEY_F12; ++k) {
        if (IsKeyPressed(k)) {
            s_binds.key[s_listen_action] = k;
            s_listening = false;
            s_last_device = MD_INPUT_DEVICE_KEYBOARD;
            return true;
        }
    }
    if (md_input_gamepad_connected()) {
        const int pads[] = {
            GAMEPAD_BUTTON_RIGHT_FACE_DOWN, GAMEPAD_BUTTON_RIGHT_FACE_RIGHT,
            GAMEPAD_BUTTON_RIGHT_FACE_LEFT, GAMEPAD_BUTTON_RIGHT_FACE_UP,
            GAMEPAD_BUTTON_RIGHT_TRIGGER_1, GAMEPAD_BUTTON_LEFT_TRIGGER_1,
            GAMEPAD_BUTTON_LEFT_TRIGGER_2, GAMEPAD_BUTTON_RIGHT_TRIGGER_2,
            GAMEPAD_BUTTON_LEFT_FACE_UP, GAMEPAD_BUTTON_LEFT_FACE_RIGHT,
            GAMEPAD_BUTTON_LEFT_FACE_DOWN, GAMEPAD_BUTTON_LEFT_FACE_LEFT,
        };
        for (unsigned i = 0; i < sizeof(pads) / sizeof(pads[0]); ++i) {
            if (IsGamepadButtonPressed(MD_GAMEPAD_INDEX, pads[i])) {
                s_binds.pad[s_listen_action] = pads[i];
                s_listening = false;
                s_last_device = MD_INPUT_DEVICE_GAMEPAD;
                return true;
            }
        }
    }
    return false;
}

void md_input_rumble(bool enabled, float left, float right, float seconds)
{
    if (!enabled || !md_input_gamepad_connected()) {
        return;
    }
    if (left < 0.0f) {
        left = 0.0f;
    }
    if (left > 1.0f) {
        left = 1.0f;
    }
    if (right < 0.0f) {
        right = 0.0f;
    }
    if (right > 1.0f) {
        right = 1.0f;
    }
    if (seconds < 0.0f) {
        seconds = 0.0f;
    }
    /* raylib 5.5+ */
    SetGamepadVibration(MD_GAMEPAD_INDEX, left, right, seconds);
}
