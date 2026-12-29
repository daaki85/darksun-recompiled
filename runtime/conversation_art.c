/* The player's RESOURCE.GFF supplies the dialogue slab and FONT 100. */
#include "own_colors.h"
#include "conversation_art.h"
#include "wide.h"
#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int dos_host_path(const char *,char *,size_t,int);

/* A file named by dos_host_path, read whole (SDL_free it). Not SDL_LoadFile: the folders come
 * from the command line, which on Windows is in the system's code page as the game's own file
 * calls (open, fopen) take it, while SDL reads a name as UTF-8. A mod folder whose path has a
 * letter outside ASCII (a user name's) was then found by the game and not by this file: the
 * sequel's shop fell back to its stock window (Daaki's merchant, 6 December). */
static uint8_t *host_load(const char *path,size_t *length)
{
    FILE *f=fopen(path,"rb");
    if(!f) return NULL;
    uint8_t *data=NULL;
    long n=-1;
    if(!fseek(f,0,SEEK_END) && (n=ftell(f))>=0 && !fseek(f,0,SEEK_SET) &&
       (data=SDL_malloc((size_t)n+1)) && fread(data,1,(size_t)n,f)!=(size_t)n){
        SDL_free(data); data=NULL;
    }
    fclose(f);
    if(data){ data[n]=0; *length=(size_t)n; }
    return data;
}

typedef struct {const uint8_t *data; size_t n;} Bytes;
static unsigned u16(const uint8_t *p) {return p[0] | (unsigned)p[1]<<8;}
static uint32_t u32(const uint8_t *p) {return u16(p) | (uint32_t)u16(p+2)<<16;}
static Bytes slice(Bytes b,size_t at,size_t n)
{
    if (!b.data || at>b.n || n>b.n-at) return (Bytes){0};
    return (Bytes){b.data+at,n};
}
static Bytes take(Bytes *b,size_t n)
{
    Bytes v=slice(*b,0,n);
    if(v.data){b->data+=n;b->n-=n;}
    return v;
}
static Bytes entry(Bytes file,const char *type,unsigned id,int allow_ranges)
{
    if(file.n<16 || memcmp(file.data,"GFFI",4)) return (Bytes){0};
    size_t at=u32(file.data+12);
    if(at>file.n || file.n-at<10) return (Bytes){0};
    Bytes dir=slice(file,at+8,file.n-at-8);
    unsigned types=u16(take(&dir,2).data);
    for(unsigned i=0;i<types;i++){
        Bytes h=take(&dir,8);
        if(!h.data) break;
        int match=!memcmp(h.data,type,4);
        unsigned count=u32(h.data+4);
        if(count>>31){
            Bytes range=take(&dir,12);
            if(!range.data) break;
            unsigned runs=u32(range.data+8);
            size_t pos=0;
            for(unsigned j=0;j<runs;j++){
                Bytes r=take(&dir,8);
                if(!r.data) return (Bytes){0};
                unsigned first=u32(r.data),n=u32(r.data+4);
                if(n>file.n/8 || pos>file.n/8-n) return (Bytes){0};
                if(match && allow_ranges && id>=first && id-first<n){
                    Bytes index=entry(file,"GFFI",u32(range.data+4),0);
                    Bytes record=slice(index,4+8*(pos+id-first),8);
                    if(!record.data) return (Bytes){0};
                    return slice(file,u32(record.data),u32(record.data+4));
                }
                pos+=n;
            }
        } else for(unsigned j=0;j<count;j++){
            Bytes r=take(&dir,12);
            if(!r.data) return (Bytes){0};
            if(match && u32(r.data)==id) return slice(file,u32(r.data+4),u32(r.data+8));
        }
    }
    return (Bytes){0};
}

static uint8_t font[16384],slab[320*200];
static unsigned glyph[256],height;
static int ready;
static uint32_t portrait_shadow;
static int decode_image(Bytes b,uint8_t *pixels,unsigned width,unsigned height)
{
    if(b.n<10 || !u16(b.data+4)) return 0;
    unsigned at=u32(b.data+6);
    if(at>b.n || b.n-at<5) return 0;
    Bytes f=slice(b,at,b.n-at);
    if(u16(f.data)!=width || u16(f.data+2)!=height) return 0;
    take(&f,4);
    size_t count=(size_t)width*height;
    if(f.n>=6 && !memcmp(f.data,"\xffPLAN",5)){
        unsigned bits=f.data[5];               /* (BITS a pixel, packed from the top bit: the sequel's
                                                   spell pictures have up to 8, its others 1) */
        if(!bits || bits>8) return 0;
        take(&f,6);
        Bytes palette=take(&f,1u<<bits),packed=take(&f,(count*bits+7)/8);
        if(!packed.data || !palette.data) return 0;
        for(size_t i=0;i<count;i++){
            size_t bit=i*bits;
            unsigned two=(unsigned)packed.data[bit/8]<<8|(bit/8+1<packed.n?packed.data[bit/8+1]:0);
            pixels[i]=palette.data[(two>>(16-bits-bit%8))&((1u<<bits)-1)];
        }
        return 1;
    }
    if(f.n>=6 && !memcmp(f.data,"\xffPLNR",5)){
        unsigned bits=f.data[5];
        if(!bits || bits>8) return 0;
        take(&f,6);
        Bytes colours=take(&f,1u<<bits);
        if(!colours.data) return 0;
        unsigned last=0,used=0,buffer=0,out=0;
        int escape=0;
        while(out<count){
            if(used<bits){
                Bytes byte=take(&f,1); if(!byte.data) return 0;
                buffer=(buffer<<8)|*byte.data;used+=8;
            }
            used-=bits;
            unsigned code=(buffer>>used)&((1u<<bits)-1),run=1;
            if(escape){
                if(code) run=code+2; else last=0;
                escape=0;
            } else if(!code){escape=1;continue;} else last=code;
            if(run>count-out) return 0;
            memset(pixels+out,colours.data[last],run);out+=run;
        }
        return 1;
    }
    while(f.n){
        unsigned y=*take(&f,1).data;
        if(y==255) return 1;
        if(y>=height) return 0;
        int end=0;
        while(!end){
            Bytes h=take(&f,4);if(!h.data) return 0;
            unsigned x=h.data[0];end=h.data[1]&128;
            Bytes row=take(&f,h.data[3]);if(!row.data) return 0;
            while(row.n){
                unsigned op=*take(&row,1).data,n=(op>>1)+1;
                Bytes src=take(&row,(op&1)?1:n);
                if(!src.data || x>width || n>width-x) return 0;
                if(op&1) memset(pixels+y*width+x,*src.data,n);
                else memcpy(pixels+y*width+x,src.data,n);
                x+=n;
            }
        }
    }
    return 0;
}
/* This is the unadorned inventory background. Read the current game's
 * original, since the mod overlays controls on its own copy of this bitmap. */
static uint8_t inventory[320*200];
int inventory_art_load(void)
{
    static int loaded;
    if (!loaded) {
        char path[1200];
        size_t n;
        loaded=-1;
        if (dos_host_path("C:RESOURCE.GFF",path,sizeof path,1)) {
            uint8_t *file=host_load(path,&n);
            if (file && decode_image(entry((Bytes){file,n},"BMP ",13001,1),inventory,320,200))
                loaded=1;
            SDL_free(file);
        }
    }
    return loaded>0;
}

int inventory_background_pixel(unsigned offset,uint8_t colour)
{
    return inventory[offset]==colour;
}

void inventory_frame(uint32_t *dst,const uint32_t *pal)
{
    /* One texture grid under the equipment and the purse. Retain the
     * native outer borders and fold the interior at native pixel scale. */
    for (int y=0;y<226;y++) {
        for (int x=0;x<468;x++) {
            unsigned offset=inventory_stone_offset(x,y);
            uint32_t ink=pal[own_art_ink(inventory,320,200,offset)];
            /* Continue the mottling below the message bar at the same
             * texel size. Sample the transition in this inventory bitmap.
             * Keep the darker relief and the outer edges intact. */
            if (y>=179 && y<218 && x>=48 && x<246 &&
                inventory[offset]==inventory[170*320+112]) {
                int sx=offset%320, sy=126+y-179;
                uint32_t grain=pal[own_art_ink(inventory,320,200,(unsigned)(sy*320+sx))];
                uint32_t base=pal[own_art_ink(inventory,320,200,149*320+112)];
                int edge=x-48;
                if (246-x<edge) edge=246-x;
                if (y-179<edge) edge=y-179;
                if (218-y<edge) edge=218-y;
                if (edge>6) edge=6;
                /* Shift the base colour by the sampled stone's luminance. */
                int delta=((int)((grain>>8)&255)-(int)((base>>8)&255))*edge/12;
                int r=(int)((ink>>16)&255)+delta,g=(int)((ink>>8)&255)+delta,b=(int)(ink&255)+delta;
                ink=0xff000000u|((unsigned)SDL_clamp(r,0,255)<<16)|
                    ((unsigned)SDL_clamp(g,0,255)<<8)|(unsigned)SDL_clamp(b,0,255);
            }
            for (int j=0;j<4;j++) {
                uint32_t *row=dst+(86+y*4+j)*WIDE_OUTPUT_W+22+x*4;
                row[0]=row[1]=row[2]=row[3]=ink;
            }
        }
    }
}
/* The finished inventory uses FONT 100 in both games. Identify the printed
 * heading before moving any fields; a shop shares this window ID. */
static int matches_ink(const uint8_t *live,int ink,int x,int y,const char *text)
{
    for (;*text;text++) {
        unsigned off=glyph[(unsigned char)*text],w=u16(font+off);
        if (!w || x+(int)w>320) return 0;
        for (unsigned j=0;j<6;j++) for (unsigned i=0;i<w;i++)
            if ((live[(y+j)*320+x+i]==ink)!=(font[off+2+(j+2)*w+i]==254)) return 0;
        x+=(int)w;
    }
    return 1;
}

/* DSCLOG prints these abbreviated fields in the game's status rows.
 * Identify only the rows repeated in the wider summary. */
int look_stat_row(const uint8_t *live,int ink,int x,int y,const char *label)
{
    return matches_ink(live,ink,x,y+2,label);
}

int inventory_sheet_ink(const uint8_t *live)
{
    int ink=live[15*320+236];
    return matches_ink(live,ink,236,15,"THAC0")?ink:-1;
}

/* The sheet prints a natural attack on its own line as an angle-bracketed
 * damage roll. Return just the damage glyphs between the two delimiters. */
int inventory_natural_span(const uint8_t *live,int ink,int y,int *start)
{
    if (!matches_ink(live,ink,236,y,"<")) return 0;
    *start=236+u16(font+glyph['<']);
    for (int x=*start+1;x<298;x++)
        if (matches_ink(live,ink,x,y,">")) return x-*start;
    return 0;
}

int inventory_dice_row(const uint8_t *live,int ink,int y)
{
    for (int x=236;x<290;x++)
        if (matches_ink(live,ink,x,y,"D")) {
            for (char digit='1';digit<='9';digit++) {
                char prefix[]={digit,0};
                int left=x-u16(font+glyph[(unsigned)digit]);
                if (left>=236 && matches_ink(live,ink,left,y,prefix)) return 1;
            }
        }
    return 0;
}
/* Horizontal glyph bounds in the player's seven-texel class-button labels. */
typedef struct { unsigned char letter, left, right; unsigned icon; } CaptionCut;
static const CaptionCut cuts[]={
    {'A',19,27,2008},{'B',57,64,2039},{'C',10,16,2002},{'D',10,17,2003},
    {'E',25,32,2002},{'F',10,16,2004},{'G',23,30,2004},{'H',31,39,2004},
    {'I',43,47,2002},{'K',20,28,2038},{'L',17,24,2002},{'M',20,31,2039},
    {'N',39,47,2007},{'O',31,38,2007},{'P',10,17,2007},{'R',34,42,2002},
    {'S',18,24,2007},{'T',40,46,2004},{'U',27,35,2003},{'V',0,9,2046},
    {'W',23,34,2046},{'Y',81,88,2040}
};
typedef struct { unsigned width; uint16_t rows[7]; } CaptionGlyph;
static CaptionGlyph capitals[128];
static void load_capitals(Bytes file)
{
    memset(capitals,0,sizeof capitals);
    /* Original seven-texel punctuation, painted with the same relief as the letters. */
    capitals['?']=(CaptionGlyph){7,{0x3e,0x63,0x60,0x38,0x0c,0x00,0x0c}};
    /* No class button spells a J (the Justifier kit's title): drawn to the stems and curves of I and U. */
    capitals['J']=(CaptionGlyph){6,{0x3c,0x18,0x18,0x18,0x18,0x19,0x0e}};
    for(unsigned i=0;i<sizeof cuts/sizeof cuts[0];i++){
        CaptionCut c=cuts[i];
        Bytes icon=entry(file,"ICON",c.icon,1);
        if(icon.n<10) continue;
        Bytes header=slice(icon,u32(icon.data+6),4);
        if(!header.data) continue;
        unsigned w=u16(header.data);
        uint8_t pixels[256*7]={0};
        if(w<c.right || w>256 || !decode_image(icon,pixels,w,7)) continue;
        CaptionGlyph *g=&capitals[c.letter];
        g->width=c.right-c.left;
        for(unsigned y=0;y<7;y++) for(unsigned x=0;x<g->width;x++)
            if(pixels[y*w+c.left+x]) g->rows[y]|=(uint16_t)(1u<<x);
    }
    /* Nor a Q, an X or a Z (item names: Quarterstaff): Q is the O with a tail,
     * X and Z drawn to the strokes of V and the bars of E. */
    if(capitals['O'].width && capitals['O'].width<14){
        CaptionGlyph q=capitals['O'];
        unsigned w=q.width;
        q.rows[5]|=(uint16_t)(1u<<(w-3));
        q.rows[6]|=(uint16_t)((1u<<(w-2))|(1u<<(w-1))|(1u<<w));
        q.width=w+1;
        capitals['Q']=q;
    }
    capitals['X']=(CaptionGlyph){7,{0x63,0x36,0x1c,0x08,0x1c,0x36,0x63}};
    capitals['Z']=(CaptionGlyph){7,{0x7f,0x60,0x30,0x18,0x0c,0x06,0x7f}};
}
static Bytes frame_size(Bytes image)
{
    Bytes offset=slice(image,6,4);
    return offset.data?slice(image,u32(offset.data),4):(Bytes){0};
}

/* WIND 13500 moves SELL and MORE when the Loader installs small portraits.
 * Take the complete native button faces and frame from the active resources. */
static PanelRect shop_face,shop_sell,shop_more;
int inventory_shop_rects(PanelRect *face,PanelRect *sell,PanelRect *more)
{
    *face=shop_face; *sell=shop_sell; *more=shop_more;
    return face->w && sell->w && more->w;
}

static void load_shop_rects(Bytes file,int sequel)
{
    Bytes window=entry(file,"WIND",13500,1);
    Bytes count=slice(window,243,2);
    if (!count.data) return;
    for (unsigned i=0;i<u16(count.data);i++) {
        Bytes item=slice(window,261+30*i,16);
        if (!item.data) return;
        if (memcmp(item.data+4,"BUTN",4)) continue;
        unsigned id=u32(item.data+8);
        if (id!=13303 && id!=13304) continue;
        /* BUTN's hit box includes two texels beyond the painted icon. */
        Bytes icon=slice(entry(file,"BUTN",id,1),100,4);
        if (!icon.data) continue;
        Bytes size=frame_size(entry(file,"ICON",u32(icon.data),1));
        if (!size.data) continue;
        PanelRect r={u16(item.data+12),u16(item.data+14),u16(size.data),u16(size.data+2)};
        if (r.w<=0 || r.h<=0 || r.x+r.w>320 || r.y+r.h>200) continue;
        if (id==13303) shop_more=r; else shop_sell=r;
    }
    Bytes size=frame_size(entry(file,"BMP ",12000,1));
    if (!size.data) return;
    int small=!sequel || shop_sell.y==59;
    PanelRect r={small?252:238,small?11:6,u16(size.data),u16(size.data+2)};
    if (r.x+r.w<=320 && r.y+r.h<=200) shop_face=r;
}

static uint8_t look_stone[92*77];
static int have_look;
const uint8_t *look_background(void) { return have_look?look_stone:NULL; }

int conversation_art_load(int sequel,int mod)
{
    /* (read again for another game or build than the first look's) */
    static int ready_key=-1;
    int key=(sequel?2:0)|(mod?1:0);
    if(ready && key==ready_key){
        return ready>0;
    }
    ready_key=key;
    shop_face=shop_sell=shop_more=(PanelRect){0};
    ready=-1;
    portrait_shadow=sequel?0xff000000:0xff202038;
    const char *names[]={sequel&&mod?"D:RESOURC2.GFF":"D:RESOURCE.GFF","C:RESOURCE.GFF"};
    for(unsigned i=0;i<2;i++){
        char path[1200];size_t length;
        if(!dos_host_path(names[i],path,sizeof path,1)) continue;
        uint8_t *p=host_load(path,&length);
        if(!p){ fprintf(stderr,"[wide] could not read %s (%s)\n",names[i],path); continue; }
        Bytes file={p,length},face=entry(file,"FONT",100,1);
        int ok=face.n>=776 && face.n<=sizeof font && face.data[2]==9;
        if(ok){
            height=face.data[2];memcpy(font,face.data,face.n);
            for(int j=0;j<256 && ok;j++){
                glyph[j]=u16(font+264+2*j);
                Bytes g=slice(face,glyph[j],2);
                ok=g.data && u16(g.data)<=32 && slice(face,glyph[j]+2,height*u16(g.data)).data;
            }
        }
        memset(slab,0,sizeof slab);
        if(ok && decode_image(entry(file,"BMP ",sequel?12003:3007,1),slab,320,200)){
            have_look=decode_image(entry(file,"BMP ",sequel?15003:3020,1),look_stone,92,77);
            load_capitals(file);
            load_shop_rects(file,sequel);
            ready=1;
            fprintf(stderr,"[wide] interface art from %s\n",names[i]);
        }
        SDL_free(p);
        if(ready>0) break;
    }
    return ready>0;
}

/* Repeat a clean section at whole texels. Each bevel and corner keeps its
 * original thickness; flips alternate at the ends of the texture. */
static int sample(int p,int total,int extent)
{
    const int edge=CONVERSATION_CORNER;
    if(p<edge) return p;
    if(p>=total-edge) return extent-(total-p);
    int span=extent-2*edge,q=(p-edge)%(2*span);
    return edge+(q<span?q:2*span-1-q);
}
static unsigned stone_place(PanelRect r,int x,int y)
{
    int sx=319-sample((r.w-1-x)/5,(r.w+4)/5,320);
    int sy=sample(y/5,(r.h+4)/5,58);
    return (unsigned)(sy*320+sx);
}
unsigned conversation_stone_pixel(PanelRect r,int x,int y) { return slab[stone_place(r,x,y)]; }

void conversation_slab(uint32_t *dst,const uint32_t *pal,PanelRect r,int controls)
{
    for(int y=0;y<r.h;y++){
        for(int x=0;x<r.w;x++){
            /* Leave the arrow controls live inside the bevel. The cap uses
             * the original stone, including its transparent corner pixels. */
            if(controls && x>=r.w-CONVERSATION_CONTROLS_WIDTH && x<r.w-20 &&
               y>=20 && y<r.h-20) continue;
            unsigned at=stone_place(r,x,y);
            if(slab[at]) dst[(r.y+y)*WIDE_OUTPUT_W+r.x+x]=pal[own_art_ink(slab,320,200,at)];
        }
    }
}
/* Match the six native sheet scanlines, omitting the font's baked shadow.
 * The sheet compositor supplies the same shadow to every field. */
void inventory_field_text(uint8_t rows[6][320],int x,const char *text)
{
    for (const unsigned char *p=(const unsigned char *)text;*p;p++) {
        unsigned w=u16(font+glyph[*p]);
        if (x<0 || x>=320 || w>(unsigned)(320-x)) return;
        for (unsigned y=0;y<6 && y+2<height;y++)
            for (unsigned k=0;k<w;k++)
                if (font[glyph[*p]+2+(y+2)*w+k]==254) rows[y][x+k]=1;
        x+=(int)w;
    }
}

int conversation_line_width(const char *text,int scale)
{
    int width=0;
    for (const unsigned char *p=(const unsigned char *)text;*p;p++)
        width+=scale*(int)u16(font+glyph[*p]);
    return width;
}

/* A portrait caption's shadow extends one texel right, down and diagonally.
 * Paint its expanded mask first, then the original foreground mask. */
void inventory_ink_texel(uint32_t *dst,int x,int y,int scale,int shadow,uint32_t ink)
{
    int size=shadow?2*scale:scale;
    for (int j=0;j<size && y+j<WIDE_OUTPUT_H;j++)
        for (int k=0;k<size && x+k<WIDE_OUTPUT_W;k++)
            dst[(y+j)*WIDE_OUTPUT_W+x+k]=shadow?portrait_shadow:ink;
}

static void sheet_glyph(uint32_t *dst,int x,int y,unsigned ch,int scale,uint32_t ink)
{
    const uint8_t *g=font+glyph[ch];
    unsigned w=u16(g);
    for (int shadow=1;shadow>=0;shadow--)
        for (unsigned j=0;j<height;j++) for (unsigned k=0;k<w;k++) {
            if (g[2+j*w+k]!=254) continue;
            inventory_ink_texel(dst,x+(int)k*scale,y+(int)j*scale,scale,shadow,ink);
        }
}

void conversation_line(uint32_t *dst,int x,int y,const char *text,int scale,uint32_t ink)
{
    if (x<0 || y<0 || x+conversation_line_width(text,scale)>WIDE_OUTPUT_W ||
        y+(int)height*scale>WIDE_OUTPUT_H) return;
    for (const unsigned char *p=(const unsigned char *)text;*p;p++) {
        sheet_glyph(dst,x,y,*p,scale,ink);
        x+=scale*(int)u16(font+glyph[*p]);
    }
}

/* Preserve the regular glyphs and both damage rolls. Tighten the advance
 * only on pairs that would otherwise reach the APR column. */
void inventory_damage_line(uint32_t *dst,int x,int y,int width,const char *text,uint32_t ink)
{
    int count=(int)strlen(text);
    if (!count) return;
    int scale=4,tracking=0;
    for (;scale>0;scale--) {
        int excess=conversation_line_width(text,scale)-width;
        if (excess<=0) { tracking=0; break; }
        if (count>1 && excess<=2*(count-1)) {
            tracking=(excess+count-2)/(count-1);
            break;
        }
    }
    if (!scale) return;
    for (const unsigned char *p=(const unsigned char *)text;*p;p++) {
        sheet_glyph(dst,x,y,*p,scale,ink);
        x+=scale*(int)u16(font+glyph[*p])-tracking;
    }
}

static int wrapped_text(uint32_t *dst,PanelRect r,const char *text,uint32_t ink,int scale,int sheet)
{
    if (r.x < 0 || r.y < 0 || r.w <= 0 || r.h <= 0 ||
        r.w > WIDE_OUTPUT_W-r.x || r.h > WIDE_OUTPUT_H-r.y) return 0;
    const unsigned char *s=(const unsigned char *)text;
    int x=0,y=0,wrapped=0,pitch=(sheet==2?7:sheet<0?8:9)*scale;   /* (ink alone: no shadow row) */
    for(;*s;s++){
        unsigned w=u16(font+glyph[*s]);
        if(*s=='\r' || *s=='\n'){if(*s=='\r' && s[1]=='\n')s++;x=0;y+=pitch;wrapped=0;continue;}
        if(*s==' ' && wrapped && !x) continue;   /* (no space to begin a wrapped line) */
        if(*s!=' ' && x && s[-1]==' '){
            int width=0;
            for(const unsigned char *t=s;*t>32;t++) width+=scale*u16(font+glyph[*t]);
            if(x+width>r.w){x=0;y+=pitch;wrapped=1;}
        }
        if(x+(int)w*scale>r.w){x=0;y+=pitch;wrapped=1;if(*s==' ')continue;}
        if(y+pitch>r.h) return 0;
        if(dst && sheet>0) sheet_glyph(dst,r.x+x,r.y+y,*s,scale,ink);
        else if(dst) for(unsigned j=0;j<height;j++) for(unsigned k=0;k<w;k++){
            unsigned dot=font[glyph[*s]+2+j*w+k];
            if(dot!=254 && (dot!=20 || sheet<0))continue;   /* (sheet -1: ink alone) */
            for(int dy=0;dy<scale;dy++) for(int dx=0;dx<scale;dx++)
                dst[(r.y+y+j*scale+dy)*WIDE_OUTPUT_W+r.x+x+k*scale+dx]=dot==254?ink:0xff282330;
        }
        x+=scale*w;
        if(x)wrapped=0;
    }
    return 1;
}

/* Look uses seven-pixel rows, with the same glyphs as the inventory. */
int look_status_text(uint32_t *dst,PanelRect r,const char *text,uint32_t ink,int scale)
{
    return wrapped_text(dst,r,text,ink,scale,2);
}

int inventory_text_scaled(uint32_t *dst,PanelRect r,const char *text,uint32_t ink,int scale)
{
    return wrapped_text(dst,r,text,ink,scale,1);
}

static unsigned caption_upper(unsigned ch)
{
    return ch>='a' && ch<='z' ? ch-'a'+'A' : ch;
}

int parchment_text(uint32_t *dst,PanelRect r,const char *text,uint32_t ink,int scale)
{
    return wrapped_text(dst,r,text,ink,scale,-1);
}

/* The class-button capitals in one ink, as the creation board prints its
 * labels on parchment, GAP pixels apart (SCALE as the board has them); other
 * letters in the game font. Returns the width. */
int parchment_capitals(uint32_t *dst,int x,int y,const char *text,int scale,int gap,uint32_t ink)
{
    int start=x;
    for(const unsigned char *p=(const unsigned char *)text;*p;p++){
        unsigned ch=caption_upper(*p);
        CaptionGlyph g=capitals[ch<128?ch:0];
        if(ch==' '){x+=4*scale;continue;}
        if(ch=='+' && !g.width){   /* (a plus as a carved cross: the small font's, stretched, looks like a diamond) */
            if(dst) for(int r=0;r<7*scale;r++) for(int c=0;c<6*scale;c++){
                int tr=r/scale, tc=c/scale;
                if((tc>=2 && tc<=3 && tr>=1) || (tr>=3 && tr<=4))
                    dst[(y+r)*WIDE_OUTPUT_W+x+c]=ink;
            }
            x+=6*scale+gap;
            continue;
        }
        if(!g.width){
            /* (a letter the carvings lack, such as a plus's digits, from the
             * small font, its ink stretched to the carved capitals' 7 rows so
             * it stands as tall as they do) */
            unsigned w=u16(font+glyph[ch]),first=height,last=0;
            for(unsigned j=0;j<height;j++) for(unsigned k=0;k<w;k++)
                if(font[glyph[ch]+2+j*w+k]==254){ if(j<first) first=j; last=j; }
            if(!((ch>='0' && ch<='9') || ch=='+')){ first=2; last=8<height?8:height-1; }   /* ('-' and '/' as they were) */
            /* (and as heavy: a digit's or a plus's strokes a texel wider, as the carvings' are) */
            int bold=(ch>='0' && ch<='9') || ch=='+';
            if(dst && first<=last) for(int r=0;r<7*scale;r++){
                unsigned j=first+(unsigned)(r*(int)(last-first+1)/(7*scale));
                for(unsigned k=0;k<w;k++)
                    if(font[glyph[ch]+2+j*w+k]==254)
                        for(int dx=0;dx<scale*(1+bold);dx++)
                            dst[(y+r)*WIDE_OUTPUT_W+x+(int)k*scale+dx]=ink;
            }
            x+=scale*((int)w+bold);
            continue;
        }
        if(dst) for(unsigned j=0;j<7;j++) for(unsigned k=0;k<g.width;k++)
            if(g.rows[j]&(1u<<k))
                for(int dy=0;dy<scale;dy++) for(int dx=0;dx<scale;dx++)
                    dst[(y+(int)j*scale+dy)*WIDE_OUTPUT_W+x+(int)k*scale+dx]=ink;
        x+=scale*(int)g.width+gap;
    }
    return x-start;
}

/* The creation board's own art from the resources the game draws it from
 * (Ravager's Obsidian build: its RESOURC2.GFF): the stone (BMP 13001, the
 * board behind the parchment) and a blank burned parchment (BMP 13005). */
int creation_art_load(int sequel,int mod,uint8_t stone[320*200],uint8_t patch[90*125])
{
    static int loaded,loaded_key=-1;
    static uint8_t s[320*200],c[90*125];
    int key=(sequel?2:0)|(mod?1:0);
    if (key!=loaded_key) { loaded=0; loaded_key=key; }
    if (!loaded) {
        const char *names[]={sequel&&mod?"D:RESOURC2.GFF":"D:RESOURCE.GFF","C:RESOURCE.GFF"};
        loaded=-1;
        for (unsigned i=0;i<2 && loaded<0;i++) {
            char path[1200];
            size_t n;
            if (!dos_host_path(names[i],path,sizeof path,1)) continue;
            uint8_t *file=host_load(path,&n);
            Bytes b={file,n};
            if (file && decode_image(entry(b,"BMP ",13001,1),s,320,200) &&
                decode_image(entry(b,"BMP ",13005,1),c,90,125)) loaded=1;
            SDL_free(file);
        }
    }
    if (loaded>0 && stone) { memcpy(stone,s,sizeof s); memcpy(patch,c,sizeof c); }   /* (NULL: only whether they load) */
    return loaded>0;
}

int conversation_text_sized(uint32_t *dst,PanelRect r,const char *text,uint32_t ink,int scale)
{
    return wrapped_text(dst,r,text,ink,scale,0);
}

int conversation_text(uint32_t *dst,PanelRect r,const char *text,uint32_t ink)
{
    return conversation_text_sized(dst,r,text,ink,r.h<45?4:5);
}

void conversation_heading(uint32_t *dst,PanelRect r,const char *text,uint32_t ink,int inventory)
{
    if(r.x<0 || r.y<0 || r.w<1 || r.h<44 ||
       r.w>WIDE_OUTPUT_W-r.x || r.h>WIDE_OUTPUT_H-r.y) return;
    /* Unusually long guest prompts may fit only in the regular game font. */
    int width=0;
    for(const unsigned char *p=(const unsigned char *)text;*p;p++){
        unsigned ch=caption_upper(*p);
        unsigned w=capitals[ch<128?ch:0].width;
        if(ch==' ') width+=20;
        else if(w) width+=5*((int)w+1);
        else width+=4*(int)u16(font+glyph[ch])+5;
        if(width>r.w){
            conversation_text(dst,r,text,ink);
            return;
        }
    }
    int x=0;
    for(const unsigned char *p=(const unsigned char *)text;*p;p++){
        unsigned ch=caption_upper(*p);
        if(ch==' '){x+=20;continue;}
        CaptionGlyph g=capitals[ch<128?ch:0];
        if(!g.width){
            char letter[2]={(char)ch,0};
            int w=(int)u16(font+glyph[ch])*4;
            conversation_text(dst,(PanelRect){r.x+x,r.y,r.w-x,44},letter,ink);
            x+=w+5;
            continue;
        }
        for(int shadow=1;shadow>=0;shadow--)
            for(unsigned y=0;y<7;y++) for(unsigned k=0;k<g.width;k++){
                if(!(g.rows[y]&(1u<<k))) continue;
                if (inventory) {
                    inventory_ink_texel(dst,r.x+x+5*(int)k,r.y+5*(int)y,5,shadow,0xffdad5cf);
                    continue;
                }
                for(int dy=0;dy<5;dy++) for(int dx=0;dx<5;dx++)
                    dst[(r.y+5*(y+shadow)+dy)*WIDE_OUTPUT_W+r.x+x+5*(k+shadow)+dx]
                        =shadow?0xff26212e:0xffdad5cf;
            }
        x+=5*(g.width+1);
    }
}

/* An ICON of the game's resources (the mod's copy first) as palette indexes, 0 clear: its size in
 * *W, *H (at most MAX pixels). The file is read once a game and kept. */
/* The creation screen's files: the game's (or the mod's) D: copy first, then C:'s */
static Bytes *creation_files(int sequel,int mod)
{
    static uint8_t *files[2];
    static size_t lengths[2];
    static Bytes out[2];
    static int key=-1;
    int k=(sequel?2:0)|(mod?1:0);
    if(k!=key){
        for(int i=0;i<2;i++){ SDL_free(files[i]); files[i]=NULL; lengths[i]=0; }
        key=k;
        const char *names[]={sequel&&mod?"D:RESOURC2.GFF":"D:RESOURCE.GFF","C:RESOURCE.GFF"};
        for(int i=0;i<2;i++){
            char path[1200];
            if(dos_host_path(names[i],path,sizeof path,1)) files[i]=host_load(path,&lengths[i]);
            out[i]=(Bytes){files[i],files[i]?lengths[i]:0};
        }
    }
    return out;
}

int creation_icon(int sequel,int mod,unsigned id,uint8_t *pixels,unsigned max,unsigned *w,unsigned *h)
{
    Bytes *files=creation_files(sequel,mod);
    for(int i=0;i<2;i++){
        if(!files[i].data) continue;
        Bytes icon=entry(files[i],"ICON",id,1),size=frame_size(icon);
        if(!size.data) continue;
        unsigned iw=u16(size.data),ih=u16(size.data+2);
        if(!iw || !ih || iw*ih>max) continue;
        memset(pixels,0,iw*ih);
        if(!decode_image(icon,pixels,iw,ih)) continue;
        *w=iw; *h=ih;
        return 1;
    }
    return 0;
}
