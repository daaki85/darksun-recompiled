/*
 * pointer_test.c - test tools for the mouse pointer (pointer_test.h): the trace, the window shots and
 * the self-test. Off unless DS_POINTER_TRACE, DS_WINDOW_SHOTS or DS_POINTER_SELFTEST is set.
 */
#include "pointer_test.h"
#include "wide.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define make_dir(p) _mkdir(p)
#else
#define make_dir(p) mkdir(p, 0755)
#endif

static FILE *trace_file;
static char shots_dir[1024];
static int inited, selftest;
static SDL_Window *window;
static SDL_Renderer *renderer;

/* The raw window point of each mouse event, taken before the renderer's own watch rewrites it into
 * logical coordinates, with the logical size in force then (events are handled in the order they came). */
typedef struct { uint32_t type; int wx, wy, lw, lh; } Raw;
static Raw raws[256];
static int raw_r, raw_w;
static const char *answer = "";
static int drawn, drawn_x, drawn_y, drawn_scale;
static unsigned shot_number;
static double shot_at = -1;
static char shot_step[128];
static unsigned misses_before;

static int is_mouse(uint32_t t)
{
    return t == SDL_MOUSEMOTION || t == SDL_MOUSEBUTTONDOWN || t == SDL_MOUSEBUTTONUP || t == SDL_MOUSEWHEEL;
}

static int SDLCALL raw_watch(void *data, SDL_Event *e)
{
    (void)data;
    if (!is_mouse(e->type)) return 1;
    Raw r = { e->type, 0, 0, 0, 0 };
    if (e->type == SDL_MOUSEMOTION) { r.wx = e->motion.x; r.wy = e->motion.y; }
    else if (e->type == SDL_MOUSEWHEEL) SDL_GetMouseState(&r.wx, &r.wy);
    else { r.wx = e->button.x; r.wy = e->button.y; }
    if (renderer) SDL_RenderGetLogicalSize(renderer, &r.lw, &r.lh);
    int n = (raw_w + 1) % 256;
    if (n == raw_r) raw_r = (raw_r + 1) % 256;      /* (full: the oldest goes) */
    raws[raw_w] = r; raw_w = n;
    return 1;
}

/* The hand: the system's own pointer in window pixels, and its buttons. SDL's own record is the last point it
 * saw, which a resize or full screen leaves behind on Windows (the window moves or grows under a still
 * hand); there the system is asked, less the difference between its answer and SDL's own point at the last
 * move (the window's place as SDL reports it is that of its frame, some pixels from the picture's corner:
 * 8 on the Windows runner). Elsewhere SDL's record (a window without a window manager reports a place that
 * is not where it is shown, and Wayland has no global pointer). */
#ifdef _WIN32
static int hand_dx, hand_dy, hand_pushing;
static int SDLCALL hand_watch(void *data, SDL_Event *e)
{
    SDL_Window *win = data;
    if (e->type == SDL_MOUSEMOTION && !hand_pushing && e->motion.windowID == SDL_GetWindowID(win)) {
        int gx, gy, wx, wy;
        SDL_GetGlobalMouseState(&gx, &gy);
        SDL_GetWindowPosition(win, &wx, &wy);
        hand_dx = gx - wx - e->motion.x;
        hand_dy = gy - wy - e->motion.y;
    }
    return 1;
}
#endif

uint32_t host_hand(SDL_Window *win, int *x, int *y)
{
#ifdef _WIN32
    int gx, gy, wx = 0, wy = 0;
    uint32_t b = SDL_GetGlobalMouseState(&gx, &gy);
    if (win) SDL_GetWindowPosition(win, &wx, &wy);
    *x = gx - wx - hand_dx;
    *y = gy - wy - hand_dy;
    return b;
#else
    (void)win;
    return SDL_GetMouseState(x, y);
#endif
}

/* A move of the hand to its place now (host_hand), as the window takes it from the system: a resize. */
void host_hand_again(SDL_Window *win)
{
    SDL_Event m;
    memset(&m, 0, sizeof m);
    m.type = SDL_MOUSEMOTION;
    m.motion.windowID = SDL_GetWindowID(win);
    int ww, wh;
    m.motion.state = host_hand(win, &m.motion.x, &m.motion.y);
    SDL_GetWindowSize(win, &ww, &wh);
    if (m.motion.x < 0 || m.motion.y < 0 || m.motion.x >= ww || m.motion.y >= wh) return;
#ifdef _WIN32
    hand_pushing = 1;
#endif
    SDL_PushEvent(&m);
#ifdef _WIN32
    hand_pushing = 0;
#endif
}

static void header(void)
{
    fprintf(trace_file, "t,line,sdl,win_x,win_y,logical_w,logical_h,logical_x,logical_y,answer,game_x,game_y,dropped,"
            "driver_x,driver_y,view,screen,zoom,game_drew_x,game_drew_y,game_tip_x,game_tip_y,mode,own_pointer,cover,"
            "host_map,off_game,ours_drawn,ours_x,ours_y,ours_scale,ours_win_x,ours_win_y,hand_win_x,hand_win_y,"
            "window_w,window_h,full,lock_misses\n");
}

void ptest_init(SDL_Window *win)
{
    window = win;
    if (inited) return;
    inited = 1;
#ifdef _WIN32
    if (win) SDL_AddEventWatch(hand_watch, win);   /* (before the renderer's, which makes the point logical) */
#endif
    selftest = getenv("DS_POINTER_SELFTEST") && atoi(getenv("DS_POINTER_SELFTEST")) > 0;
    const char *t = getenv("DS_POINTER_TRACE"), *s = getenv("DS_WINDOW_SHOTS");
    if (selftest) {
        static char dir[1024];
        const char *d = getenv("DS_POINTER_SELFTEST_DIR");
        snprintf(dir, sizeof dir, "%s", d && *d ? d : "pointer-selftest");
        make_dir(dir);
        static char tp[1100];
        if (!t) { snprintf(tp, sizeof tp, "%s/trace.csv", dir); t = tp; }
        if (!s) s = dir;
    }
    if (t && *t) {
        trace_file = fopen(t, "w");
        if (trace_file) header();
        else fprintf(stderr, "[pointer-test] cannot write the trace %s\n", t);
    }
    if (s && *s) { snprintf(shots_dir, sizeof shots_dir, "%s", s); make_dir(shots_dir); }
    if (trace_file || shots_dir[0]) {
        if (win) SDL_AddEventWatch(raw_watch, NULL);
        fprintf(stderr, "[pointer-test] trace %s, window shots %s%s\n", t ? t : "off", shots_dir[0] ? shots_dir : "off",
                selftest ? ", self-test" : "");
    }
}

void ptest_renderer(SDL_Renderer *ren) { renderer = ren; }
int ptest_tracing(void) { return trace_file != NULL; }
int ptest_shots(void) { return shots_dir[0] != 0; }
void ptest_answer(const char *who) { answer = who; }
void ptest_drawn(int x, int y, int scale) { drawn = 1; drawn_x = x; drawn_y = y; drawn_scale = scale; }
void ptest_frame_begin(void) { drawn = 0; }

static void report_now(PointerReport *r)
{
    memset(r, 0, sizeof *r);
    r->view = "43";
    if (wide_enabled()) wide_pointer_report(r);
    r->drawn = drawn; r->drawn_x = drawn_x; r->drawn_y = drawn_y; r->drawn_scale = drawn_scale;
}

static void canvas_to_window(int cx, int cy, int *wx, int *wy)
{
    float x = (float)cx, y = (float)cy;
    int ox, oy;
    if (renderer) { SDL_RenderLogicalToWindow(renderer, x, y, &ox, &oy); *wx = ox; *wy = oy; }
    else { *wx = cx; *wy = cy; }
}

static void window_state(int *w, int *h, int *full)
{
    *w = *h = *full = 0;
    if (!window) return;
    SDL_GetWindowSize(window, w, h);
    *full = (SDL_GetWindowFlags(window) & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP)) != 0;
}

void ptest_mouse_event(const SDL_Event *e, int gx, int gy, const char *dropped)
{
    if (!is_mouse(e->type)) return;
    Raw r = { e->type, -1, -1, 0, 0 };
    while (raw_r != raw_w) {                       /* (the raw copy of this event: the first of its type) */
        Raw c = raws[raw_r]; raw_r = (raw_r + 1) % 256;
        if (c.type == e->type) { r = c; break; }
    }
    if (!trace_file) { answer = ""; return; }
    int lx, ly;
    if (e->type == SDL_MOUSEMOTION) { lx = e->motion.x; ly = e->motion.y; }
    else if (e->type == SDL_MOUSEWHEEL) { lx = e->wheel.x; ly = e->wheel.y; }
    else { lx = e->button.x; ly = e->button.y; }
    const char *sdl = e->type == SDL_MOUSEMOTION ? "motion" : e->type == SDL_MOUSEWHEEL ? "wheel" :
                      e->type == SDL_MOUSEBUTTONDOWN ? "down" : "up";
    int dx, dy, w, h, full, hx, hy;
    mouse_driver_point(&dx, &dy);
    window_state(&w, &h, &full);
    host_hand(window, &hx, &hy);
    unsigned misses = wide_enabled() ? wide_lock_misses() : 0;
    const char *side = e->type == SDL_MOUSEMOTION || e->type == SDL_MOUSEWHEEL ? "" :
                       e->button.button == SDL_BUTTON_LEFT ? "-left" : e->button.button == SDL_BUTTON_RIGHT ? "-right" : "-middle";
    fprintf(trace_file, "%.4f,event,%s%s,%d,%d,%d,%d,%d,%d,%s,%d,%d,%s,%d,%d,,,,,,,,,,,,,,,,,,,%d,%d,%d,%d,%d,%u\n",
            SDL_GetTicks() / 1000.0, sdl, side, r.wx, r.wy, r.lw, r.lh, lx, ly, answer, gx, gy, dropped ? dropped : "",
            dx, dy, hx, hy, w, h, full, misses);
    answer = "";
}

/* Little-endian writers for the shots (BMP and JSON need no library). */
static void save_bmp(const char *path, const uint32_t *px, int w, int h, int pitch_px)
{
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormatFrom((void *)px, w, h, 32, pitch_px * 4, SDL_PIXELFORMAT_ARGB8888);
    if (!s) return;
    SDL_SaveBMP(s, path);
    SDL_FreeSurface(s);
}

static void json_grid(FILE *f, const char *name, uint8_t g[PTEST_SHAPE][PTEST_SHAPE])
{
    fprintf(f, "\"%s\":[", name);
    for (int y = 0; y < PTEST_SHAPE; y++) {
        fprintf(f, "%s[", y ? "," : "");
        for (int x = 0; x < PTEST_SHAPE; x++) fprintf(f, "%s%u", x ? "," : "", g[y][x]);
        fprintf(f, "]");
    }
    fprintf(f, "]");
}

static void shot(int wide, const uint32_t *pixels, int pw, int ph, int gx, int gy)
{
    char base[1200], p[1300];
    snprintf(base, sizeof base, "%s/%05u", shots_dir, shot_number++);
    PointerReport *r = calloc(1, sizeof *r);
    if (!r) return;
    report_now(r);
    int w, h, full, hx, hy, ow = 0, oh = 0, lw = 0, lh = 0;
    window_state(&w, &h, &full);
    host_hand(window, &hx, &hy);
    /* The whole window as shown, bars too: with no logical size the read covers the output. */
    if (renderer) {
        SDL_GetRendererOutputSize(renderer, &ow, &oh);
        SDL_RenderGetLogicalSize(renderer, &lw, &lh);
        SDL_Rect vp; float sx, sy;
        SDL_RenderGetViewport(renderer, &vp); SDL_RenderGetScale(renderer, &sx, &sy);
        uint32_t *win_px = malloc((size_t)ow * oh * 4);
        int tx = 0, ty = 0;
        canvas_to_window(0, 0, &tx, &ty);
        SDL_RenderSetLogicalSize(renderer, 0, 0);
        SDL_RenderSetViewport(renderer, NULL);
        SDL_RenderSetScale(renderer, 1, 1);
        if (win_px && SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, win_px, ow * 4) == 0) {
            snprintf(p, sizeof p, "%s-window.bmp", base);
            save_bmp(p, win_px, ow, oh, ow);
        }
        free(win_px);
        SDL_RenderSetLogicalSize(renderer, lw, lh);
        FILE *f;
        snprintf(p, sizeof p, "%s-canvas.bmp", base);
        save_bmp(p, pixels, pw, ph, pw);
        snprintf(p, sizeof p, "%s.json", base);
        if ((f = fopen(p, "w"))) {
            int ox0, oy0, ox1, oy1;
            SDL_RenderLogicalToWindow(renderer, 0, 0, &ox0, &oy0);
            SDL_RenderLogicalToWindow(renderer, (float)pw, (float)(wide ? ph : pw * 3 / 4), &ox1, &oy1);
            fprintf(f, "{\"step\":\"%s\",\"t\":%.4f,\"wide\":%d,\"view\":\"%s\",\"canvas_w\":%d,\"canvas_h\":%d,"
                       "\"logical_w\":%d,\"logical_h\":%d,\"window_w\":%d,\"window_h\":%d,\"output_w\":%d,\"output_h\":%d,"
                       "\"full\":%d,\"picture_left\":%d,\"picture_top\":%d,\"picture_right\":%d,\"picture_bottom\":%d,"
                       "\"hand_x\":%d,\"hand_y\":%d,\"game_point_x\":%d,\"game_point_y\":%d,",
                    shot_step, SDL_GetTicks() / 1000.0, wide, r->view, pw, ph, lw, lh, w, h, ow, oh, full,
                    ox0, oy0, ox1, oy1, hx, hy, gx, gy);
            int dx, dy; mouse_driver_point(&dx, &dy);
            fprintf(f, "\"driver_x\":%d,\"driver_y\":%d,\"screen\":%d,\"zoom\":%d,\"inset_x\":%d,\"inset_y\":%d,"
                       "\"fallback_q\":%d,\"fallback_left\":%d,\"fallback_top\":%d,\"game_drew_x\":%d,\"game_drew_y\":%d,"
                       "\"game_tip_x\":%d,\"game_tip_y\":%d,\"mode\":%d,\"own_pointer\":%d,\"cover\":%d,\"host_map\":%d,"
                       "\"off_game\":%d,\"seen\":%d,\"mouse_wx\":%d,\"mouse_wy\":%d,\"ours_drawn\":%d,\"ours_x\":%d,"
                       "\"ours_y\":%d,\"ours_scale\":%d,\"have_shape\":%d,\"shape_dx\":%d,\"shape_dy\":%d,",
                    dx, dy, r->screen, r->zoom, r->inset_x, r->inset_y, r->fallback_q, r->fallback_left, r->fallback_top,
                    r->game_x, r->game_y, r->tip_x, r->tip_y, r->mode, r->own_pointer, r->cover, r->host_map, r->off_game,
                    r->seen, r->mouse_wx, r->mouse_wy, r->drawn, r->drawn_x, r->drawn_y, r->drawn_scale, r->have_shape,
                    r->shape_dx, r->shape_dy);
            json_grid(f, "shape", r->shape); fprintf(f, ",");
            json_grid(f, "mask", r->mask); fprintf(f, ",\"known\":[");
            for (int k = 0; k < r->known_count; k++) {
                fprintf(f, "%s{", k ? "," : "");
                json_grid(f, "shape", r->known_shape[k]); fprintf(f, ",");
                json_grid(f, "mask", r->known_mask[k]); fprintf(f, "}");
            }
            fprintf(f, "],\"palette\":[");
            for (int i = 0; i < 256; i++) fprintf(f, "%s%u", i ? "," : "", r->palette[i] & 0xFFFFFF);
            fprintf(f, "]}\n");
            fclose(f);
        }
        (void)vp; (void)sx; (void)sy; (void)tx; (void)ty;
    }
    free(r);
}

void ptest_want_shot(const char *step, double now)
{
    if (!shots_dir[0]) return;
    static double settle = -1;
    if (settle < 0) { const char *s = getenv("DS_SHOT_SETTLE"); settle = s ? atof(s) : 0.3; }
    snprintf(shot_step, sizeof shot_step, "%s", step);
    for (char *c = shot_step; *c; c++) if (*c == '"' || *c == '\\') *c = '\'';
    shot_at = now + settle;
}

void ptest_picture(int wide, const uint32_t *pixels, int pw, int ph, int gx, int gy, double now)
{
    if (!trace_file && !shots_dir[0]) return;
    if (trace_file) {
        PointerReport *r = calloc(1, sizeof *r);
        if (r) {
            report_now(r);
            int w, h, full, hx, hy, owx = 0, owy = 0, dx, dy;
            window_state(&w, &h, &full);
            host_hand(window, &hx, &hy);
            if (r->drawn) canvas_to_window(r->drawn_x, r->drawn_y, &owx, &owy);
            mouse_driver_point(&dx, &dy);
            unsigned misses = wide_enabled() ? wide_lock_misses() : 0;
            fprintf(trace_file, "%.4f,picture,,,,,,,,,%d,%d,%s,%d,%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u\n",
                    now, gx, gy, misses != misses_before ? "lock-missed" : "", dx, dy, wide ? r->view : "43",
                    r->screen, r->zoom, r->game_x, r->game_y, r->tip_x, r->tip_y, r->mode, r->own_pointer, r->cover,
                    r->host_map, r->off_game, r->drawn, r->drawn_x, r->drawn_y, r->drawn_scale, owx, owy, hx, hy,
                    w, h, full, misses);
            misses_before = misses;
            free(r);
        }
    }
    if (shots_dir[0] && shot_at >= 0 && now >= shot_at) {
        shot_at = -1;
        shot(wide, pixels, pw, ph, gx, gy);
    }
}

/* The self-test: Escape through the intro, then after DS_POINTER_SELFTEST_AT seconds (default 40, from the
 * program's start: the title menu) a grid of 5 x 5 points at each window size that fits the screen, then
 * full screen; a shot at each. */
const char *ptest_selftest_steps(SDL_Window *win)
{
    if (!selftest || !win) return NULL;
    static char steps[16384];
    const char *a = getenv("DS_POINTER_SELFTEST_AT");
    double t = a ? atof(a) : 40.0;
    SDL_Rect usable = {0, 0, 1920, 1080};
    SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(win), &usable);
    static const int sizes[][2] = { {960, 540}, {1280, 720}, {1600, 900}, {1920, 1080}, {2560, 1440}, {1000, 700}, {1600, 600} };
    size_t n = (size_t)snprintf(steps, sizeof steps, "%.1f:key=ESC %.1f:key=ESC %.1f:key=ESC %.1f:key=ESC ",
                                t - 20, t - 16, t - 12, t - 8);
    for (size_t k = 0; k <= sizeof sizes / sizeof *sizes; k++) {
        int w, h;
        if (k < sizeof sizes / sizeof *sizes) {
            w = sizes[k][0]; h = sizes[k][1];
            if (w > usable.w || h > usable.h) continue;
            n += snprintf(steps + n, sizeof steps - n, "%.1f:winfull=0 %.1f:winresize=%d,%d ", t, t + 0.5, w, h);
        } else {
            n += snprintf(steps + n, sizeof steps - n, "%.1f:winfull=1 ", t);
            w = usable.w; h = usable.h;      /* (full screen: the display's size, read again at each step) */
        }
        t += 2.0;
        for (int j = 0; j < 5; j++)
            for (int i = 0; i < 5; i++) {
                int x = i == 4 ? -1 : i * (w - 1) / 4, y = j == 4 ? -1 : j * (h - 1) / 4;   /* (-1: the far edge) */
                n += snprintf(steps + n, sizeof steps - n, "%.1f:winmove=%d,%d ", t, x, y);
                t += 0.6;
                if (n > sizeof steps - 200) return steps;
            }
    }
    n += snprintf(steps + n, sizeof steps - n, "%.1f:winfull=0 ", t);
    return steps;
}
