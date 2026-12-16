#ifndef SDFR_APP_H
#define SDFR_APP_H

#include "app/args.h"
#include "gfx/framebuffer.h"
#include "mem/arena.h"
#include "render/camera.h"
#include "scene/scene.h"
#include "sdf/sdf_prog.h"

typedef struct App {
    AppConfig   cfg;
    Arena       persistent;
    Arena       frame;
    Scene       scene;
    SdfProgram  prog;
    Framebuffer fb;
} App;

void app_init(App *app, const AppConfig *cfg);
void app_destroy(App *app);
void app_build_scene(App *app);
float app_building_radius(const App *app);
float app_auto_dist(const App *app);
void  app_fit_view(App *app, float dist);
void  app_camera(App *app, Camera *cam, float yaw_deg);

int cmd_render(App *app);
int cmd_check(App *app);
int cmd_bench(App *app);
int cmd_anim(App *app);
int cmd_view(App *app);

#endif
