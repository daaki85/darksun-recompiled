/* Synthetic Look targets in each game's memory layout. With the local
 * RESOURCE.GFFs, also paint with each game's font and stone. */
#include <assert.h>
#include "../runtime/wide_screens.c"

static GameDesc game;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base=code_base;
const GameDesc *g_game=&game;
static uint8_t memory[MEM_SIZE];
static uint32_t pixels[1920*1080], palette[256];
int recomp_mem_read8(CPU *cpu,uint32_t addr,uint8_t *out) { return 0; }
int recomp_mem_write8(CPU *cpu,uint32_t addr,uint8_t val) { return 0; }

int dos_host_path(const char *name,char *path,size_t size,int read_only)
{
    snprintf(path,size,"game/ds%d/RESOURCE.GFF",sequel+1);
    return 1;
}

static void check(int rav)
{
    CPU cpu={.mem=memory};
    unsigned ds=0x1000, hdr=0xb010;
    memset(memory,0,sizeof memory);
    game=(GameDesc){.entry_cs=0xa0};
    sequel=rav;
    mem_write16(&cpu,ds,rav?0x8ca:0x844,12);
    unsigned thing=rav?0x3fe9:0x3a12, off=(rav?0xc33:0xc36)+36;
    mem_write8(&cpu,thing,off,2);
    mem_write16(&cpu,thing,off+1,6);
    mem_write32(&cpu,ds,rav?0x19c9:0x1665,0x50000000);
    mem_write32(&cpu,ds,rav?0x19c5:0x1661,0x60000000);
    unsigned rec=0x50000+6*(rav?0x31:0x3a), sheet=0x60000+2*(rav?0x48:0x47);
    memory[rec]=27;
    memory[rec+4]=2;
    memory[rec+(rav?0x16:0x1f)]=254;
    memory[sheet+8]=45;
    memory[sheet+(rav?0x23:0x29)]=30;
    memory[sheet+(rav?0x14:0x1a)]=9;
    read_look(&cpu,ds,rav);
    assert(!*look_text && !*look_details);

    game.tsr_code=hdr;
    memcpy(memory+hdr*16,rav?"DSCLOGR1":"DSCLOGvf",8);
    mem_write16(&cpu,hdr,154,12);
    mem_write16(&cpu,hdr,150,7);
    mem_write16(&cpu,hdr,158,0x100);
    mem_write16(&cpu,hdr,1834,0xc000);
    memset(memory+0xc0100,'W',LOOK_SIZE-1);
    memory[0xc0100+LOOK_SIZE-2]='!';
    /* A completed reply must stay hidden while the option is off. */
    mem_write16(&cpu,hdr,152,7);
    read_look(&cpu,ds,rav);
    assert(!*look_text && !*look_details);
    mem_write16(&cpu,hdr,152,6);
    mem_write16(&cpu,hdr,160,1);
    read_look(&cpu,ds,rav);
    assert(!*look_text && !*look_details);
    mem_write16(&cpu,hdr,152,7);
    read_look(&cpu,ds,rav);
    assert(strlen(look_details)==LOOK_SIZE-1);
    assert(!*look_text);

    /* A short Loader reply contains the counted AC, even when compressed. */
    memory[0xc0100]=0;
    mem_write16(&cpu,hdr,156,0x900);
    strcpy((char *)memory+hdr*16+0x900,"HP27/45 AC-3|THAC0 -2 AL CE");
    read_look(&cpu,ds,rav);
    assert(!strcmp(look_text,"HP: 27/45\nAC: -3\nTHAC0: -2\nMagic resist: 30%\nChaotic evil") && !*look_details);
    memset(memory+0xc0100,'W',LOOK_SIZE-1);
    read_look(&cpu,ds,rav);

    char path[80];
    dos_host_path(NULL,path,sizeof path,1);
    FILE *file=fopen(path,"rb");
    if (!file) return;
    fclose(file);
    static uint8_t live[64000],mask[64000];
    memset(mask,1,sizeof mask);
    memset(live,1,sizeof live);
    for (int i=0;i<256;i++) palette[i]=0xff000000u+i;
    for (int x=0;x<=228;x+=76) {
        PanelRect box={x,123,92,77};
        windows.boxes[0]=box;
        look_box.w=0;
        if (x==76) {
            look_description("Example: HP 64/72, AC -4, THAC0 7, 2 attacks a round, magic resistance 25 pct, chaotic evil. Half damage from fire. Immune to cold.");
            assert(!strcmp(look_text,"HP 64/72\nAC -4\nTHAC0 7\n2 APR\nMR 25%\nChaotic evil"));
            assert(!strcmp(look_details,"Half damage from fire.\nImmune to cold."));
        }
        if (x==152) {
            memory[0xc0100]=0;
            read_look(&cpu,ds,rav);
        }
        if (x==228) {
            game.tsr_code=0;
            read_look(&cpu,ds,rav);
            assert(!*look_text && !*look_details);
            layout_look(box);
            assert(!look_box.w && windows.boxes[0].w==92);
            continue;
        }
        layout_look(box);
        if (x==152) assert(look_scale==WINDOW_SCALE && look_box.h==box.h*5);
        else assert(look_box.h>box.h*5);
        assert(look_box.w==910 && look_box.w>box.w*5 && look_box.x>=40 && look_box.x+look_box.w<=1880);
        assert(look_box.y>=40 && look_box.y+look_box.h<=1040);
        memset(pixels,0,sizeof pixels);
        int button=(box.y+67)*320+box.x+78;
        live[button]=2;
        live[(box.y+66)*320+box.x+58]=3; /* right tip of third diamond */
        draw_look(pixels,palette,live,mask,box);
        int right=look_box.x+look_box.w,bottom=look_box.y+look_box.h;
        int gx,gy;
        assert(pixels[(bottom-55)*1920+look_box.x+58*5]==palette[3]);
        assert(pixels[(bottom-50)*1920+right-70]==palette[2]);
        assert(wide_screen_hit(right-70,bottom-50,&gx,&gy));
        assert(gx==box.x+78 && gy==box.y+67);
        assert(wide_screen_hit(look_box.x+50,bottom-50,&gx,&gy));
        assert(gx==box.x+10 && gy==box.y+67);
        assert(wide_screen_hit(look_box.x+500,bottom-50,&gx,&gy));
        assert(gy<box.y+LOOK_FOOT);
        /* A continuous bar, with neither the old right edge nor a gap. */
        for (int k=30;k<look_box.w-30;k++)
            assert(pixels[(look_box.y+40)*1920+look_box.x+k]==palette[1]);
        int ink=0;
        for (int i=0;i<1920*1080;i++) if (pixels[i]) {
            assert(panel_contains(look_box,i%1920,i/1920));
            if (pixels[i]==palette[rav?0xf3:31] && i%1920>=look_box.x+LOOK_COLUMN*5 &&
                i/1920>=look_box.y+80 && i/1920<bottom-95) ink++;
        }
        assert(ink>0);
    }
}

int main(void)
{
    check(0);
    check(1);
    return 0;
}
