#include "render/render.h"
#include "core/timer.h"
#include "render/shade.h"
#include "render/trace.h"

void render_defaults(RenderSettings *s)
{
    s->mode = RENDER_SIMD;
    s->view = VIEW_SHADED;
    s->max_steps = 160;
    s->hit_eps = 0.0005f;
    s->max_dist = 200.0f;
}

const char *render_mode_name(RenderMode m)
{
    return m == RENDER_SIMD ? "ASM-SIMD (AVX2)" : "C-скаляр";
}

static Vec3 heat(float x)
{
    x = saturatef(x);
    return v3(saturatef(x * 3.0f), saturatef(x * 3.0f - 1.0f), saturatef(x * 3.0f - 2.0f));
}

static Vec3 pixel_color(const HitInfo *h, Vec3 rd, const RenderSettings *s)
{
    switch (s->view) {
    case VIEW_STEPS:
        return heat((float)h->steps / (float)s->max_steps * 2.0f);
    case VIEW_DEPTH:
        return h->hit ? v3s(1.0f - saturatef(h->t / 80.0f)) : v3s(0.0f);
    case VIEW_SHADED:
    default:
        return h->hit ? shade_hit(h, rd) : shade_sky(rd);
    }
}

void render_frame(const SdfProgram *prog, const Camera *cam, const RenderSettings *s,
                  Framebuffer *fb, Arena *scratch, RenderStats *stats)
{
    UNUSED(scratch);
    if (s->mode == RENDER_SIMD && !simd_available())
        die("режим SIMD требует процессор с AVX2 и FMA (используйте --mode scalar)");

    double t0 = time_now();
    RenderStats st = { 0 };
    float inv_w = 1.0f / (float)fb->width, inv_h = 1.0f / (float)fb->height;

    for (int y = 0; y < fb->height; y++) {
        float sy = 1.0f - 2.0f * ((float)y + 0.5f) * inv_h;
        for (int x0 = 0; x0 < fb->width; x0 += SIMD_WIDTH) {
            int n = fb->width - x0 < SIMD_WIDTH ? fb->width - x0 : SIMD_WIDTH;
            Vec8x3 rd;
            Vec3 dirs[SIMD_WIDTH];
            for (int i = 0; i < SIMD_WIDTH; i++) {
                int x = x0 + (i < n ? i : n - 1);
                float sx = 2.0f * ((float)x + 0.5f) * inv_w - 1.0f;
                dirs[i] = camera_ray(cam, sx, sy);
                rd.x[i] = dirs[i].x;
                rd.y[i] = dirs[i].y;
                rd.z[i] = dirs[i].z;
            }

            HitInfo hits[SIMD_WIDTH];
            if (s->mode == RENDER_SIMD) {
                trace_packet(prog, cam->pos, &rd, (1u << n) - 1u, s, hits, &st);
            } else {
                for (int i = 0; i < n; i++)
                    trace_scalar(prog, cam->pos, dirs[i], s, &hits[i], &st);
            }

            for (int i = 0; i < n; i++)
                fb_put(fb, x0 + i, y, rgb_pack(pixel_color(&hits[i], dirs[i], s)));
            st.rays += (uint64_t)n;
        }
    }

    st.seconds = time_now() - t0;
    if (stats)
        *stats = st;
}
