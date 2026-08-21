#include "render/render.h"
#include "render/ui.h"
#include "render/arena.h"
#include "render/controls.h"
#include "render/post.h"
#include "render/credits.h"
#include "render/menu.h"
#include "render/pause.h"
#include "render/settings_ui.h"
#include "render/stats.h"
#include "render/trials_ui.h"
#include "render/riftrun_ui.h"
#include "render/vfx.h"
#include "render/weapon_select.h"
#include "render/arena_select.h"
#include "arena/arena_def.h"
#include "audio/audio.h"
#include "core/mastery.h"
#include "core/profile.h"
#include "facet/facet.h"
#include "fight/input.h"
#include "rival/rival.h"
#include "riftrun/riftrun.h"
#include "trial/trial.h"

#include "raylib.h"

#include <ctype.h>
#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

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

/* Diegetic facet label — "The Rush" → "THE RUSH". */
static void md_render_facet_title_upper(MdFacetArchetype arch, char *out, int out_n)
{
    const char *src = md_facet_archetype_title(arch);
    if (out == NULL || out_n <= 0) {
        return;
    }
    int i = 0;
    for (; src[i] != '\0' && i < out_n - 1; ++i) {
        unsigned char c = (unsigned char)src[i];
        out[i] = (char)toupper(c);
    }
    out[i] = '\0';
}

/* Tiny mercury diamond — Hub / Match Over memory glyph. */
static void md_render_draw_mercury_glyph_2d(int cx, int cy, float scale, float alpha)
{
    if (alpha <= 0.02f || scale <= 0.01f) {
        return;
    }
    float s = scale;
    Vector2 top = {(float)cx, (float)cy - 7.0f * s};
    Vector2 right = {(float)cx + 5.0f * s, (float)cy};
    Vector2 bot = {(float)cx, (float)cy + 7.0f * s};
    Vector2 left = {(float)cx - 5.0f * s, (float)cy};
    Color merc = Fade((Color){110, 210, 230, 255}, alpha);
    Color soft = Fade((Color){70, 150, 170, 255}, alpha * 0.55f);
    DrawLineEx(top, right, 1.5f * s, merc);
    DrawLineEx(right, bot, 1.5f * s, merc);
    DrawLineEx(bot, left, 1.5f * s, merc);
    DrawLineEx(left, top, 1.5f * s, merc);
    DrawLineEx(top, bot, 1.0f * s, soft);
    DrawLineEx(left, right, 1.0f * s, soft);
}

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

    /* Post-FX targets track the window; failure degrades to direct mode. */
    md_post_init(GetScreenWidth(), GetScreenHeight());
    md_post_set_grade(game->settings.grade_grain, game->settings.grade_ca,
                      game->settings.grade_vignette);

    /* Pre-bake common text sizes so first renders never hitch on atlas baking. */
    md_ui_warmup();
}
void md_render_shutdown(void)
{
    md_ui_shutdown();
    md_post_shutdown();
}

void md_render_arena(const MdFightState *fight)
{
    md_arena_draw(fight);
}

void md_render_fighter(const MdFighter *f, int awakening_stage)
{
    md_render_fighter_ex(f, awakening_stage, 0.0f, false);
}

void md_render_fighter_ex(const MdFighter *f, int awakening_stage, float plating_pulse,
                          bool reduce_flash)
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
        if (reduce_flash) {
            flicker *= 0.35f;
        }
        Color hurt = (Color){180, 40, 35, 255};
        body = (Color){(unsigned char)((float)body.r * (1.0f - flicker) + (float)hurt.r * flicker),
                       (unsigned char)((float)body.g * (1.0f - flicker) + (float)hurt.g * flicker),
                       (unsigned char)((float)body.b * (1.0f - flicker) + (float)hurt.b * flicker),
                       255};
        rim = reduce_flash ? (Color){220, 110, 95, 255} : (Color){255, 90, 80, 255};
    }

    /* ACTIVE attack: brighter rim. */
    if (f->attack.phase == MD_PHASE_ACTIVE) {
        rim = (Color){(unsigned char)((rim.r + 255) / 2), (unsigned char)((rim.g + 255) / 2),
                      (unsigned char)((rim.b + 220) / 2), 255};
        accent = reduce_flash ? (Color){240, 230, 210, 255} : WHITE;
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
    const int r = 6;
    const int gap = 20;
    for (int i = 0; i < total; i++) {
        int px = x + i * gap;
        bool lit = (i < filled);
        Color c = lit ? on : off;
        DrawCircle(px, y, (float)(r + 2), Fade(on, lit ? 0.28f : 0.10f));
        DrawCircle(px, y, (float)r, c);
        DrawCircleLines(px, y, (float)(r + 1), Fade(on, lit ? 0.70f : 0.40f));
        if (lit) {
            DrawCircle(px - 1, y - 1, 2.0f, Fade(WHITE, 0.35f));
        }
    }
}

static void md_render_hud(const MdGame *game)
{
    const MdFightState *fight = &game->fight;
    int sw = GetScreenWidth();
    int sh = GetScreenHeight();

    md_ui_text("MIRROR DUEL", 24, 16, 22, (Color){230, 222, 210, 245});

    /* Round pips — first to fight->rounds_to_win. */
    int rounds = fight->rounds_to_win > 0 ? fight->rounds_to_win : MD_ROUNDS_TO_WIN_DEFAULT;
    char first_to[32];
    snprintf(first_to, sizeof(first_to), "FIRST TO %d", rounds);
    md_ui_text(first_to, 24, 44, 15, (Color){185, 172, 158, 230});

    /* Pit name — readable corner label during the bout. */
    {
        const char *pit = md_arena_name(md_arena_clamp_id(fight->arena_id));
        int pw = md_ui_measure(pit, 16);
        md_ui_text(pit, sw - 24 - pw, 44, 16, (Color){175, 165, 150, 220});
        /* Trial name — quieter second line; no loud badge. */
        if (fight->trial_active && fight->trial_id >= 0 && fight->trial_id < MD_TRIAL_COUNT) {
            const char *tn = md_trial_name((MdTrialId)fight->trial_id);
            int tnw = md_ui_measure(tn, 13);
            md_ui_text(tn, sw - 24 - tnw, 64, 13, (Color){160, 140, 115, 175});
        } else if (fight->rift_run_active || fight->ghost_rematch || game->riftrun.active) {
            char node[48];
            if (fight->ghost_rematch) {
                snprintf(node, sizeof(node), "RUN GHOST");
            } else {
                snprintf(node, sizeof(node), "RIFT RUN · NODE %d/%d", game->riftrun.node,
                         MD_RIFTRUN_NODES);
            }
            int nw = md_ui_measure(node, 13);
            md_ui_text(node, sw - 24 - nw, 64, 13, (Color){255, 150, 80, 200});
            /* Mutation stack under pit label (not over control legend). */
            if (game->riftrun.stack_count > 0) {
                int x = sw - 24;
                int y = 82;
                for (int i = game->riftrun.stack_count - 1; i >= 0 && i >= game->riftrun.stack_count - 6;
                     --i) {
                    const char *nm = md_riftrun_mut_name(game->riftrun.stack[i]);
                    int w = md_ui_measure(nm, 11) + 10;
                    x -= w;
                    DrawRectangle(x, y, w, 16, (Color){18, 14, 12, 210});
                    md_ui_text(nm, x + 5, y + 2, 11, (Color){200, 170, 140, 220});
                    x -= 4;
                }
            }
            if (fight->rr_sudden_armed) {
                const char *sd = "EMBER CLOCK";
                md_ui_text(sd, (sw - md_ui_measure(sd, 16)) / 2, 58, 16, Fade((Color){255, 120, 50, 255},
                     0.7f + 0.3f * (0.5f + 0.5f * sinf((float)GetTime() * 5.0f))));
            }
        }
    }

    Color ember_on = (Color){255, 140, 55, 245};
    Color ember_off = (Color){42, 30, 24, 200};
    Color merc_on = (Color){70, 220, 240, 245};
    Color merc_off = (Color){24, 34, 40, 200};

    md_render_draw_pips(24, 74, fight->player_wins, rounds, ember_on, ember_off);
    md_render_draw_pips(sw - 24 - (rounds - 1) * 20, 74, fight->rival_wins, rounds, merc_on,
                        merc_off);

    /* Center round timer when enabled in Settings. */
    if (fight->round_time_limit > 0.01f) {
        int secs = (int)ceilf(fight->round_time_left);
        if (secs < 0) {
            secs = 0;
        }
        char tbuf[16];
        snprintf(tbuf, sizeof(tbuf), "%d", secs);
        int tsize = (secs <= 5) ? 36 : 28;
        int twt = md_ui_measure(tbuf, tsize);
        Color tc = (secs <= 5) ? (Color){255, 160, 70, 250} : (Color){210, 200, 185, 230};
        float pulse = (secs <= 5) ? (0.70f + 0.30f * (0.5f + 0.5f * sinf((float)GetTime() * 6.0f)))
                                  : 1.0f;
        md_ui_text(tbuf, (sw - twt) / 2, 22, tsize, Fade(tc, pulse));
    }

    /* Practice badge — obvious stakes-off chip (+ optional drill name). */
    if (fight->practice_mode) {
        float fp = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));
        const char *drill_name = NULL;
        switch (fight->practice_drill) {
        case MD_DRILL_TEACH_BLOCK:
            drill_name = "TEACH BLOCK";
            break;
        case MD_DRILL_TEACH_DASH:
            drill_name = "TEACH DASH";
            break;
        case MD_DRILL_BREAK_RUSH:
            drill_name = "BREAK RUSH";
            break;
        default:
            break;
        }
        char badge[48];
        if (drill_name != NULL) {
            snprintf(badge, sizeof(badge), "PRACTICE · %s", drill_name);
        } else {
            snprintf(badge, sizeof(badge), "PRACTICE");
        }
        int bw = md_ui_measure(badge, 18);
        int chip_w = bw + 28;
        int chip_x = (sw - chip_w) / 2;
        int chip_y = (fight->round_time_limit > 0.01f) ? 58 : 48;
        DrawRectangle(chip_x, chip_y, chip_w, 26, (Color){18, 14, 10, 220});
        DrawRectangleLinesEx((Rectangle){(float)chip_x, (float)chip_y, (float)chip_w, 26.0f}, 1.5f,
                             Fade((Color){255, 160, 70, 255}, 0.45f + 0.40f * fp));
        md_ui_text(badge, chip_x + 14, chip_y + 4, 18, Fade((Color){255, 185, 95, 255}, 0.85f + 0.15f * fp));
        int tip_y = chip_y + 28;
        if (fight->practice_infinite_hp) {
            const char *inf = "INFINITE HP · I";
            int iw = md_ui_measure(inf, 12);
            md_ui_text(inf, (sw - iw) / 2, tip_y, 12, Fade((Color){180, 170, 155, 255}, 0.85f));
            tip_y += 14;
        }
        {
            const char *hint = "O / VIEW · CYCLE DRILL";
            int hw = md_ui_measure(hint, 12);
            md_ui_text(hint, (sw - hw) / 2, tip_y, 12, Fade((Color){160, 150, 135, 255}, 0.75f));
        }
    }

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

    const int bar_w = 220;
    const int bar_h = 11;
    int left_x = 24;
    int right_x = sw - 24 - bar_w;
    int y = 96;

    if (fight->rr_shared_hp) {
        /* Twin Vein — one shared pool, centered. */
        float shared_pct = (fight->rr_shared_hp_max > 0.0f)
                               ? (fight->rr_shared_hp_val / fight->rr_shared_hp_max)
                               : a_pct;
        if (shared_pct < 0.0f) {
            shared_pct = 0.0f;
        }
        if (shared_pct > 1.0f) {
            shared_pct = 1.0f;
        }
        const int twin_w = 320;
        int twin_x = (sw - twin_w) / 2;
        DrawRectangle(twin_x - 1, y - 1, twin_w + 2, bar_h + 2, (Color){22, 20, 24, 220});
        DrawRectangle(twin_x, y, twin_w, bar_h, (Color){30, 28, 32, 230});
        DrawRectangle(twin_x, y, (int)(twin_w * shared_pct), bar_h, (Color){255, 140, 90, 245});
        if (shared_pct > 0.02f) {
            DrawRectangle(twin_x, y, (int)(twin_w * shared_pct), 3,
                          Fade((Color){255, 210, 150, 255}, 0.50f));
        }
        DrawRectangleLines(twin_x, y, twin_w, bar_h, (Color){90, 70, 50, 200});
        const char *twin = "TWIN VEIN";
        md_ui_text(twin, (sw - md_ui_measure(twin, 14)) / 2, y + 14, 14, (Color){255, 170, 110, 230});
    } else {
        /* Ember HP — warm fill against cool-dark track. */
        DrawRectangle(left_x - 1, y - 1, bar_w + 2, bar_h + 2, (Color){28, 22, 18, 220});
        DrawRectangle(left_x, y, bar_w, bar_h, (Color){36, 28, 24, 230});
        DrawRectangle(left_x, y, (int)(bar_w * a_pct), bar_h, (Color){255, 115, 42, 245});
        if (a_pct > 0.02f) {
            DrawRectangle(left_x, y, (int)(bar_w * a_pct), 3, Fade((Color){255, 200, 120, 255}, 0.55f));
        }
        DrawRectangleLines(left_x, y, bar_w, bar_h, (Color){90, 55, 35, 200});
        /* Ember Legend title — diegetic stage name, not a meter. */
        const char *legend_label = md_legend_name((MdLegendStage)fight->player_legend);
        md_ui_text(legend_label, left_x, y + 14, 16, (Color){255, 155, 75, 235});

        /* Mercury HP — cool fill against warm-dark track; drains from the right. */
        DrawRectangle(right_x - 1, y - 1, bar_w + 2, bar_h + 2, (Color){16, 24, 28, 220});
        DrawRectangle(right_x, y, bar_w, bar_h, (Color){22, 32, 38, 230});
        DrawRectangle(right_x + (int)(bar_w * (1.0f - b_pct)), y, (int)(bar_w * b_pct), bar_h,
                      (Color){55, 210, 235, 245});
        if (b_pct > 0.02f) {
            int bx = right_x + (int)(bar_w * (1.0f - b_pct));
            DrawRectangle(bx, y, (int)(bar_w * b_pct), 3, Fade((Color){180, 240, 255, 255}, 0.45f));
        }
        DrawRectangleLines(right_x, y, bar_w, bar_h, (Color){40, 80, 95, 200});
    }
    /* Facet duel reads as labeled memory (e.g. THE RUSH) — not awakening chrome. */
    char facet_title[40];
    facet_title[0] = '\0';
    if (fight->facet_duel && fight->facet_arch > (int)MD_FACET_NONE &&
        fight->facet_arch < (int)MD_FACET_ARCHETYPE_COUNT) {
        md_render_facet_title_upper((MdFacetArchetype)fight->facet_arch, facet_title,
                                    (int)sizeof(facet_title));
    }
    const char *rival_label =
        (facet_title[0] != '\0') ? facet_title : md_awakening_title(fight->rival_awakening);
    if (!fight->rr_shared_hp) {
        int tw = md_ui_measure(rival_label, 16);
        md_ui_text(rival_label, right_x + bar_w - tw, y + 14, 16, (facet_title[0] != '\0') ? (Color){150, 225, 240, 240} : (Color){110, 225, 240, 235});
    }

    /* Memory / Past Self chip near rival — diegetic, no ML jargon on facets. */
    bool frozen_hud = fight->frozen_rival || md_rival_is_frozen();
    if (facet_title[0] != '\0') {
        float fp = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.4f));
        const char *badge = facet_title;
        const char *sub = "A SHAPE THE RIFT KEPT";
        int bw = md_ui_measure(badge, 18);
        int sw_sub = md_ui_measure(sub, 14);
        int chip_w = (bw > sw_sub ? bw : sw_sub) + 28;
        int chip_x = right_x + bar_w - chip_w;
        int chip_y = y + 34;
        DrawRectangle(chip_x, chip_y, chip_w, 40, (Color){10, 16, 22, 230});
        DrawRectangleLinesEx((Rectangle){(float)chip_x, (float)chip_y, (float)chip_w, 40.0f}, 1.5f,
                             Fade((Color){90, 210, 230, 255}, 0.45f + 0.40f * fp));
        DrawRectangle(chip_x, chip_y, 4, 40, Fade((Color){100, 220, 240, 255}, 0.70f + 0.30f * fp));
        md_ui_text(badge, chip_x + 14, chip_y + 4, 18, Fade((Color){150, 230, 245, 255}, 0.85f + 0.15f * fp));
        md_ui_text(sub, chip_x + 14, chip_y + 22, 14, Fade((Color){140, 175, 190, 255}, 0.90f));
        md_render_draw_mercury_glyph_2d(chip_x - 14, chip_y + 20, 0.85f, 0.35f + 0.25f * fp);
        if (fight->fusion_active && fight->fusion_len > 0) {
            char fus[40];
            snprintf(fus, sizeof(fus), "FUSION  %d / %d", fight->fusion_index + 1,
                     fight->fusion_len);
            int fw = md_ui_measure(fus, 14);
            md_ui_text(fus, chip_x + chip_w - fw, chip_y + 44, 14, Fade((Color){180, 200, 210, 255}, 0.85f));
        }
    } else if (frozen_hud) {
        float fp = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.4f));
        const char *badge = "PAST SELF";
        const char *sub = "FROZEN MIRROR · learning off";
        int bw = md_ui_measure(badge, 18);
        int sw_sub = md_ui_measure(sub, 14);
        int chip_w = (bw > sw_sub ? bw : sw_sub) + 28;
        int chip_x = right_x + bar_w - chip_w;
        int chip_y = y + 34;
        DrawRectangle(chip_x, chip_y, chip_w, 40, (Color){12, 22, 28, 230});
        DrawRectangleLinesEx((Rectangle){(float)chip_x, (float)chip_y, (float)chip_w, 40.0f}, 1.5f,
                             Fade((Color){90, 210, 230, 255}, 0.45f + 0.40f * fp));
        DrawRectangle(chip_x, chip_y, 4, 40, Fade((Color){100, 220, 240, 255}, 0.70f + 0.30f * fp));
        md_ui_text(badge, chip_x + 14, chip_y + 4, 18, Fade((Color){140, 230, 245, 255}, 0.85f + 0.15f * fp));
        md_ui_text(sub, chip_x + 14, chip_y + 22, 14, Fade((Color){150, 190, 205, 255}, 0.90f));
    }

    /* Current weapon + mastery whisper + finisher meter. Asymmetric: both kits named. */
    MdWeaponId weapon_id = fight->selected_weapon;
    if ((int)a->weapon >= 0 && (int)a->weapon < MD_WEAPON_COUNT) {
        weapon_id = a->weapon;
    }
    const char *weapon_name = md_hud_weapon_name(weapon_id);
    int weapon_x = left_x;
    if (md_mastery_has_apex_nick(&game->profile, weapon_id)) {
        float np = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));
        md_render_draw_mercury_glyph_2d(left_x + 8, y + 44, 0.85f, 0.40f + 0.25f * np);
        weapon_x = left_x + 22;
    }
    md_ui_text(weapon_name, weapon_x, y + 34, 20, (Color){255, 175, 95, 245});
    {
        const char *mastery = md_mastery_title(weapon_id, &game->profile);
        md_ui_text(mastery, left_x, y + 56, 14, (Color){200, 160, 110, 210});
    }

    if (fight->asymmetric_weapons) {
        MdWeaponId rival_weapon_id = fight->rival_weapon;
        if ((int)b->weapon >= 0 && (int)b->weapon < MD_WEAPON_COUNT) {
            rival_weapon_id = b->weapon;
        }
        const char *rival_weapon_name = md_hud_weapon_name(rival_weapon_id);
        int rww = md_ui_measure(rival_weapon_name, 20);
        md_ui_text(rival_weapon_name, right_x + bar_w - rww, y + 34, 20, (Color){110, 220, 235, 245});
    }

    float meter = a->finisher_meter;
    if (meter < 0.0f) {
        meter = 0.0f;
    }
    if (meter > MD_FINISHER_METER_MAX) {
        meter = MD_FINISHER_METER_MAX;
    }
    float meter_pct = meter / MD_FINISHER_METER_MAX;
    const int meter_w = 220;
    const int meter_h = 12;
    int meter_y = y + 76;
    md_ui_text("FINISHER", left_x, meter_y, 15, (Color){200, 190, 175, 220});
    DrawRectangle(left_x - 1, meter_y + 19, meter_w + 2, meter_h + 2, (Color){28, 22, 18, 220});
    DrawRectangle(left_x, meter_y + 20, meter_w, meter_h, (Color){32, 28, 26, 230});
    Color meter_fill = (meter_pct >= 1.0f) ? (Color){255, 200, 90, 245} : (Color){255, 125, 50, 235};
    if (meter_pct >= 1.0f) {
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 7.0f));
        meter_fill = (Color){255, (unsigned char)(185.0f + 55.0f * pulse),
                             (unsigned char)(75.0f + 55.0f * pulse), 255};
        DrawRectangle(left_x - 5, meter_y + 15, meter_w + 10, meter_h + 10,
                      Fade((Color){255, 190, 80, 255}, 0.22f * pulse));
        DrawRectangleLinesEx(
            (Rectangle){(float)(left_x - 3), (float)(meter_y + 17), (float)(meter_w + 6),
                        (float)(meter_h + 6)},
            1.5f, Fade((Color){255, 210, 120, 255}, 0.55f + 0.40f * pulse));
        const char *ready = "READY";
        int rsz = 18;
        int rw = md_ui_measure(ready, rsz);
        int rx = left_x + meter_w - rw;
        DrawRectangle(rx - 8, meter_y - 2, rw + 16, rsz + 4,
                      Fade((Color){40, 24, 12, 255}, 0.70f + 0.20f * pulse));
        md_ui_text(ready, rx, meter_y, rsz, Fade((Color){255, 220, 130, 255}, 0.75f + 0.25f * pulse));
    }
    DrawRectangle(left_x, meter_y + 20, (int)(meter_w * meter_pct), meter_h, meter_fill);
    if (meter_pct > 0.02f) {
        DrawRectangle(left_x, meter_y + 20, (int)(meter_w * meter_pct), 3,
                      Fade((Color){255, 220, 160, 255}, meter_pct >= 1.0f ? 0.65f : 0.40f));
    }
    DrawRectangleLines(left_x, meter_y + 20, meter_w, meter_h,
                       (meter_pct >= 1.0f) ? (Color){255, 205, 115, 245}
                                           : (Color){95, 70, 48, 220});

    static bool s_victory_sting_played = false;
    if (!(fight->match_over || game->scene == MD_SCENE_MATCH_OVER)) {
        s_victory_sting_played = false;
    }
    if (fight->match_over || game->scene == MD_SCENE_MATCH_OVER) {
        float pulse = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 2.2f));
        const int cy = sh / 2;
        const bool practice = fight->practice_mode;
        const bool past_ok = !practice && md_rival_has_snapshot();
        const bool player_won = !practice && fight->match_winner == MD_FIGHTER_PLAYER;
        const bool rival_won = !practice && fight->match_winner == MD_FIGHTER_RIVAL;

        /* Victory sting once per results card appearance. */
        if (!s_victory_sting_played) {
            s_victory_sting_played = true;
            if (player_won) {
                md_audio_play(MD_SFX_VICTORY);
            } else if (rival_won) {
                md_audio_play(MD_SFX_KO);
            }
        }

        /* Dim the arena under a heavy curtain — taller band for the results card. */
        DrawRectangle(0, 0, sw, sh, (Color){4, 5, 8, 168});
        DrawRectangle(0, cy - 188, sw, 400, (Color){10, 10, 14, 220});
        Color top_edge = player_won ? ember_on : (rival_won ? merc_on : ember_on);
        Color bot_edge = rival_won ? merc_on : (player_won ? ember_on : merc_on);
        DrawRectangle(0, cy - 188, sw, 4, Fade(top_edge, 0.60f * pulse));
        DrawRectangle(0, cy + 208, sw, 4, Fade(bot_edge, 0.50f * pulse));

        const char *eyebrow = practice ? "PRACTICE" : "MATCH OVER";
        Color eyebrow_c = (Color){165, 156, 145, 225};
        if (player_won) {
            eyebrow = "VICTORY";
            eyebrow_c = Fade((Color){255, 175, 90, 255}, 0.85f + 0.15f * pulse);
        } else if (rival_won) {
            eyebrow = "DEFEAT";
            eyebrow_c = Fade((Color){110, 200, 220, 255}, 0.85f + 0.15f * pulse);
        }
        int ew = md_ui_measure(eyebrow, 20);
        md_ui_text(eyebrow, (sw - ew) / 2, cy - 168, 20, eyebrow_c);

        const char *headline = "DRAW";
        const char *sub = "Neither held the rift";
        Color wc = (Color){200, 190, 178, 235};
        if (practice) {
            headline = "PRACTICE COMPLETE";
            sub = "No scars · the chronicle sleeps";
            wc = (Color){215, 205, 190, 245};
        } else if (player_won) {
            headline = "EMBER WINS";
            sub = "The rift remembers your fire";
            wc = (Color){255, 150, 60, 255};
        } else if (rival_won) {
            headline = "MERCURY WINS";
            sub = "The mirror claimed this bout";
            wc = (Color){70, 215, 235, 255};
        }
        int hsz = practice ? 44 : 56;
        int hw = md_ui_measure(headline, hsz);
        md_ui_text(headline, (sw - hw) / 2 + 2, cy - 132, hsz, Fade(BLACK, 0.55f));
        md_ui_text(headline, (sw - hw) / 2, cy - 134, hsz, wc);
        /* Soft glow wash behind the result. */
        if (!practice) {
            Color wash = player_won ? (Color){255, 120, 40, 255}
                                    : (rival_won ? (Color){40, 160, 190, 255}
                                                 : (Color){140, 130, 120, 255});
            DrawRectangle((sw - hw) / 2 - 24, cy - 140, hw + 48, hsz + 16,
                          Fade(wash, 0.08f + 0.04f * pulse));
        }
        /* Crystallize: tiny mercury glyph flash above the result card. */
        if (game->match_over.crystallize_glyph > 0.01f) {
            float life = game->match_over.crystallize_glyph;
            float fade = life / 2.6f;
            if (fade > 1.0f) {
                fade = 1.0f;
            }
            if (life < 0.55f) {
                fade *= life / 0.55f;
            }
            float breath = 0.55f + 0.45f * (0.5f + 0.5f * sinf((float)GetTime() * 5.5f));
            md_render_draw_mercury_glyph_2d(sw / 2, cy - 172, 1.15f + 0.15f * breath,
                                            fade * (0.55f + 0.40f * breath));
        }
        int swt = md_ui_measure(sub, 18);
        md_ui_text(sub, (sw - swt) / 2, cy - 70, 18, (Color){205, 195, 180, 235});

        /* Legend · Awakening — diegetic titles, not XP chrome. */
        const char *leg = md_legend_name((MdLegendStage)fight->player_legend);
        const char *awk = md_awakening_title(fight->rival_awakening);
        const char *dot = "  ·  ";
        int leg_w = md_ui_measure(leg, 20);
        int dot_w = md_ui_measure(dot, 20);
        int awk_w = md_ui_measure(awk, 20);
        int face_x = (sw - (leg_w + dot_w + awk_w)) / 2;
        md_ui_text(leg, face_x, cy - 40, 20, Fade(ember_on, 0.92f));
        md_ui_text(dot, face_x + leg_w, cy - 40, 20, (Color){140, 135, 128, 200});
        md_ui_text(awk, face_x + leg_w + dot_w, cy - 40, 20, Fade(merc_on, 0.92f));

        /* Arms named — ember left, mercury right, with a clear divider. */
        MdWeaponId pw = fight->selected_weapon;
        MdWeaponId rw = fight->rival_weapon;
        if ((int)a->weapon >= 0 && (int)a->weapon < MD_WEAPON_COUNT) {
            pw = a->weapon;
        }
        if ((int)b->weapon >= 0 && (int)b->weapon < MD_WEAPON_COUNT) {
            rw = b->weapon;
        }
        const char *pn = md_hud_weapon_name(pw);
        const char *rn = md_hud_weapon_name(rw);
        const char *vs = "  —  ";
        int asz = 20;
        int pn_w = md_ui_measure(pn, asz);
        int vs_w = md_ui_measure(vs, asz);
        int rn_w = md_ui_measure(rn, asz);
        int arms_w = pn_w + vs_w + rn_w;
        int arms_x = (sw - arms_w) / 2;
        int arms_y = cy - 8;
        DrawRectangle(arms_x - 16, arms_y - 4, arms_w + 32, asz + 10, (Color){14, 14, 18, 180});
        DrawRectangle(arms_x - 16, arms_y - 4, 3, asz + 10, Fade(ember_on, 0.75f));
        DrawRectangle(arms_x + arms_w + 13, arms_y - 4, 3, asz + 10, Fade(merc_on, 0.75f));
        md_ui_text(pn, arms_x, arms_y, asz, (Color){255, 170, 90, 250});
        md_ui_text(vs, arms_x + pn_w, arms_y, asz, (Color){130, 125, 118, 210});
        md_ui_text(rn, arms_x + pn_w + vs_w, arms_y, asz, (Color){100, 220, 235, 250});

        /* Round pips — ember left, mercury right, centered. */
        int pip_gap = 20;
        int pip_span = (rounds > 1) ? (rounds - 1) * pip_gap : 0;
        int mid_gap = 44;
        int total_span = pip_span * 2 + mid_gap;
        int pip_left = (sw - total_span) / 2;
        md_render_draw_pips(pip_left, cy + 32, fight->player_wins, rounds, ember_on, ember_off);
        md_render_draw_pips(pip_left + pip_span + mid_gap, cy + 32, fight->rival_wins, rounds,
                            merc_on, merc_off);
        md_ui_text("·", (sw - md_ui_measure("·", 18)) / 2, cy + 22, 18, (Color){120, 115, 108, 190});

        /* Results actions — mode-filtered list (only reachable choices). */
        static const char *act_names[MD_MATCH_OVER_COUNT] = {
            "Rematch", "Swap arms", "Past Self", "Change arm", "Rift Hub", "Next Facet",
            "Draft", "Give Up"
        };
        const bool fusion_next = fight->fusion_active &&
                                 (fight->fusion_index + 1) < fight->fusion_len;
        const bool rift_active = game->riftrun.active && !game->riftrun.ended;
        const bool rift_ended = game->riftrun.ended;
        const bool rift_draft = game->riftrun.awaiting_draft;
        const bool rift_mode = rift_active || rift_ended || fight->rift_run_active ||
                               fight->ghost_rematch;

        MdMatchOverAction opts[MD_MATCH_OVER_COUNT];
        int opt_n = 0;
        if (rift_mode) {
            if (rift_draft) {
                opts[opt_n++] = MD_MATCH_OVER_RIFT_DRAFT;
            }
            if (rift_active) {
                opts[opt_n++] = MD_MATCH_OVER_RIFT_GIVE_UP;
            }
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        } else if (fight->fusion_active) {
            if (fusion_next) {
                opts[opt_n++] = MD_MATCH_OVER_FUSION_NEXT;
            }
            opts[opt_n++] = MD_MATCH_OVER_REMATCH;
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        } else {
            opts[opt_n++] = MD_MATCH_OVER_REMATCH;
            opts[opt_n++] = MD_MATCH_OVER_SWAP_ARMS;
            if (past_ok) {
                opts[opt_n++] = MD_MATCH_OVER_PAST_SELF;
            }
            opts[opt_n++] = MD_MATCH_OVER_CHANGE_ARM;
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        }
        if (opt_n < 1) {
            opts[opt_n++] = MD_MATCH_OVER_HUB;
        }

        for (int oi = 0; oi < opt_n; ++oi) {
            int i = (int)opts[oi];
            bool sel = (i == game->match_over.cursor);
            bool is_primary = (i == MD_MATCH_OVER_REMATCH || i == MD_MATCH_OVER_RIFT_DRAFT ||
                               i == MD_MATCH_OVER_FUSION_NEXT);
            Color c;
            if (sel) {
                c = Fade((Color){255, 190, 95, 255}, 0.88f + 0.12f * pulse);
            } else if (is_primary) {
                c = (Color){220, 175, 120, 230};
            } else {
                c = (Color){165, 160, 152, 205};
            }
            int size = sel ? 24 : (is_primary ? 20 : 18);
            int aw = md_ui_measure(act_names[i], size);
            int ay = cy + 56 + oi * 28;
            if (sel) {
                DrawRectangle((sw - aw) / 2 - 18, ay + 2, 5, size - 2,
                              Fade(ember_on, 0.85f + 0.15f * pulse));
                DrawRectangle((sw - aw) / 2 - 10, ay - 2, aw + 20, size + 6,
                              Fade((Color){40, 24, 12, 255}, 0.35f));
            }
            md_ui_text(act_names[i], (sw - aw) / 2, ay, size, c);
        }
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
            int mw = md_ui_measure(msg, size);
            DrawRectangle((sw - mw) / 2 - 28, sh / 2 - 48, mw + 56, 72, (Color){8, 8, 12, 180});
            md_ui_text(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f));
            md_ui_text(msg, (sw - mw) / 2, sh / 2 - 30, size, banner);
        }
    } else {
        s_victory_sting_played = false;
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
            const char *ml = md_input_bind_mouse_label(MD_BIND_LIGHT);
            const char *mh = md_input_bind_mouse_label(MD_BIND_HEAVY);
            snprintf(line1, sizeof(line1), "WASD · mouse aim · %s dash",
                     md_input_bind_key_label(MD_BIND_DASH));
            if (ml[0] != '\0' && mh[0] != '\0') {
                snprintf(line2, sizeof(line2), "%s/%s · %s/%s · %s · %s",
                         md_input_bind_key_label(MD_BIND_LIGHT), ml,
                         md_input_bind_key_label(MD_BIND_HEAVY), mh,
                         md_input_bind_key_label(MD_BIND_BLOCK),
                         md_input_bind_key_label(MD_BIND_FINISHER));
            } else {
                snprintf(line2, sizeof(line2), "%s · %s · %s · %s",
                         md_input_bind_key_label(MD_BIND_LIGHT),
                         md_input_bind_key_label(MD_BIND_HEAVY),
                         md_input_bind_key_label(MD_BIND_BLOCK),
                         md_input_bind_key_label(MD_BIND_FINISHER));
            }
        }

        int fs = 14;
        int w1 = md_ui_measure(line1, fs);
        int w2 = md_ui_measure(line2, fs);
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
        md_ui_text(line1, bx + 10, by + 6, fs, (Color){200, 190, 175, 200});
        md_ui_text(line2, bx + 10, by + 22, fs, (Color){255, 175, 95, 210});

        /* Tutorial tip strip — bottom-center, above foot controls. */
        if (fight->tutorial_active && fight->present.phase == MD_PRESENT_FIGHTING) {
            static const char *tips[] = {
                "MOVE — WASD / left stick · aim with mouse / right stick",
                "DASH — burst to close or escape",
                "LIGHT — quick strike",
                "HEAVY — charged power (hold for bow)",
                "BLOCK — blunt incoming hits",
                "FINISHER — spend the meter when READY",
                "RIM — stay on the disk or you fall"
            };
            int tip_i = fight->tutorial_step;
            if (tip_i >= 0 && tip_i < (int)(sizeof(tips) / sizeof(tips[0]))) {
                const char *tip = tips[tip_i];
                int tfs = 18;
                int tw = md_ui_measure(tip, tfs);
                int tx = (sw - tw) / 2;
                int ty = sh - 64;
                DrawRectangle(tx - 16, ty - 6, tw + 32, 32, (Color){10, 8, 6, 190});
                md_ui_text(tip, tx, ty, tfs, (Color){255, 190, 100, 245});
            }
        } else if (fight->practice_mode) {
            const char *hint = "R reset round · I infinite HP";
            int hw = md_ui_measure(hint, 14);
            md_ui_text(hint, (sw - hw) / 2, sh - 58, 14, (Color){160, 150, 140, 180});
        }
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
            int mw = md_ui_measure(msg, size);
            DrawRectangle(0, sh / 2 - 56, sw, 100, Fade((Color){12, 8, 6, 255}, 0.35f * a));
            md_ui_text(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f * a));
            md_ui_text(msg, (sw - mw) / 2, sh / 2 - 30, size, Fade((Color){255, 170, 70, 255}, 0.75f + 0.25f * a));
        } else {
            bool frozen = fight->frozen_rival || md_rival_is_frozen();
            bool facet = fight->facet_duel && fight->facet_arch > (int)MD_FACET_NONE;
            bool tutorial = fight->tutorial_active;
            const char *msg = "…";
            if (facet) {
                msg = md_facet_archetype_title((MdFacetArchetype)fight->facet_arch);
            } else if (frozen) {
                msg = "THE PAST SELF FORMS";
            } else if (tutorial) {
                msg = "TUTORIAL";
            }
            int size = (frozen || tutorial || facet) ? 32 : 56;
            int mw = md_ui_measure(msg, size);
            float breath = 0.45f + 0.55f * (0.5f + 0.5f * sinf((float)GetTime() * 1.6f));
            Color msg_c = (frozen || facet) ? (Color){140, 220, 235, 255}
                                 : (tutorial ? (Color){255, 175, 90, 255}
                                             : (Color){210, 200, 190, 255});
            md_ui_text(msg, (sw - mw) / 2, sh / 2 - 36, size, Fade(msg_c, breath));

            /* Pit name once at stare-down — diegetic place, not chrome. */
            {
                const char *pit = md_arena_name(md_arena_clamp_id(fight->arena_id));
                int pw = md_ui_measure(pit, 20);
                md_ui_text(pit, (sw - pw) / 2, sh / 2 + 4, 20, Fade((Color){200, 185, 165, 255}, 0.55f + 0.35f * breath));
            }

            const char *skip = tutorial ? "confirm / Esc  ·  skip tutorial    or wait for tips"
                                        : "any attack  ·  skip";
            int sk = md_ui_measure(skip, 16);
            md_ui_text(skip, (sw - sk) / 2, sh / 2 + 36, 16, Fade((Color){150, 140, 130, 255}, 0.75f));
            if (tutorial) {
                const char *sub = "Wait through the stare to keep guided tips";
                int swt = md_ui_measure(sub, 14);
                md_ui_text(sub, (sw - swt) / 2, sh / 2 + 58, 14, Fade((Color){180, 165, 145, 255}, 0.80f));
            } else if (facet) {
                const char *sub = "Frozen facet · learning off";
                int swt = md_ui_measure(sub, 14);
                md_ui_text(sub, (sw - swt) / 2, sh / 2 + 58, 14, Fade((Color){140, 200, 215, 255}, 0.85f));
            }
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
        int mw = md_ui_measure(msg, size);
        md_ui_text(msg, (sw - mw) / 2, sh / 2 - 28, size, Fade((Color){255, 175, 80, 255}, a));
        return;
    }

    if (phase == MD_PRESENT_REFORM) {
        float pulse = 0.60f + 0.40f * (0.5f + 0.5f * sinf((float)GetTime() * 3.0f));
        bool frozen = fight->frozen_rival || md_rival_is_frozen();
        bool facet = fight->facet_duel && fight->facet_arch > (int)MD_FACET_NONE;
        const char *msg = "THE MIRROR REFORMS";
        if (facet) {
            msg = md_facet_archetype_title((MdFacetArchetype)fight->facet_arch);
        } else if (frozen) {
            msg = "THE PAST SELF FORMS";
        }
        int size = 36;
        int mw = md_ui_measure(msg, size);
        DrawRectangle(0, sh / 2 - 48, sw, 88, (Color){6, 10, 14, 170});
        DrawRectangle(0, sh / 2 - 48, sw, 2, Fade((Color){80, 200, 220, 255}, 0.55f * pulse));
        DrawRectangle(0, sh / 2 + 38, sw, 2, Fade((Color){80, 200, 220, 255}, 0.35f * pulse));
        md_ui_text(msg, (sw - mw) / 2 + 1, sh / 2 - 14, size, Fade(BLACK, 0.50f));
        md_ui_text(msg, (sw - mw) / 2, sh / 2 - 16, size, Fade((Color){140, 220, 235, 255}, 0.80f + 0.20f * pulse));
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
        } else if (fight->round_time_limit > 0.01f && fight->round_time_left <= 0.01f &&
                   fight->ko_fighter < 0 && fight->ring_out_fighter < 0) {
            msg = "TIME";
            c = (Color){255, 190, 100, 250};
        }
        int size = (phase == MD_PRESENT_ROUND_BANNER) ? 68 : 56;
        int mw = md_ui_measure(msg, size);
        float a = (phase == MD_PRESENT_KO_SLOWMO) ? 0.75f : 1.0f;
        md_ui_text(msg, (sw - mw) / 2 + 2, sh / 2 - 28, size, Fade(BLACK, 0.55f * a));
        md_ui_text(msg, (sw - mw) / 2, sh / 2 - 30, size, Fade(c, a));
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

    /* Photo freeze: orbit camera around the pit while the world holds still. */
    if (game->photo_freeze) {
        MdGame *mut = (MdGame *)game;
        float r = 17.0f * mut->photo_zoom;
        float cy = 26.0f * (0.55f + 0.45f * mut->photo_zoom);
        mut->camera.position.x = sinf(mut->photo_yaw) * r;
        mut->camera.position.z = cosf(mut->photo_yaw) * r;
        mut->camera.position.y = cy;
        mut->camera.target = (Vector3){0.0f, 0.0f, 0.0f};
    }

    /* Impact-reactive grade: fire once per entry into a KO beat. */
    {
        static int s_prev_present = -1;
        int ph = (int)game->fight.present.phase;
        if (ph != s_prev_present) {
            bool was_beat = (s_prev_present == MD_PRESENT_KO_SLOWMO ||
                             s_prev_present == MD_PRESENT_RINGOUT);
            bool is_beat = (ph == MD_PRESENT_KO_SLOWMO || ph == MD_PRESENT_RINGOUT);
            if (!was_beat && is_beat) {
                md_post_impulse(game->fight.reduce_flash ? 0.25f : 0.60f);
            }
            s_prev_present = ph;
        }
    }

    md_post_sync_size(GetScreenWidth(), GetScreenHeight());
    md_post_frame_begin(kClear);
    BeginMode3D(game->camera);
    /* Hub: ghost last pit behind the twins (swap arena_id for draw only). */
    int saved_arena_id = -1;
    if (hub) {
        MdGame *mut = (MdGame *)game;
        saved_arena_id = mut->fight.arena_id;
        mut->fight.arena_id = (int)md_arena_clamp_id(game->last_arena_id);
    }
    md_render_arena(&game->fight);
    if (hub && saved_arena_id >= 0) {
        ((MdGame *)game)->fight.arena_id = saved_arena_id;
    }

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
        /* Twin regard: nudge facing toward each other once earned. */
        float yaw_nudge = game->profile.remembers_twin_regard ? 0.42f : 0.12f;
        hub_twins[MD_FIGHTER_PLAYER].facing_yaw = yaw_nudge;
        hub_twins[MD_FIGHTER_RIVAL].facing_yaw = PI - yaw_nudge;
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

        /* Shatter scar: darker veil + cracked floor hint behind the twins. */
        if (game->profile.shatter_scar) {
            DrawCircle3D((Vector3){0.0f, 0.04f, 0.0f}, 7.2f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade((Color){4, 5, 8, 255}, 0.42f));
            DrawCircle3D((Vector3){0.0f, 0.05f, 0.0f}, 5.4f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         Fade((Color){10, 12, 16, 255}, 0.28f));
            Color crack = Fade((Color){38, 46, 56, 255}, 0.70f);
            Color crack_deep = Fade((Color){18, 22, 28, 255}, 0.85f);
            DrawLine3D((Vector3){-3.2f, 0.07f, 1.4f}, (Vector3){0.6f, 0.07f, -2.1f}, crack);
            DrawLine3D((Vector3){-1.1f, 0.07f, 2.4f}, (Vector3){2.8f, 0.07f, -0.4f}, crack_deep);
            DrawLine3D((Vector3){0.2f, 0.07f, 1.8f}, (Vector3){1.6f, 0.07f, -1.6f}, crack);
            DrawLine3D((Vector3){-2.4f, 0.07f, -1.2f}, (Vector3){3.1f, 0.07f, 0.9f}, crack_deep);
            DrawLine3D((Vector3){-0.4f, 0.07f, -2.6f}, (Vector3){-2.0f, 0.07f, 0.3f}, crack);
        }

        /* Facets owned: subtle mercury glyph under the twins (mute-test memory). */
        if (md_facet_any_owned(&game->facets)) {
            float gbreath = 0.45f + 0.55f * (0.5f + 0.5f * sinf(ht * 1.35f));
            Color merc = Fade((Color){90, 200, 220, 255}, 0.18f + 0.14f * gbreath);
            Color merc_soft = Fade((Color){60, 140, 160, 255}, 0.12f + 0.10f * gbreath);
            DrawCircle3D((Vector3){0.0f, 0.06f, 0.0f}, 1.15f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         merc_soft);
            DrawCircle3D((Vector3){0.0f, 0.07f, 0.0f}, 0.55f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                         merc);
            DrawLine3D((Vector3){0.0f, 0.08f, -0.85f}, (Vector3){0.55f, 0.08f, 0.0f}, merc);
            DrawLine3D((Vector3){0.55f, 0.08f, 0.0f}, (Vector3){0.0f, 0.08f, 0.85f}, merc);
            DrawLine3D((Vector3){0.0f, 0.08f, 0.85f}, (Vector3){-0.55f, 0.08f, 0.0f}, merc);
            DrawLine3D((Vector3){-0.55f, 0.08f, 0.0f}, (Vector3){0.0f, 0.08f, -0.85f}, merc);
        }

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
        md_render_fighter_ex(&draw_src[i], stage, pulse, game->fight.reduce_flash);
    }
    if (!hub) {
        MdWeaponId pw = game->fight.selected_weapon;
        if ((int)draw_src[MD_FIGHTER_PLAYER].weapon >= 0 &&
            (int)draw_src[MD_FIGHTER_PLAYER].weapon < MD_WEAPON_COUNT) {
            pw = draw_src[MD_FIGHTER_PLAYER].weapon;
        }
        int mastery = md_mastery_tier(pw, &game->profile);
        md_vfx_draw(&game->fight, mastery);
        md_vfx_draw_mastery_idle(&draw_src[MD_FIGHTER_PLAYER], mastery);
    }
    EndMode3D();

    /* Photo freeze: world only, no veils or HUD — clean captures. */
    const bool ui_only = !game->photo_freeze && !hub && game->scene != MD_SCENE_PAUSE &&
                         game->scene != MD_SCENE_FIGHT && game->scene != MD_SCENE_MATCH_OVER;
    if (!ui_only && !game->photo_freeze) {
        md_arena_draw_overlay();
    }

    md_post_present(game->fight.reduce_flash ? 1.0f : 0.0f);

    if (game->photo_freeze) {
        const char *hint = "PHOTO  ·  arrows orbit  ·  +/- zoom  ·  F12 save  ·  Esc resume";
        md_ui_text_center(hint, GetScreenWidth() / 2, GetScreenHeight() - 34, 15,
                          (Color){200, 190, 175, 200});
    } else if (hub) {
        md_menu_draw(game);
    } else if (game->scene == MD_SCENE_WEAPON_SELECT) {
        md_weapon_select_draw(game);
    } else if (game->scene == MD_SCENE_ARENA_SELECT) {
        md_arena_select_draw(game);
    } else if (game->scene == MD_SCENE_CONTROLS) {
        md_controls_draw(game);
    } else if (game->scene == MD_SCENE_SETTINGS) {
        md_settings_ui_draw(game);
    } else if (game->scene == MD_SCENE_STATS) {
        md_stats_draw(game);
    } else if (game->scene == MD_SCENE_TRIALS) {
        md_trials_ui_draw(game);
    } else if (game->scene == MD_SCENE_RIFT_RUN) {
        md_riftrun_ui_draw(game);
    } else if (game->scene == MD_SCENE_RIFT_DRAFT) {
        md_riftrun_draft_draw(game);
    } else if (game->scene == MD_SCENE_CREDITS) {
        md_credits_draw(game);
    } else if (game->scene == MD_SCENE_PAUSE) {
        md_render_hud(game);
        md_pause_draw(game);
    } else {
        md_render_hud(game);
        md_render_present_overlays(&game->fight);
    }
    md_post_frame_finish();
}
