/* The wide talk box's words across a change of face: words nobody has read yet stay, and what the face says goes on
 * after them; once they are read, or when they are left from a talk that ended, a new face starts an empty box. What a
 * trader says once the shop closes stands alone, as in the game's box: not on the end of the words before it.
 * And its letters keep one size: a longer speech goes on on a second page. */
#include <assert.h>
#define conversation_art_load art_there
#include "../runtime/wide_screens.c"
#undef conversation_art_load
#include "../runtime/conversation_art.c"     /* (for a font of the test's own) */

static GameDesc game;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base=code_base;
const GameDesc *g_game=&game;
static uint8_t memory[MEM_SIZE];
static uint64_t now_us=5000000;
int recomp_mem_read8(CPU *cpu,uint32_t addr,uint8_t *out) { return 0; }
int recomp_mem_write8(CPU *cpu,uint32_t addr,uint8_t val) { return 0; }
int dos_host_path(const char *name,char *path,size_t size,int read_only) { return 0; }
unsigned wide_inventory_member(CPU *cpu) { return 0; }
void wide_vga_portrait_rows(unsigned page,int y,uint8_t rows[7][48]) {}
const char *wide_env(const char *name) { return NULL; }
uint64_t host_us(void) { return now_us; }
int art_there(int ravager,int obsidian) { return 1; }
void wide_creation_read(CPU *cpu,unsigned ds,int ravager,int screen) {}
void wide_shop_close(void) {}
int creation_window(unsigned id) { return 0; }
int pick_window(unsigned id) { return 0; }
int wide_shop_more(void) { return 0; }
PanelRect shelf_more_button(void) { return (PanelRect){0}; }
static int shop_up;
int wide_shop_ready(void) { return shop_up; }

enum {CLEAR=4,FACE=1,WORDS=2};

static void say(CPU *cpu,unsigned op,const char *words)
{
    mem_write16(cpu,cpu->ss,cpu->sp+4,op);
    mem_write16(cpu,cpu->ss,cpu->sp+6,0x100);
    mem_write16(cpu,cpu->ss,cpu->sp+8,0x3000);
    strcpy((char *)memory+0x30100,words);
    wide_screen_text(cpu,2);
}

/* A letter is 5 dots wide here, a word of three with its space 20: 14 to a line of 277, and five lines to a page. */
enum { LINE=14, PAGE=5*LINE };
static void show(const char *words,int with_replies)
{
    const PanelRect guest={56,0,264,58};
    layout.count=0;
    if (with_replies) region(guest,(PanelRect){50,754,1820,290});
    region(guest,(PanelRect){50,36,280,290});
    region(guest,(PanelRect){330,36,1540,290});
    top_id=with_replies?3008:3007;
    strcpy(speech_text,words);
    speech_page=0;
    speech_whole=1;
}
static char page_words[sizeof speech_text];
static int pages(void) { return speech_pages(&speech_page,page_words,sizeof page_words); }

static void second_page(void)
{
    char words[2048]="";
    height=9;
    font[0]=5;      /* (every letter this one glyph, blank) */
    for (int i=0;i<PAGE;i++) strcat(words,"abc ");
    show(words,0);
    assert(pages()==1 && !wide_talk_press(700,600) && !wide_talk_key(0));      /* (one page: the click is the game's) */
    strcat(words,"last");
    for (int with=0;with<2;with++) {
        PanelRect up,down;
        show(words,with);
        up=speech_arrow(0); down=speech_arrow(1);
        assert(down.x+down.w<=1870 && down.y+down.h<=36+290 && up.y+up.h<=down.y);
        assert(pages()==2 && strlen(page_words)==4*PAGE-1 && !strstr(page_words,"last"));
        assert(!wide_talk_press(up.x+5,up.y+5) == with);        /* (no page before: with no replies up it goes on all the same) */
        speech_page=0;
        assert(wide_talk_press(down.x+5,down.y+5) && speech_page==1);
        assert(pages()==2 && !strcmp(page_words,"last"));
        assert(!wide_talk_press(700,600));                      /* (all read: the click is the game's) */
        assert(wide_talk_press(up.x+5,up.y+5) && speech_page==0);
        assert(wide_talk_press(700,600)==!with && speech_page==!with);      /* (elsewhere: only with no replies up) */
        speech_page=0;
        assert(wide_talk_key(0)==!with && speech_page==!with);  /* (Space) */
        speech_page=0;
        assert(!wide_talk_key(1) && speech_page==1 && !wide_talk_key(1) && speech_page==1 && !wide_talk_key(-1) && !speech_page);
    }
    /* (a page does not begin with the blank line between paragraphs) */
    words[4*PAGE]=0;
    strcat(words,"\n\nNext.");
    for (int i=0;i<2*PAGE;i++) strcat(words," abc");
    show(words,1);
    speech_page=1;
    assert(pages()==4 && !strncmp(page_words,"Next.",5));
    speech_page=9;
    assert(pages()==4 && speech_page==3);
}

/* The game's list of windows, IDS from the front. */
enum { DS=0x1000, WINDOW=0x3000 };
static void windows_up(CPU *cpu,int rav,int n,const unsigned *ids)
{
    unsigned head=rav?0xa105:0xa12f;
    mem_write16(cpu,DS,head-2,n);
    for (int i=0;i<n;i++) {
        unsigned at=0x1000+0x200*(ids[i]&15);
        if (!i) mem_write32(cpu,DS,head,(uint32_t)WINDOW<<16|at);
        if (i) mem_write32(cpu,WINDOW,0x1000+0x200*(ids[i-1]&15)+0xee,(uint32_t)WINDOW<<16|at);
        int map=i==n-1;
        mem_write16(cpu,WINDOW,at+8,ids[i]);
        mem_write16(cpu,WINDOW,at+0x96,0);
        mem_write16(cpu,WINDOW,at+0x98,replies(ids[i])?140:0);
        mem_write16(cpu,WINDOW,at+0xbe,map?320:318);
        mem_write16(cpu,WINDOW,at+0xc0,map?200:58);
    }
    wide_screens_read(cpu,DS,rav,2);
}
/* An answer's words come before its replies, one by one: no picture of them over the last ones (issue 513); and the
 * speech's box put before its replies' for a moment takes them from nobody's sight. */
static void answers(CPU *cpu,int rav)
{
    unsigned list=rav?0x6321:0x5502, up[]={rav?12501:3008,rav?12500:3007,rav?19501:3001}, turned[]={up[1],up[0],up[2]};
    mem_write8(cpu,DS,list,0); mem_write8(cpu,DS,list+1,2);
    strcpy((char *)memory+DS*16+list+2+51,"Fruits"); strcpy((char *)memory+DS*16+list+2+102,"Wands");
    say(cpu,FACE,""); say(cpu,WORDS,"What do you want?");
    windows_up(cpu,rav,3,up);
    assert(nchoices==2 && layout.count==3 && !wide_screen_answering(now_us));
    mem_write8(cpu,DS,list+1,0);                /* one picked: they stay while nothing is said */
    windows_up(cpu,rav,3,up);
    assert(nchoices==2 && !wide_screen_answering(now_us));
    now_us+=1500000;
    say(cpu,FACE,""); say(cpu,WORDS,"Which fruit?");
    assert(wide_screen_answering(now_us));
    now_us+=100000;
    strcpy((char *)memory+DS*16+list+2+51,"Lemon");
    mem_write8(cpu,DS,list+1,1);
    windows_up(cpu,rav,3,up);
    assert(nchoices==1 && wide_screen_answering(now_us));   /* (more on their way) */
    mem_write8(cpu,DS,list+1,2);
    windows_up(cpu,rav,3,turned);
    assert(top_id==up[0] && nchoices==2 && layout.count==3 && own_box_count==2);
    now_us+=60000;
    assert(!wide_screen_answering(now_us));
    mem_write8(cpu,DS,list+1,0);                /* a script that ends there, its last words over the old replies */
    now_us+=1500000;
    say(cpu,FACE,""); say(cpu,WORDS,"Farewell.");
    windows_up(cpu,rav,3,up);
    assert(wide_screen_answering(now_us) && nchoices==2);
    now_us+=300000;
    assert(!wide_screen_answering(now_us));
    windows_up(cpu,rav,2,up+1);             /* (and the box alone) */
    now_us+=60000;
    assert(!wide_screen_answering(now_us));
}

int main(void)
{
    second_page();
    for (int rav=0;rav<2;rav++) {
        CPU talk={.mem=memory,.ss=0x2000,.sp=0x800};
        answers(&talk,rav);
        replies_window=0; nchoices=0;
    }
    layout.count=0; top_id=0; speech_text[0]=0;
    CPU cpu={.mem=memory,.ss=0x2000,.sp=0x800};
    say(&cpu,CLEAR,"");
    say(&cpu,WORDS,"You give her the coins, and");
    say(&cpu,FACE,"");
    say(&cpu,WORDS,"Eat it in good health.");
    assert(!strcmp(speech_text,"You give her the coins, and\nEat it in good health."));
    say(&cpu,WORDS,"MORE");  /* (read: the next face starts an empty box) */
    say(&cpu,FACE,"");
    say(&cpu,WORDS,"Goodbye.");
    assert(!strcmp(speech_text,"Goodbye."));
    now_us+=1500000;  /* (left from a talk that ended without a click) */
    say(&cpu,FACE,"");
    say(&cpu,WORDS,"Who are these strangers?");
    assert(!strcmp(speech_text,"Who are these strangers?"));
    now_us+=1500000;
    say(&cpu,FACE,"");
    say(&cpu,WORDS,"I've got a fine supply of weapons.");
    shop_wipes_speech();     /* (another screen: the words go on) */
    say(&cpu,WORDS," Look at them.");
    assert(!strcmp(speech_text,"I've got a fine supply of weapons. Look at them."));
    shop_up=1; shop_wipes_speech(); shop_up=0;
    say(&cpu,WORDS,"What else might ");
    shop_wipes_speech();
    say(&cpu,WORDS,"you require?");
    assert(!strcmp(speech_text,"What else might you require?"));
    puts("wide speech ok");
    return 0;
}
