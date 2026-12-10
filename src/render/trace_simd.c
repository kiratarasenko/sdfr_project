#include <string.h>

#include "render/trace.h"

static void broadcast3(Vec8x3 *v, Vec3 a)
{
    for (int i = 0; i < SIMD_WIDTH; i++) {
        v->x[i] = a.x;
        v->y[i] = a.y;
        v->z[i] = a.z;
    }
}

static void shadow_packet(const SdfProgram *prog, const Vec8x3 *pos, const Vec8x3 *n,
                          uint32_t mask, float *out, RenderStats *st)
{
    Vec8x3 ro, dir, p;
    ALIGN32 float t[SIMD_WIDTH], d[SIMD_WIDTH], bias[SIMD_WIDTH];
    for (int i = 0; i < SIMD_WIDTH; i++) {
        bias[i] = 0.02f;
        t[i] = SHADOW_START;
        out[i] = 1.0f;
    }
    vec8_ray_points(pos, n, bias, &ro);
    broadcast3(&dir, SUN_DIR);

    uint32_t active = mask;
    for (int k = 0; k < SHADOW_STEPS && active; k++) {
        vec8_ray_points(&ro, &dir, t, &p);
        sdf8_eval(prog->code, prog->count, &p, d);
        for (int i = 0; i < SIMD_WIDTH; i++) {
            if (!((active >> i) & 1u))
                continue;
            st->evals++;
            out[i] = minf(out[i], SHADOW_K * d[i] / t[i]);
            if (out[i] < 0.002f) {
                out[i] = 0.0f;
                active &= ~(1u << i);
                continue;
            }
            t[i] += clampf(d[i], 0.03f, 1.5f);
            if (t[i] >= SHADOW_MAX)
                active &= ~(1u << i);
        }
    }
    for (int i = 0; i < SIMD_WIDTH; i++)
        out[i] = saturatef(out[i]);
}

static void ao_packet(const SdfProgram *prog, const Vec8x3 *pos, const Vec8x3 *n,
                      uint32_t mask, float *out, RenderStats *st)
{
    ALIGN32 float h[SIMD_WIDTH], d[SIMD_WIDTH];
    float occ[SIMD_WIDTH] = { 0 }, w = 1.0f;
    for (int k = 0; k < AO_SAMPLES; k++) {
        float hk = 0.04f + 0.36f * (float)k / (float)(AO_SAMPLES - 1);
        for (int i = 0; i < SIMD_WIDTH; i++)
            h[i] = hk;
        Vec8x3 p;
        vec8_ray_points(pos, n, h, &p);
        sdf8_eval(prog->code, prog->count, &p, d);
        for (int i = 0; i < SIMD_WIDTH; i++)
            occ[i] += (hk - d[i]) * w;
        w *= 0.8f;
    }
    st->evals += (uint64_t)(AO_SAMPLES * __builtin_popcount(mask));
    for (int i = 0; i < SIMD_WIDTH; i++)
        out[i] = saturatef(1.0f - 1.6f * occ[i]);
}

void trace_packet(const SdfProgram *prog, Vec3 ro, const Vec8x3 *rd, uint32_t lanes,
                  const RenderSettings *s, HitInfo out[SIMD_WIDTH], RenderStats *st)
{
    Vec8x3 o, p;
    ALIGN32 float t[SIMD_WIDTH] = { 0 };
    ALIGN32 float d[SIMD_WIDTH];
    int steps[SIMD_WIDTH] = { 0 };
    broadcast3(&o, ro);

    uint32_t active = lanes, hit = 0;
    for (int k = 0; k < s->max_steps && active; k++) {
        vec8_ray_points(&o, rd, t, &p);
        sdf8_eval(prog->code, prog->count, &p, d);
        for (int i = 0; i < SIMD_WIDTH; i++)
            steps[i] += (int)((active >> i) & 1u);
        active = vec8_march_step(t, d, active, s->hit_eps, s->max_dist, &hit);
    }

    Vec8x3 pos, n;
    float shadow[SIMD_WIDTH], ao[SIMD_WIDTH];
    if (hit) {
        vec8_ray_points(&o, rd, t, &pos);
        memset(&n, 0, sizeof(n));
        ALIGN32 float h[SIMD_WIDTH];
        for (int i = 0; i < SIMD_WIDTH; i++)
            h[i] = NORMAL_H;
        for (int k = 0; k < 4; k++) {
            Vec8x3 dir, q;
            broadcast3(&dir, v3(NORMAL_K[k][0], NORMAL_K[k][1], NORMAL_K[k][2]));
            vec8_ray_points(&pos, &dir, h, &q);
            sdf8_eval(prog->code, prog->count, &q, d);
            vec8_madd3(&n, NORMAL_K[k], d);
        }
        vec8_normalize(&n);

        if (s->shadows)
            shadow_packet(prog, &pos, &n, hit, shadow, st);
        if (s->ao)
            ao_packet(prog, &pos, &n, hit, ao, st);
    }

    for (int i = 0; i < SIMD_WIDTH; i++) {
        if (!((lanes >> i) & 1u))
            continue;
        HitInfo *h = &out[i];
        h->hit = (hit >> i) & 1u;
        h->t = t[i];
        h->steps = steps[i];
        st->steps += (uint64_t)steps[i];
        st->evals += (uint64_t)steps[i];
        if (h->hit) {
            h->pos = v3(pos.x[i], pos.y[i], pos.z[i]);
            h->n = v3(n.x[i], n.y[i], n.z[i]);
            sdf_eval_mat(prog, h->pos, &h->mat);
            st->evals += 5;
            st->hits++;
            h->shadow = s->shadows ? shadow[i] : 1.0f;
            h->ao = s->ao ? ao[i] : 1.0f;
        }
    }
}
