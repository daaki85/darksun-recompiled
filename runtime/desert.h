/* Original pixel art for the start-up windows. MIT, like the runtime.
 * A deterministic relief, built once per window at logical resolution. */
#ifndef DS_DESERT_H
#define DS_DESERT_H
#include <SDL.h>

static inline unsigned grain(unsigned x, unsigned y)
{
    unsigned n = x * 31337u + y * 177013u;
    n = (n ^ (n >> 13)) * 2654435761u;
    return (n ^ (n >> 16)) & 255;
}

static inline Uint32 basalt(int v)
{
    v = SDL_clamp(v, 6, 219);
    return 0xff000000u | (v << 16) | ((v-2) << 8) | (v + 24 + v/22);
}

/* Hot gas around the horizon. Three scales of turbulence, backlit cinders. */
static inline Uint32 horizon(int x, int y, int w)
{
    static const Uint32 heat[] = {0x25000c,0x500615,0x8a0814,0xce1806,0xff4808,
                                  0xff9210,0xffce32,0xfff993};
    int dx = x - w/2;
    int arc = y - 22 - dx*dx/1160;
    int wind = x + y/2 + (int)grain(x/11,y/4)/56;
    int sparks = grain(wind, y);
    int plume = grain(wind/4, 0)/18 + grain(wind/10, 1)/23;
    int f = 7 - SDL_abs(arc + plume/2 - 5)/2 + sparks/77 - 1;
    if (arc < -plume && sparks < 254) return 0xff000000;
    if (arc > 5) {
        int eddy = grain(x/7,y/4)/53 + sparks/67;
        f = SDL_max(eddy + 3 - arc/2, eddy - 5);
    }
    if (f < 0) return 0xff000000;
    return 0xff000000 | heat[SDL_min(f,7)];
}

static inline Uint32 sage_stone(int x, int y)
{
    int radius = x*x + y*y;
    int light = x + y;
    if (radius > 225) return basalt(light < 0 ? 183 : 62);
    if (radius > 169) return light < 0 ? 0xffffda85 : 0xff99522a;
    if (radius > 121) return 0xff102036;
    if ((x+4)*(x+4)+(y+5)*(y+5) < 8) return 0xffedfff4;
    if (SDL_abs(x)*2 + SDL_abs(y) < 8) return 0xff91ffe2;
    if (light < -5) return 0xff2acbb8;
    return radius < 74 ? 0xff007775 : 0xff00434e;
}

static inline SDL_Texture *desert_frame(SDL_Renderer *r, int w, int h, int sky)
{
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
    if (!s) return NULL;
    int top = sky ? 62 : 21;
    for (int y=0; y<h; y++) {
        Uint32 *row = (Uint32 *)((Uint8 *)s->pixels + s->pitch*y);
        for (int x=0; x<w; x++) {
            int a = SDL_min(x,w-1-x), b = SDL_min(y-top,h-22-y);
            int dx = x-w/2, dy = y-top-1;
            int grit = (int)grain(x,y)/8 - 16;
            int vein = (int)grain(x/6,y/5)/21 - 6;
            int corner = SDL_abs(a-26) + SDL_abs(b-3);
            /* Two swept fins at each end of the rail. */
            int fin = SDL_max(0, 19-SDL_abs(b-3)*2);
            int lip = SDL_max(0, 17-SDL_abs(a-26)/2);
            int nick = grain(x/4, y/4) < 18 ? 1 : 0;
            int d = SDL_min(a-17+fin,b+lip)-nick;
            int inner = SDL_min(a-33,b-14);
            inner = SDL_min(inner,a+b-56);
            if (SDL_abs(dy)<18 && dx*dx+dy*dy <= 17*17)
                row[x] = sage_stone(dx,dy);
            else if (corner < 15)
                row[x] = basalt((corner<5 ? 54 : corner<8 ? 174 : corner<12 ? 105 : 48)+grit);
            else if (d < 0)
                row[x] = sky && y<top ? horizon(x,y,w) : 0xff000000;
            else if (inner < 0) {
                int lit = (a-17 < b ? x < w/2 : y < h/2);
                int v = d==0 ? 25 : d<3 ? 188 : d<5 ? 139 : inner>=-2 ? 38 :
                        inner>=-4 ? (lit ? 61 : 163) : 102+vein;
                row[x] = basalt(v+grit+vein);
            } else {
                int shade = inner<4 ? 6*inner-25 : 0;
                row[x] = basalt(49 + shade + grit/3 + vein/2 + (int)grain(x/21,y/19)/64);
            }
        }
    }
    SDL_Texture *tex = SDL_CreateTextureFromSurface(r,s);
    SDL_FreeSurface(s);
    return tex;
}

static inline const char *chapter(const char *game)
{
    return !SDL_strncmp(game,"Dark Sun: ",10) ? game+10 : game;
}

/* Hand-lettered capitals, seven columns and nine rows, with a cut shadow. */
static const Uint8 desert_letters[][9] = {
    {28,28,54,54,54,62,99,99,119}, {126,51,51,51,62,51,51,51,126},
    {31,51,99,96,96,96,99,51,30}, {124,54,51,51,51,51,51,54,124},
    {127,51,48,52,60,52,48,51,127}, {127,51,48,52,60,52,48,48,120},
    {31,51,99,96,111,99,99,51,31}, {119,99,99,99,127,99,99,99,119},
    {62,12,12,12,12,12,12,12,62}, {31,6,6,6,6,6,102,102,60},
    {119,99,102,108,120,108,102,99,119}, {120,48,48,48,48,48,49,51,127},
    {99,119,127,107,107,99,99,99,119}, {119,115,115,123,107,111,103,103,115},
    {62,99,99,99,99,99,99,99,62}, {126,51,51,51,62,48,48,48,120},
    {62,99,99,99,99,107,103,62,7}, {126,51,51,51,62,54,51,51,115},
    {63,99,99,112,62,7,99,99,126}, {127,107,73,8,28,28,28,28,62},
    {119,99,99,99,99,99,99,99,62}, {119,99,99,99,54,54,54,28,8},
    {119,99,99,99,107,107,127,119,99}, {119,99,54,28,8,28,54,99,119},
    {119,99,99,54,28,12,12,12,30}, {127,99,6,12,24,48,96,99,127},
    {0,12,12,0,0,12,12,0,0}
};

static inline void inscription(SDL_Renderer *r, const char *s, int centre, int top, int sx, int sy)
{
    static const Uint32 fire[] = {0xffab54,0xe73815,0xfa5011,0xff8016,0xffac20,
                                  0xffc635,0xffde5f,0xffef91,0xfff7c4};
    int start = centre - (int)(SDL_strlen(s)*8-1)*sx/2;
    for (int pass=0; pass<3; pass++) {
        for (int j=0; j<9; j++) {
            Uint32 c = pass==0 ? 0x070511 : pass==1 ? 0x421326 : fire[j];
            SDL_SetRenderDrawColor(r,c>>16,(c>>8)&255,c&255,255);
            for (int n=0; s[n]; n++) {
                int k = s[n]==':' ? 26 : SDL_toupper(s[n])-'A';
                if (k<0 || k>26) continue;
                for (int i=0; i<7; i++) {
                    if (!(desert_letters[k][j] & (64>>i))) continue;
                    SDL_Rect p = {start+(8*n+i)*sx,top+j*sy,sx,sy};
                    if (!pass) { p.x++; p.y+=3; p.w++; p.h++; }
                    if (pass==1) { p.x--; p.y--; p.w+=2; p.h+=2; }
                    SDL_RenderFillRect(r,&p);
                }
            }
        }
    }
}
#endif
