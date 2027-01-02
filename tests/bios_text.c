/* INT 10h's text services (runtime/bios.c) with the cursor off the 80x25 screen, where INT 10h
 * AH=02h may put it (a program parks it at row 25 to hide it): nothing may be read or written
 * outside the text screen's cells. Under a resident helper (the mod's builds of both games) those
 * are a buffer of the runtime's own, 4000 bytes, so this test runs under the address sanitizer.
 *
 * And the XMS driver's move (function 0Bh) to and from video memory, which goes through the VGA: a
 * length so large that the end of the move comes round past 4 GB is refused, not taken for a move
 * inside video memory; a move partly in video memory puts those bytes through the VGA and the rest in memory.
 * Function 08h's largest block is one 09h can give (the free kilobytes may lie in pieces), and 0Eh's count
 * of free handles is the handles not taken.
 *
 * And the mouse driver's limits (INT 33h functions 07h and 08h), which a driver takes in either
 * order: a maximum given first does not mirror the pointer, and limits one apart the wrong way
 * round leave function 04h something to divide by. Function 00h (reset) and 21h (software reset) put
 * the default limits back, as a driver does; function 09h (the pointer's shape), which each game calls
 * once, is taken (the runtime draws no driver pointer: the games draw their own).
 *
 * And the BIOS's keyboard buffer (0040:001E), where the mod's Loader finds the keys pressed, as in DOSBox: each
 * key's word in the next of its sixteen places, round and round, and none for a key let go.
 *
 * And the timer: every period gone by between two polls has its interrupt (Wake of the Ravager's 1000 Hz
 * with polls a little over a millisecond apart ran slow, one interrupt standing for two), but a long stall
 * is not made up for in a burst. And a loop that has interrupts off at every place the regular polls fall has
 * them all the same, each as soon as they are on (Wake's opening stopped for good at its narrator's second
 * piece of speech: issue 388). */
#include "../runtime/runtime.h"
#include "../runtime/xms.h"
#include "../runtime/ivt.h"
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>

/* what bios.c needs of the rest of the program */
static const GameDesc game = { .tsr_cs = 0x0B00 };     /* a resident helper: the runtime's own text buffer */
const GameDesc *g_game = &game;
CPU *g_cpu;
int wide_drawing, g_disc_drive;
int fight_text_host(void) { return 0; }
void sound_place_event(CPU *cpu, int from) {}
int panel_event_begin(CPU *cpu, int off_log) { return 0; }
void panel_event_end(CPU *cpu, int was) {}
const char *g_cd_dir, *g_disc_dir;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base = code_base;
/* The VGA behind A000h-AFFFh (vga.c: its planes, not the memory array), here one array */
static uint8_t video[0x10000];
int recomp_mem_write8(CPU *cpu, uint32_t addr, uint8_t val)
{
    if (addr < 0xA0000 || addr >= 0xB0000) return 0;
    video[addr - 0xA0000] = val;
    return 1;
}
int recomp_mem_read8(CPU *cpu, uint32_t addr, uint8_t *out)
{
    if (addr < 0xA0000 || addr >= 0xB0000) return 0;
    *out = video[addr - 0xA0000];
    return 1;
}
static int unhandled;                                   /* trace lines that say a call was not handled */
void trace(const char *fmt, ...) { if (strstr(fmt, "unhandled")) unhandled++; }
void dos_service(CPU *cpu) {}
int recomp_dispatch(CPU *cpu, unsigned seg, unsigned off) { return 0; }
void helper_site_enter(CPU *cpu) {}
void helper_site_leave(CPU *cpu) {}
static uint64_t clock_us;
uint64_t host_us(void) { return clock_us; }
void host_sleep_us(unsigned us) {}
static int page;                                        /* the polls a page of the Loader's stays open for */
static int calls, served_in_irq;
int calendar_hold(int open) { (void)open; if (page <= 0) return 0; clock_us += 1000; page--; return 1; }
int ail_music_plays(void) { return 1; }
void ail_serve_music(CPU *cpu) { calls++; served_in_irq += !(cpu->flags & FLAG_IF); cpu->ax = 0xDEAD; }
int calendar_active(void) { return 0; }
int host_key_pop(uint16_t *word, int peek) { return 0; }
uint8_t host_scancode(void) { return 0; }
static int mouse_x, mouse_y, set_x = -1, set_y = -1;      /* the host's pointer on the game's 320x200 screen, and where the driver last put it */
void host_mouse(int *x, int *y, int *buttons, int *place) { *x = mouse_x; *y = mouse_y; *buttons = *place = 0; }
void host_mouse_set(int x, int y) { set_x = x; set_y = y; }
static int wide, intro_tag = -1;
int wide_enabled(void) { return wide; }
int wide_sun_on(void) { return 0; }
static int scroll_checks, far_answer;
void wide_scroll_stop(int *x, int *y) { (void)x; (void)y; scroll_checks++; }
int wide_far_thing(CPU *c) { (void)c; return far_answer; }
void wide_cine_pointer(CPU *cpu, uint16_t pos) { intro_tag = pos; }
void wide_shop_mouse(int *x, int *y, int *buttons) {}
uint8_t vga_port_in(uint16_t port) { return 0; }
void vga_was_away(uint64_t from, uint64_t to) { (void)from; (void)to; }
void vga_port_out(uint16_t port, uint8_t val) {}
void vga_set_mode(CPU *cpu, int mode) {}
int vga_mode(void) { return 3; }
int vga_text_mode(void) { return 1; }
int panel_port_in(uint16_t port, uint8_t *v) { return 0; }
int panel_port_out(uint16_t port, uint8_t v) { return 0; }
static uint16_t key_word;                                   /* (the key INT 9 finds pressed: 0 for a release) */
uint16_t host_key_commit(void) { return key_word; }
#define UNUSED(name) void name(void) { abort(); }
UNUSED(cd_device_request) UNUSED(dispatch_backtrace) UNUSED(mpu_port_in) UNUSED(mpu_port_out)
UNUSED(opl_port_in) UNUSED(opl_port_out) UNUSED(ravager_blit) UNUSED(ravager_object) UNUSED(ravager_object_done)
UNUSED(ravager_tile) UNUSED(recomp_entered) UNUSED(recomp_last_entered) UNUSED(rtc_read) UNUSED(rtc_select)
UNUSED(sb_port_in) UNUSED(audio_sb_out) UNUSED(wide_abort) UNUSED(wide_dos_read) UNUSED(wide_flip)
UNUSED(wide_frame_scope) UNUSED(wide_store_scope) UNUSED(wide_pass_tick) UNUSED(wide_flight_step)
void vga_burst(int on) { (void)on; abort(); }
UNUSED(wide_status) UNUSED(wide_text_event)

void wide_creation_tick(CPU *cpu) {}
void wide_sample_windows(CPU *cpu) {}

static CPU cpu;
static void cursor(int col, int row) { cpu.ah = 2; cpu.bh = 0; cpu.dl = (uint8_t)col; cpu.dh = (uint8_t)row; bios_service(&cpu, 0x10); }

/* XMS function 0Bh: LEN bytes from one place to another, each a handle and an offset in its block, or handle 0
 * and a segment:offset in conventional memory. AX is 1 if it was done; else BL is the error. */
static void xms_move(uint32_t len, uint16_t from_handle, uint32_t from, uint16_t to_handle, uint32_t to)
{
    uint8_t *p = cpu.mem + 0x30100;
    memcpy(p, &len, 4); memcpy(p + 4, &from_handle, 2); memcpy(p + 6, &from, 4); memcpy(p + 10, &to_handle, 2); memcpy(p + 12, &to, 4);
    cpu.ds = 0x3000; cpu.si = 0x100; cpu.ah = 0x0B; cpu.bl = 0;
    xms_service(&cpu);
}

/* INT 33h: function AX with CX and DX (07h, 08h: the pointer's limits across and down; 04h: put it at CX, DX;
 * 03h: where it is, in CX and DX) */
static void mouse(uint16_t ax, uint16_t cx, uint16_t dx) { cpu.ax = ax; cpu.cx = cx; cpu.dx = dx; bios_service(&cpu, 0x33); }
/* The BIOS's count of timer interrupts (0040:006C) after POLLS polls EVERY microseconds apart, the timer at HZ */
static unsigned ticks(unsigned hz, unsigned polls, unsigned every)
{
    unsigned div = 1193182 / hz;
    pit_write(0x43, 0x36); pit_write(0x40, (uint8_t)div); pit_write(0x40, (uint8_t)(div >> 8));
    memset(cpu.mem + 0x46C, 0, 4);
    cpu.flags |= FLAG_IF;
    while (polls--) { clock_us += every; irq_poll(&cpu); }
    return cpu.mem[0x46C] | cpu.mem[0x46D] << 8;
}
/* The same count after MS milliseconds of a loop that polls a sound driver: of the 10 ticks of a round (100
 * microseconds) the last alone has interrupts on. The polls are 2000 ticks apart, so each falls at the same
 * place of a round, FIRST ticks into it. */
extern int g_recomp_tick_budget;
void recomp_tick(CPU *cpu);
static unsigned driver_loop(unsigned ms, int first)
{
    ticks(1000, 0, 0);
    g_recomp_tick_budget = 2000 + first;
    for (unsigned tick = 0; tick < ms * 100; tick++) {
        if (tick % 10 == 9) cpu.flags |= FLAG_IF; else cpu.flags &= ~FLAG_IF;
        clock_us += 10;
        if (--g_recomp_tick_budget <= 0) recomp_tick(&cpu);
    }
    return cpu.mem[0x46C] | cpu.mem[0x46D] << 8;
}
/* And after a second of a loop of 64 function entries (1 ms) with no tick in it, interrupts on at the ON-th alone */
static unsigned entry_loop(unsigned on)
{
    static unsigned long entered;
    ticks(1000, 0, 0);
    for (unsigned i = 0; i < 64000; i++) {
        if (++entered % 64 == on) cpu.flags |= FLAG_IF; else cpu.flags &= ~FLAG_IF;
        if (!(entered % 32)) clock_us += 500;
        irq_at_entry(&cpu, entered);
    }
    return cpu.mem[0x46C] | cpu.mem[0x46D] << 8;
}
static void mouse_to(uint16_t x, uint16_t y) { set_x = set_y = -1; mouse(4, x, y); }
/* The BIOS's interrupt for a key: WORD as INT 16h gives it, 0 for a key let go */
static void key_pressed(uint16_t word) { key_word = word; bios_service(&cpu, 0x09); }
static uint16_t bda(unsigned at) { return (uint16_t)(cpu.mem[0x400 + at] | cpu.mem[0x401 + at] << 8); }

int main(void)
{
    /* The intro has its own draw, erase and return tags in wide view. */
    port_out16(&cpu, PORT_POINTER_TAG, 0x1234);
    assert(intro_tag == -1);
    wide = 1;
    assert(port_in8(&cpu, PORT_WIDE_TEXT) == 0);
    far_answer = 1;
    assert(port_in8(&cpu, PORT_WIDE_TEXT) == 1);
    far_answer = 0;
    port_out16(&cpu, PORT_POINTER_TAG, 0x1234);
    assert(intro_tag == 0x1234);
    port_out16(&cpu, PORT_POINTER_TAG, 0xffff);
    assert(intro_tag == 0xffff);
    port_out16(&cpu, PORT_POINTER_TAG, 0);
    assert(intro_tag == 0);
    wide = 0;
    cpu.mem = calloc(1, MEM_SIZE + XMS_KB * 1024u); assert(cpu.mem);   /* (memory, and the XMS pool after it) */
    g_cpu = &cpu;
    for (unsigned i = 0; i < DS_CODE_N; i++) code_base[i] = (DS_CODE_LO + i) << 4;
    uint8_t *cells = bios_text_mem(&cpu);

    cursor(5, 3);                                           /* on the screen: drawn */
    cpu.ah = 0x0E; cpu.al = 'C'; bios_service(&cpu, 0x10);
    assert(cells[(3 * 80 + 5) * 2] == 'C');
    cursor(5, 3);
    cpu.ah = 0x08; cpu.bh = 0; bios_service(&cpu, 0x10);
    assert(cpu.al == 'C');

    cursor(100, 0);                                         /* a column past 79 on the screen's cells: the BIOS counts on (row 1, column 20) */
    cpu.ah = 0x0A; cpu.al = 'W'; cpu.bh = 0; cpu.cx = 1; bios_service(&cpu, 0x10);
    assert(cells[100 * 2] == 'W');

    cursor(0, 25);                                          /* parked below the last row: teletype */
    cpu.ah = 0x0E; cpu.al = 'A'; bios_service(&cpu, 0x10);
    cursor(200, 24);                                        /* right of the last column: characters, with and without attribute */
    cpu.ah = 0x09; cpu.al = 'B'; cpu.bh = 0; cpu.bl = 7; cpu.cx = 3; bios_service(&cpu, 0x10);
    cpu.ah = 0x0A; cpu.al = 'B'; cpu.bh = 0; cpu.cx = 3; bios_service(&cpu, 0x10);
    cursor(255, 255);                                       /* the cell there reads as a blank */
    cpu.ah = 0x08; cpu.bh = 0; bios_service(&cpu, 0x10);
    assert(cpu.al == ' ' && cpu.ah == 0x07);
    cpu.mem[0x30000] = 'D';                                 /* write string at an off-screen place */
    cpu.ah = 0x13; cpu.al = 1; cpu.bh = 0; cpu.bl = 7; cpu.cx = 1; cpu.dl = 250; cpu.dh = 24; cpu.es = 0x3000; cpu.bp = 0;
    bios_service(&cpu, 0x10);
    /* XMS function 0Bh with video memory at one end: through the VGA, byte by byte ... */
    memcpy(cpu.mem + 0x40000, "sixteen bytes up", 16);
    xms_move(16, 0, 0x40000000, 0, 0xA0000010);             /* 4000:0000 to A000:0010 */
    assert(cpu.ax == 1 && !memcmp(video + 0x10, "sixteen bytes up", 16) && !cpu.mem[0xA0010]);
    xms_move(16, 0, 0xA0000010, 0, 0x50000000);             /* and back down, to 5000:0000 */
    assert(cpu.ax == 1 && !memcmp(cpu.mem + 0x50000, "sixteen bytes up", 16));
    xms_move(16, 0, 0xA0000010, 0, 0xA000FFF0);             /* (up to video memory's last byte) */
    assert(cpu.ax == 1 && !memcmp(video + 0xFFF0, "sixteen bytes up", 16));
    /* ... but not with a length that brings the end of the move round past 4 GB to below B000h: that is no move
     * inside video memory, and no move at all ("invalid length", A7h), at once */
    alarm(10);                                              /* (it was taken for one: 4 thousand million bytes "moved") */
    xms_move(0xFFFFFFF0u, 0, 0xA0000000, 0, 0xA0008000);
    assert(cpu.ax == 0 && cpu.bl == 0xA7 && !video[0x8000] && !memcmp(video + 0x10, "sixteen bytes up", 16));
    xms_move(0xFFFF0000u, 0, 0xA000FFF0, 0, 0xA000FFF0);
    assert(cpu.ax == 0 && cpu.bl == 0xA7);
    xms_move(0xFFFFFFF0u, 0, 0xA0000000, 0, 0x50000000);    /* (video memory at one end only) */
    assert(cpu.ax == 0 && cpu.bl == 0xA7);
    alarm(0);
    /* ... and a move that starts below A0000h and ends in it: the bytes below go to memory, the rest through the
     * VGA (they were all put in the memory array under the planes, and the picture lost them) */
    memset(video, 0, 4); memcpy(cpu.mem + 0x40000, "\1\2\3\4", 4);
    xms_move(4, 0, 0x40000000, 0, 0x9FFF000E);              /* 9FFF:000E is A0000h - 2 */
    assert(cpu.ax == 1 && cpu.mem[0x9FFFE] == 1 && cpu.mem[0x9FFFF] == 2 && video[0] == 3 && video[1] == 4);
    assert(!cpu.mem[0xA0000] && !cpu.mem[0xA0001]);
    memset(cpu.mem + 0x50000, 0, 4);
    xms_move(4, 0, 0x9FFF000E, 0, 0x50000000);              /* (and read back from there the same way) */
    assert(cpu.ax == 1 && !memcmp(cpu.mem + 0x50000, "\1\2\3\4", 4));

    /* XMS function 08h: AX is the largest block 09h can give, DX all that is free. Three blocks of 4 MB, the middle
     * one freed: 8 MB free, in two gaps of 4 (AX was 8 MB, and a request for that failed) */
    uint16_t xh[3];
    for (int i = 0; i < 3; i++) { cpu.ah = 0x09; cpu.dx = 4096; xms_service(&cpu); assert(cpu.ax == 1); xh[i] = cpu.dx; }
    cpu.ah = 0x0A; cpu.dx = xh[1]; xms_service(&cpu); assert(cpu.ax == 1);
    cpu.ah = 0x08; xms_service(&cpu);
    assert(cpu.ax == 4096 && cpu.dx == 8192);
    cpu.ah = 0x09; cpu.dx = cpu.ax; xms_service(&cpu); assert(cpu.ax == 1); xh[1] = cpu.dx;
    for (int i = 0; i < 3; i++) { cpu.ah = 0x0A; cpu.dx = xh[i]; xms_service(&cpu); assert(cpu.ax == 1); }
    cpu.ah = 0x08; xms_service(&cpu);
    assert(cpu.ax == XMS_KB && cpu.dx == XMS_KB);
    /* ... and an empty block (09h with DX=0 gives a handle) takes no room: it kept 09h from the start of the pool */
    cpu.ah = 0x09; cpu.dx = 1; xms_service(&cpu); assert(cpu.ax == 1); xh[0] = cpu.dx;
    cpu.ah = 0x09; cpu.dx = 0; xms_service(&cpu); assert(cpu.ax == 1); xh[1] = cpu.dx;
    cpu.ah = 0x0A; cpu.dx = xh[0]; xms_service(&cpu); assert(cpu.ax == 1);
    cpu.ah = 0x08; xms_service(&cpu); assert(cpu.ax == XMS_KB && cpu.dx == XMS_KB);
    cpu.ah = 0x09; cpu.dx = cpu.ax; xms_service(&cpu); assert(cpu.ax == 1); xh[0] = cpu.dx;
    cpu.ah = 0x0F; cpu.dx = xh[0]; cpu.bx = 8; xms_service(&cpu); assert(cpu.ax == 1);   /* (and a resize in its own place) */
    cpu.ah = 0x0F; cpu.dx = xh[0]; cpu.bx = XMS_KB; xms_service(&cpu); assert(cpu.ax == 1);
    for (int i = 0; i < 2; i++) { cpu.ah = 0x0A; cpu.dx = xh[i]; xms_service(&cpu); assert(cpu.ax == 1); }
    /* XMS function 0Eh: BL is the handles still free (63 in all; it said 32 whatever was taken) */
    uint16_t taken[63];
    for (int n = 1; n <= 63; n++) {
        cpu.ah = 0x09; cpu.dx = 1; xms_service(&cpu); assert(cpu.ax == 1); taken[n - 1] = cpu.dx;
        cpu.ah = 0x0E; xms_service(&cpu); assert(cpu.ax == 1 && cpu.dx == 1 && cpu.bl == 63 - n);
    }
    cpu.ah = 0x09; cpu.dx = 1; xms_service(&cpu); assert(cpu.ax == 0 && cpu.bl == 0xA1);
    for (int n = 0; n < 63; n++) { cpu.ah = 0x0A; cpu.dx = taken[n]; xms_service(&cpu); assert(cpu.ax == 1); }

    /* The mouse driver's limits. The pointer's place on the game's screen (320x200 here) is spread over them:
     * its left edge is the minimum across, its right edge the maximum ... */
    mouse(7, 0, 319); mouse(8, 0, 199);
    mouse(3, 0, 0); assert(scroll_checks == 1);
    mouse(7, 0, 639); mouse(8, 0, 199);
    mouse(3, 0, 0); assert(scroll_checks == 1);
    mouse_x = 0; mouse_y = 0; mouse(3, 0, 0); assert(cpu.cx == 0 && cpu.dx == 0);
    mouse_x = 319; mouse_y = 199; mouse(3, 0, 0); assert(cpu.cx == 639 && cpu.dx == 199);
    mouse_to(320, 100); assert(set_x == 160 && set_y == 100);
    /* ... whichever of the two a program gives first: a driver takes the smaller for the minimum (kept as given,
     * the pointer was mirrored: the left edge the 639 given for the minimum) ... */
    mouse(7, 639, 0); mouse(8, 199, 0);
    mouse_x = 0; mouse_y = 0; mouse(3, 0, 0); assert(cpu.cx == 0 && cpu.dx == 0);
    mouse_x = 319; mouse_y = 199; mouse(3, 0, 0); assert(cpu.cx == 639 && cpu.dx == 199);
    mouse_to(320, 100); assert(set_x == 160 && set_y == 100);
    /* ... and limits one apart the wrong way round are two places, not none: function 04h divides by how many
     * there are */
    mouse(7, 320, 319); mouse(8, 100, 99);
    mouse_to(320, 100); assert(set_x == 160 && set_y == 100);
    mouse_to(319, 99); assert(set_x == 0 && set_y == 0);
    mouse(7, 300, 300); mouse(8, 50, 50);                   /* (one place: the pointer is held there) */
    mouse_x = 200; mouse_y = 150; mouse(3, 0, 0); assert(cpu.cx == 300 && cpu.dx == 50);
    mouse_to(300, 50); assert(set_x == 0 && set_y == 0);
    /* Reset: the whole screen again (0-639 across, 0-199 down), and AX FFFFh, BX 2 buttons */
    mouse(0, 0, 0); assert(cpu.ax == 0xFFFF && cpu.bx == 2);
    mouse_x = 0; mouse_y = 0; mouse(3, 0, 0); assert(cpu.cx == 0 && cpu.dx == 0);
    mouse_x = 319; mouse_y = 199; mouse(3, 0, 0); assert(cpu.cx == 639 && cpu.dx == 199);
    mouse(7, 300, 300); mouse(8, 50, 50);
    mouse(0x21, 0, 0); assert(cpu.ax == 0xFFFF && cpu.bx == 2);
    mouse_x = 319; mouse_y = 199; mouse(3, 0, 0); assert(cpu.cx == 639 && cpu.dx == 199);
    mouse_x = 160; mouse_y = 100; mouse(3, 0, 0); assert(cpu.cx == 320 && cpu.dx == 100);
    /* The pointer's shape: taken, not "unhandled" */
    unhandled = 0;
    cpu.bx = 0; cpu.es = 0x2000; mouse(9, 0, 0x100); assert(!unhandled);
    mouse(0x7F, 0, 0); assert(unhandled == 1);              /* (the trace still tells a call that is not handled) */
    /* The BIOS's keyboard buffer: R shows the squares in reach in a fight, and the Loader reads it there (it stayed
     * empty, and R did nothing). The next word to read goes along with the next free place, so a program that
     * looks for itself finds nothing waiting: the host's queue gives the keys to INT 16h. */
    bios_init(&cpu);
    assert(bda(0x1A) == 0x1E && bda(0x1C) == 0x1E);
    key_pressed(0x1372);
    assert(bda(0x1E) == 0x1372 && bda(0x1C) == 0x20 && bda(0x1A) == 0x20);
    key_pressed(0);                                         /* (let go: no word) */
    assert(bda(0x1C) == 0x20 && bda(0x1A) == 0x20);
    for (int i = 2; i <= 16; i++) key_pressed((uint16_t)(0x1000 + i));
    assert(bda(0x3C) == 0x1010 && bda(0x1C) == 0x1E && bda(0x1A) == 0x1E);     /* (sixteen, and round again) */
    key_pressed(0x1352);
    assert(bda(0x1E) == 0x1352 && bda(0x20) == 0x1002 && bda(0x1C) == 0x20);
    static const uint8_t timer[] = { 0x08, 0x1C };          /* (nobody took them: the BIOS's own) */
    for (int i = 0; i < 2; i++) {
        uint16_t at[2] = { IVT_STUB_OFF(timer[i]), IVT_STUB_SEG(timer[i]) };
        memcpy(cpu.mem + timer[i] * 4, at, 4);
    }
    cpu.ss = 0x7000; cpu.sp = 0x1000;
    clock_us = 1000000;
    unsigned n = ticks(1000, 1000, 1400);
    assert(n >= 1399 && n <= 1403);                         /* (1.4 seconds) */
    n = ticks(1000, 1000, 500);
    assert(n >= 499 && n <= 502);                           /* (half a second: none twice) */
    n = ticks(120, 250, 40000);
    assert(n >= 1199 && n <= 1201);                         /* (ten seconds of the wide view's longer passes: none lost, #413) */
    n = ticks(120, 60, 400000);
    assert(n >= 660 && n <= 720);                           /* (stalls of 48 periods: a tenth of a second's 12 at most) */
    n = ticks(120, 1000, 1000);
    assert(n >= 119 && n <= 121);
    for (int first = 1; first <= 10; first++) { n = driver_loop(1000, first); assert(n >= 980 && n <= 1001); }   /* (a second, less a poll's 20 ms) */
    for (unsigned on = 0; on < 64; on++) { n = entry_loop(on); assert(n >= 980 && n <= 1001); }
    /* a page of the Loader's up for ten seconds in the middle of one: the game's timer misses none of its own second's
     * strikes and is owed none for the page's, the music's driver is called 120 times a second with interrupts
     * off, and the game finds its registers as they were */
    n = ticks(120, 500, 1000);
    page = 10000; calls = 0; cpu.ax = 0x1234;
    for (int i = 0; i < 500; i++) { clock_us += 1000; irq_poll(&cpu); }
    unsigned all = cpu.mem[0x46C] | cpu.mem[0x46D] << 8;
    if (all < 119 || all > 121) { fprintf(stderr, "%u timer strikes over a second with a page in its middle\n", all); return 1; }
    assert(page == 0 && calls >= 1195 && calls <= 1205 && served_in_irq == calls && cpu.ax == 0x1234);
    puts("BIOS text tests passed");
    return 0;
}
