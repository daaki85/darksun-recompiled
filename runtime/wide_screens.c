#include "own_colors.h"
#include "wide.h"
#include "guest_data.h"
#include "shop_shelf.h"
#include "message_bar.h"
#include "wide_layout.h"
#include <string.h>
#include <stddef.h>
#include <stdlib.h>

#include "conversation_art.h"
#include "wide_windows.h"
#include "wide_things.h"
#include "wide_creation.h"
#include <stdio.h>
#include <SDL.h>
static char speech_text[2048], choices[5][52], reply_title[52];
/* (the middle row of each of the game's own reply lines, in its picture, at the last drawing) */
static int reply_rows[6], reply_row_count;
static unsigned nchoices;
static unsigned speeches,answered;      /* speeches begun, and the one the replies on show belong to */
static unsigned reply_count;            /* the game's replies when last read, */
static uint64_t reply_count_since;      /*   and since when there are so many */
static unsigned replies_window;     /* the reply box up at the last look, 0 for none */
static int fresh_speech=1;
typedef struct { unsigned id; PanelRect box; } Window;
static PanelLayout layout;
static unsigned top_id;
static WindowStack windows; /* any other stack: windows.count != 0 */
static PanelRect own_boxes[WINDOW_FILL_BOXES];    /* (the boxes of a talk or the inventory, in the game's picture) */
static unsigned own_box_count;
static int speech_page;             /* the page of the speech that is up, from 0 */
static int hand_x, hand_y;          /* the player's pointer in the wide picture, over a talk or a window */
/* NEW in the middle of a game: the creation board over the map, then the windows of a new character's picks where the board was.
 * Both games redraw the inventory between two characters without the map coming back. */
static int board_up, board_top, picks_up;
static WindowStack over_board;      /* (what stands over the board, or a pick window alone) */


/* A window's box as far as it is on the screen. The game places a turn's END MOVE menu 146
 * pixels left of the member with no lower limit, so its left edge can be a few pixels past the
 * screen's (its open service refuses only the right and bottom edges). */
static int get_window(CPU *cpu, unsigned ptr, Window *w, unsigned *next)
{
    unsigned at = (ptr >> 16)*16 + (ptr & 65535);
    if (!ptr || !guest_data(at, 0xf2) || (ptr & 65535) > 0xff0e) return 0;
    unsigned seg=ptr>>16, off=ptr&65535;
    w->id=mem_read16(cpu,seg,off+8);
    w->box=(PanelRect){(int16_t)mem_read16(cpu,seg,off+0x96),
                       (int16_t)mem_read16(cpu,seg,off+0x98),
                       mem_read16(cpu,seg,off+0xbe),mem_read16(cpu,seg,off+0xc0)};
    *next=mem_read32(cpu,seg,off+0xee);
    if (w->box.x<0) { w->box.w+=w->box.x; w->box.x=0; }
    if (w->box.y<0) { w->box.h+=w->box.y; w->box.y=0; }
    return w->box.w>0 && w->box.h>0 &&
           w->box.x+w->box.w<=320 && w->box.y+w->box.h<=200;
}

static void region(PanelRect guest, PanelRect display)
{
    if (layout.count<(unsigned)(sizeof layout.regions/sizeof *layout.regions))   /* (many windows over the inventory: the rest go unmapped) */
        layout.regions[layout.count++]=(PanelRegion){guest,display};
}

enum { INVENTORY_WINDOW=13500, ITEM_WINDOW=15502 };
static unsigned inventory_window;
/* Below the windows on top: the inventory or the item box over it (base_id);
 * the windows above them; where the inventory's own regions start. */
static unsigned base_id, item_window, inventory_first;
static PanelRect item_box;
static struct { PanelRect boxes[WINDOW_STACK]; unsigned count; } overlays;
static int sequel;
/* The weapons' damage lines, each member's own: a right-click on another's portrait prints that one's under its menu,
 * while the sheet stays (sheet_member). */
typedef struct {
    unsigned owner, window;
    int last_y, count;
    struct { int row; char small[32], large[32]; } rows[8];
} Attacks;
static Attacks attacks[4];
static struct {
    unsigned window;
    char text[64];
    uint8_t wrap[6][48], under[7][48];
} weapon_names[7];
static struct { unsigned window, set; char text[64]; } natural_rows[7];
static int kreen,zero_psp;
static uint8_t inventory_back[320*200];
static int have_inventory_back;
/* The last few pictures of the inventory with nothing over it. The game draws
 * an item box a picture before it lists its window, so the newest of them can
 * hold the box: under a box, the newest one without it is the board. */
enum { BACK_HISTORY=4 };
/* (dots beside the item box that tell another character's board from one lit icon: a lit icon has about 60) */
enum { OTHER_BOARD=300 };
static uint8_t back_history[BACK_HISTORY][320*200];
static unsigned back_count,back_newest,back_item;
static PanelRect back_box;
static uint8_t item_back[320*200];
/* The lines the game printed in the open item box, where it printed them. */
enum { BOX_LINES=16 };
typedef struct { int x,y; char text[64]; } BoxLine;
typedef struct { BoxLine lines[BOX_LINES]; unsigned count; } BoxText;
/* One drawing of the box is one batch of lines: its item (main) or, after
 * INFO, who can use it (info, kept on the board until another item opens). */
static BoxText box_main,box_info,box_incoming;
static unsigned box_lines_window;
static int box_showing_info,box_closed;
static uint64_t box_last_line;
static uint16_t item_pic[18*18];
static int have_item_pic,item_pic_rows;
static int have_item_back,stats_region=-1;
static uint8_t pending[2][320*200];
static unsigned pending_count;

/* Loader widesheet.py replaces all four records atomically. Compare the
 * native sheet before using a row, including after loads and party changes. */
typedef struct {
    uint8_t identity[72], languages;
    char classes[64], kit[384];
} PartyText;
static PartyText party_text[4];
static const PartyText *selected_text;
static int8_t natural_hit[4][2];
/* (each row's birthday and the year it was born in, the Merchants' Calendar's, after the natural attacks:
 * "16 Fortuary", "Friend's Defiance"; empty from a Loader before them) */
typedef struct { char day[24], year[40]; } BornText;
static BornText born_text[4];
static const int8_t *selected_hit;

/* Loader widesheet.py's weapon rows (DS_WIDE_ITEMS): by the name the item
 * box shows, the weapon's kind, the hands each party member needs, its
 * trait and what it is; and the names of the half-giants who hold a two-handed weapon in
 * one hand. */
typedef struct {
    char name[32],kind[24];
    uint8_t hands[4];
    char heading[24],sentence[224],info[224],blurb[128],full[40];
} ItemRow;
static ItemRow item_rows[512];
static unsigned item_row_count,board_member;
static char one_hand_names[4][16];

/* What the Loader says each item does (itempowers.py): rows of a label and its words, by the
 * item's type, name, power, charges and plus, so two items of one name have their own. It follows the
 * item rows in their file, as "PWR1"; a Loader before it ends there. */
enum { POWER_ROWS=6, POWER_ITEMS=1024 };
typedef struct { uint16_t type,name,power; int16_t charges,plus; } PowerKey;
typedef struct { PowerKey key; struct { char label[14],value[96]; } rows[POWER_ROWS]; } ItemPowers;
static ItemPowers item_powers[POWER_ITEMS];
static unsigned item_powers_count,screens_ds;
static PowerKey box_item;   /* (the item whose box is up) */
static int box_item_known;

/* What an item is, where that isn't its name's row: Shattered Lands' spell scrolls and the story's are all named
 * "Scroll" (issue 579). By type and name, after the powers, as "TXT1"; a Loader before it ends there. */
typedef struct { uint16_t type,name; char blurb[128]; } ItemText;
static ItemText item_texts[64];
static unsigned item_texts_count;

static void read_item_texts(SDL_RWops *file)
{
    char mark[4];
    uint16_t count=0;
    if (SDL_RWread(file,mark,4,1)!=1 || memcmp(mark,"TXT1",4) || SDL_RWread(file,&count,2,1)!=1) return;
    while (item_texts_count<count && item_texts_count<sizeof item_texts/sizeof *item_texts) {
        ItemText *t=&item_texts[item_texts_count];
        if (SDL_RWread(file,t,sizeof *t,1)!=1) break;
        t->blurb[127]=0;
        item_texts_count++;
    }
}

static void read_item_powers(SDL_RWops *file)
{
    char mark[4];
    uint16_t count=0;
    if (SDL_RWread(file,mark,4,1)!=1 || memcmp(mark,"PWR1",4) || SDL_RWread(file,&count,2,1)!=1) return;
    while (item_powers_count<count && item_powers_count<POWER_ITEMS) {
        ItemPowers *p=&item_powers[item_powers_count];
        if (SDL_RWread(file,p,sizeof *p,1)!=1) break;
        for (int i=0;i<POWER_ROWS;i++) p->rows[i].label[13]=p->rows[i].value[95]=0;
        item_powers_count++;
    }
    if (item_powers_count==count) read_item_texts(file);
}

/* The item the box is being filled for: its number is the filling routine's own argument, [BP+6]
 * where it prints a line (Shattered Lands' 8C1A1h, Ravager's 9A4FEh). */
static void read_box_item(CPU *c)
{
    unsigned item=mem_read16(c,c->ss,c->bp+6), size=sequel?23:21;
    unsigned table=mem_read32(c,screens_ds,sequel?0x19c1:0x165d);
    uint32_t at=(((table>>16)<<4)+(table&0xffff)+item*size)&0xfffff;
    box_item_known=0;
    if (!screens_ds || !table || item>=9999 || !guest_data(at,size)) return;
    const uint8_t *r=c->mem+at;
    box_item.type=(uint16_t)(r[10]|r[11]<<8);
    unsigned name=sequel?0x14:0x12;
    box_item.name=(uint16_t)(r[name]|r[name+1]<<8);
    box_item.power=sequel?(uint16_t)(r[16]|r[17]<<8):r[15];
    box_item.charges=sequel?(int16_t)(r[14]|r[15]<<8):(int8_t)r[14];
    box_item.plus=(int8_t)r[name+2];
    box_item_known=1;
    if (wide_env("DS_WIDE_ITEM_TRACE"))
        fprintf(stderr,"[item-box] item %u: type %u name %u power %u charges %d plus %d\n",item,box_item.type,
                box_item.name,box_item.power,box_item.charges,box_item.plus);
}

static const ItemPowers *powers_of_box(void)
{
    for (unsigned i=0;box_item_known && i<item_powers_count;i++)
        if (!memcmp(&item_powers[i].key,&box_item,sizeof box_item)) return &item_powers[i];
    return NULL;
}

/* The words of the item whose box is up: its type's, or else its name's ROW's. NULL: none. */
static const char *blurb_of_box(const ItemRow *row)
{
    for (unsigned i=0;box_item_known && i<item_texts_count;i++)
        if (item_texts[i].type==box_item.type && item_texts[i].name==box_item.name) return item_texts[i].blurb;
    return row && row->blurb[0]?row->blurb:NULL;
}

static void read_item_rows(void)
{
    static uint64_t next_read;
    const char *path=wide_env("DS_WIDE_ITEMS");
    uint64_t now=host_us();
    if (!path || !*path || now<next_read) return;
    next_read=now+150000;
    SDL_RWops *file=SDL_RWFromFile(path,"rb");
    char header[4];
    uint16_t count=0;
    item_row_count=item_powers_count=item_texts_count=0;
    int version=0;   /* (DSI3 adds the full name; DSI4 gives the trait 224 letters on the
                      * board, its whole effect; a DSI2 Loader's rows end at the blurb) */
    if (file && SDL_RWread(file,header,4,1)==1 && !memcmp(header,"DSI",3) &&
        header[3]>='2' && header[3]<='4' && (version=header[3]-'0') &&
        SDL_RWread(file,one_hand_names,sizeof one_hand_names,1)==1 &&
        SDL_RWread(file,&count,2,1)==1) {
        if (count>512) count=512;
        const unsigned short_sentence=96;
        size_t head=offsetof(ItemRow,sentence);
        size_t sentence=version>=4?sizeof item_rows[0].sentence:short_sentence;
        size_t rest=(version>=3?offsetof(ItemRow,full)+sizeof item_rows[0].full:offsetof(ItemRow,full))
                    -offsetof(ItemRow,info);
        while (item_row_count<count) {
            ItemRow *r=&item_rows[item_row_count];
            memset(r,0,sizeof *r);
            if (SDL_RWread(file,r,head,1)!=1 || SDL_RWread(file,r->sentence,sentence,1)!=1 ||
                SDL_RWread(file,r->info,rest,1)!=1) break;
            r->name[31]=r->kind[23]=r->heading[23]=r->info[223]=r->blurb[127]=r->full[39]=0;
            r->sentence[sentence-1]=0;
            item_row_count++;
        }
        for (unsigned i=0;i<4;i++) one_hand_names[i][15]=0;
        if (item_row_count==count) read_item_powers(file);
    }
    { /* (each change logged, as for the party's file: a player's dsun.log says whether it came) */
        static int said=-2;
        int now_state=!file?-1:(int)item_row_count;
        if ((now_state<0)!=(said<0) || (now_state==0)!=(said==0)) {
            fprintf(stderr,"[wide-sheet] the Loader's item file %s: %s, %u rows\n",path,!file?"missing":version?"read":"unreadable",item_row_count);
        }
        said=now_state;
    }
    if (file) SDL_RWclose(file);
}

/* Letters and digits only, in lower case: the box's name however it wrapped. */
static void name_key(char *out,size_t size,const char *text)
{
    size_t n=0;
    for (;*text && n+1<size;text++) {
        char c=*text;
        if (c>='A' && c<='Z') c+=32;
        if ((c>='a' && c<='z') || (c>='0' && c<='9')) out[n++]=c;
    }
    out[n]=0;
}

/* The row whose name begins the box's (the box adds the plus: "Long Sword +1"). */
/* The thief gear lines the helpers add to an item's box (DSCLOG's and DSCLOG2's ib_hide,
 * ib_quiet, ib_belt, ib_elf_*, ib_climb): a skill's short name, then its bonus or chance. */
static const char *const thief_skills[][2]={
    {"Hide","Hide in shadows"},{"Silent","Move silently"},{"Pick","Pick pockets"},
    {"Lock","Open locks"},{"Climb","Climb walls"}};
static const char *thief_skill_name(const char *word)
{
    for (unsigned i=0;i<sizeof thief_skills/sizeof *thief_skills;i++)
        if (!strcmp(word,thief_skills[i][0])) return thief_skills[i][1];
    return NULL;
}
static int thief_line(const char *t)
{
    for (const char *q=t;q;) {
        const char *sp=strchr(q,' ');
        char word[16];
        if (!sp || sp-q>=(long)sizeof word) return 0;
        memcpy(word,q,(size_t)(sp-q)); word[sp-q]=0;
        if (!thief_skill_name(word) || !(sp[1]=='+' || (sp[1]>='0' && sp[1]<='9'))) return 0;
        q=strstr(sp,", ");
        if (q) q+=2;
    }
    return 1;
}

static const ItemRow *item_row_for(const char *shown)
{
    char want[160],key[40];
    const ItemRow *best=NULL;
    size_t best_len=0;
    name_key(want,sizeof want,shown);
    for (unsigned i=0;i<item_row_count;i++) {
        name_key(key,sizeof key,item_rows[i].name);
        size_t n=strlen(key);
        if (n>best_len && !strncmp(want,key,n)) { best=&item_rows[i]; best_len=n; }
    }
    if (best) return best;
    /* (a stack's count leads its name, "24 Arrows"; and a name the box
     * cuts short, "Vult", is the start of the Loader's whole one) */
    const char *after=shown;
    while (*after>='0' && *after<='9') after++;
    if (after>shown && *after==' ') return item_row_for(after+1);
    size_t w=strlen(want);
    if (w>=4)
        for (unsigned i=0;i<item_row_count;i++) {
            name_key(key,sizeof key,item_rows[i].name);
            if (!strncmp(want,key,w)) return &item_rows[i];
        }
    return NULL;
}

/* The member the sheet shows. A right-click on another's portrait names that one at once, yet the game draws the
 * sheet anew only once its menu (EDIT NAME, DROP, DUAL) shuts: until then our lines stay with the sheet's own. The
 * menu is up some 20 ms after the click, so another member's lines wait for a tenth of a second. */
static unsigned sheet_member(CPU *cpu)
{
    static unsigned shown=4;
    static uint64_t looked,since;
    unsigned member=wide_inventory_member(cpu);
    uint64_t now=host_us();
    if (now-looked>500000) shown=member;   /* (the inventory just opened) */
    looked=now;
    if (member==shown || overlays.count) since=now;
    else if (now-since>100000) shown=member;
    if (shown>=4) shown=member;
    return shown;
}

static void read_party_text(CPU *cpu,unsigned ds)
{
    static uint64_t next_read;
    static const char *party_file="not read yet";
    static uint64_t party_read_at;
    unsigned member=sheet_member(cpu);
    board_member=member<4?member:0;
    read_item_rows();
    const char *path=wide_env("DS_WIDE_SHEETS");   /* (not the item file's name, asked for just before: wide_env) */
    unsigned bytes=sequel?0x48:0x47;
    unsigned table=mem_read32(cpu,ds,sequel?0x19c5:0x1661);
    unsigned at=(table>>16)*16+(table&0xffff)+member*bytes;
    if (!table || member>=4 || !guest_data(at,bytes)) return;
    kreen=cpu->mem[at+(sequel?0x12:0x18)]==8;
    zero_psp=!cpu->mem[at+12] && !cpu->mem[at+13];
    if (!path || !*path) return;
    uint64_t now=host_us();
    if (now>=next_read) {
        next_read=now+150000;
        /* The whole file in one read, then checked: a failed or short read keeps the last good copy
         * (Daaki's Windows dsun.log, 2026-12-08: "file not the Loader's" once, the lines then gone),
         * and each change of state is logged with what was found, so a player's log says why. */
        static uint8_t buf[4+sizeof party_text+sizeof natural_hit+sizeof born_text];
        static char said_state[160];
        char state[160];
        SDL_ClearError();
        SDL_RWops *file=SDL_RWFromFile(path,"rb");
        Sint64 size=file?SDL_RWsize(file):-1;
        size_t got=file?SDL_RWread(file,buf,1,sizeof buf):0;
        if (file) SDL_RWclose(file);
        if (!file)
            snprintf(state,sizeof state,"missing (%s)",SDL_GetError());
        else if (got<4+sizeof party_text || memcmp(buf,"DSS1",4))
            snprintf(state,sizeof state,"unreadable (%u of %lld bytes read, begins %02X %02X %02X %02X; %s)",(unsigned)got,
                     (long long)size,got>0?buf[0]:0,got>1?buf[1]:0,got>2?buf[2]:0,got>3?buf[3]:0,SDL_GetError());
        else {
            snprintf(state,sizeof state,"read");
            memcpy(party_text,buf+4,sizeof party_text);
            if (got>=4+sizeof party_text+sizeof natural_hit) memcpy(natural_hit,buf+4+sizeof party_text,sizeof natural_hit);
            else memset(natural_hit,-128,sizeof natural_hit);
            if (got==sizeof buf) memcpy(born_text,buf+4+sizeof party_text+sizeof natural_hit,sizeof born_text);
            else memset(born_text,0,sizeof born_text);
            party_read_at=now;
        }
        if (strcmp(state,said_state)) {
            strcpy(said_state,state);
            fprintf(stderr,"[wide-sheet] the Loader's file %s: %s\n",path,state);
        }
        party_file=strcmp(state,"read")?"not read now":"read";
        /* (gone for good, the Loader closed: its old rows aren't kept past 3 seconds) */
        if (strcmp(state,"read") && now-party_read_at>3000000) {
            memset(party_text,0,sizeof party_text);
            memset(natural_hit,-128,sizeof natural_hit);
            memset(born_text,0,sizeof born_text);
        }
    }
    /* The row is the one whose sheet is this one: the Loader numbers its rows by creature, the
       sheet table by sheet, and its copy is up to a pass old (a few changed bytes: hit points,
       points, a timer), so the closest sheet wins if few bytes differ. */
    int best=-1;
    unsigned best_diff=9,diffs[4]={0,0,0,0};
    int valid=0;
    for (int r=0;r<4;r++) {
        PartyText *row=&party_text[r];
        if (!row->classes[0] || row->classes[sizeof row->classes-1] || row->kit[sizeof row->kit-1]) continue;
        valid++;
        unsigned diff=0;
        for (unsigned i=0;i<bytes;i++) diff+=cpu->mem[at+i]!=row->identity[i];
        diffs[r]=diff;
        if (diff<best_diff || (diff==best_diff && r==(int)member)) { best=r; best_diff=diff; }
    }
    /* (a copy that has drifted further, a long play's sheet with more bytes moved than a pass
     * explains: the member's own row still, if its race, classes and kit are the sheet's) */
    if (best<0 && member<4 && party_text[member].classes[0] && !party_text[member].classes[sizeof party_text[member].classes-1]
        && !party_text[member].kit[sizeof party_text[member].kit-1]) {
        const uint8_t *id=party_text[member].identity;
        unsigned race=sequel?0x12:0x18,classes=sequel?0x1b:0x21,kit=sequel?0x3d:0x43;
        if (cpu->mem[at+race]==id[race] && !memcmp(cpu->mem+at+classes,id+classes,3) && cpu->mem[at+kit]==id[kit])
            best=(int)member;
    }
    if (best>=0) {
        selected_text=&party_text[best];
        selected_hit=natural_hit[best];
    } else if (path && *path) {
        static uint64_t said;
        if (!said || now-said>60000000ull) {
            said=now;
            /* (why, so a player's dsun.log says which half failed: the Loader's file, or the match) */
            fprintf(stderr,"[wide-sheet] member %u matches none of the Loader's sheets (file %s, %d rows with text, "
                    "bytes differing %u %u %u %u of %u)\n",member,party_file,valid,diffs[0],diffs[1],diffs[2],diffs[3],bytes);
        }
    }
}

/* The open item, on a parchment docked where the character sheet is (the
 * board Daaki approved on 2026-12-04): the box's own picture, its name
 * carved, its lines as labelled rows, and who can use it once INFO is pressed.
 * The box's controls keep their exact hit boxes where the board shows them. */
static const PanelRect item_parchment={976,92,912,776};
enum { ITEM_PIC_X=12, ITEM_PIC_Y=11, ITEM_PIC=18 };
static PanelRect item_info_guest(PanelRect box) { return (PanelRect){box.x+box.w-38,box.y+box.h-15,28,11}; }
static PanelRect item_power_guest(PanelRect box) { return (PanelRect){box.x+box.w-36,box.y+10,20,20}; }
static const PanelRect item_info_display={1712,786,140,55};
static const PanelRect item_power_display={1752,132,100,100};

static void item_regions(PanelRect box)
{
    region(item_info_guest(box),item_info_display);
    region(item_power_guest(box),item_power_display);
    /* The rest of the parchment is one plain spot of the box (a click there
     * closes it, as on the box), never its controls: a press on a shelf cell
     * that opened the box must not land on its power square. */
    region((PanelRect){box.x+50,box.y+40,1,1},item_parchment);
}

/* A window over the inventory opens where its corner is on the wide board
 * (the portrait menu by the portraits, a spell's text by the item), at the
 * interface's 5x, kept on the screen. */
static PanelRect overlay_display(PanelRect box)
{
    int gx=box.x,gy=box.y,x,y;
    if (gy>=179) { x=277+(gx-48)*5; y=886+(gy-179)*5; }
    else if (gx<48) { x=22+gx*4; y=86+gy*4; }
    else if (gx<232) { x=214+(gx-48)*4; y=86+gy*4; }
    else { x=1542+(gx-232)*4; y=86+gy*4; }
    int w=box.w*WINDOW_SCALE,h=box.h*WINDOW_SCALE;
    if (x+w>WIDE_OUTPUT_W-20) x=WIDE_OUTPUT_W-20-w;
    if (y+h>1080-20) y=1080-20-h;
    if (x<20) x=20;
    if (y<20) y=20;
    return (PanelRect){x,y,w,h};
}

/* A trader's shop has the whole screen and wipes the talk's box: what is said after it starts afresh. */
static void shop_wipes_speech(void)
{
    if (wide_shop_ready()) fresh_speech=1;
}

static int inventory_layout(unsigned ptr, Window item, unsigned above)
{
    if (!above) shop_wipes_speech();
    if (!inventory_art_load()) return 0;
    if (item.id && !have_inventory_back) return 0;
    /* (the windows on top first: the first region a click is in wins) */
    for (unsigned i=0;i<above;i++) region(overlays.boxes[i],overlay_display(overlays.boxes[i]));
    if (item.id) item_regions(item.box);
    else {
        inventory_window=ptr;
        if (wide_shop_ready()) {
            PanelRect face,sell,more;
            if (!inventory_shop_rects(&face,&sell,&more)) return 0;
            int scale=face.w>50?3:4;
            region(face,(PanelRect){1100-face.w*scale/2,220,face.w*scale,face.h*scale});
            region(sell,(PanelRect){1100-sell.w*2,446,sell.w*4,sell.h*4});
            if (wide_shop_more()) region(more,shelf_more_button());
        } else {
            stats_region=(int)layout.count;
            region((PanelRect){232,0,88,179},(PanelRect){1542,86,352,716});
        }
    }
    inventory_first=layout.count;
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

/* The inventory anywhere in the window list: the item box straight above it
 * (the docked parchment), and every window above those (the spell text from a
 * scroll or the power square, INFO's list, the portrait menu, a shop's
 * question) over the wide board at the interface's 5x, not the whole screen
 * back at 4:3. */
static int inventory_stack(CPU *cpu,unsigned ds,unsigned ptr,unsigned n)
{
    Window list[WINDOW_STACK];
    unsigned ptrs[WINDOW_STACK],count=0;
    (void)ds;
    for (unsigned i=0;i<n && count<WINDOW_STACK;i++) {
        ptrs[count]=ptr;
        if (!get_window(cpu,ptr,&list[count],&ptr)) break;
        if (list[count++].id==INVENTORY_WINDOW) break;
    }
    if (!count || list[count-1].id!=INVENTORY_WINDOW) return 0;
    unsigned k=count-1;
    int item=k>=1 && list[k-1].id==ITEM_WINDOW;
    unsigned above=item?k-1:k;
    overlays.count=0;
    for (unsigned i=0;i<above;i++) overlays.boxes[overlays.count++]=list[i].box;
    item_box=item?list[k-1].box:(PanelRect){0,0,0,0};
    item_window=item?ptrs[k-1]:0;
    if (!inventory_layout(ptrs[k],item?list[k-1]:(Window){0},overlays.count)) {
        overlays.count=0;
        return 0;
    }
    base_id=item?ITEM_WINDOW:INVENTORY_WINDOW;
    if (!item) box_closed=1;   /* (the next box's lines start afresh, even in the same window) */
    return 1;
}

static int speaker(unsigned id) { return id==3007 || id==12500; }
static int replies(unsigned id) { return id==3008 || id==12501; }
/* A reply list on the map alone, its speaker's box closed: after the Silt Sea skimmer's "Each party member receives ...
 * experience points!" the next list has no words over it. (It came at the interface's scale, small and unnumbered.) */
static int bare_replies(const Window *w,const Window *under,unsigned n)
{
    return replies(w->id) && n==2 && !speaker(under->id) && under->box.w==320 && under->box.h==200;
}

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

enum { MENU_WINDOW=10500, OPTIONS_WINDOW=16500 };   /* the game menu; the options it opens */
static uint64_t menu_seen;                          /* when it was last found open */
uint64_t wide_menu_seen(void) { return menu_seen; }
static PanelRect menu_box;                          /* the menu's, while the game's screen still has it drawn */
enum { MAP_WINDOW=3001, MAP_WINDOW_WAKE=19501, LOOK_WINDOW=3020, LOOK_SIZE=700 };
static char look_text[LOOK_SIZE],look_details[LOOK_SIZE];

/* The Loader sends a summary followed by sentences about defences and
 * special attacks. Keep the summary beside the native rows and let the
 * longer description use the whole width below them. */
static void look_description(const char *full)
{
    look_text[0]=0;
    const char *stats=strstr(full,": HP ");
    const char *body=stats?strstr(stats,". "):NULL;
    if (!body) {
        strcpy(look_details,full);
        return;
    }
    stats+=2;
    memcpy(look_text,stats,body-stats);
    look_text[body-stats]=0;
    strcpy(look_details,body+2);
    for (char *p=look_details;*p;p++)
        if (*p=='.' && p[1]==' ') p[1]='\n';
    /* One field per line. The Loader writes percentages as " pct" for
     * the DOS dialogue printer. The wide font can print the sign. */
    char *out=look_text;
    for (const char *p=look_text;*p;) {
        if (!strncmp(p,", magic resistance 0 pct",24)) p+=24;
        else if (!strncmp(p,", magic resistance 0%",21)) p+=21;
        else if (!strncmp(p,", ",2)) { *out++='\n'; p+=2; }
        else if (!strncmp(p,"magic resistance ",17)) { memcpy(out,"MR ",3); out+=3; p+=17; }
        else if (!strncmp(p," pct",4)) { *out++='%'; p+=4; }
        else if (!strncmp(p," attacks a round",16)) { memcpy(out," APR",4); out+=4; p+=16; }
        else if (!strncmp(p," attack a round",15)) { memcpy(out," APR",4); out+=4; p+=15; }
        else if (out>look_text && out[-1]=='\n' && *p>='a' && *p<='z') *out++=*p++-'a'+'A';
        else *out++=*p++;
    }
    *out=0;
}

/* The game's current Look target is a map thing. Resolve it through the same
 * three-byte combatant table as the Look routine, excluding party members. */
static void read_look(CPU *cpu,unsigned ds,int ravager)
{
    look_text[0]=look_details[0]=0;
    /* Only the Loader's monster details option enables the wider window. */
    unsigned hdr=g_game->tsr_code;
    if (!hdr || hdr*16+1836>MEM_SIZE || memcmp(cpu->mem+hdr*16,ravager?"DSCLOGR1":"DSCLOGvf",8) ||
        !mem_read16(cpu,hdr,160)) return;

    unsigned who=mem_read16(cpu,ds,ravager?0x8ca:0x844);
    if (who>=(ravager?RAV_THINGS_MAX:SL_THINGS_MAX)) return;
    unsigned seg=g_game->entry_cs+(ravager?0x3f49:0x3972);
    unsigned off=(ravager?0xc33:0xc36)+3*who;
    unsigned id=mem_read16(cpu,seg,off+1);
    if (mem_read8(cpu,seg,off)!=2 || id<4 || id>=512) return;

    /* DSCLOG and DSCLOG2 keep the longer description for the dialogue
     * after Look closes. Only use a completed reply for this target. */
    char armour[16]="";
    int met=-1;
    if (mem_read16(cpu,hdr,154)!=who || mem_read16(cpu,hdr,150)!=mem_read16(cpu,hdr,152)) return;
    unsigned tail=mem_read16(cpu,hdr,1834), full=mem_read16(cpu,hdr,158);
    unsigned at=tail*16+full;
    if (tail && full && at+LOOK_SIZE<=MEM_SIZE && cpu->mem[at] && memchr(cpu->mem+at,0,LOOK_SIZE)) {
        look_description((const char *)cpu->mem+at);
        return;
    }
    /* Ordinary enemies only get a short reply. Preserve the Loader's
     * counted AC when moving its HP and THAC0 rows into the summary, and
     * the magic resistance that spells meet (mod issue 1961): its first line,
     * after a 1, none when it is 0. The sheet's leaves out an amulet. */
    unsigned base=hdr*16-mem_read16(cpu,hdr,20),short_off=mem_read16(cpu,hdr,156);
    if (short_off && base<MEM_SIZE && base+short_off+80<=MEM_SIZE) {
        const char *line=(const char *)cpu->mem+base+short_off;
        const char *ac=memchr(line,0,80)?strstr(line," AC"):NULL;
        int score;
        if (ac && sscanf(ac," AC%4d",&score)==1) {
            snprintf(armour,sizeof armour,"AC %d\n",score);
            if (*line!=1 || sscanf(line+1,"MR%4d",&met)!=1) met=0;
        }
    }

    unsigned creatures=mem_read32(cpu,ds,ravager?0x19c9:0x1665);
    unsigned sheets=mem_read32(cpu,ds,ravager?0x19c5:0x1661);
    unsigned stride=ravager?0x31:0x3a;
    unsigned rec=(creatures>>16)*16+(creatures&65535)+id*stride;
    if (!creatures || !sheets || !guest_data(rec,stride)) return;
    const uint8_t *c=cpu->mem+rec;
    unsigned index=c[4]+256*c[5];
    stride=ravager?0x48:0x47;
    unsigned sheet=(sheets>>16)*16+(sheets&65535)+index*stride;
    if (!guest_data(sheet,stride)) return;
    const uint8_t *s=cpu->mem+sheet;
    static const char *alignment[]={"","Lawful good","Lawful neutral","Lawful evil",
        "Neutral good","True neutral","Neutral evil","Chaotic good","Chaotic neutral","Chaotic evil"};
    unsigned al=s[ravager?0x14:0x1a];
    unsigned mr=met<0?s[ravager?0x23:0x29]:(unsigned)met;
    char resistance[16]="";
    if (mr) snprintf(resistance,sizeof resistance,"\nMR %u%%",mr);
    int hp=(int16_t)(c[0]+256*c[1]),most=(int16_t)(s[8]+256*s[9]);
    /* Some creatures start with more than their sheet's most: "21/10". The Loader's own lines say 21/21. */
    snprintf(look_text,sizeof look_text,"HP %d/%d\n%sTHAC0 %d%s%s%s",hp,most>hp?most:hp,armour,(int8_t)c[ravager?0x16:0x1f],
             resistance,al && al<=9?"\n":"",al<=9?alignment[al]:"");
}

/* The 92x77 Look window has a live health bar across the top, status
 * rows below it and controls in the last 18 rows. Extend the original
 * artwork between those controls, keeping each button at native scale. */
/* The last status row includes its shadow at y=58. */
enum { LOOK_FOOT=59, LOOK_CONTROLS=77-LOOK_FOOT, LOOK_SPLIT=60,
       LOOK_NATIVE=92, LOOK_COLUMN=96 };   /* the game's own box; the new column beside it */
static PanelRect look_box;
static int look_scale,look_body_y;

static void layout_look(PanelRect box)
{
    if ((!*look_text && !*look_details) || box.w!=92 || box.h!=77 ||
        !conversation_art_load(sequel,g_game->tsr_cs!=0) || !look_background()) return;
    const int width=182;
    int height=box.h;
    PanelRect stats={0,0,(width-LOOK_COLUMN-6)*WINDOW_SCALE,0};
    PanelRect body={0,0,(width-12)*WINDOW_SCALE,0};
    for (look_scale=WINDOW_SCALE;look_scale>=2;look_scale--) {
        look_body_y=LOOK_FOOT;
        for (;look_body_y<=200-LOOK_CONTROLS;look_body_y++) {
            stats.h=(look_body_y-16)*WINDOW_SCALE;
            if (look_status_text(NULL,stats,look_text,0,look_scale)) break;
        }
        if (look_body_y>200-LOOK_CONTROLS) continue;
        height=look_body_y+LOOK_CONTROLS;
        if (!*look_details) break;
        for (height+=6;height<=200;height++) {
            body.h=(height-look_body_y-LOOK_CONTROLS-6)*WINDOW_SCALE;
            if (look_status_text(NULL,body,look_details,0,look_scale)) break;
        }
        if (height<=200) break;
    }
    if (look_scale<2) return;
    int x=WINDOW_LEFT+box.x*WINDOW_SCALE, y=WINDOW_TOP+box.y*WINDOW_SCALE;
    int w=width*WINDOW_SCALE,h=height*WINDOW_SCALE;
    look_box=(PanelRect){SDL_min(x,1880-w),SDL_min(y,1040-h),w,h};
}

/* Map the extra stone to a neutral point in the original status area.
 * Use the same split for drawing and for the game's button hit tests. */
static int look_source(int x,int y,int *sx,int *sy)
{
    int dx=look_box.w/WINDOW_SCALE-92, dy=look_box.h/WINDOW_SCALE-77;
    *sx=x; *sy=y;
    if (y<16) {
        if (x>=6 && x<86+dx) *sx=6+(x-6)*80/(80+dx);
        else if (x>=86+dx) *sx-=dx;
        return 1;
    }
    if (y>=LOOK_FOOT+dy) {
        *sy-=dy;
        if (x<LOOK_SPLIT) return 1;
        if (x>=LOOK_SPLIT+dx) { *sx-=dx; return 1; }
    } else {
        if (y<LOOK_FOOT && x<LOOK_NATIVE) return 1;
        if (x>=89+dx && y<LOOK_FOOT) { *sx-=dx; return 1; }
    }
    *sx=44; *sy=40;
    return 0;
}

static void draw_look(uint32_t *dst,const uint32_t *palette,const uint8_t *live,
                      const uint8_t *mask,PanelRect box)
{
    const uint8_t *stone=look_background();
    int width=look_box.w/WINDOW_SCALE,height=look_box.h/WINDOW_SCALE;
    int colour_index=sequel?0xf3:31;
    int rows[4]={0,1,2,3},hide_mr=0;
    if ((*look_details && *look_text) || strstr(look_text,"\nAC ")) {
        int count=0;
        for (int i=0;i<4;i++) {
            int x=box.x+6,y=box.y+30+7*i;
            if (!look_stat_row(live,colour_index,x,y,"HP") &&
                !look_stat_row(live,colour_index,x,y,"THAC0")) rows[count++]=i;
        }
        while (count<4) rows[count++]=-1;
        hide_mr=look_stat_row(live,colour_index,box.x+60,box.y+23,"MR");
    }
    for (int y=0;y<height;y++) for (int x=0;x<width;x++) {
        int sx,sy;
        unsigned colour;
        int native=look_source(x,y,&sx,&sy);
        if (x>=6 && x<LOOK_NATIVE && y>=31 && y<LOOK_FOOT) {
            int row=(y-31)/7;
            if (rows[row]<0) native=0;
            else sy+=7*(rows[row]-row);
        }
        if (hide_mr && x>=60 && x<LOOK_NATIVE && y>=24 && y<31) native=0;
        if (native) {
            int at=(box.y+sy)*320+box.x+sx;
            /* The rounded corners expose the map at the original location.
             * Never move those pixels with the enlarged frame. */
            if ((sx<6 || sx>=86) && (sy<6 || sy>=71) && !stone[sy*92+sx]) continue;
            if (!mask[at]) continue;
            colour=(unsigned)own_ink_in(live,(unsigned)at);
            /* Keep only the letters of a moved row or of one reaching
             * into the original bevel. Continue the stone behind them.
             * A long name's last letter stays with the name: the bevel,
             * which now stands at the wide box's edge, is the frame's own.
             * The letters are told by the live picture's colors, not by own ink. */
            int letters=y>=16 && y<LOOK_FOOT;
            if (letters && x>=LOOK_NATIVE)
                colour=(unsigned)own_art_ink(stone,92,77,(unsigned)(y*92+sx));
            else if (letters && (((sy!=y || x>=89) &&
                      live[at]!=colour_index && live[at]!=(sequel?0xaf:17)) ||
                     (x>=89 && live[at]==stone[sy*92+sx])))
                colour=(unsigned)own_art_ink(stone,92,77,(unsigned)(y*92+(x>=89?x-80:x)));
        } else {
            sx=x<6?x:x>=width-6?92-width+x:6+(x-6)%80;
            sy=y<LOOK_FOOT?y:y>=height-LOOK_CONTROLS?77-height+y:48+(y-LOOK_FOOT)%10;
            colour=(unsigned)own_art_ink(stone,92,77,(unsigned)(sy*92+sx));
        }
        uint32_t *p=dst+(look_box.y+y*WINDOW_SCALE)*1920+look_box.x+x*WINDOW_SCALE;
        for (int j=0;j<WINDOW_SCALE;j++) for (int i=0;i<WINDOW_SCALE;i++)
            p[j*1920+i]=palette[colour];
    }
    PanelRect area={look_box.x+LOOK_COLUMN*WINDOW_SCALE,look_box.y+16*WINDOW_SCALE,
                    look_box.w-(LOOK_COLUMN+6)*WINDOW_SCALE,look_box.h-(16+LOOK_CONTROLS)*WINDOW_SCALE};
    uint32_t ink=palette[colour_index];
    look_status_text(dst,area,look_text,ink,look_scale);
    if (*look_details) {
        PanelRect body={look_box.x+6*WINDOW_SCALE,look_box.y+(look_body_y+2)*WINDOW_SCALE,
                        look_box.w-12*WINDOW_SCALE,look_box.h-(look_body_y+LOOK_CONTROLS+6)*WINDOW_SCALE};
        look_status_text(dst,body,look_details,ink,look_scale);
    }
}

/* Read the activation list maintained by the window-open/close services. A
 * menu above a known parent must get stock routing. Window extents can change
 * while a conversation is open, so read them with the identities. */
void wide_screens_read(CPU *cpu, unsigned ds, int ravager, int screen)
{
    screens_ds=ds;
    if (wide_env("DS_WIDE_PROBE")) {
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
        int every=wide_env("DS_WIDE_MEMDUMP_EVERY")!=NULL && host_us()>=next_dump; /* (and once a second) */
        if (every) next_dump=host_us()+1000000;
        if (strcmp(line,last) || every) {
            static unsigned dumps;
            const char *dump=wide_env("DS_WIDE_MEMDUMP");   /* the guest's first 1 MB at each change (upper memory too: the far heap's blocks) */
            strcpy(last,line);
            fprintf(stderr,"[wide-probe] %.1f %s\n",host_us()/1e6,line);
            if (dump && *dump) {
                char name[1024];
                snprintf(name,sizeof name,"%s.%u",dump,dumps++);
                FILE *f=fopen(name,"wb");
                int ok=f && fwrite(cpu->mem,1,0x100000,f)==0x100000;
                if (f && fclose(f)) ok=0;
                if (ok) fprintf(stderr,"[wide-probe] memory in %s (DS %04X)\n",name,ds);
                else fprintf(stderr,"[wide-probe] could not write %s\n",name);
            }
        }
    }
    look_box.w=0;
    top_id=base_id=layout.count=windows.count=overlays.count=own_box_count=0;
    board_up=board_top=picks_up=0;
    over_board.count=0;
    stats_region=-1;
    selected_text=NULL;
    selected_hit=NULL;
    kreen=zero_psp=0;
    sequel=ravager;
    if (screen!=2) menu_box.w=0;
    if (screen!=0) wide_creation_read(cpu,ds,ravager,screen);
    if (screen!=2) {
        wide_shop_close();
        inventory_window=replies_window=0;
        have_inventory_back=have_item_back=0;
        memset(attacks,0,sizeof attacks);
        back_count=back_item=0;
        box_closed=1;
        memset(natural_rows,0,sizeof natural_rows);
        memset(weapon_names,0,sizeof weapon_names);
        return;
    }
    unsigned head=ravager?0xa105:0xa12f, ptr=mem_read32(cpu,ds,head);
    unsigned top_ptr=ptr;
    unsigned n=mem_read16(cpu,ds,head-2);
    Window w={0},parent={0};
    if (n<1 || n>64 || !get_window(cpu,ptr,&w,&ptr)) { replies_window=0; return; }
    unsigned parent_ptr=ptr;
    if (n>1 && !get_window(cpu,ptr,&parent,&ptr)) { replies_window=0; return; }
    /* (the speech's box is put before its replies' for the moment its words are drawn: both are still up. Taken for a
     * speech alone, the replies went, and came back a second later as a box that waits to be drawn) */
    if (speaker(w.id) && replies(parent.id)) {
        Window speech=w;
        w=parent; parent=speech;
        top_ptr=parent_ptr;
    }
    if (!replies(w.id)) replies_window=0;
    /* (a window's way out: the games put the map's before it on their list, and then take it off. The whole screen was taken
     * for a window in that moment, and the map's menu button stood bright over the dimmed map) */
    if (n>1 && w.id==(ravager?MAP_WINDOW_WAKE:MAP_WINDOW)) { replies_window=0; return; }
    int bare=bare_replies(&w,&parent,n);
    if (speaker(w.id) || (replies(w.id) && speaker(parent.id)) || bare) {
        if (!conversation_art_load(ravager,g_game->tsr_cs!=0)) return;
        own_boxes[own_box_count++]=w.box;
        if (replies(w.id) && !bare) own_boxes[own_box_count++]=parent.box;
        if (replies(w.id)) region(w.box,(PanelRect){50,1080-w.box.h*5-36,1820,w.box.h*5});
        PanelRect speech=speaker(w.id)?w.box:parent.box;
        if (replies(w.id)) {
            unsigned at=ravager?0x6321:0x5502;
            unsigned first=mem_read8(cpu,ds,at), count=mem_read8(cpu,ds,at+1);
            /* (a reply picked: the game's list is empty at once, and its box can stay up with the replies in it, as when a
             * script ends there. They were the game's own, in other letters: ours stay) */
            if (count || replies_window!=top_ptr) { nchoices=0; answered=speeches; }
            if (count!=reply_count) { reply_count=count; reply_count_since=host_us(); }
            replies_window=top_ptr;
            if (count<=10 && first<count) {
                read_menu_line(cpu,ds,at+2,reply_title);
                for (unsigned i=first;i<count && nchoices<5;i++)
                    read_menu_line(cpu,ds,at+2+51*(i+1),choices[nchoices++]);
            }
        }
        if (!bare) {
            /* (the portrait's framed column: Ravager's stock text starts a pixel past its frame,
             * so a wider column showed the start of each stock line beside our text) */
            int portrait=w.id==3007 || parent.id==3007?56:57;
            if (speech.w<=portrait+20) { layout.count=0;return; }
            if (portrait) region((PanelRect){speech.x,speech.y,portrait,speech.h},
                                 (PanelRect){50,36,portrait*5,speech.h*5});
            speech.x+=portrait;
            speech.w-=portrait;
            region(speech,(PanelRect){50+portrait*5,36,1820-portrait*5,speech.h*5});
        }
    } else if (!inventory_stack(cpu,ds,top_ptr,n)) {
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
            windows.bare[windows.count]=each.id==LOOK_WINDOW;
            windows.over_hud[windows.count]=each.id==MENU_WINDOW;
            if (each.id==MENU_WINDOW) { menu_box=each.box; menu_seen=host_us(); }
            if (creation_window(each.id)) {
                board_up=1;
                board_top|=!i;
            }
            picks_up|=pick_window(each.id);
            if (!board_up) {
                over_board.bare[over_board.count]=windows.bare[windows.count];
                over_board.over_hud[over_board.count]=windows.over_hud[windows.count];
                over_board.boxes[over_board.count++]=each.box;
            }
            windows.boxes[windows.count++]=each.box;
        }
        if (!windows.count) return;
        /* (The options take the menu's place in the list with the menu still drawn: a menu bigger than
         * their box, the Obsidian Edition's, was cut off round it) */
        if (windows.count==1 && w.id==OPTIONS_WINDOW && menu_box.w) {
            windows.bare[1]=0;
            windows.over_hud[1]=1;
            windows.boxes[windows.count++]=menu_box;
        } else if (w.id!=MENU_WINDOW && parent.id!=MENU_WINDOW) menu_box.w=0;
        if (windows.count==1 && w.id==LOOK_WINDOW) {
            read_look(cpu,ds,ravager);
            layout_look(w.box);
        }
        region((PanelRect){0,0,320,200},(PanelRect){WINDOW_LEFT,WINDOW_TOP,320*WINDOW_SCALE,200*WINDOW_SCALE});
    }
    top_id=w.id;
    if (base_id==INVENTORY_WINDOW || base_id==ITEM_WINDOW) {
        own_boxes[own_box_count++]=(PanelRect){0,0,320,200};
        read_party_text(cpu,ds);
    }
}

/* The game's screen word as the wide view goes by it. The main menu's word is 0, and VIEW CHARACTER opened there (CREATE
 * CHARACTERS' roster) leaves it so when it goes on to the inventory: that was the one inventory left at 4:3 (Daaki's
 * film, 30 December 2026). With the inventory in the game's list the word is a window's, 2, as over the map. */
int wide_screen_word(CPU *cpu,unsigned ds,int ravager,int word)
{
    if (word!=0) return word;
    unsigned head=ravager?0xa105:0xa12f, ptr=mem_read32(cpu,ds,head), n=mem_read16(cpu,ds,head-2);
    for (unsigned i=0;i<n && i<WINDOW_STACK;i++) {
        Window w;
        if (!get_window(cpu,ptr,&w,&ptr)) break;
        if (w.id==INVENTORY_WINDOW) return 2;
    }
    return word;
}

int wide_screen_inventory(void) { return top_id==INVENTORY_WINDOW; }
/* A talk's box is up. */
int wide_screen_talk(void) { return layout.count && (speaker(top_id) || replies(top_id)); }
/* The answer's words are in and its replies aren't: the last ones stood under it for a moment (issue 513). The canvas is
 * kept till the script has listed the new ones, one by one, 0.3 s at most: a script that ends there leaves the
 * last ones up. NOW: host_us(). */
enum { ANSWER_US=300000, REPLIES_LISTED_US=50000 };
int wide_screen_answering(uint64_t now)
{
    static uint64_t since;
    static int waits;
    int old=replies(top_id) && nchoices && answered!=speeches;
    if (old && !waits) { waits=1; since=now; }
    if (!old && (!replies(top_id) || now-reply_count_since>=REPLIES_LISTED_US)) waits=0;
    return waits && now-since<ANSWER_US;
}
/* A talk's boxes or the inventory are in the game's list, and not drawn yet (a tenth of a second and more on a slow
 * computer). NOW: host_us(). */
int wide_screen_filling(const uint8_t *live, uint64_t now)
{
    static WindowFill fill;
    return window_filling(&fill,live,own_boxes,layout.count ? own_box_count : 0,now);
}
/* A window over another one was closed, and what it drew is still there. NOW: host_us(). */
int wide_screen_lifting(const uint8_t *live, uint64_t now)
{
    static WindowLift lift;
    WindowStack stack=windows;
    if (base_id) {          /* (over the inventory: a shop's question, INFO's list, the item's box) */
        stack.count=0;
        for (unsigned i=0;i<overlays.count && stack.count<WINDOW_STACK-2;i++) stack.boxes[stack.count++]=overlays.boxes[i];
        if (base_id==ITEM_WINDOW) stack.boxes[stack.count++]=item_box;
        stack.boxes[stack.count++]=(PanelRect){0,0,320,200};
    }
    return window_lifting(&lift,live,&stack,now);
}
int wide_screen_open(void) { return layout.count!=0; }
int wide_screen_plain(void) { return windows.count!=0 && !look_box.w; }
/* The talk boxes are wider than the game's, but their controls (the arrows, MORE) keep the
 * interface's square 5x at the box's right end: stretched with the rest, MORE's arrow ran
 * into the box's bevel. The guest column a display column of region I shows. */
static int talk_box(unsigned i)
{
    return layout.count && top_id && (speaker(top_id) || replies(top_id)) &&
           (i==layout.count-1 || (i==0 && replies(top_id)));
}
static int speech_whole;    /* the speech is drawn as ours, its arrows too */
static int guest_column(unsigned i,PanelRegion r,int col)
{
    /* The controls column at square 5x, its last guest pixel inside the box's bevel (the
     * outer 20, stone): the game draws MORE's arrow to its box's very edge, so the bevel laid
     * over that edge cut the arrow's right side. */
    if (talk_box(i) && col>=r.display.w-CONVERSATION_CONTROLS_WIDTH) {
        int inner=col<r.display.w-CONVERSATION_BEVEL?col:r.display.w-CONVERSATION_BEVEL-1;
        return r.guest.x+r.guest.w-1-(r.display.w-CONVERSATION_BEVEL-1-inner)/5;
    }
    return r.guest.x+col*r.guest.w/r.display.w;
}

int wide_screen_hit(int x,int y,int *gx,int *gy)
{
    hand_x=x; hand_y=y;
    if (look_box.w && panel_contains(look_box,x,y)) {
        look_source((x-look_box.x)/WINDOW_SCALE,(y-look_box.y)/WINDOW_SCALE,gx,gy);
        *gx+=windows.boxes[0].x;
        *gy+=windows.boxes[0].y;
        return 1;
    }
    for (unsigned i=0;i<layout.count;i++) {
        PanelRegion r=layout.regions[i];
        if (!panel_contains(r.display,x,y)) continue;
        int col=x-r.display.x, words=r.display.w-CONVERSATION_CONTROLS_WIDTH;
        /* (the game's own arrows are not up: a click where they'd be is a click on the words, which goes on. Ours,
         * wide_talk_press) */
        if (speech_whole && talk_box(i) && i==layout.count-1 && col>=words) col=words-1;
        *gx=guest_column(i,r,col);
        *gy=r.guest.y+(y-r.display.y)*r.guest.h/r.display.h;
        /* On a redrawn reply, the game is shown its own line of that reply: its lines sit
         * elsewhere than the redrawn ones (Shattered Lands' higher), and a point by height
         * lit, and chose, the reply below. */
        int row=(y-r.display.y-65)/40;
        if (i==0 && replies(top_id) && x-r.display.x<r.display.w-CONVERSATION_CONTROLS_WIDTH &&
            y-r.display.y>=65 && row<(int)nchoices && reply_row_count>=(int)nchoices &&
            reply_row_count-(int)nchoices<=1)
            *gy=reply_rows[row+reply_row_count-(int)nchoices];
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

/* The inventory with nothing over it, its long weapon names' wrapped ends
 * taken off the portrait column (the stock printer wraps at x=320, nine
 * scanlines down: the saved background goes back under the suffix and its
 * shadow). */
/* Whether LIVE still shows the last item box where it stood: right after a
 * box closes, or as the game swaps one box for the next, the list can hold
 * the inventory alone for a picture or two while the old box's pixels are
 * still there; kept, they showed on the wide board (a strip of the old box
 * by the pack, and over the sheet's lines once the box closed). */
static int shows_last_box(const uint8_t *live)
{
    if (!have_item_back || back_box.w<=0 || back_box.h<=0) return 0;
    long same=0,all=0;
    for (int y=back_box.y;y<back_box.y+back_box.h && y<200;y++)
        for (int x=back_box.x;x<back_box.x+back_box.w && x<320;x++) {
            all++;
            same+=item_back[y*320+x]==live[y*320+x];
        }
    return all && same*10>=all*6;
}

static void keep_inventory(const uint8_t *live)
{
    if (shows_last_box(live)) return;
    uint8_t *frame=back_history[back_newest=(back_newest+1)%BACK_HISTORY];
    own_keep(frame,live);
    int ink=!wide_shop_ready() && conversation_art_load(sequel,g_game->tsr_cs!=0) ? inventory_sheet_ink(live) : -1;
    if (ink>=0) for (int n=0;n<7;n++) {
        if (weapon_names[n].window!=inventory_window) continue;
        int y=131+7*n;
        int width=0,valid=1;
        for (int j=0;j<6;j++) for (int x=0;x<48;x++) {
            if (!weapon_names[n].wrap[j][x]) continue;
            if (live[(y+j)*320+x]!=ink) valid=0;
            if (x+2>width) width=x+2;
        }
        if (valid && width) for (int j=0;j<7;j++)
            memcpy(frame+(y+j)*320,weapon_names[n].under[j],width<48?width:48);
    }
    if (back_count<BACK_HISTORY) back_count++;
    own_keep(inventory_back,frame);
    have_inventory_back=1;
    back_item=0;
}

/* How many of FRAME's dots under the item box are the box's own already, in tenths. */
static int shows_box(const uint8_t *frame,const uint8_t *live)
{
    long same=0,all=0;
    for (int y=item_box.y;y<item_box.y+item_box.h && y<200;y++)
        for (int x=item_box.x;x<item_box.x+item_box.w && x<320;x++) {
            all++;
            same+=frame[y*320+x]==live[y*320+x];
        }
    return all ? (int)(same*10/all) : 10;
}

/* How many of the board's dots beside the item box and its shadow differ: another character's board has many, an icon lit
 * under the pointer few. */
static int beside_box(const uint8_t *frame,const uint8_t *live)
{
    int other=0;
    for (int y=0;y<200;y++) for (int x=0;x<320;x++)
        if (x<item_box.x-8 || x>=item_box.x+item_box.w+8 || y<item_box.y-8 || y>=item_box.y+item_box.h+8)
            other+=frame[y*320+x]!=live[y*320+x];
    return other;
}

/* A new item box: the newest kept picture that doesn't already show it. */
static void choose_back(const uint8_t *live)
{
    back_item=item_window;
    back_box=item_box;
    int x0=item_box.x-8,y0=item_box.y-8,x1=item_box.x+item_box.w+8,y1=item_box.y+item_box.h+8;
    if (x0<0) x0=0;
    if (y0<0) y0=0;
    if (x1>320) x1=320;
    if (y1>200) y1=200;
    if (x1<=x0 || y1<=y0) return;
    for (unsigned age=0;age<back_count;age++) {
        const uint8_t *frame=back_history[(back_newest+BACK_HISTORY-age)%BACK_HISTORY];
        if (shows_box(frame,live)<6) {
            own_keep(inventory_back,frame);
            break;
        }
    }
    /* (Opened right after a switch to another character, the kept pictures are all the last one's: half of their things stood
     * under the box, a magic cloak's shine on a plain cloak. The pictures still waiting are the new one's.) */
    int other=have_inventory_back ? beside_box(inventory_back,live) : 64000;
    for (int n=pending_count-1;n>=0 && other>=OTHER_BOARD;n--)
        if (shows_box(pending[n],live)<3 && beside_box(pending[n],live)*2<other) {
            keep_inventory(pending[n]);
            back_item=item_window;
            break;
        }
}

/* The windows over the inventory or the item box, each at its own place at
 * 5x over the wide board. Where a window's ragged edge shows what was under
 * it (the board's own picture), the wide board shows instead; and a soft
 * shadow, not the game's black block, which belonged to the 4:3 screen. */
static void paint_overlays(uint32_t *dst,const uint32_t *palette,const uint8_t *live,const uint8_t *under)
{
    static uint8_t state[64000];     /* 0 what was under, 1 the window, 2 its drop shadow */
    static uint16_t queue[64000];
    for (unsigned w=overlays.count;w>0;w--) {
        PanelRect b=overlays.boxes[w-1];
        PanelRect d=overlay_display(b);
        for (int y=b.y;y<b.y+b.h;y++) memset(state+y*320+b.x,1,(size_t)b.w);
        /* What still shows the picture under the window, in from its edges;
         * then the game's own black drop shadow along its right and bottom
         * (inside the window's box), from there or from the edges. */
        for (int pass=0;pass<2;pass++) {
            unsigned head=0,tail=0;
#define FREE(I,X,Y) (pass==0 ? live[I]==under[I] : \
                     !(palette[live[I]]&0xffffff) && ((X)>=b.x+b.w-WINDOW_SHADOW-4 || (Y)>=b.y+b.h-WINDOW_SHADOW-4))
            for (int y=b.y;y<b.y+b.h;y++) for (int x=b.x;x<b.x+b.w;x++) {
                int i=y*320+x;
                if (state[i]!=1 || !FREE(i,x,y)) continue;
                int edge=x==b.x || y==b.y || x==b.x+b.w-1 || y==b.y+b.h-1 ||
                         !state[i-1] || !state[i+1] || !state[i-320] || !state[i+320];
                if (edge) { state[i]=pass?2:0; queue[tail++]=(uint16_t)i; }
            }
            while (head<tail) {
                int i=queue[head++],x=i%320,y=i/320;
                int next[4]={x>b.x?i-1:-1,x<b.x+b.w-1?i+1:-1,y>b.y?i-320:-1,y<b.y+b.h-1?i+320:-1};
                for (int k=0;k<4;k++) {
                    int n=next[k];
                    if (n<0 || state[n]!=1 || !FREE(n,n%320,n/320)) continue;
                    state[n]=pass?2:0;
                    queue[tail++]=(uint16_t)n;
                }
            }
#undef FREE
        }
        /* (the shadow as a shade over the wide board, not the 4:3 screen's black block) */
        for (int y=b.y;y<b.y+b.h;y++) for (int x=b.x;x<b.x+b.w;x++) {
            int i=y*320+x;
            if (!state[i]) continue;
            uint32_t c=palette[own_ink_in(live,(unsigned)i)];
            for (int dy=0;dy<WINDOW_SCALE;dy++) for (int dx=0;dx<WINDOW_SCALE;dx++) {
                uint32_t *out=&dst[(d.y+(y-b.y)*WINDOW_SCALE+dy)*1920+d.x+(x-b.x)*WINDOW_SCALE+dx];
                *out=state[i]==2 ? 0xff000000|((*out>>1)&0x7f7f7f) : c;
            }
        }
    }
}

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

/* Under the message bar: the member's classes in white, a priest's class (cleric, druid, ranger)
 * in its sphere's colour as the game's VIEW CHARACTER screen writes it, with no "(water)" after
 * it (Daaki, 2026-12-08); then the kits in gold, at the board's size: a kit line too long for
 * its row keeps each kit's name and drops what follows its comma (", dormant until ..."), and
 * only what still can't fit is written smaller. */
static const struct { const char *name; uint32_t ink[2]; } spheres[]={   /* (each game's own, read off its screen) */
    {" (air)",{0xff287dc7,0xff6d59f3}},{" (earth)",{0xff9e6d00,0xff864d28}},
    {" (fire)",{0xffd74128,0xffff0000}},{" (water)",{0xff69a671,0xff04ae20}},
};

static void character_names(uint32_t *dst,const PartyText *row)
{
    const int x=242, width=690;
    const uint32_t white=0xfff8f4dd, gold=0xffffdf40;
    PanelRect kit_area={x,841,width,54};
    char kit[sizeof row->kit];
    snprintf(kit,sizeof kit,"%s",row->kit);
    if (kit[0] && !inventory_text_scaled(NULL,kit_area,kit,0,4)) {   /* (each kit's name alone) */
        char *out=kit;
        for (const char *p=row->kit;*p;) {
            const char *end=strstr(p,"; "),*comma=strchr(p,',');
            size_t keep=end?(size_t)(end-p):strlen(p);
            if (comma && (size_t)(comma-p)<keep) keep=comma-p;
            out+=sprintf(out,"%s%.*s",out==kit?"":"; ",(int)keep,p);
            if (!end) break;
            p=end+2;
        }
    }
    /* (two rows of kits, broken between kits, never in one: the three lines drawn closer and the
     * class line a little higher, so the second row's tails (a "g") stay clear of the purse's
     * frame below, Daaki, 2026-12-08) */
    char rows[2][sizeof kit];
    int two=0;
    if (kit[0] && !inventory_text_scaled(NULL,kit_area,kit,0,4)) {
        char *best=NULL;
        for (char *semi=strstr(kit,"; ");semi;semi=strstr(semi+2,"; ")) {
            snprintf(rows[0],sizeof rows[0],"%.*s",(int)(semi-kit+1),kit);
            if (conversation_line_width(rows[0],4)<=width) best=semi;
        }
        if (best) {
            snprintf(rows[0],sizeof rows[0],"%.*s",(int)(best-kit+1),kit);
            snprintf(rows[1],sizeof rows[1],"%s",best+2);
            two=conversation_line_width(rows[1],4)<=width;
        }
    }
    const int y=two?798:row->kit[0]?802:828;
    char line[sizeof row->classes];
    struct { int start,end; uint32_t ink; } parts[4];
    int count=0;
    size_t n=0;
    for (const char *p=row->classes;*p && n+1<sizeof line && count<4;) {
        const char *end=strstr(p," / ");
        size_t len=end?(size_t)(end-p):strlen(p);
        uint32_t ink=white;
        for (unsigned i=0;i<sizeof spheres/sizeof *spheres;i++) {
            size_t k=strlen(spheres[i].name);
            if (len>k && !strncmp(p+len-k,spheres[i].name,k)) { ink=spheres[i].ink[sequel!=0]; len-=k; break; }
        }
        if (count) n+=snprintf(line+n,sizeof line-n," / ");
        parts[count].start=(int)n;
        n+=snprintf(line+n,sizeof line-n,"%.*s",(int)len,p);
        parts[count].end=(int)n;
        parts[count++].ink=ink;
        if (!end) break;
        p=end+3;
    }
    int scale=4;
    while (scale>1 && conversation_line_width(line,scale)>width) scale--;
    conversation_line(dst,x,y,line,scale,white);   /* (the slashes; each class over it in its ink) */
    for (int i=0;i<count;i++) {
        if (parts[i].ink==white) continue;
        char word[sizeof line],before[sizeof line];
        snprintf(word,sizeof word,"%.*s",parts[i].end-parts[i].start,line+parts[i].start);
        snprintf(before,sizeof before,"%.*s",parts[i].start,line);
        conversation_line(dst,x+conversation_line_width(before,scale),y,word,scale,parts[i].ink);
    }
    if (!kit[0]) return;
    if (two) {   /* (ink 836-863 and 866-893; the frame begins at 903) */
        inventory_text_scaled(dst,(PanelRect){x,828,width,36},rows[0],gold,4);
        inventory_text_scaled(dst,(PanelRect){x,858,width,36},rows[1],gold,4);
        return;
    }
    for (scale=4;scale>=1;scale--) {
        if (inventory_text_scaled(NULL,kit_area,kit,0,scale)) {
            inventory_text_scaled(dst,kit_area,kit,gold,scale);
            break;
        }
    }
}

/* The Born lines: the selected row's birthday and year (BornText, the Loader's), 0 without them. */
static int row_born(const PartyText *row,char day[40],char year[40])
{
    if (!row) return 0;
    const BornText *b=&born_text[row-party_text];
    if (!b->day[0] || b->day[sizeof b->day-1] || b->year[sizeof b->year-1]) return 0;
    snprintf(day,40,"%s",b->day);
    snprintf(year,40,"%s",b->year);
    return 1;
}

/* A line of text drawn as the sheet's fields are (the inventory's font at 4x). */
static void sheet_text(uint32_t *dst,const char *text,int x,int y,uint32_t ink)
{
    uint8_t rows[6][320]={{0}};
    inventory_field_text(rows,0,text);
    field(dst,(const uint8_t *)rows,1,0,0,field_width((const uint8_t *)rows,1,0,0,320),x,y,ink);
}

/* The sheet's rows (Daaki's layout, 2026-12-16): STR DEX CON, INT WIS CHR, then AC DEF REAC PSI, and
 * THAC0 AGE with the Born day after them and its year under it (the Loader's BornText: none, no
 * Born). Every field has a place of its own, the same for every member (Daaki, 2026-12-27), with room for
 * the widest value before the next: AC -10, DEF -6, REAC -6, THAC0 -10, a three-digit AGE, and the year
 * "Mountain's Contemplation" inside the page's torn edge. PSI stands under CON and CHR. The blocks below
 * are SHEET_DROP lower than before. */
enum { SHEET_ROW_Y=206, SHEET_ROW_H=38, BORN_YEAR_Y=348, SHEET_DROP=8, WEAPON_ROW_H=36 };
enum { DEF_X=1106, REAC_X=1290, PSI_X=1476, AGE_X=1182, BORN_X=1366 };

static void sheet(uint32_t *dst,const uint8_t *live,int ink)
{
    const uint32_t gold=0xffffdf40,white=0xfff8f4dd;
    enum { heading_x=948, name_x=950, damage_x=1334, apr_x=1672, thac0_x=1756 };
    conversation_heading(dst,(PanelRect){heading_x,148,536,44},"Attributes",white,1);
    if (selected_text) character_names(dst,selected_text);
    for (int i=0;i<6;i++)
        labelled_field(dst,live,ink,236,55+7*i,38,name_x+(i%3)*263,SHEET_ROW_Y+(i/3)*SHEET_ROW_H);
    int ac_y=SHEET_ROW_Y+2*SHEET_ROW_H,hit_y=SHEET_ROW_Y+3*SHEET_ROW_H;
    labelled_field(dst,live,ink,236,115,38,name_x,ac_y);
    labelled_field(dst,live,ink,275,115,45,DEF_X,ac_y);
    labelled_field(dst,live,ink,275,36,45,REAC_X,ac_y);
    if (!zero_psp) labelled_field(dst,live,ink,236,101,84,PSI_X,ac_y);
    labelled_field(dst,live,ink,236,15,65,name_x,hit_y);                       /* THAC0 */
    labelled_field(dst,live,ink,236,45,67,AGE_X,hit_y);
    char born_day[40],born_year[40];
    if (row_born(selected_text,born_day,born_year)) {
        sheet_text(dst,"Born",BORN_X,hit_y,gold);
        sheet_text(dst,born_day,BORN_X+(conversation_line_width("Born ",1)+1)*4,hit_y,white);
        sheet_text(dst,born_year,BORN_X,BORN_YEAR_Y,white);
    }
    conversation_heading(dst,(PanelRect){heading_x,386+SHEET_DROP,545,44},"Saving throws",white,1);
    const char *const labels[]={"Paralysis/Poison/Death","Rod/Staff/Wand","Petrification","Breath Weapon","Spell"};
    for (int i=0;i<5;i++) {
        int sx=i%2?298:259,sy=22+7*(i/2);
        int width=field_width(live,ink,sx,sy,15);
        sheet_label(dst,name_x,438+SHEET_DROP+i*36,490,labels[i],gold);
        field(dst,live,ink,sx,sy,width,1484-width*4,446+SHEET_DROP+i*36,white);
    }
    int skills=0;
    for (int i=0;i<6;i++) skills|=field_width(live,ink,275,55+7*i,45);
    int has_languages=selected_text && selected_text->languages<=100 && field_width(live,ink,275,55,45);
    int skill_spacing=has_languages?32:36;
    /* (the rows the guest wrote, closed up under the heading: a thief's six, or a ranger's or a
     * Wilderness Avenger's move silently and hide in shadows alone, which the helper writes in the
     * thief's fourth and fifth places, Daaki 2026-12-16) */
    int skill_rows=0;
    if (skills) {
        conversation_heading(dst,(PanelRect){1590,386+SHEET_DROP,288,44},"Skills",white,1);
        for (int i=0;i<6;i++)
            if (field_width(live,ink,275,55+7*i,45))
                labelled_field(dst,live,ink,275,55+7*i,45,1590,446+SHEET_DROP+skill_spacing*skill_rows++);
    }
    if (has_languages) {
        char chance[8];
        snprintf(chance,sizeof chance,"%u",selected_text->languages);
        uint8_t rows[6][320]={{0}};
        inventory_field_text(rows,0,"READ");
        inventory_field_text(rows,26,chance);
        labelled_field(dst,(const uint8_t *)rows,1,0,0,45,1590,446+SHEET_DROP+skill_rows*skill_spacing);
    }
    conversation_heading(dst,(PanelRect){heading_x,656+SHEET_DROP,586,44},"Weapons",white,1);
    sheet_label(dst,name_x,707+SHEET_DROP,372,"Weapon",gold);
    sheet_label(dst,damage_x,707+SHEET_DROP,apr_x-damage_x,"Small/Large",gold);
    sheet_label(dst,apr_x,707+SHEET_DROP,thac0_x-apr_x,"APR",gold);
    sheet_label(dst,thac0_x,707+SHEET_DROP,128,"THAC0",gold);
    int hit_x=298+conversation_line_width("T",1);
    int rows=0;
    for (int y=122;y<=164;y+=7) rows+=inventory_dice_row(live,ink,y);
    int spacing=WEAPON_ROW_H, lift=rows>3?10:0;  /* (four rows, three weapons and a bite: closer under the heading) */
    int n=0;
    for (int y=122;y<=164 && n<4;y+=7) {
        if (!field_width(live,ink,236,y,60)) continue;
        int dy=758+SHEET_DROP-lift+n*spacing;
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
        const Attacks *lines=&attacks[board_member];
        int a=0;
        while (a<lines->count && lines->rows[a].row!=y) a++;
        if (lines->window==inventory_window && a<lines->count) {
            char small[32];
            strcpy(small,lines->rows[a].small);
            char *p=strpbrk(small,"*x"),*dice=small;
            const char *rate="1";
            if (p) { *p=0;rate=small;dice=p+1; }
            const char *large=lines->rows[a].large;
            const char *sep=strpbrk(large,"*x");
            char pair[sizeof lines->rows[a].small + sizeof lines->rows[a].large];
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

static int starts_with(const char *text,const char *start) { return !strncmp(text,start,strlen(start)); }

static int material_word(const char *text)
{
    static const char *const names[]={"Bone","Stone","Obsidian","Metal","Leather","Wood","Wooden","Chitin",NULL};
    for (int i=0;names[i];i++) if (!strcmp(text,names[i])) return 1;
    return 0;
}

/* How much of TEXT is the hands a weapon needs ("2 handed", "2 handed Bone"; "2" of each), 0 for none. */
static size_t hands_word(const char *text)
{
    size_t n=0;
    while (text[n]>='0' && text[n]<='9') n++;
    if (!n || SDL_strncasecmp(text+n," handed",7)) return 0;
    return !text[n+7] || text[n+7]==' ' ? n : 0;
}

static int dice_text(const char *text)
{
    for (const char *p=text;*p;p++)
        if ((*p=='D' || *p=='d') && p>text && p[-1]>='0' && p[-1]<='9' && p[1]>='0' && p[1]<='9') return 1;
    return 0;
}

/* Lines in the order the box shows them: top to bottom, then left to right. */
static void sorted_lines(const BoxText *t,const BoxLine *out[BOX_LINES])
{
    for (unsigned i=0;i<t->count;i++) out[i]=&t->lines[i];
    for (unsigned i=1;i<t->count;i++)
        for (unsigned j=i;j>0 && (out[j]->y<out[j-1]->y || (out[j]->y==out[j-1]->y && out[j]->x<out[j-1]->x));j--) {
            const BoxLine *k=out[j]; out[j]=out[j-1]; out[j-1]=k;
        }
}

/* The box's printed lines' cells (each line's glyphs, a pixel round them)
 * and its bare paper's colours: the box away from the lines, the picture,
 * the power square and INFO. (Its paper has speckles of several colours,
 * so a small sample of it misses some.) */
static void box_paper(const uint8_t *src,uint8_t paper[256],uint8_t in_line[320*200/8])
{
    memset(paper,0,256);
    memset(in_line,0,320*200/8);
    for (unsigned i=0;i<box_main.count;i++) {
        const BoxLine *l=&box_main.lines[i];
        int x0=item_box.x+l->x-1, y0=item_box.y+l->y-1;
        int x1=x0+2+6*(int)strlen(l->text), y1=y0+10;
        for (int y=y0;y<y1;y++) for (int x=x0;x<x1;x++)
            if (x>=0 && x<320 && y>=0 && y<200) in_line[(y*320+x)>>3]|=1<<(x&7);
    }
    for (int y=item_box.y+4;y<item_box.y+item_box.h-4 && y<200;y++)
        for (int x=item_box.x+4;x<item_box.x+item_box.w-4 && x<320;x++) {
            if (in_line[(y*320+x)>>3]>>(x&7)&1) continue;
            if (y<item_box.y+ITEM_PIC_Y+ITEM_PIC+1 && x<item_box.x+ITEM_PIC_X+ITEM_PIC+1) continue;
            if (y>=item_box.y+item_box.h-18 && x>=item_box.x+item_box.w-40) continue;   /* (INFO) */
            if (y<item_box.y+34 && x>=item_box.x+item_box.w-40) continue;   /* (the power square) */
            paper[src[y*320+x]]=1;
        }
}

/* The power square is there when its corner holds a picture: pixels in none
 * of the paper's colours, away from the box's printed lines (a long line
 * can run under the square's corner). */
static int item_power_shown(const uint8_t *src,PanelRect g)
{
    static uint8_t paper[256],in_line[320*200/8];
    box_paper(src,paper,in_line);
    int other=0;
    for (int y=g.y;y<g.y+g.h;y++) for (int x=g.x;x<g.x+g.w;x++)
        other+=!paper[src[y*320+x]] && !(in_line[(y*320+x)>>3]>>(x&7)&1);
    return other>20;
}

/* The colour the game prints its item box's lines in: what the printed
 * lines hold and the bare paper doesn't (a gem's box has one short line
 * under its picture, too few letters to tell from the paper's speckles by
 * a count under the picture). */
static uint32_t native_box_ink(const uint32_t *palette,const uint8_t *src)
{
    if (item_box.w<40 || item_box.h<40 || !box_main.count) return 0;
    static uint8_t paper[256],in_line[320*200/8];
    box_paper(src,paper,in_line);
    unsigned count[256]={0},best=0;
    for (int y=item_box.y;y<item_box.y+item_box.h && y<200;y++)
        for (int x=item_box.x;x<item_box.x+item_box.w && x<320;x++)
            if ((in_line[(y*320+x)>>3]>>(x&7)&1) && !paper[src[y*320+x]]) count[src[y*320+x]]++;
    for (unsigned c=1;c<256;c++) if (count[c]>count[best]) best=c;
    return count[best]>=8 ? palette[best] : 0;
}

/* What the item board says under the item's picture, and how its lines stand: the space from one row
 * to the next, each power with what it does (or its name alone), the space over a trait's heading, and
 * the line that says what the item is. */
enum { BOARD_LINE=32 };
typedef struct { const char *label; char value[64]; } BoardRow;
typedef struct {
    const BoardRow *rows;
    int nrows;
    const ItemPowers *does;
    const char *blurb,*heading,*trait;
    PanelRect room;           /* (from the first row down to INFO) */
    int below_w,below_end;    /* (beside INFO: how wide, and down to where; its end the room's for none) */
    uint32_t ink;
} BoardWords;
typedef struct { int row,explained,over,blurb; } BoardFit;

/* TEXT in lines as wide as AT, down to AT's end, then the rest of it beside INFO. Returns the end of
 * it, or 0 where there is no room for its last line (the lines before it are drawn all the same). */
static int board_text(uint32_t *dst,PanelRect at,const char *text,const BoardWords *b)
{
    PanelRect all={at.x,at.y,at.w,BOARD_LINE};
    for (;all.h<=at.h;all.h+=BOARD_LINE)
        if (parchment_text(NULL,all,text,b->ink,4)) {
            if (dst) parchment_text(dst,all,text,b->ink,4);
            return all.y+all.h;
        }
    char above[256];
    size_t cut=0;
    all.h-=BOARD_LINE;
    for (size_t i=0;all.h>0 && text[i] && i<sizeof above-1;i++) {   /* (the most whole words the lines above hold) */
        above[i]=text[i];
        above[i+1]=0;
        if (text[i+1]!=' ') continue;
        if (!parchment_text(NULL,all,above,b->ink,4)) break;
        cut=i+1;
    }
    above[cut]=0;
    if (cut && dst) parchment_text(dst,all,above,b->ink,4);
    const char *rest=text+cut+(text[cut]==' ');
    PanelRect below={all.x,all.y+all.h,b->below_w,BOARD_LINE};
    for (;below.y+below.h<=b->below_end;below.h+=BOARD_LINE)
        if (parchment_text(NULL,below,rest,b->ink,4)) {
            if (dst) parchment_text(dst,below,rest,b->ink,4);
            return below.y+below.h;
        }
    below.h-=BOARD_LINE;
    if (below.h>0 && dst) parchment_text(dst,below,rest,b->ink,4);
    return 0;
}

/* The board's words as F has them: drawn to DST, or only measured with none. Returns the end of the
 * last, or 0 where they don't fit. */
static int board_words(uint32_t *dst,const BoardWords *b,BoardFit f)
{
    const int left=b->room.x,value_x=left+330,label_w=value_x-left-10,value_w=left+b->room.w-value_x;
    const int bottom=b->room.y+b->room.h;
    int y=b->room.y,fits=1;
    for (int i=0;i<b->nrows;i++,y+=f.row) {
        if (!dst) continue;
        parchment_text(dst,(PanelRect){left,y,label_w,40},b->rows[i].label,b->ink,4);
        parchment_text(dst,(PanelRect){value_x,y,value_w,40},b->rows[i].value,b->ink,4);
    }
    /* (what the item does, in rows of the same kind, each as many lines as its words take) */
    for (int i=0;b->does && i<POWER_ROWS && b->does->rows[i].label[0];i++) {
        const char *does=b->does->rows[i].label;
        int said=0;   /* (a row the game's own box has too: a cloak whose AC it says) */
        for (int k=0;k<b->nrows;k++) said|=!strcmp(b->rows[k].label,does);
        if (said) continue;
        char value[sizeof b->does->rows[i].value];
        snprintf(value,sizeof value,"%s",b->does->rows[i].value);
        char *colon=f.explained?NULL:strstr(value,": ");
        if (colon) *colon=0;
        int h=BOARD_LINE;
        while (y+h<bottom && !parchment_text(NULL,(PanelRect){value_x,y,value_w,h},value,b->ink,4)) h+=BOARD_LINE;
        if (dst) {
            parchment_text(dst,(PanelRect){left,y,label_w,40},does,b->ink,4);
            parchment_text(dst,(PanelRect){value_x,y,value_w,h},value,b->ink,4);
        }
        y+=h+f.row-BOARD_LINE;
        fits&=y<=bottom+f.row-BOARD_LINE;
    }
    if (f.blurb && b->blurb) {
        int h=BOARD_LINE;
        while (y+16+h<=bottom && !parchment_text(NULL,(PanelRect){left,y+16,b->room.w,h},b->blurb,b->ink,4)) h+=BOARD_LINE;
        fits&=y+16+h<=bottom;
        if (dst) parchment_text(dst,(PanelRect){left,y+16,b->room.w,h},b->blurb,b->ink,4);
        y+=16+h;
    }
    if (b->trait) {
        y+=f.over;
        if (dst) parchment_text(dst,(PanelRect){left,y,b->room.w,40},b->heading,b->ink,4);
        y+=f.row;
        int under=board_text(dst,(PanelRect){left,y,b->room.w,bottom-y},b->trait,b);
        fits&=under>0;
        y=under?under:bottom;
    }
    return fits?y:0;
}

static void item_board(uint32_t *dst,const uint32_t *palette,const uint8_t *src)
{
    static uint8_t stone[320*200],patch[90*125];
    PanelRect p=item_parchment;
    if (!creation_art_load(sequel,g_game->tsr_cs!=0,stone,patch)) return;
    const int scale=4, tw=p.w/scale, th=p.h/scale;
    for (int ty=0;ty<th;ty++) for (int tx=0;tx<tw;tx++) {
        unsigned at=(unsigned)(creation_fold(ty,th,125,0,10)*90+creation_fold(tx,tw,90,0,10));
        if (!patch[at]) continue;
        uint32_t c=palette[own_art_ink(patch,90,125,at)];
        for (int dy=0;dy<scale;dy++) for (int dx=0;dx<scale;dx++)
            dst[(p.y+ty*scale+dy)*WIDE_OUTPUT_W+p.x+tx*scale+dx]=c;
    }
    /* (one ink for every line, the game's own: what its small box prints in) */
    static uint32_t box_ink;
    if (!box_showing_info) {
        uint32_t found=native_box_ink(palette,src);
        if (found) box_ink=found;
    }
    const uint32_t ink=box_ink?box_ink:sequel?0xff2a1408:0xff240c04;
    /* The picture, the power square and INFO as the box has them now (its
     * picture kept from its first page while INFO's list shows). */
    if (!box_showing_info) {
        for (int y=0;y<ITEM_PIC;y++) for (int x=0;x<ITEM_PIC;x++)
{
            unsigned at=(unsigned)((item_box.y+ITEM_PIC_Y+y)*320+item_box.x+ITEM_PIC_X+x);
            item_pic[y*ITEM_PIC+x]=(uint16_t)own_ink_in(src,at);
        }
        /* (a short picture, as the armour pieces', has its box's first line
         * printed under it within the square: the picture stops above it) */
        item_pic_rows=ITEM_PIC;
        for (unsigned i=0;i<box_main.count;i++) {
            const BoxLine *l=&box_main.lines[i];
            int row=l->y-ITEM_PIC_Y-1;
            if (l->x<ITEM_PIC_X+ITEM_PIC && row>0 && row<item_pic_rows) item_pic_rows=row;
        }
        have_item_pic=1;
    }
    const int left=p.x+44, top=p.y+40;
    if (have_item_pic)
        for (int y=0;y<item_pic_rows*5;y++) for (int x=0;x<ITEM_PIC*5;x++)
            dst[(top+y)*WIDE_OUTPUT_W+left+x]=palette[item_pic[(y/5)*ITEM_PIC+x/5]];
    PanelRect info=item_info_guest(item_box),power=item_power_guest(item_box);
    PanelRect shown[2]={info,power},where[2]={item_info_display,item_power_display};
    for (int k=0;k<2;k++) {
        PanelRect g=shown[k],d=where[k];
        if (k==1 && (box_showing_info || !item_power_shown(src,g))) continue;
        for (int y=0;y<d.h;y++) for (int x=0;x<d.w;x++) {
            unsigned at=(unsigned)((g.y+y*g.h/d.h)*320+g.x+x*g.w/d.w);
            dst[(d.y+y)*WIDE_OUTPUT_W+d.x+x]=palette[own_ink_in(src,at)];
        }
    }
    /* The rows: the value, the material, the damage, hit and the other
     * labelled lines; whatever else is the item's name. */
    const BoxLine *lines[BOX_LINES];
    sorted_lines(&box_main,lines);
    char name[160]="";
    int heavy=0;
    /* (a line gives one row, or two: "2 handed Bone" is Hands and Material, and the thief gear's
     * bonuses stop at LINE_ROWS; the magic plus, Weapon, Hands and HEAVY add at most one each after) */
    enum { LINE_ROWS=2*BOX_LINES, ITEM_ROWS=LINE_ROWS+4 };
    BoardRow rows[ITEM_ROWS];
    int nrows=0,bare=-1;   /* (the last row of a material alone on its line) */
    for (unsigned i=0;i<box_main.count && nrows<LINE_ROWS-1;i++) {   /* (room for a line's two rows) */
        const char *t=lines[i]->text;
        size_t n=strlen(t);
        if (!n) continue;
        const char *colon=strchr(t,':');
        if (n>1 && t[n-1]=='$' && t[0]>='0' && t[0]<='9') {
            rows[nrows].label="Value"; snprintf(rows[nrows++].value,64,"%s",t);
        } else if (hands_word(t) && (!t[hands_word(t)+7] || material_word(t+hands_word(t)+8))) {
            /* (the hands a weapon needs, and its material where it has one: "2 handed Bone", the Rainbow's "2 handed") */
            size_t digits=hands_word(t);
            rows[nrows].label="Hands"; snprintf(rows[nrows++].value,64,"%.*s",(int)digits,t);
            if (t[digits+7]) { rows[nrows].label="Material"; snprintf(rows[nrows++].value,64,"%s",t+digits+8); }
        } else if (material_word(t)) {   /* (alone on its line: the last word of a name is the name's, "Meteor Metal") */
            bare=nrows;
            rows[nrows].label="Material"; snprintf(rows[nrows++].value,64,"%s",t);
        } else if (dice_text(t)) {
            const char *slash=strchr(t,'/');
            rows[nrows].label=slash?"Small / Large":"Damage";
            if (slash) snprintf(rows[nrows++].value,64,"%.*s / %s",(int)(slash-t),t,slash+1);
            else snprintf(rows[nrows++].value,64,"%s",t);
        } else if (starts_with(t,"Hit ")) {
            rows[nrows].label="Hit"; snprintf(rows[nrows++].value,64,"%s",t+4);
        } else if (colon && colon>t) {
            static char labels[LINE_ROWS][32];
            snprintf(labels[nrows],32,"%.*s",(int)(colon-t),t);
            for (char *q=labels[nrows]+1;*q;q++) if (*q>='A' && *q<='Z' && q[-1]!=' ') *q+=32;
            if (!SDL_strcasecmp(labels[nrows],"ac bonus")) strcpy(labels[nrows],"AC bonus");
            rows[nrows].label=labels[nrows];
            const char *v=colon+1;
            while (*v==' ') v++;
            snprintf(rows[nrows++].value,64,"%s",v);
        } else if (thief_line(t)) {
            /* (the helpers' thief gear lines, "Silent +10", "Pick +5, Lock +5": a row a skill,
             * named in full, so the bonus doesn't read as part of the item's name) */
            char part[64];
            snprintf(part,sizeof part,"%s",t);
            for (char *q=part,*next;q && *q && nrows<LINE_ROWS;q=next) {
                next=strstr(q,", ");
                if (next) { *next=0; next+=2; }
                char *sp=strchr(q,' ');
                if (!sp) break;
                *sp=0;
                rows[nrows].label=thief_skill_name(q);
                snprintf(rows[nrows++].value,64,"%s",sp+1);
            }
        } else if (!strcmp(t,"HEAVY")) {
            heavy=1;
        } else {
            size_t used=strlen(name);
            snprintf(name+used,sizeof name-used,"%s%s",used?" ":"",t);
        }
    }
    if (!*name && bare>=0) {   /* (a thing named for what it is made of, "Stone": its name comes after its material) */
        snprintf(name,sizeof name,"%s",rows[bare].value);
        nrows--;
        memmove(rows+bare,rows+bare+1,(size_t)(nrows-bare)*sizeof rows[0]);
    }
    /* A magic item's plus leads its name ("+1 Kreenfang"): the board names
     * it alone and gives the plus its Hit row, as approved. */
    if ((name[0]=='+' || name[0]=='-') && name[1]>='0' && name[1]<='9') {
        char *rest=name+1;
        while (*rest>='0' && *rest<='9') rest++;
        if (*rest==' ') {
            int hit=0;
            for (int i=0;i<nrows;i++) if (!strcmp(rows[i].label,"Hit")) hit=1;
            if (!hit) { rows[nrows].label="Hit"; snprintf(rows[nrows++].value,64,"%.*s",(int)(rest-name),name); }
            memmove(name,rest+1,strlen(rest+1)+1);
        }
    }
    /* The Loader's rows for an item (a weapon's Weapon, Hands for the
     * character shown and the trait); without them the box's own lines. */
    const ItemRow *weapon=item_row_for(name);
    if (weapon) {
        char want[64],have[160];
        name_key(want,sizeof want,weapon->kind);
        name_key(have,sizeof have,name);
        if (*want && !strstr(have,want)) {
            rows[nrows].label="Weapon"; snprintf(rows[nrows++].value,64,"%s",weapon->kind);
        }
        unsigned need=weapon->hands[board_member];   /* (0: no weapon, its hands the box's) */
        if (need) {
            int hands=-1;
            for (int i=0;i<nrows;i++) if (!strcmp(rows[i].label,"Hands")) hands=i;
            if (hands<0) { hands=nrows; rows[nrows++].label="Hands"; }
            const char *who=one_hand_names[board_member];
            if (need==1 && *who && rows[hands].value[0]=='2') snprintf(rows[hands].value,64,"1 for %s",who);
            else snprintf(rows[hands].value,64,"%u",need);
        }
    }
    if (heavy) {
        int hands=-1;
        for (int i=0;i<nrows;i++) if (!strcmp(rows[i].label,"Hands")) hands=i;
        if (hands<0) { hands=nrows; rows[nrows].label="Hands"; snprintf(rows[nrows++].value,64,"1"); }
        size_t used=strlen(rows[hands].value);
        snprintf(rows[hands].value+used,64-used,", HEAVY");
    }
    /* (in the board's order; other labelled lines after) */
    static const char *const order[]={"Value","Weapon","Hands","Material","Hit","Small / Large","Damage"};
    BoardRow sorted[ITEM_ROWS];
    int nsorted=0;
    for (unsigned k=0;k<=sizeof order/sizeof order[0];k++)
        for (int i=0;i<nrows;i++) {
            int known=-1;
            for (unsigned j=0;j<sizeof order/sizeof order[0];j++) if (!strcmp(rows[i].label,order[j])) known=(int)j;
            if (k<sizeof order/sizeof order[0] ? known==(int)k : known<0) sorted[nsorted++]=rows[i];
        }
    /* (the name in full where the game cut it short to fit its box: "Ring of
     * Protection +1" for its "Ring/Protection +1") */
    size_t cut=weapon?strlen(weapon->name):0;
    if (weapon && weapon->full[0] && !strncmp(name,weapon->name,cut)) {
        char whole[160];
        const char *rest=name+cut;
        snprintf(whole,sizeof whole,"%s%s%s",weapon->full,*rest && *rest!=' '?" ":"",rest);
        snprintf(name,sizeof name,"%s",whole);
    }
    /* (a plus after the name gets its space: "Ashen Robe +1", not "Ashen Robe+1") */
    for (size_t i=1;name[i] && strlen(name)+1<sizeof name;i++)
        if ((name[i]=='+' || name[i]=='-') && name[i+1]>='0' && name[i+1]<='9' && name[i-1]!=' ') {
            memmove(name+i+1,name+i,strlen(name+i)+1);
            name[i]=' ';
            break;
        }
    int head_x=left+ITEM_PIC*5+36, room=item_power_display.x-24-head_x;
    int head_scale=4;
    while (head_scale>2 && parchment_capitals(NULL,0,0,name,head_scale,head_scale,ink)>room) head_scale--;
    if (parchment_capitals(NULL,0,0,name,head_scale,head_scale,ink)<=room)
        parchment_capitals(dst,head_x,top+50-head_scale*7/2,name,head_scale,head_scale,ink);
    else parchment_text(dst,(PanelRect){head_x,top+10,room,90},name,ink,3);
    /* What the weapon is (until INFO's numbers need the room), then its
     * trait: its whole effect, and its exceptions once INFO is pressed. All
     * in the rows' font and size (Daaki: shorten text, never shrink the
     * font): the first of these ways that has room for every word is taken. */
    static const BoardFit fits[]={{44,1,20,1},{44,1,20,0},{36,1,12,0},{36,0,12,0},{35,0,4,0}};
    enum { FITS=sizeof fits/sizeof fits[0] };
    const int listing=box_info.count>0, from=top+ITEM_PIC*5+30, width=p.w-88, end=p.y+p.h-40;
    const int bottom=listing?end-24-44-2*BOARD_LINE:item_info_display.y-12;   /* (INFO's heading and names come under it) */
    BoardWords words={sorted,nsorted,listing?NULL:powers_of_box(),listing?NULL:blurb_of_box(weapon),
        weapon?weapon->heading:"",
        weapon && weapon->heading[0]?(listing && weapon->info[0]?weapon->info:weapon->sentence):NULL,
        {left,from,width,bottom-from},item_info_display.x-24-left,listing?bottom:end,ink};
    unsigned fit=0;
    while (fit<FITS-1 && !board_words(NULL,&words,fits[fit])) fit++;
    int y=board_words(dst,&words,fits[fit]);
    if (!y) y=bottom;
    if (!box_info.count) return;
    /* INFO's heading and its party, docked under the item. */
    sorted_lines(&box_info,lines);
    y+=24;
    char heading[64];
    snprintf(heading,sizeof heading,"%s",lines[0]->text);
    size_t n=strlen(heading);
    if (n && heading[n-1]==':') heading[n-1]=0;
    if (!strcmp(heading,"USEABLE BY")) strcpy(heading,"USABLE BY");
    parchment_text(dst,(PanelRect){left,y,item_info_display.x-24-left,40},heading,ink,4);
    y+=44;
    char who[256]="";
    for (unsigned i=1;i<box_info.count;i++) {
        size_t used=strlen(who);
        snprintf(who+used,sizeof who-used,"%s%s",used?", ":"",lines[i]->text);
    }
    if (p.y+p.h-40-y>0)
        parchment_text(dst,(PanelRect){left,y,item_info_display.x-24-left,p.y+p.h-40-y},*who?who:"No one",ink,4);
}

int wide_screen_pointer_scale(void)
{
    return WINDOW_SCALE;
}

/* Is most of a picture still there, but for these windows' boxes? */
static int still_drawn(const WindowStack *stack, const uint8_t *was, const uint8_t *live)
{
    static uint8_t mask[64000];
    int same=0, all=0;
    window_mask(stack,live,NULL,NULL,mask);
    for (int i=0;i<64000;i++) if (!mask[i]) {
        all++;
        same+=was[i]==live[i];
    }
    return 2*same>all;
}

/* Is most of a picture the map's own? (0xFFFF: the map not drawn there) */
static int shows_map(const uint16_t *map, const uint8_t *live)
{
    int same=0, all=0;
    for (int i=0;map && i<64000;i++) if (map[i]!=0xFFFF) {
        all++;
        same+=map[i]==live[i];
    }
    return 2*same>all;
}

/* The creation board's own picture, to tell when it is no longer drawn. The first picture with a pick window
 * drawn over it can come before that window is in the game's list, and the map can stand there with the board
 * still in the list, between two pick windows: neither is the board. So a new picture counts once it has stood
 * for BOARD_STOOD, or when none is kept. */
enum { BOARD_STOOD = 250000 };
static uint8_t board_picture[64000];
static int have_board;
static void keep_board(const uint8_t *live, const uint16_t *map, uint64_t now)
{
    static uint8_t newest[64000];
    static uint64_t since;
    if (shows_map(map,live)) return;
    int same=have_board && !memcmp(newest,live,sizeof newest);
    if (have_board && now-since>=BOARD_STOOD) memcpy(board_picture,newest,sizeof board_picture);
    if (same) return;
    memcpy(newest,live,sizeof newest);
    since=now;
    if (have_board) return;
    memcpy(board_picture,live,sizeof board_picture);
    have_board=1;
}

enum { TALK_CORNER = 5*CONVERSATION_CORNER };
/* A dot of the lettering of the last portrait's lines, or of its shadow: bright, or a dot off one that is. The game's stone
 * there is not everywhere the bitmap's (Wake of the Ravager's), and with no fourth member its odd dots showed as cracks. */
static int party_line_dot(const uint32_t *palette,const uint8_t *from,unsigned offset)
{
    int x=(int)(offset%320), y=(int)(offset/320);
    for (int j=y-1;j<=y+1;j++) for (int i=x-1;i<=x+1;i++) {
        if (i<0 || j<0 || i>=55 || j>199) continue;
        uint32_t c=palette[own_ink_in(from,(unsigned)(j*320+i))];
        if (((c>>16)&255)>=0xa0 || ((c>>8)&255)>=0xa0 || (c&255)>=0xa0) return 1;
    }
    return 0;
}

void wide_screen_draw(uint32_t *dst,const uint32_t *palette,const uint8_t *live,const uint8_t *pointer,
                      const uint16_t *before, const uint16_t *map, const WindowSteps *steps)
{
    if (windows.count) {
        static uint8_t mask[64000];
        static uint16_t under[64000];
        int over=0;
        for (unsigned i=0;i<windows.count;i++) over|=windows.over_hud[i];
        if (before && over) {
            /* (The menu puts the map back where its button on the map was, and covers all but a corner of
             * that: the map's there too, or it stood bright beside the dimmed map) */
            for (int i=0;i<64000;i++) under[i]=before[i]&WINDOW_HUD && map[i]==live[i] ? live[i] : before[i];
            before=under;
        }
        /* (The board covers the whole of the game's screen: nothing of it is the map, though the last picture before it can
         * be the last character's board, and only what differed from that one was drawn. After DONE it stays in the game's list
         * of windows for a while with the small map drawn over it, so the picture beside the windows over it tells whether it
         * still shows. Gone, what is left of it in a pick window's corners isn't the window's, nor is the small map beside it.) */
        if (board_top) keep_board(live,before ? map : NULL,host_us());
        else if (!board_up && !picks_up) have_board=0;
        int board_shown=board_up && (!have_board || still_drawn(&over_board,board_picture,live));
        int gone=have_board && !board_shown;
        if (before && gone) {
            for (int i=0;i<64000;i++) under[i]=board_picture[i]==live[i] ? live[i] : before[i];
            before=under;
        }
        const WindowStack *stack=gone ? &over_board : &windows;
        window_mask(stack,live,board_shown ? NULL : before,steps,mask);
        if (before) {
            window_margin(stack,palette,live,mask);
            window_shade(stack,palette,live,mask);
        }
        const char *dump=wide_env("DS_WIDE_DUMP");
        if (dump && before) {
            FILE *f=fopen(dump,"wb");
            if (f) { fwrite(live,1,64000,f); fwrite(before,2,64000,f); fwrite(mask,1,64000,f); fwrite(palette,4,256,f); fclose(f); }
        }
        if (look_box.w) {
            draw_look(dst,palette,live,mask,windows.boxes[0]);
            return;
        }
        window_paint(dst,palette,live,mask);
        return;
    }
    int inventory=base_id!=0, item=base_id==ITEM_WINDOW, clean=!overlays.count;
    if (!inventory) pending_count=0;
    int sheet_ink=-1;
    const uint8_t *bar_of=NULL;
    uint8_t bar_from[BAR_RIGHT-BAR_CUT-BAR_LEFT];
    if (inventory) {
        inventory_frame(dst,palette);
        /* (a picture is kept two pictures later, if nothing opened since: the
         * game draws a new window a picture or two before its list says) */
        if (base_id==INVENTORY_WINDOW && clean) {
            if (pending_count==2) {
                keep_inventory(pending[0]);
                own_keep(pending[0],pending[1]);
                own_keep(pending[1],live);
            } else own_keep(pending[pending_count++],live);
        }
        if (item && clean) {
            own_keep(item_back,live);
            have_item_back=1;
            if (item_window!=back_item || memcmp(&item_box,&back_box,sizeof item_box)) choose_back(live);
        }
        if (base_id!=INVENTORY_WINDOW || !clean) pending_count=0;
    }
    /* (with a window on top, the board under it as it last was without one) */
    const uint8_t *board=inventory && have_inventory_back ? inventory_back : live;
    const uint8_t *item_src=item && !clean && have_item_back ? item_back : live;
    if (base_id==INVENTORY_WINDOW && !wide_shop_ready() && conversation_art_load(sequel,g_game->tsr_cs!=0))
        sheet_ink=inventory_sheet_ink(board);
    for (unsigned i=layout.count; i>0; i--) {
        PanelRegion r=layout.regions[i-1];
        if (inventory && i-1<overlays.count) continue;      /* (painted last, below) */
        if (item && i-1<inventory_first) continue;           /* (the item board draws its own) */
        if (sheet_ink>=0 && (int)i-1==stats_region) continue;
        const uint8_t *src=!inventory ? live : i-1<inventory_first ? item_src : board;
        for (int row=0; row<r.display.h; row++) {
            int gy=r.guest.y+row*r.guest.h/r.display.h;
            uint32_t *out=dst+(r.display.y+row)*WIDE_OUTPUT_W+r.display.x;
            for (int col=0; col<r.display.w; col++) {
                /* (the cut corners at a talk box's ends show the dimmed map, not the bright pixels the game has there;
                 * the portrait is the left end of its box, the speech beside it the right end) */
                if (!inventory && (row<TALK_CORNER || row>=r.display.h-TALK_CORNER) &&
                    (((i<layout.count || layout.count==1) && col<TALK_CORNER) ||
                     ((i==layout.count || (i==1 && replies(top_id))) && col>=r.display.w-TALK_CORNER)) &&
                    !conversation_stone_pixel(r.display,col,row)) continue;
                unsigned offset=gy*320+guest_column(i-1,r,col);
                /* (an item open: the board as it was only under its box and shadow; the
                 * rest live, so the icons light and name themselves under the pointer
                 * and the bar keeps the game's words, Daaki's ask, 6 December) */
                const uint8_t *from=src;
                if (item && clean && src==board && board!=live) {
                    int gx=(int)(offset%320);
                    if (gx<item_box.x-8 || gx>=item_box.x+item_box.w+8 ||
                        gy<item_box.y-8 || gy>=item_box.y+item_box.h+8) from=live;
                    /* (the message bar below the box is the game's words now: the old
                     * board kept the end of a name the game had since wiped, an "OR"
                     * of LEG ARMOR left in the bar, Daaki's find, 7 December) */
                    else if (r.guest.x==48 && gy>=161 && gy>=item_box.y+item_box.h) from=live;
                }
                /* Shorten the message bar by eight guest pixels, preserving its cap. */
                if (sheet_ink>=0 && r.guest.x==48 && gy>=161) {
                    if (col>=r.display.w-32) continue;
                    int gx=(int)(offset%320);
                    if (gy>=BAR_TOP && gy<BAR_BOTTOM && gx>=BAR_LEFT && gx<BAR_RIGHT-BAR_CUT) {
                        if (from!=bar_of) message_columns(bar_of=from,pointer,bar_from);    /* (a long message's words closer together) */
                        offset=gy*320+bar_from[gx-BAR_LEFT];
                    } else if (col>=r.display.w-72) offset+=BAR_CUT;
                }
                /* The last HP line can extend past the 48-pixel portrait.
                 * Transfer its lettering and shadow without bringing the
                 * original screen's bottom border into the extended frame. */
                if (inventory && r.guest.x==0 && r.guest.y==184 &&
                    (inventory_background_pixel(offset,from[offset]) || !party_line_dot(palette,from,offset))) continue;
                out[col]=palette[own_ink_in(from,offset)];
            }
        }
    }
    if (!inventory) paint_dialogue(dst,palette,live,pointer);
    else if (base_id==INVENTORY_WINDOW && wide_shop_ready()) {
        if (conversation_art_load(sequel,g_game->tsr_cs!=0))
            conversation_heading(dst,(PanelRect){1000,148,600,45},"Merchant",0xfff8f4dd,1);
        if (selected_text) character_names(dst,selected_text);
        wide_shop_draw(dst,palette,board);
    }
    else if (sheet_ink>=0) sheet(dst,board,sheet_ink);
    if (item) {
        item_board(dst,palette,item_src);
        /* (the class and kit lines under the bar stay while an item is open:
         * they belong to the character, not the sheet the parchment covers) */
        if (selected_text && conversation_art_load(sequel,g_game->tsr_cs!=0)) character_names(dst,selected_text);
    }
    if (inventory && !clean) paint_overlays(dst,palette,live,item?item_src:board);
    /* Retyping the message covers the guest cursor. Map its tagged pixels
     * through the same rectangles as the underlying guest controls. */
    for (unsigned i=layout.count; i>0; i--) {
        PanelRegion r=layout.regions[i-1];
        if (base_id==ITEM_WINDOW && i-1>=overlays.count && i-1<inventory_first) continue;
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

/* A piece of a speech as the game gives it, line breaks kept (a "\r\n" or a lone "\r" as one
 * "\n"). The game's box starts a new line at each one: its scripts put a "\n" piece of their own
 * between sentences ("Citizens of Draj!", "\n", "\n", "Before you is..."), and the spaces in a
 * speech are in its pieces ("Do not worry, ", "Gerakis", ". Your turn..."). A piece copied without
 * its breaks glued the sentences ("Draj!Before"). */
static void append_piece(char *dest,size_t cap,const char *src,size_t len)
{
    size_t n=0;
    for (size_t i=0;i<len && n+1<cap;i++) {
        if (src[i]=='\r') { dest[n++]='\n'; if (i+1<len && src[i+1]=='\n') i++; }
        else dest[n++]=src[i];
    }
    dest[n]=0;
}

/* The speech as the wide box prints it: the game's line breaks (a blank line between paragraphs,
 * as the game's own box has them) with none before the first word or after the last. When that
 * is too tall for the box, the paragraphs' blank lines go (a break alone), then every break (a
 * space, unless one is already there): the text is never run together. */
static void speech_layout(char *out,size_t cap,const char *text,int breaks)
{
    size_t n=0;
    while (*text=='\n' || *text==' ') text++;
    for (const char *p=text;*p && n+1<cap;) {
        if (*p!='\n') { out[n++]=*p++; continue; }
        int run=0;
        while (*p=='\n') { run++; p++; }
        if (!*p) break;
        if (breaks==2) for (int i=0;i<run && n+1<cap;i++) out[n++]='\n';
        else if (breaks==1) out[n++]='\n';
        else if (n && out[n-1]!=' ' && *p!=' ') out[n++]=' ';
    }
    while (n && (out[n-1]=='\n' || out[n-1]==' ')) n--;
    out[n]=0;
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
    if (kind==12) {
        /* A line printed in a window: the item box's are its board's rows. */
        unsigned window=mem_read32(c,c->ss,c->sp+4), next;
        Window w;
        if (!get_window(c,window,&w,&next) || w.id!=ITEM_WINDOW) return;
        size_t len;
        const char *text=guest_string(c,mem_read32(c,c->ss,c->sp+8),&len);
        if (!text) return;
        int x=(int16_t)mem_read16(c,c->ss,c->sp+12), y=(int16_t)mem_read16(c,c->ss,c->sp+14);
        uint64_t now=host_us();
        if (box_lines_window!=window || (box_closed && now-box_last_line>30000)) {
            box_closed=0;
            box_lines_window=window;
            box_main.count=box_info.count=0;
            box_showing_info=have_item_pic=0;
            box_incoming.count=0;
        } else if (now-box_last_line>30000) box_incoming.count=0;
        box_last_line=now;
        if (box_incoming.count==BOX_LINES) return;
        BoxLine *line=&box_incoming.lines[box_incoming.count++];
        line->x=x;
        line->y=y;
        copy_line(line->text,sizeof line->text,text,len);
        /* (INFO's list starts with its heading, "USEABLE BY:" or the mod's "SPELLARCHERS:") */
        const char *first=box_incoming.lines[0].text;
        size_t n=strlen(first);
        box_showing_info=n && first[n-1]==':' && !strpbrk(first,"0123456789");
        if (box_showing_info) box_info=box_incoming;
        else {
            if (box_incoming.count==1) read_box_item(c);
            box_main=box_incoming;
        }
        if (wide_env("DS_WIDE_ITEM_TRACE"))
            fprintf(stderr,"[item-line] box %d,%d %dx%d at %d,%d \"%s\"\n",w.box.x,w.box.y,w.box.w,w.box.h,x,y,line->text);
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
        unsigned member=wide_inventory_member(c);
        Attacks *lines=&attacks[member<4?member:0];
        if (lines->window!=window || lines->owner!=owner || y<=lines->last_y) lines->count=0;
        lines->window=window;
        lines->owner=owner;
        lines->last_y=y;
        size_t ns,nl;
        const char *small=guest_string(c,((unsigned)c->ss<<16)|(uint16_t)(c->bp-0x2e),&ns);
        const char *large=guest_string(c,((unsigned)c->es<<16)|c->di,&nl);
        if (!small || !large || ns>=32 || nl>=32 || lines->count>=8) return;
        lines->rows[lines->count].row=y+2; /* FONT 100 has two rows above the ink. */
        copy_line(lines->rows[lines->count].small,32,small,ns);
        copy_line(lines->rows[lines->count].large,32,large,nl);
        lines->count++;
        return;
    }
    if (kind!=2 && kind!=13) return;
    /* The dialogue routine's (op, text): at its entry (2), or in the mod's build after the
     * helper's text probe in its prologue (13: BP its frame), which may have put another line
     * in the script's place (DSCLOG's SWAP: the arena prisoner's ring found on his body). */
    unsigned args=kind==2?(uint16_t)(c->sp+4):(uint16_t)(c->bp+6);
    unsigned op=mem_read16(c,c->ss,args);
    static uint64_t last_piece;
    /* (a face put up over words that nobody has read yet: the game keeps them in its box, and what the face says goes
     * on after them. "You give her the coins, and" was gone when the seller's face came up. A script prints and turns to
     * the face at once: words older than a second are left from a talk that ended without a click) */
    if (op==1 && !fresh_speech && *speech_text && host_us()-last_piece<1000000) {
        size_t used=strlen(speech_text);
        if (speech_text[used-1]!='\n') append_piece(speech_text+used,sizeof speech_text-used,"\n",1);
        return;
    }
    if (op==1 || op==4) {
        /* (a line begun while the box is up may bring no words, as the digging dwarf's in Wake: the game leaves the last
         * ones in it, and so do we till new ones come) */
        if (op==4 || !layout.count || !(speaker(top_id) || replies(top_id))) speech_text[0]=0;
        fresh_speech=1;
        return;
    }
    if (op==3) {fresh_speech=1;return;}
    if (op!=2) return;
    size_t len;
    const char *s=guest_string(c,mem_read32(c,c->ss,args+2),&len);
    if (!s) return;
    if (!strcmp(s,"END") || !strcmp(s,"MORE") || !strcmp(s,"CLOSE")) {
        fresh_speech=1;
        return;
    }
    size_t used=fresh_speech?0:strlen(speech_text);
    if (!used) { speech_page=0; speeches++; }
    append_piece(speech_text+used,sizeof speech_text-used,s,len);
    last_piece=host_us();
    fresh_speech=0;
}

/* The reply the game lights under its pointer, by its place among the replies (-1 for none),
 * and the lit ink. The game's own reply lines are bands of warm ink (red well above blue) in
 * its reply box, each in one ink; the lit one is in an ink of its own (Shattered Lands lights
 * its orange in red). Its place among the bands is the reply's: the game's rows are not where
 * the redrawn ones are (Shattered Lands' sit higher), so a place by height lit the wrong one,
 * and an ink told apart by colour alone took Shattered Lands' orange for lit. */
enum { SL_REPLY_FIRST=17, SL_REPLY_PITCH=8, REPLY_LEAST_PIXELS=12 };
static int lit_reply(const uint32_t *palette,const uint8_t *live,const uint8_t *pointer,PanelRegion r,uint32_t *ink)
{
    static unsigned plain_ink;          /* (the replies' ink when none was lit, last seen) */
    int right=r.guest.x+r.guest.w-CONVERSATION_CONTROLS_WIDTH/5;   /* (MORE and the arrows light on their own) */
    int band=-1,in_band=0,band_top=0,skip=0;
    static unsigned count[6][256];
    memset(count,0,sizeof count);
    if (!sequel) {
        /* Shattered Lands prints its replies 8 rows apart, the first 17 below the box's top (its
         * heading's middle 8 below): too close for a blank row between them where a letter hangs
         * (the y of "you" touched "Goodbye." under it), so bands by blank rows ran two replies
         * into one and lit, and chose, the reply above. */
        reply_row_count=nchoices<6?(int)nchoices:6;
        for (int b=0;b<reply_row_count;b++) {
            reply_rows[b]=r.guest.y+SL_REPLY_FIRST+SL_REPLY_PITCH*b;
            for (int y=reply_rows[b]-3;y<=reply_rows[b]+3 && y<200;y++)
                for (int x=r.guest.x;x<right && x<320;x++) {
                    unsigned i=y*320+x, c=palette[live[i]];
                    int red=(c>>16)&255, blue=c&255;
                    if (pointer[i] || red<150 || blue>100 || red-blue<100) continue;
                    count[b][live[i]]++;
                }
        }
    } else {
        for (int y=r.guest.y;y<=r.guest.y+r.guest.h && y<=200;y++) {
            int warm=0;
            if (y<r.guest.y+r.guest.h && y<200)
                for (int x=r.guest.x;x<right && x<320;x++) {
                    unsigned i=y*320+x, c=palette[live[i]];
                    int red=(c>>16)&255, blue=c&255;
                    if (pointer[i] || red<150 || blue>100 || red-blue<100) continue;
                    warm++;
                    if (band>=0 && band<6 && in_band) count[band][live[i]]++;
                    else if (!in_band && band+1<6) count[band+1][live[i]]++;
                }
            if (warm && !in_band) { band++; in_band=1; band_top=y; }
            if (!warm && in_band) {
                in_band=0;
                if (band<6) reply_rows[band]=(band_top+y-1)/2;
            }
        }
        reply_row_count=band+1<6?band+1:6;
        /* (a fleck of warm stone, a few pixels, is no line: one at the box's foot in Notaku's
         * talk counted as a line, and every reply lit and was chosen one off) */
        int kept=0;
        for (int b=0;b<reply_row_count;b++) {
            unsigned all=0;
            for (unsigned c=0;c<256;c++) all+=count[b][c];
            if (all<REPLY_LEAST_PIXELS) continue;
            if (kept!=b) { memcpy(count[kept],count[b],sizeof count[b]); reply_rows[kept]=reply_rows[b]; }
            kept++;
        }
        reply_row_count=kept;
        /* (a heading in the game's ink is a line before the replies) */
        skip=reply_row_count>(int)nchoices?reply_row_count-(int)nchoices:0;
    }
    unsigned ink_of[6]; int n=0;
    for (int b=skip;b<reply_row_count;b++) {
        unsigned most=0;
        for (unsigned c=1;c<256;c++) if (count[b][c]>count[b][most]) most=c;
        if (count[b][most]<6) return -1;
        ink_of[n++]=most;
    }
    if (n<1) return -1;
    /* The plain ink is the one most replies share; with two replies in two inks, the one
     * seen when nothing was lit, else the yellower (lit inks are redder in both games). */
    unsigned plain=ink_of[0]; int plain_n=0;
    for (int a=0;a<n;a++) {
        int k=0;
        for (int b=0;b<n;b++) k+=ink_of[b]==ink_of[a];
        if (k>plain_n || (k==plain_n && ink_of[a]==plain_ink)) { plain=ink_of[a]; plain_n=k; }
    }
    if (n==1) {
        /* One reply (Continue) has nothing to differ from: lit when it is in red (green under
         * half its red: both games' lit inks, not Shattered Lands' orange or Ravager's yellow). */
        unsigned c=palette[ink_of[0]];
        if (((c>>8)&255)*2>=((c>>16)&255)) return -1;
        *ink=c;
        return 0;
    }
    if (plain_n==n) { plain_ink=plain; return -1; }
    if (n-plain_n!=1) return -1;    /* (more than one ink out: not a lit reply) */
    if (n==2 && plain!=plain_ink) {
        unsigned other=ink_of[0]==plain?ink_of[1]:ink_of[0];
        if (other==plain_ink) plain=other;
        else {
            unsigned c0=palette[plain], c1=palette[other];
            /* (green against red: lower is redder) */
            if (((c1>>8)&255)*((c0>>16)&255) > ((c0>>8)&255)*((c1>>16)&255)) plain=other;
        }
    }
    for (int a=0;a<n;a++) if (ink_of[a]!=plain) { *ink=palette[ink_of[a]]; return a; }
    return -1;
}

/* The words of a talk are always in letters of one size, 5x. The box holds five lines; a longer speech goes on on a second
 * page (the longest in either game's scripts has three), with the games' own MORE and arrows, as in their box. It was the
 * letters that shrank to fit the box, so the words changed size from one line of a talk to the next (Daaki, 30 December
 * 2026). */
enum { SPEECH_SCALE=5, SPEECH_LINE=9*SPEECH_SCALE, SPEECH_ROWS=5, SPEECH_HEIGHT=290, SPEECH_LINES=128,
       ARROW_IN=20+5*15, UP_TOP=5*4, MORE_TOP=5*18 };    /* (the arrows' places in the games' box) */

static PanelRect speech_box(void)
{
    PanelRect box=layout.regions[layout.count-1].display;
    if (box.h>SPEECH_HEIGHT) box.h=SPEECH_HEIGHT;
    return box;
}

static PanelRect speech_body(PanelRect box)
{
    return (PanelRect){box.x+35,box.y+22,box.w-CONVERSATION_CONTROLS_WIDTH-70,box.h-42};
}

static int speech_up(void)
{
    /* (a reply list alone: no words over it) */
    return *speech_text && layout.count && (speaker(top_id) || (replies(top_id) && layout.count>1));
}

/* The speech in pages: their number, and the words of page AT (kept within them) in OUT. The breaks between paragraphs go
 * first, if that puts it all on one page. */
static int speech_pages(int *at,char *out,size_t cap)
{
    static char shown[sizeof speech_text];
    PanelRect body=speech_body(speech_box());
    for (int breaks=2;breaks>=0;breaks--) {
        speech_layout(shown,sizeof shown,speech_text,breaks);
        if (!*shown) return 0;
        if (!conversation_text_sized(NULL,body,shown,0,SPEECH_SCALE)) continue;
        *at=0;
        snprintf(out,cap,"%s",shown);
        return 1;
    }
    speech_layout(shown,sizeof shown,speech_text,2);
    const char *line[SPEECH_LINES], *from[SPEECH_LINES], *to[SPEECH_LINES];
    int lines=conversation_lines(body.w,shown,SPEECH_SCALE,line,SPEECH_LINES), pages=0;
    for (int i=0;i<lines;) {
        if (*line[i]=='\n') { i++; continue; }       /* (no blank line at the top of a page) */
        from[pages]=line[i];
        i+=SPEECH_ROWS;
        to[pages++]=i<lines?line[i]:shown+strlen(shown);
    }
    if (*at>=pages) *at=pages-1;
    if (*at<0) *at=0;
    size_t n=(size_t)(to[*at]-from[*at]);
    while (n && (from[*at][n-1]=='\n' || from[*at][n-1]==' ')) n--;
    if (n>=cap) n=cap-1;
    memcpy(out,from[*at],n);
    out[n]=0;
    return pages;
}

static PanelRect speech_arrow(int down)
{
    PanelRect box=speech_box();
    return (PanelRect){box.x+box.w-ARROW_IN,box.y+(down?MORE_TOP:UP_TOP),5*CONVERSATION_ARROW_W,
                       5*(down?CONVERSATION_MORE_H:CONVERSATION_UP_H)};
}

/* STEP 1 or -1: the speech's next page or the one before. 0 when there is none. */
static int turn_speech(int step)
{
    static char words[sizeof speech_text];
    if (!speech_whole || !speech_up()) return 0;
    int pages=speech_pages(&speech_page,words,sizeof words), next=speech_page+step;
    if (next<0 || next>=pages) return 0;
    speech_page=next;
    return 1;
}

/* A left click in a talk: 1 when it turned the speech's page, and is not the game's. Besides the arrows, with no replies up
 * a click anywhere goes to the next page before it goes on in the talk (the game's own went on past words nobody had seen). */
int wide_talk_press(int x,int y)
{
    if (!speech_up()) return 0;
    if (panel_contains(speech_arrow(0),x,y) && turn_speech(-1)) return 1;
    return (!replies(top_id) || panel_contains(speech_arrow(1),x,y)) && turn_speech(1);
}

/* A key in a talk: STEP -1 for Up and Page Up, 1 for Down and Page Down (the games' keys for it), 0 for the ones that go on
 * in a talk with no replies up, Space and Enter. 1 when it is not the game's. */
int wide_talk_key(int step)
{
    if (!speech_up()) return 0;
    if (step) { turn_speech(step); return 0; }      /* (the game's too: its list of replies has the same keys) */
    return !replies(top_id) && turn_speech(1);
}

static void paint_dialogue(uint32_t *dst,const uint32_t *palette,const uint8_t *live,const uint8_t *pointer)
{
    const uint32_t yellow=0xffffdf40,white=0xfff8f4dd;
    speech_whole=0;
    if (speech_up()) {
        static char words[sizeof speech_text];
        int pages=speech_pages(&speech_page,words,sizeof words);
        if (pages) {
            PanelRect speech=speech_box();
            conversation_slab(dst,palette,speech,0);
            conversation_text_sized(dst,speech_body(speech),words,yellow,SPEECH_SCALE);
            speech_whole=1;
        }
        for (int down=0;down<2;down++) if (down?speech_page<pages-1:speech_page>0) {
            PanelRect r=speech_arrow(down);
            conversation_arrow(dst,palette,r.x,r.y,down,panel_contains(r,hand_x,hand_y));
        }
    }
    if (!replies(top_id) || !nchoices) return;
    PanelRect box=layout.regions[0].display;
    /* (the replies in the words' letters, 8 dots from line to line as the first game's own: they stood in 4x) */
    /* The guest binds keys 1–5 to the five displayed rows, then adds its
     * scroll offset when it returns the choice to the script. */
    unsigned visible=nchoices;
    if(!visible || box.h < 65+(int)visible*40) return;
    for(unsigned i=0;i<visible;i++){
        PanelRect line={box.x+90,box.y+65+(int)i*40,box.w-CONVERSATION_CONTROLS_WIDTH-120,SPEECH_LINE};
        if(!conversation_text_sized(NULL,line,choices[i],yellow,SPEECH_SCALE)) return;
    }
    conversation_slab(dst,palette,box,1);
    conversation_heading(dst,(PanelRect){box.x+30,box.y+30,box.w-CONVERSATION_CONTROLS_WIDTH-60,44},reply_title,white,0);
    uint32_t lit_ink=yellow;
    int lit=lit_reply(palette,live,pointer,layout.regions[0],&lit_ink);
    for(unsigned i=0;i<visible;i++){
        char number[8];
        snprintf(number,sizeof number,"%u.",i+1);
        int y=box.y+65+(int)i*40;
        conversation_text_sized(dst,(PanelRect){box.x+28,y,50,SPEECH_LINE},number,white,SPEECH_SCALE);
        /* (lit as the game lights it, in its ink) */
        int here=lit==(int)i;
        conversation_text_sized(dst,(PanelRect){box.x+90,y,box.w-CONVERSATION_CONTROLS_WIDTH-120,SPEECH_LINE},choices[i],here?lit_ink:yellow,SPEECH_SCALE);
    }
}
