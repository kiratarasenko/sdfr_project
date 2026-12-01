#include "render/shade.h"
#include "scene/material.h"

typedef struct Material {
    Vec3  albedo;
    float spec;
} Material;

static const Material MATERIALS[MAT_COUNT] = {
    [MAT_NONE]    = { { 1.00f, 0.00f, 1.00f }, 0.0f },
    [MAT_GROUND]  = { { 0.42f, 0.47f, 0.36f }, 0.0f },
    [MAT_WALL]    = { { 0.86f, 0.74f, 0.60f }, 0.0f },
    [MAT_TRIM]    = { { 0.92f, 0.90f, 0.85f }, 0.0f },
    [MAT_GLASS]   = { { 0.10f, 0.16f, 0.22f }, 0.8f },
    [MAT_FRAME]   = { { 0.95f, 0.95f, 0.93f }, 0.1f },
    [MAT_ROOF]    = { { 0.55f, 0.22f, 0.18f }, 0.1f },
    [MAT_DOOR]    = { { 0.40f, 0.25f, 0.15f }, 0.2f },
    [MAT_BALCONY] = { { 0.75f, 0.76f, 0.78f }, 0.2f },
    [MAT_COLUMN]  = { { 0.93f, 0.92f, 0.88f }, 0.1f },
    [MAT_PATH]    = { { 0.55f, 0.55f, 0.53f }, 0.0f },
};

const Vec3 SUN_DIR = { 0.52999f, 0.68999f, 0.49299f };

Vec3 shade_sky(Vec3 rd)
{
    float t = saturatef(rd.y * 1.4f);
    Vec3 c = v3_mix(v3(0.85f, 0.89f, 0.95f), v3(0.32f, 0.52f, 0.86f), t);
    float sun = maxf(v3_dot(rd, SUN_DIR), 0.0f);
    float glow = sun * sun * sun * sun;
    glow *= glow;
    c = v3_madd(c, v3(1.0f, 0.85f, 0.6f), 0.25f * glow);
    if (sun > 0.9995f)
        c = v3(1.0f, 0.97f, 0.9f);
    return c;
}

static Vec3 material_albedo(uint32_t mat, Vec3 p)
{
    Vec3 a = MATERIALS[mat < MAT_COUNT ? mat : MAT_NONE].albedo;
    if (mat == MAT_GROUND) {
        int cx = (int)floorf(p.x * 0.5f), cz = (int)floorf(p.z * 0.5f);
        if ((cx + cz) & 1)
            a = v3_scale(a, 0.93f);
    }
    return a;
}

Vec3 shade_hit(const HitInfo *h, Vec3 rd)
{
    const Material *m = &MATERIALS[h->mat < MAT_COUNT ? h->mat : MAT_NONE];
    Vec3 albedo = material_albedo(h->mat, h->pos);
    Vec3 n = h->n;

    float diff = maxf(v3_dot(n, SUN_DIR), 0.0f);
    float sky = 0.5f + 0.5f * n.y;
    Vec3 light = v3_add(v3_scale(v3(1.0f, 0.93f, 0.82f), diff * 0.85f),
                        v3_scale(v3(0.55f, 0.65f, 0.85f), sky * 0.40f));
    Vec3 c = v3_mul(albedo, light);

    if (m->spec > 0.0f) {
        Vec3 r = v3_sub(rd, v3_scale(n, 2.0f * v3_dot(rd, n)));
        float fres = 0.04f + 0.96f * powf(1.0f - saturatef(-v3_dot(rd, n)), 5.0f);
        float k = m->spec * mixf(0.25f, 1.0f, fres);
        c = v3_mix(c, shade_sky(r), k);
        float hl = maxf(v3_dot(r, SUN_DIR), 0.0f);
        c = v3_madd(c, v3s(1.0f), m->spec * powf(hl, 64.0f));
    }
    return c;
}
