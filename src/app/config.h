#ifndef SDFR_CONFIG_H
#define SDFR_CONFIG_H

#include "app/args.h"

bool config_load(AppConfig *cfg, const char *path, char *err, size_t err_len);
bool config_load_preset(AppConfig *cfg, const char *name, char *err, size_t err_len);
void config_list_presets(FILE *out);
const char *config_presets_dir(void);

#endif
