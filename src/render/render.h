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

typedef enum RenderMode {
    RENDER_SCALAR = 0,
    RENDER_SIMD,
} RenderMode;

typedef void (*RenderProgressFn)(void *user, int done, int total);

typedef struct RenderSettings {
    RenderMode mode;
    RenderView view;
    int        max_steps;
    float      hit_eps;
    float      max_dist;
    bool       shadows;
    bool       ao;
    bool       fog;
    float      fog_density;
    int        aa;
    RenderProgressFn progress;
    void            *progress_user;
} RenderSettings;

typedef struct RenderStats {
    uint64_t rays;
    uint64_t steps;
    uint64_t hits;
    uint64_t evals;
    double   seconds;
} RenderStats;

void        render_defaults(RenderSettings *s);
const char *render_mode_name(RenderMode m);
void render_frame(const SdfProgram *prog, const Camera *cam, const RenderSettings *s,
                  Framebuffer *fb, Arena *scratch, RenderStats *stats);

#endif
