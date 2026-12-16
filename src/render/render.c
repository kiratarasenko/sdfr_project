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
    s->shadows = true;
    s->ao = true;
    s->fog = true;
    s->fog_density = 0.0025f;
    s->aa = 1;
    s->progress = NULL;
    s->progress_user = NULL;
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
        if (!h->hit)
            return shade_sky(rd);
        Vec3 c = shade_hit(h, rd);
        return s->fog ? shade_fog(c, rd, h->t, s->fog_density) : c;
    }
}

static void render_pass(const SdfProgram *prog, const Camera *cam, const RenderSettings *s,
                        int width, int height, float jx, float jy, Vec3 *accum, RenderStats *st,
                        int pass, int passes)
{
    float inv_w = 1.0f / (float)width, inv_h = 1.0f / (float)height;

    for (int y = 0; y < height; y++) {
        float sy = 1.0f - 2.0f * ((float)y + 0.5f + jy) * inv_h;
        Vec3 *row = accum + (size_t)y * (size_t)width;
        for (int x0 = 0; x0 < width; x0 += SIMD_WIDTH) {
            int n = width - x0 < SIMD_WIDTH ? width - x0 : SIMD_WIDTH;
            Vec8x3 rd;
            Vec3 dirs[SIMD_WIDTH];
            for (int i = 0; i < SIMD_WIDTH; i++) {
                int x = x0 + (i < n ? i : n - 1);
                float sx = 2.0f * ((float)x + 0.5f + jx) * inv_w - 1.0f;
                dirs[i] = camera_ray(cam, sx, sy);
                rd.x[i] = dirs[i].x;
                rd.y[i] = dirs[i].y;
                rd.z[i] = dirs[i].z;
            }

            HitInfo hits[SIMD_WIDTH];
            if (s->mode == RENDER_SIMD) {
                trace_packet(prog, cam->pos, &rd, (1u << n) - 1u, s, hits, st);
            } else {
                for (int i = 0; i < n; i++)
                    trace_scalar(prog, cam->pos, dirs[i], s, &hits[i], st);
            }

            for (int i = 0; i < n; i++)
                row[x0 + i] = v3_add(row[x0 + i], pixel_color(&hits[i], dirs[i], s));
            st->rays += (uint64_t)n;
        }
        if (s->progress && (y & 7) == 7)
            s->progress(s->progress_user, pass * height + y + 1, passes * height);
    }
}

void render_frame(const SdfProgram *prog, const Camera *cam, const RenderSettings *s,
                  Framebuffer *fb, Arena *scratch, RenderStats *stats)
{
    if (s->mode == RENDER_SIMD && !simd_available())
        die("режим SIMD требует процессор с AVX2 и FMA (используйте --mode scalar)");

    double t0 = time_now();
    RenderStats st = { 0 };
    size_t npix = (size_t)fb->width * (size_t)fb->height;
    size_t mark = arena_mark(scratch);
    Vec3 *accum = arena_alloc_zero(scratch, sizeof(Vec3) * npix, 64);

    int aa = s->aa < 1 ? 1 : s->aa;
    for (int sy = 0; sy < aa; sy++)
        for (int sx = 0; sx < aa; sx++) {
            float jx = ((float)sx + 0.5f) / (float)aa - 0.5f;
            float jy = ((float)sy + 0.5f) / (float)aa - 0.5f;
            render_pass(prog, cam, s, fb->width, fb->height, jx, jy, accum, &st, sy * aa + sx, aa * aa);
        }

    float inv = 1.0f / (float)(aa * aa);
    for (size_t i = 0; i < npix; i++) {
        Vec3 c = v3_scale(accum[i], inv);
        if (s->view == VIEW_SHADED)
            c = shade_finish(c);
        fb->pixels[i] = rgb_pack(c);
    }

    arena_reset_to(scratch, mark);
    st.seconds = time_now() - t0;
    if (stats)
        *stats = st;
}
