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
    if (arc < -plume && sparks < 254) return 0;
    if (arc > 5) {
        int eddy = grain(x/7,y/4)/53 + sparks/67;
        f = SDL_max(eddy + 3 - arc/2, eddy - 5);
    }
    /* Black below the fiery rim is the sun itself. Only empty sky above
     * the curve lets the desktop through. */
    if (f < 0) return arc >= 0 ? 0xff000000 : 0;
    return 0xff000000 | heat[SDL_min(f,7)];
}

static inline Uint32 sage_stone(int x, int y)
{
    int radius = x*x + y*y;
    int light = x + y;
    if (radius > 272) return 0xff141224;
    if (radius > 204) return basalt(135 - light*4 + (int)grain(x,y)/12);
    if (radius > 169) return light < -4 ? 0xffffe184 : light < 8 ? 0xffcf7d25 : 0xff673122;
    if (radius > 121) return 0xff092333;
    if ((x+4)*(x+4)+(y+5)*(y+5) < 7) return 0xffeffff4;
    if (SDL_abs(x)*2 + SDL_abs(y) < 9) return 0xffa9ffed;
    int v = SDL_clamp(165 - light*6 - radius/2 + (int)grain(x,y)/7, 32, 239);
    return 0xff000000 | ((v/5)<<16) | (v<<8) | (v*4/5+28);
}

/* The faces of the corner bosses meet at the diagonals. */
static inline int boss(int x, int y)
{
    int d = SDL_abs(x) + SDL_abs(y);
    int slope = (x < 0 ? 25 : -25) + (y < 0 ? 41 : -41);
    if (d <= 4) return 112 + slope;
    if (d <= 7) return 49 - slope/2;
    if (d <= 10) return 140 + slope;
    if (d <= 13) return 57 - slope/2;
    return 107 + slope - (d-14)*11;
}

/* A chipped edge, rounded crown, dark groove and a reversed inner bevel. */
static inline int rail(int d, int inset, int facing)
{
    if (d == 0) return 23;
    if (inset == 1) return 22;
    if (inset <= 4) return 100 - facing * 57;
    if (inset == 5) return 48;
    if (d < 4) return 115 + facing*67;
    if (d == 4) return 146 + facing*20;
    if (d == 5) return 187;
    if (d == 6) return 85;
    return 112 + (inset - d)*2 + facing*8;
}

/* Interpolate the grain at different scales so the face has mineral bands
 * running through it, with a finer layer of pixel stipple over the top. */
static inline int mineral(int x, int y, int size)
{
    unsigned u = x / size, v = y / size;
    int dx = x % size, dy = y % size;
    int top = grain(u,v)*(size-dx) + grain(u+1,v)*dx;
    int bottom = grain(u,v+1)*(size-dx) + grain(u+1,v+1)*dx;
    return (top*(size-dy) + bottom*dy)/(size*size) - 128;
}

/* A narrow fissure with a dark cut and a lit lip. Break up the path
 * at three scales and taper the contrast as it leaves the frame. */
static inline int fault_offset(int depth, int seed)
{
    return mineral(depth,seed,15)/9 + mineral(depth,seed,6)/17
         + (int)(grain(depth/2,seed)%3);
}

static inline int fissure(int depth, int across, int length, int seed)
{
    if (depth >= length || SDL_abs(across) > 30) return 0;
    int path = fault_offset(depth,seed);
    int next = fault_offset(depth+1,seed);
    /* Join steep steps so even a one-pixel vein remains continuous. */
    int d = across - SDL_clamp(across,SDL_min(path,next),SDL_max(path,next));
    int cut = d == 0 ? -42 : d == -1 ? -19 : d == 1 ? 42 :
              d == 2 ? 19 : d == -2 ? -12 : 0;
    return cut * SDL_min(28, length-depth) / 28;
}

static inline Uint32 slate_face(int x, int y, int w, int h, int inset, int top)
{
    int u = x + y, v = w + y - x;
    int field = mineral(u,v,34)/10 + mineral(u,v/2,13)/13
              + mineral(u,v/3,5)/16;
    int stipple = (int)grain(x,y)/12 - 10 + ((x^y)&1)*6 - 3;
    int edge = SDL_min(inset,12)*3 - 36;
    int left = x-39, right = w-40-x, bottom = h-38-y;
    int chip = fissure(right,y-top-48-right,93,141)
             + fissure(right,y-top-106-right*3/4,46,231)
             + fissure(left,y-(top+h)/2+left*5/4,43,91)
             + fissure(bottom,x-w*2/3-bottom,72,50)
             + fissure(bottom,x-65-bottom/2,26,71);
    if (h > 440) chip += fissure(right,y-h*2/3-right*3/4,88,193);
    return basalt(62 + field + stipple + edge + chip);
}

/* The frame's picture. What lies outside the stone (and, with SKY, outside the fire above it) is
 * see-through (alpha 0): the windows are cut to that shape (picker.c's stone_window, 2026-12-19). */
static inline SDL_Surface *desert_surface(int w, int h, int sky)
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
            int cx = a-31, cy = b-2;
            int corner = SDL_abs(cx) + SDL_abs(cy);
            int fin = SDL_max(0, 16-SDL_abs(cy)/2);
            int lip = SDL_max(0, 18-SDL_abs(cx)*2/5);
            int nick = grain(x/4, y/4) < 22;
            int outer = SDL_min(a-13+fin,b+5+lip)-nick;
            int inner = SDL_min(a-39,b-16);
            inner = SDL_min(inner,a+b-68);
            if (SDL_abs(dy)<18 && dx*dx+dy*dy <= 17*17)
                row[x] = sage_stone(dx,dy);
            else if (corner <= 18)
                row[x] = basalt(boss(x<w/2 ? cx : -cx,y<h/2 ? cy : -cy)+grit);
            else if (outer < 0)
                row[x] = sky && y<top ? horizon(x,y,w) : 0;
            else if (inner < 0) {
                int lit = a-13 < b+5 ? x<w/2 : y<h/2;
                int v = rail(outer,-inner,lit ? 1 : -1);
                if (outer > 6 && inner < -5) {
                    /* Speckle the broad faces and pick out occasional fractured seams. */
                    int seam = (x+2*y+grain(x/3,y/4)/60)%107;
                    if (seam < 2) v -= 46;
                    if (seam == 2) v += 33;
                }
                row[x] = basalt(v+grit+vein);
            } else {
                row[x] = slate_face(x,y,w,h,inner,top);
            }
        }
    }
    return s;
}

static inline SDL_Texture *desert_frame(SDL_Renderer *r, int w, int h, int sky)
{
    SDL_Surface *s = desert_surface(w,h,sky);
    if (!s) return NULL;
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
    static const Uint32 fire[] = {0xff9061,0xd52d13,0xfb520b,0xff8310,0xffb320,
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
