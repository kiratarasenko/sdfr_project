#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "core/common.h"
#include "mem/arena.h"
#include "gfx/framebuffer.h"
#include "io/image.h"
#include "render/camera.h"
#include "render/render.h"
#include "scene/scene.h"
#include "scene/building.h"

static void frame_building(Camera *cam, const BuildingParams *bp, float aspect)
{
    float h = building_total_height(bp);
    float r = 0.5f * sqrtf(bp->width * bp->width + bp->depth * bp->depth + h * h);
    float fov = 45.0f;
    camera_orbit(cam, v3(0, h * 0.42f, 0), r / sinf(radiansf(fov * 0.5f)), 35.0f, 12.0f, fov, aspect);
}

int main(int argc, char **argv)
{
    const char *out = argc > 1 ? argv[1] : "out.ppm";

    Arena persistent, scratch;
    if (!arena_init(&persistent, MIB(64), "persistent") || !arena_init(&scratch, MIB(16), "scratch"))
        die("не удалось выделить арены");

    BuildingParams bp;
    building_defaults(&bp);
    if (argc > 2)
        bp.floors = atoi(argv[2]);
    if (argc > 3) {
        if (strcmp(argv[3], "flat") == 0)
            bp.roof = ROOF_FLAT;
        else if (strcmp(argv[3], "hip") == 0)
            bp.roof = ROOF_HIP;
        else
            bp.roof = ROOF_GABLE;
    }

    char err[256];
    if (!building_validate(&bp, err, sizeof(err)))
        die("неверные параметры здания: %s", err);

    Scene scene;
    scene_init(&scene, &persistent, 4096);
    building_build(&scene, &bp);

    SdfProgram prog;
    sdf_prog_init(&prog, &persistent, 4096);
    if (!scene_compile(&scene, &prog, err, sizeof(err)))
        die("не удалось скомпилировать сцену: %s", err);

    Framebuffer fb;
    fb_init(&fb, &persistent, 800, 500);
    Camera cam;
    frame_building(&cam, &bp, (float)fb.width / (float)fb.height);

    RenderSettings rs;
    render_defaults(&rs);
    RenderStats st;
    render_frame(&prog, &cam, &rs, &fb, &scratch, &st);
    if (!image_write_ppm(&fb, out, &scratch))
        die("не удалось записать %s", out);

    printf("sdfr %s: здание %d эт., крыша %s, %zu узлов, %u инструкций; %dx%d за %.0f мс -> %s\n",
           SDFR_VERSION, bp.floors, roof_name(bp.roof), scene_count(scene.root), prog.count,
           fb.width, fb.height, st.seconds * 1e3, out);

    arena_destroy(&scratch);
    arena_destroy(&persistent);
    return 0;
}
