#include "scene/building.h"
#include "scene/material.h"

#include <stdio.h>

#define RECESS      0.22f
#define PLINTH_H    0.70f
#define OVERHANG    0.40f
#define ROOF_SHELL  0.25f
#define DOOR_W      1.60f
#define DOOR_H      2.50f

void building_defaults(BuildingParams *bp)
{
    bp->floors = 5;
    bp->floor_h = 3.0f;
    bp->width = 16.0f;
    bp->depth = 10.0f;
    bp->win_front = 5;
    bp->win_side = 3;
    bp->win_w = 1.3f;
    bp->win_h = 1.6f;
    bp->plinth = true;
    bp->roof = ROOF_GABLE;
    bp->roof_h = 3.5f;
    bp->door = true;
}

const char *roof_name(RoofType r)
{
    switch (r) {
    case ROOF_FLAT:  return "flat";
    case ROOF_GABLE: return "gable";
    case ROOF_HIP:   return "hip";
    }
    return "?";
}

bool building_validate(const BuildingParams *bp, char *err, size_t err_len)
{
#define CHECK(cond, ...) do { if (!(cond)) { snprintf(err, err_len, __VA_ARGS__); return false; } } while (0)
    CHECK(bp->floors >= 1 && bp->floors <= 60, "этажей должно быть от 1 до 60");
    CHECK(bp->floor_h >= 2.5f && bp->floor_h <= 6.0f, "высота этажа должна быть от 2.5 до 6 м");
    CHECK(bp->width >= 4.0f && bp->width <= 120.0f, "ширина здания должна быть от 4 до 120 м");
    CHECK(bp->depth >= 4.0f && bp->depth <= 120.0f, "глубина здания должна быть от 4 до 120 м");
    CHECK(bp->win_front >= 0 && bp->win_front <= 40, "окон по фасаду должно быть от 0 до 40");
    CHECK(bp->win_side >= 0 && bp->win_side <= 40, "окон по торцу должно быть от 0 до 40");
    CHECK(bp->win_w >= 0.4f && bp->win_h >= 0.4f, "окно слишком маленькое");
    CHECK(bp->win_h <= bp->floor_h - 0.9f, "окно не помещается по высоте этажа");
    if (bp->win_front > 0)
        CHECK(bp->win_w <= bp->width / (float)bp->win_front - 0.3f,
              "окна по фасаду не помещаются: уменьшите их число или ширину");
    if (bp->win_side > 0)
        CHECK(bp->win_w <= bp->depth / (float)bp->win_side - 0.3f,
              "окна по торцу не помещаются: уменьшите их число или ширину");
    CHECK(bp->roof_h >= 0.5f && bp->roof_h <= 20.0f, "высота крыши должна быть от 0.5 до 20 м");
#undef CHECK
    return true;
}

float building_total_height(const BuildingParams *bp)
{
    float h = (float)bp->floors * bp->floor_h;
    return h + (bp->roof == ROOF_FLAT ? 2.1f : bp->roof_h);
}

static float window_center_y(const BuildingParams *bp)
{
    return bp->floor_h * 0.55f;
}

typedef struct WindowSet {
    Axis  across;
    float half_extent;
    float span;
    int   count;
} WindowSet;

static SceneNode *window_frame(Scene *sc, SceneNode *parent, const BuildingParams *bp, WindowSet ws)
{
    float step = ws.span / (float)ws.count;
    float first = -ws.span * 0.5f + step * 0.5f;
    Axis mirror = ws.across == AXIS_X ? AXIS_Z : AXIS_X;
    Vec3 t = ws.across == AXIS_X ? v3(first, window_center_y(bp), ws.half_extent)
                                 : v3(ws.half_extent, window_center_y(bp), first);
    SceneNode *n = sn_mirror(sc, parent, mirror);
    n = sn_translate(sc, n, t);
    n = sn_repeat(sc, n, AXIS_Y, bp->floor_h, 0, bp->floors - 1);
    return sn_repeat(sc, n, ws.across, step, 0, ws.count - 1);
}

static Vec3 oriented(Axis across, float along, float y, float out)
{
    return across == AXIS_X ? v3(along, y, out) : v3(out, y, along);
}

static void add_window_holes(Scene *sc, SceneNode *body, const BuildingParams *bp, WindowSet ws)
{
    if (ws.count <= 0)
        return;
    SceneNode *cell = window_frame(sc, body, bp, ws);
    sn_box(sc, cell, MAT_FRAME, v3(0, 0, 0), oriented(ws.across, bp->win_w * 0.5f, bp->win_h * 0.5f, RECESS));
}

static void add_window_details(Scene *sc, SceneNode *parent, const BuildingParams *bp, WindowSet ws)
{
    if (ws.count <= 0)
        return;
    float hw = bp->win_w * 0.5f, hh = bp->win_h * 0.5f;
    Axis a = ws.across;
    SceneNode *cell = window_frame(sc, parent, bp, ws);
    sn_box(sc, cell, MAT_GLASS, oriented(a, 0, 0, -RECESS + 0.06f), oriented(a, hw, hh, 0.03f));
    sn_box(sc, cell, MAT_FRAME, oriented(a, 0, 0, -RECESS + 0.09f), oriented(a, 0.045f, hh, 0.04f));
    sn_box(sc, cell, MAT_FRAME, oriented(a, 0, hh * 0.35f, -RECESS + 0.09f), oriented(a, hw, 0.04f, 0.04f));
    sn_box(sc, cell, MAT_TRIM, oriented(a, 0, -hh - 0.05f, 0.06f), oriented(a, hw + 0.08f, 0.05f, 0.10f));
}

static void add_door(Scene *sc, SceneNode *body, SceneNode *details, const BuildingParams *bp)
{
    if (!bp->door)
        return;
    float hz = bp->depth * 0.5f;
    sn_box(sc, body, MAT_FRAME, v3(0, DOOR_H * 0.5f, hz), v3(DOOR_W * 0.5f, DOOR_H * 0.5f, 0.35f));
    sn_box(sc, details, MAT_DOOR, v3(0, DOOR_H * 0.5f, hz - 0.30f), v3(DOOR_W * 0.5f, DOOR_H * 0.5f, 0.04f));
    sn_box(sc, details, MAT_TRIM, v3(0, 0.08f, hz + 0.45f), v3(DOOR_W * 0.5f + 0.5f, 0.08f, 0.45f));
}

static void add_roof(Scene *sc, SceneNode *parent, const BuildingParams *bp)
{
    float H = (float)bp->floors * bp->floor_h;
    float hw = bp->width * 0.5f, hd = bp->depth * 0.5f;
    float rh = bp->roof_h;

    if (bp->roof == ROOF_FLAT) {
        SceneNode *parapet = sn_group(sc, parent, SN_SUBTRACT);
        sn_box(sc, parapet, MAT_ROOF, v3(0, H + 0.45f, 0), v3(hw + 0.1f, 0.45f, hd + 0.1f));
        sn_box(sc, parapet, MAT_ROOF, v3(0, H + 0.75f, 0), v3(hw - 0.2f, 0.45f, hd - 0.2f));
        sn_box(sc, parent, MAT_WALL, v3(hw * 0.45f, H + 1.2f, -hd * 0.25f), v3(1.2f, 0.9f, 1.2f));
        sn_box(sc, parent, MAT_ROOF, v3(hw * 0.45f, H + 2.15f, -hd * 0.25f), v3(1.35f, 0.08f, 1.35f));
        return;
    }

    float ez = hd + OVERHANG, ex = hw + OVERHANG;
    float slope = rh / ez;
    Vec3 nz = v3_norm(v3(0, 1, slope));
    float dz = v3_dot(nz, v3(0, H, ez));
    Vec3 roof_c = v3(0, H + rh * 0.5f, 0);

    if (bp->roof == ROOF_HIP) {
        Vec3 nx = v3_norm(v3(slope, 1, 0));
        float dx = v3_dot(nx, v3(ex, H, 0));
        SceneNode *m = sn_mirror(sc, parent, AXIS_X);
        m = sn_mirror(sc, m, AXIS_Z);
        SceneNode *hip = sn_group(sc, m, SN_INTERSECT);
        sn_box(sc, hip, MAT_ROOF, roof_c, v3(ex, rh * 0.5f, ez));
        sn_halfspace(sc, hip, MAT_ROOF, nz, dz);
        sn_halfspace(sc, hip, MAT_ROOF, nx, dx);
        return;
    }

    SceneNode *m = sn_mirror(sc, parent, AXIS_Z);
    SceneNode *shell = sn_group(sc, m, SN_SUBTRACT);
    SceneNode *outer = sn_group(sc, shell, SN_INTERSECT);
    sn_box(sc, outer, MAT_ROOF, roof_c, v3(ex, rh * 0.5f, ez));
    sn_halfspace(sc, outer, MAT_ROOF, nz, dz);
    SceneNode *inner = sn_group(sc, shell, SN_INTERSECT);
    sn_box(sc, inner, MAT_ROOF, v3(0, H + rh * 0.5f - 0.5f, 0), v3(ex + 1.0f, rh * 0.5f + 0.5f, ez + 1.0f));
    sn_halfspace(sc, inner, MAT_ROOF, nz, dz - ROOF_SHELL);
    SceneNode *gable = sn_group(sc, m, SN_INTERSECT);
    sn_box(sc, gable, MAT_WALL, roof_c, v3(hw, rh * 0.5f, hd));
    sn_halfspace(sc, gable, MAT_WALL, nz, dz - ROOF_SHELL);
}



void building_build(Scene *sc, const BuildingParams *bp)
{
    float hw = bp->width * 0.5f, hd = bp->depth * 0.5f;
    float H = (float)bp->floors * bp->floor_h;

    SceneNode *root = sn_group(sc, NULL, SN_UNION);
    sc->root = root;

    SceneNode *building = sn_group(sc, root, SN_UNION);

    SceneNode *body = sn_group(sc, building, SN_SUBTRACT);
    SceneNode *mass = sn_group(sc, body, SN_UNION);
    sn_box(sc, mass, MAT_WALL, v3(0, H * 0.5f, 0), v3(hw, H * 0.5f, hd));
    if (bp->plinth)
        sn_box(sc, mass, MAT_TRIM, v3(0, PLINTH_H * 0.5f, 0), v3(hw + 0.12f, PLINTH_H * 0.5f, hd + 0.12f));

    WindowSet front = { AXIS_X, hd, bp->width, bp->win_front };
    WindowSet side = { AXIS_Z, hw, bp->depth, bp->win_side };
    add_window_holes(sc, body, bp, front);
    add_window_holes(sc, body, bp, side);

    SceneNode *details = sn_group(sc, building, SN_UNION);
    SceneNode *windows = details;
    if (bp->door) {
        SceneNode *cut = sn_group(sc, details, SN_SUBTRACT);
        windows = sn_group(sc, cut, SN_UNION);
        sn_box(sc, cut, MAT_FRAME, v3(0, DOOR_H * 0.5f, hd), v3(DOOR_W * 0.5f + 0.1f, DOOR_H * 0.5f, 0.6f));
    }
    add_window_details(sc, windows, bp, front);
    add_window_details(sc, windows, bp, side);
    add_door(sc, body, details, bp);
    add_roof(sc, details, bp);
    sn_halfspace(sc, root, MAT_GROUND, v3(0, 1, 0), 0.0f);
}
