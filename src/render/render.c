#include "render/render.h"
#include "render/arena.h"
#include "render/controls.h"
#include "render/menu.h"
#include "render/pause.h"
#include "render/vfx.h"
#include "render/weapon_select.h"
#include "core/profile.h"
#include "fight/input.h"
#include "rival/rival.h"

#include "raylib.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>

/* Present overlays read fight->present only — no link dep on present.c. */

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
    md_render_fighter_ex(f, awakening_stage, 0.0f);
}

void md_render_fighter_ex(const MdFighter *f, int awakening_stage, float plating_pulse)
{
    if (f == NULL) {
        return;
    }

    float radius = (f->radius > 0.05f) ? f->radius : 0.55f;
    float height = radius * 3.2f;
    float cx = f->position.x;
    float cz = f->position.z;
    float base_y = f->position.y;

    int stage = awakening_stage;
    if (stage < 0) {
        stage = 0;
    }
    if (stage > 3) {
        stage = 3;
    }
    if (plating_pulse < 0.0f) {
        plating_pulse = 0.0f;
    }
    if (plating_pulse > 1.0f) {
        plating_pulse = 1.0f;
    }

    /* Team materials: ember (warm Legend) vs mercury (cold Awakening). */
    Color body;
    Color rim;
    Color accent;
    if (f->ember_team) {
        /* SPARK soft → INFERNO full heat — stage scales body/rim like mercury. */
        body = (Color){(unsigned char)(58 + stage * 10), (unsigned char)(30 + stage * 6),
                       (unsigned char)(22 + stage * 3), 255};
        rim = (Color){(unsigned char)(230 + stage * 8), (unsigned char)(100 + stage * 20),
                      (unsigned char)(40 + stage * 10), 255};
        accent = (Color){255, (unsigned char)(155 + stage * 22), (unsigned char)(70 + stage * 18),
                         255};
        if (plating_pulse > 0.01f) {
            rim = (Color){(unsigned char)((float)rim.r + (255.0f - (float)rim.r) * plating_pulse * 0.45f),
                          (unsigned char)((float)rim.g + (255.0f - (float)rim.g) * plating_pulse * 0.40f),
                          (unsigned char)((float)rim.b + (255.0f - (float)rim.b) * plating_pulse * 0.30f),
                          255};
            accent = (Color){(unsigned char)((float)accent.r + (255.0f - (float)accent.r) * plating_pulse * 0.5f),
                             (unsigned char)((float)accent.g + (255.0f - (float)accent.g) * plating_pulse * 0.45f),
                             (unsigned char)((float)accent.b + (255.0f - (float)accent.b) * plating_pulse * 0.35f),
                             255};
        }
    } else {
        body = (Color){(unsigned char)(18 + stage * 6), (unsigned char)(28 + stage * 8),
                       (unsigned char)(36 + stage * 10), 255};
        rim = (Color){(unsigned char)(70 + stage * 20), (unsigned char)(180 + stage * 15),
                      (unsigned char)(200 + stage * 12), 255};
        accent = (Color){(unsigned char)(140 + stage * 20), (unsigned char)(210 + stage * 10),
                         (unsigned char)(220 + stage * 8), 255};
        if (plating_pulse > 0.01f) {
            rim = (Color){(unsigned char)((float)rim.r + (255.0f - (float)rim.r) * plating_pulse * 0.45f),
                          (unsigned char)((float)rim.g + (255.0f - (float)rim.g) * plating_pulse * 0.35f),
                          (unsigned char)((float)rim.b + (255.0f - (float)rim.b) * plating_pulse * 0.25f), 255};
            accent = (Color){(unsigned char)((float)accent.r + (255.0f - (float)accent.r) * plating_pulse * 0.5f),
                             (unsigned char)((float)accent.g + (255.0f - (float)accent.g) * plating_pulse * 0.4f),
                             (unsigned char)((float)accent.b + (255.0f - (float)accent.b) * plating_pulse * 0.3f),
                             255};
        }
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

    /* Dash afterimage trail — faded ghost capsules along recent velocity. */
    if (f->dash_timer > 0.0f) {
        float spd = sqrtf(f->velocity.x * f->velocity.x + f->velocity.z * f->velocity.z);
        if (spd > 0.5f) {
            float inv = 1.0f / spd;
            float bx = -f->velocity.x * inv;
            float bz = -f->velocity.z * inv;
            Color trail = f->ember_team ? (Color){255, 140, 55, 255} : (Color){80, 210, 230, 255};
            for (int g = 1; g <= 4; g++) {
                float back = (float)g * 0.55f;
                float fade = (1.0f - (float)g * 0.22f) * 0.45f;
                Vector3 gfoot = {cx + bx * back, foot.y, cz + bz * back};
                Vector3 ghead = {cx + bx * back, head.y, cz + bz * back};
                DrawCapsule(gfoot, ghead, radius * (1.0f - (float)g * 0.08f), 8, 6,
                            Fade(trail, fade));
                DrawSphere((Vector3){gfoot.x, gfoot.y + height * 0.45f, gfoot.z},
                           radius * 0.35f * fade, Fade(trail, fade * 0.8f));
            }
        }
    }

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

    /* Progressive plating — Ember Legend (warm) or Mercury Awakening (cold). */
    {
        float plate_a = 0.25f + 0.18f * (float)stage + plating_pulse * 0.45f;
        if (plate_a > 0.95f) {
            plate_a = 0.95f;
        }
        /* SPARK / MERCURY: soft shoulder ember or mercury bead. */
        DrawSphere((Vector3){cx + radius * 0.55f, base_y + height * 0.55f, cz},
                   radius * (0.28f + plating_pulse * 0.12f), Fade(rim, plate_a));
        /* KINDLED / HOLLOW: crack beads along the other shoulder. */
        if (stage >= 1 || plating_pulse > 0.2f) {
            DrawSphere((Vector3){cx - radius * 0.55f, base_y + height * 0.55f, cz},
                       radius * (0.28f + plating_pulse * 0.12f), Fade(rim, plate_a));
            if (f->ember_team) {
                /* Ember cracks — small heat freckles along the torso. */
                DrawSphere((Vector3){cx + radius * 0.25f, base_y + height * 0.42f, cz + radius * 0.4f},
                           radius * 0.12f, Fade(accent, 0.40f + 0.12f * (float)stage));
                DrawSphere((Vector3){cx - radius * 0.30f, base_y + height * 0.62f, cz - radius * 0.25f},
                           radius * 0.10f, Fade(rim, 0.35f + 0.12f * (float)stage));
            }
        }
        /* BLAZE / ECHO: idle heat core. */
        if (stage >= 2 || plating_pulse > 0.35f) {
            DrawSphere((Vector3){cx, base_y + height * 0.35f, cz + radius * 0.35f},
                       radius * (0.22f + plating_pulse * 0.1f), Fade(accent, 0.45f + plating_pulse * 0.4f));
            if (f->ember_team) {
                DrawSphere((Vector3){cx, base_y + height * 0.50f, cz},
                           radius * (0.55f + 0.08f * (float)stage), Fade(rim, 0.12f + 0.06f * (float)stage));
            }
        }
        /* INFERNO / APEX: full plating shell + ground ring. */
        if (stage >= 3 || plating_pulse > 0.5f) {
            DrawSphereWires((Vector3){cx, base_y + height * 0.6f, cz},
                            radius * (1.15f + plating_pulse * 0.35f), 10, 10,
                            Fade(accent, 0.55f + plating_pulse * 0.35f));
            DrawCircle3D((Vector3){cx, base_y + 0.08f, cz}, radius * (1.6f + plating_pulse * 0.8f),
                         (Vector3){1.0f, 0.0f, 0.0f}, 90.0f, Fade(rim, 0.35f + plating_pulse * 0.4f));
        }
        if (plating_pulse > 0.05f) {
            float ring = radius * (1.8f + plating_pulse * 1.4f);
            DrawCircle3D((Vector3){cx, base_y + 0.06f, cz}, ring, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade(accent, 0.25f + plating_pulse * 0.45f));
            DrawSphere((Vector3){cx, base_y + height * 0.55f, cz}, radius * (1.4f + plating_pulse * 0.6f),
                       Fade(rim, 0.08f + plating_pulse * 0.12f));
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
    /* Ember Legend title — diegetic stage name, not a meter. */
    const char *legend_label = md_legend_name((MdLegendStage)fight->player_legend);
    DrawText(legend_label, left_x, y + 12, 16, (Color){255, 150, 80, 230});

    DrawRectangle(right_x, y, bar_w, bar_h, (Color){34, 40, 44, 200});
    DrawRectangle(right_x + (int)(bar_w * (1.0f - b_pct)), y, (int)(bar_w * b_pct), bar_h,
                  (Color){80, 210, 230, 235});
    const char *rival_label = md_awakening_title(fight->rival_awakening);
    int tw = MeasureText(rival_label, 16);
    DrawText(rival_label, right_x + bar_w - tw, y + 12, 16, (Color){120, 220, 235, 230});

    /* Frozen rematch badge — mercury chip so learning-off is obvious. */
    bool frozen_hud = fight->frozen_rival || md_rival_is_frozen();
    if (frozen_hud) {
        float fp = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.4f));
        const char *badge = "PAST SELF";
        const char *sub = "FROZEN MIRROR · learning off";
        int bw = MeasureText(badge, 18);
        int sw_sub = MeasureText(sub, 14);
        int chip_w = (bw > sw_sub ? bw : sw_sub) + 28;
        int chip_x = right_x + bar_w - chip_w;
        int chip_y = y + 34;
        DrawRectangle(chip_x, chip_y, chip_w, 40, (Color){12, 22, 28, 230});
        DrawRectangleLinesEx((Rectangle){(float)chip_x, (float)chip_y, (float)chip_w, 40.0f}, 1.5f,
                             Fade((Color){90, 210, 230, 255}, 0.45f + 0.40f * fp));
        DrawRectangle(chip_x, chip_y, 4, 40, Fade((Color){100, 220, 240, 255}, 0.70f + 0.30f * fp));
        DrawText(badge, chip_x + 14, chip_y + 4, 18,
                 Fade((Color){140, 230, 245, 255}, 0.85f + 0.15f * fp));
        DrawText(sub, chip_x + 14, chip_y + 22, 14, Fade((Color){150, 190, 205, 255}, 0.90f));
    }

    /* Current weapon + finisher meter (0–100). Asymmetric: both kits named. */
    MdWeaponId weapon_id = fight->selected_weapon;
    if ((int)a->weapon >= 0 && (int)a->weapon < MD_WEAPON_COUNT) {
        weapon_id = a->weapon;
    }
    const char *weapon_name = md_hud_weapon_name(weapon_id);
    DrawText(weapon_name, left_x, y + 34, 20, (Color){255, 175, 95, 245});

    if (fight->asymmetric_weapons) {
        MdWeaponId rival_weapon_id = fight->rival_weapon;
        if ((int)b->weapon >= 0 && (int)b->weapon < MD_WEAPON_COUNT) {
            rival_weapon_id = b->weapon;
        }
        const char *rival_weapon_name = md_hud_weapon_name(rival_weapon_id);
        int rww = MeasureText(rival_weapon_name, 20);
        DrawText(rival_weapon_name, right_x + bar_w - rww, y + 34, 20,
                 (Color){110, 220, 235, 245});
    }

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
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));

        /* Dim the arena under a heavy curtain. */
        DrawRectangle(0, 0, sw, sh, (Color){4, 5, 8, 160});
        DrawRectangle(0, sh / 2 - 120, sw, 260, (Color){10, 10, 14, 210});
        DrawRectangle(0, sh / 2 - 120, sw, 3, Fade(ember_on, 0.55f * pulse));
        DrawRectangle(0, sh / 2 + 137, sw, 3, Fade(merc_on, 0.45f * pulse));

        const char *msg = "MATCH OVER";
        int mw = MeasureText(msg, 28);
        DrawText(msg, (sw - mw) / 2, sh / 2 - 100, 28, (Color){170, 160, 148, 230});

        const char *winner = "DRAW";
        const char *sub = "Neither held the rift";
        Color wc = (Color){190, 180, 170, 230};
        if (fight->match_winner == MD_FIGHTER_PLAYER) {
            winner = "EMBER WINS";
            sub = "The rift remembers your fire";
            wc = ember_on;
        } else if (fight->match_winner == MD_FIGHTER_RIVAL) {
            winner = "MERCURY WINS";
            sub = "The mirror claimed this bout";
            wc = merc_on;
        }
        int ww = MeasureText(winner, 56);
        DrawText(winner, (sw - ww) / 2 + 2, sh / 2 - 54, 56, Fade(BLACK, 0.50f));
        DrawText(winner, (sw - ww) / 2, sh / 2 - 56, 56, wc);
        int swt = MeasureText(sub, 20);
        DrawText(sub, (sw - swt) / 2, sh / 2 + 10, 20, (Color){200, 190, 175, 230});

        const char *hint_a = "R  ·  A  ·  Enter     rematch";
        const char *hint_b = "F  ·  X               rematch past self";
        const char *hint_c = "W  ·  Y  ·  Tab       change arm";
        const char *hint_d = "H  ·  Esc  ·  Back    rift hub";
        int ha = MeasureText(hint_a, 20);
        int hb = MeasureText(hint_b, 20);
        int hc = MeasureText(hint_c, 20);
        int hd = MeasureText(hint_d, 20);
        DrawText(hint_a, (sw - ha) / 2, sh / 2 + 40, 20, Fade((Color){255, 185, 90, 255}, 0.85f + 0.15f * pulse));
        DrawText(hint_b, (sw - hb) / 2, sh / 2 + 64, 20, Fade((Color){120, 210, 230, 255}, 0.80f + 0.20f * pulse));
        DrawText(hint_c, (sw - hc) / 2, sh / 2 + 88, 20, (Color){200, 210, 220, 220});
        DrawText(hint_d, (sw - hd) / 2, sh / 2 + 112, 20,
                 Fade((Color){255, 185, 90, 255}, 0.90f + 0.10f * pulse));
    } else if (fight->round_over) {
        /* Present owns cinematic banners when its phase is active. */
        MdPresentPhase pp = fight->present.phase;
        bool present_owns =
            (pp == MD_PRESENT_KO_SLOWMO || pp == MD_PRESENT_RINGOUT ||
             pp == MD_PRESENT_ROUND_BANNER || pp == MD_PRESENT_REFORM);
        if (!present_owns) {
            const char *msg = "ROUND OVER";
            Color banner = (Color){240, 230, 220, 245};
            if (fight->ko_fighter >= 0) {
                msg = "KO";
                banner = (Color){255, 200, 120, 250};
            } else if (fight->ring_out_fighter >= 0) {
                msg = "RING OUT";
                banner = (Color){120, 210, 235, 250};
            }
            int size = 64;
            int mw = MeasureText(msg, size);
            DrawRectangle((sw - mw) / 2 - 28, sh / 2 - 48, mw + 56, 72, (Color){8, 8, 12, 180});
            DrawText(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f));
            DrawText(msg, (sw - mw) / 2, sh / 2 - 30, size, banner);
        }
    }

    /* Compact corner legend during live combat only (not match-over). */
    if (!fight->match_over && game->scene != MD_SCENE_MATCH_OVER && !fight->round_over) {
        bool pad = (md_input_last_device() == MD_INPUT_DEVICE_GAMEPAD);
        char line1[96];
        char line2[96];
        if (pad) {
            snprintf(line1, sizeof(line1), "L move · R aim · %s dash",
                     md_input_bind_pad_label(MD_BIND_DASH));
            snprintf(line2, sizeof(line2), "%s · %s · %s · %s",
                     md_input_bind_pad_label(MD_BIND_LIGHT),
                     md_input_bind_pad_label(MD_BIND_HEAVY),
                     md_input_bind_pad_label(MD_BIND_BLOCK),
                     md_input_bind_pad_label(MD_BIND_FINISHER));
        } else {
            snprintf(line1, sizeof(line1), "WASD · %s dash",
                     md_input_bind_key_label(MD_BIND_DASH));
            snprintf(line2, sizeof(line2), "%s · %s · %s · %s",
                     md_input_bind_key_label(MD_BIND_LIGHT),
                     md_input_bind_key_label(MD_BIND_HEAVY),
                     md_input_bind_key_label(MD_BIND_BLOCK),
                     md_input_bind_key_label(MD_BIND_FINISHER));
        }

        int fs = 14;
        int w1 = MeasureText(line1, fs);
        int w2 = MeasureText(line2, fs);
        int box_w = (w1 > w2 ? w1 : w2) + 20;
        if (box_w < 140) {
            box_w = 140;
        }
        int box_h = 40;
        int bx = sw - box_w - 16;
        int by = sh - box_h - 14;
        DrawRectangle(bx, by, box_w, box_h, (Color){8, 8, 10, 170});
        DrawRectangleLinesEx((Rectangle){(float)bx, (float)by, (float)box_w, (float)box_h}, 1.0f,
                             (Color){55, 48, 42, 160});
        DrawText(line1, bx + 10, by + 6, fs, (Color){200, 190, 175, 200});
        DrawText(line2, bx + 10, by + 22, fs, (Color){255, 175, 95, 210});
    }
}

/* M5 cinematic text overlays — phase-gated, no present.c link required. */
static void md_render_present_overlays(const MdFightState *fight)
{
    if (fight == NULL) {
        return;
    }

    MdPresentPhase phase = fight->present.phase;
    float timer = fight->present.timer;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    if (phase == MD_PRESENT_STAREDOWN) {
        /* Timer counts down from ~1.4s; last beat flashes FIGHT. */
        bool fight_flash = (timer <= 0.45f);
        if (fight_flash) {
            float a = 1.0f;
            if (timer < 0.18f) {
                a = timer / 0.18f;
            } else if (timer > 0.32f) {
                a = (0.45f - timer) / 0.13f;
            }
            if (a < 0.0f) {
                a = 0.0f;
            }
            if (a > 1.0f) {
                a = 1.0f;
            }
            const char *msg = "FIGHT";
            int size = 72;
            int mw = MeasureText(msg, size);
            DrawRectangle(0, sh / 2 - 56, sw, 100, Fade((Color){12, 8, 6, 255}, 0.35f * a));
            DrawText(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f * a));
            DrawText(msg, (sw - mw) / 2, sh / 2 - 30, size,
                     Fade((Color){255, 170, 70, 255}, 0.75f + 0.25f * a));
        } else {
            bool frozen = fight->frozen_rival || md_rival_is_frozen();
            const char *msg = frozen ? "THE PAST SELF FORMS" : "…";
            int size = frozen ? 32 : 56;
            int mw = MeasureText(msg, size);
            float breath = 0.45f + 0.55f * (0.5f + 0.5f * sinf((float)GetTime() * 1.6f));
            Color msg_c = frozen ? (Color){140, 220, 235, 255} : (Color){210, 200, 190, 255};
            DrawText(msg, (sw - mw) / 2, sh / 2 - 36, size, Fade(msg_c, breath));
            const char *skip = "any attack  ·  skip";
            int sk = MeasureText(skip, 16);
            DrawText(skip, (sw - sk) / 2, sh / 2 + 28, 16, Fade((Color){150, 140, 130, 255}, 0.75f));
        }
        return;
    }

    if (phase == MD_PRESENT_FIGHTING && timer > 0.0f && timer <= 0.55f) {
        /* Optional FIGHT hold if present.c keeps a short post-stare timer. */
        float a = timer / 0.55f;
        if (a > 1.0f) {
            a = 1.0f;
        }
        const char *msg = "FIGHT";
        int size = 68;
        int mw = MeasureText(msg, size);
        DrawText(msg, (sw - mw) / 2, sh / 2 - 28, size, Fade((Color){255, 175, 80, 255}, a));
        return;
    }

    if (phase == MD_PRESENT_REFORM) {
        float pulse = 0.60f + 0.40f * (0.5f + 0.5f * sinf((float)GetTime() * 3.0f));
        bool frozen = fight->frozen_rival || md_rival_is_frozen();
        const char *msg = frozen ? "THE PAST SELF FORMS" : "THE MIRROR REFORMS";
        int size = 36;
        int mw = MeasureText(msg, size);
        DrawRectangle(0, sh / 2 - 48, sw, 88, (Color){6, 10, 14, 170});
        DrawRectangle(0, sh / 2 - 48, sw, 2, Fade((Color){80, 200, 220, 255}, 0.55f * pulse));
        DrawRectangle(0, sh / 2 + 38, sw, 2, Fade((Color){80, 200, 220, 255}, 0.35f * pulse));
        DrawText(msg, (sw - mw) / 2 + 1, sh / 2 - 14, size, Fade(BLACK, 0.50f));
        DrawText(msg, (sw - mw) / 2, sh / 2 - 16, size,
                 Fade((Color){140, 220, 235, 255}, 0.80f + 0.20f * pulse));
        return;
    }

    if (phase == MD_PRESENT_KO_SLOWMO || phase == MD_PRESENT_RINGOUT ||
        phase == MD_PRESENT_ROUND_BANNER) {
        const char *msg = "ROUND OVER";
        Color c = (Color){240, 230, 220, 245};
        if (fight->ko_fighter >= 0 || phase == MD_PRESENT_KO_SLOWMO) {
            msg = "KO";
            c = (Color){255, 200, 120, 250};
        } else if (fight->ring_out_fighter >= 0 || phase == MD_PRESENT_RINGOUT) {
            msg = "RING OUT";
            c = (Color){120, 210, 235, 250};
        }
        int size = (phase == MD_PRESENT_ROUND_BANNER) ? 68 : 56;
        int mw = MeasureText(msg, size);
        float a = (phase == MD_PRESENT_KO_SLOWMO) ? 0.75f : 1.0f;
        DrawText(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f * a));
        DrawText(msg, (sw - mw) / 2, sh / 2 - 30, size, Fade(c, a));
    }
}

void md_render_frame(const MdGame *game)
{
    if (game == NULL) {
        return;
    }

    const bool hub = (game->scene == MD_SCENE_BOOT || game->scene == MD_SCENE_MENU);

    /* Camera shake mutates presentation state; base pose is restored each frame in vfx. */
    md_vfx_apply_camera((MdGame *)game);

    /* Hub-only: slow camera drift so the rift feels alive behind the brand. */
    if (hub) {
        float ht = (float)GetTime();
        float dx = sinf(ht * 0.14f) * 1.35f;
        float dz = cosf(ht * 0.11f) * 0.95f;
        float dy = sinf(ht * 0.09f) * 0.45f;
        MdGame *mut = (MdGame *)game;
        mut->camera.position.x += dx;
        mut->camera.position.y += dy;
        mut->camera.position.z += dz;
        mut->camera.target.x += dx * 0.25f;
        mut->camera.target.z += dz * 0.20f;
    }

    BeginDrawing();
    ClearBackground(kClear);

    BeginMode3D(game->camera);
    md_render_arena(&game->fight);

    /* Hub showcase: idle twins facing across the rift with gentle breath. */
    MdFighter hub_twins[MD_MAX_FIGHTERS];
    const MdFighter *draw_src = game->fight.fighters;
    if (hub) {
        float ht = (float)GetTime();
        float breath_l = sinf(ht * 1.55f) * 0.07f;
        float breath_r = sinf(ht * 1.55f + 0.9f) * 0.07f;
        hub_twins[MD_FIGHTER_PLAYER] = game->fight.fighters[MD_FIGHTER_PLAYER];
        hub_twins[MD_FIGHTER_RIVAL] = game->fight.fighters[MD_FIGHTER_RIVAL];
        hub_twins[MD_FIGHTER_PLAYER].position = (Vector3){-4.6f, breath_l, 0.35f};
        hub_twins[MD_FIGHTER_RIVAL].position = (Vector3){4.6f, breath_r, -0.35f};
        hub_twins[MD_FIGHTER_PLAYER].facing_yaw = 0.12f;
        hub_twins[MD_FIGHTER_RIVAL].facing_yaw = PI - 0.12f;
        hub_twins[MD_FIGHTER_PLAYER].velocity = (Vector3){0.0f, 0.0f, 0.0f};
        hub_twins[MD_FIGHTER_RIVAL].velocity = (Vector3){0.0f, 0.0f, 0.0f};
        hub_twins[MD_FIGHTER_PLAYER].hit_stun = 0.0f;
        hub_twins[MD_FIGHTER_RIVAL].hit_stun = 0.0f;
        hub_twins[MD_FIGHTER_PLAYER].blocking = false;
        hub_twins[MD_FIGHTER_RIVAL].blocking = false;
        hub_twins[MD_FIGHTER_PLAYER].dash_timer = 0.0f;
        hub_twins[MD_FIGHTER_RIVAL].dash_timer = 0.0f;
        hub_twins[MD_FIGHTER_PLAYER].attack.phase = MD_PHASE_NONE;
        hub_twins[MD_FIGHTER_RIVAL].attack.phase = MD_PHASE_NONE;
        hub_twins[MD_FIGHTER_PLAYER].ember_team = true;
        hub_twins[MD_FIGHTER_RIVAL].ember_team = false;
        draw_src = hub_twins;

        /* Slightly hotter rim while idling on the hub. */
        float glow = 0.55f + 0.45f * (0.5f + 0.5f * sinf(ht * 1.4f));
        DrawCircle3D((Vector3){-4.6f, 0.05f, 0.35f}, 1.35f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade((Color){255, 130, 55, 255}, 0.12f + 0.10f * glow));
        DrawCircle3D((Vector3){4.6f, 0.05f, -0.35f}, 1.35f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                     Fade((Color){80, 210, 230, 255}, 0.12f + 0.10f * glow));
    }

    float reform_pulse = 0.0f;
    if (!hub && game->fight.present.phase == MD_PRESENT_REFORM) {
        float life = game->fight.present.timer;
        float dur = 1.0f;
        float t01 = (dur > 0.05f) ? (1.0f - life / dur) : 1.0f;
        if (t01 < 0.0f) {
            t01 = 0.0f;
        }
        if (t01 > 1.0f) {
            t01 = 1.0f;
        }
        reform_pulse = 0.35f + 0.65f * (0.5f + 0.5f * sinf((float)GetTime() * 9.0f));
        reform_pulse *= (0.55f + 0.45f * t01);
    }
    for (int i = 0; i < MD_MAX_FIGHTERS; i++) {
        int stage = 0;
        float pulse = 0.0f;
        if (draw_src[i].ember_team) {
            stage = game->fight.player_legend;
        } else {
            stage = game->fight.rival_awakening;
            pulse = reform_pulse;
        }
        md_render_fighter_ex(&draw_src[i], stage, pulse);
    }
    if (!hub) {
        md_vfx_draw(&game->fight);
    }
    EndMode3D();

    if (hub) {
        md_arena_draw_overlay();
        md_menu_draw(game);
    } else if (game->scene == MD_SCENE_WEAPON_SELECT) {
        md_weapon_select_draw(game);
    } else if (game->scene == MD_SCENE_CONTROLS) {
        md_controls_draw(game);
    } else if (game->scene == MD_SCENE_PAUSE) {
        md_arena_draw_overlay();
        md_render_hud(game);
        md_pause_draw(game);
    } else {
        md_arena_draw_overlay();
        md_render_hud(game);
        md_render_present_overlays(&game->fight);
    }
    EndDrawing();
}
