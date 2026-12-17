#include "app/config.h"

#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "mem/arena.h"

#define CONFIG_STORAGE KIB(64)
#define LINE_MAX_LEN   512

static uint8_t g_storage[CONFIG_STORAGE];
static Arena   g_strings;

static char *store_string(const char *s)
{
    if (!g_strings.base)
        arena_init_buffer(&g_strings, g_storage, sizeof(g_storage), "config-strings");
    size_t n = strlen(s) + 1;
    char *p = arena_alloc(&g_strings, n, 1);
    memcpy(p, s, n);
    return p;
}

static char *trim(char *s)
{
    while (isspace((unsigned char)*s))
        s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1]))
        *--e = 0;
    return s;
}

bool config_load(AppConfig *cfg, const char *path, char *err, size_t err_len)
{
    FILE *f = fopen(path, "r");
    if (!f) {
        snprintf(err, err_len, "не удалось открыть файл конфигурации '%s'", path);
        return false;
    }

    struct stat st;
    if (fstat(fileno(f), &st) == 0 && S_ISDIR(st.st_mode)) {
        fclose(f);
        snprintf(err, err_len, "'%s' — каталог, а не файл параметров", path);
        return false;
    }

    char line[LINE_MAX_LEN];
    int lineno = 0;
    bool ok = true;
    while (ok && fgets(line, sizeof(line), f)) {
        lineno++;
        char *hash = strchr(line, '#');
        if (hash)
            *hash = 0;
        char *s = trim(line);
        if (!*s)
            continue;
        char *eq = strchr(s, '=');
        if (!eq) {
            snprintf(err, err_len, "%s:%d: ожидается 'ключ = значение'", path, lineno);
            ok = false;
            break;
        }
        *eq = 0;
        char *key = trim(s);
        char *value = store_string(trim(eq + 1));
        char sub[256];
        if (!args_apply(cfg, key, value, sub, sizeof(sub))) {
            snprintf(err, err_len, "%s:%d: %s", path, lineno, sub);
            ok = false;
        }
    }
    if (ok && ferror(f)) {
        snprintf(err, err_len, "ошибка чтения файла параметров '%s'", path);
        ok = false;
    }
    fclose(f);
    return ok;
}

const char *config_presets_dir(void)
{
    const char *env = getenv("SDFR_PRESETS");
    return env && *env ? env : "presets";
}

bool config_load_preset(AppConfig *cfg, const char *name, char *err, size_t err_len)
{
    char path[512];
    snprintf(path, sizeof(path), "%s/%s.cfg", config_presets_dir(), name);
    return config_load(cfg, path, err, err_len);
}

static void preset_description(const char *path, char *out, size_t len)
{
    out[0] = 0;
    FILE *f = fopen(path, "r");
    if (!f)
        return;
    char line[LINE_MAX_LEN];
    if (fgets(line, sizeof(line), f) && line[0] == '#')
        snprintf(out, len, "%s", trim(line + 1));
    fclose(f);
}

void config_list_presets(FILE *out)
{
    const char *dir = config_presets_dir();
    DIR *d = opendir(dir);
    if (!d) {
        fprintf(out, "каталог пресетов '%s' не найден (переменная SDFR_PRESETS задаёт путь)\n", dir);
        return;
    }
    fprintf(out, "Пресеты в '%s':\n", dir);
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        size_t n = strlen(e->d_name);
        if (n < 5 || strcmp(e->d_name + n - 4, ".cfg"))
            continue;
        char path[512], desc[256];
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        preset_description(path, desc, sizeof(desc));
        fprintf(out, "  %-16.*s %s\n", (int)(n - 4), e->d_name, desc);
    }
    closedir(d);
}
