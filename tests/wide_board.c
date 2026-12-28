/* The creation board's picture kept to tell when it is no longer drawn (keep_board, shows_map in
 * runtime/wide_screens.c). The first picture with a spell window over the board came while the board was still
 * the top window in the game's list, and the map stood there between two spell windows: both were kept as the
 * board, and the scroll lost its middle or stood in a bright square of the small map. A clock of the test's own. */
#include <assert.h>
#include "../runtime/runtime.h"
static uint64_t now_us=1000000;
static uint64_t test_clock(void) { return now_us; }
#define host_us test_clock
#include "../runtime/wide_screens.c"
#undef host_us

static GameDesc game;
static uint32_t code_base[DS_CODE_N];
uint32_t *ds_code_base=code_base;
const GameDesc *g_game=&game;
int recomp_mem_read8(CPU *cpu,uint32_t addr,uint8_t *out) { return 0; }
int recomp_mem_write8(CPU *cpu,uint32_t addr,uint8_t val) { return 0; }
int dos_host_path(const char *name,char *path,size_t size,int read_only) { return 0; }

static uint32_t dst[1920*1080], palette[256];
static uint8_t map_picture[64000], plain_board[64000], with_scroll[64000];
static uint16_t before[64000];
static const PanelRect SCROLL={50,40,140,100};

/* One picture LIVE with these windows in the game's list, MS after the last; the colour drawn at a guest pixel. */
static uint32_t draw(const uint8_t *live,int listed,int scroll,int ms,int x,int y)
{
    now_us+=(uint64_t)ms*1000;
    windows.count=over_board.count=0;
    board_up=listed;
    board_top=listed && !scroll;
    picks_up=scroll;
    if (scroll) windows.boxes[windows.count++]=over_board.boxes[over_board.count++]=SCROLL;
    if (listed) windows.boxes[windows.count++]=(PanelRect){0,0,320,200};
    memset(dst,0,sizeof dst);
    wide_screen_draw(dst,palette,live,NULL,before,before,NULL);
    return dst[(WINDOW_TOP+y*WINDOW_SCALE+2)*1920+WINDOW_LEFT+x*WINDOW_SCALE+2]&0xffffff;
}

int main(void)
{
    for (int i=0;i<256;i++) palette[i]=0xff000000|(uint32_t)(i*0x010101);
    for (int i=0;i<64000;i++) {
        map_picture[i]=(uint8_t)(20+(i*7+i/320)%50);
        before[i]=map_picture[i];
        plain_board[i]=(uint8_t)(100+(i*3+i/320)%50);
    }
    memcpy(with_scroll,plain_board,sizeof with_scroll);
    static uint8_t map_scroll[64000];
    memcpy(map_scroll,map_picture,sizeof map_scroll);
    for (int y=SCROLL.y;y<SCROLL.y+SCROLL.h;y++) for (int x=SCROLL.x;x<SCROLL.x+SCROLL.w;x++)
        with_scroll[y*320+x]=map_scroll[y*320+x]=200;
    const int in_x=120, in_y=90, out_x=280, out_y=20, out=out_y*320+out_x;

    assert(draw(plain_board,1,0,16,out_x,out_y)==plain_board[out]*0x010101u);
    draw(plain_board,1,0,1000,0,0);
    draw(with_scroll,1,0,16,0,0);                              /* the scroll drawn, not yet in the list */
    assert(draw(with_scroll,1,1,16,out_x,out_y)==plain_board[out]*0x010101u);
    assert(draw(with_scroll,1,1,16,in_x,in_y)==200*0x010101u);
    assert(draw(map_scroll,1,1,16,in_x,in_y)==200*0x010101u);  /* the map drawn over the board: the scroll whole */
    assert(draw(map_scroll,1,1,16,out_x,out_y)==0);            /* (and the wide map's own beside it) */
    assert(draw(map_picture,1,0,16,out_x,out_y)==0);           /* between two windows: no small map */
    draw(map_picture,1,0,1000,0,0);
    assert(draw(map_scroll,1,1,16,out_x,out_y)==0);
    assert(draw(map_scroll,1,1,16,in_x,in_y)==200*0x010101u);
    puts("wide board tests passed");
    return 0;
}
