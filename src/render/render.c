#include "render/render.h"
#include "render/arena.h"
#include "render/vfx.h"
#include "render/weapon_select.h"
#include "fight/input.h"

#include "raylib.h"

#include <math.h>
#include <stddef.h>

/* Local names matching MdWeaponId — self-contained if weapons.c is absent. */
static const char *md_hud_weapon_name(MdWeaponId id)
{
    static const char *names[MD_WEAPON_COUNT] = {
        "Ember Blades",
        "Rift Glaive",
        "Cinder Bow",
        "Mercury Shield",
    };
    if ((int)id < 0 || (int)id >= MD_WEAPON_COUNT) {
        return names[0];
    }
    return names[id];
}

/* Camera: angled top-down, perspective, locked on arena origin. */
#define MD_CAM_POS_X 0.0f
#define MD_CAM_POS_Y 26.0f
#define MD_CAM_POS_Z 20.0f
#define MD_CAM_FOVY 42.0f

static const Color kClear = {6, 7, 10, 255};

/* Crude weapon silhouettes — readable at arena camera distance. */
static void md_render_draw_weapon(const MdFighter *f, float cx, float cz, float mid_y,
                                  float hand_y, float radius, float fx, float fz, float sx,
                                  float sz, Color rim, Color accent)
{
    Vector3 grip = {cx + fx * radius * 0.95f, hand_y, cz + fz * radius * 0.95f};

    switch (f->weapon) {
    case MD_WEAPON_EMBER_BLADES: {
        /* Dual short blades offset left/right of facing. */
        for (int side = -1; side <= 1; side += 2) {
            float ox = sx * (float)side * radius * 0.75f;
            float oz = sz * (float)side * radius * 0.75f;
            Vector3 hilt = {grip.x + ox, mid_y + radius * 0.05f, grip.z + oz};
            Vector3 tip = {hilt.x + fx * radius * 2.0f, hilt.y + radius * 0.15f,
                           hilt.z + fz * radius * 2.0f};
            DrawCylinderEx(hilt, tip, radius * 0.12f, 0.02f, 6, rim);
            DrawLine3D(hilt, tip, accent);
            DrawSphere(hilt, radius * 0.14f, accent);
        }
        break;
    }
    case MD_WEAPON_RIFT_GLAIVE: {
        /* Long pole with a flat tip blade. */
        Vector3 butt = {cx - fx * radius * 0.9f, mid_y - radius * 0.2f, cz - fz * radius * 0.9f};
        Vector3 tip = {cx + fx * radius * 3.6f, mid_y + radius * 0.25f, cz + fz * radius * 3.6f};
        DrawCylinderEx(butt, tip, radius * 0.10f, radius * 0.07f, 6, rim);
        Vector3 blade_a = {tip.x - fx * radius * 0.35f + sx * radius * 0.45f, tip.y,
                           tip.z - fz * radius * 0.35f + sz * radius * 0.45f};
        Vector3 blade_b = {tip.x - fx * radius * 0.35f - sx * radius * 0.45f, tip.y,
                           tip.z - fz * radius * 0.35f - sz * radius * 0.45f};
        DrawCylinderEx(blade_a, tip, radius * 0.06f, 0.01f, 5, accent);
        DrawCylinderEx(blade_b, tip, radius * 0.06f, 0.01f, 5, accent);
        DrawSphere(tip, radius * 0.16f, accent);
        break;
    }
    case MD_WEAPON_CINDER_BOW: {
        /* Recurve bow arc in front of the body. */
        Vector3 bow = {cx + fx * radius * 1.15f, mid_y, cz + fz * radius * 1.15f};
        Vector3 top = {bow.x + sx * radius * 0.15f, mid_y + radius * 1.35f,
                       bow.z + sz * radius * 0.15f};
        Vector3 bot = {bow.x - sx * radius * 0.15f, mid_y - radius * 1.15f,
                       bow.z - sz * radius * 0.15f};
        Vector3 mid_limb = {bow.x + fx * radius * 0.55f, mid_y, bow.z + fz * radius * 0.55f};
        DrawCylinderEx(bot, mid_limb, radius * 0.07f, radius * 0.09f, 5, rim);
        DrawCylinderEx(mid_limb, top, radius * 0.09f, radius * 0.07f, 5, rim);
        DrawLine3D(top, bot, Fade(accent, 0.85f)); /* string */
        DrawSphere(mid_limb, radius * 0.12f, accent);
        break;
    }
    case MD_WEAPON_MERCURY_SHIELD: {
        /* Round shield disc + short stabbing tip. */
        Vector3 disc = {cx + fx * radius * 1.35f, mid_y + radius * 0.1f, cz + fz * radius * 1.35f};
        DrawSphere(disc, radius * 0.72f, Fade(rim, 0.55f));
        DrawCircle3D(disc, radius * 1.15f, (Vector3){-fz, 0.0f, fx}, 90.0f, Fade(accent, 0.90f));
        DrawCircle3D(disc, radius * 0.70f, (Vector3){-fz, 0.0f, fx}, 90.0f, Fade(rim, 0.70f));
        Vector3 tip = {disc.x + fx * radius * 1.1f, disc.y, disc.z + fz * radius * 1.1f};
        DrawCylinderEx(disc, tip, radius * 0.10f, 0.02f, 5, accent);
        break;
    }
    default: {
        Vector3 nose = {cx + fx * radius * 0.9f, mid_y, cz + fz * radius * 0.9f};
        Vector3 tip = {cx + fx * (radius * 2.4f), mid_y, cz + fz * (radius * 2.4f)};
        DrawCylinderEx(nose, tip, radius * 0.18f, 0.02f, 6, rim);
        DrawLine3D(nose, tip, accent);
        break;
    }
    }
}

void md_render_init(MdGame *game)
{
    if (game == NULL) {
        return;
    }

    game->camera.position = (Vector3){MD_CAM_POS_X, MD_CAM_POS_Y, MD_CAM_POS_Z};
    game->camera.target = (Vector3){0.0f, 0.0f, 0.0f};
    game->camera.up = (Vector3){0.0f, 1.0f, 0.0f};
    game->camera.fovy = MD_CAM_FOVY;
    game->camera.projection = CAMERA_PERSPECTIVE;
}

void md_render_shutdown(void)
{
    /* No GPU resources owned yet (immediate-mode primitives only). */
}

void md_render_arena(const MdFightState *fight)
{
    md_arena_draw(fight);
}

void md_render_fighter(const MdFighter *f, int awakening_stage)
{
    if (f == NULL) {
        return;
    }

    float radius = (f->radius > 0.05f) ? f->radius : 0.55f;
    float height = radius * 3.2f;
    float cx = f->position.x;
    float cz = f->position.z;
    float base_y = f->position.y;
    if (base_y < 0.0f) {
        base_y = 0.0f;
    }

    int stage = awakening_stage;
    if (stage < 0) {
        stage = 0;
    }
    if (stage > 3) {
        stage = 3;
    }

    /* Team materials: ember (warm) vs mercury (cold). */
    Color body;
    Color rim;
    Color accent;
    if (f->ember_team) {
        body = (Color){72, 38, 28, 255};
        rim = (Color){255, 130, 55, 255};
        accent = (Color){255, 190, 90, 255};
    } else {
        body = (Color){(unsigned char)(18 + stage * 6), (unsigned char)(28 + stage * 8),
                       (unsigned char)(36 + stage * 10), 255};
        rim = (Color){(unsigned char)(70 + stage * 20), (unsigned char)(180 + stage * 15),
                      (unsigned char)(200 + stage * 12), 255};
        accent = (Color){(unsigned char)(140 + stage * 20), (unsigned char)(210 + stage * 10),
                         (unsigned char)(220 + stage * 8), 255};
    }

    /* Hit-stun: brief red flash / flicker on the body. */
    if (f->hit_stun > 0.0f) {
        float flicker = 0.55f + 0.45f * fabsf(sinf((float)GetTime() * 48.0f));
        Color hurt = (Color){180, 40, 35, 255};
        body = (Color){(unsigned char)((float)body.r * (1.0f - flicker) + (float)hurt.r * flicker),
                       (unsigned char)((float)body.g * (1.0f - flicker) + (float)hurt.g * flicker),
                       (unsigned char)((float)body.b * (1.0f - flicker) + (float)hurt.b * flicker),
                       255};
        rim = (Color){255, 90, 80, 255};
    }

    /* ACTIVE attack: brighter rim. */
    if (f->attack.phase == MD_PHASE_ACTIVE) {
        rim = (Color){(unsigned char)((rim.r + 255) / 2), (unsigned char)((rim.g + 255) / 2),
                      (unsigned char)((rim.b + 220) / 2), 255};
        accent = WHITE;
    }

    Vector3 foot = {cx, base_y + radius * 0.15f, cz};
    Vector3 head = {cx, base_y + height, cz};

    DrawCapsule(foot, head, radius, 12, 8, body);
    DrawCapsuleWires(foot, head, radius * 1.02f, 10, 6, Fade(rim, 0.75f));

    /* Shoulder band + head orb for silhouette readability */
    DrawSphere((Vector3){cx, base_y + height * 0.72f, cz}, radius * 0.95f, Fade(rim, 0.55f));
    DrawSphere((Vector3){cx, base_y + height + radius * 0.35f, cz}, radius * 0.72f, accent);
    DrawSphereWires((Vector3){cx, base_y + height + radius * 0.35f, cz}, radius * 0.76f, 8, 8,
                    Fade(rim, 0.90f));

    /* Facing / weapon axes: yaw 0 faces +X. */
    float fx = cosf(f->facing_yaw);
    float fz = sinf(f->facing_yaw);
    float sx = -fz; /* left */
    float sz = fx;
    float mid_y = base_y + height * 0.45f;
    float hand_y = base_y + height * 0.52f;

    md_render_draw_weapon(f, cx, cz, mid_y, hand_y, radius, fx, fz, sx, sz, rim, accent);

    /* Mercury awakening plating — hollow twin finishes as it learns. */
    if (!f->ember_team) {
        float plate_a = 0.25f + 0.18f * (float)stage;
        DrawSphere((Vector3){cx + radius * 0.55f, base_y + height * 0.55f, cz}, radius * 0.28f,
                   Fade(rim, plate_a));
        if (stage >= 1) {
            DrawSphere((Vector3){cx - radius * 0.55f, base_y + height * 0.55f, cz}, radius * 0.28f,
                       Fade(rim, plate_a));
        }
        if (stage >= 2) {
            DrawSphere((Vector3){cx, base_y + height * 0.35f, cz + radius * 0.35f}, radius * 0.22f,
                       Fade(accent, 0.45f));
        }
        if (stage >= 3) {
            DrawSphereWires((Vector3){cx, base_y + height * 0.6f, cz}, radius * 1.15f, 10, 10,
                            Fade(accent, 0.55f));
            DrawCircle3D((Vector3){cx, 0.08f, cz}, radius * 1.6f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade(rim, 0.35f));
        }
    }

    /* Soft contact shadow on the deck */
    DrawCircle3D((Vector3){cx, 0.04f, cz}, radius * 1.15f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(BLACK, 0.45f));

    /* Blocking: cold barrier disc in front of the fighter. */
    if (f->blocking) {
        Vector3 disc = {cx + fx * (radius * 1.55f), mid_y + radius * 0.15f, cz + fz * (radius * 1.55f)};
        /* Shield weapon already shows a disc; boost when actively blocking. */
        float boost = (f->weapon == MD_WEAPON_MERCURY_SHIELD) ? 1.15f : 1.0f;
        DrawSphere(disc, radius * 0.55f * boost, Fade((Color){210, 230, 245, 255}, 0.35f));
        DrawCircle3D(disc, radius * 1.05f * boost, (Vector3){-fz, 0.0f, fx}, 90.0f,
                     Fade(WHITE, 0.75f));
        DrawCircle3D(disc, radius * 1.25f * boost, (Vector3){-fz, 0.0f, fx}, 90.0f,
                     Fade((Color){140, 200, 230, 255}, 0.40f));
    }
}

static void md_render_draw_pips(int x, int y, int filled, int total, Color on, Color off)
{
    const int r = 5;
    const int gap = 16;
    for (int i = 0; i < total; i++) {
        int px = x + i * gap;
        Color c = (i < filled) ? on : off;
        DrawCircle(px, y, (float)r, c);
        DrawCircleLines(px, y, (float)(r + 1), Fade(on, 0.35f));
    }
}

static void md_render_hud(const MdGame *game)
{
    const MdFightState *fight = &game->fight;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    DrawText("MIRROR DUEL", 24, 18, 24, (Color){230, 222, 210, 245});

    /* Best-of-5 round pips — first to MD_ROUNDS_TO_WIN. */
    int rounds = MD_ROUNDS_TO_WIN;
    DrawText("FIRST TO 3", 24, 48, 16, (Color){170, 158, 145, 220});

    Color ember_on = (Color){255, 130, 55, 240};
    Color ember_off = (Color){50, 36, 30, 180};
    Color merc_on = (Color){80, 210, 230, 240};
    Color merc_off = (Color){30, 40, 46, 180};

    md_render_draw_pips(24, 78, fight->player_wins, rounds, ember_on, ember_off);
    md_render_draw_pips(sw - 24 - (rounds - 1) * 16, 78, fight->rival_wins, rounds, merc_on, merc_off);

    /* Thin HP read as shell integrity — no ML chrome. */
    const MdFighter *a = &fight->fighters[MD_FIGHTER_PLAYER];
    const MdFighter *b = &fight->fighters[MD_FIGHTER_RIVAL];
    float a_pct = (a->hp_max > 0.0f) ? (a->hp / a->hp_max) : 0.0f;
    float b_pct = (b->hp_max > 0.0f) ? (b->hp / b->hp_max) : 0.0f;
    if (a_pct < 0.0f) {
        a_pct = 0.0f;
    }
    if (a_pct > 1.0f) {
        a_pct = 1.0f;
    }
    if (b_pct < 0.0f) {
        b_pct = 0.0f;
    }
    if (b_pct > 1.0f) {
        b_pct = 1.0f;
    }

    const int bar_w = 200;
    const int bar_h = 8;
    int left_x = 24;
    int right_x = sw - 24 - bar_w;
    int y = 98;

    DrawRectangle(left_x, y, bar_w, bar_h, (Color){40, 36, 34, 200});
    DrawRectangle(left_x, y, (int)(bar_w * a_pct), bar_h, (Color){255, 120, 50, 235});
    DrawText("EMBER", left_x, y + 12, 16, (Color){255, 150, 80, 230});

    DrawRectangle(right_x, y, bar_w, bar_h, (Color){34, 40, 44, 200});
    DrawRectangle(right_x + (int)(bar_w * (1.0f - b_pct)), y, (int)(bar_w * b_pct), bar_h,
                  (Color){80, 210, 230, 235});
    const char *rival_label = "MERCURY";
    if (fight->rival_awakening >= 3) {
        rival_label = "APEX";
    } else if (fight->rival_awakening >= 2) {
        rival_label = "ECHO";
    } else if (fight->rival_awakening >= 1) {
        rival_label = "HOLLOW";
    } else {
        rival_label = "MERCURY";
    }
    int tw = MeasureText(rival_label, 16);
    DrawText(rival_label, right_x + bar_w - tw, y + 12, 16, (Color){120, 220, 235, 230});

    /* Current weapon + finisher meter (0–100). */
    MdWeaponId weapon_id = fight->selected_weapon;
    if ((int)a->weapon >= 0 && (int)a->weapon < MD_WEAPON_COUNT) {
        weapon_id = a->weapon;
    }
    const char *weapon_name = md_hud_weapon_name(weapon_id);
    DrawText(weapon_name, left_x, y + 34, 20, (Color){255, 175, 95, 245});

    float meter = a->finisher_meter;
    if (meter < 0.0f) {
        meter = 0.0f;
    }
    if (meter > MD_FINISHER_METER_MAX) {
        meter = MD_FINISHER_METER_MAX;
    }
    float meter_pct = meter / MD_FINISHER_METER_MAX;
    const int meter_w = 200;
    const int meter_h = 10;
    int meter_y = y + 60;
    DrawText("FINISHER", left_x, meter_y, 16, (Color){210, 200, 185, 230});
    DrawRectangle(left_x, meter_y + 20, meter_w, meter_h, (Color){36, 32, 30, 210});
    Color meter_fill = (meter_pct >= 1.0f) ? (Color){255, 200, 90, 245} : (Color){255, 130, 55, 230};
    if (meter_pct >= 1.0f) {
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 7.0f));
        meter_fill = (Color){255, (unsigned char)(180.0f + 60.0f * pulse),
                             (unsigned char)(70.0f + 50.0f * pulse), 255};
        DrawRectangle(left_x - 3, meter_y + 17, meter_w + 6, meter_h + 6,
                      Fade((Color){255, 190, 80, 255}, 0.18f * pulse));
        DrawText("READY", left_x + meter_w - MeasureText("READY", 16), meter_y, 16,
                 Fade((Color){255, 210, 120, 255}, 0.65f + 0.35f * pulse));
    }
    DrawRectangle(left_x, meter_y + 20, (int)(meter_w * meter_pct), meter_h, meter_fill);
    DrawRectangleLines(left_x, meter_y + 20, meter_w, meter_h,
                       (meter_pct >= 1.0f) ? (Color){255, 200, 110, 240} : (Color){90, 70, 50, 220});

    if (fight->match_over || game->scene == MD_SCENE_MATCH_OVER) {
        const char *msg = "MATCH OVER";
        int mw = MeasureText(msg, 44);
        DrawText(msg, (sw - mw) / 2, sh / 2 - 48, 44, (Color){240, 230, 220, 245});

        const char *winner = "DRAW";
        Color wc = (Color){190, 180, 170, 230};
        if (fight->match_winner == MD_FIGHTER_PLAYER) {
            winner = "EMBER";
            wc = ember_on;
        } else if (fight->match_winner == MD_FIGHTER_RIVAL) {
            winner = "MERCURY";
            wc = merc_on;
        }
        int ww = MeasureText(winner, 30);
        DrawText(winner, (sw - ww) / 2, sh / 2 + 6, 30, wc);

        const char *hint = "R / A / Enter  rematch    W / Y / Tab  change arm";
        int hw = MeasureText(hint, 20);
        DrawText(hint, (sw - hw) / 2, sh / 2 + 48, 20, (Color){220, 210, 195, 235});
    } else if (fight->round_over) {
        const char *msg = "ROUND OVER";
        if (fight->ko_fighter >= 0) {
            msg = "KO";
        } else if (fight->ring_out_fighter >= 0) {
            msg = "RING OUT";
        }
        int mw = MeasureText(msg, 44);
        DrawText(msg, (sw - mw) / 2, sh / 2 - 20, 44, (Color){240, 230, 220, 245});
    }

    /* High-contrast control legend — shows active device. */
    const char *controls_kb =
        "WASD move | Shift dash | J light | K heavy | L block | Space finisher | soft aim assist";
    const char *controls_pad =
        "L-stick move | R-stick aim | RB dash | A light | B heavy | X block | Y finisher";
    const char *controls =
        (md_input_last_device() == MD_INPUT_DEVICE_GAMEPAD) ? controls_pad : controls_kb;
    DrawRectangle(0, sh - 44, sw, 44, (Color){8, 8, 10, 210});
    DrawText(controls, 24, sh - 30, 18, (Color){235, 225, 210, 245});
}

void md_render_frame(const MdGame *game)
{
    if (game == NULL) {
        return;
    }

    /* Camera shake mutates presentation state; base pose is restored each frame in vfx. */
    md_vfx_apply_camera((MdGame *)game);

    BeginDrawing();
    ClearBackground(kClear);

    BeginMode3D(game->camera);
    md_render_arena(&game->fight);
    for (int i = 0; i < MD_MAX_FIGHTERS; i++) {
        int awakening = 0;
        if (!game->fight.fighters[i].ember_team) {
            awakening = game->fight.rival_awakening;
        }
        md_render_fighter(&game->fight.fighters[i], awakening);
    }
    md_vfx_draw(&game->fight);
    EndMode3D();

    if (game->scene == MD_SCENE_WEAPON_SELECT) {
        md_weapon_select_draw(game);
    } else {
        md_render_hud(game);
    }
    EndDrawing();
}
