#include "wide.h"
#include "shop_shelf.h"
#include "wide_layout.h"
#include <string.h>
#include <stdlib.h>

#include "conversation_art.h"
#include "wide_windows.h"
#include "wide_creation.h"
#include <stdio.h>
#include <SDL.h>
static char speech_text[2048], choices[5][52], reply_title[52];
static unsigned nchoices;
static int fresh_speech=1;
typedef struct { unsigned id; PanelRect box; } Window;
static PanelLayout layout;
static unsigned top_id;
static WindowStack windows; /* any other stack: windows.count != 0 */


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

enum { INVENTORY_WINDOW=13500, ITEM_WINDOW=15502 };
static unsigned inventory_window, damage_owner, damage_window;
static int sequel, last_damage_y=-1, damage_count;
static struct { int row; char small[32], large[32]; } attacks[8];
static struct {
    unsigned window;
    char text[64];
    uint8_t wrap[6][48], under[7][48];
} weapon_names[7];
static struct { unsigned window, set; char text[64]; } natural_rows[7];
static int kreen,zero_psp;
static uint8_t inventory_back[320*200];
static int have_inventory_back;

/* Loader widesheet.py replaces all four records atomically. Compare the
 * native sheet before using a row, including after loads and party changes. */
typedef struct {
    uint8_t identity[72], languages;
    char classes[64], kit[384];
} PartyText;
static PartyText party_text[4];
static const PartyText *selected_text;
static int8_t natural_hit[4][2];
static const int8_t *selected_hit;

static void read_party_text(CPU *cpu,unsigned ds)
{
    static uint64_t next_read;
    const char *path=SDL_getenv("DS_WIDE_SHEETS");
    unsigned member=wide_inventory_member(cpu);
    unsigned bytes=sequel?0x48:0x47;
    unsigned table=mem_read32(cpu,ds,sequel?0x19c5:0x1661);
    unsigned at=(table>>16)*16+(table&0xffff)+member*bytes;
    if (!table || member>=4 || at+bytes>0xa0000) return;
    kreen=cpu->mem[at+(sequel?0x12:0x18)]==8;
    zero_psp=!cpu->mem[at+12] && !cpu->mem[at+13];
    if (!path || !*path) return;
    uint64_t now=host_us();
    if (now>=next_read) {
        next_read=now+150000;
        SDL_RWops *file=SDL_RWFromFile(path,"rb");
        char header[4];
        memset(natural_hit,-128,sizeof natural_hit);
        if (!file || SDL_RWread(file,header,4,1)!=1 || memcmp(header,"DSS1",4) ||
            SDL_RWread(file,party_text,sizeof party_text,1)!=1)
            memset(party_text,0,sizeof party_text);
        else if (SDL_RWread(file,natural_hit,1,sizeof natural_hit)!=sizeof natural_hit)
            memset(natural_hit,-128,sizeof natural_hit);
        if (file) SDL_RWclose(file);
    }
    PartyText *row=&party_text[member];
    if (table && at+bytes<=0xa0000 && row->classes[0] &&
        !row->classes[sizeof row->classes-1] && !row->kit[sizeof row->kit-1] &&
        !memcmp(cpu->mem+at,row->identity,bytes)) {
        selected_text=row;
        selected_hit=natural_hit[member];
    }
}

static int inventory_layout(unsigned ptr, Window w, Window parent)
{
    int item=w.id==ITEM_WINDOW && parent.id==INVENTORY_WINDOW;
    if (!item && w.id!=INVENTORY_WINDOW) return 0;
    if (!inventory_art_load()) return 0;
    if (item && !have_inventory_back) return 0;
    if (item) {
        /* Keep the item's native controls and exact hit boxes together. */
        int scale=w.box.w<=160 && w.box.h<=140?5:3;
        region(w.box,(PanelRect){1430-w.box.w*scale/2,465-w.box.h*scale/2,
                                 w.box.w*scale,w.box.h*scale});
    } else {
        inventory_window=ptr;
        if (wide_shop_ready()) {
            PanelRect face,sell,more;
            if (!inventory_shop_rects(&face,&sell,&more)) return 0;
            int scale=face.w>50?3:4;
            region(face,(PanelRect){1100-face.w*scale/2,220,face.w*scale,face.h*scale});
            region(sell,(PanelRect){1100-sell.w*2,446,sell.w*4,sell.h*4});
            if (wide_shop_more()) region(more,shelf_more_button());
        } else region((PanelRect){232,0,88,179},(PanelRect){1542,86,352,716});
    }
    region((PanelRect){0,0,48,184},(PanelRect){22,86,192,736});
    region((PanelRect){0,184,55,13},(PanelRect){22,822,220,52});
    region((PanelRect){48,0,184,179},(PanelRect){214,86,736,716});
    static const PanelRect controls[]={
        {8,3,103,15}, {114,1,17,18}, {138,1,17,18}, {162,1,17,18},
        {186,1,17,18}, {209,1,29,18}, {239,1,29,18}
    };
    for (unsigned i=0;i<sizeof controls/sizeof controls[0];i++) {
        PanelRect c=controls[i];
        region((PanelRect){48+c.x,179+c.y,c.w,c.h},
               (PanelRect){277+c.x*5,886+c.y*5,c.w*5,c.h*5});
    }
    return 1;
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
    if (SDL_getenv("DS_WIDE_PROBE")) {
        static char last[512];
        char line[512];
        unsigned head=ravager?0xa105:0xa12f, p=mem_read32(cpu,ds,head);
        unsigned n=mem_read16(cpu,ds,head-2);
        int used=snprintf(line,sizeof line,"screen=%d n=%u",screen,n);
        for (unsigned i=0;i<n && i<8 && used<(int)sizeof line-64;i++) {
            Window w; unsigned next;
            if (!get_window(cpu,p,&w,&next)) { used+=snprintf(line+used,sizeof line-used," [bad %08x]",p); break; }
            used+=snprintf(line+used,sizeof line-used," [%u %d,%d %dx%d]",w.id,w.box.x,w.box.y,w.box.w,w.box.h);
            p=next;
        }
        static uint64_t next_dump;
        int every=SDL_getenv("DS_WIDE_MEMDUMP_EVERY")!=NULL && host_us()>=next_dump; /* (and once a second) */
        if (every) next_dump=host_us()+1000000;
        if (strcmp(line,last) || every) {
            static unsigned dumps;
            const char *dump=SDL_getenv("DS_WIDE_MEMDUMP");   /* the guest's 640 KB at each change */
            strcpy(last,line);
            fprintf(stderr,"[wide-probe] %.1f %s\n",host_us()/1e6,line);
            if (dump && *dump) {
                char name[1024];
                snprintf(name,sizeof name,"%s.%u",dump,dumps++);
                FILE *f=fopen(name,"wb");
                int ok=f && fwrite(cpu->mem,1,0xa0000,f)==0xa0000;
                if (f && fclose(f)) ok=0;
                if (ok) fprintf(stderr,"[wide-probe] memory in %s (DS %04X)\n",name,ds);
                else fprintf(stderr,"[wide-probe] could not write %s\n",name);
            }
        }
    }
    top_id=layout.count=windows.count=0;
    selected_text=NULL;
    selected_hit=NULL;
    kreen=zero_psp=0;
    sequel=ravager;
    if (screen!=0) wide_creation_read(cpu,ds,ravager,screen);
    if (screen!=2) {
        wide_shop_close();
        damage_owner=damage_window=inventory_window=0;
        have_inventory_back=damage_count=0;
        memset(natural_rows,0,sizeof natural_rows);
        memset(weapon_names,0,sizeof weapon_names);
        return;
    }
    unsigned head=ravager?0xa105:0xa12f, ptr=mem_read32(cpu,ds,head);
    unsigned top_ptr=ptr;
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
        /* (the portrait's framed column: Ravager's stock text starts a pixel past its frame,
         * so a wider column showed the start of each stock line beside our text) */
        int portrait=w.id==3007 || parent.id==3007?56:57;
        if (speech.w<=portrait+20) { layout.count=0;return; }
        if (portrait) region((PanelRect){speech.x,speech.y,portrait,speech.h},
                             (PanelRect){50,36,portrait*5,speech.h*5});
        speech.x+=portrait;
        speech.w-=portrait;
        region(speech,(PanelRect){50+portrait*5,36,1820-portrait*5,speech.h*5});
    } else if (!inventory_layout(top_ptr,w,parent)) {
        /* Every other window, its parents down to the map's own full-screen
         * window, in their stock places at the interface's scale. */
        layout.count=0;
        ptr=top_ptr;
        for (unsigned i=0;i<n && windows.count<WINDOW_STACK;i++) {
            Window each;
            if (!get_window(cpu,ptr,&each,&ptr)) break;
            int base=i==n-1 && each.box.w==320 && each.box.h==200;
            if (base) break;
            /* (the Look box, 3020 in both games, has no drop shadow: in a margin round it, the
             * creature looked at, drawn dark and back, showed as a strip beside the box) */
            windows.bare[windows.count]=each.id==3020;
            windows.boxes[windows.count++]=each.box;
        }
        if (!windows.count) return;
        windows.scale=0;
        if (windows.count==1 && w.id>=17500 && w.id<=17502) window_zoom(&windows); /* learn, train, dual */
        if (windows.scale)
            region((PanelRect){0,0,320,200},(PanelRect){windows.left,windows.top,320*windows.scale,200*windows.scale});
        else
            region((PanelRect){0,0,320,200},(PanelRect){WINDOW_LEFT,WINDOW_TOP,320*WINDOW_SCALE,200*WINDOW_SCALE});
    }
    top_id=w.id;
    if (w.id==INVENTORY_WINDOW) read_party_text(cpu,ds);
}

int wide_screen_inventory(void) { return top_id==INVENTORY_WINDOW; }
int wide_screen_open(void) { return layout.count!=0; }
/* The talk boxes are wider than the game's, but their controls (the arrows, MORE) keep the
 * interface's square 5x at the box's right end: stretched with the rest, MORE's arrow ran
 * into the box's bevel. The guest column a display column of region I shows. */
static int talk_box(unsigned i)
{
    return layout.count && top_id && (speaker(top_id) || replies(top_id)) &&
           (i==layout.count-1 || (i==0 && replies(top_id)));
}
static int guest_column(unsigned i,PanelRegion r,int col)
{
    if (talk_box(i) && col>=r.display.w-CONVERSATION_CONTROLS_WIDTH)
        return r.guest.x+r.guest.w-1-(r.display.w-1-col)/5;
    return r.guest.x+col*r.guest.w/r.display.w;
}

int wide_screen_hit(int x,int y,int *gx,int *gy)
{
    for (unsigned i=0;i<layout.count;i++) {
        PanelRegion r=layout.regions[i];
        if (!panel_contains(r.display,x,y)) continue;
        *gx=guest_column(i,r,x-r.display.x);
        *gy=r.guest.y+(y-r.display.y)*r.guest.h/r.display.h;
        return 1;
    }
    /* A speaker's words with no replies yet: the game takes a click anywhere to go on, as
     * on its own screen, so a click off the box still reaches it (where the stock screen at
     * 5x has that point, kept on the screen). */
    if (!speaker(top_id)) return 0;
    *gx=(x-WINDOW_LEFT)/WINDOW_SCALE;
    *gy=(y-WINDOW_TOP)/WINDOW_SCALE;
    *gx=*gx<0?0:*gx>319?319:*gx;
    *gy=*gy<0?0:*gy>199?199:*gy;
    return 1;
}

static void paint_dialogue(uint32_t *dst,const uint32_t *palette,const uint8_t *live,const uint8_t *pointer);

/* Transfer only the ink the guest actually printed. This preserves adjusted
 * abilities, class skills and item names, even when the helper changes them. */
static int field_width(const uint8_t *live,int ink,int sx,int sy,int width)
{
    for (int x=width-1;x>=0;x--)
        for (int y=0;y<6;y++) if (live[(sy+y)*320+sx+x]==ink) return x+1;
    return 0;
}

static void scaled_field(uint32_t *dst,const uint8_t *live,int ink,int sx,int sy,
                  int width,int dx,int dy,int scale,uint32_t colour)
{
    for (int shadow=1;shadow>=0;shadow--)
        for (int y=0;y<6;y++) for (int x=0;x<width;x++) {
            if (live[(sy+y)*320+sx+x]!=ink) continue;
            inventory_ink_texel(dst,dx+x*scale,dy+y*scale,scale,shadow,colour);
        }
}

static void field(uint32_t *dst,const uint8_t *live,int ink,int sx,int sy,
                  int width,int dx,int dy,uint32_t colour)
{
    scaled_field(dst,live,ink,sx,sy,width,dx,dy,4,colour);
}

static void weapon_name(uint32_t *dst,const uint8_t *live,int ink,int y,int dx,int dy,int room)
{
    int row=(y-122)/7;
    const char *name=weapon_names[row].text;
    uint8_t glyphs[6][320]={{0}};
    int sx=236;
    int width=field_width(live,ink,sx,y,320-sx);
    if (weapon_names[row].window==inventory_window && *name) {
        inventory_field_text(glyphs,0,name);
        /* A previous selection can occupy the same window. Only use a
         * captured string when the visible glyphs agree with this frame. */
        int matches=1;
        for (int j=0;j<6 && matches;j++) for (int x=0;x<width;x++)
            if ((live[(y+j)*320+236+x]==ink)!=glyphs[j][x]) { matches=0; break; }
        if (matches) {
            live=(const uint8_t *)glyphs;
            sx=0;
            ink=1;
            y=0;
            width=field_width(live,ink,0,0,320);
        }
    }
    int scale=4;
    while (scale>1 && (width+1)*scale>room) scale--;
    scaled_field(dst,live,ink,sx,y,width,dx,dy+3*(4-scale),scale,0xfff8f4dd);
}

/* Guest labels and values arrive in the same ink. Preserve the exact
 * glyphs, splitting on the space before the value for the board colours. */
static void labelled_field(uint32_t *dst,const uint8_t *live,int ink,int sx,int sy,
                           int width,int dx,int dy)
{
    int gap=0,split=0;
    for (int x=0;x<width;x++) {
        if (!field_width(live,ink,sx+x,sy,1)) { gap++; continue; }
        if (x>gap && gap>=2) split=x;
        gap=0;
    }
    field(dst,live,ink,sx,sy,split,dx,dy,0xffffdf40);
    field(dst,live,ink,sx+split,sy,width-split,dx+split*4,dy,0xfff8f4dd);
}

static void sheet_label(uint32_t *dst,int x,int y,int width,const char *text,uint32_t colour)
{
    inventory_text_scaled(dst,(PanelRect){x,y,width,40},text,colour,4);
}

static void character_names(uint32_t *dst,const PartyText *row)
{
    const int x=242, width=690;
    int scale=4;
    while (scale>1 && conversation_line_width(row->classes,scale)>width) scale--;
    conversation_line(dst,x,row->kit[0]?805:828,row->classes,scale,0xfff8f4dd);
    if (!row->kit[0]) return;
    PanelRect kit_area={x,841,width,54};
    for (scale=4;scale>=1;scale--) {
        if (inventory_text_scaled(NULL,kit_area,row->kit,0,scale)) {
            inventory_text_scaled(dst,kit_area,row->kit,0xffffdf40,scale);
            break;
        }
    }
}

static void sheet(uint32_t *dst,const uint8_t *live,int ink)
{
    const uint32_t gold=0xffffdf40,white=0xfff8f4dd;
    enum { heading_x=948, name_x=950, damage_x=1334, apr_x=1672, thac0_x=1756 };
    conversation_heading(dst,(PanelRect){heading_x,148,536,44},"Attributes",white,1);
    labelled_field(dst,live,ink,236,45,67,1558,327);
    if (selected_text) character_names(dst,selected_text);
    for (int i=0;i<6;i++)
        labelled_field(dst,live,ink,236,55+7*i,38,name_x+(i%3)*263,206+(i/3)*38);
    labelled_field(dst,live,ink,236,115,38,name_x,282);
    labelled_field(dst,live,ink,275,115,45,1106,282);
    if (!zero_psp) labelled_field(dst,live,ink,236,101,84,1326,282);
    labelled_field(dst,live,ink,236,15,65,name_x,327);
    labelled_field(dst,live,ink,275,36,45,1326,327);
    conversation_heading(dst,(PanelRect){heading_x,386,545,44},"Saving throws",white,1);
    const char *const labels[]={"Paralysis/Poison/Death","Rod/Staff/Wand","Petrification","Breath Weapon","Spell"};
    for (int i=0;i<5;i++) {
        int sx=i%2?298:259,sy=22+7*(i/2);
        int width=field_width(live,ink,sx,sy,15);
        sheet_label(dst,name_x,438+i*36,490,labels[i],gold);
        field(dst,live,ink,sx,sy,width,1484-width*4,446+i*36,white);
    }
    int skills=0;
    for (int i=0;i<6;i++) skills|=field_width(live,ink,275,55+7*i,45);
    int has_languages=selected_text && selected_text->languages<=100 && field_width(live,ink,275,55,45);
    int skill_spacing=has_languages?32:36;
    if (skills) {
        conversation_heading(dst,(PanelRect){1590,386,288,44},"Skills",white,1);
        for (int i=0;i<6;i++) labelled_field(dst,live,ink,275,55+7*i,45,1590,446+skill_spacing*i);
    }
    if (has_languages) {
        char chance[8];
        snprintf(chance,sizeof chance,"%u",selected_text->languages);
        uint8_t rows[6][320]={{0}};
        inventory_field_text(rows,0,"READ");
        inventory_field_text(rows,26,chance);
        labelled_field(dst,(const uint8_t *)rows,1,0,0,45,1590,446+6*skill_spacing);
    }
    conversation_heading(dst,(PanelRect){heading_x,656,586,44},"Weapons",white,1);
    sheet_label(dst,name_x,707,372,"Weapon",gold);
    sheet_label(dst,damage_x,707,apr_x-damage_x,"Small/Large",gold);
    sheet_label(dst,apr_x,707,thac0_x-apr_x,"APR",gold);
    sheet_label(dst,thac0_x,707,128,"THAC0",gold);
    int hit_x=298+conversation_line_width("T",1);
    int rows=0;
    for (int y=122;y<=164;y+=7) rows+=inventory_dice_row(live,ink,y);
    int spacing=rows>3?34:42;  /* three equipped weapons plus a racial bite */
    int n=0;
    for (int y=122;y<=164 && n<4;y+=7) {
        if (!field_width(live,ink,236,y,60)) continue;
        int dy=758+n*spacing;
        int has_hit=field_width(live,ink,298,y,22);
        if (!inventory_dice_row(live,ink,y) && y<164 && inventory_dice_row(live,ink,y+7)) {
            weapon_name(dst,live,ink,y,name_x,dy,damage_x-name_x);
            y+=7;
            has_hit=field_width(live,ink,298,y,22);
        } else if (!inventory_dice_row(live,ink,y)) {
            continue;
        }
        int start;
        int natural_width=inventory_natural_span(live,ink,y,&start);
        if (natural_width) {
            int row=(y-122)/7;
            int observed=natural_rows[row].window==inventory_window;
            const char *label="Natural";
            if (observed && natural_rows[row].set==0) label=kreen?"Claws":"Unarmed";
            if (observed && natural_rows[row].set==2) label="Bite";
            sheet_label(dst,name_x,dy-8,245,label,white);
            int rate_width=0;
            if (observed) {
                const char *line=natural_rows[row].text;
                const char *mult=strpbrk(line,"*x");
                if (*line=='<' && mult && mult>line+1 && mult-line<=5) {
                    char rate[6]={0};
                    memcpy(rate,line+1,(size_t)(mult-line-1));
                    sheet_label(dst,apr_x,dy-8,78,rate,white);
                    rate_width=conversation_line_width(rate,1)+conversation_line_width("*",1);
                }
            }
            if (!rate_width) sheet_label(dst,apr_x,dy-8,72,"1",white);
            field(dst,live,ink,start+rate_width,y,natural_width-rate_width,damage_x,dy,white);
            int dx=damage_x+(natural_width-rate_width)*4;
            conversation_line(dst,dx,dy-8,"/",4,white);
            field(dst,live,ink,start+rate_width,y,natural_width-rate_width,dx+conversation_line_width("/",4),dy,white);
            if (has_hit) field(dst,live,ink,hit_x,y,320-hit_x,thac0_x,dy,white);
            else {
                char score[8]="-";
                int bite=observed && natural_rows[row].set==2;
                if (observed && selected_hit && selected_hit[bite]!=-128)
                    snprintf(score,sizeof score,"%d",selected_hit[bite]);
                sheet_label(dst,thac0_x,dy-8,120,score,white);
            }
            n++;
            continue;
        }
        int a=0;
        while (a<damage_count && attacks[a].row!=y) a++;
        if (damage_window==inventory_window && a<damage_count) {
            char small[32];
            strcpy(small,attacks[a].small);
            char *p=strpbrk(small,"*x"),*dice=small;
            const char *rate="1";
            if (p) { *p=0;rate=small;dice=p+1; }
            const char *large=attacks[a].large;
            const char *sep=strpbrk(large,"*x");
            char pair[sizeof attacks[a].small + sizeof attacks[a].large];
            snprintf(pair,sizeof pair,"%s/%s",dice,sep?sep+1:large);
            inventory_damage_line(dst,damage_x,dy-8,apr_x-damage_x-12,pair,white);
            sheet_label(dst,apr_x,dy-8,87,rate,white);
        } else {
            field(dst,live,ink,236,y,61,damage_x,dy,white);
        }
        if (has_hit) field(dst,live,ink,hit_x,y,320-hit_x,thac0_x,dy,white);
        else sheet_label(dst,thac0_x,dy-8,65,"-",white);
        n++;
    }
}

int wide_screen_pointer_scale(void)
{
    return windows.count && windows.scale ? windows.scale : 5;
}

void wide_screen_draw(uint32_t *dst,const uint32_t *palette,const uint8_t *live,const uint8_t *pointer,
                      const uint16_t *before)
{
    if (windows.count) {
        static uint8_t mask[64000];
        window_mask(&windows,live,before,mask);
        const char *dump=SDL_getenv("DS_WIDE_DUMP");
        if (dump && before) {
            FILE *f=fopen(dump,"wb");
            if (f) { fwrite(live,1,64000,f); fwrite(before,2,64000,f); fwrite(mask,1,64000,f); fwrite(palette,4,256,f); fclose(f); }
        }
        window_paint(dst,palette,live,mask,pointer,&windows);
        return;
    }
    int inventory=top_id==INVENTORY_WINDOW || top_id==ITEM_WINDOW;
    int sheet_ink=-1;
    if (top_id==INVENTORY_WINDOW && !wide_shop_ready() && conversation_art_load(sequel,g_game->tsr_cs!=0))
        sheet_ink=inventory_sheet_ink(live);
    if (inventory) {
        inventory_frame(dst,palette);
        if (top_id==INVENTORY_WINDOW) {
            memcpy(inventory_back,live,sizeof inventory_back);
            /* The stock printer wraps at x=320, nine scanlines down. Restore
             * the saved background under the suffix and its shadow. */
            if (sheet_ink>=0) for (int n=0;n<7;n++) {
                if (weapon_names[n].window!=inventory_window) continue;
                int y=131+7*n;
                int width=0,valid=1;
                for (int j=0;j<6;j++) for (int x=0;x<48;x++) {
                    if (!weapon_names[n].wrap[j][x]) continue;
                    if (live[(y+j)*320+x]!=sheet_ink) valid=0;
                    if (x+2>width) width=x+2;
                }
                if (valid && width) for (int j=0;j<7;j++)
                    memcpy(inventory_back+(y+j)*320,weapon_names[n].under[j],width<48?width:48);
            }
            have_inventory_back=1;
        }
    }
    for (unsigned i=layout.count; i>0; i--) {
        PanelRegion r=layout.regions[i-1];
        if (sheet_ink>=0 && i==1) continue;
        const uint8_t *src=(top_id==ITEM_WINDOW && i>1) || (sheet_ink>=0 && r.guest.x==0) ? inventory_back : live;
        for (int row=0; row<r.display.h; row++) {
            int gy=r.guest.y+row*r.guest.h/r.display.h;
            uint32_t *out=dst+(r.display.y+row)*WIDE_OUTPUT_W+r.display.x;
            for (int col=0; col<r.display.w; col++) {
                if (!inventory && col>=r.display.w-20 && (row<20 || row>=r.display.h-20) &&
                    (i==layout.count || (i==1 && replies(top_id))) &&
                    !conversation_stone_pixel(r.display,col,row)) continue;
                unsigned offset=gy*320+guest_column(i-1,r,col);
                /* Shorten the message bar by eight guest pixels, preserving its cap. */
                if (sheet_ink>=0 && r.guest.x==48 && gy>=161) {
                    if (col>=r.display.w-32) continue;
                    if (col>=r.display.w-72) offset+=8;
                }
                /* The last HP line can extend past the 48-pixel portrait.
                 * Transfer its lettering and shadow without bringing the
                 * original screen's bottom border into the extended frame. */
                if (inventory && r.guest.x==0 && r.guest.y==184 &&
                    inventory_background_pixel(offset,src[offset])) continue;
                out[col]=palette[src[offset]];
            }
        }
    }
    if (!inventory) paint_dialogue(dst,palette,live,pointer);
    else if (wide_screen_inventory() && wide_shop_ready()) {
        if (conversation_art_load(sequel,g_game->tsr_cs!=0))
            conversation_heading(dst,(PanelRect){1000,148,600,45},"Merchant",0xfff8f4dd,1);
        if (selected_text) character_names(dst,selected_text);
        wide_shop_draw(dst,palette,live);
    }
    else if (sheet_ink>=0) sheet(dst,live,sheet_ink);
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
    if (kind==9 || kind==10) {
        unsigned window=mem_read32(c,c->ss,c->bp+6), next;
        Window w;
        if (!get_window(c,window,&w,&next) || w.id!=INVENTORY_WINDOW) return;
        int y=mem_read16(c,c->ss,c->sp+6)+2;
        if (y<122 || y>164 || (y-122)%7) return;
        int row=(y-122)/7;
        size_t len;
        const char *name=guest_string(c,mem_read32(c,c->ss,c->sp),&len);
        if (kind==10) {
            natural_rows[row].window=window;
            natural_rows[row].set=c->si;
            natural_rows[row].text[0]=0;
            if (name && len<sizeof natural_rows[row].text)
                copy_line(natural_rows[row].text,sizeof natural_rows[row].text,name,len);
            return;
        }
        memset(weapon_names[row].wrap,0,sizeof weapon_names[row].wrap);
        unsigned gfx=g_game->entry_cs+(sequel?0xbf3:0x980);
        unsigned page=mem_read16(c,gfx,6);
        if (name && len<sizeof weapon_names[row].text && (page==0xa000 || page==0xa400) &&
            conversation_art_load(sequel,g_game->tsr_cs!=0)) {
            int x=mem_read16(c,c->ss,c->sp+4);
            for (size_t i=0;i<len;i++) {
                char letter[2]={name[i],0};
                x+=conversation_line_width(letter,1);
                if (x<=320) continue;
                uint8_t glyphs[6][320]={{0}};
                inventory_field_text(glyphs,0,name+i);
                for (int j=0;j<6;j++) memcpy(weapon_names[row].wrap[j],glyphs[j],48);
                wide_vga_portrait_rows(page,y+9,weapon_names[row].under);
                break;
            }
        }
        weapon_names[row].window=window;
        weapon_names[row].text[0]=0;
        if (name && len<sizeof weapon_names[row].text)
            copy_line(weapon_names[row].text,sizeof weapon_names[row].text,name,len);
        return;
    }
    if (kind==3) {
        c->ax=1;
        return;
    }
    if (kind==4) {
        unsigned window=mem_read32(c,c->ss,c->bp+6);
        unsigned owner=mem_read32(c,c->ss,c->bp-6);
        Window w;
        unsigned next;
        if (!get_window(c,window,&w,&next) || w.id!=INVENTORY_WINDOW || !owner) return;
        int y=mem_read16(c,c->ss,c->bp+(sequel?0x10:0x0e));
        if (damage_window!=window || damage_owner!=owner || y<=last_damage_y) damage_count=0;
        damage_window=window;
        damage_owner=owner;
        last_damage_y=y;
        size_t ns,nl;
        const char *small=guest_string(c,((unsigned)c->ss<<16)|(uint16_t)(c->bp-0x2e),&ns);
        const char *large=guest_string(c,((unsigned)c->es<<16)|c->di,&nl);
        if (!small || !large || ns>=32 || nl>=32 || damage_count>=8) return;
        attacks[damage_count].row=y+2; /* FONT 100 has two rows above the ink. */
        copy_line(attacks[damage_count].small,32,small,ns);
        copy_line(attacks[damage_count].large,32,large,nl);
        damage_count++;
        return;
    }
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

/* The reply the game lights under its pointer: in the game's own reply box, a second ink
 * besides the replies' own (both warm: red well above blue), its middle row. Returns the
 * display row of region R it falls on, or -1, and the lit ink. */
static int lit_reply(const uint32_t *palette,const uint8_t *live,const uint8_t *pointer,PanelRegion r,uint32_t *ink)
{
    unsigned count[256]={0};
    long rows[256]={0};
    /* (the controls column, MORE and the arrows, lights on its own) */
    int right=r.guest.x+r.guest.w-CONVERSATION_CONTROLS_WIDTH/5;
    for (int y=r.guest.y;y<r.guest.y+r.guest.h && y<200;y++)
        for (int x=r.guest.x;x<right && x<320;x++) {
            unsigned i=y*320+x, c=palette[live[i]];
            int red=(c>>16)&255, blue=c&255;
            if (pointer[i] || red<150 || blue>100 || red-blue<100) continue;
            count[live[i]]++;
            rows[live[i]]+=y;
        }
    unsigned first=0,second=0;
    for (unsigned c=1;c<256;c++) {
        if (count[c]>count[first]) { second=first; first=c; }
        else if (count[c]>count[second]) second=c;
    }
    if (count[second]<12) return -1;
    *ink=palette[second];
    int gy=(int)(rows[second]/count[second]);
    return (gy-r.guest.y)*r.display.h/r.guest.h;
}

static void paint_dialogue(uint32_t *dst,const uint32_t *palette,const uint8_t *live,const uint8_t *pointer)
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
    conversation_heading(dst,(PanelRect){box.x+30,box.y+30,box.w-CONVERSATION_CONTROLS_WIDTH-60,44},reply_title,white,0);
    uint32_t lit_ink=yellow;
    int lit=lit_reply(palette,live,pointer,layout.regions[0],&lit_ink);
    for(unsigned i=0;i<visible;i++){
        char number[8];
        snprintf(number,sizeof number,"%u.",i+1);
        int y=box.y+65+(int)i*40;
        conversation_text(dst,(PanelRect){box.x+28,y,50,40},number,white);
        /* (lit as the game lights it: the row nearest the game's lit reply) */
        int here=lit>=0 && abs(lit-(85+(int)i*40))<=20;
        conversation_text(dst,(PanelRect){box.x+80,y,box.w-CONVERSATION_CONTROLS_WIDTH-110,40},choices[i],here?lit_ink:yellow);
    }
}
