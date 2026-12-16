#include <stdio.h>

#include "app/app.h"
#include "app/console.h"

#ifndef HAVE_SDL

int cmd_view(App *app)
{
    UNUSED(app);
    fprintf(stderr, "sdfr собран без SDL2. Установите libsdl2-dev и пересоберите: make clean && make SDL=1\n");
    return 1;
}

#else

#include <SDL.h>

#include "core/timer.h"
#include "io/image.h"
#include "scene/building.h"

typedef struct Viewer {
    App          *app;
    SDL_Window   *window;
    SDL_Renderer *renderer;
    SDL_Texture  *texture;
    Framebuffer   fb;
    int           scale;
    float         yaw, pitch, dist;
    bool          dirty;
    bool          rebuild;
    double        last_ms;
} Viewer;

static void viewer_resize(Viewer *v)
{
    App *app = v->app;
    int w = app->cfg.width / v->scale, h = app->cfg.height / v->scale;
    if (v->texture)
        SDL_DestroyTexture(v->texture);
    v->texture = SDL_CreateTexture(v->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
    if (!v->texture)
        die("SDL_CreateTexture: %s", SDL_GetError());
    v->fb.width = w;
    v->fb.height = h;
    v->dirty = true;
}

static void viewer_title(Viewer *v)
{
    const AppConfig *cfg = &v->app->cfg;
    char title[256];
    snprintf(title, sizeof(title), "sdfr — %d эт., крыша %s | %s | %dx%d | %.0f мс (%.1f кадр/с)",
             cfg->building.floors, roof_name(cfg->building.roof), render_mode_name(cfg->render.mode),
             v->fb.width, v->fb.height, v->last_ms, 1000.0 / (v->last_ms > 0.0 ? v->last_ms : 1.0));
    SDL_SetWindowTitle(v->window, title);
}

static void viewer_render(Viewer *v)
{
    App *app = v->app;
    if (v->rebuild) {
        app_build_scene(app);
        v->rebuild = false;
    }
    Camera cam;
    float aspect = (float)v->fb.width / (float)v->fb.height;
    v->dist = clampf(v->dist, app_building_radius(app) * 1.05f, 4.0f * app_auto_dist(app));
    app_fit_view(app, v->dist);
    float h = building_total_height(&app->cfg.building);
    camera_orbit(&cam, v3(0, h * 0.45f, 0), v->dist, v->yaw, v->pitch, app->cfg.fov, aspect);

    RenderStats st;
    render_frame(&app->prog, &cam, &app->cfg.render, &v->fb, &app->frame, &st);
    v->last_ms = st.seconds * 1e3;
    SDL_UpdateTexture(v->texture, NULL, v->fb.pixels, v->fb.width * (int)sizeof(uint32_t));
    v->dirty = false;
    viewer_title(v);
}

static void viewer_help(void)
{
    printf("Управление окном:\n"
           "  мышь (ЛКМ) / стрелки — вращать камеру, колесо / PgUp PgDn — приблизить\n"
           "  + / -  — этажи,  R — тип крыши,  B — балконы,  C — карнизы,  D — вход\n"
           "  M — режим C / ASM,  1..4 — масштаб рендера,  T — тени,  O — AO\n"
           "  P — сохранить снимок screenshot.png,  H — эта справка,  Esc — выход\n");
    fflush(stdout);
}

static void handle_key(Viewer *v, SDL_Keycode key, bool *running)
{
    AppConfig *cfg = &v->app->cfg;
    BuildingParams *bp = &cfg->building;
    switch (key) {
    case SDLK_ESCAPE: case SDLK_q: *running = false; return;
    case SDLK_LEFT:   v->yaw -= 10.0f; break;
    case SDLK_RIGHT:  v->yaw += 10.0f; break;
    case SDLK_UP:     v->pitch = clampf(v->pitch + 5.0f, -10.0f, 85.0f); break;
    case SDLK_DOWN:   v->pitch = clampf(v->pitch - 5.0f, -10.0f, 85.0f); break;
    case SDLK_PAGEUP:   v->dist *= 0.9f; break;
    case SDLK_PAGEDOWN: v->dist *= 1.1f; break;
    case SDLK_PLUS: case SDLK_EQUALS: case SDLK_KP_PLUS:
        if (bp->floors < 60) { bp->floors++; v->rebuild = true; }
        break;
    case SDLK_MINUS: case SDLK_KP_MINUS:
        if (bp->floors > 1) { bp->floors--; v->rebuild = true; }
        break;
    case SDLK_r: bp->roof = (RoofType)((bp->roof + 1) % 3); v->rebuild = true; break;
    case SDLK_b: bp->balcony_every = bp->balcony_every ? 0 : 2; v->rebuild = true; break;
    case SDLK_c: bp->cornices = !bp->cornices; v->rebuild = true; break;
    case SDLK_d: bp->door = !bp->door; v->rebuild = true; break;
    case SDLK_m:
        cfg->render.mode = cfg->render.mode == RENDER_SIMD ? RENDER_SCALAR : RENDER_SIMD;
        break;
    case SDLK_t: cfg->render.shadows = !cfg->render.shadows; break;
    case SDLK_o: cfg->render.ao = !cfg->render.ao; break;
    case SDLK_1: case SDLK_2: case SDLK_3: case SDLK_4:
        v->scale = (int)(key - SDLK_0);
        viewer_resize(v);
        break;
    case SDLK_p:
        if (image_write(&v->fb, "screenshot.png", &v->app->frame))
            printf("снимок сохранён: screenshot.png\n");
        return;
    case SDLK_h: viewer_help(); return;
    default: return;
    }
    v->dirty = true;
}

int cmd_view(App *app)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0)
        die("SDL_Init: %s", SDL_GetError());

    Viewer v = { .app = app, .scale = 2, .yaw = app->cfg.yaw, .pitch = app->cfg.pitch, .rebuild = true };
    v.window = SDL_CreateWindow("sdfr", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                app->cfg.width, app->cfg.height, SDL_WINDOW_SHOWN);
    if (!v.window)
        die("SDL_CreateWindow: %s", SDL_GetError());
    v.renderer = SDL_CreateRenderer(v.window, -1, 0);
    if (!v.renderer)
        die("SDL_CreateRenderer: %s", SDL_GetError());

    app_build_scene(app);
    v.rebuild = false;
    v.dist = app_auto_dist(app);
    v.fb.pixels = app->fb.pixels;
    viewer_resize(&v);
    viewer_help();

    bool running = true, dragging = false;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            switch (e.type) {
            case SDL_QUIT:
                running = false;
                break;
            case SDL_KEYDOWN:
                handle_key(&v, e.key.keysym.sym, &running);
                break;
            case SDL_MOUSEBUTTONDOWN:
                dragging = e.button.button == SDL_BUTTON_LEFT;
                break;
            case SDL_MOUSEBUTTONUP:
                dragging = false;
                break;
            case SDL_MOUSEMOTION:
                if (dragging) {
                    v.yaw -= (float)e.motion.xrel * 0.4f;
                    v.pitch = clampf(v.pitch + (float)e.motion.yrel * 0.3f, -10.0f, 85.0f);
                    v.dirty = true;
                }
                break;
            case SDL_MOUSEWHEEL:
                v.dist *= e.wheel.y > 0 ? 0.9f : 1.1f;
                v.dirty = true;
                break;
            }
        }
        if (v.dirty || v.rebuild) {
            viewer_render(&v);
            SDL_RenderClear(v.renderer);
            SDL_RenderCopy(v.renderer, v.texture, NULL, NULL);
            SDL_RenderPresent(v.renderer);
        } else {
            SDL_Delay(10);
        }
    }

    SDL_DestroyTexture(v.texture);
    SDL_DestroyRenderer(v.renderer);
    SDL_DestroyWindow(v.window);
    SDL_Quit();
    return 0;
}

#endif
