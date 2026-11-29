#include <stdio.h>
#include <string.h>

#include "core/common.h"
#include "mem/arena.h"
#include "gfx/framebuffer.h"
#include "io/image.h"
#include "render/camera.h"
#include "render/render.h"
#include "sdf/sdf_prog.h"

static void build_test_scene(SdfProgram *prog)
{
    sdf_emit_box(prog, 1, v3(0, 3, 0), v3(4, 3, 2));
    sdf_emit_op(prog, SDF_OP_PUSH_P);
    sdf_emit_repeat(prog, AXIS_X, 2.0f, -1, 1);
    sdf_emit_box(prog, 2, v3(0, 3, 2), v3(0.5f, 0.7f, 0.3f));
    sdf_emit_op(prog, SDF_OP_POP_P);
    sdf_emit_op(prog, SDF_OP_SUBTRACT);
    sdf_emit_cyl_y(prog, 3, v3(6, 2, 0), 0.3f, 2.0f);
    sdf_emit_op(prog, SDF_OP_UNION);
    sdf_emit_sphere(prog, 3, v3(-6, 1.5f, 1), 1.5f);
    sdf_emit_op(prog, SDF_OP_UNION);
    sdf_emit_halfspace(prog, 4, v3(0, 1, 0), 0.0f);
    sdf_emit_op(prog, SDF_OP_UNION);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "out.ppm";
    bool depth = argc > 2 && strcmp(argv[2], "depth") == 0;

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
    rs.view = depth ? VIEW_DEPTH : VIEW_STEPS;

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
