#ifndef DS_SHOP_SHELF_H
#define DS_SHOP_SHELF_H
#include "wide_layout.h"
#include "runtime.h"

enum { SHELF_PAGES=4, SHELF_CAPACITY=6*SHELF_PAGES };

typedef struct {
    unsigned record, item, entity, type, quantity, unit_price;
    unsigned page, slot;
    int x, y;
    char price[16];
} ShelfOffer;

typedef struct {
    unsigned page, buyer, seller;
    ShelfOffer offers[6];
} ShelfPage;

int shelf_stock_heads(CPU *cpu,unsigned ds,int sequel,unsigned load,unsigned seller,unsigned heads[3]);
void shelf_read_quote(CPU *c,unsigned ds,int sequel,ShelfPage *page);
int shelf_same_offer(const ShelfPage *page,const ShelfOffer *offer);
int shelf_record_matches(CPU *c,unsigned ds,int sequel,const ShelfOffer *offer);
PanelRect shelf_more_button(void);
PanelRect shelf_cell(unsigned page,unsigned slot);
#endif
