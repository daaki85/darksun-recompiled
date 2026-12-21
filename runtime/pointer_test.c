/*
 * pointer_test.c - test tools for the mouse pointer (pointer_test.h): the trace, the window shots and
 * the self-test. Off unless DS_POINTER_TRACE, DS_WINDOW_SHOTS or DS_POINTER_SELFTEST is set.
 */
#include "pointer_test.h"
#include "wide.h"
#include "titlebar.h"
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

/* Save the event before game_event maps it. A title-bar event may be
 * consumed, so pair by dispatch, not by a queue of matching types. */
static struct { int wx, wy, lw, lh; } raw;
static SDL_Rect picture;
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

void ptest_raw(const SDL_Event *e, int lw, int lh)
{
    if (!trace_file || !is_mouse(e->type)) return;
    raw.lw = lw;
    raw.lh = lh;
    if (e->type == SDL_MOUSEMOTION) { raw.wx = e->motion.x; raw.wy = e->motion.y; }
    else if (e->type == SDL_MOUSEWHEEL) SDL_GetMouseState(&raw.wx, &raw.wy);
    else { raw.wx = e->button.x; raw.wy = e->button.y; }
}

static void header(void)
{
    fprintf(trace_file, "t,line,sdl,win_x,win_y,logical_w,logical_h,logical_x,logical_y,answer,game_x,game_y,dropped,"
            "driver_x,driver_y,view,screen,zoom,game_drew_x,game_drew_y,game_tip_x,game_tip_y,mode,own_pointer,cover,"
            "host_map,off_game,ours_drawn,ours_x,ours_y,ours_scale,ours_win_x,ours_win_y,hand_win_x,hand_win_y,"
            "window_w,window_h,full,lock_misses,picture_left,picture_top,picture_right,picture_bottom,system_cursor,"
            "game_events,game_item_x,game_item_y,game_pointer_mode\n");
}

void ptest_init(SDL_Window *win)
{
    window = win;
    if (inited) return;
    inited = 1;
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
    /* The tester looks for old pointers in later pictures. Keep its sample
     * shapes here so the renderer never has to store or match a library. */
    static PointerReport samples;
    static int next;
    if (ptest_shots() && r->seen && r->have_shape) {
        int k = 0;
        while (k < samples.known_count &&
               (memcmp(samples.known_mask[k], r->mask, sizeof r->mask) ||
                memcmp(samples.known_shape[k], r->shape, sizeof r->shape))) k++;
        if (k == samples.known_count) {
            memcpy(samples.known_mask[next], r->mask, sizeof r->mask);
            memcpy(samples.known_shape[next], r->shape, sizeof r->shape);
            next = (next+1) % PTEST_KNOWN;
            if (samples.known_count < PTEST_KNOWN) samples.known_count++;
        }
    }
    r->known_count = samples.known_count;
    memcpy(r->known_mask, samples.known_mask, sizeof r->known_mask);
    memcpy(r->known_shape, samples.known_shape, sizeof r->known_shape);
    r->drawn = drawn; r->drawn_x = drawn_x; r->drawn_y = drawn_y; r->drawn_scale = drawn_scale;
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
    SDL_GetMouseState(&hx, &hy);
    unsigned misses = wide_enabled() ? wide_lock_misses() : 0;
    int ge, ghx, ghy, gwhat;
    wide_game_cells(&ge, &ghx, &ghy, &gwhat);
    const char *side = e->type == SDL_MOUSEMOTION || e->type == SDL_MOUSEWHEEL ? "" :
                       e->button.button == SDL_BUTTON_LEFT ? "-left" : e->button.button == SDL_BUTTON_RIGHT ? "-right" : "-middle";
    fprintf(trace_file, "%.4f,event,%s%s,%d,%d,%d,%d,%d,%d,%s,%d,%d,%s,%d,%d,,,,,,,,,,,,,,,,,,,%d,%d,%d,%d,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
            SDL_GetTicks() / 1000.0, sdl, side, raw.wx, raw.wy, raw.lw, raw.lh, lx, ly, answer, gx, gy, dropped ? dropped : "",
            dx, dy, hx, hy, w, h, full, misses, picture.x, picture.y, picture.x + picture.w, picture.y + picture.h,
            SDL_ShowCursor(SDL_QUERY) == SDL_ENABLE, ge, ghx, ghy, gwhat);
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
    SDL_GetMouseState(&hx, &hy);
    /* The whole window as shown, bars too: with no logical size the read covers the output. */
    if (renderer) {
        SDL_GetRendererOutputSize(renderer, &ow, &oh);
        lw = pw;
        lh = wide ? ph : pw * 3 / 4;
        uint32_t *win_px = malloc((size_t)ow * oh * 4);
        if (win_px && SDL_RenderReadPixels(renderer, NULL, SDL_PIXELFORMAT_ARGB8888, win_px, ow * 4) == 0) {
            snprintf(p, sizeof p, "%s-window.bmp", base);
            save_bmp(p, win_px, ow, oh, ow);
        }
        free(win_px);
        FILE *f;
        snprintf(p, sizeof p, "%s-canvas.bmp", base);
        save_bmp(p, pixels, pw, ph, pw);
        snprintf(p, sizeof p, "%s.json", base);
        if ((f = fopen(p, "w"))) {
            int ox0 = picture.x, oy0 = picture.y;
            int ox1 = ox0 + picture.w, oy1 = oy0 + picture.h;
            fprintf(f, "{\"step\":\"%s\",\"t\":%.4f,\"wide\":%d,\"view\":\"%s\",\"canvas_w\":%d,\"canvas_h\":%d,"
                       "\"logical_w\":%d,\"logical_h\":%d,\"window_w\":%d,\"window_h\":%d,\"output_w\":%d,\"output_h\":%d,"
                       "\"full\":%d,\"picture_left\":%d,\"picture_top\":%d,\"picture_right\":%d,\"picture_bottom\":%d,"
                       "\"hand_x\":%d,\"hand_y\":%d,\"game_point_x\":%d,\"game_point_y\":%d,",
                    shot_step, SDL_GetTicks() / 1000.0, wide, r->view, pw, ph, lw, lh, w, h, ow, oh, full,
                    ox0, oy0, ox1, oy1, hx, hy, gx, gy);
            fprintf(f, "\"system_cursor\":%d,", SDL_ShowCursor(SDL_QUERY) == SDL_ENABLE);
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

static struct {
    int wide, pw, ph, gx, gy;
    const uint32_t *pixels;
    double now;
} frame;

static void capture(SDL_Rect dst)
{
    picture = dst;
    int wide = frame.wide, pw = frame.pw, ph = frame.ph, gx = frame.gx, gy = frame.gy;
    double now = frame.now;
    const uint32_t *pixels = frame.pixels;
    if (trace_file) {
        PointerReport *r = calloc(1, sizeof *r);
        if (r) {
            report_now(r);
            int w, h, full, hx, hy, owx = 0, owy = 0, dx, dy;
            window_state(&w, &h, &full);
            SDL_GetMouseState(&hx, &hy);
            if (r->drawn) {
                owx = picture.x + r->drawn_x * picture.w / pw;
                owy = picture.y + r->drawn_y * picture.h / ph;
            }
            mouse_driver_point(&dx, &dy);
            unsigned misses = wide_enabled() ? wide_lock_misses() : 0;
            int ge, ghx, ghy, gwhat;
            wide_game_cells(&ge, &ghx, &ghy, &gwhat);
            fprintf(trace_file, "%.4f,picture,,,,,,,,,%d,%d,%s,%d,%d,%s,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d\n",
                    now, gx, gy, misses != misses_before ? "lock-missed" : "", dx, dy, wide ? r->view : "43",
                    r->screen, r->zoom, r->game_x, r->game_y, r->tip_x, r->tip_y, r->mode, r->own_pointer, r->cover,
                    r->host_map, r->off_game, r->drawn, r->drawn_x, r->drawn_y, r->drawn_scale, owx, owy, hx, hy,
                    w, h, full, misses, picture.x, picture.y, picture.x + picture.w, picture.y + picture.h,
                    SDL_ShowCursor(SDL_QUERY) == SDL_ENABLE, ge, ghx, ghy, gwhat);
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

void ptest_picture(TitleBar *bar, int wide, const uint32_t *pixels, int pw, int ph, int gx, int gy, double now)
{
    if (!trace_file && !shots_dir[0]) return;
    frame.wide = wide;
    frame.pixels = pixels;
    frame.pw = pw;
    frame.ph = ph;
    frame.gx = gx;
    frame.gy = gy;
    frame.now = now;
    bar->capture = capture;
}
