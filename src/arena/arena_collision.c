#include "arena/arena_collision.h"

#include "arena/living_floor.h"

#include <math.h>

#ifndef MD_PI
#define MD_PI 3.14159265358979323846f
#endif

static float md_arena_dist2(float ax, float az, float bx, float bz)
{
    float dx = ax - bx;
    float dz = az - bz;
    return dx * dx + dz * dz;
}

static bool md_arena_on_spawn_pad(const MdArenaDef *def, float x, float z)
{
    float r = def->spawn_pad_radius;
    if (r < 0.1f) {
        return false;
    }
    float rr = r * r;
    if (md_arena_dist2(x, z, def->spawn_player.x, def->spawn_player.z) <= rr) {
        return true;
    }
    if (md_arena_dist2(x, z, def->spawn_rival.x, def->spawn_rival.z) <= rr) {
        return true;
    }
    return false;
}

static bool md_arena_in_any_hole(const MdArenaDef *def, float x, float z)
{
    float widen = md_arena_livingfloor_widen(def);
    for (int i = 0; i < def->hole_count; ++i) {
        const MdArenaHole *h = &def->holes[i];
        float r = h->radius;
        /* Living Floor: Crown's well grows from its lip outward. */
        if (widen > 0.0f && h->cx == 0.0f && h->cz == 0.0f) {
            r += widen;
        }
        if (md_arena_dist2(x, z, h->cx, h->cz) <= r * r) {
            return true;
        }
    }
    /* Living Floor: Classic's fresh tear. */
    MdArenaHole extra;
    if (md_arena_livingfloor_extra_hole(def, &extra)) {
        if (md_arena_dist2(x, z, extra.cx, extra.cz) <= extra.radius * extra.radius) {
            return true;
        }
    }
    return false;
}

static bool md_arena_on_any_bridge(const MdArenaDef *def, float x, float z)
{
    for (int i = 0; i < def->bridge_count; ++i) {
        const MdArenaBridge *b = &def->bridges[i];
        float dx = b->bx - b->ax;
        float dz = b->bz - b->az;
        float len2 = dx * dx + dz * dz;
        if (len2 < 1e-6f) {
            continue;
        }
        float t = ((x - b->ax) * dx + (z - b->az) * dz) / len2;
        if (t < 0.0f) {
            t = 0.0f;
        } else if (t > 1.0f) {
            t = 1.0f;
        }
        float px = b->ax + t * dx;
        float pz = b->az + t * dz;
        float hw = b->half_width;
        if (md_arena_dist2(x, z, px, pz) <= hw * hw) {
            return true;
        }
    }
    return false;
}

bool md_arena_is_walkable(const MdArenaDef *def, float x, float z)
{
    if (def == NULL) {
        return true;
    }
    if (md_arena_on_spawn_pad(def, x, z)) {
        return true;
    }

    float horiz = sqrtf(x * x + z * z);
    float outer = def->outer_radius;

    switch (def->floor) {
    case MD_FLOOR_BRIDGES:
        return md_arena_on_any_bridge(def, x, z);
    case MD_FLOOR_DISK_HOLE:
        if (horiz > outer) {
            return false;
        }
        return !md_arena_in_any_hole(def, x, z);
    case MD_FLOOR_DISK:
        /* Open disk: def holes are empty, but a Living Floor tear must
         * bite (behavior-identical while dormant). */
        if (horiz > outer) {
            return false;
        }
        return !md_arena_in_any_hole(def, x, z);
    case MD_FLOOR_WALLED_DISK:
        /* Sealed rim, but holes still drink (Eclipse Well). */
        if (horiz > outer) {
            return false;
        }
        return !md_arena_in_any_hole(def, x, z);
    default:
        return horiz <= outer;
    }
}

bool md_arena_should_fall(const MdArenaDef *def, float x, float z)
{
    if (def == NULL) {
        float horiz = sqrtf(x * x + z * z);
        return horiz > (MD_ARENA_RADIUS - 0.35f);
    }

    if (md_arena_on_spawn_pad(def, x, z)) {
        return false;
    }

    float horiz = sqrtf(x * x + z * z);
    float margin = def->rim_margin > 0.0f ? def->rim_margin : 0.35f;
    float limit = def->outer_radius - margin;

    switch (def->floor) {
    case MD_FLOOR_BRIDGES:
        return !md_arena_on_any_bridge(def, x, z);
    case MD_FLOOR_DISK_HOLE:
        if (md_arena_in_any_hole(def, x, z)) {
            return true;
        }
        if (def->rim_lethal && horiz > limit) {
            return true;
        }
        return false;
    case MD_FLOOR_WALLED_DISK:
        /* Sealed rim, but holes still drink (Eclipse Well). */
        if (md_arena_in_any_hole(def, x, z)) {
            return true;
        }
        if (def->rim_lethal && horiz > limit) {
            return true;
        }
        return false;
    case MD_FLOOR_DISK:
        /* Same rule as walkable: only a Living Floor tear opens here. */
        if (md_arena_in_any_hole(def, x, z)) {
            return true;
        }
        if (def->rim_lethal && horiz > limit) {
            return true;
        }
        return false;
    default:
        if (def->rim_lethal && horiz > limit) {
            return true;
        }
        return false;
    }
}

void md_arena_resolve_walls(const MdArenaDef *def, float *x, float *z, float *vx, float *vz,
                            float fighter_radius)
{
    if (def == NULL || x == NULL || z == NULL) {
        return;
    }

    for (int i = 0; i < def->wall_count; ++i) {
        const MdArenaWallSeg *w = &def->walls[i];
        float dx = w->bx - w->ax;
        float dz = w->bz - w->az;
        float len2 = dx * dx + dz * dz;
        if (len2 < 1e-6f) {
            continue;
        }
        float t = ((*x - w->ax) * dx + (*z - w->az) * dz) / len2;
        if (t < 0.0f) {
            t = 0.0f;
        } else if (t > 1.0f) {
            t = 1.0f;
        }
        float px = w->ax + t * dx;
        float pz = w->az + t * dz;
        float ex = *x - px;
        float ez = *z - pz;
        float dist = sqrtf(ex * ex + ez * ez);
        float thick = w->thickness + fighter_radius;
        if (thick < 0.2f) {
            thick = 0.2f;
        }
        if (dist < thick && dist > 1e-5f) {
            float nx = ex / dist;
            float nz = ez / dist;
            float push = thick - dist;
            *x += nx * push;
            *z += nz * push;
            if (vx != NULL && vz != NULL) {
                float into = (*vx) * (-nx) + (*vz) * (-nz);
                if (into > 0.0f) {
                    *vx += into * nx;
                    *vz += into * nz;
                }
            }
        } else if (dist <= 1e-5f) {
            /* Degenerate: nudge toward arena center. */
            *x *= 0.99f;
            *z *= 0.99f;
        }
    }

    /* Circular outer wall for walled disks (Cage): clamp after segments so
     * rim buttresses cannot eject a fighter past the iron rim. */
    if (def->floor == MD_FLOOR_WALLED_DISK) {
        float horiz = sqrtf((*x) * (*x) + (*z) * (*z));
        float max_r = def->outer_radius - fighter_radius;
        if (max_r < 1.0f) {
            max_r = 1.0f;
        }
        if (horiz > max_r && horiz > 1e-4f) {
            float s = max_r / horiz;
            *x *= s;
            *z *= s;
            if (vx != NULL && vz != NULL) {
                float nx = *x / max_r;
                float nz = *z / max_r;
                float outward = (*vx) * nx + (*vz) * nz;
                if (outward > 0.0f) {
                    *vx -= outward * nx;
                    *vz -= outward * nz;
                }
            }
        }
    }
}

Vector3 md_arena_spawn(const MdArenaDef *def, MdFighterId who)
{
    if (def == NULL) {
        if (who == MD_FIGHTER_PLAYER) {
            return (Vector3){-5.0f, 0.0f, 0.0f};
        }
        return (Vector3){5.0f, 0.0f, 0.0f};
    }
    return (who == MD_FIGHTER_PLAYER) ? def->spawn_player : def->spawn_rival;
}

float md_arena_spawn_facing(const MdArenaDef *def, MdFighterId who)
{
    if (def == NULL) {
        return (who == MD_FIGHTER_PLAYER) ? 0.0f : MD_PI;
    }
    return (who == MD_FIGHTER_PLAYER) ? def->facing_player : def->facing_rival;
}
