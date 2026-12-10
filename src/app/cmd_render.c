#include <stdio.h>

#include "app/app.h"
#include "io/image.h"
#include "mem/mem_stats.h"
#include "render/render.h"

int cmd_render(App *app)
{
    const AppConfig *cfg = &app->cfg;
    if (!image_format_supported(cfg->output))
        die("формат файла '%s' не поддерживается (png, bmp, ppm)", cfg->output);
    app_build_scene(app);
    if (cfg->dump_program)
        sdf_prog_dump(&app->prog, stdout);

    Camera cam;
    app_camera(app, &cam, cfg->yaw);

    size_t heap_before = mem_heap_calls();
    RenderStats st;
    render_frame(&app->prog, &cam, &cfg->render, &app->fb, &app->frame, &st);
    size_t heap_in_render = mem_heap_calls() - heap_before;

    if (!image_write(&app->fb, cfg->output, &app->frame))
        die("не удалось записать %s", cfg->output);

    if (!cfg->quiet) {
        printf("сцена: %zu узлов, %u инструкций SDF\n", scene_count(app->scene.root), app->prog.count);
        printf("кадр %dx%d [%s]: %.1f мс, %.1f шагов на луч, обращений к куче в рендере: %zu\n",
               app->fb.width, app->fb.height, render_mode_name(cfg->render.mode), st.seconds * 1e3,
               (double)st.steps / (double)st.rays, heap_in_render);
        printf("записано: %s\n", cfg->output);
    }
    return 0;
}
