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
void panel_colors(PanelColors *c) { c->count = 0; }
static void guest_entry(CPU *c) {}
static recomp_fn guest_routine = guest_entry;
recomp_fn dispatch_lookup(unsigned address) { lookups++; return guest_routine; }
void trace(const char *fmt, ...) {}
uint32_t g_code_base[DS_CODE_N];          /* (the overlays' names: none here, code_names.c) */
uint32_t *ds_code_base = g_code_base;
void code_shadow_range(uint32_t *lo, uint32_t *hi) { *lo = *hi = 0; }
static uint64_t clock_us;
uint64_t host_us(void) { return clock_us; }  /* (the window's lock: tried once, free here) */
void host_hand_again(void) {}
static char own_file[32];
int dos_host_path(const char *name, char *out, size_t size, int must_exist)
{
    (void)must_exist;
    if (!own_file[0] || strcmp(name,"D:OWNSCRN.DAT")) return 0;
    snprintf(out,size,"%s",own_file);
    return 1;
}
static struct { int calls, pitch, x, y, w, h, mirrored, clip[4]; unsigned origin; uint8_t pixels[3]; uint16_t ink[3]; } inked;
int wide_vga_inked(void) { return own_file[0] != 0; }
void wide_vga_frame(void) {}
int text_mode;
int vga_text_mode(void) { return text_mode; }
void wide_vga_inks(unsigned origin, int pitch, int x, int y, unsigned w, unsigned h, const uint8_t *pixels, const uint16_t *colors, int mirrored,
                   const int clip[4])
{
    inked.calls++; inked.origin=origin; inked.pitch=pitch; inked.x=x; inked.y=y; inked.w=(int)w; inked.h=(int)h; inked.mirrored=mirrored;
    memcpy(inked.clip,clip,sizeof inked.clip); memcpy(inked.pixels,pixels,3); memcpy(inked.ink,colors,sizeof inked.ink);
}

void wide_vga_sprite(unsigned page, int x, int y, unsigned w, unsigned h, const uint8_t *pixels, const uint16_t *colors, int mirrored)
{
    assert(!colors && !mirrored);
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
            frame[12]=0xA0; /* one literal followed by a three-pixel repeat, one too many: cut at the picture's end, as some of the game's icons are packed */
            assert(ravager_blit(&cpu)==1 && draws==2); draws--;
        }
        put16(rec+4,1); put32(rec,26);
        assert(ravager_blit(&cpu)==0); /* last frame uses the record end */
    }
    assert(draws==2);
    /* A frame in runs, Shattered Lands' packing: a row of one run, 42 three times over, then the same as dots of their own. */
    static const uint8_t runs[2][13] = {{3,0,1,0, 0, 0,0x80,3,2, 2<<1|1,42, 255}, {3,0,1,0, 0, 0,0x80,3,4, 2<<1,42,42,42}};
    for (int as_is=0; as_is<2; as_is++) {
        put32(rec,64); put16(rec+4,1); put32(rec+6,14);
        memset(frame,255,32);
        memcpy(frame,runs[as_is],as_is?13:12);
        assert(ravager_blit(&cpu)==1 && draws==3u+as_is);
        unsigned run=9;
        frame[run+1]=0; assert(ravager_blit(&cpu)==0); frame[run+1]=42;      /* color 0: left to the game */
        frame[run]+=2; assert(ravager_blit(&cpu)==0); frame[run]-=2;                   /* past the frame's side */
        frame[4]=1; assert(ravager_blit(&cpu)==0); frame[4]=0;                         /* below its last row */
        frame[8]=200; assert(ravager_blit(&cpu)==0); frame[8]=as_is?4:2;               /* longer than the picture */
        frame[6]=0; assert(ravager_blit(&cpu)==0); frame[6]=0x80;                      /* no last run */
        assert(ravager_blit(&cpu)==1); draws--;
    }
    wide_world_objects=wide_drawing=0;
    ravager_clear_sprites();
}

/* A window's picture drawn by the game itself: the marks of its own colors go where the game's dots will (mark_blit). */
static void window_marks(void)
{
    static const uint8_t own[]={0x9B,0x2A,0xEE,0x10, 3,0,1,0, 60,0,61};     /* (zlib.crc32(b"\3\0\1\0" + b"***")) */
    static uint8_t head[8+768+1024]="OWNCOL1";
    unsigned base=0x20000;
    uint8_t *gfx=cpu.mem+(game.entry_cs+0xBF3)*16, *args=cpu.mem+16*cpu.ss, *rec=cpu.mem+base, *frame=rec+14;
    strcpy(own_file,"/tmp/ownscrn-XXXXXX");
    int fd=mkstemp(own_file); assert(fd>=0);
    FILE *f=fdopen(fd,"wb"); assert(f);
    assert(fwrite(head,1,sizeof head,f)==sizeof head && fwrite(own,1,sizeof own,f)==sizeof own); fclose(f);
    clock_us=1000000;
    put32(rec,27); put16(rec+4,1); put32(rec+6,14);
    put16(frame,3); put16(frame+2,1); frame[4]=255; memcpy(frame+5,"PLNR",4);
    frame[9]=1; frame[10]=0; frame[11]=42; frame[12]=0xE0;
    put16(args+4,1); put16(args+6,8); put16(args+8,30); put16(args+10,1); put16(args+12,0); put16(args+14,base/16); put16(args+16,0);
    /* place 1: a page of its own at A200h, whose top left is 16, 10 of the screen */
    static const unsigned sides[]={16,10,335,199};
    put16(gfx+6,0xA200); put16(gfx+0x206,1000); put16(gfx+0xC06,0);
    for (int i=0;i<4;i++) put16(gfx+0x406+0x200*i,sides[i]);
    assert(ravager_blit(&cpu)==0 && inked.calls==1 && !draws);
    assert(inked.pitch==80 && inked.origin==0x2000u-4-10*80 && inked.x==8 && inked.y==30 && inked.w==3 && inked.h==1 && inked.mirrored==1);
    for (int i=0;i<4;i++) assert(inked.clip[i]==(int)sides[i]);
    assert(inked.pixels[0]==42 && inked.ink[0]==OWN_FIRST+60 && inked.ink[1]==0 && inked.ink[2]==OWN_FIRST+61);
    /* place 2, a part of place 1 (twice its number, as the game keeps it): its page is place 1's, the sides it draws inside its own */
    put16(args+4,2); put16(gfx+8,2); put16(gfx+0x208,0); put16(gfx+0xC08,0x40);
    for (int i=0;i<4;i++) put16(gfx+0x408+0x200*i,40+i);
    assert(ravager_blit(&cpu)==0 && inked.calls==2 && inked.pitch==80 && inked.origin==0x2000u-4-10*80 && inked.clip[0]==40 && inked.clip[3]==43);
    /* a place in ordinary memory, a part of itself and a picture without own colors: no marks */
    put16(gfx+0x206,0); assert(ravager_blit(&cpu)==0); put16(gfx+0x206,1000);
    put16(gfx+8,4); assert(ravager_blit(&cpu)==0); put16(gfx+8,2);
    frame[11]=43; assert(ravager_blit(&cpu)==0);
    assert(inked.calls==2);
    remove(own_file); own_file[0]=0;
    ravager_clear_sprites();
}

int main(int argc,char **argv)
{
    cpu.mem=calloc(1,MEM_SIZE);
    assert(cpu.mem);
    if (argc==1) { decoder(); draws=0; window_marks(); }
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
