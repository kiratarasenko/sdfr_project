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
#include "scene/scene.h"

static void build_test_scene(Scene *sc)
{
    SceneNode *root = sn_group(sc, NULL, SN_UNION);
    sc->root = root;

    SceneNode *house = sn_group(sc, root, SN_SUBTRACT);
    sn_box(sc, house, MAT_WALL, v3(0, 3, 0), v3(4, 3, 2));
    SceneNode *holes = sn_repeat(sc, house, AXIS_X, 2.0f, -1, 1);
    sn_box(sc, holes, MAT_FRAME, v3(0, 3, 2), v3(0.5f, 0.7f, 0.3f));

    SceneNode *glass = sn_repeat(sc, root, AXIS_X, 2.0f, -1, 1);
    sn_box(sc, glass, MAT_GLASS, v3(0, 3, 1.82f), v3(0.5f, 0.7f, 0.03f));

    sn_box(sc, root, MAT_ROOF, v3(0, 6.1f, 0), v3(4.3f, 0.15f, 2.3f));
    sn_cyl_y(sc, root, MAT_COLUMN, v3(6, 2, 0), 0.3f, 2.0f);
    sn_sphere(sc, root, MAT_BALCONY, v3(-6, 1.5f, 1), 1.5f);
    sn_halfspace(sc, root, MAT_GROUND, v3(0, 1, 0), 0.0f);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "out.ppm";
    const char *view = argc > 2 ? argv[2] : "shaded";

    Arena persistent, scratch;
    if (!arena_init(&persistent, MIB(64), "persistent") || !arena_init(&scratch, MIB(16), "scratch"))
        die("не удалось выделить арены");

    Scene scene;
    scene_init(&scene, &persistent, 4096);
    SdfProgram prog;
    sdf_prog_init(&prog, &persistent, 1024);
    char err[256];

    for (int rebuild = 0; rebuild < 3; rebuild++) {
        scene_clear(&scene);
        build_test_scene(&scene);
    }
    if (!scene_compile(&scene, &prog, err, sizeof(err)))
        die("не удалось скомпилировать сцену: %s", err);
    printf("сцена: %zu узлов (пик пула %zu), программа: %u инструкций\n",
           scene_count(scene.root), scene.nodes.peak, prog.count);
    if (argc > 3)
        sdf_prog_dump(&prog, stdout);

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
