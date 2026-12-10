#ifndef SDFR_TRACE_H
#define SDFR_TRACE_H

#include "render/render.h"
#include "render/shade.h"
#include "simd/simd.h"

#define NORMAL_H      0.002f
#define SHADOW_STEPS  64
#define SHADOW_START  0.03f
#define SHADOW_MAX    60.0f
#define SHADOW_K      12.0f
#define AO_SAMPLES    5

extern const float NORMAL_K[4][3];

void trace_scalar(const SdfProgram *prog, Vec3 ro, Vec3 rd, const RenderSettings *s,
                  HitInfo *out, RenderStats *st);

void trace_packet(const SdfProgram *prog, Vec3 ro, const Vec8x3 *rd, uint32_t lanes,
                  const RenderSettings *s, HitInfo out[SIMD_WIDTH], RenderStats *st);

#endif
