#include "app/args.h"
#include "app/config.h"

#include <errno.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

typedef enum OptType {
    OPT_INT,
    OPT_FLOAT,
    OPT_STR,
    OPT_BOOL,
    OPT_FLAG,
    OPT_SIZE,
    OPT_ROOF,
    OPT_VIEW,
    OPT_MODE,
    OPT_CONFIG,
    OPT_PRESET,
    OPT_ANIM,
} OptType;

typedef struct OptDef {
    const char *name;
    char        short_name;
    OptType     type;
    size_t      offset;
    const char *group;
    const char *help;
    double      min;
    double      max;
} OptDef;

#define OFF(field) offsetof(AppConfig, field)

#define SIZE_MIN   16
#define SIZE_MAX_W 3840
#define SIZE_MAX_H 2160

static const OptDef OPTIONS[] = {
    { "preset",       'p', OPT_PRESET, 0,                          "Конфигурация", "загрузить пресет presets/<имя>.cfg", 0, 0 },
    { "config",       'c', OPT_CONFIG, 0,                          "Конфигурация", "загрузить параметры из файла ключ = значение", 0, 0 },

    { "output",       'o', OPT_STR,   OFF(output),                 "Вывод",  "файл изображения: .png, .bmp или .ppm", 0, 0 },
    { "size",         's', OPT_SIZE,  OFF(width),                  "Вывод",  "размер кадра ШxВ, от 16x16 до 3840x2160", 0, 0 },
    { "view",          0,  OPT_VIEW,  OFF(render.view),            "Вывод",  "shaded | steps | depth", 0, 0 },
    { "dump-program",  0,  OPT_FLAG,  OFF(dump_program),           "Вывод",  "напечатать скомпилированную SDF-программу", 0, 0 },
    { "quiet",        'q', OPT_FLAG,  OFF(quiet),                  "Вывод",  "минимум сообщений", 0, 0 },
    { "no-color",      0,  OPT_FLAG,  OFF(no_color),               "Вывод",  "без цветного вывода (также переменная NO_COLOR)", 0, 0 },

    { "floors",       'f', OPT_INT,   OFF(building.floors),        "Здание", "число этажей", 1, 40 },
    { "floor-height",  0,  OPT_FLOAT, OFF(building.floor_h),       "Здание", "высота этажа, м", 2.5, 6 },
    { "house-width",   0,  OPT_FLOAT, OFF(building.width),         "Здание", "ширина фасада, м", 4, 120 },
    { "house-depth",   0,  OPT_FLOAT, OFF(building.depth),         "Здание", "глубина здания, м", 4, 120 },
    { "win-front",     0,  OPT_INT,   OFF(building.win_front),     "Здание", "окон на этаже по фасаду", 0, 40 },
    { "win-side",      0,  OPT_INT,   OFF(building.win_side),      "Здание", "окон на этаже по торцу", 0, 40 },
    { "win-width",     0,  OPT_FLOAT, OFF(building.win_w),         "Здание", "ширина окна, м", 0.4, 4 },
    { "win-height",    0,  OPT_FLOAT, OFF(building.win_h),         "Здание", "высота окна, м", 0.4, 5 },
    { "plinth",        0,  OPT_BOOL,  OFF(building.plinth),        "Здание", "цоколь (--no-plinth отключает)", 0, 0 },
    { "roof",         'r', OPT_ROOF,  OFF(building.roof),          "Здание", "flat | gable | hip", 0, 0 },
    { "roof-height",   0,  OPT_FLOAT, OFF(building.roof_h),        "Здание", "высота крыши, м", 0.5, 20 },
    { "door",          0,  OPT_BOOL,  OFF(building.door),          "Здание", "вход с дверью (--no-door)", 0, 0 },
    { "balconies",     0,  OPT_INT,   OFF(building.balcony_every), "Здание", "балконы через N этажей, 0 — нет", 0, 40 },
    { "cornices",      0,  OPT_BOOL,  OFF(building.cornices),      "Здание", "межэтажные карнизы (--no-cornices)", 0, 0 },
    { "columns",       0,  OPT_INT,   OFF(building.columns),       "Здание", "колонн у входа, 0 — без портика", 0, 12 },

    { "yaw",           0,  OPT_FLOAT, OFF(yaw),                    "Камера", "азимут, градусы", -360, 360 },
    { "pitch",         0,  OPT_FLOAT, OFF(pitch),                  "Камера", "наклон, градусы", -10, 85 },
    { "dist",          0,  OPT_FLOAT, OFF(dist),                   "Камера", "дистанция, м; 0 — подобрать по размеру здания", 0, 1000 },
    { "fov",           0,  OPT_FLOAT, OFF(fov),                    "Камера", "угол обзора по вертикали, градусы", 20, 100 },

    { "mode",         'm', OPT_MODE,  OFF(render.mode),            "Рендер", "simd | scalar — ASM-SIMD или C-скаляр", 0, 0 },
    { "steps",         0,  OPT_INT,   OFF(render.max_steps),       "Рендер", "максимум шагов марширования", 32, 512 },
    { "shadows",       0,  OPT_BOOL,  OFF(render.shadows),         "Рендер", "мягкие тени (--no-shadows)", 0, 0 },
    { "ao",            0,  OPT_BOOL,  OFF(render.ao),              "Рендер", "ambient occlusion (--no-ao)", 0, 0 },
    { "fog",           0,  OPT_BOOL,  OFF(render.fog),             "Рендер", "воздушная перспектива (--no-fog)", 0, 0 },
    { "aa",            0,  OPT_INT,   OFF(render.aa),              "Рендер", "сглаживание: N x N лучей на пиксель", 1, 4 },
    { "bound",         0,  OPT_BOOL,  OFF(building.bound),         "Рендер", "ограничивающий объём здания (--no-bound)", 0, 0 },

    { "runs",          0,  OPT_INT,   OFF(runs),                   "Бенчмарк", "число прогонов каждого режима", 1, 64 },
    { "csv",           0,  OPT_STR,   OFF(csv),                    "Бенчмарк", "дописать результаты в CSV-файл", 0, 0 },
    { "save-images",   0,  OPT_FLAG,  OFF(save_images),            "Бенчмарк", "сохранить кадры C, ASM и карту разницы", 0, 0 },

    { "frames",        0,  OPT_INT,   OFF(frames),                 "Анимация", "число кадров", 1, 10000 },
    { "anim",          0,  OPT_ANIM,  OFF(anim),                   "Анимация", "orbit — облёт, grow — рост по этажам с облётом", 0, 0 },
    { "fps",           0,  OPT_INT,   OFF(fps),                    "Анимация", "частота кадров для подсказки ffmpeg", 1, 120 },
};

void app_config_defaults(AppConfig *cfg)
{
    memset(cfg, 0, sizeof(*cfg));
    cfg->cmd = CMD_RENDER;
    cfg->output = "out.png";
    cfg->width = 960;
    cfg->height = 540;
    building_defaults(&cfg->building);
    render_defaults(&cfg->render);
    cfg->yaw = 35.0f;
    cfg->pitch = 12.0f;
    cfg->dist = 0.0f;
    cfg->fov = 45.0f;
    cfg->runs = 5;
    cfg->frames = 120;
    cfg->anim = ANIM_ORBIT;
    cfg->fps = 30;
}

static const OptDef *find_long(const char *name, size_t len)
{
    for (size_t i = 0; i < ARRAY_LEN(OPTIONS); i++)
        if (strlen(OPTIONS[i].name) == len && strncmp(OPTIONS[i].name, name, len) == 0)
            return &OPTIONS[i];
    return NULL;
}

static const OptDef *find_short(char c)
{
    for (size_t i = 0; i < ARRAY_LEN(OPTIONS); i++)
        if (OPTIONS[i].short_name == c)
            return &OPTIONS[i];
    return NULL;
}

static bool parse_bool(const char *v, bool *out)
{
    if (!strcmp(v, "1") || !strcmp(v, "yes") || !strcmp(v, "true") || !strcmp(v, "on") || !strcmp(v, "да")) {
        *out = true;
        return true;
    }
    if (!strcmp(v, "0") || !strcmp(v, "no") || !strcmp(v, "false") || !strcmp(v, "off") || !strcmp(v, "нет")) {
        *out = false;
        return true;
    }
    return false;
}

static bool out_of_range(const OptDef *o, double x, const char *text, char *err, size_t err_len)
{
    if (o->min == 0.0 && o->max == 0.0)
        return false;
    if (x >= o->min && x <= o->max)
        return false;
    snprintf(err, err_len, "--%s %s: вне допустимого диапазона %g…%g, кадр с таким значением не строится",
             o->name, text, o->min, o->max);
    return true;
}

static bool set_value(AppConfig *cfg, const OptDef *o, const char *v, char *err, size_t err_len)
{
    void *field = (char *)cfg + o->offset;
    char *end = NULL;
    errno = 0;
    switch (o->type) {
    case OPT_INT: {
        long x = strtol(v, &end, 10);
        if (errno || end == v || *end)
            goto bad;
        if (out_of_range(o, (double)x, v, err, err_len))
            return false;
        *(int *)field = (int)x;
        return true;
    }
    case OPT_FLOAT: {
        float x = strtof(v, &end);
        if (errno || end == v || *end || x != x)
            goto bad;
        if (out_of_range(o, (double)x, v, err, err_len))
            return false;
        *(float *)field = x;
        return true;
    }
    case OPT_STR:
        *(const char **)field = v;
        return true;
    case OPT_BOOL:
    case OPT_FLAG:
        if (!parse_bool(v, (bool *)field))
            goto bad;
        return true;
    case OPT_SIZE: {
        int w, h;
        char tail;
        if (sscanf(v, "%dx%d%c", &w, &h, &tail) != 2)
            goto bad;
        if (w < SIZE_MIN || h < SIZE_MIN || w > SIZE_MAX_W || h > SIZE_MAX_H) {
            snprintf(err, err_len, "--size %s: допустимо от %dx%d до %dx%d, %s",
                     v, SIZE_MIN, SIZE_MIN, SIZE_MAX_W, SIZE_MAX_H,
                     (w < SIZE_MIN || h < SIZE_MIN) ? "в таком маленьком кадре здание не разглядеть"
                                                    : "кадр большего размера не помещается в память рендера");
            return false;
        }
        cfg->width = w;
        cfg->height = h;
        return true;
    }
    case OPT_ROOF:
        if (!strcmp(v, "flat"))       *(RoofType *)field = ROOF_FLAT;
        else if (!strcmp(v, "gable")) *(RoofType *)field = ROOF_GABLE;
        else if (!strcmp(v, "hip"))   *(RoofType *)field = ROOF_HIP;
        else goto bad;
        return true;
    case OPT_VIEW:
        if (!strcmp(v, "shaded"))     *(RenderView *)field = VIEW_SHADED;
        else if (!strcmp(v, "steps")) *(RenderView *)field = VIEW_STEPS;
        else if (!strcmp(v, "depth")) *(RenderView *)field = VIEW_DEPTH;
        else goto bad;
        return true;
    case OPT_ANIM:
        if (!strcmp(v, "orbit"))      *(AnimMode *)field = ANIM_ORBIT;
        else if (!strcmp(v, "grow"))  *(AnimMode *)field = ANIM_GROW;
        else goto bad;
        return true;
    case OPT_CONFIG:
        return config_load(cfg, v, err, err_len);
    case OPT_PRESET:
        return config_load_preset(cfg, v, err, err_len);
    case OPT_MODE:
        if (!strcmp(v, "simd"))        *(RenderMode *)field = RENDER_SIMD;
        else if (!strcmp(v, "scalar")) *(RenderMode *)field = RENDER_SCALAR;
        else goto bad;
        return true;
    }
bad:
    snprintf(err, err_len, "некорректное значение '%s' для параметра --%s", v, o->name);
    return false;
}

bool args_apply(AppConfig *cfg, const char *name, const char *value, char *err, size_t err_len)
{
    const OptDef *o = find_long(name, strlen(name));
    if (!o) {
        snprintf(err, err_len, "неизвестный параметр '%s'", name);
        return false;
    }
    return set_value(cfg, o, value, err, err_len);
}

static bool parse_command(AppConfig *cfg, const char *s)
{
    static const struct { const char *name; Command cmd; } CMDS[] = {
        { "render", CMD_RENDER }, { "help", CMD_HELP }, { "version", CMD_VERSION },
        { "check", CMD_CHECK }, { "bench", CMD_BENCH }, { "presets", CMD_PRESETS },
        { "anim", CMD_ANIM }, { "view", CMD_VIEW },
    };
    for (size_t i = 0; i < ARRAY_LEN(CMDS); i++)
        if (!strcmp(s, CMDS[i].name)) {
            cfg->cmd = CMDS[i].cmd;
            return true;
        }
    return false;
}

bool args_parse(AppConfig *cfg, int argc, char **argv, char *err, size_t err_len)
{
    int i = 1;
    if (i < argc && argv[i][0] != '-') {
        if (!parse_command(cfg, argv[i])) {
            snprintf(err, err_len, "неизвестная команда '%s' (см. sdfr help)", argv[i]);
            return false;
        }
        i++;
    }
    if (cfg->cmd == CMD_BENCH || cfg->cmd == CMD_ANIM) {
        cfg->width = 640;
        cfg->height = 360;
    }
    if (cfg->cmd == CMD_ANIM)
        cfg->output = "frames/frame_%04d.png";

    for (; i < argc; i++) {
        const char *arg = argv[i];
        const OptDef *o = NULL;
        const char *value = NULL;

        if (!strcmp(arg, "-h") || !strcmp(arg, "--help")) {
            cfg->cmd = CMD_HELP;
            return true;
        }
        if (arg[0] == '-' && arg[1] == '-') {
            const char *name = arg + 2;
            const char *eq = strchr(name, '=');
            size_t len = eq ? (size_t)(eq - name) : strlen(name);
            o = find_long(name, len);
            if (!o && len > 3 && !strncmp(name, "no-", 3)) {
                o = find_long(name + 3, len - 3);
                if (o && o->type == OPT_BOOL && !eq) {
                    *(bool *)((char *)cfg + o->offset) = false;
                    continue;
                }
                o = NULL;
            }
            if (!o) {
                snprintf(err, err_len, "неизвестный параметр '%.*s'", (int)(len + 2), arg);
                return false;
            }
            if (eq)
                value = eq + 1;
        } else if (arg[0] == '-' && arg[1] && !arg[2]) {
            o = find_short(arg[1]);
            if (!o) {
                snprintf(err, err_len, "неизвестный ключ '%s'", arg);
                return false;
            }
        } else {
            snprintf(err, err_len, "лишний аргумент '%s'", arg);
            return false;
        }

        if (!value && (o->type == OPT_BOOL || o->type == OPT_FLAG))
            value = "yes";
        if (!value) {
            if (i + 1 >= argc) {
                snprintf(err, err_len, "параметру --%s нужно значение", o->name);
                return false;
            }
            value = argv[++i];
        }
        if (!set_value(cfg, o, value, err, err_len))
            return false;
    }
    return true;
}

void args_print_help(FILE *out)
{
    fprintf(out,
            "sdfr %s — программный SDF-рендерер параметрического здания\n\n"
            "Использование:\n"
            "  sdfr [команда] [параметры]\n\n"
            "Команды:\n"
            "  render    отрисовать один кадр (по умолчанию)\n"
            "  view      интерактивное окно SDL2 (сборка make SDL=1)\n"
            "  anim      серия кадров для видео (облёт или рост здания)\n"
            "  bench     бенчмарк: C-скаляр против ASM-SIMD (по умолчанию 640x360)\n"
            "  presets   список готовых пресетов зданий\n"
            "  check     самопроверка SIMD-модуля против скалярного C\n"
            "  help      эта справка\n"
            "  version   версия программы\n",
            SDFR_VERSION);

    const char *group = NULL;
    for (size_t i = 0; i < ARRAY_LEN(OPTIONS); i++) {
        const OptDef *o = &OPTIONS[i];
        if (!group || strcmp(group, o->group)) {
            group = o->group;
            fprintf(out, "\n%s:\n", group);
        }
        char left[48];
        if (o->short_name)
            snprintf(left, sizeof(left), "-%c, --%s", o->short_name, o->name);
        else
            snprintf(left, sizeof(left), "    --%s", o->name);
        if (o->min != 0.0 || o->max != 0.0)
            fprintf(out, "  %-24s %s [%g…%g]\n", left, o->help, o->min, o->max);
        else
            fprintf(out, "  %-24s %s\n", left, o->help);
    }
    fprintf(out, "\nПример:\n  sdfr render --floors 9 --roof hip --balconies 3 -o house.png\n"
                 "  sdfr render --preset stalinka --yaw -20 -o stalinka.png\n"
                 "  sdfr bench --runs 7 --csv bench.csv\n"
                 "  sdfr anim --preset tower --anim grow --frames 90 -s 1280x720\n"
                 "\nПараметры применяются слева направо: то, что указано после --preset/--config,\n"
                 "переопределяет значения из файла.\n");
}
