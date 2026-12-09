#ifndef SDFR_TRACE_H
#define SDFR_TRACE_H

#include "render/render.h"
#include "render/shade.h"
#include "simd/simd.h"

#define NORMAL_H 0.002f

extern const float NORMAL_K[4][3];

void trace_scalar(const SdfProgram *prog, Vec3 ro, Vec3 rd, const RenderSettings *s,
                  HitInfo *out, RenderStats *st);

void trace_packet(const SdfProgram *prog, Vec3 ro, const Vec8x3 *rd, uint32_t lanes,
                  const RenderSettings *s, HitInfo out[SIMD_WIDTH], RenderStats *st);

#endif
