#include "scene/building.h"
#include "scene/material.h"
#include "core/text.h"

#include <stdio.h>

#define RECESS      0.22f
#define PLINTH_H    0.70f
#define OVERHANG    0.40f
#define ROOF_SHELL  0.25f
#define DOOR_W      1.60f
#define DOOR_H      2.50f
#define CANOPY_D    1.10f
#define COLUMN_STEP 1.20f
#define MAX_SLENDERNESS 6.0f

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
    bp->balcony_every = 2;
    bp->cornices = true;
    bp->columns = 4;
    bp->bound = true;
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
    CHECK(bp->floors >= 1 && bp->floors <= 40, "этажей должно быть от 1 до 40");
    CHECK(bp->floor_h >= 2.5f && bp->floor_h <= 6.0f, "высота этажа должна быть от 2.5 до 6 м");
    CHECK(bp->width >= 4.0f && bp->width <= 120.0f, "ширина здания должна быть от 4 до 120 м");
    CHECK(bp->depth >= 4.0f && bp->depth <= 120.0f, "глубина здания должна быть от 4 до 120 м");
    CHECK(bp->win_front >= 0 && bp->win_front <= 40, "окон по фасаду должно быть от 0 до 40");
    CHECK(bp->win_side >= 0 && bp->win_side <= 40, "окон по торцу должно быть от 0 до 40");
    CHECK(bp->win_w >= 0.4f && bp->win_w <= 4.0f, "ширина окна должна быть от 0.4 до 4 м");
    CHECK(bp->win_h >= 0.4f, "высота окна должна быть не меньше 0.4 м");
    CHECK(bp->win_h <= bp->floor_h - 0.9f,
          "окно высотой %.2f м не помещается в этаж %.2f м: над и под окном нужно 0.9 м стены",
          (double)bp->win_h, (double)bp->floor_h);
    if (bp->win_front > 0)
        CHECK(bp->win_w <= bp->width / (float)bp->win_front - 0.3f,
              "%d %s шириной %.2f м не %s на фасаде %.1f м: соседние окна сливаются",
              bp->win_front, plural_ru(bp->win_front, "окно", "окна", "окон"), (double)bp->win_w,
              plural_ru(bp->win_front, "помещается", "помещаются", "помещаются"), (double)bp->width);
    if (bp->win_side > 0)
        CHECK(bp->win_w <= bp->depth / (float)bp->win_side - 0.3f,
              "%d %s шириной %.2f м не %s на торце %.1f м: соседние окна сливаются",
              bp->win_side, plural_ru(bp->win_side, "окно", "окна", "окон"), (double)bp->win_w,
              plural_ru(bp->win_side, "помещается", "помещаются", "помещаются"), (double)bp->depth);
    CHECK(bp->roof_h >= 0.5f && bp->roof_h <= 20.0f, "высота крыши должна быть от 0.5 до 20 м");
    if (bp->roof != ROOF_FLAT)
        CHECK(bp->roof_h <= bp->depth,
              "крыша высотой %.1f м при глубине %.1f м получается иглой: высота крыши не должна превышать глубину",
              (double)bp->roof_h, (double)bp->depth);
    CHECK(bp->balcony_every >= 0 && bp->balcony_every <= 40, "шаг балконов должен быть от 0 до 40");
    CHECK(bp->columns >= 0 && bp->columns <= 12, "колонн должно быть от 0 до 12");
    if (bp->door && bp->columns > 0) {
        float portico = (float)(bp->columns - 1) * COLUMN_STEP + 1.2f;
        CHECK(portico <= bp->width,
              "портик из %d %s шириной %.1f м не помещается на фасаде %.1f м",
              bp->columns, plural_ru(bp->columns, "колонны", "колонн", "колонн"),
              (double)portico, (double)bp->width);
    }
    float h = building_total_height(bp);
    float side = minf(bp->width, bp->depth);
    CHECK(h <= MAX_SLENDERNESS * side,
          "здание высотой %.1f м при меньшей стороне %.1f м слишком узкое: высота не должна превышать %.0f × меньшую сторону (%.1f м)",
          (double)h, (double)side, (double)MAX_SLENDERNESS, (double)(MAX_SLENDERNESS * side));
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

static void add_cornices(Scene *sc, SceneNode *parent, const BuildingParams *bp)
{
    if (!bp->cornices)
        return;
    float hw = bp->width * 0.5f, hd = bp->depth * 0.5f;
    float H = (float)bp->floors * bp->floor_h;
    if (bp->floors >= 2) {
        SceneNode *r = sn_repeat(sc, parent, AXIS_Y, bp->floor_h, 1, bp->floors - 1);
        sn_box(sc, r, MAT_TRIM, v3(0, 0, 0), v3(hw + 0.10f, 0.07f, hd + 0.10f));
    }
    sn_box(sc, parent, MAT_TRIM, v3(0, H, 0), v3(hw + 0.25f, 0.15f, hd + 0.25f));
}

static void add_balconies(Scene *sc, SceneNode *parent, const BuildingParams *bp)
{
    int k = bp->balcony_every;
    if (k <= 0 || bp->floors < 2 || bp->win_front <= 0)
        return;
    int count = (bp->floors - 2) / k + 1;
    float step = bp->width / (float)bp->win_front;
    float bw = minf(bp->win_w * 0.5f + 0.35f, step * 0.5f - 0.15f);
    float first = -bp->width * 0.5f + step * 0.5f;

    SceneNode *n = sn_translate(sc, parent, v3(first, bp->floor_h, bp->depth * 0.5f));
    n = sn_repeat(sc, n, AXIS_Y, bp->floor_h * (float)k, 0, count - 1);
    n = sn_repeat(sc, n, AXIS_X, step, 0, bp->win_front - 1);
    SceneNode *tub = sn_group(sc, n, SN_SUBTRACT);
    sn_box(sc, tub, MAT_BALCONY, v3(0, 0.55f, 0.6f), v3(bw, 0.55f, 0.6f));
    sn_box(sc, tub, MAT_BALCONY, v3(0, 0.70f, 0.54f), v3(bw - 0.06f, 0.6f, 0.6f));
}

static void add_portico(Scene *sc, SceneNode *parent, const BuildingParams *bp)
{
    if (!bp->door || bp->columns <= 0)
        return;
    float hd = bp->depth * 0.5f;
    float ch = DOOR_H + 0.35f;
    float cw = (float)(bp->columns - 1) * COLUMN_STEP * 0.5f + 0.6f;
    sn_box(sc, parent, MAT_TRIM, v3(0, ch, hd + CANOPY_D), v3(cw, 0.12f, CANOPY_D));

    float col_h = (ch - 0.12f) * 0.5f;
    float first = -(float)(bp->columns - 1) * COLUMN_STEP * 0.5f;
    SceneNode *n = sn_translate(sc, parent, v3(first, col_h, hd + 2.0f * CANOPY_D - 0.3f));
    n = sn_repeat(sc, n, AXIS_X, COLUMN_STEP, 0, bp->columns - 1);
    sn_cyl_y(sc, n, MAT_COLUMN, v3(0, 0, 0), 0.16f, col_h);
}

void building_build(Scene *sc, const BuildingParams *bp)
{
    float hw = bp->width * 0.5f, hd = bp->depth * 0.5f;
    float H = (float)bp->floors * bp->floor_h;

    SceneNode *root = sn_group(sc, NULL, SN_UNION);
    sc->root = root;

    float top = building_total_height(bp) + 0.5f;
    SceneNode *building = bp->bound
        ? sn_bound(sc, root, v3(0, top * 0.5f - 0.25f, 0.0f), v3(hw + 0.8f, top * 0.5f + 0.25f, hd + 2.8f))
        : sn_group(sc, root, SN_UNION);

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
    add_cornices(sc, details, bp);
    add_balconies(sc, details, bp);
    add_portico(sc, details, bp);
    add_roof(sc, details, bp);

    if (bp->door)
        sn_box(sc, root, MAT_PATH, v3(0, 0.02f, hd + 6.0f), v3(DOOR_W * 0.5f + 0.6f, 0.02f, 6.0f));
    sn_halfspace(sc, root, MAT_GROUND, v3(0, 1, 0), 0.0f);
}
