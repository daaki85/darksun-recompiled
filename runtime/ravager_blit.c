/* Ravager PLNR and PLAN frames on logical page one during an independent world pass. */
#include "wide.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned address, length, width, height;
    uint8_t *data; /* Compressed bytes followed by decoded palette indices. */
} Sprite;

static Sprite sprites[128];
unsigned ravager_native_draws;

static unsigned word(const uint8_t *p) { return p[0] | (unsigned)p[1]<<8; }

typedef struct {
    const uint8_t *p, *end;
    unsigned buffer, remaining, bits;
} Codes;

static int symbol(Codes *s)
{
    if (s->remaining < s->bits) {
        if (s->p == s->end) return -1;
        s->buffer = (s->buffer << 8) | *s->p++;
        s->remaining += 8;
    }
    s->remaining -= s->bits;
    return (s->buffer >> s->remaining) & ((1u<<s->bits)-1);
}

static uint32_t dword(const uint8_t *p) { return word(p) | (uint32_t)word(p+2)<<16; }

static Sprite *decode(const uint8_t *mem, unsigned at, unsigned limit)
{
    const uint8_t *frame = mem+at;
    Sprite *sprite = &sprites[(at ^ (at>>7) ^ (at>>14)) % 128];
    if (sprite->data && sprite->address == at && sprite->length <= limit-at &&
        !memcmp(frame, sprite->data, sprite->length)) return sprite;
    unsigned w = word(frame), h = word(frame+2), bits = frame[9];
    if (!w || !h || w > 320 || h > 200 || !bits || bits > 8) return NULL;
    unsigned header = 10 + (1u<<bits);
    if (header > limit-at) return NULL;
    uint8_t output[64000];
    Codes s = {frame+header, mem+limit, 0, 0, bits};
    int packed = !memcmp(frame+5, "PLAN", 4);
    unsigned filled = 0, last = 0;
    while (filled < w*h) {
        int code = symbol(&s);
        if (code < 0) return NULL;
        unsigned run = 1;
        if (packed || code) last = code;
        else {
            int repeat = symbol(&s);
            if (repeat < 0) return NULL;
            if (repeat) run = (unsigned)repeat + 2;
            else last = 0;
        }
        if (run > w*h-filled) return NULL;
        memset(output+filled, frame[10+last], run);
        filled += run;
    }
    unsigned length = (unsigned)(s.p-frame);
    uint8_t *data = realloc(sprite->data, length+w*h);
    if (!data) return NULL;
    memcpy(data, frame, length);
    memcpy(data+length, output, w*h);
    *sprite = (Sprite){at,length,w,h,data};
    return sprite;
}

void ravager_clear_sprites(void)
{
    for (unsigned i = 0; i < 128; i++) free(sprites[i].data);
    memset(sprites, 0, sizeof sprites);
}

int ravager_blit(CPU *c)
{
    if (!wide_world_objects) return 0;
    unsigned gfx = g_game->entry_cs + 0xBF3;
    unsigned handle = mem_read16(c, c->ss, c->sp+4);
    if (handle != 1 || mem_read16(c,gfx,0x206) != 1000 || mem_read16(c,gfx,0xC06) || mem_read16(c,gfx,0x406) ||
        mem_read16(c,gfx,0x606) || mem_read16(c,gfx,0x806)!=319 ||
        mem_read16(c,gfx,0xA06)!=199) return 0;
    unsigned page = mem_read16(c,gfx,6);
    if (page != 0xA000 && page != 0xA400) return 0;
    int x = (int16_t)mem_read16(c,c->ss,c->sp+6), y = (int16_t)mem_read16(c,c->ss,c->sp+8);
    if (mem_read16(c,c->ss,c->sp+10)) return 0;
    unsigned base = mem_read16(c,c->ss,c->sp+14)*16u + mem_read16(c,c->ss,c->sp+12);
    unsigned index = mem_read16(c,c->ss,c->sp+16);
    if (base > MEM_SIZE-6) return 0;
    const uint8_t *record = c->mem+base;
    unsigned size = dword(record), count = word(record+4);
    unsigned table_end = 6 + count*4;
    if (size > MEM_SIZE-base || size < table_end || index >= count) return 0;
    const uint8_t *offset = record+6+index*4;
    unsigned delta = dword(offset);
    unsigned end = index+1 < count ? dword(offset+4) : size;
    if (delta < table_end || end > size || delta > end || end-delta < 10) return 0;
    unsigned at = base+delta;
    if (c->mem[at+4] != 0xff || (memcmp(c->mem+at+5,"PLNR",4) &&
        memcmp(c->mem+at+5,"PLAN",4))) return 0;
    unsigned w=word(c->mem+at), h=word(c->mem+at+2);
    /* At y == -height some frames still draw their final row. */
    if (!w || !h || w > 320 || h > 200 || y+(int)h <= 0) return 0;
    Sprite *sprite=decode(c->mem,at,base+end);
    if (!sprite) return 0;
    wide_vga_sprite(page,x,y,sprite->width,sprite->height,sprite->data+sprite->length);
    ravager_native_draws++;
    return 1;
}
