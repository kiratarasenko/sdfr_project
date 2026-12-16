#include "render/shade.h"
#include "scene/material.h"

typedef struct Material {
    Vec3  albedo;
    float spec;
} Material;

static const Material MATERIALS[MAT_COUNT] = {
    [MAT_NONE]    = { { 1.00f, 0.00f, 1.00f }, 0.0f },
    [MAT_GROUND]  = { { 0.36f, 0.43f, 0.30f }, 0.0f },
    [MAT_WALL]    = { { 0.84f, 0.68f, 0.52f }, 0.0f },
    [MAT_TRIM]    = { { 0.92f, 0.90f, 0.85f }, 0.0f },
    [MAT_GLASS]   = { { 0.10f, 0.16f, 0.22f }, 0.8f },
    [MAT_FRAME]   = { { 0.95f, 0.95f, 0.93f }, 0.1f },
    [MAT_ROOF]    = { { 0.55f, 0.22f, 0.18f }, 0.1f },
    [MAT_DOOR]    = { { 0.40f, 0.25f, 0.15f }, 0.2f },
    [MAT_BALCONY] = { { 0.75f, 0.76f, 0.78f }, 0.2f },
    [MAT_COLUMN]  = { { 0.93f, 0.92f, 0.88f }, 0.1f },
    [MAT_PATH]    = { { 0.55f, 0.55f, 0.53f }, 0.0f },
};

const Vec3 SUN_DIR = { -0.54986f, 0.61985f, 0.55986f };

static const Vec3 SUN_COLOR    = { 2.10f, 1.90f, 1.62f };
static const Vec3 SKY_LIGHT    = { 0.22f, 0.31f, 0.50f };
static const Vec3 BOUNCE_LIGHT = { 0.14f, 0.12f, 0.10f };

static inline Vec3 srgb_to_linear(Vec3 c)
{
    return v3(powf(c.x, 2.2f), powf(c.y, 2.2f), powf(c.z, 2.2f));
}

static const Vec3 *linear_albedo(void)
{
    static Vec3 table[MAT_COUNT];
    static bool ready;
    if (!ready) {
        for (int i = 0; i < MAT_COUNT; i++)
            table[i] = srgb_to_linear(MATERIALS[i].albedo);
        ready = true;
    }
    return table;
}

Vec3 shade_sky(Vec3 rd)
{
    float t = saturatef(rd.y * 1.4f);
    Vec3 c = v3_mix(v3(0.66f, 0.74f, 0.86f), v3(0.10f, 0.25f, 0.62f), sqrtf(t));
    float sun = maxf(v3_dot(rd, SUN_DIR), 0.0f);
    float glow = powf(sun, 24.0f);
    c = v3_madd(c, v3(1.0f, 0.75f, 0.45f), 0.35f * glow);
    if (sun > 0.9995f)
        c = v3(12.0f, 11.0f, 9.5f);
    return c;
}

static Vec3 material_albedo(uint32_t mat, Vec3 p)
{
    Vec3 a = linear_albedo()[mat < MAT_COUNT ? mat : MAT_NONE];
    if (mat == MAT_GROUND) {
        int cx = (int)floorf(p.x * 0.5f), cz = (int)floorf(p.z * 0.5f);
        if ((cx + cz) & 1)
            a = v3_scale(a, 0.86f);
    } else if (mat == MAT_WALL) {
        float row = p.y * 4.0f - floorf(p.y * 4.0f);
        if (row < 0.08f)
            a = v3_scale(a, 0.82f);
    }
    return a;
}

Vec3 shade_hit(const HitInfo *h, Vec3 rd)
{
    const Material *m = &MATERIALS[h->mat < MAT_COUNT ? h->mat : MAT_NONE];
    Vec3 albedo = material_albedo(h->mat, h->pos);
    Vec3 n = h->n;

    float diff = maxf(v3_dot(n, SUN_DIR), 0.0f) * h->shadow;
    float sky = (0.5f + 0.5f * n.y) * h->ao;
    Vec3 back_dir = v3_norm(v3(-SUN_DIR.x, 0.0f, -SUN_DIR.z));
    float back = saturatef(v3_dot(n, back_dir) * 0.5f + 0.5f) * h->ao;

    Vec3 light = v3_scale(SUN_COLOR, diff);
    light = v3_add(light, v3_scale(SKY_LIGHT, sky));
    light = v3_add(light, v3_scale(BOUNCE_LIGHT, back));
    Vec3 c = v3_mul(albedo, light);

    if (m->spec > 0.0f) {
        Vec3 r = v3_sub(rd, v3_scale(n, 2.0f * v3_dot(rd, n)));
        float fres = 0.04f + 0.96f * powf(1.0f - saturatef(-v3_dot(rd, n)), 5.0f);
        float k = m->spec * mixf(0.2f, 1.0f, fres);
        Vec3 refl = r.y < 0.0f ? v3(0.05f, 0.06f, 0.05f) : shade_sky(r);
        c = v3_mix(c, v3_scale(refl, h->ao), k);
        float hl = powf(maxf(v3_dot(r, SUN_DIR), 0.0f), 80.0f);
        c = v3_madd(c, SUN_COLOR, m->spec * hl * h->shadow);
    }
    return c;
}

Vec3 shade_fog(Vec3 c, Vec3 rd, float t, float density)
{
    float f = 1.0f - expf(-t * density);
    Vec3 horizon = shade_sky(v3_norm(v3(rd.x, 0.02f, rd.z)));
    return v3_mix(c, horizon, f);
}

static float aces(float x)
{
    return saturatef((x * (2.51f * x + 0.03f)) / (x * (2.43f * x + 0.59f) + 0.14f));
}

Vec3 shade_finish(Vec3 c)
{
    const float exposure = 0.75f;
    c = v3_scale(c, exposure);
    c = v3(aces(c.x), aces(c.y), aces(c.z));
    return v3(powf(c.x, 1.0f / 2.2f), powf(c.y, 1.0f / 2.2f), powf(c.z, 1.0f / 2.2f));
}
