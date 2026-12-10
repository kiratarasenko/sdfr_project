#ifndef SDFR_SCENE_H
#define SDFR_SCENE_H

#include "core/common.h"
#include "mem/arena.h"
#include "mem/pool.h"
#include "math/vec3.h"
#include "sdf/sdf_prog.h"

typedef enum SceneKind {
    SN_BOX = 0,
    SN_SPHERE,
    SN_CYL_Y,
    SN_HALFSPACE,
    SN_UNION,
    SN_INTERSECT,
    SN_SUBTRACT,
    SN_TRANSLATE,
    SN_MIRROR,
    SN_REPEAT,
    SN_BOUND,
} SceneKind;

typedef struct SceneNode {
    uint8_t  kind;
    uint8_t  axis;
    uint16_t mat;
    int32_t  lo, hi;
    float    a[6];
    struct SceneNode *first;
    struct SceneNode *last;
    struct SceneNode *next;
} SceneNode;

typedef struct Scene {
    Pool       nodes;
    SceneNode *root;
} Scene;

void       scene_init(Scene *sc, Arena *arena, size_t max_nodes);
void       scene_clear(Scene *sc);
SceneNode *scene_node(Scene *sc, SceneKind kind, uint32_t mat);
SceneNode *scene_add(SceneNode *parent, SceneNode *child);
void       scene_free(Scene *sc, SceneNode *node);
size_t     scene_count(const SceneNode *node);
bool       scene_compile(const Scene *sc, SdfProgram *prog, char *err, size_t err_len);

SceneNode *sn_box(Scene *sc, SceneNode *parent, uint32_t mat, Vec3 c, Vec3 h);
SceneNode *sn_sphere(Scene *sc, SceneNode *parent, uint32_t mat, Vec3 c, float r);
SceneNode *sn_cyl_y(Scene *sc, SceneNode *parent, uint32_t mat, Vec3 c, float r, float h);
SceneNode *sn_halfspace(Scene *sc, SceneNode *parent, uint32_t mat, Vec3 n, float d);
SceneNode *sn_group(Scene *sc, SceneNode *parent, SceneKind kind);
SceneNode *sn_translate(Scene *sc, SceneNode *parent, Vec3 t);
SceneNode *sn_mirror(Scene *sc, SceneNode *parent, Axis axis);
SceneNode *sn_repeat(Scene *sc, SceneNode *parent, Axis axis, float spacing, int lo, int hi);
SceneNode *sn_bound(Scene *sc, SceneNode *parent, Vec3 c, Vec3 h);

#endif
