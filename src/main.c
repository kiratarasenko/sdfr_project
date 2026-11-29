#include <stdio.h>

#include "core/common.h"
#include "mem/arena.h"
#include "sdf/sdf_prog.h"

int main(void)
{
    printf("sdfr %s — SDF-программа и скалярный интерпретатор\n\n", SDFR_VERSION);

    Arena arena;
    if (!arena_init(&arena, MIB(16), "persistent"))
        die("не удалось выделить арену");

    SdfProgram prog;
    sdf_prog_init(&prog, &arena, 256);

    sdf_emit_box(&prog, 1, v3(0, 3, 0), v3(4, 3, 2));
    sdf_emit_op(&prog, SDF_OP_PUSH_P);
    sdf_emit_repeat(&prog, AXIS_X, 2.0f, -1, 1);
    sdf_emit_box(&prog, 2, v3(0, 3, 2), v3(0.5f, 0.7f, 0.3f));
    sdf_emit_op(&prog, SDF_OP_POP_P);
    sdf_emit_op(&prog, SDF_OP_SUBTRACT);
    sdf_emit_cyl_y(&prog, 3, v3(6, 2, 0), 0.3f, 2.0f);
    sdf_emit_op(&prog, SDF_OP_UNION);
    sdf_emit_halfspace(&prog, 4, v3(0, 1, 0), 0.0f);
    sdf_emit_op(&prog, SDF_OP_UNION);

    char err[256];
    if (!sdf_prog_validate(&prog, err, sizeof(err)))
        die("программа некорректна: %s", err);
    sdf_prog_dump(&prog, stdout);

    const Vec3 pts[] = { { 0, 3, 10 }, { 0, 3, 2.1f }, { 1, 3, 1.9f }, { 6, 2, 1 }, { 0, 3, 0 } };
    printf("\n%8s %8s %8s | %10s %4s\n", "x", "y", "z", "d", "mat");
    for (size_t i = 0; i < ARRAY_LEN(pts); i++) {
        uint32_t mat;
        float d = sdf_eval_mat(&prog, pts[i], &mat);
        printf("%8.2f %8.2f %8.2f | %10.4f %4u\n", pts[i].x, pts[i].y, pts[i].z, d, mat);
    }

    arena_destroy(&arena);
    return 0;
}
