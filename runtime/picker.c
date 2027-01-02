/* The start-up picker: a window of its own, one wide button for each thing this program can start
 * (each game, each game with the Obsidian Edition, the party transfer), drawn with the text-mode font
 * so every label is whole. It replaces SDL's message box, whose buttons Windows cut short and
 * squeezed past the window's edge (2026-11-29), and which said nothing of the mod being on or off.
 *
 * picker_choose(entries, n, first, rebuild): the entry clicked (or chosen with the arrow keys or its
 * number and Return), or -1 when the window is closed or Escape is pressed. FIRST is the one lit at
 * the start. A game's label starts with what clicking it does (Daaki, 2026-12-08): Launch when it is
 * built, Build when it is made first; a built one has a small Rebuild button at its right (or R with
 * it lit), which sets *REBUILD. With a newer version of this program out, a line at the foot says so
 * (g_pick_news); N opens its page, as its button does. */
#include <SDL.h>
#include <string.h>
#include <stdio.h>
#include "runtime.h"
#include "font8x16.h"
#include "desert.h"
#include "titlebar.h"
#include "pad.h"
#include "loader_files.h"
#include <SDL_shape.h>

#define PICK_W 684
#define PAD 50
#define ROW_H 62
#define HEAD_H 126
#define SECTION_H 31

static const SDL_Color BG = {25, 24, 40, 255},
    EDGE = {113, 108, 134, 255}, EDGE_LIT = {255, 183, 68, 255},
    GOLD = {255, 210, 104, 255}, TEXT = {250, 241, 218, 255}, DIM = {213, 208, 225, 255},
    MOD = {117, 44, 25, 255}, HOVER = {70, 70, 100, 255};

static void text(SDL_Renderer *r, int x, int y, const char *s, int scale, SDL_Color c)
{
    SDL_SetRenderDrawColor(r, c.r, c.g, c.b, 255);
    for (; *s; s++, x += 8 * scale) {
        const unsigned char *g = FONT8X16[(unsigned char)*s];
        for (int row = 0; row < 16; row++)
            for (int col = 0; col < 8; col++)
                if (g[row] & (0x80 >> col)) {
                    SDL_Rect px = { x + col * scale, y + row * scale, scale, scale };
                    SDL_RenderFillRect(r, &px);
                }
    }
}

static void box(SDL_Renderer *r, SDL_Rect b, SDL_Color fill, SDL_Color edge, int thick)
{
    SDL_SetRenderDrawColor(r, edge.r, edge.g, edge.b, 255);
    SDL_RenderFillRect(r, &b);
    SDL_Rect in = { b.x + thick, b.y + thick, b.w - 2 * thick, b.h - 2 * thick };
    SDL_SetRenderDrawColor(r, fill.r, fill.g, fill.b, 255);
    SDL_RenderFillRect(r, &in);
}

static void choice_arrow(SDL_Renderer *r, SDL_Rect b)
{
    SDL_SetRenderDrawColor(r, GOLD.r, GOLD.g, GOLD.b, 255);
    for (int i = 0; i < 7; ++i)
        SDL_RenderDrawLine(r, b.x+7+i, b.y+b.h/2-6+i, b.x+7+i, b.y+b.h/2+6-i);
}

/* No title bar (Daaki, 2026-12-19): each window here is a borderless one in its own desert frame.
 * It is moved by dragging the frame, anywhere but a button; Escape closes it, as before. HOLD is
 * the window's buttons in its logical size (LW x LH, which SDL scales to fit the window). */
typedef struct { int lw, lh, n; SDL_Rect hold[12];  /* nine entries, Exit and the two of the line on a newer version */ } DragFrame;

static SDL_HitTestResult drag_frame(SDL_Window *w, const SDL_Point *pt, void *data)
{
    const DragFrame *f = data;
    int ww, wh;
    SDL_GetWindowSize(w, &ww, &wh);
    if (ww <= 0 || wh <= 0 || f->lw <= 0 || f->lh <= 0) return SDL_HITTEST_DRAGGABLE;
    float sx = (float)ww / f->lw, sy = (float)wh / f->lh, s = sx < sy ? sx : sy;
    SDL_Point p = { (int)((pt->x - (ww - f->lw * s) / 2) / s), (int)((pt->y - (wh - f->lh * s) / 2) / s) };
    for (int i = 0; i < f->n; i++)
        if (SDL_PointInRect(&p, &f->hold[i])) return SDL_HITTEST_NORMAL;
    return SDL_HITTEST_DRAGGABLE;
}

static void frame_drag(SDL_Window *w, DragFrame *f)
{
    if (SDL_SetWindowHitTest(w, drag_frame, f) != 0)
        fprintf(stderr, "[window] no dragging by the frame (%s)\n", SDL_GetError());
}

/* A window cut to the shape of its stone frame (Daaki, 2026-12-19): no title bar, and nothing of
 * the black around the stone; the desktop shows through. Not resizable (SDL's shaped windows never
 * are). Where the shape can't be set, a plain borderless window. Shaped on Windows only: on Linux
 * (SDL 2.32, KDE Plasma Wayland and X11 drivers) the shaped window painted white with a garbled
 * strip although every call succeeded, and the plain window draws whole (issue #296). */
static SDL_Window *stone_window(const char *title, int w, int h, Uint32 flags, int sky)
{
#ifndef _WIN32
    (void)sky;
    return SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags | SDL_WINDOW_BORDERLESS);
#else
    SDL_Window *win = SDL_CreateShapedWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags);
    if (!win) {
        fprintf(stderr, "[window] no shaped window (%s): a plain one\n", SDL_GetError());
        return SDL_CreateWindow(title, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, w, h, flags | SDL_WINDOW_BORDERLESS);
    }
    SDL_Surface *s = desert_surface(w, h, sky);
    SDL_WindowShapeMode mode;
    mode.mode = ShapeModeBinarizeAlpha;
    mode.parameters.binarizationCutoff = 128;
    if (!s || SDL_SetWindowShape(win, s, &mode) != 0) {
        fprintf(stderr, "[window] the stone's shape not set (%s)\n", SDL_GetError());
        SDL_SetWindowPosition(win, SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED);   /* (made off screen) */
    }
    SDL_FreeSurface(s);
    SDL_ShowWindow(win);
    return win;
#endif
}

/* An engraved inscription using our title capitals, with smaller cuts for Rebuild.
 * Draw the shadow in a separate pass so adjacent letters never overwrite the ink. */
static void slab(SDL_Renderer *r, SDL_Rect b, const char *label, int lit, int hover, int down)
{
    static const int upper[] = {21, 21, 183, 154, 122};
    static const int lower[] = {21, 21, 33, 43, 54};
    int small = b.h < 30;
    for (int y=0; y<b.h; ++y) {
        for (int x=0; x<b.w; ++x) {
            int a = SDL_min(x,y), z = SDL_min(b.w-1-x,b.h-1-y);
            int d = SDL_min(a,z);
            int v = d < 5 ? ((a < z) != down ? upper[d] : lower[d]) : 89;
            if (d >= 2) {
                v += (int)grain(x,y)/19 - 6 + mineral(x,y,6)/18;
                v += down ? -11 : hover ? 22 : 0;
            }
            Uint32 c = basalt(v);
            SDL_SetRenderDrawColor(r,c>>16,(c>>8)&255,c&255,255);
            SDL_RenderDrawPoint(r,b.x+x,b.y+y);
        }
    }
    if (lit) {
        SDL_SetRenderDrawColor(r,GOLD.r,GOLD.g,GOLD.b,255);
        SDL_RenderDrawRect(r,&b);
        SDL_Rect inset = {b.x+1,b.y+1,b.w-2,b.h-2};
        SDL_RenderDrawRect(r,&inset);
        choice_arrow(r,b);
    }
    int advance = small ? 9 : 12, sy = small ? 1 : 2;
    int start = b.x + (b.w - advance*(int)SDL_strlen(label))/2 + down;
    if (lit && start < b.x + 18 + down) start = b.x + 18 + down;     /* (clear of the arrow) */
    int top = b.y + (b.h - 9*sy)/2 + down;
    for (int shadow=1; shadow>=0; --shadow) {
        SDL_Color ink = shadow ? BG : (SDL_Color){239,237,245,255};
        SDL_SetRenderDrawColor(r,ink.r,ink.g,ink.b,255);
        for (int n=0; label[n]; ++n) {
            int k = SDL_toupper((unsigned char)label[n]) - 'A';
            if (k < 0 || k >= 26) continue;
            for (int j=0; j<9; ++j)
                for (int i=0; i<7; ++i) {
                    if (!(desert_letters[k][j] & (64>>i))) continue;
                    int x = i*(advance-1)/7;
                    SDL_Rect p = {start+n*advance+x+shadow,top+j*sy+shadow*sy,
                                  (i+1)*(advance-1)/7-x,sy};
                    SDL_RenderFillRect(r,&p);
                }
        }
    }
}

enum { MINIMISE = 1, CLOSE = 2 };

static SDL_Rect control(int width, int id)
{
    return (SDL_Rect){width - 6 - (3-id)*35, GRIP, 33, 20};
}

static int control_at(int width, SDL_Point p)
{
    for (int i = MINIMISE; i <= CLOSE; ++i) {
        SDL_Rect b = control(width, i);
        if (SDL_PointInRect(&p, &b)) return i;
    }
    return 0;
}

static SDL_HitTestResult SDLCALL game_hit(SDL_Window *w, const SDL_Point *pt, void *data)
{
    const TitleBar *bar = data;
    if (SDL_GetWindowFlags(w) & SDL_WINDOW_FULLSCREEN) return SDL_HITTEST_NORMAL;
    int width, height;
    SDL_GetWindowSize(w, &width, &height);
    SDL_Point p = *pt;
    int left = p.x < GRIP, right = p.x >= width-GRIP;
    if (p.y < GRIP) return left ? SDL_HITTEST_RESIZE_TOPLEFT :
        right ? SDL_HITTEST_RESIZE_TOPRIGHT : SDL_HITTEST_RESIZE_TOP;
    if (p.y >= height-GRIP) return left ? SDL_HITTEST_RESIZE_BOTTOMLEFT :
        right ? SDL_HITTEST_RESIZE_BOTTOMRIGHT : SDL_HITTEST_RESIZE_BOTTOM;
    if (left) return SDL_HITTEST_RESIZE_LEFT;
    if (right) return SDL_HITTEST_RESIZE_RIGHT;
    if (p.y >= BAR_H && !(bar && bar->alt_plays) && (SDL_GetModState() & KMOD_ALT)) return SDL_HITTEST_DRAGGABLE;
    return p.x >= 0 && p.x < width && p.y >= 0 && p.y < BAR_H && !control_at(width,p)
        ? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

void bar_open(TitleBar *bar, SDL_Window *window, int alt_plays)
{
    *bar = (TitleBar){ .window = window, .alt_plays = alt_plays };
    if (SDL_SetWindowHitTest(window, game_hit, bar))
        fprintf(stderr, "[window] no dragging or resizing (%s)\n", SDL_GetError());
}

SDL_Rect window_in(SDL_Rect room, int *w, int *h)
{
    int most_w = SDL_max(320,room.w-2*GRIP), most_h = SDL_max(200,room.h-BAR_H-GRIP);
    double fit = SDL_min((double)most_w / *w, (double)most_h / *h);
    if (fit < 1) {
        *w = SDL_max(320,(int)(*w*fit+0.5));
        *h = SDL_max(200,(int)(*h*fit+0.5));
    }
    SDL_Rect all = {0,0,*w+2*GRIP,*h+BAR_H+GRIP};
    /* (a screen smaller than the smallest window: its bar is what must be reached) */
    all.x = room.x + SDL_max(0,(room.w-all.w)/2);
    all.y = room.y + SDL_max(0,(room.h-all.h)/2);
    return all;
}

/* Cache the relief and lettering together. The game redraws at 60 Hz. */
static void bar_draw(TitleBar *bar, SDL_Renderer *r, int width)
{
    int down = bar->pressed == bar->hover ? bar->pressed : 0;
    SDL_Rect dst = {0,0,width,BAR_H};
    if (!bar->art || width != bar->cached_width || bar->cached_hover != bar->hover ||
        bar->cached_pressed != down) {
        const char *title = SDL_GetWindowTitle(bar->window);
        int w = width;
        SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0,w,BAR_H,32,SDL_PIXELFORMAT_ARGB8888);
        if (!s) return;
        for (int y=0; y<BAR_H; ++y) {
            Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + y*s->pitch);
            for (int x=0; x<w; ++x) {
                int d = SDL_min(y,BAR_H-1-y), dx = (x-17)*3/2, dy = (y-BAR_H/2)*3/2;
                if (dx*dx+dy*dy <= 272) row[x] = sage_stone(dx,dy);
                else if (d == 2) row[x] = y < BAR_H/2 ? 0xffffcf68 : 0xffce8331;
                else if (d < 6) row[x] = basalt(rail(d,6-d,y<BAR_H/2 ? 1 : -1));
                else row[x] = slate_face(x,y,w,BAR_H,d,0);
            }
        }
        SDL_Renderer *ink = SDL_CreateSoftwareRenderer(s);
        if (!ink) { SDL_FreeSurface(s); return; }
        /* Wrap long game names at a word boundary before condensing the
         * font. Even the smallest 320-wide setting keeps the edition. */
        char lines[200];
        SDL_strlcpy(lines,title,sizeof lines);
        int n = (int)strlen(lines), split = 0;
        if (8*n > w-120) {
            for (int i=1; i<n; ++i)
                if (lines[i] == ' ' && SDL_abs(2*i-n) < SDL_abs(2*split-n)) split = i;
        }
        if (split) lines[split] = 0;
        int length = 8*(split ? SDL_max(split,n-split-1) : n);
        float scale = length > w-120 ? (float)(w-120)/length : 1;
        SDL_RenderSetScale(ink,scale,split ? 0.75f : 1);
        int start = (int)(34/scale);
        for (int i=0; i<(split ? 2 : 1); ++i) {
            const char *line = i ? lines+split+1 : lines;
            int y = split ? 3+15*i : 6;
            text(ink,start+1,y+1,line,1,BG);
            text(ink,start,y,line,1,GOLD);
        }
        SDL_RenderSetScale(ink,1,1);
        for (int i=MINIMISE; i<=CLOSE; ++i) {
            SDL_Rect b = control(width,i);
            slab(ink,b,"",0,bar->hover == i,down == i);
            int x = b.x+b.w/2+(down == i), y = b.y+b.h/2+(down == i);
            SDL_SetRenderDrawColor(ink,255,212,113,255);
            for (int j=-1; j<=1; ++j) {
                if (i == MINIMISE) SDL_RenderDrawLine(ink,x-6,y+4+j,x+6,y+4+j);
                else {
                    SDL_RenderDrawLine(ink,x-5+j,y-5,x+5+j,y+5);
                    SDL_RenderDrawLine(ink,x-5+j,y+5,x+5+j,y-5);
                }
            }
        }
        SDL_RenderPresent(ink);
        SDL_DestroyRenderer(ink);
        if (bar->art) SDL_DestroyTexture(bar->art);
        bar->art = SDL_CreateTextureFromSurface(r,s);
        SDL_FreeSurface(s);
        bar->cached_width = width;
        bar->cached_hover = bar->hover;
        bar->cached_pressed = down;
    }
    if (bar->art) SDL_RenderCopy(r,bar->art,NULL,&dst);
}

/* Turn a completed close into the same event as the system close. A release
 * outside the original button cancels it, even if it lands in the picture. */
static void bar_event(TitleBar *bar, SDL_Event *e, int width)
{
    if (e->type == SDL_WINDOWEVENT) {
        if (e->window.event == SDL_WINDOWEVENT_LEAVE) bar->hover = 0;
        if (e->window.event == SDL_WINDOWEVENT_FOCUS_LOST) bar->hover = bar->pressed = 0;
    }
    if (e->type == SDL_MOUSEMOTION)
        bar->hover = control_at(width,(SDL_Point){e->motion.x,e->motion.y});
    if ((e->type == SDL_MOUSEBUTTONDOWN || e->type == SDL_MOUSEBUTTONUP) &&
        e->button.button == SDL_BUTTON_LEFT) {
        bar->hover = control_at(width,(SDL_Point){e->button.x,e->button.y});
        if (e->type == SDL_MOUSEBUTTONDOWN) bar->pressed = bar->hover;
        else {
            if (bar->pressed && bar->pressed == bar->hover) {
                if (bar->pressed == MINIMISE) SDL_MinimizeWindow(bar->window);
                else e->type = SDL_QUIT;
            }
            bar->pressed = 0;
        }
    }
}

/* One rectangle for texture placement and the inverse mouse transform. SDL's
 * automatic logical size would letterbox against the entire decorated window. */
SDL_Rect game_picture(TitleBar *bar, int width, int height, float *scale)
{
    if (!bar) return (SDL_Rect){0,0,width,height};
    int w, h;
    SDL_GetWindowSize(bar->window,&w,&h);
    int framed = !(SDL_GetWindowFlags(bar->window) & SDL_WINDOW_FULLSCREEN);
    int top = framed ? BAR_H : 0, side = framed ? GRIP : 0;
    w = SDL_max(1,w-2*side);
    h = SDL_max(1,h-top-side);
    /* Match SDL2 UpdateLogicalSize. The viewport rounds down, but SDL
     * divides both event coordinates by the original floating-point scale. */
    float want = (float)width/height, actual = (float)w/h;
    int pw = w, ph = h;
    float factor = (float)w/width;
    if (SDL_fabs(want-actual) >= 0.0001) {
        if (want > actual) ph = (int)(height*factor);
        else {
            factor = (float)h/height;
            pw = (int)(width*factor);
        }
    }
    if (scale) *scale = factor;
    return (SDL_Rect){side+(w-pw)/2,top+(h-ph)/2,pw,ph};
}

/* The tip about the ROG Ally's Control Mode (pad_tip), at the top of the picture. */
static void tip_draw(SDL_Renderer *r, SDL_Rect picture)
{
    static const char *const lines[] = { "Controller buttons not working?", "In the Ally's Command Center,", "set Control Mode to Gamepad." };
    int wide = 0;
    for (unsigned i = 0; i < SDL_arraysize(lines); i++) wide = SDL_max(wide,8*(int)strlen(lines[i]));
    int scale = SDL_max(1,SDL_min(picture.w/640,picture.h/320));
    SDL_Rect b = {0,picture.y+8*scale,(wide+24)*scale,(3*18+14)*scale};
    b.x = picture.x+(picture.w-b.w)/2;
    box(r,b,BG,EDGE_LIT,scale);
    for (unsigned i = 0; i < SDL_arraysize(lines); i++)
        text(r,b.x+(b.w-8*scale*(int)strlen(lines[i]))/2,b.y+(8+18*(int)i)*scale,lines[i],scale,i ? TEXT : GOLD);
}

/* WORDS on a dark plate in the upper left corner of the PICTURE, twice as big on a big one. */
static void corner_note(SDL_Renderer *r, SDL_Rect picture, const char *words)
{
    int scale = picture.h >= 1000 ? 2 : 1;
    SDL_Rect plate = {picture.x + 4 * scale, picture.y + 4 * scale, (8 * (int)strlen(words) + 8) * scale, 18 * scale};
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderFillRect(r, &plate);
    text(r, plate.x + 4 * scale, plate.y + scale, words, scale, GOLD);
}

void game_present(TitleBar *bar, SDL_Renderer *r, SDL_Texture *tex, const SDL_Rect *src,
                  int width, int height)
{
    SDL_Rect dst = game_picture(bar,width,height,NULL);
    SDL_SetRenderDrawColor(r,0,0,0,255);
    SDL_RenderClear(r);
    SDL_RenderCopy(r,tex,src,&dst);
    if (bar && bar->note && *bar->note) corner_note(r,dst,bar->note);
    if (bar && bar->pointer) {
        SDL_RenderSetClipRect(r,&dst);
        SDL_RenderCopy(r,bar->pointer,NULL,&bar->pointer_at);
        SDL_RenderSetClipRect(r,NULL);
    }
    if (bar && !(SDL_GetWindowFlags(bar->window) & SDL_WINDOW_FULLSCREEN)) {
        int w;
        SDL_GetWindowSize(bar->window,&w,NULL);
        bar_draw(bar,r,w);
    }
    if (bar && bar->capture) {
        bar->capture(dst);
        bar->capture = NULL;
    }
    if (bar && pad_tip()) tip_draw(r,dst);
    SDL_RenderPresent(r);
}

int game_event(TitleBar *bar, SDL_Event *e, int width, int height, int calendar)
{
    if (!bar) return 0;
    int w, h;
    SDL_GetWindowSize(bar->window,&w,&h);
    int framed = !(SDL_GetWindowFlags(bar->window) & SDL_WINDOW_FULLSCREEN);
    int held = bar->pressed;
    if (framed) bar_event(bar,e,w);
    else bar->pressed = bar->hover = 0;
    int motion = e->type == SDL_MOUSEMOTION;
    if (e->type == SDL_MOUSEWHEEL) {
        int x, y;
        SDL_GetMouseState(&x,&y);
        return framed && y < BAR_H;
    }
    if (!motion && e->type != SDL_MOUSEBUTTONDOWN && e->type != SDL_MOUSEBUTTONUP) return 0;
    int *x = motion ? &e->motion.x : &e->button.x;
    int *y = motion ? &e->motion.y : &e->button.y;
    int outside = framed && (*y < BAR_H || *x < GRIP || *x >= w-GRIP || *y >= h-GRIP);
    if (!calendar && motion) SDL_ShowCursor(outside ? SDL_ENABLE : SDL_DISABLE);
    if (held && (motion || e->button.button == SDL_BUTTON_LEFT)) return 1;
    /* Let releases through when a map drag ends over the bar. */
    if (outside && e->type != SDL_MOUSEBUTTONUP) return 1;
    float scale;
    SDL_Rect dst = game_picture(bar,width,height,&scale);
    *x = (int)((*x-dst.x)/scale);
    *y = (int)((*y-dst.y)/scale);
    return 0;
}

static void hand_pointer(int on)              /* the hand over a button, the arrow elsewhere */
{
    static SDL_Cursor *hand, *arrow;
    static int was = -1;
    if (on == was) return;
    if (!hand) hand = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_HAND);
    if (!arrow) arrow = SDL_CreateSystemCursor(SDL_SYSTEM_CURSOR_ARROW);
    if (on ? hand : arrow) SDL_SetCursor(on ? hand : arrow);
    was = on;
}

static int section(const PickEntry *e)
{
    return e->state == PICK_TRANSFER ? 2 : e->mod ? 0 : 1;
}

/* Use the same row rectangles for drawing and hit testing. */
static int layout(const PickEntry *e, int n, SDL_Rect *rows)
{
    int y = HEAD_H;
    for (int i = 0; i < n; i++) {
        if (!i || section(e+i) != section(e+i-1)) y += SECTION_H;
        rows[i] = (SDL_Rect){PAD, y, PICK_W - 2 * PAD, ROW_H - 10};
        y += ROW_H;
    }
    return y + 80;
}

#define REBUILD_W 80
static SDL_Rect rebuild_button(SDL_Rect b)        /* a built game's Rebuild, at its button's bottom right */
{
    SDL_Rect rb = { b.x + b.w - 12 - REBUILD_W, b.y + b.h - 26, REBUILD_W, 23 };
    return rb;
}

static const char *verb(int state) { return state == PICK_LAUNCH ? "Launch" : state == PICK_BUILD ? "Build" : NULL; }

/* Two-pixel lettering for the menu. The last two rows allow descenders.
 * Passing a null renderer measures the same advances used for drawing. */
static int menu_type(SDL_Renderer *r, int x, int y, const char *s, SDL_Color c)
{
    static const Uint8 lower[26][11] = {
        {0,0,0,14,1,15,17,19,13}, {16,16,16,22,25,17,17,25,22},
        {0,0,0,14,17,16,16,17,14}, {1,1,1,13,19,17,17,19,13},
        {0,0,0,14,17,31,16,17,14}, {6,9,8,30,8,8,8,8,8},
        {0,0,0,13,19,17,17,19,13,1,14}, {16,16,16,22,25,17,17,17,17},
        {0,2,0,6,2,2,2,2,7}, {0,1,0,3,1,1,1,1,1,5,2},
        {16,16,16,17,18,28,20,18,17}, {6,2,2,2,2,2,2,2,7},
        {0,0,0,26,21,21,21,21,21}, {0,0,0,22,25,17,17,17,17},
        {0,0,0,14,17,17,17,17,14}, {0,0,0,22,25,17,17,25,22,16,16},
        {0,0,0,13,19,17,17,19,13,1,1}, {0,0,0,22,25,16,16,16,16},
        {0,0,0,15,16,14,1,17,14}, {0,8,8,30,8,8,8,9,6},
        {0,0,0,17,17,17,17,19,13}, {0,0,0,17,17,17,10,10,4},
        {0,0,0,17,17,21,21,21,10}, {0,0,0,17,10,4,4,10,17},
        {0,0,0,17,17,17,17,19,13,1,14}, {0,0,0,31,2,4,8,16,31}
    };
    for (; *s; ++s) {
        int small = *s >= 'a' && *s <= 'z';
        if (!small && (*s < 'A' || *s > 'Z')) {
            if (r) text(r,x,y+2,(char[]){*s,0},1,c);
            x += 8;
            continue;
        }
        const Uint8 *bits = small ? lower[*s-'a'] : desert_letters[*s-'A'];
        int width = small ? (strchr("ijl",*s) ? 3 : 5) : 7;
        if (r) for (int shade=1; shade>=0; --shade) {
            SDL_Color ink = shade ? BG : c;
            SDL_SetRenderDrawColor(r,ink.r,ink.g,ink.b,255);
            for (int j=0; j<(small ? 11 : 9); ++j)
                for (int i=0; i<width; ++i)
                    if (bits[j] & (1 << (width-1-i))) {
                        SDL_Rect p = {x+2*i+shade,y+2*j+2*shade,2,2};
                        SDL_RenderFillRect(r,&p);
                    }
        }
        x += 2*(width+1);
    }
    return x;
}

static SDL_Rect exit_button(int h)
{
    return (SDL_Rect){PICK_W-PAD-108, h-79, 108, 32};
}

/* The line that a newer version is out, in the place of the hint once the answer is there: its number, a button to its
 * page and one that ends such lines. With no browser to be had it is the page's address. */
enum { NEWS_NONE, NEWS_LINE, NEWS_ADDRESS };
PickNews *g_pick_news;
const char *g_release_version;
static int g_news;
static SDL_Rect news_button(int h, int stop)
{
    SDL_Rect exit = exit_button(h);
    return stop ? (SDL_Rect){exit.x-12-150, exit.y+2, 150, 28} : (SDL_Rect){exit.x-12-150-8-132, exit.y+2, 132, 28};
}

static void draw_news(SDL_Renderer *r, int h, int hover, int pressed)       /* HOVER, PRESSED: 0 its page, 1 no more; else neither */
{
    char words[60];
    int y = exit_button(h).y + (g_release_version ? 0 : 8);
    if (g_news == NEWS_ADDRESS) { text(r, PAD, y, "github.com/daaki85/darksun-recompiled/releases", 1, GOLD); return; }
    const char *version = g_pick_news->newer();
    snprintf(words, sizeof words, "Version %s is out", version);
    text(r, PAD, y, strlen(words) > 20 ? words+8 : words, 1, GOLD);
    if (g_release_version) {                         /* (and the one that is running, under it) */
        snprintf(words, sizeof words, "You have %s", g_release_version);
        text(r, PAD, exit_button(h).y+17, words, 1, DIM);
    }
    slab(r, news_button(h,0), "Open its page", 0, hover == 0, hover == 0 && pressed == 0);
    slab(r, news_button(h,1), "Stop telling me", 0, hover == 1, hover == 1 && pressed == 1);
}

static void draw(SDL_Renderer *r, const PickEntry *e, int n, const SDL_Rect *rows, SDL_Texture *art, int h, int lit, int hover, int hover_rb, int pressed)
{
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);           /* (outside the stone: cut away, see stone_window) */
    SDL_RenderClear(r);
    if (art) SDL_RenderCopy(r, art, NULL, NULL);
    inscription(r, "DARK SUN RECOMPILED", PICK_W/2, 87, 3, 3);
    const char *hint = "Click or press a number and Return   /   R to rebuild";
    SDL_Rect exit = exit_button(h);
    if (g_news) draw_news(r, h, hover-n-1, pressed-n-1);
    else {
        text(r, PAD + (exit.x-PAD-(int)strlen(hint)*8)/2, exit.y + (g_release_version ? 0 : 8), hint, 1, DIM);
        if (g_release_version) {                     /* (what a report of a fault has to say) */
            char version[40];
            snprintf(version, sizeof version, "Version %s", g_release_version);
            text(r, PAD + (exit.x-PAD-(int)strlen(version)*8)/2, exit.y+17, version, 1, DIM);
        }
    }
    slab(r, exit, "Exit", 0, hover == n, hover == n && pressed == n);
    for (int i = 0; i < n; i++) {
        SDL_Rect b = rows[i];
        if (!i || section(e+i) != section(e+i-1)) {
            static const char *const headings[] = {"Obsidian Edition", "Without the mod", "Transfer a party"};
            const char *label = headings[section(e+i)];
            int end = (PICK_W - menu_type(NULL,0,0,label,EDGE_LIT))/2;
            menu_type(r, end, b.y-27, label, EDGE_LIT);
            for (int side=0; side<2; side++) {
                int start = side ? PICK_W-end+12 : PAD;
                box(r, (SDL_Rect){start,b.y-19,end-PAD-12,3}, EDGE, BG, 1);
            }
        }
        if (i == lit || i == hover)
            box(r,b,i == lit ? BG : HOVER,i == lit ? GOLD : DIM,i == lit ? 2 : 1);
        if (i == lit) choice_arrow(r,b);
        char num[4] = { (char)('1' + i), '\0' };
        text(r, b.x + 19, b.y + 9, num, 2, i == lit ? GOLD : DIM);
        int x = b.x + 44;
        if (verb(e[i].state)) {                      /* what a click does: Launch, or Build */
            x = menu_type(r,x,b.y+4,verb(e[i].state),GOLD) + 8;
        }
        menu_type(r,x,b.y+4,chapter(e[i].label),i == lit ? GOLD : TEXT);
        if (e[i].state == PICK_LAUNCH) {
            SDL_Rect rb = rebuild_button(b);
            int on = i == hover && hover_rb;
            slab(r, rb, "Rebuild", 0, on, on && pressed == i);
        }
        text(r, b.x + 44, b.y + 28, e[i].note, 1, DIM);
        if (e[i].mod) {                              /* the Obsidian Edition's mark, at the right */
            static const char TAG[] = "OBSIDIAN EDITION";
            SDL_Rect t = { b.x + b.w - 12 - 8 * (int)(sizeof TAG - 1) - 12, b.y + 5, 8 * (int)(sizeof TAG - 1) + 12, 20 };
            box(r, t, MOD, EDGE_LIT, 1);
            text(r, t.x + 6, t.y + 2, TAG, 1, GOLD);
        }
    }
    SDL_RenderPresent(r);
}

/* The key that chose is let go before its window goes: SDL forgets the keys that are down as a window goes, so the first repeat of one
 * still held was a new press in the next window, and answered a question nobody had seen. (The window keeps the keyboard meanwhile; if
 * it loses it, the key counts as up.) */
static void key_let_go(SDL_Scancode key)
{
    const Uint8 *down = SDL_GetKeyboardState(NULL);
    SDL_Event ev;
    while (down[key] && SDL_WaitEventTimeout(&ev, 10000)) {}
}

/* The line on a newer version put up, or with IS NEWS_NONE taken away; DRAG, the window's buttons: its two among them. */
static void show_news(DragFrame *drag, int n, int h, int is)
{
    g_news = is;
    drag->n = n+1;
    if (is == NEWS_LINE) for (int i = 0; i < 2; i++) drag->hold[drag->n++] = news_button(h,i);
    if (is) g_pick_news->shown = 1;
}

int picker_choose(const PickEntry *e, int n, int first, int *rebuild)
{
    *rebuild = 0;
    g_news = NEWS_NONE;
    if (n <= 0) return -1;
    if (n > 9) n = 9;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) fprintf(stderr, "[picker] SDL's video: %s\n", SDL_GetError());
    SDL_Rect rows[9];
    int h = layout(e, n, rows);
    SDL_Window *w = stone_window("Dark Sun Recompiled", PICK_W, h, SDL_WINDOW_ALLOW_HIGHDPI, 1);
    if (!w) { fprintf(stderr, "[picker] no window (%s): the first entry\n", SDL_GetError()); *rebuild = -1; return first; }
    static DragFrame drag;
    drag = (DragFrame){ .lw = PICK_W, .lh = h, .n = n };
    for (int i = 0; i < n; i++) drag.hold[i] = rows[i];
    drag.hold[drag.n++] = exit_button(h);
    frame_drag(w, &drag);
    SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    if (!r) { fprintf(stderr, "[picker] no renderer (%s): the first entry\n", SDL_GetError()); SDL_DestroyWindow(w); *rebuild = -1; return first; }
    fprintf(stderr, "[picker] up, %d entries (video driver %s)\n", n, SDL_GetCurrentVideoDriver());
    SDL_RenderSetLogicalSize(r, PICK_W, h);
    SDL_Texture *art = desert_frame(r,PICK_W,h,1);
    int lit = first, hover = -1, hover_rb = 0, chosen = -2, pressed = -1, pressed_rb = 0;
    draw(r, e, n, rows, art, h, lit, hover, hover_rb, (pressed_rb || pressed >= n) ? pressed : -1);
    const PadLook pad = {0};
    while (chosen == -2) {
        SDL_Event ev;
        if (!g_news && g_pick_news && g_pick_news->newer()) {      /* (looked at after each event, four times a second at least) */
            show_news(&drag, n, h, NEWS_LINE);
            draw(r, e, n, rows, art, h, lit, hover, hover_rb, (pressed_rb || pressed >= n) ? pressed : -1);
        }
        /* SDL_WaitEvent can come back with no event and no error at once (on a player's Windows,
         * SDL 2.30, issue #49): that closed the picker as it opened. A wait with a timeout, again
         * after an empty one; the window's close and Escape still end it. */
        if (!pad_wait(w, &pad, &ev, 250)) {
            static int said;
            if (!said++) fprintf(stderr, "[picker] a wait with no event (%s): waiting again\n", SDL_GetError());
            continue;
        }
        switch (ev.type) {
        case SDL_QUIT: fprintf(stderr, "[picker] closed (a quit event)\n"); chosen = -1; break;
        case SDL_WINDOWEVENT:
            if (ev.window.event == SDL_WINDOWEVENT_CLOSE) { fprintf(stderr, "[picker] its window closed\n"); chosen = -1; }
            if (ev.window.event == SDL_WINDOWEVENT_LEAVE) hover = -1;
            if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST) pressed = -1;
            break;
        case SDL_MOUSEMOTION: case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
            int x = ev.type == SDL_MOUSEMOTION ? ev.motion.x : ev.button.x;
            int y = ev.type == SDL_MOUSEMOTION ? ev.motion.y : ev.button.y;
            /* Exit follows the entries in the hit list, with no game index. */
            SDL_Point p = {x,y};
            hover = -1;
            for (int i = n; i < drag.n; i++) if (SDL_PointInRect(&p, &drag.hold[i])) hover = i;
            hover_rb = 0;
            for (int i = 0; i < n; i++) {
                SDL_Rect b = rows[i], rb = rebuild_button(b);
                if (SDL_PointInRect(&p, &b)) {
                    hover = i;
                    hover_rb = e[i].state == PICK_LAUNCH && SDL_PointInRect(&p, &rb);
                }
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                pressed = hover;
                pressed_rb = hover_rb;
            }
            if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) {
                if (hover > n && pressed == hover) {
                    if (hover == n+2) { g_pick_news->stop(); show_news(&drag, n, h, NEWS_NONE); }
                    else if (!g_pick_news->open()) show_news(&drag, n, h, NEWS_ADDRESS);
                    if (g_news != NEWS_LINE) hover = -1;
                } else if (hover >= 0 && pressed == hover && pressed_rb == hover_rb) {
                    chosen = hover == n ? -1 : hover;
                    *rebuild = hover_rb;
                }
                pressed = -1;
            }
            break; }
        case SDL_KEYDOWN: {
            SDL_Keycode k = ev.key.keysym.sym;
            if (k == SDLK_ESCAPE) { fprintf(stderr, "[picker] Escape\n"); chosen = -1; }
            else if (k == SDLK_RETURN || k == SDLK_KP_ENTER || k == SDLK_SPACE) chosen = lit;
            else if (k == SDLK_n && g_news == NEWS_LINE && !ev.key.repeat) { if (!g_pick_news->open()) show_news(&drag, n, h, NEWS_ADDRESS); }
            else if (k == SDLK_r && e[lit].state == PICK_LAUNCH) { chosen = lit; *rebuild = 1; }
            else if (k == SDLK_UP) lit = (lit + n - 1) % n;
            else if (k == SDLK_DOWN || k == SDLK_TAB) lit = (lit + 1) % n;
            else if (k >= SDLK_1 && k < SDLK_1 + n) lit = (int)(k - SDLK_1);
            else if (k >= SDLK_KP_1 && k < SDLK_KP_1 + n) lit = (int)(k - SDLK_KP_1);
            if (chosen != -2) key_let_go(ev.key.keysym.scancode);
            break; }
        }
        hand_pointer(hover >= 0);
        if (chosen == -2) draw(r, e, n, rows, art, h, lit, hover, hover_rb, (pressed_rb || pressed >= n) ? pressed : -1);
    }
    hand_pointer(0);
    if (art) SDL_DestroyTexture(art);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_PumpEvents();
    if (chosen >= 0) fprintf(stderr, "[picker] chose %d: %s%s%s (%s)%s\n", chosen + 1, verb(e[chosen].state) ? verb(e[chosen].state) : "",
                             verb(e[chosen].state) ? " " : "", e[chosen].label, e[chosen].note, *rebuild ? ": Rebuild" : "");
    return chosen;
}

/* A question in the picker's look (build.c's ask: build a game now?), which replaces Windows' plain
 * message box (2026-12-05): the program's name, the game and its Obsidian Edition mark, the text, and
 * two buttons. BODY is paragraphs, one a line; one that starts "* " is a point with a gold mark.
 * Returns 1 for YES (clicked, or Return with it lit), 0 for NO (clicked, Escape, the window closed),
 * 2 for BOTH (a third button between them, when BOTH is not NULL: build.c's Build both), -1 when no
 * window could be made (the caller asks in SDL's box). */
#define ASK_W 684
#define ASK_BTN_W 182
#define ASK_BTN_H 36
#define ASK_LINE 20
#define ASK_MAX_LINES 40

typedef struct { const char *s; int len, mark, indent, gap; } AskLine;   /* GAP: room above it */

static int ask_lines(const char *body, AskLine *out)   /* the body broken into lines that fit */
{
    int n = 0, first = 1, was_point = 0;
    for (const char *p = body; *p && n < ASK_MAX_LINES; ) {
        const char *end = strchr(p, '\n');
        if (!end) end = p + strlen(p);
        int point = p[0] == '*' && p[1] == ' ';
        if (point) p += 2;
        int width = (ASK_W - 2 * PAD - (point ? 22 : 0)) / 8, start = 1;
        while (p < end && n < ASK_MAX_LINES) {
            int len = (int)(end - p);
            if (len > width) {                          /* the last space that fits */
                len = width;
                while (len > 0 && p[len] != ' ') len--;
                if (len == 0) len = width;
            }
            out[n++] = (AskLine){ p, len, point && start, point ? 22 : 0, !start || first ? 0 : point && was_point ? 4 : 10 };
            p += len;
            while (p < end && *p == ' ') p++;
            start = 0;
        }
        first = 0; was_point = point;
        p = *end ? end + 1 : end;
    }
    return n;
}

static int ask_head_h(const char *game, int mod) { return !game ? 91 : mod ? 124 : 102; }

/* The I-th of a dialog's K buttons, from the right: [0] at the right edge, [1] left of it and so on. Four of one width have no room: there
 * each gets its LABELS' letters (12 wide, see slab) and an equal share of what is left. */
static SDL_Rect ask_button(const char *const *labels, int k, int i, int h)
{
    SDL_Rect b = { ASK_W - PAD, h - PAD - ASK_BTN_H, ASK_BTN_W, ASK_BTN_H };
    int gap = k > 3 ? 8 : 12, spare = ASK_W - 2 * PAD - (k - 1) * gap;
    for (int j = 0; j < k; j++) spare -= 12 * (int)strlen(labels[j]);
    for (int j = 0; j <= i; j++) {
        if (k > 3) b.w = 12 * (int)strlen(labels[j]) + spare / k;
        b.x -= b.w + (j ? gap : 0);
    }
    return b;
}

/* A dialog's list: its rows stand between the text and the buttons, LIST_ROWS of them at a time, from FIRST on. */
#define LIST_ROWS 6
#define LIST_ROW_H 46
#define LIST_MORE_H 20
typedef struct { const PickEntry *e; int n, first; } AskList;
static int list_shown(const AskList *a) { return a->n < LIST_ROWS ? a->n : LIST_ROWS; }
static int list_h(const AskList *a) { return a->n ? 10 + list_shown(a) * (LIST_ROW_H + 6) + (a->n > LIST_ROWS ? LIST_MORE_H : 0) : 0; }
static SDL_Rect list_row(const AskList *a, int i, int h)     /* the I-th of those shown, in a dialog H high */
{
    SDL_Rect b = { PAD, h - PAD - ASK_BTN_H - 14 - list_h(a) + 10 + i * (LIST_ROW_H + 6), ASK_W - 2 * PAD, LIST_ROW_H };
    return b;
}

static void list_draw(SDL_Renderer *r, const AskList *a, int h, int lit, int hover)     /* (LIT and HOVER: of all of them) */
{
    char line[(ASK_W - 2 * PAD - 24) / 8 + 1];
    for (int i = 0; i < list_shown(a); i++) {
        SDL_Rect b = list_row(a, i, h);
        const PickEntry *e = &a->e[a->first + i];
        int is_lit = a->first + i == lit;
        size_t len = strlen(e->note), room = sizeof line - 1;
        box(r, b, MOD, is_lit || a->first + i == hover ? GOLD : EDGE, is_lit ? 2 : 1);
        text(r, b.x + 12, b.y + 7, e->label, 1, is_lit ? GOLD : TEXT);
        if (len <= room) snprintf(line, sizeof line, "%s", e->note);
        else {                                       /* (a path's end tells it from the others) */
            const char *end = e->note + len - (room - 3);
            while ((*end & 0xC0) == 0x80) end++;     /* (not from the middle of a letter) */
            snprintf(line, sizeof line, "...%s", end);
        }
        text(r, b.x + 12, b.y + 25, line, 1, DIM);
    }
    if (a->n > LIST_ROWS) {
        SDL_Rect b = list_row(a, list_shown(a), h);
        snprintf(line, sizeof line, "%d to %d of %d. Up and Down show the others.", a->first + 1, a->first + LIST_ROWS, a->n);
        text(r, PAD, b.y, line, 1, DIM);
    }
}

static void ask_draw(SDL_Renderer *r, SDL_Texture *art, const char *game, int mod, const char *title, const AskLine *l, int n, int h,
                     const char *const *labels, int k, const AskList *list, int lit, int hover, int pressed)
{
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);           /* (outside the stone: cut away, see stone_window) */
    SDL_RenderClear(r);
    if (art) SDL_RenderCopy(r, art, NULL, NULL);
    int y;
    if (game) {
        text(r, (ASK_W-19*8)/2, 43, "DARK SUN RECOMPILED", 1, DIM);
        inscription(r, chapter(game), ASK_W/2, 66, SDL_strlen(chapter(game)) <= 24 ? 3 : 2, 3);
        if (mod) text(r, (ASK_W-16*8)/2, 101, "OBSIDIAN EDITION", 1, GOLD);
    } else inscription(r, "DARK SUN RECOMPILED", ASK_W/2, 47, 3, 3);
    y = ask_head_h(game, mod);
    SDL_SetRenderDrawColor(r, EDGE.r, EDGE.g, EDGE.b, 255);
    SDL_RenderDrawLine(r, PAD, y, ASK_W - PAD, y);
    y += 16;
    if (title) { text(r, PAD, y, title, 1, GOLD); y += ASK_LINE + 8; }
    char buf[128];
    for (int i = 0; i < n; i++) {
        y += l[i].gap;
        int x = PAD + l[i].indent;
        if (l[i].mark) {
            SDL_SetRenderDrawColor(r, GOLD.r, GOLD.g, GOLD.b, 255);
            for (int d = 0; d < 4; d++) {               /* a small diamond */
                SDL_Rect row = { PAD + 7 - d, y + 5 + d, 2 * d + 2, 1 };
                SDL_Rect row2 = { PAD + 7 - d, y + 12 - d, 2 * d + 2, 1 };
                SDL_RenderFillRect(r, &row); SDL_RenderFillRect(r, &row2);
            }
        }
        int len = l[i].len < (int)sizeof buf - 1 ? l[i].len : (int)sizeof buf - 1;
        memcpy(buf, l[i].s, len); buf[len] = '\0';
        text(r, x, y, buf, 1, TEXT);
        y += ASK_LINE;
    }
    list_draw(r, list, h, lit - k, hover - k);
    for (int i = 0; i < k; i++) {
        SDL_Rect b = ask_button(labels, k, i, h);
        slab(r, b, labels[i], i == lit, i == hover, i == pressed && i == hover);
    }
    SDL_RenderPresent(r);
}

/* The window of a question or a message: LABELS[0..K-1] from the right, [0] lit at the start, or the first of LIST's
 * rows, which are K and on. Returns the button chosen (clicked, or Return with it lit), ESC for Escape or the window closed,
 * -1 when no window could be made. DS_DIALOG_SHOT=<file.bmp> saves the first picture and closes
 * with [0] (tests, and the pictures in the docs). A QUESTION closes with ESC when the Loader's files won't come. */
static int dialog(const char *game, int mod, const char *title, const char *body, const char *const *labels, int k, int esc, AskList list, int question)
{
    AskLine l[ASK_MAX_LINES];
    int n = ask_lines(body, l), gaps = 0;
    for (int i = 0; i < n; i++) gaps += l[i].gap;
    int h = ask_head_h(game, mod) + 16 + (title ? ASK_LINE + 8 : 0) + n * ASK_LINE + gaps + list_h(&list) + 14 + ASK_BTN_H + PAD;
    if (SDL_Init(SDL_INIT_VIDEO) != 0) fprintf(stderr, "[ask] SDL's video: %s\n", SDL_GetError());
    /* Above every other window, and given the keyboard: started by the Obsidian Edition's Loader, it
     * opened behind the Loader's window, which Windows keeps in front of a newcomer (2026-12-05). The
     * hint (SDL 2.24 on, by name for older headers) has SDL take the foreground from the Loader. Not while the Loader
     * is making files: SDL ties this thread's input to the front window's, whose thread answers nothing then, and this
     * window would stand still until the files were made. The Loader has let this program come to the front instead. */
    SDL_SetHint("SDL_HINT_FORCE_RAISEWINDOW", loader_files() ? "1" : "0");
    SDL_Window *w = stone_window("Dark Sun Recompiled", ASK_W, h, SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_ALWAYS_ON_TOP, 0);
    if (!w) { fprintf(stderr, "[ask] no window (%s)\n", SDL_GetError()); return -1; }
    static DragFrame drag;
    drag = (DragFrame){ .lw = ASK_W, .lh = h, .n = k + list_shown(&list) };         /* (4, or 2 and LIST_ROWS, at most) */
    for (int i = 0; i < drag.n; i++) drag.hold[i] = i < k ? ask_button(labels, k, i, h) : list_row(&list, i - k, h);
    frame_drag(w, &drag);
    SDL_Renderer *r = SDL_CreateRenderer(w, -1, SDL_RENDERER_SOFTWARE);
    if (!r) { fprintf(stderr, "[ask] no renderer (%s)\n", SDL_GetError()); SDL_DestroyWindow(w); return -1; }
    SDL_RenderSetLogicalSize(r, ASK_W, h);
    SDL_RaiseWindow(w);
    SDL_SetWindowInputFocus(w);
    SDL_Texture *art = desert_frame(r,ASK_W,h,0);
    int home = list.n ? k : 0, lit = home, hover = -1, chosen = -2, pressed = -1;
    ask_draw(r, art, game, mod, title, l, n, h, labels, k, &list, lit, hover, pressed);
    const char *shot = getenv("DS_DIALOG_SHOT");
    if (shot && *shot) {
        int width, height;
        if (!SDL_GetRendererOutputSize(r, &width, &height)) {
            SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, SDL_PIXELFORMAT_ARGB8888);
            if (s && !SDL_RenderReadPixels(r, NULL, s->format->format, s->pixels, s->pitch)) SDL_SaveBMP(s, shot);
            SDL_FreeSurface(s);
        }
        chosen = home;
    }
    const PadLook pad = {0};
    while (chosen == -2) {
        SDL_Event ev;
        if (question && loader_files() < 0) { chosen = esc; break; }
        if (!pad_wait(w, &pad, &ev, 250)) continue;  /* (an empty wait: issue #49, as the picker) */
        switch (ev.type) {
        case SDL_QUIT: chosen = esc; break;
        case SDL_WINDOWEVENT:
            if (ev.window.event == SDL_WINDOWEVENT_CLOSE) chosen = esc;
            if (ev.window.event == SDL_WINDOWEVENT_LEAVE) hover = -1;
            if (ev.window.event == SDL_WINDOWEVENT_FOCUS_LOST) pressed = -1;
            break;
        case SDL_MOUSEMOTION: case SDL_MOUSEBUTTONDOWN: case SDL_MOUSEBUTTONUP: {
            SDL_Point p = { ev.type == SDL_MOUSEMOTION ? ev.motion.x : ev.button.x,
                            ev.type == SDL_MOUSEMOTION ? ev.motion.y : ev.button.y };
            hover = -1;
            for (int i = 0; i < k; i++) {
                SDL_Rect b = ask_button(labels, k, i, h);
                if (SDL_PointInRect(&p, &b)) {
                    hover = i;
                }
            }
            for (int i = 0; i < list_shown(&list); i++) {
                SDL_Rect b = list_row(&list, i, h);
                if (SDL_PointInRect(&p, &b)) hover = k + list.first + i;
            }
            if (ev.type == SDL_MOUSEBUTTONDOWN && ev.button.button == SDL_BUTTON_LEFT) {
                pressed = hover;
            }
            if (ev.type == SDL_MOUSEBUTTONUP && ev.button.button == SDL_BUTTON_LEFT) {
                if (hover >= 0 && pressed == hover) {
                    chosen = hover;
                }
                pressed = -1;
            }
            break; }
        case SDL_KEYDOWN: {
            SDL_Keycode key = ev.key.keysym.sym;
            if (ev.key.repeat && key != SDLK_UP && key != SDLK_DOWN) break;     /* (Enter still held from the window before) */
            if (key == SDLK_ESCAPE) chosen = esc;
            else if (key == SDLK_RETURN || key == SDLK_KP_ENTER || key == SDLK_SPACE) chosen = lit;
            else if (list.n && (key == SDLK_UP || key == SDLK_DOWN)) lit = lit < k ? home : home + (lit - home + (key == SDLK_UP ? list.n - 1 : 1)) % list.n;
            else if (list.n && (key == SDLK_LEFT || key == SDLK_RIGHT || key == SDLK_TAB)) lit = lit < k - 1 ? lit + 1 : lit < k ? home + list.first : 0;
            else if (key == SDLK_LEFT) lit = (lit + 1) % k;
            else if (key == SDLK_RIGHT || key == SDLK_TAB) lit = (lit + k - 1) % k;
            if (chosen != -2) key_let_go(ev.key.keysym.scancode);
            break; }
        case SDL_MOUSEWHEEL:
            if (list.n > LIST_ROWS && ev.wheel.y) {
                lit = home + SDL_clamp((lit < k ? list.first : lit - home) + (ev.wheel.y > 0 ? -1 : 1), 0, list.n - 1);
                hover = pressed = -1;                /* (another row may be under the pointer now) */
            }
            break;
        }
        if (lit >= home + list.first + LIST_ROWS) list.first = lit - home - LIST_ROWS + 1;
        if (list.n && lit >= k && lit < home + list.first) list.first = lit - home;
        hand_pointer(hover >= 0);
        if (chosen == -2) ask_draw(r, art, game, mod, title, l, n, h, labels, k, &list, lit, hover, pressed);
    }
    hand_pointer(0);
    if (art) SDL_DestroyTexture(art);
    SDL_DestroyRenderer(r);
    SDL_DestroyWindow(w);
    SDL_PumpEvents();
    return chosen;
}

/* The same with K buttons, 2 to 4, LABELS from the right: [0] lit, and the last what Escape and the window's close mean. Which it was, or -1. */
int picker_ask_of(const char *game, int mod, const char *title, const char *body, const char *const *labels, int k)
{
    int c = dialog(game, mod, title, body, labels, k, k - 1, (AskList){0}, 1);
    if (c >= 0) fprintf(stderr, "[ask] %s\n", labels[c]);
    return c;
}

int picker_ask(const char *game, int mod, const char *title, const char *body, const char *yes, const char *no, const char *both)
{
    const char *labels[3] = { yes, both ? both : no, no };   /* (from the right: yes, both, no) */
    int k = both ? 3 : 2;
    int c = picker_ask_of(game, mod, title, body, labels, k);
    return c <= 0 ? c < 0 ? -1 : 1 : c == k - 1 ? 0 : 2;
}

/* The same with a KEEP that Return, Escape and the window's close all mean, and an ANYWAY to be clicked: 1, ANYWAY; 0; -1, no window. */
int picker_keep(const char *game, int mod, const char *title, const char *body, const char *keep, const char *anyway)
{
    const char *labels[2] = { keep, anyway };
    int c = dialog(game, mod, title, body, labels, 2, 0, (AskList){0}, 0);
    if (c >= 0) fprintf(stderr, "[ask] %s\n", labels[c]);
    return c;
}

/* A message in the same look (build.c's tell_player: every message this program shows the player, Daaki
 * 2026-12-08, in place of Windows' plain box): the program's name (and the game's, with its mark,
 * when GAME is given), TITLE in gold, BODY as picker_ask's, OK at the right, and EXTRA left of it
 * when not NULL (Show the log). Returns 1 for EXTRA, 0 for OK (Return, Escape, the window closed),
 * -1 when no window could be made. */
int picker_tell(const char *game, int mod, const char *title, const char *body, const char *extra)
{
    const char *labels[2] = { "OK", extra };
    int c = dialog(game, mod, title, body, labels, extra ? 2 : 1, 0, (AskList){0}, 0);
    return c < 0 ? -1 : c == 1;
}

/* Which of the N entries E, each a row to press with its label and its note under it: its place, -1 for Back (Escape, the
 * window closed), -2 when no window could be made, N for EXTRA, a button left of Back. TITLE and BODY as picker_tell's. */
int picker_list(const char *game, int mod, const char *title, const char *body, const PickEntry *e, int n, const char *extra)
{
    const char *labels[2] = { "Back", extra };
    int c = dialog(game, mod, title, body, labels, 2, 0, (AskList){ e, n, 0 }, 0);
    fprintf(stderr, "[list] %s\n", c < 0 ? "no window" : c > 1 ? e[c - 2].note : labels[c]);
    return c < 0 ? -2 : c > 1 ? c - 2 : c ? n : -1;
}

/* Foreground builds only. Dismissing the meter leaves the build running. */
#define METER_H 328
#define METER_W 684
enum { METER_BUILD, METER_UNPACK, METER_AREAS };
struct BuildMeter {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *frame;
    char game[160], line[512];
    int mod, work;                           /* (WORK: what is done, METER_BUILD and the rest) */
};

static void meter_draw(BuildMeter *m)
{
    SDL_Renderer *r = m->renderer;
    SDL_SetRenderDrawColor(r, 0, 0, 0, 255);
    SDL_RenderClear(r);
    if (m->frame) SDL_RenderCopy(r, m->frame, NULL, NULL);
    text(r, (METER_W-19*8)/2, 43, "DARK SUN RECOMPILED", 1, DIM);
    char title[200];
    snprintf(title, sizeof title, "%s %s", m->work == METER_UNPACK ? "UNPACKING" : m->work == METER_AREAS ? "PREPARING" : "BUILDING", chapter(m->game));
    inscription(r, title, METER_W/2, 66, strlen(title) <= 24 ? 3 : 2, 3);
    const char *edition = m->work == METER_UNPACK ? "From the installer" : m->mod ? "OBSIDIAN EDITION" : "Without the mod";
    for (int x=60; x<=METER_W/2-92; ++x) {
        int v = 55 + (x-60)/2;
        SDL_SetRenderDrawColor(r,v,v,v+23,255);
        SDL_RenderDrawPoint(r,x,113);
        SDL_RenderDrawPoint(r,METER_W-x,113);
    }
    if (m->mod) box(r,(SDL_Rect){METER_W/2-70,103,140,20},MOD,EDGE_LIT,1);
    text(r, (METER_W-(int)strlen(edition)*8)/2, 105, edition, 1, GOLD);

    char line[sizeof m->line];
    strcpy(line, m->line);
    char *field = strstr(line, " | ");
    if (field) {
        *field = 0;
        text(r, 570, 143, line, 2, GOLD);
        int width = 490 * atoi(line) / 100;
        /* Recess the trough, with a bright lower lip. Each tile catches the light. */
        static const Uint8 lips[] = {22, 98, 153, 76, 44, 17, 12};
        for (int i=0; i<7; ++i) {
            int upper = lips[i], lower = lips[6-i];
            SDL_SetRenderDrawColor(r,upper,upper,upper+24,255);
            SDL_RenderDrawLine(r,49+i,139+i,552-i,139+i);
            SDL_RenderDrawLine(r,49+i,139+i,49+i,176-i);
            SDL_SetRenderDrawColor(r,lower,lower,lower+24,255);
            SDL_RenderDrawLine(r,49+i,176-i,552-i,176-i);
            SDL_RenderDrawLine(r,552-i,139+i,552-i,176-i);
        }
        SDL_Rect trough = {56,146,490,24};
        SDL_SetRenderDrawColor(r,14,11,26,255);
        SDL_RenderFillRect(r,&trough);
        static const Uint32 bands[] = {
            0xffea94, 0xe99514, 0xffbd0b, 0xffe448, 0xfff5a2, 0xffde25,
            0xffbd00, 0xff9b06, 0xfe7b08, 0xe65a00, 0xa93706, 0x58200c
        };
        for (int x=0; x<width; x+=14) {
            int tile = SDL_min(12,width-x);
            for (int j=0; j<12; ++j) {
                Uint32 c = bands[j];
                SDL_SetRenderDrawColor(r,c>>16,(c>>8)&255,c&255,255);
                SDL_Rect bar = {56+x,146+2*j,tile,2};
                SDL_RenderFillRect(r,&bar);
            }
            SDL_SetRenderDrawColor(r,255,227,100,255);
            SDL_RenderDrawLine(r,56+x,146,56+x,166);
            if (tile>1) {
                SDL_SetRenderDrawColor(r,147,64,13,255);
                SDL_RenderDrawLine(r,55+x+tile,147,55+x+tile,169);
            }
        }
        int y = 189;
        while (field && y < METER_H - 18) {
            char *part = field + 3;
            field = strstr(part, " | ");
            if (field) *field = 0;
            text(r, 52, y, part, 1, y == 189 ? GOLD : TEXT);
            y += 26;
        }
    } else text(r, 52, 189, m->work == METER_UNPACK ? "Opening the installer..." : m->work == METER_AREAS ? "Reading the maps..." : "Starting the builder...", 1, TEXT);
    const char *shot = getenv("DS_PROGRESS_SHOT");
    if (!shot) shot = getenv("DS_DIALOG_SHOT");
    if (shot && *shot && m->line[0]) {
        int w, h;
        if (!SDL_GetRendererOutputSize(r, &w, &h)) {
            SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
            if (s && !SDL_RenderReadPixels(r, NULL, s->format->format, s->pixels, s->pitch))
                SDL_SaveBMP(s, shot);
            SDL_FreeSurface(s);
        }
    }
    SDL_RenderPresent(r);
}

void meter_close(BuildMeter *m)
{
    if (!m) return;
    if (m->frame) SDL_DestroyTexture(m->frame);
    if (m->renderer) SDL_DestroyRenderer(m->renderer);
    if (m->window) SDL_DestroyWindow(m->window);
    SDL_free(m);
}

static BuildMeter *meter_of(const char *game, int mod, int work)
{
    if (SDL_Init(SDL_INIT_VIDEO)) return NULL;
    BuildMeter *m = SDL_calloc(1, sizeof *m);
    if (!m) return NULL;
    SDL_strlcpy(m->game, game, sizeof m->game);
    char *suffix = strstr(m->game, " (Obsidian Edition)");
    if (suffix) *suffix = 0;
    m->mod = mod;
    m->work = work;
    m->window = stone_window(work == METER_UNPACK ? "Dark Sun Recompiled - Unpacking" : work == METER_AREAS ? "Dark Sun Recompiled - HD-2D view" : "Dark Sun Recompiled - Building", METER_W, METER_H, SDL_WINDOW_ALLOW_HIGHDPI, 0);
    static DragFrame drag = { .lw = METER_W, .lh = METER_H };
    if (m->window) frame_drag(m->window, &drag);
    if (m->window) m->renderer = SDL_CreateRenderer(m->window, -1, SDL_RENDERER_SOFTWARE);
    if (!m->renderer) { meter_close(m); return NULL; }
    SDL_RenderSetLogicalSize(m->renderer, METER_W, METER_H);
    m->frame = desert_frame(m->renderer,METER_W,METER_H,0);
    meter_draw(m);
    return m;
}

BuildMeter *meter_open(const char *game, int mod) { return meter_of(game, mod, METER_BUILD); }
BuildMeter *meter_open_unpacking(const char *game) { return meter_of(game, 0, METER_UNPACK); }
BuildMeter *meter_open_areas(const char *game, int mod) { return meter_of(game, mod, METER_AREAS); }

void meter_update(BuildMeter *m, const char *line)
{
    SDL_Event e;
    int redraw = 0;
    const PadLook pad = {0};
    loader_files();                             /* (seen while it can be: the Loader may end before the build does) */
    while (pad_poll(m->window, &pad, &e)) {
        if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) ||
            (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_CLOSE))
            SDL_HideWindow(m->window);
        if (e.type == SDL_WINDOWEVENT && (e.window.event == SDL_WINDOWEVENT_EXPOSED ||
            e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED)) redraw = 1;
    }
    if (line && strspn(line, "0123456789") <= 3 && SDL_isdigit(*line) &&
        atoi(line) <= 100 && !strncmp(line + strspn(line, "0123456789"), "% | step ", 9)) {
        SDL_strlcpy(m->line, line, sizeof m->line);
        redraw = 1;
    }
    if (redraw) meter_draw(m);
}
