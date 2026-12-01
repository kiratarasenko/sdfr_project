#include <stdio.h>
#include <string.h>

#include "core/common.h"
#include "mem/arena.h"
#include "gfx/framebuffer.h"
#include "io/image.h"
#include "render/camera.h"
#include "render/render.h"
#include "sdf/sdf_prog.h"
#include "scene/material.h"

static void build_test_scene(SdfProgram *prog)
{
    sdf_emit_box(prog, MAT_WALL, v3(0, 3, 0), v3(4, 3, 2));
    sdf_emit_op(prog, SDF_OP_PUSH_P);
    sdf_emit_repeat(prog, AXIS_X, 2.0f, -1, 1);
    sdf_emit_box(prog, MAT_FRAME, v3(0, 3, 2), v3(0.5f, 0.7f, 0.3f));
    sdf_emit_op(prog, SDF_OP_POP_P);
    sdf_emit_op(prog, SDF_OP_SUBTRACT);
    sdf_emit_op(prog, SDF_OP_PUSH_P);
    sdf_emit_repeat(prog, AXIS_X, 2.0f, -1, 1);
    sdf_emit_box(prog, MAT_GLASS, v3(0, 3, 1.82f), v3(0.5f, 0.7f, 0.03f));
    sdf_emit_op(prog, SDF_OP_POP_P);
    sdf_emit_op(prog, SDF_OP_UNION);
    sdf_emit_box(prog, MAT_ROOF, v3(0, 6.1f, 0), v3(4.3f, 0.15f, 2.3f));
    sdf_emit_op(prog, SDF_OP_UNION);
    sdf_emit_cyl_y(prog, MAT_COLUMN, v3(6, 2, 0), 0.3f, 2.0f);
    sdf_emit_op(prog, SDF_OP_UNION);
    sdf_emit_sphere(prog, MAT_BALCONY, v3(-6, 1.5f, 1), 1.5f);
    sdf_emit_op(prog, SDF_OP_UNION);
    sdf_emit_halfspace(prog, MAT_GROUND, v3(0, 1, 0), 0.0f);
    sdf_emit_op(prog, SDF_OP_UNION);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "out.ppm";
    const char *view = argc > 2 ? argv[2] : "shaded";

    Arena persistent, scratch;
    if (!arena_init(&persistent, MIB(64), "persistent") || !arena_init(&scratch, MIB(16), "scratch"))
        die("не удалось выделить арены");

    SdfProgram prog;
    sdf_prog_init(&prog, &persistent, 256);
    build_test_scene(&prog);
    char err[256];
    if (!sdf_prog_validate(&prog, err, sizeof(err)))
        die("программа некорректна: %s", err);

    Framebuffer fb;
    fb_init(&fb, &persistent, 640, 360);

    Camera cam;
    camera_orbit(&cam, v3(0, 2.5f, 0), 18.0f, 25.0f, 15.0f, 50.0f,
                 (float)fb.width / (float)fb.height);

    RenderSettings rs;
    render_defaults(&rs);
    if (strcmp(view, "steps") == 0)
        rs.view = VIEW_STEPS;
    else if (strcmp(view, "depth") == 0)
        rs.view = VIEW_DEPTH;

    RenderStats st;
    render_frame(&prog, &cam, &rs, &fb, &scratch, &st);
    if (!image_write_ppm(&fb, out, &scratch))
        die("не удалось записать %s", out);

    printf("sdfr %s: %dx%d за %.1f мс, %.2f шага/луч, попаданий %.1f%% -> %s\n",
           SDFR_VERSION, fb.width, fb.height, st.seconds * 1e3,
           (double)st.steps / (double)st.rays, 100.0 * (double)st.hits / (double)st.rays, out);

    arena_destroy(&scratch);
    arena_destroy(&persistent);
    return 0;
}
