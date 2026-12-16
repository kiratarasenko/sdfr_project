#ifndef SDFR_SHADE_H
#define SDFR_SHADE_H

#include "core/common.h"
#include "math/vec3.h"

typedef struct HitInfo {
    bool     hit;
    float    t;
    Vec3     pos;
    Vec3     n;
    uint32_t mat;
    int      steps;
    float    shadow;
    float    ao;
} HitInfo;

extern const Vec3 SUN_DIR;

Vec3 shade_sky(Vec3 rd);
Vec3 shade_hit(const HitInfo *h, Vec3 rd);
Vec3 shade_fog(Vec3 c, Vec3 rd, float t, float density);
Vec3 shade_finish(Vec3 linear);

#endif
