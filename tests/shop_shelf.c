#include "../runtime/shop_shelf.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    ShelfPage page={.page=1};
    ShelfOffer requested={.page=1,.slot=0,.record=14,.item=25,.entity=7,
                          .type=9,.quantity=2,.unit_price=300,.price="750$"};
    page.offers[0]=requested;
    assert(shelf_same_offer(&page,&requested));
    /* Identical stock with an identical quote must still select this record. */
    page.offers[0].record++;
    assert(!shelf_same_offer(&page,&requested));
    page.offers[0]=requested;
    page.offers[0].item++;
    assert(!shelf_same_offer(&page,&requested));
    page.offers[0]=requested;
    strcpy(page.offers[0].price,"749$");
    assert(!shelf_same_offer(&page,&requested));
    page.offers[0]=requested;
    page.offers[0].quantity--;
    assert(!shelf_same_offer(&page,&requested));
    page.offers[0]=requested;
    requested.page=0;
    assert(!shelf_same_offer(&page,&requested));
    requested.page=1;
    requested.slot=1; /* empty part of the last native page */
    assert(!shelf_same_offer(&page,&requested));
    requested.slot=6;
    assert(!shelf_same_offer(&page,&requested));
    for (unsigned a=0;a<SHELF_CAPACITY;a++) {
        PanelRect cell=shelf_cell(a/6,a%6);
        assert(cell.x+cell.w<=1894 && cell.y+cell.h<=886);
        if (a>=12 && a%3==2) assert(cell.y+cell.h>=850);
        PanelRect paged=shelf_cell(a/6+SHELF_PAGES,a%6);
        assert(paged.x==cell.x && paged.y==cell.y);
        for (unsigned b=0;b<SHELF_CAPACITY;b++) {
            PanelRect next=shelf_cell(b/6,b%6);
            assert(panel_contains(next,cell.x,cell.y)==(a==b));
            assert(panel_contains(next,cell.x+cell.w-1,cell.y+cell.h-1)==(a==b));
            assert(panel_contains(next,cell.x+cell.w/2,cell.y+cell.h/2)==(a==b));
        }
    }
}
