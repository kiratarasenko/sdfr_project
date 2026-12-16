#include "app/app.h"
#include "scene/building.h"

#define SCENE_MAX_NODES   4096
#define PROGRAM_MAX_INSTR 4096
#define MAX_DIST_FACTOR   4.0f

void app_init(App *app, const AppConfig *cfg)
{
    if (cfg->render.aa < 1 || cfg->render.aa > 4)
        die("сглаживание --aa должно быть от 1 до 4");
    app->cfg = *cfg;
    if (!arena_init(&app->persistent, MIB(256), "persistent") || !arena_init(&app->frame, MIB(256), "frame"))
        die("не удалось зарезервировать память под арены");
    scene_init(&app->scene, &app->persistent, SCENE_MAX_NODES);
    sdf_prog_init(&app->prog, &app->persistent, PROGRAM_MAX_INSTR);
    fb_init(&app->fb, &app->persistent, cfg->width, cfg->height);
}

void app_destroy(App *app)
{
    arena_destroy(&app->frame);
    arena_destroy(&app->persistent);
}

void app_build_scene(App *app)
{
    char err[256];
    if (!building_validate(&app->cfg.building, err, sizeof(err)))
        die("неверные параметры здания: %s", err);
    scene_clear(&app->scene);
    building_build(&app->scene, &app->cfg.building);
    if (!scene_compile(&app->scene, &app->prog, err, sizeof(err)))
        die("не удалось скомпилировать сцену: %s", err);
}

float app_building_radius(const App *app)
{
    const BuildingParams *bp = &app->cfg.building;
    float h = building_total_height(bp);
    return 0.5f * sqrtf(bp->width * bp->width + bp->depth * bp->depth + h * h);
}

float app_auto_dist(const App *app)
{
    const BuildingParams *bp = &app->cfg.building;
    float h = building_total_height(bp);
    float aspect = (float)app->fb.width / (float)app->fb.height;
    float half_v = radiansf(app->cfg.fov * 0.5f);
    float half_h = atanf(tanf(half_v) * aspect);
    float r = app_building_radius(app);
    float min_side = minf(bp->width, bp->depth);
    float rv = 0.5f * sqrtf(h * h + min_side * min_side);
    return 1.25f * maxf(r / sinf(half_h), rv / sinf(half_v));
}

void app_fit_view(App *app, float dist)
{
    float r = app_building_radius(app);
    app->cfg.render.max_dist = maxf(200.0f, dist + 2.5f * r);
    app->cfg.render.fog_density = 0.0025f * minf(1.0f, 60.0f / dist);
}

void app_camera(App *app, Camera *cam, float yaw_deg)
{
    float h = building_total_height(&app->cfg.building);
    float aspect = (float)app->fb.width / (float)app->fb.height;
    float r = app_building_radius(app);
    float auto_dist = app_auto_dist(app);
    float dist = app->cfg.dist;
    if (dist <= 0.0f)
        dist = auto_dist;
    else if (dist < r)
        die("--dist %.1f м меньше радиуса здания %.1f м: камера оказывается внутри модели, кадр не строится",
            (double)dist, (double)r);
    else if (dist > MAX_DIST_FACTOR * auto_dist)
        die("--dist %.1f м: здание занимает слишком малую часть кадра; для этого здания допустимо до %.0f м",
            (double)dist, (double)(MAX_DIST_FACTOR * auto_dist));
    app_fit_view(app, dist);
    camera_orbit(cam, v3(0, h * 0.45f, 0), dist, yaw_deg, app->cfg.pitch, app->cfg.fov, aspect);
}
