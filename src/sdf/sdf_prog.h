#ifndef SDFR_SDF_PROG_H
#define SDFR_SDF_PROG_H

#include <stdio.h>

#include "core/common.h"
#include "mem/arena.h"
#include "math/vec3.h"

#define SDF_MAX_DSTACK 32
#define SDF_MAX_PSTACK 8
#define SDF_MAX_BOUNDS 8
#define SDF_BOUND_MARGIN 1.0f

typedef enum SdfOp {
    SDF_OP_BOX = 0,
    SDF_OP_SPHERE,
    SDF_OP_CYL_Y,
    SDF_OP_HALFSPACE,
    SDF_OP_UNION,
    SDF_OP_INTERSECT,
    SDF_OP_SUBTRACT,
    SDF_OP_PUSH_P,
    SDF_OP_POP_P,
    SDF_OP_TRANSLATE,
    SDF_OP_MIRROR_X,
    SDF_OP_MIRROR_Y,
    SDF_OP_MIRROR_Z,
    SDF_OP_REPEAT_X,
    SDF_OP_REPEAT_Y,
    SDF_OP_REPEAT_Z,
    SDF_OP_BOUND,
    SDF_OP_COUNT
} SdfOp;

typedef enum Axis { AXIS_X = 0, AXIS_Y = 1, AXIS_Z = 2 } Axis;

typedef struct SdfInstr {
    uint32_t op;
    uint32_t mat;
    float    a[6];
} SdfInstr;

_Static_assert(sizeof(SdfInstr) == 32, "SdfInstr должен занимать 32 байта (см. src/asm/sdf8.asm)");

typedef struct SdfProgram {
    SdfInstr *code;
    uint32_t  count;
    uint32_t  cap;
    uint32_t  max_depth;
    uint32_t  max_pdepth;
} SdfProgram;

void      sdf_prog_init(SdfProgram *prog, Arena *arena, uint32_t cap);
void      sdf_prog_clear(SdfProgram *prog);
SdfInstr *sdf_emit(SdfProgram *prog, SdfOp op, uint32_t mat);

void sdf_emit_box(SdfProgram *prog, uint32_t mat, Vec3 c, Vec3 h);
void sdf_emit_sphere(SdfProgram *prog, uint32_t mat, Vec3 c, float r);
void sdf_emit_cyl_y(SdfProgram *prog, uint32_t mat, Vec3 c, float r, float h);
void sdf_emit_halfspace(SdfProgram *prog, uint32_t mat, Vec3 n, float d);
void sdf_emit_op(SdfProgram *prog, SdfOp op);
void sdf_emit_translate(SdfProgram *prog, Vec3 t);
void sdf_emit_mirror(SdfProgram *prog, Axis axis);
void sdf_emit_repeat(SdfProgram *prog, Axis axis, float spacing, int lo, int hi);
uint32_t sdf_emit_bound(SdfProgram *prog, Vec3 c, Vec3 h);
void sdf_patch_bound(SdfProgram *prog, uint32_t bound_index);

bool  sdf_prog_validate(SdfProgram *prog, char *err, size_t err_len);
float sdf_eval(const SdfProgram *prog, Vec3 p);
float sdf_eval_mat(const SdfProgram *prog, Vec3 p, uint32_t *mat);

const char *sdf_op_name(uint32_t op);

static inline float sdf_compare_err(float a, float b)
{
    if (a > SDF_BOUND_MARGIN && b > SDF_BOUND_MARGIN)
        return 0.0f;
    float d = a - b;
    return d < 0.0f ? -d : d;
}
void        sdf_prog_dump(const SdfProgram *prog, FILE *out);

#endif
