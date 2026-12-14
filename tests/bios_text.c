/* INT 10h's text services (runtime/bios.c) with the cursor off the 80x25 screen, where INT 10h
 * AH=02h may put it (a program parks it at row 25 to hide it): nothing may be read or written
 * outside the text screen's cells. Under a resident helper (the mod's builds of both games) those
 * are a buffer of the runtime's own, 4000 bytes, so this test runs under the address sanitizer.
 *
 * And the XMS driver's move (function 0Bh) to and from video memory, which goes through the VGA: a
 * length so large that the end of the move comes round past 4 GB is refused, not taken for a move
 * inside video memory.
 *
 * And the mouse driver's limits (INT 33h functions 07h and 08h), which a driver takes in either
 * order: a maximum given first does not mirror the pointer, and limits one apart the wrong way
 * round leave function 04h something to divide by. Function 00h (reset) and 21h (software reset) put
 * the default limits back, as a driver does; function 09h (the pointer's shape), which each game calls
 * once, is taken (the runtime draws no driver pointer: the games draw their own). */
#include "../runtime/runtime.h"
#include <assert.h>
#include <stdlib.h>
#include <unistd.h>

/* what bios.c needs of the rest of the program */
static const GameDesc game = { .tsr_cs = 0x0B00 };     /* a resident helper: the runtime's own text buffer */
const GameDesc *g_game = &game;
CPU *g_cpu;
int wide_drawing, g_disc_drive;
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
uint64_t host_us(void) { return 0; }
void host_sleep_us(unsigned us) {}
int host_key_pop(uint16_t *word, int peek) { return 0; }
uint8_t host_scancode(void) { return 0; }
static int mouse_x, mouse_y, set_x = -1, set_y = -1;      /* the host's pointer on the game's 320x200 screen, and where the driver last put it */
void host_mouse(int *x, int *y, int *buttons) { *x = mouse_x; *y = mouse_y; *buttons = 0; }
void host_mouse_set(int x, int y) { set_x = x; set_y = y; }
void wide_shop_mouse(int *x, int *y, int *buttons) {}
uint8_t vga_port_in(uint16_t port) { return 0; }
void vga_port_out(uint16_t port, uint8_t val) {}
void vga_set_mode(CPU *cpu, int mode) {}
int vga_mode(void) { return 3; }
int vga_text_mode(void) { return 1; }
int panel_port_in(uint16_t port, uint8_t *v) { return 0; }
int panel_port_out(uint16_t port, uint8_t v) { return 0; }
#define UNUSED(name) void name(void) { abort(); }
UNUSED(cd_device_request) UNUSED(dispatch_backtrace) UNUSED(host_key_commit) UNUSED(mpu_port_in) UNUSED(mpu_port_out)
UNUSED(opl_port_in) UNUSED(opl_port_out) UNUSED(ravager_blit) UNUSED(ravager_object) UNUSED(ravager_object_done)
UNUSED(ravager_tile) UNUSED(recomp_entered) UNUSED(recomp_last_entered) UNUSED(rtc_read) UNUSED(rtc_select)
UNUSED(sb_port_in) UNUSED(sb_port_out) UNUSED(wide_abort) UNUSED(wide_dos_read) UNUSED(wide_flip)
UNUSED(wide_creation_tick) UNUSED(wide_frame_scope) UNUSED(wide_pass_tick) UNUSED(wide_sample_windows)
UNUSED(wide_status) UNUSED(wide_text_event)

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
static void mouse_to(uint16_t x, uint16_t y) { set_x = set_y = -1; mouse(4, x, y); }

int main(void)
{
    cpu.mem = calloc(1, MEM_SIZE); assert(cpu.mem);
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

    /* The mouse driver's limits. The pointer's place on the game's screen (320x200 here) is spread over them:
     * its left edge is the minimum across, its right edge the maximum ... */
    mouse(7, 0, 639); mouse(8, 0, 199);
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
    puts("BIOS text tests passed");
    return 0;
}
