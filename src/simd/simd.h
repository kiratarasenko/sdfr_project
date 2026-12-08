#ifndef SDFR_SIMD_H
#define SDFR_SIMD_H

#include "core/common.h"
#include "sdf/sdf_prog.h"

#define SIMD_WIDTH 8

typedef struct Vec8x3 {
    ALIGN32 float x[SIMD_WIDTH];
    ALIGN32 float y[SIMD_WIDTH];
    ALIGN32 float z[SIMD_WIDTH];
} Vec8x3;

bool simd_available(void);

void     vec8_ray_points(const Vec8x3 *o, const Vec8x3 *d, const float *t, Vec8x3 *p);
void     vec8_normalize(Vec8x3 *v);
void     vec8_madd3(Vec8x3 *acc, const float k[3], const float *s);
uint32_t vec8_march_step(float *t, const float *d, uint32_t active, float eps, float tmax, uint32_t *hit);

void sdf8_eval(const SdfInstr *code, uint32_t count, const Vec8x3 *p, float *out);

#endif
