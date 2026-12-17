#include <stdio.h>

#include "app/app.h"
#include "app/console.h"
#include "core/text.h"
#include "io/image.h"
#include "mem/mem_stats.h"
#include "render/render.h"
#include "scene/building.h"

static const char *yes_no(bool v)
{
    return v ? "да" : "нет";
}

static void print_params(const App *app)
{
    const AppConfig *cfg = &app->cfg;
    const BuildingParams *bp = &cfg->building;
    con_section("Здание");
    con_kv("этажей x высота этажа", "%d x %.2f м", bp->floors, (double)bp->floor_h);
    con_kv("габариты (Ш x Г x В)", "%.1f x %.1f x %.1f м", (double)bp->width, (double)bp->depth,
           (double)building_total_height(bp));
    con_kv("окна фасад / торец", "%d / %d (%.2f x %.2f м)", bp->win_front, bp->win_side,
           (double)bp->win_w, (double)bp->win_h);
    con_kv("крыша", "%s, %.1f м", roof_name(bp->roof), (double)bp->roof_h);
    con_kv("вход / колонны", "%s / %d", yes_no(bp->door), bp->columns);
    if (bp->balcony_every > 0)
        con_kv("балконы / карнизы", "каждые %d эт. / %s", bp->balcony_every, yes_no(bp->cornices));
    else
        con_kv("балконы / карнизы", "нет / %s", yes_no(bp->cornices));

    con_section("Рендер");
    con_kv("режим", "%s", render_mode_name(cfg->render.mode));
    con_kv("кадр", "%dx%d, сглаживание %dx%d", app->fb.width, app->fb.height, cfg->render.aa, cfg->render.aa);
    con_kv("тени / AO / туман", "%s / %s / %s", yes_no(cfg->render.shadows), yes_no(cfg->render.ao),
           yes_no(cfg->render.fog));
    size_t nodes = scene_count(app->scene.root);
    con_kv("SDF-программа", "%u %s, %zu %s сцены", app->prog.count,
           plural_ru(app->prog.count, "инструкция", "инструкции", "инструкций"),
           nodes, plural_ru((long)nodes, "узел", "узла", "узлов"));
}

int cmd_render(App *app)
{
    AppConfig *cfg = &app->cfg;
    if (!image_format_supported(cfg->output))
        die("формат файла '%s' не поддерживается (png, bmp, ppm)", cfg->output);
    app_build_scene(app);

    con_banner("raymarching по полям расстояний на CPU · C + NASM (AVX2)");
    print_params(app);
    if (cfg->dump_program)
        sdf_prog_dump(&app->prog, stdout);

    Camera cam;
    app_camera(app, &cam, cfg->yaw);

    con_section("Отрисовка");
    cfg->render.progress = con_progress;
    size_t heap_before = mem_heap_calls();
    RenderStats st;
    render_frame(&app->prog, &cam, &cfg->render, &app->fb, &app->frame, &st);
    size_t heap_in_render = mem_heap_calls() - heap_before;
    con_progress_end();

    if (!image_write(&app->fb, cfg->output, &app->frame))
        die("не удалось записать %s", cfg->output);

    con_kv("время кадра", "%.1f мс", st.seconds * 1e3);
    con_kv("скорость", "%.2f млн лучей/с, %.1f млн SDF/с",
           (double)st.rays / st.seconds * 1e-6, (double)st.evals / st.seconds * 1e-6);
    con_kv("шагов на луч", "%.1f (попаданий %.1f%%)",
           (double)st.steps / (double)st.rays, 100.0 * (double)st.hits / (double)st.rays);

    con_section("Память");
    con_kv("арена persistent", "пик %.2f МиБ", (double)app->persistent.peak / (1 << 20));
    con_kv("арена frame", "пик %.2f МиБ", (double)app->frame.peak / (1 << 20));
    con_kv("пул узлов сцены", "%zu из %zu", app->scene.nodes.peak, app->scene.nodes.capacity);
    if (heap_in_render == 0)
        con_ok("в цикле рендера нет обращений к malloc");
    else
        con_warn("обращений к куче в рендере: %zu", heap_in_render);

    con_section("Результат");
    con_ok("изображение записано: %s%s%s", con_bold(), cfg->output, con_reset());
    if (cfg->quiet)
        printf("%s\n", cfg->output);
    return 0;
}
