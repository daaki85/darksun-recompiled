#include "wide.h"
#include "wide_layout.h"
#include <string.h>

#include "font8x16.h"
#include "panel_serif.h"
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

enum { LINE_BYTES=256 };
typedef struct { int x,y; char s[LINE_BYTES]; } TextRow;
static TextRow attributes[52], details[32];
static unsigned nattrs, ndetails;
static char speech_text[2048], choices[9][512];
static unsigned nchoices;
static int fresh_choices=1, fresh_speech=1, have_reply_title, pixel_font=-1;

typedef struct { unsigned id; PanelRect box; } Window;
static PanelLayout layout;
static unsigned top_id;
static uint8_t inventory[64000];
static int have_inventory;
static unsigned reply_scroll;

static int get_window(CPU *cpu, unsigned ptr, Window *w, unsigned *next)
{
    unsigned at = (ptr >> 16)*16 + (ptr & 65535);
    if (!ptr || at + 0xf2 > 0xa0000 || (ptr & 65535) > 0xff0e) return 0;
    unsigned seg=ptr>>16, off=ptr&65535;
    w->id=mem_read16(cpu,seg,off+8);
    w->box=(PanelRect){(int16_t)mem_read16(cpu,seg,off+0x96),
                       (int16_t)mem_read16(cpu,seg,off+0x98),
                       mem_read16(cpu,seg,off+0xbe),mem_read16(cpu,seg,off+0xc0)};
    *next=mem_read32(cpu,seg,off+0xee);
    return w->box.x>=0 && w->box.y>=0 && w->box.w>0 && w->box.h>0 &&
           w->box.x+w->box.w<=320 && w->box.y+w->box.h<=200;
}

static void region(PanelRect guest, PanelRect display)
{
    layout.regions[layout.count++]=(PanelRegion){guest,display};
}

static void equipment(void)
{
    region((PanelRect){0,0,232,200},(PanelRect){64,40,1160,1000});
    region((PanelRect){232,0,88,180},(PanelRect){1320,40,440,900});
    region((PanelRect){232,180,88,20},(PanelRect){1224,940,440,100});
}

static int speaker(unsigned id) { return id==3007 || id==12500; }
static int replies(unsigned id) { return id==3008 || id==12501; }

/* Read the activation list maintained by the window-open/close services. A
 * menu above a known parent must get stock routing. Window extents can change
 * while a conversation is open, so read them with the identities. */
void wide_screens_read(CPU *cpu, unsigned ds, int ravager, int screen)
{
    unsigned previous=top_id;
    top_id=layout.count=0;
    if (screen!=2) { have_inventory=0; nattrs=ndetails=0; return; }
    unsigned head=ravager?0xa105:0xa12f, ptr=mem_read32(cpu,ds,head);
    unsigned n=mem_read16(cpu,ds,head-2);
    Window w={0},parent={0};
    if (n<1 || n>64 || !get_window(cpu,ptr,&w,&ptr)) return;
    if (n>1 && !get_window(cpu,ptr,&parent,&ptr)) return;
    if (w.id==13500) {
        if (previous==15502 || previous==15503) ndetails=0;
        equipment();
    } else if ((w.id==15502 || w.id==15503) && parent.id==13500) {
        region(w.box,(PanelRect){1280,84,w.box.w*5,w.box.h*5});
        if (w.box.w*5>640 || w.box.h*5>996) {layout.count=0; return;}
        if (previous!=13500 && previous!=w.id) have_inventory=0;
        region((PanelRect){0,0,232,200},(PanelRect){64,40,1160,1000});
    } else if (speaker(w.id) || (replies(w.id) && speaker(parent.id))) {
        if (replies(w.id)) region(w.box,(PanelRect){50,1080-w.box.h*5-36,1820,w.box.h*5});
        PanelRect speech=speaker(w.id)?w.box:parent.box;
        reply_scroll=mem_read8(cpu,ds,ravager?0x6321:0x5502);
        int portrait=w.id==3007 || parent.id==3007?56:72;
        if (speech.w<=portrait+20) { layout.count=0;return; }
        if (portrait) region((PanelRect){speech.x,speech.y,portrait,speech.h},
                             (PanelRect){50,36,portrait*5,speech.h*5});
        speech.x+=portrait;
        speech.w-=portrait;
        region(speech,(PanelRect){50+portrait*5,36,1820-portrait*5,speech.h*5});
    } else { have_inventory=0; nattrs=ndetails=0; return; }
    top_id=w.id;
}

int wide_screen_open(void) { return layout.count!=0; }
int wide_screen_hit(int x,int y,int *gx,int *gy)
{
    return panel_hit(&layout,x,y,gx,gy);
}

static void host_text(uint32_t *dst);

void wide_screen_draw(uint32_t *dst,const uint32_t *palette,const uint8_t *live)
{
    if (top_id==13500) { memcpy(inventory,live,sizeof inventory); have_inventory=1; }
    for (unsigned i=layout.count; i>0; i--) {
        PanelRegion r=layout.regions[i-1];
        const uint8_t *src=live;
        if ((top_id==15502 || top_id==15503) && i>1) {
            if (!have_inventory) continue;
            src=inventory;
        }
        for (int row=0; row<r.display.h; row++) {
            int gy=r.guest.y+row*r.guest.h/r.display.h;
            uint32_t *out=dst+(r.display.y+row)*WIDE_OUTPUT_W+r.display.x;
            for (int col=0; col<r.display.w; col++)
                out[col]=palette[src[gy*320+r.guest.x+col*r.guest.w/r.display.w]];
        }
    }
    host_text(dst);
}

static const char *guest_string(CPU *c, unsigned ptr, size_t *length)
{
    unsigned at=(ptr>>16)*16+(ptr&65535);
    if (!ptr || at>=MEM_SIZE) return NULL;
    size_t room=MEM_SIZE-at;
    if (room>0x10000-(ptr&65535)) room=0x10000-(ptr&65535);
    if (room>2048) room=2048;
    const char *s=(const char *)c->mem+at;
    const char *end=memchr(s,0,room);
    if (!end) return NULL;
    *length=(size_t)(end-s);
    return s;
}

static void copy_line(char *dest,size_t cap,const char *src,size_t len)
{
    if (len>=cap) len=cap-1;
    memcpy(dest,src,len);
    while (len && (dest[len-1]=='\r' || dest[len-1]=='\n')) len--;
    dest[len]=0;
}

static void remember(TextRow *rows,unsigned *n,unsigned cap,int x,int y,const char *s)
{
    unsigned i=0;
    while (i<*n && (rows[i].x!=x || rows[i].y!=y)) i++;
    if (i==cap) return;
    if (i==*n) (*n)++;
    rows[i].x=x; rows[i].y=y;
    copy_line(rows[i].s,sizeof rows[i].s,s,strlen(s));
}

/* The window printer consumes 16-bit varargs. Read only the forms used by
 * screen text. A record with an unfamiliar directive stays on the native card. */
static int window_line(CPU *c,char out[LINE_BYTES])
{
    size_t len=0,n=0;
    const char *fmt=guest_string(c,mem_read32(c,c->ss,c->sp+12),&len);
    unsigned arg=c->sp+16;
    if (!fmt) return 0;
    for (size_t i=0;i<len;i++) {
        if (fmt[i]!='%') {
            if (n+1>=LINE_BYTES) return 0;
            out[n++]=fmt[i]; continue;
        }
        if (++i==len || arg>65531) return 0;
        unsigned v=mem_read16(c,c->ss,arg);
        if (fmt[i]=='C') {arg+=4;continue;}
        const char *part; size_t bytes; char number[24];
        if (fmt[i]=='s') {
            part=guest_string(c,mem_read32(c,c->ss,arg),&bytes);
            if (!part) return 0;
            arg+=4;
        } else {
            switch (fmt[i]) {
            case 'd': snprintf(number,sizeof number,"%d",(int16_t)v); break;
            case 'u': snprintf(number,sizeof number,"%u",v); break;
            case 'c': number[0]=(char)v; number[1]=0; break;
            default: return 0;
            }
            part=number; bytes=strlen(part); arg+=2;
        }
        if (bytes>=LINE_BYTES-n) return 0;
        memcpy(out+n,part,bytes); n+=bytes;
    }
    out[n]=0; return 1;
}

void wide_screen_text(CPU *c,int kind)
{
    if (kind==2) {
        unsigned op=mem_read16(c,c->ss,c->sp+4);
        if (op==1 || op==4) {
            speech_text[0]=0;
            nchoices=0;
            fresh_choices=fresh_speech=1;
            have_reply_title=0;
            return;
        }
        if (op==3) {fresh_choices=fresh_speech=1;return;}
        if (op!=2 && op!=0) return;
        size_t len;
        const char *s=guest_string(c,mem_read32(c,c->ss,c->sp+6),&len);
        if (!s) return;
        if (op==2) {
            if (!strcmp(s,"END") || !strcmp(s,"MORE") || !strcmp(s,"CLOSE")) {
                fresh_speech=1;
                return;
            }
            size_t used=fresh_speech?0:strlen(speech_text);
            copy_line(speech_text+used,sizeof speech_text-used,s,len);
            fresh_speech=0;
            return;
        }
        if (fresh_choices) {nchoices=0;fresh_choices=0;have_reply_title=0;}
        if (!have_reply_title) {have_reply_title=1;return;}
        if (nchoices<9) {copy_line(choices[nchoices],sizeof choices[0],s,len);nchoices++;}
        return;
    }
    unsigned ptr=mem_read32(c,c->ss,c->sp+4),next;
    Window w;
    if (!get_window(c,ptr,&w,&next)) return;
    int x=mem_read16(c,c->ss,c->sp+8),y=mem_read16(c,c->ss,c->sp+10);
    char line[LINE_BYTES];
    if (w.id==13500 && x>=232 && y>=50 && y<180 && window_line(c,line)) {
        if (x==236 && y==53) nattrs=0;
        remember(attributes,&nattrs,52,x,y,line);
    } else if ((w.id==15502 || w.id==15503) && window_line(c,line)) {
        if ((x==13 && (y==28 || y==11)) || (ndetails && y<details[ndetails-1].y && x==details[ndetails-1].x))
            ndetails=0;
        remember(details,&ndetails,32,x,y,line);
    }
}

static void fill(uint32_t *dst,PanelRect r,unsigned colour)
{
    for (int y=r.y;y<r.y+r.h;y++) for (int x=r.x;x<r.x+r.w;x++) dst[y*WIDE_OUTPUT_W+x]=colour;
}

static int advance(unsigned ch) { return pixel_font?16:serif_advance[ch-32]; }

static void glyph(uint32_t *dst,int x,int y,unsigned ch)
{
    static const uint32_t ink[]={0xff302c33,0xff726955,0xffb4a67e,0xfff6e3aa};
    int width=pixel_font?16:32;
    for (int j=0;j<32;j++) for (int i=0;i<width;i++) {
        unsigned a=pixel_font?((FONT8X16[ch][j/2] & (128>>(i/2)))?3:0):
                    (serif_glyphs[ch-32][8*j+i/4]>>(6-(i%4)*2))&3;
        if (a) dst[(y+j)*WIDE_OUTPUT_W+x+i]=ink[a];
    }
}

static int paragraph(uint32_t *dst,PanelRect r,int y,const char *str)
{
    int x=r.x+16;
    const unsigned char *s=(const unsigned char *)str;
    while (*s && y+32<=r.y+r.h) {
        if (*s=='\r' || *s=='\n') {if (*s=='\r' && s[1]=='\n') s++; s++; x=r.x+16;y+=32;continue;}
        if (*s<32) {s++;continue;}
        if (x>r.x+16 && *s!=' ' && (s==(const unsigned char *)str || s[-1]==' ')) {
            int word=0;
            for (const unsigned char *p=s;*p>32;p++) word+=advance(*p);
            if (x+word>r.x+r.w-16) {x=r.x+16;y+=32;continue;}
        }
        if (x+32>r.x+r.w) {x=r.x+16;y+=32;continue;}
        glyph(dst,x,y,*s); x+=advance(*s++);
    }
    return y+36;
}

static void host_text(uint32_t *dst)
{
    if (pixel_font<0) {
        const char *setting=getenv("DS_PANEL_FONT");
        pixel_font=setting && !strcmp(setting,"pixel");
    }
    unsigned bg=0xff302c33;
    if (top_id==13500 && nattrs) {
        /* Keep native controls and the upper decoration. Replace the attributes
         * only after their first row was printed for this inventory. */
        PanelRect r={1250,293,620,647};
        fill(dst,r,bg);
        int y=paragraph(dst,r,r.y+14,"Attributes")+12;
        for (unsigned i=0;i<nattrs;i++) {
            TextRow *row=&attributes[i];
            if (row->x!=236) continue;
            if (row->y==120) y=paragraph(dst,r,y+12,"Weapon damage")+8;
            char line[2*LINE_BYTES+4];
            snprintf(line,sizeof line,"%s",row->s);
            if (row->y<113) {
                for (unsigned j=0;j<nattrs;j++) if (attributes[j].y==row->y && attributes[j].x>236)
                    snprintf(line,sizeof line,"%s  %s",row->s,attributes[j].s);
            } else if (row->y>=120 && i+1<nattrs && attributes[i+1].x==236 &&
                       isdigit((unsigned char)attributes[i+1].s[0]) && !isdigit((unsigned char)row->s[0])) {
                snprintf(line,sizeof line,"%s   %s",row->s,attributes[++i].s);
            }
            y=paragraph(dst,r,y,line);
        }
    } else if ((top_id==15502 || top_id==15503) && ndetails) {
        /* Leave the native item action buttons at the top of the dock. */
        PanelRect box=layout.regions[0].display;
        /* Preserve the native icon, price and actions. Cover just the native
         * text rows and set the same lines in the dock below. */
        if (top_id==15502 && box.h>=315 && box.w>=510) {
            PanelRect body={box.x+56,box.y+132,box.w-115,112};
            fill(dst,body,bg);
        }
        PanelRect r={1250,box.y+box.h+12,620,1010-(box.y+box.h+12)};
        fill(dst,r,bg);
        int y=r.y+16;
        for (unsigned i=0;i<ndetails;i++) y=paragraph(dst,r,y,details[i].s);
    } else if (speaker(top_id) || replies(top_id)) {
        PanelRect r=layout.regions[layout.count-1].display;
        if (*speech_text) {
            r.w-=92; /* Keep the guest's scroll and advance controls on the right. */
            r.h=r.h<225?r.h:225;
            fill(dst,r,bg);paragraph(dst,r,r.y+20,speech_text);
        }
        if (replies(top_id) && nchoices) {
            PanelRegion menu=layout.regions[0];
            /* Preserve the title and the guest's selectable row boundaries. */
            for (unsigned i=0;i<5 && i+reply_scroll<nchoices;i++) {
                int gy=13+(int)i*8;
                if (gy+7>menu.guest.h) break;
                PanelRect row={menu.display.x+18,menu.display.y+gy*5,menu.display.w-112,40};
                fill(dst,row,bg);
                char label[544];snprintf(label,sizeof label,"%u   %s",i+1,choices[reply_scroll+i]);
                paragraph(dst,row,row.y,label);
            }
        }
    }
}
