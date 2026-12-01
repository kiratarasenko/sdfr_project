#include "render/render.h"
#include "core/timer.h"
#include "render/shade.h"

void render_defaults(RenderSettings *s)
{
    s->view = VIEW_SHADED;
    s->max_steps = 160;
    s->hit_eps = 0.0005f;
    s->max_dist = 200.0f;
}

typedef struct MarchResult {
    float t;
    int   steps;
    bool  hit;
} MarchResult;

static MarchResult march_scalar(const SdfProgram *prog, Vec3 ro, Vec3 rd, const RenderSettings *s)
{
    MarchResult r = { 0.0f, 0, false };
    for (r.steps = 0; r.steps < s->max_steps; r.steps++) {
        float d = sdf_eval(prog, v3_madd(ro, rd, r.t));
        if (d < s->hit_eps * r.t) {
            r.hit = true;
            break;
        }
        r.t += d;
        if (r.t > s->max_dist)
            break;
    }
    return r;
}

#define NORMAL_H 0.002f

static Vec3 normal_scalar(const SdfProgram *prog, Vec3 p)
{
    static const Vec3 K[4] = { { 1, -1, -1 }, { -1, -1, 1 }, { -1, 1, -1 }, { 1, 1, 1 } };
    Vec3 n = v3s(0.0f);
    for (int i = 0; i < 4; i++)
        n = v3_madd(n, K[i], sdf_eval(prog, v3_madd(p, K[i], NORMAL_H)));
    return v3_norm(n);
}

static Vec3 heat(float x)
{
    x = saturatef(x);
    return v3(saturatef(x * 3.0f), saturatef(x * 3.0f - 1.0f), saturatef(x * 3.0f - 2.0f));
}

void render_frame(const SdfProgram *prog, const Camera *cam, const RenderSettings *s,
                  Framebuffer *fb, Arena *scratch, RenderStats *stats)
{
    UNUSED(scratch);
    double t0 = time_now();
    RenderStats st = { 0 };
    float inv_w = 1.0f / (float)fb->width, inv_h = 1.0f / (float)fb->height;

    for (int y = 0; y < fb->height; y++) {
        float sy = 1.0f - 2.0f * ((float)y + 0.5f) * inv_h;
        for (int x = 0; x < fb->width; x++) {
            float sx = 2.0f * ((float)x + 0.5f) * inv_w - 1.0f;
            Vec3 rd = camera_ray(cam, sx, sy);
            MarchResult m = march_scalar(prog, cam->pos, rd, s);
            st.rays++;
            st.steps += (uint64_t)m.steps;
            st.hits += m.hit;

            Vec3 c;
            if (s->view == VIEW_SHADED) {
                if (m.hit) {
                    HitInfo h = { .hit = true, .t = m.t };
                    h.pos = v3_madd(cam->pos, rd, m.t);
                    h.n = normal_scalar(prog, h.pos);
                    sdf_eval_mat(prog, h.pos, &h.mat);
                    c = shade_hit(&h, rd);
                } else {
                    c = shade_sky(rd);
                }
            } else if (s->view == VIEW_DEPTH)
                c = m.hit ? v3s(1.0f - saturatef(m.t / 60.0f)) : v3s(0.0f);
            else
                c = heat((float)m.steps / (float)s->max_steps * 2.0f);
            fb_put(fb, x, y, rgb_pack(c));
        }
    }

    st.seconds = time_now() - t0;
    if (stats)
        *stats = st;
}
