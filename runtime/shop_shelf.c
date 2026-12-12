#include "shop_shelf.h"
#include "guest_data.h"
#include <string.h>

static int record(CPU *c,unsigned table,unsigned index,unsigned size,const uint8_t **out)
{
    unsigned off=(table&65535)+index*size;
    unsigned at=(table>>16)*16+off;
    if (!table || off+size>65536 || !guest_data(at,size)) return 0;
    *out=c->mem+at;
    return 1;
}

static unsigned word(const uint8_t *p)
{
    return p[0]+((unsigned)p[1]<<8);
}

/* Loader buyback prepends its item to the last available merchant list.
 * Include all three heads, since an empty pack can acquire a new list. */
int shelf_stock_heads(CPU *c,unsigned ds,int sequel,unsigned load,unsigned seller,unsigned heads[3])
{
    unsigned segment=load+(sequel?0x3f49:0x3972);
    unsigned things=(segment<<16)|(sequel?0xc33:0xc36);
    unsigned creatures=mem_read32(c,ds,sequel?0x19c9:0x1665);
    const uint8_t *thing,*creature;
    if (seller>=520 || !record(c,things,seller,3,&thing) || thing[0]!=2 ||
        word(thing+1)>=512 || !record(c,creatures,word(thing+1),sequel?49:58,&creature))
        return 0;
    for (int i=0;i<3;i++) {
        unsigned list=word(creature+8+2*i);
        heads[i]=9999;
        if (list<520 && record(c,things,list,3,&thing) && thing[0]==1)
            heads[i]=word(thing+1);
    }
    return 1;
}

static int read_identity(CPU *c,unsigned ds,int sequel,ShelfOffer *offer)
{
    const uint8_t *entry,*item;
    unsigned stride=sequel?23:21;
    unsigned ref=mem_read16(c,ds,(sequel?0x9b7a:0x9408)+2*offer->slot);
    if (!record(c,mem_read32(c,ds,sequel?0x619d:0x542e),ref,10,&entry)) return 0;
    unsigned id=word(entry+4);
    if (word(entry+2)!=1 || id>=9999 ||
        !record(c,mem_read32(c,ds,sequel?0x19c1:0x165d),id,stride,&item)) return 0;
    offer->record=ref;
    offer->item=id;
    offer->entity=word(item);
    offer->type=word(item+10);
    offer->unit_price=word(item+6);
    offer->quantity=item[2];
    return 1;
}

static int same_identity(const ShelfOffer *a,const ShelfOffer *b)
{
    return a->item==b->item && a->record==b->record && a->entity==b->entity &&
        a->type==b->type && a->quantity==b->quantity && a->unit_price==b->unit_price;
}

int shelf_record_matches(CPU *c,unsigned ds,int sequel,const ShelfOffer *offer)
{
    if (offer->slot>=6) return 0;
    ShelfOffer current={.slot=offer->slot};
    return read_identity(c,ds,sequel,&current) && same_identity(&current,offer);
}

int shelf_same_offer(const ShelfPage *page,const ShelfOffer *offer)
{
    if (offer->slot>=6) return 0;
    const ShelfOffer *current=&page->offers[offer->slot];
    return page->page==offer->page && current->price[0] && same_identity(current,offer) &&
        !strcmp(offer->price,current->price);
}

void shelf_read_quote(CPU *c,unsigned ds,int sequel,ShelfPage *page)
{
    if (c->si<30 || c->si>=36) return;
    ShelfOffer item={.page=mem_read16(c,ds,sequel?0x2932:0x2ed0),.slot=c->si-30u};
    if (!read_identity(c,ds,sequel,&item)) return;
    item.x=(int16_t)mem_read16(c,c->ss,c->bp-2);
    item.y=(int16_t)mem_read16(c,c->ss,c->bp-4);
    if (item.x<20 || item.x>300 || item.y<18 || item.y>192) return;
    /* This local contains the final 32-bit stack price after markup and
     * charisma. Refuse an unterminated or partially written amount. */
    for (unsigned i=0;i<sizeof item.price-1;i++) {
        int ch=mem_read8(c,c->ss,c->bp-0x56+i);
        if (ch=='$' && i && !mem_read8(c,c->ss,c->bp-0x55+i)) {
            item.price[i]='$';
            page->offers[item.slot]=item;
            return;
        }
        if (ch<'0' || ch>'9') return;
        item.price[i]=(char)ch;
    }
}

PanelRect shelf_cell(unsigned page,unsigned slot)
{
    /* Each native six-offer page is two columns by three rows. The next
     * pair of pages continues below the first pair. */
    int col=2*(page&1)+slot/3;
    int row=3*((page%SHELF_PAGES)/2)+slot%3;
    return (PanelRect){1232+col*160,222+row*110,160,100};
}

PanelRect shelf_more_button(void)
{
    return (PanelRect){1020,528,160,48};
}
