/* Ravager frames (PLNR, PLAN and in runs) on logical page one during an independent world pass. */
#include "wide.h"
#include "own_colors.h"
#include "shines.h"
#include <stdlib.h>
#include <string.h>

typedef struct {
    unsigned address, length, width, height;
    int zeros;          /* (it has dots of color 0, which look like none in the unpacked) */
    uint8_t *data; /* Compressed bytes followed by decoded palette indices. */
    const uint8_t *own; /* (own_colors.h, as of its NEWS) */
    uint16_t *ink;      /* (what each dot is shown as, own_ink; NULL: all as they are. It has shines as of SHINE_NEWS) */
    unsigned news, shine_news;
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

/* The frame at FRAME, whose bytes end by END, in Shattered Lands' own packing, which the sequel draws too (the Loader's pictures of the
 * party): for each row with dots its number, then its runs (where, flags: 80h the last, 1 past column 255; the dots, the bytes; pieces of a
 * dot repeated or dots as they are), then FFh. The bytes taken, or 0: broken. *ZEROS: with a dot of color 0, which OUTPUT can't hold. */
static unsigned unpack_runs(const uint8_t *frame, const uint8_t *end, unsigned w, unsigned h, uint8_t *output, int *zeros)
{
    const uint8_t *p = frame + 4;
    memset(output, 0, w*h);
    while (p < end && *p != 0xFF) {
        unsigned y = *p++, flags = 0;
        if (y >= h) return 0;
        while (!(flags & 0x80)) {
            if (end - p < 4) return 0;
            flags = p[1];
            unsigned x = p[0] | (flags & 1) << 8;
            const uint8_t *last = p + 4 + p[3];
            if (last > end) return 0;
            for (p += 4; p < last; ) {
                unsigned n = (*p >> 1) + 1u, repeat = *p & 1;
                p++;
                if (x + n > w || last - p < (repeat ? 1 : (long)n)) return 0;
                for (unsigned i = 0; i < n; i++, x++) {
                    unsigned color = p[repeat ? 0 : i];
                    *zeros |= !color;
                    output[y*w + x] = (uint8_t)color;
                }
                p += repeat ? 1 : n;
            }
        }
    }
    return p < end ? (unsigned)(p + 1 - frame) : 0;
}

/* The same for the sequel's own packing, PLNR and PLAN. */
static unsigned unpack_codes(const uint8_t *frame, const uint8_t *end, unsigned w, unsigned h, uint8_t *output, int *zeros)
{
    (void)zeros;                                /* (the game's own routine leaves them out too) */
    unsigned bits = frame[9];
    if (!bits || bits > 8) return 0;
    unsigned header = 10 + (1u<<bits);
    if (header > (size_t)(end-frame)) return 0;
    Codes s = {frame+header, end, 0, 0, bits};
    int packed = !memcmp(frame+5, "PLAN", 4);
    unsigned filled = 0, last = 0;
    while (filled < w*h) {
        int code = symbol(&s);
        if (code < 0) return 0;
        unsigned run = 1;
        if (packed || code) last = code;
        else {
            int repeat = symbol(&s);
            if (repeat < 0) return 0;
            if (repeat) run = (unsigned)repeat + 2;
            else last = 0;
        }
        if (run > w*h-filled) return 0;
        memset(output+filled, frame[10+last], run);
        filled += run;
    }
    return (unsigned)(s.p-frame);
}

/* Whether FRAME is packed in runs. */
static int in_runs(const uint8_t *frame) { return frame[4] != 0xFF; }

/* Unpack the frame at MEM+AT (its bytes end by LIMIT) into SPRITE. */
static Sprite *unpack(Sprite *sprite, const uint8_t *mem, unsigned at, unsigned limit)
{
    const uint8_t *frame = mem+at;
    unsigned w = word(frame), h = word(frame+2);
    if (!w || !h || w > 320 || h > 200) return NULL;
    uint8_t output[64000];
    int zeros = 0;
    unsigned length = (in_runs(frame) ? unpack_runs : unpack_codes)(frame, mem+limit, w, h, output, &zeros);
    if (!length) return NULL;
    uint8_t *data = realloc(sprite->data, length+w*h);
    if (!data) return NULL;
    memcpy(data, frame, length);
    memcpy(data+length, output, w*h);
    free(sprite->ink);
    *sprite = (Sprite){.address = at, .length = length, .width = w, .height = h, .zeros = zeros, .data = data};
    return sprite;
}

static int sequel(void) { return !strncmp(g_game->tag, "ds2", 3); }

/* SPRITE with its own colors and its shine, looked for again when the files have gained some. */
static Sprite *with_own(Sprite *sprite)
{
    if (!sprite) return sprite;
    unsigned news = sequel() ? own_news() : 0, shine_news;
    int shines = shines_known(sequel(), &shine_news);
    if ((sprite->own || sprite->news == news) && sprite->shine_news == shine_news) return sprite;
    const uint8_t *numbers = sprite->data+sprite->length;
    unsigned dots = sprite->width*sprite->height;
    if (!sprite->own && news) sprite->own = own_frame(numbers, sprite->width, sprite->height);
    sprite->news = news;
    sprite->shine_news = shine_news;
    if (!sprite->ink && !(sprite->ink = malloc(dots * sizeof *sprite->ink))) return sprite;
    for (unsigned i = 0; i < dots; i++) sprite->ink[i] = sprite->own && sprite->own[i] ? (uint16_t)(OWN_FIRST + sprite->own[i]) : 0;
    if (!(shines && shines_ink(numbers, sprite->width, sprite->height, sprite->own, sprite->ink)) && !sprite->own) {
        free(sprite->ink);
        sprite->ink = NULL;
    }
    return sprite;
}

static Sprite *decode(const uint8_t *mem, unsigned at, unsigned limit)
{
    Sprite *sprite = &sprites[(at ^ (at>>7) ^ (at>>14)) % 128];
    if (!sprite->data || sprite->address != at || sprite->length > limit-at ||
        memcmp(mem+at, sprite->data, sprite->length)) sprite = unpack(sprite, mem, at, limit);
    return with_own(sprite);
}

/* Objects a private wide pass would unpack again. Each pass starts from a copy
 * of the game's memory, so a picture the live game no longer holds (one only the
 * rim shows) was unpacked into its cache again on every page of every pass, the
 * cache made room by moving its other pictures down: most of an object page's
 * time. The first time the game draws an object, the host keeps the picture's
 * unpacked record (by its source and size in the game's picture table) and the
 * blits the draw made (where, which frame); later, when the pass copy does not
 * hold that picture, the host makes the same blits itself. An object drawn by
 * anything but the native blit is left to the game. */
typedef struct {
    uint32_t source, size;
    unsigned slot;
    uint8_t *bytes;
    unsigned frames;
    Sprite *frame;            /* (each frame unpacked on first use) */
} Record;
typedef struct {
    uint32_t source, size;
    unsigned slot, frame, mirror, n;
    struct { int dx, dy, mirrored; unsigned index; } blit[4];
} Shape;
enum { RECORDS = 512, SHAPES = 4096, PROBE = 8 };
static Record records[RECORDS];
static Shape shapes[SHAPES];
static struct {
    int on, bad, x, y;
    unsigned entry, writes;
    Shape shape;
} object;
unsigned ravager_native_objects;

static unsigned hash(uint32_t source, uint32_t size, unsigned more) { return (source*2654435761u ^ size*40503u ^ more*69069u) >> 4; }

static Record *find_record(uint32_t source, uint32_t size, unsigned slot)
{
    for (unsigned i = 0, h = hash(source,size,slot); i < PROBE; i++) {
        Record *r = &records[(h+i) % RECORDS];
        if (r->bytes && r->source == source && r->size == size && r->slot == slot) return r;
    }
    return NULL;
}

static Shape *find_shape(uint32_t source, uint32_t size, unsigned slot, unsigned frame, unsigned mirror)
{
    for (unsigned i = 0, h = hash(source,size,(slot*256+frame)*2+mirror); i < PROBE; i++) {
        Shape *s = &shapes[(h+i) % SHAPES];
        if (s->n && s->source == source && s->size == size && s->slot == slot && s->frame == frame && s->mirror == mirror) return s;
    }
    return NULL;
}

static void free_record(Record *r)
{
    for (unsigned i = 0; r->frame && i < r->frames; i++) { free(r->frame[i].data); free(r->frame[i].ink); }
    free(r->frame);
    free(r->bytes);
    memset(r, 0, sizeof *r);
}

static int keep_record(const uint8_t *mem, unsigned at, uint32_t source, uint32_t size, unsigned slot)
{
    if (find_record(source, size, slot)) return 1;
    if (at > MEM_SIZE-6) return 0;
    uint32_t length = dword(mem+at);
    unsigned count = word(mem+at+4);
    if (length > MEM_SIZE-at || length < 6+count*4u || !count) return 0;
    unsigned h = hash(source,size,slot), place = h % RECORDS;
    for (unsigned i = 0; i < PROBE; i++)
        if (!records[(h+i) % RECORDS].bytes) { place = (h+i) % RECORDS; break; }
    Record *r = &records[place];
    free_record(r);
    r->bytes = malloc(length);
    r->frame = calloc(count, sizeof *r->frame);
    if (!r->bytes || !r->frame) { free_record(r); return 0; }
    memcpy(r->bytes, mem+at, length);
    r->source = source; r->size = size; r->slot = slot; r->frames = count;
    return 1;
}

/* Frame INDEX of a kept record, as ravager_blit checks the game's. */
static Sprite *record_frame(Record *r, unsigned index)
{
    uint32_t length = dword(r->bytes);
    if (index >= r->frames) return NULL;
    if (r->frame[index].data) return with_own(&r->frame[index]);
    unsigned delta = dword(r->bytes+6+index*4);
    unsigned end = index+1 < r->frames ? dword(r->bytes+6+index*4+4) : length;
    if (delta < 6+r->frames*4 || end > length || delta > end || end-delta < 10) return NULL;
    const uint8_t *at = r->bytes+delta;
    if (at[4] != 0xff || (memcmp(at+5,"PLNR",4) && memcmp(at+5,"PLAN",4))) return NULL;
    return with_own(unpack(&r->frame[index], r->bytes, delta, end));
}

void ravager_clear_sprites(void)
{
    for (unsigned i = 0; i < 128; i++) { free(sprites[i].data); free(sprites[i].ink); }
    memset(sprites, 0, sizeof sprites);
    for (unsigned i = 0; i < RECORDS; i++) free_record(&records[i]);
    memset(shapes, 0, sizeof shapes);
    object.on = 0;
}

/* The page the game's sprite routine draws on when it is the plain full-page
 * case the native blit takes, else 0. */
static unsigned plain_page(CPU *c)
{
    unsigned gfx = g_game->entry_cs + 0xBF3;
    if (mem_read16(c,gfx,0x206) != 1000 || mem_read16(c,gfx,0xC06) || mem_read16(c,gfx,0x406) ||
        mem_read16(c,gfx,0x606) || mem_read16(c,gfx,0x806)!=319 || mem_read16(c,gfx,0xA06)!=199) return 0;
    unsigned page = mem_read16(c,gfx,6);
    return page == 0xA000 || page == 0xA400 ? page : 0;
}

/* Where frame INDEX of the picture record at BASE starts, its end in *LIMIT; 0: no frame the host can unpack. */
static unsigned frame_at(const uint8_t *mem, unsigned base, unsigned index, unsigned *limit)
{
    if (base > MEM_SIZE-6) return 0;
    const uint8_t *record = mem+base;
    unsigned size = dword(record), count = word(record+4);
    unsigned table_end = 6 + count*4;
    if (size > MEM_SIZE-base || size < table_end || index >= count) return 0;
    const uint8_t *offset = record+6+index*4;
    unsigned delta = dword(offset);
    unsigned end = index+1 < count ? dword(offset+4) : size;
    if (delta < table_end || end > size || delta > end || end-delta < 10) return 0;
    const uint8_t *frame = record+delta;
    if (!in_runs(frame) && memcmp(frame+5,"PLNR",4) && memcmp(frame+5,"PLAN",4)) return 0;
    *limit = base+end;
    return base+delta;
}

/* The blit the game is about to make on a page of video memory itself, a window's or a button's: the marks of its dots' own colors and
 * shines. Both games have this routine and table; the first number is the table's segment.
 * (The game's table of places to draw on: +4 the page, +204h 1000 for video memory, +404h, 604h, 804h and A04h the sides, +C04h
 * bit 6 a part of another place, which has the page; twice its number stands for the page here.) */
static void mark_blit(CPU *c, unsigned handle)
{
    uint32_t home[256], steady[256];
    static int known;
    if (sequel() && !known) { own_news(); known = own_palette(home, steady); }
    if (!known && !shines_known(sequel(), NULL)) return;
    unsigned gfx = g_game->entry_cs + (sequel() ? 0xBF3 : 0x980), whole = handle, limit;
    for (int i = 0; i < 8 && whole < 256 && mem_read16(c,gfx,(uint16_t)(0xC04+2*whole)) & 0x40; i++) whole = mem_read16(c,gfx,(uint16_t)(4+2*whole)) / 2;
    if (handle > 255 || whole > 255 || mem_read16(c,gfx,(uint16_t)(0x204+2*whole)) != 1000) return;
    unsigned page = mem_read16(c,gfx,(uint16_t)(4+2*whole));
    if (page < 0xA000 || page >= 0xB000) return;
    int left = (int16_t)mem_read16(c,gfx,(uint16_t)(0x404+2*whole)), right = (int16_t)mem_read16(c,gfx,(uint16_t)(0x804+2*whole));
    int top = (int16_t)mem_read16(c,gfx,(uint16_t)(0x604+2*whole)), pitch = (right >> 2) - (left >> 2) + 1;
    unsigned origin = (page-0xA000)*16 - (unsigned)(left >> 2) - (unsigned)(top*pitch);
    unsigned base = mem_read16(c,c->ss,c->sp+14)*16u + mem_read16(c,c->ss,c->sp+12);
    unsigned at = frame_at(c->mem, base, mem_read16(c,c->ss,c->sp+16), &limit);
    Sprite *sprite = at ? decode(c->mem, at, limit) : NULL;
    if (!sprite || !sprite->ink) return;
    int clip[4];
    for (int i = 0; i < 4; i++) clip[i] = (int16_t)mem_read16(c,gfx,(uint16_t)(0x404 + 0x200*i + 2*handle));
    wide_vga_inks(origin, pitch, (int16_t)mem_read16(c,c->ss,c->sp+6), (int16_t)mem_read16(c,c->ss,c->sp+8), sprite->width, sprite->height,
                  sprite->data+sprite->length, sprite->ink, mem_read16(c,c->ss,c->sp+10) != 0, clip);
}

/* Draw frame INDEX of the picture record at BASE, as the game's sprite routine
 * would: 1 drawn, 3 drawn from runs (unpack_runs), 2 wholly above the page (nothing to draw), 0 left to the
 * game. With DRAW 0 only the second is answered. */
static int draw_frame(CPU *c, unsigned page, int x, int y, unsigned base, unsigned index, int mirrored, int draw)
{
    unsigned limit, at = frame_at(c->mem, base, index, &limit);
    if (!at) return 0;
    int runs = in_runs(c->mem+at);
    unsigned w=word(c->mem+at), h=word(c->mem+at+2);
    if (!w || !h || w > 320 || h > 200) return 0;
    /* At y == -height the game's routine draws one row of whatever memory
     * follows the frame: on a pass's page, a stray dashed line in the middle
     * of the wide view, different with every picture the cache holds. A frame
     * wholly above the page draws nothing. */
    if (y+(int)h <= 0 && !runs) return 2;
    if (!draw) return 0;
    Sprite *sprite=decode(c->mem,at,limit);
    if (!sprite || sprite->zeros) return 0;
    wide_vga_sprite(page,x,y,sprite->width,sprite->height,sprite->data+sprite->length,sprite->ink,mirrored);
    ravager_native_draws++;
    return runs ? 3 : 1;
}

unsigned see_through_dot(CPU *c, int x, int y, int again)
{
    /* (GHOST_DRAW's arguments: BP + 6 and 8 where, 10 mirrored, 12 the picture, 16 the frame) */
    static Sprite *sprite;
    static uint32_t last[3];
    const uint8_t *arg = c->mem + ((c->ss*16u + (uint16_t)(c->bp+6)) & 0xFFFFF);
    uint32_t now[3] = {dword(arg), dword(arg+4), dword(arg+8)};
    if (!again || memcmp(last, now, sizeof now)) {
        unsigned limit, base = word(arg+8)*16u + word(arg+6), at = frame_at(c->mem, base, word(arg+10), &limit);
        sprite = at ? decode(c->mem, at, limit) : NULL;
        memcpy(last, now, sizeof now);
    }
    if (!sprite) return 0;
    int col = x - (int16_t)word(arg), row = y - (int16_t)word(arg+2);
    if (arg[4] & 1) col = (int)sprite->width-1-col;
    if (col < 0 || row < 0 || col >= (int)sprite->width || row >= (int)sprite->height) return 0;
    unsigned dot = (unsigned)row*sprite->width + (unsigned)col;
    unsigned number = sprite->data[sprite->length + dot], mine = sequel() && sprite->own ? sprite->own[dot] : 0;
    return number && mine ? OWN_FIRST + mine : number;
}

/* Every picture of either game goes through here before it is drawn: marked, and in the sequel's passes drawn. */
int ravager_blit(CPU *c)
{
    unsigned handle = mem_read16(c, c->ss, c->sp+4);
    if (wide_enabled() && (wide_vga_inked() || (wide_drawing && shines_known(sequel(), NULL)))) mark_blit(c, handle);
    if (!wide_drawing || !sequel()) return 0;
    int drawn = 0;
    unsigned base = 0, index = 0;
    int x = 0, y = 0;
    unsigned page = handle == 1 ? plain_page(c) : 0;
    int mirrored = mem_read16(c,c->ss,c->sp+10) != 0;
    if (page) {
        x = (int16_t)mem_read16(c,c->ss,c->sp+6); y = (int16_t)mem_read16(c,c->ss,c->sp+8);
        base = mem_read16(c,c->ss,c->sp+14)*16u + mem_read16(c,c->ss,c->sp+12);
        index = mem_read16(c,c->ss,c->sp+16);
        drawn = draw_frame(c, page, x, y, base, index, mirrored, wide_world_objects);
    }
    if (!wide_world_objects) drawn = drawn == 2;
    if (object.on) {
        const uint8_t *entry = c->mem + object.entry;
        /* (a picture in runs is a dressed figure's, and the Loader changes it in its place: never kept) */
        if (!drawn || drawn == 3 || !(entry[0xE] & 2) || base != word(entry+0xC)*16u + word(entry+0xA) || object.shape.n == 4) object.bad = 1;
        else {
            object.shape.blit[object.shape.n].dx = x - object.x;
            object.shape.blit[object.shape.n].dy = y - object.y;
            object.shape.blit[object.shape.n].mirrored = mirrored;
            object.shape.blit[object.shape.n].index = index;
            object.shape.n++;
        }
    }
    return drawn != 0;
}

/* Whether what is drawn at X, Y of the pass's view as THING of the map (DS:67BBh, 25h bytes each, +3 its place, +0Eh how high it
 * is, +1Bh its object) is a person or a creature: one of the party's (things 0-3), or an object below 1000, the games' creatures.
 * Furniture and walls come with a number that isn't theirs, so the place must be the thing's own (a sofa in Tyr was a person). */
static int wide_camera_x, wide_camera_y;
void ravager_camera(int x, int y) { wide_camera_x = x; wide_camera_y = y; }
static int figure(const uint8_t *data, unsigned thing, int x, int y)
{
    if (thing >= 0x140) return 0;
    const uint8_t *at = data + 0x67BB + thing*0x25;
    int down = y + wide_camera_y - (int16_t)word(at+5);
    return (thing < 4 || word(at+0x1B) < 1000) && x + wide_camera_x == (int16_t)word(at+3) && (!down || down == -(int8_t)at[0xE]);
}

/* The game's object draw (lift.py's hook): its picture slot's entry in the
 * picture table is 16 bytes at (load+42A2h):0CA8h, +2 size, +6 source, +0Ah
 * where it is unpacked, +0Eh bit 1 unpacked. */
int ravager_object(CPU *c)
{
    static int off = -1;
    if (off < 0) off = getenv("DS_RAV_GAME_OBJECTS") != NULL;
    object.on = 0;
    wide_own_mark = 0;
    if (!wide_world_objects || off) return 0;
    unsigned ds = g_game->entry_cs + 0x47E0, table = (g_game->entry_cs + 0x42A2)*16u + 0xCA8;
    unsigned slot = mem_read16(c,c->ss,c->sp+10), thing = mem_read16(c,c->ss,c->sp+16);
    int x = (int16_t)mem_read16(c,c->ss,c->sp+6), y = (int16_t)mem_read16(c,c->ss,c->sp+8);
    wide_own_mark = figure(c->mem + ds*16u, thing, x, y) ? OWN_FIGURE : 0;
    if (slot > mem_read16(c,ds,0x265D) || table + slot*16 + 16 > MEM_SIZE) return 0;
    const uint8_t *entry = c->mem + table + slot*16;
    if ((int32_t)dword(entry+6) < 0) return 0;
    /* (the thing the game marks as chosen: its draw also changes the table) */
    if (thing != 0xFFFF && thing == mem_read16(c,ds,0xDAD) && !c->mem[ds*16u+0xDAF]) return 0;
    unsigned frame = c->mem[(c->ss*16u + (uint16_t)(c->sp+12)) & 0xFFFFF];
    unsigned mirror = c->mem[(c->ss*16u + (uint16_t)(c->sp+14)) & 0xFFFFF];
    uint32_t source = dword(entry+6), size = dword(entry+2);
    if (!(entry[0xE] & 2)) {
        Shape *shape = find_shape(source, size, slot, frame, mirror);
        Record *record = shape ? find_record(source, size, slot) : NULL;
        unsigned page = record ? plain_page(c) : 0;
        Sprite *sprite[4];
        for (unsigned i = 0; page && i < shape->n; i++)
            if (!(sprite[i] = record_frame(record, shape->blit[i].index))) page = 0;
        if (page) {
            for (unsigned i = 0; i < shape->n; i++)
                wide_vga_sprite(page, x+shape->blit[i].dx, y+shape->blit[i].dy, sprite[i]->width, sprite[i]->height,
                                    sprite[i]->data+sprite[i]->length, sprite[i]->ink, shape->blit[i].mirrored);
            wide_own_mark = 0;
            c->ax = (c->ax & 0xFF00) | 1;
            ravager_native_objects++;
            return 1;
        }
    }
    object.on = 1; object.bad = 0; object.x = x; object.y = y;
    object.entry = table + slot*16;
    object.writes = ravager_video_writes;
    object.shape = (Shape){source, size, slot, frame, mirror, 0, {{0}}};
    return 0;
}

void ravager_object_done(CPU *c)
{
    wide_own_mark = 0;
    if (!object.on) return;
    object.on = 0;
    const uint8_t *entry = c->mem + object.entry;
    unsigned buffer = word(entry+0xC)*16u + word(entry+0xA);
    /* (a picture unpacked by this draw: the blits read it where it went) */
    if (object.bad || !object.shape.n || ravager_video_writes != object.writes || !(entry[0xE] & 2)) return;
    const Shape *k = &object.shape;
    if (find_shape(k->source, k->size, k->slot, k->frame, k->mirror)) return;
    if (!keep_record(c->mem, buffer, k->source, k->size, k->slot)) return;
    unsigned h = hash(k->source, k->size, (k->slot*256+k->frame)*2+k->mirror), at = h % SHAPES;
    for (unsigned i = 0; i < PROBE; i++)
        if (!shapes[(h+i) % SHAPES].n) { at = (h+i) % SHAPES; break; }
    shapes[at] = *k;
}
