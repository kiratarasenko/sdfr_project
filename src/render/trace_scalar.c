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
    }
}
