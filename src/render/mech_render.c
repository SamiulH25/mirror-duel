#include "render/mech_render.h"

#include "render/mech_assembly.h"
#include "render/palette.h"
#include "parts/parts.h"
#include "weapons/weapons.h"

#include "raylib.h"

#include <math.h>
#include <string.h>

typedef struct MdMechPalette {
    Color body;
    Color rim;
    Color accent;
    Color glass;
    Color steel;
} MdMechPalette;

static void md_mech_palette_resolve(const MdMechDrawPose *pose, const MdMechDrawOpts *opts,
                                      MdMechPalette *pal)
{
    int stage = opts->awakening_stage;
    if (stage < 0) {
        stage = 0;
    }
    if (stage > 3) {
        stage = 3;
    }
    float plating = opts->plating_pulse;
    if (plating < 0.0f) {
        plating = 0.0f;
    }
    if (plating > 1.0f) {
        plating = 1.0f;
    }
    float cold = opts->cold_copy;
    if (cold < 0.0f) {
        cold = 0.0f;
    }
    if (cold > 1.0f) {
        cold = 1.0f;
    }

    if (pose->ember_team) {
        pal->body = (Color){(unsigned char)(168 + stage * 12), (unsigned char)(118 + stage * 8),
                            (unsigned char)(62 + stage * 4), 255};
        pal->rim = MD_COL_HOT_HI;
        pal->accent = MD_COL_HOT;
        if (plating > 0.01f) {
            pal->rim = (Color){(unsigned char)((float)pal->rim.r + 40.0f * plating),
                               (unsigned char)((float)pal->rim.g + 30.0f * plating),
                               (unsigned char)((float)pal->rim.b + 10.0f * plating), 255};
        }
    } else {
        pal->body = (Color){(unsigned char)(88 + stage * 8), (unsigned char)(128 + stage * 8),
                            (unsigned char)(108 + stage * 6), 255};
        pal->rim = MD_COL_COLD_HI;
        pal->accent = MD_COL_COLD;
        if (cold > 0.02f) {
            Color poly = MD_COL_STEEL;
            float cc = cold;
            pal->body = (Color){
                (unsigned char)((float)pal->body.r * (1.0f - cc * 0.55f) + (float)poly.r * cc * 0.55f),
                (unsigned char)((float)pal->body.g * (1.0f - cc * 0.55f) + (float)poly.g * cc * 0.55f),
                (unsigned char)((float)pal->body.b * (1.0f - cc * 0.55f) + (float)poly.b * cc * 0.55f),
                255};
            pal->rim = (Color){
                (unsigned char)((float)pal->rim.r * (1.0f - cc) + (float)MD_COL_COLD_HI.r * cc),
                (unsigned char)((float)pal->rim.g * (1.0f - cc) + (float)MD_COL_COLD_HI.g * cc),
                (unsigned char)((float)pal->rim.b * (1.0f - cc) + (float)MD_COL_COLD_HI.b * cc), 255};
        }
    }
    pal->glass = MD_COL_STONE_DEEP;
    pal->steel = MD_COL_STEEL;

    if (pose->hit_stun > 0.0f) {
        float flicker = 0.55f + 0.45f * fabsf(sinf(opts->anim_time * 48.0f));
        if (opts->reduce_flash) {
            flicker *= 0.35f;
        }
        Color hurt = (Color){180, 40, 35, 255};
        pal->body = (Color){
            (unsigned char)((float)pal->body.r * (1.0f - flicker) + (float)hurt.r * flicker),
            (unsigned char)((float)pal->body.g * (1.0f - flicker) + (float)hurt.g * flicker),
            (unsigned char)((float)pal->body.b * (1.0f - flicker) + (float)hurt.b * flicker), 255};
        pal->rim = opts->reduce_flash ? (Color){220, 110, 95, 255} : (Color){255, 90, 80, 255};
    }
    if (pose->attack != NULL && pose->attack->phase == MD_PHASE_ACTIVE) {
        pal->rim = (Color){(unsigned char)((pal->rim.r + 255) / 2),
                           (unsigned char)((pal->rim.g + 255) / 2),
                           (unsigned char)((pal->rim.b + 220) / 2), 255};
        pal->accent = opts->reduce_flash ? (Color){240, 230, 210, 255} : WHITE;
    }
}

void md_mech_draw_opts_default(MdMechDrawOpts *opts)
{
    if (opts == NULL) {
        return;
    }
    memset(opts, 0, sizeof(*opts));
}

void md_mech_draw_pose_from_fighter(MdMechDrawPose *pose, const MdFighter *f)
{
    if (pose == NULL || f == NULL) {
        return;
    }
    pose->position = f->position;
    pose->velocity = f->velocity;
    pose->facing_yaw = f->facing_yaw;
    pose->radius = (f->radius > 0.05f) ? f->radius : 0.55f;
    pose->ember_team = f->ember_team;
    pose->hit_stun = f->hit_stun;
    pose->blocking = f->blocking;
    pose->dash_timer = f->dash_timer;
    pose->attack = &f->attack;
    pose->en_current = f->en_current;
    pose->en_max = f->en_max;
}

static void md_mech_draw_box(Vector3 c, float w, float h, float d, Color fill, Color edge)
{
    DrawCube(c, w, h, d, fill);
    DrawCubeWires(c, w, h, d, edge);
}

static void md_mech_draw_weapon_shape(int weapon_id, const MdMechMountXform *mx, float radius,
                                      float fx, float fz, float sx, float sz, Color rim,
                                      Color accent, float alpha, bool attacking)
{
    if (weapon_id < 0 || weapon_id >= MD_WEAPON_COUNT) {
        return;
    }
    float side = mx->left_hand ? 1.0f : -1.0f;
    float ox = sx * side;
    float oz = sz * side;
    float recoil = attacking ? -0.12f : 0.0f;
    Vector3 mount = {mx->mount_x + fx * radius * recoil, mx->mount_y, mx->mount_z + fz * radius * recoil};
    Color r = Fade(rim, alpha);
    Color a = Fade(accent, alpha);
    Color steel = Fade(MD_COL_STEEL, alpha * 0.85f);
    float dim = mx->dim_mul;

    switch (weapon_id) {
    case MD_WEAPON_EMBER_BLADES: {
        Vector3 hilt = {mount.x + fx * radius * 0.15f, mount.y + radius * 0.05f,
                        mount.z + fz * radius * 0.15f};
        Vector3 tip = {hilt.x + fx * radius * 2.0f * dim, hilt.y + radius * 0.15f,
                       hilt.z + fz * radius * 2.0f * dim};
        md_mech_draw_box(mount, radius * 0.20f * dim, radius * 0.20f * dim, radius * 0.20f * dim,
                         steel, Fade(r, 0.6f));
        DrawCylinderEx(hilt, tip, radius * 0.10f * dim, 0.02f, 6, r);
        DrawCube(tip, radius * 0.14f * dim, radius * 0.06f, radius * 0.22f * dim, a);
        break;
    }
    case MD_WEAPON_RIFT_GLAIVE: {
        Vector3 butt = {mount.x - fx * radius * 0.30f, mount.y - radius * 0.18f,
                        mount.z - fz * radius * 0.30f};
        Vector3 tip = {mount.x + fx * radius * 3.6f * dim, mount.y + radius * 0.22f,
                       mount.z + fz * radius * 3.6f * dim};
        md_mech_draw_box(mount, radius * 0.24f * dim, radius * 0.24f * dim, radius * 0.24f * dim,
                         steel, Fade(r, 0.6f));
        DrawCylinderEx(butt, tip, radius * 0.09f * dim, radius * 0.06f * dim, 6, r);
        DrawCube(tip, radius * 0.28f * dim, radius * 0.22f, radius * 0.34f * dim, a);
        break;
    }
    case MD_WEAPON_CINDER_BOW: {
        Vector3 bow = {mount.x + fx * radius * 0.90f * dim, mount.y, mount.z + fz * radius * 0.90f * dim};
        Vector3 top = {bow.x + ox * radius * 0.20f, mount.y + radius * 1.35f,
                       bow.z + oz * radius * 0.20f};
        Vector3 bot = {bow.x - ox * radius * 0.20f, mount.y - radius * 1.15f,
                       bow.z - oz * radius * 0.20f};
        md_mech_draw_box(mount, radius * 0.22f * dim, radius * 0.22f * dim, radius * 0.22f * dim,
                         steel, Fade(r, 0.6f));
        DrawCylinderEx(mount, bow, radius * 0.06f, radius * 0.08f, 5, r);
        DrawCylinderEx(bot, top, radius * 0.08f, radius * 0.08f, 5, r);
        DrawLine3D(top, bot, a);
        break;
    }
    case MD_WEAPON_MERCURY_SHIELD: {
        Vector3 disc = {mount.x + fx * radius * 1.10f * dim, mount.y + radius * 0.10f,
                        mount.z + fz * radius * 1.10f * dim};
        md_mech_draw_box(mount, radius * 0.22f * dim, radius * 0.22f * dim, radius * 0.22f * dim,
                         steel, Fade(r, 0.6f));
        DrawCube(disc, radius * 0.16f, radius * 1.35f * dim, radius * 1.15f * dim, Fade(steel, 0.9f));
        DrawCubeWires(disc, radius * 0.16f, radius * 1.35f * dim, radius * 1.15f * dim, a);
        break;
    }
    case MD_WEAPON_PILE_DRIVER: {
        Vector3 piston = {mount.x + fx * radius * 1.40f * dim, mount.y, mount.z + fz * radius * 1.40f * dim};
        Vector3 ram = {piston.x + fx * radius * 0.55f, piston.y, piston.z + fz * radius * 0.55f};
        md_mech_draw_box(mount, radius * 0.30f * dim, radius * 0.30f * dim, radius * 0.30f * dim,
                         steel, Fade(r, 0.6f));
        DrawCube(piston, radius * 0.42f * dim, radius * 0.42f * dim, radius * 0.90f * dim, r);
        DrawCube(ram, radius * 0.55f * dim, radius * 0.35f, radius * 0.55f * dim, a);
        break;
    }
    case MD_WEAPON_AUTOCANNON: {
        Vector3 breech = {mount.x + fx * radius * 0.35f, mount.y, mount.z + fz * radius * 0.35f};
        Vector3 barrel = {mount.x + fx * radius * 2.20f * dim, mount.y, mount.z + fz * radius * 2.20f * dim};
        md_mech_draw_box(mount, radius * 0.26f * dim, radius * 0.26f * dim, radius * 0.26f * dim,
                         steel, Fade(r, 0.6f));
        DrawCube(breech, radius * 0.38f * dim, radius * 0.32f, radius * 0.48f * dim, r);
        DrawCylinderEx(breech, barrel, radius * 0.14f * dim, radius * 0.10f * dim, 8, steel);
        DrawCube(barrel, radius * 0.12f, radius * 0.12f, radius * 0.18f, a);
        break;
    }
    case MD_WEAPON_SCATTERGUN: {
        Vector3 block = {mount.x + fx * radius * 0.70f * dim, mount.y, mount.z + fz * radius * 0.70f * dim};
        Vector3 muzzle = {block.x + fx * radius * 0.90f, block.y, block.z + fz * radius * 0.90f};
        md_mech_draw_box(mount, radius * 0.24f * dim, radius * 0.24f * dim, radius * 0.24f * dim,
                         steel, Fade(r, 0.6f));
        DrawCube(block, radius * 0.55f * dim, radius * 0.38f, radius * 0.70f * dim, r);
        DrawCube(muzzle, radius * 0.65f * dim, radius * 0.28f, radius * 0.40f, a);
        break;
    }
    case MD_WEAPON_MICRO_MISSILE: {
        Vector3 rack = {mount.x + fx * radius * 0.55f * dim, mount.y + radius * 0.08f,
                        mount.z + fz * radius * 0.55f * dim};
        md_mech_draw_box(mount, radius * 0.22f * dim, radius * 0.22f * dim, radius * 0.22f * dim,
                         steel, Fade(r, 0.6f));
        DrawCube(rack, radius * 0.70f * dim, radius * 0.55f, radius * 0.45f * dim, r);
        for (int tube = -1; tube <= 1; tube += 2) {
            Vector3 tpos = {rack.x + ox * radius * 0.18f * (float)tube, rack.y + radius * 0.12f,
                            rack.z + oz * radius * 0.18f * (float)tube};
            DrawCylinder(tpos, radius * 0.08f, radius * 0.08f, radius * 0.22f, 6, a);
        }
        break;
    }
    case MD_WEAPON_ARC_EMITTER: {
        Vector3 dish = {mount.x + fx * radius * 1.05f * dim, mount.y + radius * 0.05f,
                        mount.z + fz * radius * 1.05f * dim};
        md_mech_draw_box(mount, radius * 0.24f * dim, radius * 0.24f * dim, radius * 0.24f * dim,
                         steel, Fade(r, 0.6f));
        DrawCube(dish, radius * 0.20f, radius * 0.70f * dim, radius * 0.85f * dim, r);
        DrawCube((Vector3){dish.x + fx * radius * 0.12f, dish.y, dish.z + fz * radius * 0.12f},
                 radius * 0.12f, radius * 0.45f, radius * 0.55f, a);
        break;
    }
    default:
        break;
    }
    (void)mx->stow_yaw;
    (void)mx->stow_pitch;
}

static void md_mech_draw_legs_biped(MdLegType leg, float cx, float cz, float base_y, float height,
                                    float radius, float fx, float fz, float sx, float sz,
                                    float phase, float speed, Color body, Color edge)
{
    for (int side = -1; side <= 1; side += 2) {
        float stride_x = 0.0f;
        float lift_y = 0.0f;
        float knee = 0.0f;
        int li = side < 0 ? 0 : 1;
        md_mech_leg_stride(leg, phase, li, speed, &stride_x, &lift_y, &knee);

        float ox = sx * (float)side;
        float oz = sz * (float)side;
        float leg_x = cx + ox * radius * 0.34f + fx * stride_x * radius;
        float leg_z = cz + oz * radius * 0.34f + fz * stride_x * radius;
        float thigh_y = base_y + height * 0.22f + lift_y * radius;
        float shin_y = base_y + height * 0.10f + lift_y * radius * 0.5f;
        float foot_y = base_y + height * 0.04f;

        if (leg == MD_LEG_REVERSE_JOINT) {
            /* Backward knee — thigh angled back, elevated heel block. */
            DrawCube((Vector3){leg_x - fx * radius * (0.04f + knee * 0.08f), thigh_y, leg_z - fz * radius * (0.04f + knee * 0.08f)},
                     radius * 0.34f, height * 0.20f, radius * 0.30f, Fade(body, 0.94f));
            DrawCube((Vector3){leg_x + fx * radius * 0.10f, shin_y - radius * knee * 0.12f,
                               leg_z + fz * radius * 0.10f},
                     radius * 0.28f, height * 0.16f, radius * 0.26f, Fade(body, 0.90f));
            DrawCube((Vector3){leg_x + fx * radius * 0.14f, foot_y + radius * 0.06f,
                               leg_z + fz * radius * 0.14f},
                     radius * 0.36f, height * 0.06f, radius * 0.38f, Fade(body, 0.88f));
            DrawCube((Vector3){leg_x - fx * radius * 0.06f, foot_y + radius * 0.14f,
                               leg_z - fz * radius * 0.06f},
                     radius * 0.18f, height * 0.10f, radius * 0.14f, Fade(MD_COL_STEEL, 0.75f));
        } else {
            DrawCube((Vector3){leg_x, thigh_y, leg_z}, radius * 0.34f, height * 0.22f,
                     radius * 0.30f, Fade(body, 0.94f));
            DrawCube((Vector3){leg_x + fx * radius * 0.06f, shin_y, leg_z + fz * radius * 0.06f},
                     radius * 0.28f, height * 0.18f, radius * 0.26f, Fade(body, 0.90f));
            DrawCube((Vector3){leg_x + fx * radius * 0.10f, foot_y, leg_z + fz * radius * 0.10f},
                     radius * 0.36f, height * 0.08f, radius * 0.32f, Fade(body, 0.88f));
        }
        DrawCubeWires((Vector3){leg_x, thigh_y, leg_z}, radius * 0.36f, height * 0.24f,
                      radius * 0.32f, Fade(edge, 0.55f));
    }
}

static void md_mech_draw_legs_quad(float cx, float cz, float base_y, float height, float radius,
                                   float fx, float fz, float phase, float speed, Color body,
                                   Color edge)
{
    const float offsets[4][2] = {{0.55f, 0.42f}, {-0.55f, 0.42f}, {0.55f, -0.42f}, {-0.55f, -0.42f}};
    for (int i = 0; i < 4; ++i) {
        float stride_x = 0.0f;
        float lift_y = 0.0f;
        float knee = 0.0f;
        md_mech_leg_stride(MD_LEG_QUADRUPED, phase, i, speed, &stride_x, &lift_y, &knee);

        float lx = cx + offsets[i][0] * radius + fx * stride_x * radius;
        float lz = cz + offsets[i][1] * radius + fz * stride_x * radius;
        float ly = base_y + height * 0.12f + lift_y * radius;
        DrawCube((Vector3){lx, ly, lz}, radius * 0.22f, height * 0.18f, radius * 0.20f,
                 Fade(body, 0.92f));
        DrawCube((Vector3){lx + fx * radius * 0.05f, base_y + height * 0.04f, lz + fz * radius * 0.05f},
                 radius * 0.26f, height * 0.06f, radius * 0.24f, Fade(body, 0.86f));
        DrawCubeWires((Vector3){lx, ly, lz}, radius * 0.24f, height * 0.20f, radius * 0.22f,
                      Fade(edge, 0.50f));
    }
    DrawCube((Vector3){cx, base_y + height * 0.24f, cz}, radius * 1.05f, radius * 0.20f,
             radius * 0.85f, Fade(body, 0.90f));
}

static void md_mech_draw_legs_tank(float cx, float cz, float base_y, float height, float radius,
                                   float fx, float fz, float phase, float speed, Color body,
                                   Color edge, float anim_time)
{
    float tread_scroll = phase * radius * 0.35f;
    if (speed < 0.05f) {
        tread_scroll = sinf(anim_time * 1.2f) * radius * 0.02f;
    }
    float hull_y = base_y + height * 0.18f;
    DrawCube((Vector3){cx, hull_y, cz}, radius * 1.45f, height * 0.22f, radius * 1.05f,
             Fade(body, 0.93f));
    DrawCubeWires((Vector3){cx, hull_y, cz}, radius * 1.45f, height * 0.22f, radius * 1.05f, edge);

    for (int side = -1; side <= 1; side += 2) {
        float ox = (float)side * radius * 0.72f;
        for (int block = -2; block <= 2; ++block) {
            float along = (float)block * radius * 0.28f + tread_scroll;
            Vector3 tread = {cx + fz * along, base_y + height * 0.06f, cz - fx * along + ox};
            DrawCube(tread, radius * 0.22f, height * 0.08f, radius * 0.18f, Fade(MD_COL_STEEL, 0.85f));
        }
        DrawCube((Vector3){cx + ox * 0.02f, hull_y + height * 0.08f, cz}, radius * 0.24f,
                 height * 0.14f, radius * 0.90f, Fade(body, 0.88f));
    }
    /* Turret ring hint under torso. */
    DrawCube((Vector3){cx, base_y + height * 0.30f, cz}, radius * 0.95f, radius * 0.10f,
             radius * 0.75f, Fade(MD_COL_STEEL, 0.70f));
    (void)fx;
    (void)fz;
}

static void md_mech_draw_rear_pack(float cx, float cz, float base_y, float height, float radius,
                                   float fx, float fz, const MdMechLoadout *loadout,
                                   float hard_open, Color body, Color accent, float anim_time,
                                   bool dashing, float en_frac)
{
    const char *gen = md_mech_visual_profile(loadout->slot[MD_PART_SLOT_GENERATOR]);
    const char *boost = md_mech_visual_profile(loadout->slot[MD_PART_SLOT_BOOSTER]);
    float pack_w = 0.55f;
    if (gen != NULL && strcmp(gen, "gen_boost") == 0) {
        pack_w = 0.68f;
    }
    Vector3 pack = {cx - fx * radius * (0.52f + hard_open * 0.08f), base_y + height * 0.42f,
                    cz - fz * radius * (0.52f + hard_open * 0.08f)};
    md_mech_draw_box(pack, radius * pack_w, radius * 0.55f, radius * 0.38f, Fade(body, 0.92f),
                     Fade(accent, 0.55f));

    bool surge = (boost != NULL && strcmp(boost, "boost_surge") == 0);
    float exhaust = (dashing || en_frac < 0.35f) ? 1.0f : 0.0f;
    Color ex_col = Fade(MD_COL_HOT, 0.45f + 0.35f * exhaust);
    if (!surge) {
        ex_col = Fade(MD_COL_MUD, 0.55f + 0.25f * exhaust);
    }
    for (int port = -1; port <= 1; port += 2) {
        Vector3 vent = {pack.x - fx * radius * 0.08f, pack.y - radius * 0.08f,
                        pack.z - fz * radius * 0.08f + (float)port * radius * 0.12f};
        DrawCube(vent, radius * 0.14f, radius * 0.10f, radius * 0.08f, ex_col);
        if (exhaust > 0.5f) {
            Vector3 puff = {vent.x - fx * radius * (0.18f + sinf(anim_time * 8.0f) * 0.04f),
                            vent.y, vent.z - fz * radius * 0.18f};
            DrawCube(puff, radius * 0.10f, radius * 0.06f, radius * 0.06f,
                     Fade(MD_COL_MUD, 0.35f));
        }
    }
}

static void md_mech_draw_support(float cx, float cz, float base_y, float height, float radius,
                                 float fx, float fz, float sx, float sz, MdPartId support_id,
                                 Color body, Color accent)
{
    const char *profile = md_mech_visual_profile(support_id);
    if (profile == NULL || strcmp(profile, "support_none") == 0) {
        return;
    }
    Vector3 hip = {cx - sx * radius * 0.35f, base_y + height * 0.32f, cz - sz * radius * 0.35f};
    if (strcmp(profile, "support_radar") == 0) {
        DrawCube((Vector3){hip.x, base_y + height * 0.78f, hip.z}, radius * 0.12f, radius * 0.45f,
                 radius * 0.12f, Fade(accent, 0.75f));
        DrawCube((Vector3){hip.x, base_y + height * 0.95f, hip.z}, radius * 0.22f, radius * 0.08f,
                 radius * 0.22f, Fade(MD_COL_STEEL, 0.80f));
    } else if (strcmp(profile, "support_cooling") == 0) {
        for (int fin = -1; fin <= 1; fin += 2) {
            DrawCube((Vector3){hip.x + sx * radius * 0.15f * (float)fin, base_y + height * 0.50f,
                               hip.z + sz * radius * 0.15f * (float)fin},
                     radius * 0.06f, radius * 0.35f, radius * 0.18f, Fade(accent, 0.65f));
        }
    } else if (strcmp(profile, "support_ammo") == 0) {
        DrawCube((Vector3){hip.x, base_y + height * 0.38f, hip.z}, radius * 0.28f, radius * 0.22f,
                 radius * 0.20f, Fade(body, 0.88f));
        DrawCube((Vector3){hip.x + fx * radius * 0.08f, base_y + height * 0.44f,
                           hip.z + fz * radius * 0.08f},
                 radius * 0.18f, radius * 0.10f, radius * 0.14f, Fade(MD_COL_STEEL, 0.80f));
    } else if (strcmp(profile, "support_reactive") == 0) {
        DrawCube((Vector3){cx - fx * radius * 0.40f, base_y + height * 0.48f,
                           cz - fz * radius * 0.40f},
                 radius * 0.20f, radius * 0.55f, radius * 0.12f, Fade(MD_COL_STEEL, 0.82f));
    } else if (strcmp(profile, "support_reform") == 0) {
        DrawCube((Vector3){hip.x, base_y + height * 0.46f, hip.z}, radius * 0.16f, radius * 0.28f,
                 radius * 0.16f, Fade(accent, 0.55f));
        DrawCubeWires((Vector3){hip.x, base_y + height * 0.46f, hip.z}, radius * 0.18f,
                      radius * 0.30f, radius * 0.18f, Fade(accent, 0.75f));
    }
    (void)fx;
    (void)fz;
}

static void md_mech_draw_fcs(float cx, float cz, float base_y, float height, float radius, float fx,
                             float fz, MdPartId fcs_id, Color accent)
{
    const char *profile = md_mech_visual_profile(fcs_id);
    if (profile != NULL && strcmp(profile, "fcs_heat") == 0) {
        for (int fin = -1; fin <= 1; fin += 2) {
            DrawCube((Vector3){cx + fx * radius * 0.35f, base_y + height * 0.62f,
                               cz + fz * radius * 0.35f + (float)fin * radius * 0.10f},
                     radius * 0.05f, radius * 0.22f, radius * 0.14f, Fade(accent, 0.60f));
        }
    } else {
        DrawCube((Vector3){cx + fx * radius * 0.20f, base_y + height * 0.88f,
                           cz + fz * radius * 0.20f},
                 radius * 0.08f, radius * 0.18f, radius * 0.08f, Fade(MD_COL_STEEL, 0.75f));
    }
}

static void md_mech_draw_head(float cx, float cz, float base_y, float height, float radius, float fx,
                              float fz, MdPartId head_id, Color body, Color edge, Color glass,
                              Color accent, bool ember)
{
    const char *profile = md_mech_visual_profile(head_id);
    float mast_h = 0.12f;
    if (profile != NULL && strcmp(profile, "head_scanner") == 0) {
        mast_h = 0.22f;
    }
    DrawCube((Vector3){cx + fx * radius * 0.18f, base_y + height * 0.82f, cz + fz * radius * 0.18f},
             radius * 0.78f, radius * 0.58f, radius * 0.66f, glass);
    DrawCubeWires((Vector3){cx + fx * radius * 0.18f, base_y + height * 0.82f,
                            cz + fz * radius * 0.18f},
                  radius * 0.78f, radius * 0.58f, radius * 0.66f, edge);
    DrawCube((Vector3){cx + fx * radius * 0.22f, base_y + height * 0.84f, cz + fz * radius * 0.22f},
             radius * 0.52f, radius * 0.22f, radius * 0.44f, Fade(ember ? MD_COL_HOT : MD_COL_COLD, 0.18f));
    DrawCube((Vector3){cx + fx * radius * 0.16f, base_y + height * 0.96f, cz + fz * radius * 0.16f},
             radius * 0.20f, radius * mast_h, radius * 0.16f, Fade(body, 0.90f));
    DrawCube((Vector3){cx + fx * radius * 0.18f, base_y + height * (0.98f + mast_h * 0.5f),
                       cz + fz * radius * 0.18f},
             radius * 0.14f, radius * 0.08f, radius * 0.20f, Fade(accent, 0.65f));
}

void md_mech_render_draw(const MdMechLoadout *loadout, const MdDerivedStats *stats,
                         const MdMechDrawPose *pose, const MdMechDrawOpts *opts)
{
    if (loadout == NULL || stats == NULL || pose == NULL || opts == NULL) {
        return;
    }

    float radius = pose->radius;
    float height = radius * 3.65f;
    float cx = pose->position.x;
    float cz = pose->position.z;
    float base_y = pose->position.y;
    float fx = cosf(pose->facing_yaw);
    float fz = sinf(pose->facing_yaw);
    float sx = -fz;
    float sz = fx;

    MdMechPalette pal;
    md_mech_palette_resolve(pose, opts, &pal);

    float speed = sqrtf(pose->velocity.x * pose->velocity.x + pose->velocity.z * pose->velocity.z);
    float phase = md_mech_gait_phase(opts->anim_time, speed);
    float hard_open = opts->hard_swap_open;
    if (hard_open < 0.0f) {
        hard_open = 0.0f;
    }
    if (hard_open > 1.0f) {
        hard_open = 1.0f;
    }
    float en_frac = (pose->en_max > 0.01f) ? (pose->en_current / pose->en_max) : 1.0f;

    if (pose->dash_timer > 0.0f && speed > 0.5f) {
        float inv = 1.0f / speed;
        float bx = -pose->velocity.x * inv;
        float bz = -pose->velocity.z * inv;
        Color trail = pose->ember_team ? MD_COL_HOT : MD_COL_COLD;
        for (int g = 1; g <= 3; g++) {
            float back = (float)g * 0.50f;
            float fade = (1.0f - (float)g * 0.28f) * 0.35f;
            Vector3 gp = {cx + bx * back, base_y + height * 0.45f, cz + bz * back};
            DrawCube(gp, radius * 0.9f, height * 0.55f, radius * 0.7f, Fade(trail, fade));
        }
    }

    MdMechCoreVis core_vis;
    md_mech_core_vis_from_profile(md_mech_visual_profile(loadout->slot[MD_PART_SLOT_CORE]),
                                  &core_vis);
    MdMechArmVis arm_vis;
    md_mech_arm_vis_from_profile(md_mech_visual_profile(loadout->slot[MD_PART_SLOT_ARMS]), &arm_vis);

  MdLegType leg = stats->leg_type;
    if (leg == MD_LEG_TANK) {
        md_mech_draw_legs_tank(cx, cz, base_y, height, radius, fx, fz, phase, speed, pal.body,
                               Fade(pal.rim, 0.95f), opts->anim_time);
    } else if (leg == MD_LEG_QUADRUPED) {
        md_mech_draw_legs_quad(cx, cz, base_y, height, radius, fx, fz, phase, speed, pal.body,
                               Fade(pal.rim, 0.95f));
    } else {
        md_mech_draw_legs_biped(leg, cx, cz, base_y, height, radius, fx, fz, sx, sz, phase, speed,
                                pal.body, Fade(pal.rim, 0.95f));
    }

    /* Hip / skirt — offset for non-tank. */
    if (leg != MD_LEG_TANK) {
        DrawCube((Vector3){cx - sx * radius * 0.12f, base_y + height * 0.30f,
                           cz - sz * radius * 0.12f},
                 radius * core_vis.hip_w, radius * core_vis.hip_h, radius * 0.90f, pal.body);
        DrawCube((Vector3){cx + sx * radius * 0.18f, base_y + height * 0.28f,
                           cz + sz * radius * 0.18f},
                 radius * 0.95f, radius * 0.32f, radius * 0.72f, Fade(pal.body, 0.92f));
    }

    float torso_y = base_y + height * 0.46f;
    float torso_h = height * core_vis.torso_h;
    Vector3 torso = {cx + fx * radius * 0.08f, torso_y, cz + fz * radius * 0.08f};
    md_mech_draw_box(torso, radius * core_vis.torso_w, torso_h, radius * core_vis.torso_d,
                     pal.body, Fade(pal.rim, 0.95f));

    /* Hard-Swap chest panel — mechanical hinge, not hologram. */
    if (hard_open > 0.02f || opts->hard_swap_active) {
        float panel_yaw = hard_open * 0.75f;
        Vector3 hinge = {cx + fx * radius * 0.35f, base_y + height * 0.52f,
                         cz + fz * radius * 0.35f};
        Vector3 panel = {hinge.x + sx * radius * panel_yaw * 0.25f, hinge.y + radius * hard_open * 0.06f,
                         hinge.z + sz * radius * panel_yaw * 0.25f};
        DrawCube(panel, radius * 0.42f, radius * 0.38f, radius * 0.08f, Fade(MD_COL_STEEL, 0.88f));
        DrawCubeWires(panel, radius * 0.44f, radius * 0.40f, radius * 0.10f, Fade(pal.accent, 0.70f));
    }

    /* Chest trace strip. */
    if (pose->ember_team) {
        DrawCube((Vector3){cx + fx * radius * 0.52f, base_y + height * 0.56f,
                           cz + fz * radius * 0.52f},
                 radius * 0.72f, radius * 0.14f, radius * 0.10f,
                 Fade(MD_COL_HOT, 0.55f + opts->plating_pulse * 0.25f));
    } else {
        DrawCube((Vector3){cx + fx * radius * 0.52f, base_y + height * 0.56f,
                           cz + fz * radius * 0.52f},
                 radius * 0.68f, radius * 0.10f, radius * 0.08f, Fade(MD_COL_COLD_HI, 0.42f));
    }

    md_mech_draw_head(cx, cz, base_y, height, radius, fx, fz, loadout->slot[MD_PART_SLOT_HEAD],
                      pal.body, Fade(pal.rim, 0.95f), pal.glass, pal.accent, pose->ember_team);
    md_mech_draw_fcs(cx, cz, base_y, height, radius, fx, fz, loadout->slot[MD_PART_SLOT_FCS],
                     pal.accent);
    md_mech_draw_support(cx, cz, base_y, height, radius, fx, fz, sx, sz,
                         loadout->slot[MD_PART_SLOT_SUPPORT], pal.body, pal.accent);
    md_mech_draw_rear_pack(cx, cz, base_y, height, radius, fx, fz, loadout, hard_open, pal.body,
                           pal.accent, opts->anim_time, pose->dash_timer > 0.0f, en_frac);

    /* Pauldrons + mount rails. */
    float sy = base_y + height * 0.66f;
    for (int side = -1; side <= 1; side += 2) {
        float reach = (float)side > 0.0f ? 1.12f : 1.08f;
        float h_adj = (float)side > 0.0f ? 0.06f : 0.0f;
        float pw = (float)side > 0.0f ? arm_vis.pauldron_w : arm_vis.pauldron_w * 0.88f;
        float ph = (float)side > 0.0f ? arm_vis.pauldron_h : arm_vis.pauldron_h * 0.80f;
        Vector3 pauldron = {cx + sx * radius * reach, sy + radius * h_adj, cz + sz * radius * reach};
        md_mech_draw_box(pauldron, radius * pw, radius * ph, radius * 0.66f, pal.body,
                         Fade(pal.rim, 0.90f));
        float open_rot = (side < 0 ? -1.0f : 1.0f) * hard_open * 0.35f;
        Vector3 rail = {pauldron.x + sx * radius * (0.40f + open_rot), base_y + height * 0.54f,
                        pauldron.z + sz * radius * (0.40f + open_rot)};
        DrawCube(rail, radius * arm_vis.rail_bulk, radius * arm_vis.rail_bulk * 0.9f,
                 radius * arm_vis.rail_len, Fade(pal.rim, 0.80f));
    }

    int active_hp = loadout->active_hardpoint;
    if (active_hp < 0 || active_hp >= MD_LOADOUT_HP_COUNT) {
        active_hp = MD_LOADOUT_HP_LEFT;
    }
    MdPartId weapons[2] = {loadout->slot[MD_PART_SLOT_WEAPON_LEFT],
                           loadout->slot[MD_PART_SLOT_WEAPON_RIGHT]};
    bool attacking = pose->attack != NULL && pose->attack->phase == MD_PHASE_ACTIVE;

    for (int hand = 0; hand < 2; ++hand) {
        bool left = (hand == 0);
        bool active = (hand == active_hp);
        MdMechMountXform mx;
        md_mech_mount_xform(loadout->slot[MD_PART_SLOT_ARMS], left, radius, height, cx, cz, base_y,
                            fx, fz, sx, sz, active, !active, hard_open, &mx);
        int wpn = md_mech_weapon_from_part(weapons[hand]);
        float alpha = active ? 1.0f : 0.55f;
        bool hand_attacking = attacking && active;
        md_mech_draw_weapon_shape(wpn, &mx, radius, fx, fz, sx, sz, pal.rim, pal.accent, alpha,
                                  hand_attacking);
    }

    if (opts->awakening_stage >= 1) {
        DrawCube((Vector3){cx - fx * radius * 0.38f, base_y + height * 0.58f,
                           cz - fz * radius * 0.38f},
                 radius * 0.58f, radius * 0.74f, radius * 0.24f, Fade(pal.body, 0.88f));
    }
    if (opts->awakening_stage >= 2) {
        DrawCube((Vector3){cx, base_y + height * 0.96f, cz}, radius * 0.48f, radius * 0.24f,
                 radius * 0.48f, Fade(pal.rim, 0.55f));
    }
    if (opts->awakening_stage >= 3) {
        DrawCubeWires(torso, radius * core_vis.torso_w * 1.16f, torso_h * 1.10f,
                      radius * core_vis.torso_d * 1.12f, Fade(pal.accent, 0.45f));
    }

    DrawCircle3D((Vector3){cx, base_y + 0.07f, cz}, radius * 1.15f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(BLACK, 0.45f));

    if (pose->blocking) {
        Vector3 disc = {cx + fx * (radius * 1.55f), torso_y + radius * 0.15f,
                        cz + fz * (radius * 1.55f)};
        float boost = (md_mech_weapon_from_part(weapons[active_hp]) == MD_WEAPON_MERCURY_SHIELD)
                          ? 1.15f
                          : 1.0f;
        DrawCube(disc, radius * 0.15f * boost, radius * 1.1f * boost, radius * 1.1f * boost,
                 Fade(MD_COL_STEEL, 0.55f));
        DrawCubeWires(disc, radius * 0.15f * boost, radius * 1.1f * boost, radius * 1.1f * boost,
                      Fade(MD_COL_RIM, 0.80f));
    }
}

void md_mech_render_preview(const MdMechLoadout *loadout, const MdDerivedStats *stats,
                            float preview_yaw, float anim_time, bool ember_team)
{
    if (loadout == NULL || stats == NULL) {
        return;
    }
    MdMechDrawPose pose;
    memset(&pose, 0, sizeof(pose));
    pose.position = (Vector3){0.0f, 0.0f, 0.0f};
    pose.facing_yaw = preview_yaw;
    pose.radius = 0.62f;
    pose.ember_team = ember_team;
    pose.en_current = stats->en_capacity;
    pose.en_max = stats->en_capacity > 1.0f ? stats->en_capacity : 100.0f;

    MdMechDrawOpts opts;
    md_mech_draw_opts_default(&opts);
    opts.anim_time = anim_time;
    opts.awakening_stage = 0;

    /* Inspection turntable pad. */
    DrawCircle3D((Vector3){0.0f, 0.03f, 0.0f}, 1.55f, (Vector3){1.0f, 0.0f, 0.0f}, 90.0f,
                 Fade(MD_COL_STEEL, 0.28f));
    DrawCube((Vector3){0.0f, 0.02f, 0.0f}, 2.8f, 0.04f, 2.8f, Fade(MD_COL_MUD, 0.55f));

    md_mech_render_draw(loadout, stats, &pose, &opts);
}

void md_mech_render_fighter_ex(const MdFighter *f, int awakening_stage, float plating_pulse,
                               bool reduce_flash, float cold_copy, float hard_swap_open,
                               bool hard_swap_active)
{
    if (f == NULL) {
        return;
    }
    MdMechLoadout loadout;
    MdDerivedStats stats;
    if (f->loadout_applied) {
        loadout = f->loadout;
        stats = f->derived;
    } else {
        md_loadout_default(&loadout);
        md_loadout_derive_stats(&loadout, &stats);
    }

    MdMechDrawPose pose;
    md_mech_draw_pose_from_fighter(&pose, f);
    MdMechDrawOpts opts;
    md_mech_draw_opts_default(&opts);
    opts.anim_time = (float)GetTime();
    opts.awakening_stage = awakening_stage;
    opts.plating_pulse = plating_pulse;
    opts.reduce_flash = reduce_flash;
    opts.cold_copy = cold_copy;
    opts.hard_swap_open = hard_swap_open;
    opts.hard_swap_active = hard_swap_active;

    md_mech_render_draw(&loadout, &stats, &pose, &opts);
}
