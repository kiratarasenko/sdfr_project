#include "sdf/sdf_prog.h"
#include "sdf/sdf_prim.h"
#include "core/text.h"

#include <string.h>

static const char *const OP_NAMES[SDF_OP_COUNT] = {
    "BOX", "SPHERE", "CYL_Y", "HALFSPACE", "UNION", "INTERSECT", "SUBTRACT",
    "PUSH_P", "POP_P", "TRANSLATE", "MIRROR_X", "MIRROR_Y", "MIRROR_Z",
    "REPEAT_X", "REPEAT_Y", "REPEAT_Z", "BOUND",
};

void sdf_prog_init(SdfProgram *prog, Arena *arena, uint32_t cap)
{
    memset(prog, 0, sizeof(*prog));
    prog->code = arena_alloc(arena, sizeof(SdfInstr) * cap, 64);
    prog->cap = cap;
}

void sdf_prog_clear(SdfProgram *prog)
{
    prog->count = 0;
    prog->max_depth = 0;
    prog->max_pdepth = 0;
}

SdfInstr *sdf_emit(SdfProgram *prog, SdfOp op, uint32_t mat)
{
    if (prog->count >= prog->cap)
        die("SDF-программа переполнена (ёмкость %u инструкций)", prog->cap);
    SdfInstr *in = &prog->code[prog->count++];
    memset(in, 0, sizeof(*in));
    in->op = (uint32_t)op;
    in->mat = mat;
    return in;
}

void sdf_emit_box(SdfProgram *prog, uint32_t mat, Vec3 c, Vec3 h)
{
    SdfInstr *in = sdf_emit(prog, SDF_OP_BOX, mat);
    in->a[0] = c.x; in->a[1] = c.y; in->a[2] = c.z;
    in->a[3] = h.x; in->a[4] = h.y; in->a[5] = h.z;
}

void sdf_emit_sphere(SdfProgram *prog, uint32_t mat, Vec3 c, float r)
{
    SdfInstr *in = sdf_emit(prog, SDF_OP_SPHERE, mat);
    in->a[0] = c.x; in->a[1] = c.y; in->a[2] = c.z; in->a[3] = r;
}

void sdf_emit_cyl_y(SdfProgram *prog, uint32_t mat, Vec3 c, float r, float h)
{
    SdfInstr *in = sdf_emit(prog, SDF_OP_CYL_Y, mat);
    in->a[0] = c.x; in->a[1] = c.y; in->a[2] = c.z; in->a[3] = r; in->a[4] = h;
}

void sdf_emit_halfspace(SdfProgram *prog, uint32_t mat, Vec3 n, float d)
{
    SdfInstr *in = sdf_emit(prog, SDF_OP_HALFSPACE, mat);
    n = v3_norm(n);
    in->a[0] = n.x; in->a[1] = n.y; in->a[2] = n.z; in->a[3] = d;
}

void sdf_emit_op(SdfProgram *prog, SdfOp op)
{
    sdf_emit(prog, op, 0);
}

void sdf_emit_translate(SdfProgram *prog, Vec3 t)
{
    SdfInstr *in = sdf_emit(prog, SDF_OP_TRANSLATE, 0);
    in->a[0] = t.x; in->a[1] = t.y; in->a[2] = t.z;
}

void sdf_emit_mirror(SdfProgram *prog, Axis axis)
{
    sdf_emit(prog, (SdfOp)(SDF_OP_MIRROR_X + axis), 0);
}

void sdf_emit_repeat(SdfProgram *prog, Axis axis, float spacing, int lo, int hi)
{
    SdfInstr *in = sdf_emit(prog, (SdfOp)(SDF_OP_REPEAT_X + axis), 0);
    in->a[0] = spacing; in->a[1] = (float)lo; in->a[2] = (float)hi;
}

uint32_t sdf_emit_bound(SdfProgram *prog, Vec3 c, Vec3 h)
{
    SdfInstr *in = sdf_emit(prog, SDF_OP_BOUND, 0);
    in->a[0] = c.x; in->a[1] = c.y; in->a[2] = c.z;
    in->a[3] = h.x; in->a[4] = h.y; in->a[5] = h.z;
    return prog->count - 1;
}

void sdf_patch_bound(SdfProgram *prog, uint32_t bound_index)
{
    prog->code[bound_index].mat = prog->count - bound_index - 1;
}

bool sdf_prog_validate(SdfProgram *prog, char *err, size_t err_len)
{
    int depth = 0, pdepth = 0, max_depth = 0, max_pdepth = 0;
    struct { uint32_t end; int depth, pdepth; } bounds[SDF_MAX_BOUNDS];
    int nb = 0;
    for (uint32_t i = 0; i < prog->count; i++) {
        const SdfInstr *in = &prog->code[i];
        switch (in->op) {
        case SDF_OP_BOUND:
            if (nb == SDF_MAX_BOUNDS || in->mat == 0 || i + in->mat >= prog->count) {
                snprintf(err, err_len, "инструкция %u: некорректный блок BOUND", i);
                return false;
            }
            bounds[nb].end = i + in->mat;
            bounds[nb].depth = depth;
            bounds[nb].pdepth = pdepth;
            nb++;
            break;
        case SDF_OP_BOX: case SDF_OP_SPHERE: case SDF_OP_CYL_Y: case SDF_OP_HALFSPACE:
            depth++;
            break;
        case SDF_OP_UNION: case SDF_OP_INTERSECT: case SDF_OP_SUBTRACT:
            if (depth < 2) {
                snprintf(err, err_len, "инструкция %u (%s): на стеке меньше двух значений",
                         i, sdf_op_name(in->op));
                return false;
            }
            depth--;
            break;
        case SDF_OP_PUSH_P:
            pdepth++;
            break;
        case SDF_OP_POP_P:
            if (--pdepth < 0) {
                snprintf(err, err_len, "инструкция %u: POP_P без PUSH_P", i);
                return false;
            }
            break;
        case SDF_OP_REPEAT_X: case SDF_OP_REPEAT_Y: case SDF_OP_REPEAT_Z:
            if (in->a[0] <= 0.0f) {
                snprintf(err, err_len, "инструкция %u: шаг повторения должен быть > 0", i);
                return false;
            }
            break;
        case SDF_OP_TRANSLATE: case SDF_OP_MIRROR_X: case SDF_OP_MIRROR_Y: case SDF_OP_MIRROR_Z:
            break;
        default:
            snprintf(err, err_len, "инструкция %u: неизвестный код операции %u", i, in->op);
            return false;
        }
        if (depth > max_depth) max_depth = depth;
        if (pdepth > max_pdepth) max_pdepth = pdepth;
        while (nb > 0 && bounds[nb - 1].end == i) {
            nb--;
            if (depth != bounds[nb].depth + 1 || pdepth != bounds[nb].pdepth) {
                snprintf(err, err_len, "блок BOUND, заканчивающийся на %u, должен класть ровно одно значение", i);
                return false;
            }
        }
        if (depth + 1 > max_depth && nb > 0)
            max_depth = depth + 1;
    }
    if (nb != 0) {
        snprintf(err, err_len, "незакрытый блок BOUND");
        return false;
    }
    if (depth != 1 || pdepth != 0) {
        snprintf(err, err_len, "в конце программы на стеке %d значений и %d точек (ожидалось 1 и 0)",
                 depth, pdepth);
        return false;
    }
    if (max_depth > SDF_MAX_DSTACK || max_pdepth > SDF_MAX_PSTACK) {
        snprintf(err, err_len, "глубина стеков %d/%d превышает лимит %d/%d",
                 max_depth, max_pdepth, SDF_MAX_DSTACK, SDF_MAX_PSTACK);
        return false;
    }
    prog->max_depth = (uint32_t)max_depth;
    prog->max_pdepth = (uint32_t)max_pdepth;
    return true;
}

static inline __attribute__((always_inline))
float eval_impl(const SdfProgram *prog, Vec3 p, bool want_mat, uint32_t *out_mat)
{
    float    ds[SDF_MAX_DSTACK];
    uint32_t ms[SDF_MAX_DSTACK];
    Vec3     ps[SDF_MAX_PSTACK];
    int sp = 0, pp = 0;

    const SdfInstr *in = prog->code;
    const SdfInstr *end = in + prog->count;
    for (; in < end; in++) {
        const float *a = in->a;
        switch (in->op) {
        case SDF_OP_BOX:
            ds[sp] = sdf_box(p, v3(a[0], a[1], a[2]), v3(a[3], a[4], a[5]));
            if (want_mat) ms[sp] = in->mat;
            sp++;
            break;
        case SDF_OP_SPHERE:
            ds[sp] = sdf_sphere(p, v3(a[0], a[1], a[2]), a[3]);
            if (want_mat) ms[sp] = in->mat;
            sp++;
            break;
        case SDF_OP_CYL_Y:
            ds[sp] = sdf_cyl_y(p, v3(a[0], a[1], a[2]), a[3], a[4]);
            if (want_mat) ms[sp] = in->mat;
            sp++;
            break;
        case SDF_OP_HALFSPACE:
            ds[sp] = sdf_halfspace(p, v3(a[0], a[1], a[2]), a[3]);
            if (want_mat) ms[sp] = in->mat;
            sp++;
            break;
        case SDF_OP_UNION:
            sp--;
            if (ds[sp] < ds[sp - 1]) {
                ds[sp - 1] = ds[sp];
                if (want_mat) ms[sp - 1] = ms[sp];
            }
            break;
        case SDF_OP_INTERSECT:
            sp--;
            if (ds[sp] > ds[sp - 1]) {
                ds[sp - 1] = ds[sp];
                if (want_mat) ms[sp - 1] = ms[sp];
            }
            break;
        case SDF_OP_SUBTRACT:
            sp--;
            if (-ds[sp] > ds[sp - 1]) {
                ds[sp - 1] = -ds[sp];
                if (want_mat) ms[sp - 1] = ms[sp];
            }
            break;
        case SDF_OP_PUSH_P:
            ps[pp++] = p;
            break;
        case SDF_OP_POP_P:
            p = ps[--pp];
            break;
        case SDF_OP_TRANSLATE:
            p = v3_sub(p, v3(a[0], a[1], a[2]));
            break;
        case SDF_OP_MIRROR_X: p.x = sdf_mirror(p.x); break;
        case SDF_OP_MIRROR_Y: p.y = sdf_mirror(p.y); break;
        case SDF_OP_MIRROR_Z: p.z = sdf_mirror(p.z); break;
        case SDF_OP_REPEAT_X: p.x = sdf_repeat(p.x, a[0], a[1], a[2]); break;
        case SDF_OP_REPEAT_Y: p.y = sdf_repeat(p.y, a[0], a[1], a[2]); break;
        case SDF_OP_REPEAT_Z: p.z = sdf_repeat(p.z, a[0], a[1], a[2]); break;
        case SDF_OP_BOUND: {
            float d = sdf_box(p, v3(a[0], a[1], a[2]), v3(a[3], a[4], a[5]));
            if (d > SDF_BOUND_MARGIN) {
                ds[sp] = d;
                if (want_mat) ms[sp] = 0;
                sp++;
                in += in->mat;
            }
            break;
        }
        default:
            break;
        }
    }
    if (want_mat)
        *out_mat = ms[0];
    return ds[0];
}

float sdf_eval(const SdfProgram *prog, Vec3 p)
{
    return eval_impl(prog, p, false, NULL);
}

float sdf_eval_mat(const SdfProgram *prog, Vec3 p, uint32_t *mat)
{
    return eval_impl(prog, p, true, mat);
}

const char *sdf_op_name(uint32_t op)
{
    return op < SDF_OP_COUNT ? OP_NAMES[op] : "???";
}

void sdf_prog_dump(const SdfProgram *prog, FILE *out)
{
    fprintf(out, "SDF-программа: %u %s, глубина стека %u, стек точек %u\n",
            prog->count, plural_ru(prog->count, "инструкция", "инструкции", "инструкций"),
            prog->max_depth, prog->max_pdepth);
    for (uint32_t i = 0; i < prog->count; i++) {
        const SdfInstr *in = &prog->code[i];
        fprintf(out, "%4u  %-10s m=%-2u", i, sdf_op_name(in->op), in->mat);
        for (int k = 0; k < 6; k++)
            fprintf(out, " %8.3f", in->a[k]);
        fputc('\n', out);
    }
}
