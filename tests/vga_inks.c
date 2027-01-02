/* The painted colors of what a game draws on its pages itself (vga.c): kept through both ways a game copies a page, by the latches and a word at
 * a time (a missile's: 0A20:2B93 in Shattered Lands), and gone with the dot. */
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "runtime.h"
#include "wide.h"
#include "paints.h"
#include "shines.h"

CPU *g_cpu;
uint32_t *ds_code_base;
int wide_world_terrain;
uint8_t *bios_text_mem(CPU *cpu) { (void)cpu; return NULL; }
void dispatch_backtrace(void) {}
uint64_t host_us(void) { return 0; }
void panel_overlay(uint32_t *rgba, int w, int h, const uint32_t *pal) { (void)rgba; (void)w; (void)h; (void)pal; }
void wide_texts_overlay(uint32_t *rgba, int w, int h, const uint32_t *pal) { (void)rgba; (void)w; (void)h; (void)pal; }
uint32_t see_through_dot(CPU *cpu, int x, int y, int again) { (void)cpu; (void)x; (void)y; (void)again; return 0; }
DotMark shine_mark(unsigned kind) { (void)kind; return 0; }
void trace(const char *fmt, ...) { (void)fmt; }
int wide_enabled(void) { return 1; }
int wide_present(uint32_t *rgba) { (void)rgba; return 0; }
void wide_pointer_painted(unsigned a, unsigned p, uint8_t n, uint16_t i) { (void)a; (void)p; (void)n; (void)i; }
int wide_pointer_pixel(unsigned a, unsigned p, uint8_t c) { (void)a; (void)p; (void)c; return 0; }
void wide_pointer_tag(int on) { (void)on; }

static void set(uint16_t port, int index, int value) { vga_port_out(port, (uint8_t)index); vga_port_out((uint16_t)(port+1), (uint8_t)value); }
static void put(unsigned at, uint8_t v) { recomp_mem_write8(NULL, 0xA0000 + at, v); }
static uint8_t get(unsigned at) { uint8_t v = 0; recomp_mem_read8(NULL, 0xA0000 + at, &v); return v; }
static uint32_t paints[64000];

int main(void)
{
    vga_set_mode(NULL, 0x13);
    set(0x3C4, 4, 6);                           /* (planes, as the games have them) */
    /* a picture of 8 by 1 on the page not shown, at 4, 0: its second dot is not painted */
    static const uint8_t pixels[8] = {21, 22, 23, 24, 25, 26, 27, 28};
    uint16_t inks[8];
    for (int i = 0; i < 8; i++) inks[i] = i == 1 ? 0 : (uint16_t)(PAINT_FIRST + i);
    static const int clip[4] = {0, 0, 319, 199};
    wide_vga_frame();
    wide_vga_inks(0x4000, 80, 4, 0, 8, 1, pixels, inks, 0, clip);
    for (int i = 0; i < 8; i++) { set(0x3C4, 2, 1 << (i & 3)); put(0x4000 + 1 + (unsigned)i/4, pixels[i]); }
    wide_vga_live_paints(paints);
    for (int i = 0; i < 320; i++) assert(!paints[i]);

    /* to the page shown a word at a time, plane by plane: 8 further on */
    for (int p = 0; p < 4; p++) {
        set(0x3C4, 2, 1 << p); set(0x3CE, 4, p);
        uint8_t a = get(0x4001), b = get(0x4002);
        put(3, a); put(4, b);
    }
    wide_vga_live_paints(paints);
    for (int i = 0; i < 8; i++) assert(paints[12+i] == (i == 1 ? 0 : (uint32_t)pixels[i] << 16 | inks[i]));

    /* by the latches, a row below; then the ground comes back over the first */
    set(0x3C4, 2, 15); set(0x3CE, 5, 0x41);
    for (unsigned k = 0; k < 2; k++) { get(0x4001 + k); put(80 + 3 + k, 0); }
    set(0x3CE, 5, 0x40);
    put(3, 90); put(4, 90);
    wide_vga_live_paints(paints);
    static uint16_t shown[64000];
    wide_vga_live_inks(shown);
    for (int i = 0; i < 8; i++) {
        assert(paints[320+12+i] == (i == 1 ? 0 : (uint32_t)pixels[i] << 16 | inks[i]) && shown[320+12+i] == inks[i]);
        assert(!shown[12+i]);                   /* (its number is another now) */
    }

    /* the picture moved by dots (pel panning, the sequel's shaking screen): for the game's own screen, not while the map is the wide view's */
    static uint8_t dots[64000], tags[64000];
    for (int p = 0; p < 4; p++) { set(0x3C4, 2, 1 << p); put(3, (uint8_t)(91 + p)); put(4, (uint8_t)(95 + p)); }
    vga_port_in(0x3DA);
    vga_port_out(0x3C0, 0x33); vga_port_out(0x3C0, 4);
    for (int on = 0; on < 2; on++) {
        wide_vga_pan(on);
        wide_vga_live(dots, tags);
        for (int i = 0; i < 6; i++) assert(dots[12+i] == 91 + i + (on ? 2 : 0));
    }
    /* ... and a scene over the wide map: the page as it stands, with how far it was moved (the start, 2 bytes right and a row down) */
    wide_vga_pan(0);
    for (int p = 0; p < 4; p++) { set(0x3C4, 2, 1 << p); put(80 + 5, (uint8_t)(101 + p)); }
    set(0x3D4, 13, 82);
    int dx, dy;
    wide_vga_steady(1);
    wide_vga_live(dots, tags);
    assert(dots[12] == 91 && dots[320 + 20] == 101);
    wide_vga_shaken(&dx, &dy);
    assert(dx == -10 && dy == -1);              /* (8 by the start, 2 by the panning) */
    set(0x3D4, 12, 0x3F); set(0x3D4, 13, 0xFF); /* (a byte left of the second page, at 4000h) */
    wide_vga_shaken(&dx, &dy);
    assert(dx == 2 && dy == 0);
    wide_vga_steady(0);
    puts("the page's painted colors: ok");
    return 0;
}
