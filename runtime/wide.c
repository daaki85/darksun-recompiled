/* Shattered Lands map projection. All guest calls run synchronously at the game's
 * page flip on a private CPU, conventional memory and VGA aperture. */
#include "wide.h"
#include <SDL.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

typedef struct {
    int camera_x, camera_y, region, ready;
    uint8_t world[WIDE_H][WIDE_W], visible[WIDE_H][WIDE_W];
    uint8_t ui[64000];
} WideMap;

static WideMap map;
static SDL_mutex *lock;
static unsigned ds, gfx;
static recomp_fn terrain, objects, icons, status;
static uint8_t memory[MEM_SIZE];
static CPU guest;
int wide_drawing;
static jmp_buf escape;
static const char *failure;
static int stats;

void wide_abort(const char *service)
{
    failure = service;
    longjmp(escape, 1);
}

void wide_init(void)
{
    const char *setting = getenv("DS_WIDE");
    if ((setting && !strcmp(setting, "0")) ||
        (strcmp(g_game->tag, "ds1") && strcmp(g_game->tag, "ds1o"))) return;
    unsigned load = g_game->entry_cs;
    ds = load + 0x4356;
    gfx = load + 0x0980;
    /* Offsets relative to the EXE load address in both the plain and helper lifts.
     * These are the four far calls inside the game's whole-view routine. */
    terrain = dispatch_lookup(load * 16 + 0x21C0E);
    objects = dispatch_lookup(load * 16 + 0x1DBD2);
    icons = dispatch_lookup(load * 16 + 0x1994A);
    status = dispatch_lookup(load * 16 + 0x19908);
    if (terrain && objects && icons && status) lock = SDL_CreateMutex();
    stats = getenv("DS_WIDE_STATS") != NULL;
}

static void start_pass(CPU *cpu, int x, int y)
{
    wide_dos_reset();
    guest = *cpu;
    memcpy(memory, cpu->mem, sizeof memory);
    guest.mem = memory;
    guest.ds = ds;
    mem_write16(&guest, ds, 0x1178, x);
    mem_write16(&guest, ds, 0x117A, y);
    wide_vga_begin();
    g_recomp_tick_budget = INT_MAX;
}

static void call_view(recomp_fn fn, int words)
{
    push16(&guest, guest.cs);
    push16(&guest, 0xFFFF);
    fn(&guest);
    guest.sp += words * 2;
}

static int clamp(int v, int max)
{
    return v < 0 ? 0 : v > max ? max : v;
}

static void draw_page(CPU *cpu, int col, int row, int left, int top, int page)
{
    int wx = left + col * 320, wy = top + row * 160;
    int x = clamp(wx, 1728), y = clamp(wy, 1368);
    start_pass(cpu, x, y);
    push16(&guest, y); push16(&guest, x); push16(&guest, 1);
    call_view(terrain, 3);
    push16(&guest, 3); push16(&guest, 1); push16(&guest, y); push16(&guest, x);
    call_view(objects, 4);
    static uint8_t pixels[64000];
    wide_vga_page(page, pixels);
    int width = 320 - abs(x - wx);
    if (width <= 0) return;
    int first = wx < x ? x - wx : 0;
    for (int r = 0; r < 200; r++) {
        int sy = wy + r - y;
        if (sy < 0 || sy >= 200) continue;
        int dst = col * 320 + first;
        memcpy(map.world[row * 160 + r] + dst, pixels + sy * 320 + wx + first - x, width);
        memset(map.visible[row * 160 + r] + dst, 1, width);
    }
}

static void draw_ui(CPU *cpu, int x, int y, int page)
{
    start_pass(cpu, x, y);
    wide_vga_mark(1);
    push16(&guest, 1);
    call_view(icons, 1);
    push32(&guest, 1);
    call_view(status, 2);
    wide_vga_mask(page, map.ui);
}

void wide_flip(CPU *cpu)
{
    if (!lock || cpu->cs != gfx || wide_drawing) return;
    int screen = mem_read16(cpu, ds, 0x0BC9);
    int x = (int16_t)mem_read16(cpu, ds, 0x1178), y = (int16_t)mem_read16(cpu, ds, 0x117A);
    int region = mem_read16(cpu, ds, 0x117C), page = mem_read16(cpu, gfx, 6);
    SDL_LockMutex(lock);
    if (screen != 1 || x < 0 || x > 1728 || y < 0 || y > 1368 ||
        (page != 0xA000 && page != 0xA400)) {
        map.ready = 0;
        SDL_UnlockMutex(lock);
        return;
    }
    int refresh = !map.ready || map.camera_x != x || map.camera_y != y || map.region != region;
    int budget = g_recomp_tick_budget, interrupt_depth = g_in_int;
    uint16_t enter_ip = recomp_enter_ip;
    uint64_t start = stats ? host_us() : 0;
    failure = NULL;
    wide_returns_save();
    wide_drawing = 1;
    if (!setjmp(escape)) {
        if (refresh) {
            memset(map.visible, 0, sizeof map.visible);
            for (int row = 0; row < 2; row++)
                for (int col = 0; col < 2; col++)
                    draw_page(cpu, col, row, x - 160, y - 80, page);
        }
        draw_ui(cpu, x, y, page);
    }
    wide_vga_end();
    wide_returns_restore();
    wide_drawing = 0;
    recomp_enter_ip = enter_ip;
    g_in_int = interrupt_depth;
    g_recomp_tick_budget = budget;
    map.ready = !failure; map.camera_x = x; map.camera_y = y; map.region = region;
    if (stats) fprintf(stderr, "[wide] region=%x camera=%d,%d pages=%d us=%llu %s\n",
        region,x,y,refresh ? 4 : 0,(unsigned long long)(host_us()-start),failure ? failure : "ok");
    SDL_UnlockMutex(lock);
}

int wide_active(void)
{
    if (!lock || !g_cpu || mem_read16(g_cpu, ds, 0x0BC9) != 1) return 0;
    SDL_LockMutex(lock);
    int ready = map.ready;
    SDL_UnlockMutex(lock);
    return ready;
}

/* Compose on the 1080-line reference canvas. SDL applies one final fit to the window. */
enum { UI_LEFT = (WIDE_OUTPUT_W - 320*5)/2, UI_TOP = (WIDE_OUTPUT_H - 200*5)/2 };
static void block(uint32_t *rgba, int x, int y, int size, uint32_t colour)
{
    for (int r = 0; r < size; r++)
        for (int c = 0; c < size; c++) rgba[(y+r)*WIDE_OUTPUT_W+x+c] = colour;
}

int wide_present(uint32_t *rgba)
{
    if (!wide_active()) return 0;
    SDL_LockMutex(lock);
    if (!map.ready) { SDL_UnlockMutex(lock); return 0; }
    uint32_t pal[256];
    static uint8_t live[64000], pointer[64000];
    wide_vga_palette(pal);
    wide_vga_live(live, pointer);
    for (int y = 0; y < WIDE_H; y++) {
        uint32_t *dst = rgba+y*3*WIDE_OUTPUT_W;
        for (int x = 0; x < WIDE_W; x++) {
            uint32_t colour = map.visible[y][x] ? pal[map.world[y][x]] : 0xFF000000;
            if (x >= 160 && x < 480 && y >= 80 && y < 280) {
                int i = (y-80)*320 + x-160;
                if (!map.ui[i] && !pointer[i]) colour = pal[live[i]];
            }
            dst[3*x] = dst[3*x+1] = dst[3*x+2] = colour;
        }
        memcpy(dst+WIDE_OUTPUT_W,dst,WIDE_OUTPUT_W*4);
        memcpy(dst+WIDE_OUTPUT_W*2,dst,WIDE_OUTPUT_W*4);
    }
    for (int i = 0; i < 64000; i++) if (map.ui[i])
        block(rgba, UI_LEFT+(i%320)*5, UI_TOP+(i/320)*5, 5, pal[live[i]]);
    const uint8_t *pic;
    int px,py,pw,ph;
    if (panel_picture(&pic,&px,&py,&pw,&ph))
        for (int y=0;y<ph;y++) for (int x=0;x<pw;x++)
            block(rgba,WIDE_OUTPUT_W-5*(pw-x),WIDE_OUTPUT_H-5*(ph-y),5,
                  pal[pic[y*pw+(x%4)*(pw/4)+x/4]]);
    SDL_UnlockMutex(lock);
    return 1;
}

int wide_mouse(int wx, int wy, int *x, int *y)
{
    const uint8_t *pic;
    int px,py,pw,ph;
    if (panel_picture(&pic,&px,&py,&pw,&ph) && wx>=WIDE_OUTPUT_W-5*pw &&
        wy>=WIDE_OUTPUT_H-5*ph && wx<WIDE_OUTPUT_W && wy<WIDE_OUTPUT_H) {
        *x=px+(wx-(WIDE_OUTPUT_W-5*pw))/5; *y=py+(wy-(WIDE_OUTPUT_H-5*ph))/5;
        return 1;
    }
    if (wx>=UI_LEFT && wy>=UI_TOP && wx<UI_LEFT+1600 && wy<UI_TOP+1000) {
        int ux=(wx-UI_LEFT)/5, uy=(wy-UI_TOP)/5;
        SDL_LockMutex(lock);
        int ui=map.ui[uy*320+ux];
        SDL_UnlockMutex(lock);
        if (ui) { *x=ux; *y=uy; return 1; }
    }
    if (wx<480 || wx>=1440 || wy<240 || wy>=840) return 0;
    *x=(wx-480)/3; *y=(wy-240)/3;
    return 1;
}
