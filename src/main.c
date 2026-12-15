#include <stdio.h>

#include "app/app.h"
#include "app/args.h"
#include "app/config.h"
#include "app/console.h"

int main(int argc, char **argv)
{
    AppConfig cfg;
    app_config_defaults(&cfg);

    char err[256];
    if (!args_parse(&cfg, argc, argv, err, sizeof(err))) {
        fprintf(stderr, "sdfr: %s\n", err);
        return 2;
    }

    console_init(!cfg.no_color, cfg.quiet);

    switch (cfg.cmd) {
    case CMD_HELP:
        args_print_help(stdout);
        return 0;
    case CMD_VERSION:
        printf("sdfr %s\n", SDFR_VERSION);
        return 0;
    case CMD_PRESETS:
        config_list_presets(stdout);
        return 0;
    default:
        break;
    }

    App app;
    app_init(&app, &cfg);
    int rc = 0;
    switch (cfg.cmd) {
    case CMD_RENDER:
        rc = cmd_render(&app);
        break;
    case CMD_CHECK:
        rc = cmd_check(&app);
        break;
    case CMD_BENCH:
        rc = cmd_bench(&app);
        break;
    case CMD_ANIM:
        rc = cmd_anim(&app);
        break;
    case CMD_VIEW:
        rc = cmd_view(&app);
        break;
    default:
        break;
    }
    app_destroy(&app);
    return rc;
}
