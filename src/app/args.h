#ifndef SDFR_ARGS_H
#define SDFR_ARGS_H

#include <stdio.h>

#include "core/common.h"
#include "render/render.h"
#include "scene/building.h"

typedef enum Command {
    CMD_RENDER = 0,
    CMD_HELP,
    CMD_VERSION,
    CMD_CHECK,
    CMD_BENCH,
    CMD_PRESETS,
    CMD_ANIM,
    CMD_VIEW,
} Command;

typedef enum AnimMode {
    ANIM_ORBIT = 0,
    ANIM_GROW,
} AnimMode;

typedef struct AppConfig {
    Command        cmd;
    const char    *output;
    int            width;
    int            height;
    BuildingParams building;
    RenderSettings render;
    float          yaw;
    float          pitch;
    float          dist;
    float          fov;
    bool           dump_program;
    bool           quiet;
    bool           no_color;
    int            runs;
    const char    *csv;
    bool           save_images;
    int            frames;
    AnimMode       anim;
    int            fps;
} AppConfig;

void app_config_defaults(AppConfig *cfg);
bool args_parse(AppConfig *cfg, int argc, char **argv, char *err, size_t err_len);
bool args_apply(AppConfig *cfg, const char *name, const char *value, char *err, size_t err_len);
void args_print_help(FILE *out);

#endif
