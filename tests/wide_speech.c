/* The wide talk box's words across a change of face: words nobody has read yet stay, and what the face says goes on
 * after them; once they are read, or when they are left from a talk that ended, a new face starts an empty box. What a
 * trader says once the shop closes stands alone, as in the game's box: not on the end of the words before it. */
#include <assert.h>
#include "../runtime/wide_screens.c"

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

int main(void)
{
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
