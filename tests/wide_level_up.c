/* The windows a level-up brings (CHOOSE A SPELL, the psionic powers, the dual-class choice, the mod's weapon specs) are
 * drawn over the map where creation draws them, at 5x, with the pointer over them. At 8x they were too large, and the
 * window's pointer layer, made for 5x at most, left the pointer out (27 December 2026). Both games' window lists, the
 * real wide_screens_read, wide_background and wide_window_overlays. Needs SDL2. */
#define main ravager_wide_main
#define host_us fixture_clock
#define trace fixture_trace
#define host_hand_again own_host_hand_again
#include "ravager_wide.c"
#undef host_hand_again
#undef main
#undef trace
#undef host_us
#include "../runtime/host.c"
#include "../runtime/wide.c"
void irq_raise(int irq) { (void)irq; }
int recomp_mem_write8(CPU *cpu, uint32_t addr, uint8_t val) { (void)cpu; (void)addr; (void)val; return 0; }

enum { DS = 0x1000, WINDOW = 0x3000, ARROW = 77 };
static uint32_t canvas[WIDE_OUTPUT_W * WIDE_OUTPUT_H];

static void check(CPU *cpu, int rav, unsigned id, PanelRect box)
{
    unsigned head = rav ? 0xa105 : 0xa12f;
    mem_write16(cpu, DS, head-2, 1);
    mem_write32(cpu, DS, head, (uint32_t)WINDOW << 16 | 0x10);
    mem_write16(cpu, WINDOW, 0x10+8, id);
    mem_write16(cpu, WINDOW, 0x10+0x96, box.x);
    mem_write16(cpu, WINDOW, 0x10+0x98, box.y);
    mem_write16(cpu, WINDOW, 0x10+0xbe, box.w);
    mem_write16(cpu, WINDOW, 0x10+0xc0, box.h);
    wide_screens_read(cpu, DS, rav, 2);
    assert(wide_screen_open());
    /* the hand on the window's middle: the game's point under it, and the arrow drawn there */
    int gx = box.x + box.w/2, gy = box.y + box.h/2, hx, hy;
    int x = WINDOW_LEFT + gx*WINDOW_SCALE + 2, y = WINDOW_TOP + gy*WINDOW_SCALE + 2;
    assert(wide_screen_hit(x, y, &hx, &hy) && hx == gx && hy == gy);
    picture.screen = 2;
    memset(picture.pixels, 9, sizeof picture.pixels);
    picture.pointer = (WidePointer){.have_shape = 1, .seen = 1};
    picture.pointer.mask[0][0] = 1;
    picture.pointer.shape[0][0] = ARROW;
    assert(wide_background(canvas, 1) == 1);
    uint32_t bare = canvas[y*WIDE_OUTPUT_W + x];
    assert(bare == picture.palette[9]);
    wide_window_overlays(canvas, 1, x, y);
    assert(canvas[y*WIDE_OUTPUT_W + x] == picture.palette[ARROW]);
    wide_window_restore(canvas);
    assert(canvas[y*WIDE_OUTPUT_W + x] == bare);
    /* on its way out the map's window comes before it on the list: no window, and never the whole screen */
    unsigned map_at = 0x210;
    mem_write16(cpu, DS, head-2, 2);
    mem_write32(cpu, DS, head, (uint32_t)WINDOW << 16 | map_at);
    mem_write16(cpu, WINDOW, map_at+8, rav ? 19501 : 3001);
    mem_write16(cpu, WINDOW, map_at+0xbe, 320);
    mem_write16(cpu, WINDOW, map_at+0xc0, 200);
    mem_write32(cpu, WINDOW, map_at+0xee, (uint32_t)WINDOW << 16 | 0x10);
    wide_screens_read(cpu, DS, rav, 2);
    assert(!wide_screen_open());
}

int main(void)
{
    static uint8_t memory[MEM_SIZE];
    static CPU cpu = {.mem = memory};
    lock = SDL_CreateMutex(); assert(lock);
    g_cpu = &cpu;
    for (int i = 0; i < 256; i++) picture.palette[i] = 0xff000000u + i;
    for (int rav = 0; rav < 2; rav++) {
        check(&cpu, rav, 17500, (PanelRect){65,41,189,117});
        check(&cpu, rav, 17501, (PanelRect){65,41,189,117});
        check(&cpu, rav, 17502, (PanelRect){65,41,189,117});
        check(&cpu, rav, 3021, (PanelRect){60,9,200,182});
        check(&cpu, rav, 3090, (PanelRect){72,26,176,148});
    }
    puts("wide level-up window tests passed");
    return 0;
}
