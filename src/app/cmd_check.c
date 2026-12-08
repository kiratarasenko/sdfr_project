#include <stdio.h>

#include "app/app.h"
#include "scene/building.h"
#include "core/rng.h"
#include "math/vec3.h"
#include "simd/simd.h"

#define CHECK_ITERS 20000

typedef struct CheckResult {
    const char *name;
    float       max_err;
    float       tolerance;
} CheckResult;

static int utf8_len(const char *s)
{
    int n = 0;
    for (; *s; s++)
        n += ((unsigned char)*s & 0xC0) != 0x80;
    return n;
}

static bool report(const CheckResult *r)
{
    bool ok = r->max_err <= r->tolerance;
    int pad = 28 - utf8_len(r->name);
    printf("  %s%*s макс. погрешность %.2e (допуск %.0e)  %s\n",
           r->name, pad > 0 ? pad : 0, "", (double)r->max_err, (double)r->tolerance, ok ? "OK" : "ОШИБКА");
    return ok;
}

static void fill(uint32_t *seed, Vec8x3 *v, float lo, float hi)
{
    for (int i = 0; i < SIMD_WIDTH; i++) {
        v->x[i] = rng_float(seed, lo, hi);
        v->y[i] = rng_float(seed, lo, hi);
        v->z[i] = rng_float(seed, lo, hi);
    }
}

static float err3(const Vec8x3 *v, int i, Vec3 ref)
{
    return maxf(fabsf(v->x[i] - ref.x), maxf(fabsf(v->y[i] - ref.y), fabsf(v->z[i] - ref.z)));
}

static bool check_vec8(void)
{
    uint32_t seed = 12345;
    CheckResult ray = { "vec8_ray_points", 0, 1e-4f };
    CheckResult nrm = { "vec8_normalize", 0, 1e-6f };
    CheckResult madd = { "vec8_madd3", 0, 1e-4f };
    CheckResult step = { "vec8_march_step", 0, 0.0f };

    for (int it = 0; it < CHECK_ITERS; it++) {
        Vec8x3 o, d, p, n, acc;
        ALIGN32 float t[SIMD_WIDTH], dist[SIMD_WIDTH], t2[SIMD_WIDTH];
        fill(&seed, &o, -50, 50);
        fill(&seed, &d, -1, 1);
        for (int i = 0; i < SIMD_WIDTH; i++) {
            t[i] = rng_float(&seed, 0, 100);
            dist[i] = rng_float(&seed, -0.01f, 5.0f);
        }

        vec8_ray_points(&o, &d, t, &p);
        n = d;
        vec8_normalize(&n);
        acc = o;
        float k[3] = { rng_float(&seed, -1, 1), rng_float(&seed, -1, 1), rng_float(&seed, -1, 1) };
        vec8_madd3(&acc, k, dist);

        uint32_t active = rng_next(&seed) & 0xFF, hit = 0;
        for (int i = 0; i < SIMD_WIDTH; i++)
            t2[i] = t[i];
        uint32_t next = vec8_march_step(t2, dist, active, 0.01f, 101.0f, &hit);

        for (int i = 0; i < SIMD_WIDTH; i++) {
            Vec3 vo = v3(o.x[i], o.y[i], o.z[i]), vd = v3(d.x[i], d.y[i], d.z[i]);
            ray.max_err = maxf(ray.max_err, err3(&p, i, v3_madd(vo, vd, t[i])));
            nrm.max_err = maxf(nrm.max_err, err3(&n, i, v3_norm(vd)));
            madd.max_err = maxf(madd.max_err, err3(&acc, i, v3_madd(vo, v3(k[0], k[1], k[2]), dist[i])));

            uint32_t bit = 1u << i;
            bool ref_hit = false, ref_active = false;
            float ref_t = t[i];
            if (active & bit) {
                if (dist[i] < 0.01f * t[i]) {
                    ref_hit = true;
                } else {
                    ref_t = t[i] + dist[i];
                    ref_active = ref_t <= 101.0f;
                }
            }
            bool bad = ref_hit != !!(hit & bit) || ref_active != !!(next & bit) || ref_t != t2[i];
            if (bad)
                step.max_err = 1.0f;
        }
    }

    bool ok = true;
    ok &= report(&ray);
    ok &= report(&nrm);
    ok &= report(&madd);
    ok &= report(&step);
    return ok;
}

static bool check_program(const char *name, const SdfProgram *prog, Vec3 lo, Vec3 hi)
{
    uint32_t seed = 777;
    CheckResult r = { name, 0, 1e-3f };
    for (int it = 0; it < CHECK_ITERS; it++) {
        Vec8x3 p;
        ALIGN32 float d[SIMD_WIDTH];
        for (int i = 0; i < SIMD_WIDTH; i++) {
            p.x[i] = rng_float(&seed, lo.x, hi.x);
            p.y[i] = rng_float(&seed, lo.y, hi.y);
            p.z[i] = rng_float(&seed, lo.z, hi.z);
        }
        sdf8_eval(prog->code, prog->count, &p, d);
        for (int i = 0; i < SIMD_WIDTH; i++) {
            float ref = sdf_eval(prog, v3(p.x[i], p.y[i], p.z[i]));
            r.max_err = maxf(r.max_err, fabsf(ref - d[i]));
        }
    }
    return report(&r);
}

static void build_primitive_test(SdfProgram *prog)
{
    sdf_prog_clear(prog);
    sdf_emit_box(prog, 1, v3(0, 2, 0), v3(3, 2, 1.5f));
    sdf_emit_sphere(prog, 2, v3(2, 3, 1), 1.2f);
    sdf_emit_op(prog, SDF_OP_SUBTRACT);
    sdf_emit_box(prog, 3, v3(-1, 1, 0), v3(1, 3, 1));
    sdf_emit_sphere(prog, 3, v3(-1, 2, 0), 1.6f);
    sdf_emit_op(prog, SDF_OP_INTERSECT);
    sdf_emit_op(prog, SDF_OP_UNION);
    sdf_emit_halfspace(prog, 4, v3(0.1f, 1, 0.05f), 0.0f);
    sdf_emit_op(prog, SDF_OP_UNION);
}

int cmd_check(App *app)
{
    printf("Самопроверка SIMD-модуля (AVX2+FMA) против скалярного C\n");
    if (!simd_available()) {
        printf("  процессор не поддерживает AVX2/FMA — проверка пропущена\n");
        return 1;
    }
    bool ok = check_vec8();

    char err[256];
    build_primitive_test(&app->prog);
    if (!sdf_prog_validate(&app->prog, err, sizeof(err)))
        die("тестовая программа некорректна: %s", err);
    ok &= check_program("sdf8_eval: примитивы", &app->prog, v3(-8, -1, -8), v3(8, 8, 8));

    static const RoofType roofs[] = { ROOF_FLAT, ROOF_GABLE, ROOF_HIP };
    for (size_t i = 0; i < ARRAY_LEN(roofs); i++) {
        app->cfg.building.roof = roofs[i];
        app_build_scene(app);
        const BuildingParams *bp = &app->cfg.building;
        float h = building_total_height(bp) + 2.0f;
        Vec3 ext = v3(bp->width * 0.5f + 4.0f, h, bp->depth * 0.5f + 4.0f);
        char name[64];
        snprintf(name, sizeof(name), "sdf8_eval: здание (%s)", roof_name(roofs[i]));
        ok &= check_program(name, &app->prog, v3(-ext.x, -1.0f, -ext.z), ext);
    }
    printf("%s\n", ok ? "Все проверки пройдены." : "Есть расхождения!");
    return ok ? 0 : 1;
}
