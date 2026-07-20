#ifndef MIRROR_DUEL_MATH_UTIL_H
#define MIRROR_DUEL_MATH_UTIL_H

#include "raylib.h"

#include <math.h>

static inline Vector2 md_v2(float x, float y)
{
    return (Vector2){x, y};
}

static inline Vector3 md_v3(float x, float y, float z)
{
    return (Vector3){x, y, z};
}

static inline Vector2 md_v2_add(Vector2 a, Vector2 b)
{
    return (Vector2){a.x + b.x, a.y + b.y};
}

static inline Vector2 md_v2_scale(Vector2 v, float s)
{
    return (Vector2){v.x * s, v.y * s};
}

static inline float md_v2_len(Vector2 v)
{
    return sqrtf(v.x * v.x + v.y * v.y);
}

/* Returns zero vector if length is near zero. */
static inline Vector2 md_v2_normalize(Vector2 v)
{
    float len = md_v2_len(v);
    if (len < 1e-6f) {
        return (Vector2){0.0f, 0.0f};
    }
    return md_v2_scale(v, 1.0f / len);
}

/* Clamp length to max_len (preserves direction). */
static inline Vector2 md_v2_clamp_len(Vector2 v, float max_len)
{
    float len = md_v2_len(v);
    if (len > max_len && len > 1e-6f) {
        return md_v2_scale(v, max_len / len);
    }
    return v;
}

static inline Vector3 md_v3_add(Vector3 a, Vector3 b)
{
    return (Vector3){a.x + b.x, a.y + b.y, a.z + b.z};
}

static inline Vector3 md_v3_scale(Vector3 v, float s)
{
    return (Vector3){v.x * s, v.y * s, v.z * s};
}

static inline float md_v3_len_xz(Vector3 v)
{
    return sqrtf(v.x * v.x + v.z * v.z);
}

#endif /* MIRROR_DUEL_MATH_UTIL_H */
