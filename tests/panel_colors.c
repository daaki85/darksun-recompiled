/* The combat log's colors (runtime/panel.c, panel_colors.h): the Loader's file read and the Loader told, its numbers in full color,
 * and those changed as a fade changes the palette. */
#include "../runtime/panel.c"
#include <assert.h>

const GameDesc *g_game;
CPU *g_cpu;
void trace(const char *f, ...) { (void)f; }
void vga_tag(int on) { (void)on; }
int vga_pointer_at(int x, int y) { (void)x; (void)y; return 0; }
int recomp_mem_read8(CPU *c, uint32_t at, uint8_t *v) { (void)c; (void)at; (void)v; return 0; }
int recomp_mem_write8(CPU *c, uint32_t at, uint8_t v) { (void)c; (void)at; (void)v; return 0; }
int dos_host_path(const char *name, char *out, size_t n, int must_exist)
{
    assert(!strcmp(name, "D:LOGCOLOR.DAT") && must_exist && n > 13);
    strcpy(out, name + 2);
    FILE *f = fopen(out, "rb");
    return f ? fclose(f), 1 : 0;
}

enum { TSR = 0x2000, FAR_SEG = 0x4000, DAC = 0x100 };
static CPU cpu;
static uint32_t area[256], now[256], out[256];

static uint32_t half(uint32_t c) { return 0xFF000000u | (c >> 1 & 0x7F7F7F); }
static int near(uint32_t a, uint32_t b)
{
    for (int at = 0; at < 24; at += 8) if (abs((int)(a >> at & 255) - (int)(b >> at & 255)) > 3) return 0;
    return 1;
}

int main(void)
{
    static const unsigned places[HP_COUNT] = {1};
    static GameDesc game;
    static PanelColors c;
    game.tag = "ds2o"; game.tsr_code = TSR; game.host_panel = places;
    g_game = &game;
    cpu.mem = calloc(1, MEM_SIZE);
    g_cpu = &cpu;
    cpu.mem[TSR*16 + 142] = FAR_SEG & 255; cpu.mem[TSR*16 + 143] = FAR_SEG >> 8;
    cpu.mem[TSR*16 + 238] = DAC & 255; cpu.mem[TSR*16 + 239] = DAC >> 8;
    for (int i = 0; i < 256; i++) {
        uint8_t rgb[3] = {(uint8_t)(i*7 % 64), (uint8_t)(i*3 % 64), (uint8_t)(i/4)};
        memcpy(cpu.mem + FAR_SEG*16 + DAC + 3*i, rgb, 3);
        area[i] = 0xFF;
        for (int k = 0; k < 3; k++) area[i] = area[i] << 8 | (uint32_t)(rgb[k] << 2 | rgb[k] >> 4);
    }
    remove("LOGCOLOR.DAT");
    panel_colors_start(&cpu);
    assert(!cpu.mem[LOG_COLORS_AT]);                        /* (no file: the Loader isn't told) */
    static const uint8_t file[] = {'L','O','G','C','O','L','1',0, 0x71,0x71,0x8A, 0xF4,0x8C,0xF4};
    FILE *f = fopen("LOGCOLOR.DAT", "wb");
    assert(f && fwrite(file, 1, sizeof file, f) == sizeof file);
    fclose(f);
    panel_colors_start(&cpu);
    remove("LOGCOLOR.DAT");
    assert(!memcmp(cpu.mem + LOG_COLORS_AT, "LOG1", 5));
    panel_colors(&c);                                       /* a picture of the palette's numbers still */
    panel_colors_now(&c, area, out);
    assert(!c.count && !memcmp(out, area, sizeof out));
    cpu.mem[LOG_COLORS_ON] = 1;
    panel_colors(&c);
    panel_colors_now(&c, area, out);
    assert(c.count == 2 && out[0] == 0xFF71718Au && out[1] == 0xFFF48CF4u && out[2] == area[2]);
    assert(!c.steady[31] && c.steady[32] == area[32] && !c.steady[224]);
    memcpy(now, area, sizeof now);                          /* the numbers the game turns round change nothing */
    now[5] = now[240] = 0xFFFFFFFFu;
    panel_colors_now(&c, now, out);
    assert(out[1] == 0xFFF48CF4u);
    for (int i = 0; i < 256; i++) now[i] = half(area[i]);   /* half faded; black; white */
    panel_colors_now(&c, now, out);
    assert(near(out[0], half(0xFF71718Au)) && near(out[1], half(0xFFF48CF4u)));
    for (int i = 0; i < 256; i++) now[i] = 0xFF000000u;
    panel_colors_now(&c, now, out);
    assert(out[0] == 0xFF000000u && out[1] == 0xFF000000u);
    for (int i = 0; i < 256; i++) now[i] = 0xFFFFFFFFu;
    panel_colors_now(&c, now, out);
    assert(out[0] == 0xFFFFFFFFu);
    for (int i = 0; i < 256; i++) now[i] = area[(i*37 + 11) & 255];     /* the next area's: the log as it is */
    now[40] = 0xFFFFFFFFu;
    panel_colors_now(&c, now, out);
    assert(out[0] == 0xFF71718Au && out[1] == 0xFFF48CF4u);
    puts("the combat log's colors tests passed");
    return 0;
}
