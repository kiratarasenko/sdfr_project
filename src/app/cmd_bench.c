#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "app/app.h"
#include "app/console.h"
#include "core/rng.h"
#include "core/text.h"
#include "core/timer.h"
#include "io/image.h"
#include "mem/mem_stats.h"
#include "render/render.h"
#include "scene/building.h"
#include "simd/simd.h"

#define MAX_RUNS     64
#define MICRO_POINTS (1 << 16)
#define MICRO_REPEAT 20

typedef struct Timing {
    double min, median, mean;
} Timing;

static Timing summarize(double *v, int n)
{
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && v[j - 1] > v[j]; j--) {
            double tmp = v[j];
            v[j] = v[j - 1];
            v[j - 1] = tmp;
        }
    Timing t = { v[0], 0, 0 };
    t.median = (n & 1) ? v[n / 2] : 0.5 * (v[n / 2 - 1] + v[n / 2]);
    for (int i = 0; i < n; i++)
        t.mean += v[i];
    t.mean /= n;
    return t;
}

static void cpu_name(char *buf, size_t len)
{
    snprintf(buf, len, "неизвестный CPU");
    FILE *f = fopen("/proc/cpuinfo", "r");
    if (!f)
        return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (!strncmp(line, "model name", 10)) {
            char *c = strchr(line, ':');
            if (c) {
                c += 2;
                c[strcspn(c, "\n")] = 0;
                snprintf(buf, len, "%s", c);
            }
            break;
        }
    }
    fclose(f);
}

typedef struct MicroResult {
    double ns_scalar;
    double ns_simd;
    float  max_diff;
} MicroResult;

static MicroResult micro_bench(App *app)
{
    const BuildingParams *bp = &app->cfg.building;
    size_t mark = arena_mark(&app->frame);
    int packets = MICRO_POINTS / SIMD_WIDTH;
    Vec8x3 *pts = arena_alloc(&app->frame, sizeof(Vec8x3) * (size_t)packets, 64);
    float *out_s = arena_alloc(&app->frame, sizeof(float) * MICRO_POINTS, 64);
    float *out_v = arena_alloc(&app->frame, sizeof(float) * MICRO_POINTS, 64);

    uint32_t seed = 4242;
    float ex = bp->width * 0.5f + 3.0f, ez = bp->depth * 0.5f + 3.0f;
    float ey = building_total_height(bp) + 1.0f;
    for (int k = 0; k < packets; k++)
        for (int i = 0; i < SIMD_WIDTH; i++) {
            pts[k].x[i] = rng_float(&seed, -ex, ex);
            pts[k].y[i] = rng_float(&seed, 0.0f, ey);
            pts[k].z[i] = rng_float(&seed, -ez, ez);
        }

    double ts[MICRO_REPEAT], tv[MICRO_REPEAT];
    for (int r = 0; r < MICRO_REPEAT; r++) {
        double t0 = time_now();
        for (int k = 0; k < packets; k++)
            for (int i = 0; i < SIMD_WIDTH; i++)
                out_s[k * SIMD_WIDTH + i] = sdf_eval(&app->prog, v3(pts[k].x[i], pts[k].y[i], pts[k].z[i]));
        double t1 = time_now();
        for (int k = 0; k < packets; k++)
            sdf8_eval(app->prog.code, app->prog.count, &pts[k], out_v + k * SIMD_WIDTH);
        double t2 = time_now();
        ts[r] = t1 - t0;
        tv[r] = t2 - t1;
    }

    MicroResult m = { 0 };
    m.ns_scalar = summarize(ts, MICRO_REPEAT).median * 1e9 / MICRO_POINTS;
    m.ns_simd = summarize(tv, MICRO_REPEAT).median * 1e9 / MICRO_POINTS;
    for (int i = 0; i < MICRO_POINTS; i++)
        m.max_diff = fmaxf(m.max_diff, sdf_compare_err(out_s[i], out_v[i]));
    arena_reset_to(&app->frame, mark);
    return m;
}

typedef struct ImageDiff {
    int    max_diff;
    double over2_pct;
    double psnr;
} ImageDiff;

static ImageDiff compare_images(const Framebuffer *a, const Framebuffer *b, Framebuffer *diff)
{
    ImageDiff r = { 0, 0, 0 };
    double se = 0.0;
    size_t over = 0, n = (size_t)a->width * (size_t)a->height;
    for (size_t i = 0; i < n; i++) {
        uint32_t ca = a->pixels[i], cb = b->pixels[i];
        int m = 0;
        uint32_t packed = 0xFF000000u;
        for (int sh = 16; sh >= 0; sh -= 8) {
            int d = abs((int)((ca >> sh) & 0xFF) - (int)((cb >> sh) & 0xFF));
            se += (double)d * d;
            if (d > m)
                m = d;
            int v = d * 16 > 255 ? 255 : d * 16;
            packed |= (uint32_t)v << sh;
        }
        diff->pixels[i] = packed;
        if (m > r.max_diff)
            r.max_diff = m;
        over += m > 2;
    }
    double mse = se / (double)(n * 3);
    r.psnr = mse > 0 ? 10.0 * log10(255.0 * 255.0 / mse) : INFINITY;
    r.over2_pct = 100.0 * (double)over / (double)n;
    return r;
}

static Timing bench_mode(App *app, RenderMode mode, Framebuffer *fb, const Camera *cam,
                         RenderStats *last)
{
    RenderSettings rs = app->cfg.render;
    rs.mode = mode;
    double times[MAX_RUNS];
    int runs = app->cfg.runs;
    for (int r = 0; r < runs; r++) {
        render_frame(&app->prog, cam, &rs, fb, &app->frame, last);
        times[r] = last->seconds;
        if (!app->cfg.quiet) {
            printf("\r  ");
            fput_padded(stdout, render_mode_name(mode), 16);
            printf(" прогон %d/%d: %8.1f мс", r + 1, runs, times[r] * 1e3);
            fflush(stdout);
        }
    }
    if (!app->cfg.quiet)
        printf("\n");
    return summarize(times, runs);
}

static void csv_check_writable(const char *path)
{
    FILE *f = fopen(path, "a");
    if (!f)
        die("не удалось открыть %s для записи результатов бенчмарка", path);
    fclose(f);
}

static bool append_csv(const App *app, const char *cpu, const MicroResult *m,
                       const Timing *ts, const Timing *tv, const ImageDiff *diff)
{
    const char *path = app->cfg.csv;
    struct stat st;
    bool fresh = stat(path, &st) != 0 || st.st_size == 0;
    FILE *f = fopen(path, "a");
    if (!f)
        return false;
    if (fresh)
        fprintf(f, "date,cpu,width,height,floors,roof,instructions,runs,"
                   "scalar_median_ms,simd_median_ms,frame_speedup,"
                   "sdf_ns_scalar,sdf_ns_simd,sdf_speedup,max_pixel_diff,psnr\n");
    char date[32];
    time_t now = time(NULL);
    strftime(date, sizeof(date), "%Y-%m-%d %H:%M", localtime(&now));
    fprintf(f, "%s,\"%s\",%d,%d,%d,%s,%u,%d,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%d,%.1f\n",
            date, cpu, app->fb.width, app->fb.height, app->cfg.building.floors,
            roof_name(app->cfg.building.roof), app->prog.count, app->cfg.runs,
            ts->median * 1e3, tv->median * 1e3, ts->median / tv->median,
            m->ns_scalar, m->ns_simd, m->ns_scalar / m->ns_simd, diff->max_diff, diff->psnr);
    return fclose(f) == 0;
}

int cmd_bench(App *app)
{
    AppConfig *cfg = &app->cfg;
    if (!simd_available())
        die("для бенчмарка нужен процессор с AVX2 и FMA");
    if (cfg->runs < 1 || cfg->runs > MAX_RUNS)
        die("число прогонов должно быть от 1 до %d", MAX_RUNS);
    if (cfg->csv)
        csv_check_writable(cfg->csv);

    app_build_scene(app);
    char cpu[128];
    cpu_name(cpu, sizeof(cpu));

    con_banner("бенчмарк: C-скаляр против ASM-SIMD");
    printf("  процессор:   %s\n", cpu);
    printf("  кадр:        %dx%d, прогонов: %d\n", app->fb.width, app->fb.height, cfg->runs);
    printf("  сцена:       %d эт., крыша %s, %u %s SDF\n\n",
           cfg->building.floors, roof_name(cfg->building.roof), app->prog.count,
           plural_ru(app->prog.count, "инструкция", "инструкции", "инструкций"));

    MicroResult m = micro_bench(app);
    printf("%s1) Вычисление поля расстояний (%d случайных точек):%s\n", con_bold(), MICRO_POINTS, con_reset());
    printf("  C-скаляр:    %8.1f нс/точка\n", m.ns_scalar);
    printf("  ASM-SIMD:    %8.1f нс/точка\n", m.ns_simd);
    printf("  ускорение:   %8.2fx, макс. расхождение %.2e\n\n", m.ns_scalar / m.ns_simd, (double)m.max_diff);

    Framebuffer fb_v, fb_d;
    fb_init(&fb_v, &app->persistent, app->fb.width, app->fb.height);
    fb_init(&fb_d, &app->persistent, app->fb.width, app->fb.height);
    Camera cam;
    app_camera(app, &cam, cfg->yaw);

    printf("%s2) Полный кадр:%s\n", con_bold(), con_reset());
    size_t heap_before = mem_heap_calls();
    RenderStats ss, sv;
    Timing ts = bench_mode(app, RENDER_SCALAR, &app->fb, &cam, &ss);
    Timing tv = bench_mode(app, RENDER_SIMD, &fb_v, &cam, &sv);
    size_t heap_calls = mem_heap_calls() - heap_before;

    double mrays_s = (double)ss.rays / ts.median * 1e-6, mrays_v = (double)sv.rays / tv.median * 1e-6;
    printf("  режим           мин, мс    медиана    среднее   Млучей/с\n");
    printf("  C-скаляр     %10.1f %10.1f %10.1f %10.2f\n", ts.min * 1e3, ts.median * 1e3, ts.mean * 1e3, mrays_s);
    printf("  ASM-SIMD     %10.1f %10.1f %10.1f %10.2f\n", tv.min * 1e3, tv.median * 1e3, tv.mean * 1e3, mrays_v);
    printf("  ускорение кадра (по медиане): %s%.2fx%s\n", con_green(), ts.median / tv.median, con_reset());
    printf("  вычислений SDF на кадр: %.2f млн, шагов на луч: %.1f\n\n",
           (double)sv.evals * 1e-6, (double)sv.steps / (double)sv.rays);

    ImageDiff diff = compare_images(&app->fb, &fb_v, &fb_d);
    printf("%s3) Сверка изображений C и ASM:%s\n", con_bold(), con_reset());
    printf("  макс. разница канала: %d из 255, пикселей с разницей > 2: %.3f%%, PSNR: %.1f дБ\n",
           diff.max_diff, diff.over2_pct, diff.psnr);
    const char *verdict = diff.max_diff <= 2 ? "совпадают"
                        : diff.psnr >= 40.0 ? "визуально совпадают (PSNR >= 40 дБ)"
                        : "РАСХОЖДЕНИЕ";
    printf("  результат: %s\n", verdict);
    if (diff.max_diff > 2 && cfg->building.bound)
        printf("  примечание: BOUND пропускает пустоту в C по каждой точке, а в ASM по целому пакету,\n"
               "  поэтому тени и силуэты чуть отличаются; с --no-bound кадры совпадают почти точно\n");
    printf("\n");

    printf("%s4) Память:%s\n", con_bold(), con_reset());
    printf("  обращений к куче во время всех рендеров: %zu\n", heap_calls);
    printf("  арена persistent: пик %.2f МиБ, арена frame: пик %.2f МиБ\n",
           (double)app->persistent.peak / (1 << 20), (double)app->frame.peak / (1 << 20));
    printf("  пул узлов сцены: %zu из %zu\n", app->scene.nodes.peak, app->scene.nodes.capacity);

    if (cfg->save_images) {
        image_write(&app->fb, "bench_scalar.png", &app->frame);
        image_write(&fb_v, "bench_simd.png", &app->frame);
        image_write(&fb_d, "bench_diff.png", &app->frame);
        printf("\nизображения: bench_scalar.png, bench_simd.png, bench_diff.png (разница x16)\n");
    }
    if (cfg->csv) {
        if (!append_csv(app, cpu, &m, &ts, &tv, &diff))
            die("не удалось записать результаты в %s", cfg->csv);
        printf("результаты добавлены в %s\n", cfg->csv);
    }
    return 0;
}
