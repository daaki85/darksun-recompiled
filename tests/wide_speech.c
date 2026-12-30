/* The wide talk box's words across a change of face: words nobody has read yet stay, and what the face says goes on
 * after them; once they are read, or when they are left from a talk that ended, a new face starts an empty box.
 * And its letters keep one size: a longer speech has a taller box. */
#include <assert.h>
#include "../runtime/wide_screens.c"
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

enum {CLEAR=4,FACE=1,WORDS=2};

static void say(CPU *cpu,unsigned op,const char *words)
{
    mem_write16(cpu,cpu->ss,cpu->sp+4,op);
    mem_write16(cpu,cpu->ss,cpu->sp+6,0x100);
    mem_write16(cpu,cpu->ss,cpu->sp+8,0x3000);
    strcpy((char *)memory+0x30100,words);
    wide_screen_text(cpu,2);
}

/* The box's height for N words of three letters. A letter is 5 dots wide here, a word with its space 20: 14 to a line of 277. */
enum { LINE=14 };
static int box_height(int n,int with_replies)
{
    const PanelRect guest={56,0,264,58};
    layout.count=0;
    if (with_replies) region(guest,(PanelRect){50,754,1820,290});
    region(guest,(PanelRect){50,36,280,290});
    region(guest,(PanelRect){330,36,1540,290});
    speech_stock_h=290;
    top_id=with_replies?3008:3007;
    speech_text[0]=0;
    for (int i=0;i<n;i++) strcat(speech_text,i+1<n?"abc ":"abc");
    size_speech();
    return layout.regions[layout.count-1].display.h;
}

static void one_letter_size(void)
{
    height=9;
    font[0]=5;      /* (every letter this one glyph, blank) */
    /* (no box of the game's height holds more than five lines; each line more makes it 45 taller) */
    assert(box_height(1,0)==290 && box_height(5*LINE,0)==290);
    for (int lines=6;lines<=14;lines++) for (int with=0;with<2;with++) {
        int h=box_height(lines*LINE,with);
        assert(h==42+45*lines);
        assert(!with || 36+h<layout.regions[0].display.y);
        PanelRect box=layout.regions[layout.count-1].display;
        assert(conversation_text_sized(NULL,speech_body(box),speech_text,0,5));
        assert(layout.regions[layout.count-2].display.h==290);     /* (the face keeps its size) */
    }
    assert(box_height(30*LINE,1)==42+45*14);        /* (the tallest) */
    assert(box_height(3,1)==290);                   /* (and back) */
}

int main(void)
{
    one_letter_size();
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
    puts("wide speech ok");
    return 0;
}
