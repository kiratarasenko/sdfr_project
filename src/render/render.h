#ifndef SDFR_RENDER_H
#define SDFR_RENDER_H

#include "core/common.h"
#include "gfx/framebuffer.h"
#include "mem/arena.h"
#include "render/camera.h"
#include "sdf/sdf_prog.h"

typedef enum RenderView {
    VIEW_SHADED = 0,
    VIEW_STEPS,
    VIEW_DEPTH,
} RenderView;

typedef struct RenderSettings {
    RenderView view;
    int        max_steps;
    float      hit_eps;
    float      max_dist;
} RenderSettings;

typedef struct RenderStats {
    uint64_t rays;
    uint64_t steps;
    uint64_t hits;
    double   seconds;
} RenderStats;

void render_defaults(RenderSettings *s);
void render_frame(const SdfProgram *prog, const Camera *cam, const RenderSettings *s,
                  Framebuffer *fb, Arena *scratch, RenderStats *stats);

#endif
