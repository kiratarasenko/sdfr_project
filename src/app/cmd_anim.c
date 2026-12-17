#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>

#include "app/app.h"
#include "app/console.h"
#include "core/timer.h"
#include "io/image.h"
#include "mem/mem_stats.h"
#include "scene/building.h"

static bool valid_pattern(const char *p)
{
    const char *pct = strchr(p, '%');
    if (!pct || strchr(pct + 1, '%'))
        return false;
    const char *c = pct + 1;
    while (*c >= '0' && *c <= '9')
        c++;
    return *c == 'd' && c - (pct + 1) <= 2;
}

static bool make_dirs(const char *pattern)
{
    char path[512];
    snprintf(path, sizeof(path), "%s", pattern);
    char *slash = strrchr(path, '/');
    if (!slash)
        return true;
    *slash = 0;
    for (char *p = path + 1; *p; p++) {
        if (*p == '/') {
            *p = 0;
            if (mkdir(path, 0755) != 0 && errno != EEXIST)
                return false;
            *p = '/';
        }
    }
    return mkdir(path, 0755) == 0 || errno == EEXIST;
}

int cmd_anim(App *app)
{
    AppConfig *cfg = &app->cfg;
    const char *pattern = cfg->output;
    if (!strchr(pattern, '%'))
        pattern = "frames/frame_%04d.png";
    if (!valid_pattern(pattern))
        die("шаблон имени кадров должен содержать ровно один %%d (ширина номера не больше 99), "
            "например frames/frame_%%04d.png");
    if (!image_format_supported(pattern))
        die("формат кадров не поддерживается (png, bmp, ppm)");
    if (cfg->frames < 1 || cfg->frames > 10000)
        die("число кадров должно быть от 1 до 10000");
    if (!make_dirs(pattern))
        die("не удалось создать каталог для '%s'", pattern);

    int target_floors = cfg->building.floors;
    con_banner(cfg->anim == ANIM_GROW ? "анимация: здание растёт по этажам" : "анимация: облёт камеры");
    con_kv("кадров", "%d, %dx%d", cfg->frames, app->fb.width, app->fb.height);
    con_kv("файлы", "%s", pattern);

    size_t heap_before = mem_heap_calls();
    double t0 = time_now(), render_time = 0.0;
    int built_floors = -1;
    for (int f = 0; f < cfg->frames; f++) {
        float u = cfg->frames > 1 ? (float)f / (float)(cfg->frames - 1) : 0.0f;
        if (cfg->anim == ANIM_GROW) {
            int floors = 1 + (int)(u * (float)(target_floors - 1) + 0.5f);
            if (floors != built_floors) {
                cfg->building.floors = floors;
                app_build_scene(app);
                built_floors = floors;
            }
        } else if (built_floors < 0) {
            app_build_scene(app);
            built_floors = target_floors;
        }

        if (cfg->anim == ANIM_GROW)
            cfg->building.floors = target_floors;
        Camera cam;
        app_camera(app, &cam, cfg->yaw + 360.0f * (float)f / (float)cfg->frames);
        cfg->building.floors = built_floors;

        RenderStats st;
        render_frame(&app->prog, &cam, &cfg->render, &app->fb, &app->frame, &st);
        render_time += st.seconds;

        char name[512];
        snprintf(name, sizeof(name), pattern, f);
        if (!image_write(&app->fb, name, &app->frame))
            die("не удалось записать %s", name);
        con_progress(NULL, f + 1, cfg->frames);
    }
    con_progress_end();
    size_t heap_calls = mem_heap_calls() - heap_before;

    double total = time_now() - t0;
    con_section("Итог");
    con_kv("время", "%.1f с всего, рендер %.1f с (%.1f кадр/с)", total, render_time,
           (double)cfg->frames / render_time);
    con_kv("пик пула узлов", "%zu из %zu", app->scene.nodes.peak, app->scene.nodes.capacity);
    con_kv("обращений к куче", "%zu", heap_calls);
    con_ok("кадры записаны");

    printf("\nСобрать видео (нужен ffmpeg):\n  ffmpeg -y -framerate %d -i %s -c:v libx264 -pix_fmt yuv420p demo.mp4\n",
           cfg->fps, pattern);
    return 0;
}
