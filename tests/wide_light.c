/* wide_light.c: the wide map's night light (runtime/wide_light.h) without a game: the Loader's record, the soft fall of a light,
 * two lights on one dot, darkness, and the colors that shine by themselves. */
#include <assert.h>
#include <stdio.h>
#include "../runtime/wide_light.h"

static LightRows rows;
static uint16_t codes[120][160];
static int part(uint32_t c, int k) { return (int)(c >> (16-8*k) & 255); }
static int bright(uint32_t c) { return part(c,0) + part(c,1) + part(c,2); }

static void write_record(uint8_t *at, int on, int r, int g, int b)
{
    int v[3] = {r, g, b}, sum = 0;
    memcpy(at, "LIT1", 4);
    at[4] = (uint8_t)on;
    for (int k = 0; k < 3; k++) { at[5+2*k] = (uint8_t)v[k]; at[6+2*k] = (uint8_t)(v[k] >> 8); }
    for (int i = 0; i < LIGHT_RECORD_SIZE-1; i++) sum += at[i];
    at[LIGHT_RECORD_SIZE-1] = (uint8_t)sum;
}

int main(void)
{
    uint8_t at[LIGHT_RECORD_SIZE] = "LIT1";
    assert(!light_record(at).on);                       /* (the program's own mark, no Loader yet) */
    write_record(at, 1, 360, 440, 740);
    LightRecord hour = light_record(at);
    assert(hour.on && hour.rgb[0] > .359f && hour.rgb[2] < .741f);
    at[7]++;
    assert(!light_record(at).on);                       /* (half written) */
    write_record(at, 1, 0, 440, 740);
    assert(!light_record(at).on);

    write_record(at, 2, 720, 610, 520);                 /* (the light of the houses, beside the street's) */
    assert(!light_record_of(at, "LIT2").on);
    memcpy(at, "LIT2", 4); at[LIGHT_RECORD_SIZE-1]++;
    LightRecord other = light_record_of(at, "LIT2");
    assert(other.on == 2 && other.rgb[0] > other.rgb[2] && !light_record(at).on);

    uint32_t pal[LIGHT_COLORS];
    for (int i = 0; i < 256; i++) pal[i] = 0xFF000000u | (uint32_t)i*0x010101u;
    pal[100] = 0xFFB4281Eu;
    for (int i = 224; i < 232; i++) pal[i] = 0xFFC83200u;                     /* (lava) */
    light_use(&rows, pal, hour.rgb, 0, 1);
    const uint32_t *night = light_row(&rows, 0);
    assert(night[5] == pal[5] && night[244] == pal[244]);                     /* fires and glints as drawn */
    assert(night[226] == pal[226] && light_row(&rows, LIGHT_DARK+63)[226] != pal[226]);
    assert(night[235] != pal[235]);                                           /* (that run is no lava here) */
    assert(part(night[150],2) > part(night[150],0) && bright(night[150]) < bright(pal[150]));
    for (int i = 17; i < 224; i++) if (i != 100 && i != 101) assert(bright(night[i]) >= bright(night[i-1]) || i == 101);
    int before = bright(night[150]);
    for (int s = 1; s < LIGHT_STEPS; s++) {                                   /* nearer the flame is never darker, nor a jump */
        int now = bright(light_row(&rows, s)[150]);
        assert(now >= before && now - before < 16);
        before = now;
    }
    assert(part(light_row(&rows, 63)[150],0) > part(light_row(&rows, 63)[150],2));
    assert(part(light_row(&rows, 63*64)[150],2) > part(light_row(&rows, 63*64)[150],0));
    before = bright(night[150]);
    for (int s = 0; s < LIGHT_STEPS; s++) {
        int now = bright(light_row(&rows, LIGHT_DARK+s)[150]);
        assert(now <= before);
        before = now;
    }
    light_use(&rows, pal, hour.rgb, 0, 0);                                    /* (the coin adds nothing) */
    assert(light_row(&rows, 63*64)[150] == light_row(&rows, 0)[150]);
    static LightRows two[2];
    light_use(&two[0], pal, hour.rgb, 0, 0);
    light_use(&two[1], pal, other.rgb, 0, 0);
    assert(part(light_row_of(two, 0)[150],2) > part(light_row_of(two, 0)[150],0) && part(light_row_of(two, LIGHT_OTHER)[150],0) > part(light_row_of(two, LIGHT_OTHER)[150],2));
    assert(light_row_of(two, LIGHT_OTHER | 63) == light_row(&two[1], 63) && light_row_of(two, LIGHT_CODES-1) == light_row(&two[0], LIGHT_CODES-1));
    uint32_t moved = pal[60];
    pal[60] = 0xFF00FF00u;                                                    /* a color that turns in the palette */
    light_use(&rows, pal, hour.rgb, 0, 0);
    assert(part(light_row(&rows, 0)[60],1) > part(light_row(&rows, 0)[60],0)); (void)moved;
    memset(pal, 0, sizeof pal);                                               /* the game's fade to black */
    light_use(&rows, pal, hour.rgb, 0, 0);
    assert(!(light_row(&rows, 30)[150] & 0xFFFFFF));

    static LightFall torch, coin, wide;
    const uint8_t r1[3] = {30,20,10}, l1[3] = {1,2,3}, r3[3] = {60,40,20}, l3[3] = {1,4,5}, r80[3] = {80,50,20};
    light_fall(&torch, r1, l1);
    light_fall(&coin, r3, l3);
    light_fall(&wide, r80, l1);
    assert(torch.step[0] == 63 && torch.step[34*34] == 0 && wide.step[0] == 63 && wide.reach < LIGHT_REACH);
    for (int d2 = 1; d2 < LIGHT_REACH*LIGHT_REACH; d2++) assert(torch.step[d2] <= torch.step[d2-1] && wide.step[d2] <= wide.step[d2-1]);
    light_shed(codes[0], 160, 160, 120, &torch, 40, 60, 1);
    light_shed(codes[0], 160, 160, 120, &torch, 40, 60, 1);                   /* (the same light twice is that light) */
    light_shed(codes[0], 160, 160, 120, &coin, 60, 60, LIGHT_STEPS);
    light_shed(codes[0], 160, 160, 120, &torch, -20, -20, 1);                 /* (outside the map's edge) */
    light_shed(codes[0], 160, 160, 120, &torch, 159, 119, 1);
    assert(codes[60][40] % 64 == 63 && codes[60][60] / 64 == 63 && codes[60][60] % 64 == torch.step[400]);
    assert(codes[119][159] == 63 && !codes[0][159]);
    for (int y = 0; y < 120; y++) for (int x = 0; x < 160; x++) assert(codes[y][x] < LIGHT_DARK);
    puts("wide light: ok");
    return 0;
}
