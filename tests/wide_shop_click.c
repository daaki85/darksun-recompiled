/* A click on the wide shop's shelf (wide_shop_press, wide_shop_mouse, runtime/wide.c): the good clicked is the
 * good pressed in the game's own six-item panel, its page turned to first. The page is also turned to when the
 * hand only rests on a good of another page (its name then shows): a click made while that turn was on its way
 * was lost, on the good itself or on one of another page. Both games' builds; the game's part (its page drawn
 * at MORE, its records) is played by the test. */
#define main ravager_wide_main
#define host_us real_host_us
#include "ravager_wide.c"
#undef host_us
#undef main
static uint64_t clock_us = 1000000;
uint64_t host_us(void) { return clock_us; }
#include "../runtime/shop_shelf.h"
static int inventory_up(void) { return 1; }
#define wide_screen_inventory inventory_up
#define shelf_record_matches(cpu, ds, sequel, offer) 1
#include "../runtime/wide.c"
int dos_host_path(const char *dos, char *out, size_t n, int must_exist) { (void)dos; (void)out; (void)n; (void)must_exist; return 0; }
int recomp_mem_write8(CPU *c, uint32_t addr, uint8_t val) { (void)c; (void)addr; (void)val; return 0; }

enum { DATA = 0x5000, POLL_US = 20000 };

/* The game's page, as its shop draws it */
static void show(unsigned page)
{
    shown = shelf[page % SHELF_PAGES];
    shop_ready = 1;
}

static void shop(unsigned first)
{
    memset(shelf, 0, sizeof shelf);
    for (unsigned p = 0; p < SHELF_PAGES; p++) {
        shelf[p].page = first + p;
        shelf[p].buyer = wide_inventory_member(&cpu); shelf[p].seller = shop_object = 77;
        for (unsigned i = 0; i < 6; i++)
            shelf[p].offers[i] = (ShelfOffer){.page = first+p, .slot = i, .record = 6*(first+p)+i, .item = 1,
                                              .quantity = 1, .x = 250+20*i, .y = 100, .price = "5$"};
    }
    shop_total = 48; shop_action = SHOP_IDLE; shop_hover_on = shop_swallow = 0;
    shop_more_guest = (PanelRect){300, 180, 10, 10};
    show(first);
}

/* The game's mouse polls till TURN good pages are turned and the click made, or a second gone: the good the
 * game was pressed on (its page times six, its place), -1 none. PRESS_AT a click on (page, slot) once the turn
 * has begun. */
static int pressed(int click_page, int click_slot, int during_turn)
{
    int good = -1, more = 0, clicked = !during_turn;
    for (int t = 0; t < 1500000; t += POLL_US) {
        clock_us += POLL_US;
        int x = 160, y = 8, b = 0;
        wide_shop_mouse(&x, &y, &b);
        if (b && x == 305) more = 1;
        else if (more && !b) {               /* MORE let go of: the page asked for is drawn */
            more = 0;
            show(target_page);
        } else if (b && y == 92) {
            assert(b == 1);
            good = 6*(int)shown.page + (x-250)/20;
        }
        if (!clicked && more) {              /* (the page on its way) */
            PanelRect cell = shelf_cell(click_page, click_slot);
            assert(wide_shop_press(cell.x+cell.w/2, cell.y+cell.h/2, 1));
            clicked = 1;
        }
    }
    assert(shop_action == SHOP_IDLE);
    return good;
}

static void rest(int page, int slot)
{
    int x, y;
    PanelRect cell = shelf_cell(page, slot);
    assert(wide_shop_hover(cell.x+cell.w/2, cell.y+cell.h/2, &x, &y));
}

int main(void)
{
    lock = SDL_CreateMutex(); assert(lock);
    cpu.mem = calloc(1, MEM_SIZE); assert(cpu.mem);
    g_cpu = &cpu; ds = DATA;
    for (int k = 0; k < 2; k++) {
        ravager = k; game.tag = k ? "ds2o" : "ds1o";
        for (int first = 0; first <= 4; first += 4) {         /* the shelf's first four pages, and the next */
            shop(first);
            PanelRect cell = shelf_cell(first+2, 3);
            assert(wide_shop_press(cell.x+5, cell.y+5, 1));
            assert(pressed(0, 0, 0) == 6*(first+2)+3);        /* a click with no rest first */
            shop(first); rest(first+1, 4);
            assert(pressed(0, 0, 0) == -1 && (int)shown.page == first+1);   /* a rest alone: the page, no click */
            shop(first); rest(first+1, 4);
            assert(pressed(first+1, 4, 1) == 6*(first+1)+4);  /* the good clicked as its page turns */
            shop(first); rest(first+1, 4);
            assert(pressed(first+3, 2, 1) == 6*(first+3)+2);  /* another's page, while the first one's turns */
        }
        /* the shelf's own MORE: what is on the way is another shelf, and a good of this one is not taken up */
        shop(0);
        PanelRect more = shelf_more_button();
        assert(wide_shop_press(more.x+5, more.y+5, 1) && target_page == 4);
        PanelRect cell = shelf_cell(1, 1);
        assert(wide_shop_press(cell.x+5, cell.y+5, 1) && !shop_then);
    }
    puts("wide shop click tests passed");
    return 0;
}
