#ifndef SDFR_SDF_PRIM_H
#define SDFR_SDF_PRIM_H

#include "math/vec3.h"

static inline float sdf_box(Vec3 p, Vec3 c, Vec3 h)
{
    float qx = fabsf(p.x - c.x) - h.x;
    float qy = fabsf(p.y - c.y) - h.y;
    float qz = fabsf(p.z - c.z) - h.z;
    float ox = maxf(qx, 0.0f), oy = maxf(qy, 0.0f), oz = maxf(qz, 0.0f);
    float outside = sqrtf(ox * ox + oy * oy + oz * oz);
    float inside = minf(maxf(qx, maxf(qy, qz)), 0.0f);
    return outside + inside;
}

static inline float sdf_sphere(Vec3 p, Vec3 c, float r)
{
    return v3_len(v3_sub(p, c)) - r;
}

static inline float sdf_cyl_y(Vec3 p, Vec3 c, float r, float h)
{
    float dx = p.x - c.x, dz = p.z - c.z;
    float rad = sqrtf(dx * dx + dz * dz) - r;
    float dy = fabsf(p.y - c.y) - h;
    float inside = minf(maxf(rad, dy), 0.0f);
    float ox = maxf(rad, 0.0f), oy = maxf(dy, 0.0f);
    return inside + sqrtf(ox * ox + oy * oy);
}

static inline float sdf_halfspace(Vec3 p, Vec3 n, float d)
{
    return p.x * n.x + p.y * n.y + p.z * n.z - d;
}

static inline float sdf_union(float a, float b)     { return minf(a, b); }
static inline float sdf_intersect(float a, float b) { return maxf(a, b); }
static inline float sdf_subtract(float a, float b)  { return maxf(a, -b); }

static inline float sdf_repeat(float x, float spacing, float lo, float hi)
{
    float idx = floorf(x / spacing + 0.5f);
    idx = clampf(idx, lo, hi);
    return x - spacing * idx;
}

static inline float sdf_mirror(float x)
{
    return fabsf(x);
}

#endif
