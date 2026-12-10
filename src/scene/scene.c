#include "scene/scene.h"

void scene_init(Scene *sc, Arena *arena, size_t max_nodes)
{
    pool_init(&sc->nodes, arena, sizeof(SceneNode), max_nodes, "scene-nodes");
    sc->root = NULL;
}

void scene_clear(Scene *sc)
{
    scene_free(sc, sc->root);
    sc->root = NULL;
}

SceneNode *scene_node(Scene *sc, SceneKind kind, uint32_t mat)
{
    SceneNode *n = pool_alloc(&sc->nodes);
    n->kind = (uint8_t)kind;
    n->mat = (uint16_t)mat;
    return n;
}

SceneNode *scene_add(SceneNode *parent, SceneNode *child)
{
    if (!parent)
        return child;
    if (parent->last)
        parent->last->next = child;
    else
        parent->first = child;
    parent->last = child;
    return child;
}

static void free_list(Scene *sc, SceneNode *node)
{
    while (node) {
        SceneNode *next = node->next;
        free_list(sc, node->first);
        pool_free(&sc->nodes, node);
        node = next;
    }
}

void scene_free(Scene *sc, SceneNode *node)
{
    if (!node)
        return;
    free_list(sc, node->first);
    pool_free(&sc->nodes, node);
}

size_t scene_count(const SceneNode *node)
{
    size_t n = 0;
    for (; node; node = node->next)
        n += 1 + scene_count(node->first);
    return n;
}

static bool is_transform(uint8_t kind)
{
    return kind == SN_TRANSLATE || kind == SN_MIRROR || kind == SN_REPEAT;
}

static int compile_node(SdfProgram *prog, const SceneNode *n, bool pushed);

static int compile_union_list(SdfProgram *prog, const SceneNode *child)
{
    int produced = 0;
    for (; child; child = child->next) {
        if (compile_node(prog, child, false)) {
            if (produced)
                sdf_emit_op(prog, SDF_OP_UNION);
            produced = 1;
        }
    }
    return produced;
}

static int compile_node(SdfProgram *prog, const SceneNode *n, bool pushed)
{
    const float *a = n->a;
    switch ((SceneKind)n->kind) {
    case SN_BOX:
        sdf_emit_box(prog, n->mat, v3(a[0], a[1], a[2]), v3(a[3], a[4], a[5]));
        return 1;
    case SN_SPHERE:
        sdf_emit_sphere(prog, n->mat, v3(a[0], a[1], a[2]), a[3]);
        return 1;
    case SN_CYL_Y:
        sdf_emit_cyl_y(prog, n->mat, v3(a[0], a[1], a[2]), a[3], a[4]);
        return 1;
    case SN_HALFSPACE:
        sdf_emit_halfspace(prog, n->mat, v3(a[0], a[1], a[2]), a[3]);
        return 1;
    case SN_UNION:
        return compile_union_list(prog, n->first);
    case SN_INTERSECT:
    case SN_SUBTRACT: {
        SdfOp op = n->kind == SN_INTERSECT ? SDF_OP_INTERSECT : SDF_OP_SUBTRACT;
        const SceneNode *c = n->first;
        if (!c || !compile_node(prog, c, false))
            return 0;
        for (c = c->next; c; c = c->next)
            if (compile_node(prog, c, false))
                sdf_emit_op(prog, op);
        return 1;
    }
    case SN_TRANSLATE:
    case SN_MIRROR:
    case SN_REPEAT: {
        if (!n->first)
            return 0;
        bool own_push = !pushed;
        if (own_push)
            sdf_emit_op(prog, SDF_OP_PUSH_P);
        if (n->kind == SN_TRANSLATE)
            sdf_emit_translate(prog, v3(a[0], a[1], a[2]));
        else if (n->kind == SN_MIRROR)
            sdf_emit_mirror(prog, (Axis)n->axis);
        else
            sdf_emit_repeat(prog, (Axis)n->axis, a[0], n->lo, n->hi);

        int produced;
        if (n->first->next == NULL && is_transform(n->first->kind))
            produced = compile_node(prog, n->first, true);
        else
            produced = compile_union_list(prog, n->first);
        if (own_push)
            sdf_emit_op(prog, SDF_OP_POP_P);
        return produced;
    }
    case SN_BOUND: {
        if (!n->first)
            return 0;
        uint32_t idx = sdf_emit_bound(prog, v3(a[0], a[1], a[2]), v3(a[3], a[4], a[5]));
        int produced = compile_union_list(prog, n->first);
        if (!produced) {
            prog->count = idx;
            return 0;
        }
        sdf_patch_bound(prog, idx);
        return 1;
    }
    }
    return 0;
}

bool scene_compile(const Scene *sc, SdfProgram *prog, char *err, size_t err_len)
{
    sdf_prog_clear(prog);
    if (!sc->root || !compile_node(prog, sc->root, false)) {
        snprintf(err, err_len, "сцена пуста");
        return false;
    }
    return sdf_prog_validate(prog, err, err_len);
}

static SceneNode *leaf(Scene *sc, SceneNode *parent, SceneKind kind, uint32_t mat)
{
    return scene_add(parent, scene_node(sc, kind, mat));
}

SceneNode *sn_box(Scene *sc, SceneNode *parent, uint32_t mat, Vec3 c, Vec3 h)
{
    SceneNode *n = leaf(sc, parent, SN_BOX, mat);
    n->a[0] = c.x; n->a[1] = c.y; n->a[2] = c.z;
    n->a[3] = h.x; n->a[4] = h.y; n->a[5] = h.z;
    return n;
}

SceneNode *sn_sphere(Scene *sc, SceneNode *parent, uint32_t mat, Vec3 c, float r)
{
    SceneNode *n = leaf(sc, parent, SN_SPHERE, mat);
    n->a[0] = c.x; n->a[1] = c.y; n->a[2] = c.z; n->a[3] = r;
    return n;
}

SceneNode *sn_cyl_y(Scene *sc, SceneNode *parent, uint32_t mat, Vec3 c, float r, float h)
{
    SceneNode *n = leaf(sc, parent, SN_CYL_Y, mat);
    n->a[0] = c.x; n->a[1] = c.y; n->a[2] = c.z; n->a[3] = r; n->a[4] = h;
    return n;
}

SceneNode *sn_halfspace(Scene *sc, SceneNode *parent, uint32_t mat, Vec3 nrm, float d)
{
    SceneNode *n = leaf(sc, parent, SN_HALFSPACE, mat);
    n->a[0] = nrm.x; n->a[1] = nrm.y; n->a[2] = nrm.z; n->a[3] = d;
    return n;
}

SceneNode *sn_group(Scene *sc, SceneNode *parent, SceneKind kind)
{
    return leaf(sc, parent, kind, 0);
}

SceneNode *sn_translate(Scene *sc, SceneNode *parent, Vec3 t)
{
    SceneNode *n = leaf(sc, parent, SN_TRANSLATE, 0);
    n->a[0] = t.x; n->a[1] = t.y; n->a[2] = t.z;
    return n;
}

SceneNode *sn_mirror(Scene *sc, SceneNode *parent, Axis axis)
{
    SceneNode *n = leaf(sc, parent, SN_MIRROR, 0);
    n->axis = (uint8_t)axis;
    return n;
}

SceneNode *sn_repeat(Scene *sc, SceneNode *parent, Axis axis, float spacing, int lo, int hi)
{
    SceneNode *n = leaf(sc, parent, SN_REPEAT, 0);
    n->axis = (uint8_t)axis;
    n->a[0] = spacing;
    n->lo = lo;
    n->hi = hi;
    return n;
}

SceneNode *sn_bound(Scene *sc, SceneNode *parent, Vec3 c, Vec3 h)
{
    SceneNode *n = leaf(sc, parent, SN_BOUND, 0);
    n->a[0] = c.x; n->a[1] = c.y; n->a[2] = c.z;
    n->a[3] = h.x; n->a[4] = h.y; n->a[5] = h.z;
    return n;
}
