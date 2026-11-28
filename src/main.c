#include <stdio.h>

#include "core/common.h"
#include "sdf/sdf_prim.h"

static float demo_scene(Vec3 p)
{
    float walls = sdf_box(p, v3(0, 3, 0), v3(4, 3, 2));
    Vec3 q = p;
    q.x = sdf_repeat(q.x, 2.0f, -1.0f, 1.0f);
    float windows = sdf_box(q, v3(0, 3, 2), v3(0.5f, 0.7f, 0.3f));
    float house = sdf_subtract(walls, windows);
    float column = sdf_cyl_y(p, v3(6, 2, 0), 0.3f, 2.0f);
    float ground = sdf_halfspace(p, v3(0, 1, 0), 0.0f);
    return sdf_union(sdf_union(house, column), ground);
}

int main(void)
{
    printf("sdfr %s — проверка скалярных SDF-примитивов\n\n", SDFR_VERSION);

    const Vec3 pts[] = {
        { 0, 3, 10 }, { 0, 3, 2.1f }, { 0, 3, 1.9f }, { 1, 3, 1.9f },
        { 6, 2, 1 }, { 20, 5, 0 }, { 0, 3, 0 },
    };
    printf("%8s %8s %8s | %10s\n", "x", "y", "z", "d");
    for (size_t i = 0; i < ARRAY_LEN(pts); i++) {
        Vec3 p = pts[i];
        printf("%8.2f %8.2f %8.2f | %10.4f\n", p.x, p.y, p.z, demo_scene(p));
    }
    return 0;
}
