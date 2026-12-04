#include "wide.h"
#include "wide_layout.h"
#include <string.h>

#include "conversation_art.h"
#include <stdio.h>
static char speech_text[2048], choices[5][52], reply_title[52];
static unsigned nchoices;
static int fresh_speech=1;
typedef struct { unsigned id; PanelRect box; } Window;
static PanelLayout layout;
static unsigned top_id;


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

static int speaker(unsigned id) { return id==3007 || id==12500; }
static int replies(unsigned id) { return id==3008 || id==12501; }

static void read_menu_line(CPU *cpu,unsigned ds,unsigned at,char out[52])
{
    unsigned used=0;
    for (unsigned i=0;i<51;i++) {
        char ch=(char)mem_read8(cpu,ds,at+i);
        if (!ch) break;
        if (!used && (ch==' ' || ch=='\t')) continue;
        out[used++]=ch;
    }
    out[used]=0;
}

/* Read the activation list maintained by the window-open/close services. A
 * menu above a known parent must get stock routing. Window extents can change
 * while a conversation is open, so read them with the identities. */
void wide_screens_read(CPU *cpu, unsigned ds, int ravager, int screen)
{
    top_id=layout.count=0;
    if (screen!=2) return;
    unsigned head=ravager?0xa105:0xa12f, ptr=mem_read32(cpu,ds,head);
    unsigned n=mem_read16(cpu,ds,head-2);
    Window w={0},parent={0};
    if (n<1 || n>64 || !get_window(cpu,ptr,&w,&ptr)) return;
    if (n>1 && !get_window(cpu,ptr,&parent,&ptr)) return;
    if (speaker(w.id) || (replies(w.id) && speaker(parent.id))) {
        if (!conversation_art_load(ravager,g_game->tsr_cs!=0)) return;
        if (replies(w.id)) region(w.box,(PanelRect){50,1080-w.box.h*5-36,1820,w.box.h*5});
        PanelRect speech=speaker(w.id)?w.box:parent.box;
        if (replies(w.id)) {
            unsigned at=ravager?0x6321:0x5502;
            unsigned first=mem_read8(cpu,ds,at), count=mem_read8(cpu,ds,at+1);
            nchoices=0;
            if (count<=10 && first<count) {
                read_menu_line(cpu,ds,at+2,reply_title);
                for (unsigned i=first;i<count && nchoices<5;i++)
                    read_menu_line(cpu,ds,at+2+51*(i+1),choices[nchoices++]);
            }
        }
        int portrait=w.id==3007 || parent.id==3007?56:72;
        if (speech.w<=portrait+20) { layout.count=0;return; }
        if (portrait) region((PanelRect){speech.x,speech.y,portrait,speech.h},
                             (PanelRect){50,36,portrait*5,speech.h*5});
        speech.x+=portrait;
        speech.w-=portrait;
        region(speech,(PanelRect){50+portrait*5,36,1820-portrait*5,speech.h*5});
    } else return;
    top_id=w.id;
}

int wide_screen_open(void) { return layout.count!=0; }
int wide_screen_hit(int x,int y,int *gx,int *gy)
{
    return panel_hit(&layout,x,y,gx,gy);
}

static void paint_dialogue(uint32_t *dst,const uint32_t *palette);

void wide_screen_draw(uint32_t *dst,const uint32_t *palette,const uint8_t *live,const uint8_t *pointer)
{
    for (unsigned i=layout.count; i>0; i--) {
        PanelRegion r=layout.regions[i-1];
        const uint8_t *src=live;
        for (int row=0; row<r.display.h; row++) {
            int gy=r.guest.y+row*r.guest.h/r.display.h;
            uint32_t *out=dst+(r.display.y+row)*WIDE_OUTPUT_W+r.display.x;
            for (int col=0; col<r.display.w; col++) {
                if (col>=r.display.w-20 && (row<20 || row>=r.display.h-20) &&
                    (i==layout.count || (i==1 && replies(top_id))) &&
                    !conversation_stone_pixel(r.display,col,row)) continue;
                out[col]=palette[src[gy*320+r.guest.x+col*r.guest.w/r.display.w]];
            }
        }
    }
    paint_dialogue(dst,palette);
    /* Retyping the message covers the guest cursor. Map its tagged pixels
     * through the same rectangles as the underlying guest controls. */
    for (unsigned i=layout.count; i>0; i--) {
        PanelRegion r=layout.regions[i-1];
        for (int y=0;y<r.guest.h;y++) for (int x=0;x<r.guest.w;x++) {
            int offset=(r.guest.y+y)*320+r.guest.x+x;
            if (!pointer[offset]) continue;
            int left=(x*r.display.w+r.guest.w-1)/r.guest.w;
            int top=(y*r.display.h+r.guest.h-1)/r.guest.h;
            int right=((x+1)*r.display.w+r.guest.w-1)/r.guest.w;
            int bottom=((y+1)*r.display.h+r.guest.h-1)/r.guest.h;
            for (int dy=top;dy<bottom;dy++) for (int dx=left;dx<right;dx++)
                dst[(r.display.y+dy)*WIDE_OUTPUT_W+r.display.x+dx]=palette[live[offset]];
        }
    }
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

void wide_screen_text(CPU *c,int kind)
{
    if (kind!=2) return;
    unsigned op=mem_read16(c,c->ss,c->sp+4);
    if (op==1 || op==4) {
        speech_text[0]=0;
        fresh_speech=1;
        return;
    }
    if (op==3) {fresh_speech=1;return;}
    if (op!=2) return;
    size_t len;
    const char *s=guest_string(c,mem_read32(c,c->ss,c->sp+6),&len);
    if (!s) return;
    if (!strcmp(s,"END") || !strcmp(s,"MORE") || !strcmp(s,"CLOSE")) {
        fresh_speech=1;
        return;
    }
    size_t used=fresh_speech?0:strlen(speech_text);
    copy_line(speech_text+used,sizeof speech_text-used,s,len);
    fresh_speech=0;
}

static void paint_dialogue(uint32_t *dst,const uint32_t *palette)
{
    const uint32_t yellow=0xffffdf40,white=0xfff8f4dd;
    PanelRect speech=layout.regions[layout.count-1].display;
    speech.h=speech.h<290?speech.h:290;
    if (*speech_text) {
        PanelRect body={speech.x+35,speech.y+22,speech.w-CONVERSATION_CONTROLS_WIDTH-70,speech.h-42};
        if (conversation_text(NULL,body,speech_text,yellow)) {
            conversation_slab(dst,palette,speech);
            conversation_text(dst,body,speech_text,yellow);
        }
    }
    if (!replies(top_id) || !nchoices) return;
    PanelRect box=layout.regions[0].display;
    /* The guest binds keys 1–5 to the five displayed rows, then adds its
     * scroll offset when it returns the choice to the script. */
    unsigned visible=nchoices;
    if(!visible || box.h < 65+(int)visible*40) return;
    for(unsigned i=0;i<visible;i++){
        PanelRect line={box.x+80,box.y+65+(int)i*40,box.w-CONVERSATION_CONTROLS_WIDTH-110,40};
        if(!conversation_text(NULL,line,choices[i],yellow)) return;
    }
    conversation_slab(dst,palette,box);
    conversation_heading(dst,(PanelRect){box.x+30,box.y+30,box.w-CONVERSATION_CONTROLS_WIDTH-60,44},reply_title,white);
    for(unsigned i=0;i<visible;i++){
        char number[8];
        snprintf(number,sizeof number,"%u.",i+1);
        int y=box.y+65+(int)i*40;
        conversation_text(dst,(PanelRect){box.x+28,y,50,40},number,white);
        conversation_text(dst,(PanelRect){box.x+80,y,box.w-CONVERSATION_CONTROLS_WIDTH-110,40},choices[i],yellow);
    }
}
