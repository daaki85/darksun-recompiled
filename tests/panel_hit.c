#include "../runtime/wide_layout.h"
#include <assert.h>

int main(void)
{
    PanelLayout layout = {.count=2, .regions={
        {{180,60,110,67}, {1000,70,550,335}},
        {{0,0,232,200}, {70,40,1160,1000}}
    }};
    /* The formerly visible line ran through the full equipment divider.
     * At either fold every row shares its adjoining native texel. */
    for (int y=0;y<226;y++) {
        assert(inventory_stone_offset(231,y)==inventory_stone_offset(232,y));
        assert(inventory_stone_offset(305,y)==inventory_stone_offset(306,y));
    }
    for (int x=0;x<468;x++) {
        assert(inventory_stone_offset(x,178)==inventory_stone_offset(x,179));
        assert(inventory_stone_offset(x,191)==inventory_stone_offset(x,192));
    }
    assert(inventory_stone_offset(0,0)==0);
    assert(inventory_stone_offset(467,225)==320*200-1);
    int x, y;
    for (unsigned i = 0; i < layout.count; i++) {
        PanelRect g = layout.regions[i].guest, d = layout.regions[i].display;
        for (int row=0; row<g.h; row++) for (int col=0; col<g.w; col++) {
            int px=d.x+col*5+4, py=d.y+row*5+4;
            if (i && panel_contains(layout.regions[0].display,px,py)) continue;
            assert(panel_hit(&layout,px,py,&x,&y));
            assert(x==g.x+col && y==g.y+row);
        }
    }
    assert(!panel_hit(&layout, 1550,70,&x,&y));
    assert(!panel_hit(&layout, 70,1040,&x,&y));
}
