/* The player's RESOURCE.GFF supplies the dialogue slab and FONT 100. */
#include "conversation_art.h"
#include "wide.h"
#include <SDL.h>
#include <stdlib.h>
#include <string.h>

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
static int decode_slab(Bytes b)
{
    if(b.n<10 || !u16(b.data+4)) return 0;
    unsigned at=u32(b.data+6);
    if(at>b.n || b.n-at<5) return 0;
    Bytes f=slice(b,at,b.n-at);
    if(u16(f.data)!=320 || u16(f.data+2)!=200) return 0;
    take(&f,4);
    if(f.n>=6 && !memcmp(f.data,"\xffPLNR",5)){
        unsigned bits=f.data[5];
        if(!bits || bits>8) return 0;
        take(&f,6);
        Bytes colours=take(&f,1u<<bits);
        if(!colours.data) return 0;
        unsigned last=0,used=0,buffer=0,out=0;
        int escape=0;
        while(out<sizeof slab){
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
            if(run>sizeof slab-out) return 0;
            memset(slab+out,colours.data[last],run);out+=run;
        }
        return 1;
    }
    while(f.n){
        unsigned y=*take(&f,1).data;
        if(y==255) return 1;
        if(y>=200) return 0;
        int end=0;
        while(!end){
            Bytes h=take(&f,4);if(!h.data) return 0;
            unsigned x=h.data[0];end=h.data[1]&128;
            Bytes row=take(&f,h.data[3]);if(!row.data) return 0;
            while(row.n){
                unsigned op=*take(&row,1).data,n=(op>>1)+1;
                Bytes src=take(&row,(op&1)?1:n);
                if(!src.data || n>320-x) return 0;
                if(op&1) memset(slab+y*320+x,*src.data,n);
                else memcpy(slab+y*320+x,src.data,n);
                x+=n;
            }
        }
    }
    return 0;
}
extern int dos_host_path(const char *,char *,size_t,int);
int conversation_art_load(int sequel,int mod)
{
    if(ready) return ready>0;
    ready=-1;
    const char *names[]={sequel&&mod?"D:RESOURC2.GFF":"D:RESOURCE.GFF","C:RESOURCE.GFF"};
    for(unsigned i=0;i<2;i++){
        char path[1200];size_t length;
        if(!dos_host_path(names[i],path,sizeof path,1)) continue;
        uint8_t *p=SDL_LoadFile(path,&length);
        if(!p) continue;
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
        if(ok && decode_slab(entry(file,"BMP ",sequel?12003:3007,1))) ready=1;
        SDL_free(p);
        if(ready>0) break;
    }
    return ready>0;
}

/* Repeat a clean section at whole texels. Each bevel and corner keeps its
 * original thickness; flips alternate at the ends of the texture. */
static int sample(int p,int total,int extent)
{
    const int edge=4;
    if(p<edge) return p;
    if(p>=total-edge) return extent-(total-p);
    int span=extent-2*edge,q=(p-edge)%(2*span);
    return edge+(q<span?q:2*span-1-q);
}
unsigned conversation_stone_pixel(PanelRect r,int x,int y)
{
    int sx=319-sample((r.w-1-x)/5,(r.w+4)/5,320);
    int sy=sample(y/5,(r.h+4)/5,58);
    return slab[sy*320+sx];
}

void conversation_slab(uint32_t *dst,const uint32_t *pal,PanelRect r)
{
    for(int y=0;y<r.h;y++){
        for(int x=0;x<r.w;x++){
            /* Leave the arrow controls live inside the bevel. The cap uses
             * the original stone, including its transparent corner pixels. */
            if(x>=r.w-CONVERSATION_CONTROLS_WIDTH && x<r.w-20 &&
               y>=20 && y<r.h-20) continue;
            unsigned index=conversation_stone_pixel(r,x,y);
            if(index) dst[(r.y+y)*WIDE_OUTPUT_W+r.x+x]=pal[index];
        }
    }
}
int conversation_text(uint32_t *dst,PanelRect r,const char *text,uint32_t ink)
{
    if (r.x < 0 || r.y < 0 || r.w <= 0 || r.h <= 0 ||
        r.w > WIDE_OUTPUT_W-r.x || r.h > WIDE_OUTPUT_H-r.y) return 0;
    const unsigned char *s=(const unsigned char *)text;
    int x=0,y=0,scale=r.h<45?4:5;
    for(;*s;s++){
        unsigned w=u16(font+glyph[*s]);
        if(*s=='\r' || *s=='\n'){if(*s=='\r' && s[1]=='\n')s++;x=0;y+=9*scale;continue;}
        if(*s!=' ' && x && s[-1]==' '){
            int width=0;
            for(const unsigned char *t=s;*t>32;t++) width+=scale*u16(font+glyph[*t]);
            if(x+width>r.w){x=0;y+=9*scale;}
        }
        if(x+(int)w*scale>r.w){x=0;y+=9*scale;}
        if(y+9*scale>r.h) return 0;
        if(dst) for(unsigned j=0;j<height;j++) for(unsigned k=0;k<w;k++){
            unsigned dot=font[glyph[*s]+2+j*w+k];
            if(dot!=254 && dot!=20)continue;
            for(int dy=0;dy<scale;dy++) for(int dx=0;dx<scale;dx++)
                dst[(r.y+y+j*scale+dy)*WIDE_OUTPUT_W+r.x+x+k*scale+dx]=dot==254?ink:0xff282330;
        }
        x+=scale*w;
    }
    return 1;
}
