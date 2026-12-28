/* Standalone checks for the production wide_init, wide_mouse and ravager_blit. */
#include "wide.h"
#include <assert.h>
#include <stdlib.h>
#include <string.h>

static GameDesc game = {.tag="ds2", .entry_cs=0xA0};
const GameDesc *g_game = &game;
static CPU cpu;
CPU *g_cpu = &cpu;
static unsigned draws, lookups;

int recomp_mem_read8(CPU *c, uint32_t addr, uint8_t *out) { return 0; }
int panel_host(void) { return 1; }
int panel_picture(int h, const uint8_t **p, int *x, int *y, int *w, int *n) { return 0; }
static void guest_entry(CPU *c) {}
static recomp_fn guest_routine = guest_entry;
recomp_fn dispatch_lookup(unsigned address) { lookups++; return guest_routine; }
void trace(const char *fmt, ...) {}
uint32_t g_code_base[DS_CODE_N];          /* (the overlays' names: none here, code_names.c) */
uint32_t *ds_code_base = g_code_base;
void code_shadow_range(uint32_t *lo, uint32_t *hi) { *lo = *hi = 0; }
uint64_t host_us(void) { return 0; }  /* (the window's lock: tried once, free here) */
void host_hand_again(void) {}

void wide_vga_sprite(unsigned page, int x, int y, unsigned w, unsigned h, const uint8_t *pixels)
{
    assert(page == 0xA000 && w == 3 && h == 1);
    assert(pixels[0] == 42 && pixels[1] == 42 && pixels[2] == 42);
    draws++;
}

static void put16(uint8_t *p, unsigned v) { p[0]=v; p[1]=v>>8; }
static void put32(uint8_t *p, unsigned v) { put16(p,v); put16(p+2,v>>16); }

static void decoder(void)
{
    unsigned base=0x20000;
    uint8_t *gfx=cpu.mem+(game.entry_cs+0xBF3)*16;
    put16(gfx+6,0xA000); put16(gfx+0x206,1000);
    put16(gfx+0x806,319); put16(gfx+0xA06,199);
    cpu.ss=0x1000;
    uint8_t *args=cpu.mem+16*cpu.ss;
    put16(args+4,1); put16(args+14,base/16);
    wide_world_objects=wide_drawing=1;
    uint8_t *rec=cpu.mem+base, *frame=rec+14;
    for (int packed=0; packed<=1; packed++) {
        /* The second frame supplies trailing bytes that a truncated first
         * frame must never consume, even after a successful cached decode. */
        put32(rec,64); put16(rec+4,2); put32(rec+6,14); put32(rec+10,27);
        put16(frame,3); put16(frame+2,1); frame[4]=255;
        memcpy(frame+5,packed?"PLAN":"PLNR",4);
        frame[9]=1; frame[10]=0; frame[11]=42; frame[12]=0xE0;
        assert(ravager_blit(&cpu)==1);
        /* Wholly above the page: taken, nothing drawn (the game drew a row of
         * whatever memory follows the frame), with or without native objects. */
        put16(args+8,0xFFFF);
        assert(ravager_blit(&cpu)==1);
        wide_world_objects=0; assert(ravager_blit(&cpu)==1); wide_world_objects=1;
        put16(args+8,0);
        for (unsigned end=14; end<27; end++) {
            put32(rec+10,end);
            assert(ravager_blit(&cpu)==0);
        }
        put32(rec+10,27);
        frame[9]=9; assert(ravager_blit(&cpu)==0); frame[9]=1;
        put16(frame,321); assert(ravager_blit(&cpu)==0); put16(frame,3);
        put32(rec+6,0xFFFFFFFF); assert(ravager_blit(&cpu)==0); put32(rec+6,14);
        put32(rec,26); assert(ravager_blit(&cpu)==0); put32(rec,64);
        if (!packed) {
            frame[12]=0xA0; /* one literal followed by a three-pixel repeat */
            assert(ravager_blit(&cpu)==0);
        }
        put16(rec+4,1); put32(rec,26);
        assert(ravager_blit(&cpu)==0); /* last frame uses the record end */
    }
    assert(draws==2);
    wide_world_objects=wide_drawing=0;
    ravager_clear_sprites();
}

int main(int argc,char **argv)
{
    cpu.mem=calloc(1,MEM_SIZE);
    assert(cpu.mem);
    if (argc==1) decoder();
    else {
        FILE *f=fopen(argv[1],"rb"); assert(f);
        assert(fread(cpu.mem,1,MEM_SIZE,f)==MEM_SIZE); fclose(f);
        if (argc==3) cpu.mem[strtoul(argv[2],NULL,16)]^=1;
        wide_init();
        if (argc==3) assert(!wide_enabled() && !lookups);
        else {
            assert(wide_enabled() && lookups==5);
            const int rejected[][2]={{479,540},{1440,540},{960,239},{960,840},{0,0},{1919,1079}};
            for (unsigned i=0;i<sizeof rejected/sizeof *rejected;i++) {
                int x=-1,y=-1;
                assert(!wide_mouse(rejected[i][0],rejected[i][1],&x,&y));
                assert(x==-1 && y==-1);
            }
            int x,y;
            assert(wide_mouse(960,540,&x,&y) && x==160 && y==100);
        }
    }
    free(cpu.mem);
}
