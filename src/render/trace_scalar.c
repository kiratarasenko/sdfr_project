#include "render/trace.h"

const float NORMAL_K[4][3] = { { 1, -1, -1 }, { -1, -1, 1 }, { -1, 1, -1 }, { 1, 1, 1 } };

static Vec3 normal_scalar(const SdfProgram *prog, Vec3 p)
{
    Vec3 n = v3s(0.0f);
    for (int i = 0; i < 4; i++) {
        Vec3 k = v3(NORMAL_K[i][0], NORMAL_K[i][1], NORMAL_K[i][2]);
        n = v3_madd(n, k, sdf_eval(prog, v3_madd(p, k, NORMAL_H)));
    }
    return v3_norm(n);
}

static float shadow_scalar(const SdfProgram *prog, Vec3 p, Vec3 n, RenderStats *st)
{
    Vec3 ro = v3_madd(p, n, 0.02f);
    float res = 1.0f, t = SHADOW_START;
    for (int i = 0; i < SHADOW_STEPS && t < SHADOW_MAX; i++) {
        float h = sdf_eval(prog, v3_madd(ro, SUN_DIR, t));
        st->evals++;
        res = minf(res, SHADOW_K * h / t);
        if (res < 0.002f)
            return 0.0f;
        t += clampf(h, 0.03f, 1.5f);
    }
    return saturatef(res);
}

static float ao_scalar(const SdfProgram *prog, Vec3 p, Vec3 n, RenderStats *st)
{
    float occ = 0.0f, w = 1.0f;
    for (int i = 0; i < AO_SAMPLES; i++) {
        float h = 0.04f + 0.36f * (float)i / (float)(AO_SAMPLES - 1);
        float d = sdf_eval(prog, v3_madd(p, n, h));
        occ += (h - d) * w;
        w *= 0.8f;
    }
    st->evals += AO_SAMPLES;
    return saturatef(1.0f - 1.6f * occ);
}

void trace_scalar(const SdfProgram *prog, Vec3 ro, Vec3 rd, const RenderSettings *s,
                  HitInfo *out, RenderStats *st)
{
    float t = 0.0f;
    int steps = 0;
    bool hit = false;
    while (steps < s->max_steps) {
        float d = sdf_eval(prog, v3_madd(ro, rd, t));
        steps++;
        if (d < s->hit_eps * t) {
            hit = true;
            break;
        }
        t += d;
        if (t > s->max_dist)
            break;
    }

    out->hit = hit;
    out->t = t;
    out->steps = steps;
    st->steps += (uint64_t)steps;
    st->evals += (uint64_t)steps;
    if (hit) {
        out->pos = v3_madd(ro, rd, t);
        out->n = normal_scalar(prog, out->pos);
        sdf_eval_mat(prog, out->pos, &out->mat);
        st->evals += 5;
        st->hits++;
        out->shadow = s->shadows ? shadow_scalar(prog, out->pos, out->n, st) : 1.0f;
        out->ao = s->ao ? ao_scalar(prog, out->pos, out->n, st) : 1.0f;
    }
}
