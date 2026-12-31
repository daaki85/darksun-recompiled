/* The window layer's mask: the map shows through a window's cut corners,
 * its drop shadow stays, the game's HUD is kept, and where the pointer was
 * the map's pixel from under it decides only inside a box. cc -I runtime tests/wide_windows.c runtime/wide_windows.c */
#include "../runtime/wide_windows.h"
#include <assert.h>
#include <string.h>

static uint8_t live[64000], mask[64000];
static uint16_t before[64000];
static uint32_t canvas[1920*1080];

int main(void)
{
    /* A map of stripes, and a 100x60 window at (100,70) whose top-left
     * 6x6 corner is cut (still map), with a 4-pixel shadow right and below. */
    for (int i = 0; i < 64000; i++) live[i] = (uint8_t)(i % 320 / 4 % 7 + 1), before[i] = live[i];
    for (int y = 70; y < 130; y++) for (int x = 100; x < 200; x++)
        if (x >= 106 || y >= 76) live[y*320+x] = 200;
    for (int y = 74; y < 134; y++) for (int x = 200; x < 204; x++) live[y*320+x] = 0;
    for (int y = 130; y < 134; y++) for (int x = 104; x < 204; x++) live[y*320+x] = 0;
    /* A stripe inside the window that happens to match the map, enclosed. */
    for (int y = 90; y < 100; y++) live[y*320+150] = before[y*320+150];
    WindowStack stack = {.boxes = {{100,70,100,60}}, .count = 1};

    window_mask(&stack, live, before, NULL, mask);
    assert(mask[80*320+150] && mask[95*320+150]);          /* inside, even the matching stripe */
    assert(!mask[71*320+101] && !mask[75*320+105]);       /* the cut corner shows the map */
    assert(mask[132*320+150] && mask[100*320+202]);       /* the shadow */
    assert(!mask[66*320+150] && !mask[100*320+96]);       /* outside the window */
    for (int y = 0; y < 200; y++) for (int x = 0; x < 320; x++)
        if (x < 92 || x >= 208 || y < 62 || y >= 138) assert(!mask[y*320+x]);

    /* The HUD inside the box stays; the pointer (0xFFFF) clears with the map. */
    before[71*320+101] = WINDOW_HUD | live[71*320+101];
    before[72*320+102] = 0xFFFF;
    window_mask(&stack, live, before, NULL, mask);
    assert(mask[71*320+101] && !mask[72*320+102]);
    stack.over_hud[0] = 1;                                  /* (a menu drawn over the HUD: only its own pixels stay) */
    before[80*320+100] = WINDOW_HUD | 99;
    window_mask(&stack, live, before, NULL, mask);
    assert(!mask[71*320+101] && mask[80*320+100]);
    stack.over_hud[0] = 0;
    before[80*320+100] = live[80*320+99];
    /* In the margin it goes with the map where nothing covers it (a strip of the fight's status
     * box stayed above a menu over the rest of it), and stays under the window's shadow. */
    before[66*320+150] = WINDOW_HUD | live[66*320+150];
    before[132*320+150] = WINDOW_HUD | 99;
    window_mask(&stack, live, before, NULL, mask);
    assert(!mask[66*320+150] && mask[132*320+150]);

    /* Where the pointer was with the map's pixel under it known: in the box, the window's own
     * pixel stays (the eye's square left of the Look box once cut a bite out of its edge, the
     * map showing through) and the map's own clears; in the shadow it always clears. */
    before[72*320+102] = WINDOW_UNDER_POINTER | 99;         /* (the cut corner: live is still map) */
    before[100*320+100] = WINDOW_UNDER_POINTER | live[100*320+99];
    before[100*320+101] = WINDOW_UNDER_POINTER | live[100*320+99];
    uint8_t was = live[100*320+96];
    live[100*320+96] = 0;                                   /* (changed under the pointer: the looked-at's outline) */
    before[100*320+96] = WINDOW_UNDER_POINTER | was;
    window_mask(&stack, live, before, NULL, mask);
    assert(mask[72*320+102] && mask[100*320+100] && mask[100*320+101] && !mask[100*320+96]);
    before[72*320+102] = WINDOW_UNDER_POINTER | live[72*320+102];
    window_mask(&stack, live, before, NULL, mask);
    assert(!mask[72*320+102] && mask[100*320+100]);
    live[100*320+96] = was;
    before[72*320+102] = 0xFFFF;
    for (int x = 96; x < 102; x++) before[100*320+x] = live[100*320+x];

    /* A box with no drop shadow (the Look box) has no margin: what changed beside it (the
     * creature looked at, drawn dark) is not taken for the window. */
    live[100*320+96] = 0;
    window_mask(&stack, live, before, NULL, mask);
    assert(mask[100*320+96]);
    stack.bare[0] = 1;
    window_mask(&stack, live, before, NULL, mask);
    assert(!mask[100*320+96] && !mask[132*320+150] && mask[80*320+150] && mask[71*320+101]);   /* (the HUD still kept) */
    stack.bare[0] = 0;
    live[100*320+96] = before[100*320+96];

    /* Without a map picture every box is drawn whole, its shadow margin with it. */
    window_mask(&stack, live, NULL, NULL, mask);
    assert(mask[71*320+101] && mask[62*320+92] && !mask[61*320+92]);

    /* 5x in place: guest (100,80) lands at (160+500, 40+400). */
    memset(canvas, 0, sizeof canvas);
    uint32_t palette[256];
    for (int i = 0; i < 256; i++) palette[i] = 0xff000000u | (uint32_t)i;
    window_mask(&stack, live, before, NULL, mask);
    window_paint(canvas, palette, live, mask);
    assert(canvas[(40+400)*1920+160+500] == (0xff000000u | 200));
    assert(canvas[(40+404)*1920+160+504] == (0xff000000u | 200));
    assert(canvas[(40+5*66)*1920+160+5*150] == 0);

    /* Outside the box only the games' black drop shadow is the window's: a body that changed there since
     * the last picture without a window is the map's. */
    palette[7] = 0xff000000u;
    live[133*320+150] = 7;
    live[133*320+151] = 201;
    window_mask(&stack, live, before, NULL, mask);
    assert(mask[133*320+150] && mask[133*320+151]);
    window_margin(&stack, palette, live, mask);
    assert(mask[133*320+150] && !mask[133*320+151] && mask[80*320+150]);
    live[133*320+150] = live[133*320+151] = (uint8_t)before[133*320+150];

    /* The black shadow is a shade: round the box, and in a box that holds its own and leaves the map in the two
     * corners it is moved from. The window's own black away from those sides stays. */
    static uint8_t menu[64000], shown[64000];
    static uint16_t map_before[64000];
    for (int i = 0; i < 64000; i++) menu[i] = 3, map_before[i] = 3;
    for (int y = 60; y < 100; y++) for (int x = 60; x < 140; x++) {
        if (x < 130 && y < 90) menu[y*320+x] = x == 80 && y > 80 ? 0 : 200;
        else if (x >= 70 && y >= 70) menu[y*320+x] = 0;
    }
    palette[0] = 0xff000000u;
    WindowStack one = {.boxes = {{60,60,80,40}}, .count = 1};
    window_mask(&one, menu, map_before, NULL, shown);
    window_margin(&one, palette, menu, shown);
    window_shade(&one, palette, menu, shown);
    assert(shown[80*320+135] == 2 && shown[95*320+100] == 2 && shown[99*320+139] == 2);
    assert(!shown[60*320+139] && !shown[99*320+60] && shown[70*320+100] == 1 && shown[82*320+80] == 1);
    /* (a scrap of the map that has changed there, alone in the shadow and in the free corner: a fighter's hair) */
    menu[68*320+134] = menu[69*320+134] = menu[70*320+134] = menu[71*320+134] = 201;
    window_mask(&one, menu, map_before, NULL, shown);
    window_shade(&one, palette, menu, shown);
    assert(!shown[68*320+134] && !shown[69*320+134] && shown[70*320+134] == 2 && shown[71*320+134] == 2);
    assert(shown[70*320+100] == 1 && shown[80*320+129] == 1 && shown[89*320+100] == 1);
    for (int i = 0; i < 1920*1080; i++) canvas[i] = 0xff808080u;
    window_paint(canvas, palette, menu, shown);
    assert(canvas[(40+5*80)*1920+160+5*135] == 0xff404040u && canvas[(40+5*70)*1920+160+5*100] == (0xff000000u|200));
    for (int y = 60; y < 100; y++) for (int x = 60; x < 140; x++) menu[y*320+x] = 0;    /* (a window black to its sides) */
    window_mask(&one, menu, map_before, NULL, shown);
    window_shade(&one, palette, menu, shown);
    assert(shown[80*320+139] == 1 && shown[99*320+100] == 1);

    /* The outline: a window drawn long after it opened is shown, its corners' later redraws are not. */
    static uint8_t shape[64000], still[64000];
    uint64_t at = 1000;
    PanelRect box = {100, 80, 40, 30};
    memset(mask, 0, sizeof mask);
    window_outline(shape, mask, &box, &at, 1000, 400);
    window_outline(shape, mask, &box, &at, 5000, 400);              /* (nothing drawn for four seconds) */
    for (int y = 80; y < 110; y++) memset(mask + y*320 + 101, 1, 39);   /* (a cut corner: column 100) */
    memcpy(still, mask, sizeof mask);
    window_outline(shape, mask, &box, &at, 9000, 400);
    assert(!memcmp(mask, still, sizeof mask) && !memcmp(shape, still, sizeof shape));
    window_outline(shape, mask, &box, &at, 9500, 400);
    assert(!memcmp(mask, still, sizeof mask));
    mask[80*320+100] = 1;                                           /* (the corner, redrawn after a pick) */
    window_outline(shape, mask, &box, &at, 9600, 400);
    assert(!memcmp(mask, still, sizeof mask));

    /* A tree in the cut corner takes the step it had two pictures ago as the window opens: the map's, once its steps
     * are known, and forgotten with the view. The oldest of too many steps goes. */
    static WindowSteps steps;
    static uint8_t map[64000];
    WindowStack tree = {.boxes = {{100,70,100,60}}, .count = 1};
    for (int step = 40; step < 43; step++) {
        memset(map, 5, sizeof map);
        for (int y = 65; y < 78; y++) memset(map + y*320 + 95, step, 12);
        window_steps(&steps, map);
        window_steps(&steps, map);
    }
    for (int i = 0; i < 64000; i++) before[i] = map[i], live[i] = map[i] == 42 ? 40 : map[i];
    for (int y = 70; y < 130; y++) for (int x = 100; x < 200; x++) if (x >= 106 || y >= 76) live[y*320+x] = 200;
    window_mask(&tree, live, before, NULL, mask);
    assert(mask[72*320+102]);
    window_mask(&tree, live, before, &steps, mask);
    assert(!mask[72*320+102] && mask[80*320+150] && mask[72*320+106]);
    window_steps(&steps, NULL);
    window_steps(&steps, map);
    window_mask(&tree, live, before, &steps, mask);
    assert(mask[72*320+102]);
    for (int step = 50; step < 50+WINDOW_STEPS; step++) { memset(map, step, sizeof map); window_steps(&steps, map); }
    assert(steps.count[0] == WINDOW_STEPS && steps.colour[0][0] == 49+WINDOW_STEPS && steps.colour[WINDOW_STEPS-1][0] == 50);

    /* The inventory in the list before it is drawn: the last picture stays until it is, whole or in pieces, but not
     * for ever, and only as it opens. */
    static WindowFill fill;
    static uint8_t whole[64000];
    const PanelRect all = {0,0,320,200}, talk[2] = {{4,130,312,60}, {4,4,312,50}};
    for (int i = 0; i < 64000; i++) map[i] = i%7, whole[i] = 100 + i%5;
    assert(!window_filling(&fill, map, NULL, 0, 1));
    assert(window_filling(&fill, map, &all, 1, 1000) && window_filling(&fill, map, &all, 1, 700000));
    memcpy(live, map, sizeof live);
    memcpy(live, whole, 30000);
    assert(window_filling(&fill, live, &all, 1, 800000));
    assert(!window_filling(&fill, whole, &all, 1, 810000));
    assert(!window_filling(&fill, map, &all, 1, 820000));                         /* (open, whatever it shows) */
    window_filling(&fill, map, NULL, 0, 900000);
    assert(window_filling(&fill, live, &all, 1, 910000) && window_filling(&fill, live, &all, 1, 1000000));
    assert(!window_filling(&fill, live, &all, 1, 910000+WINDOW_FILL_STILL_US));   /* (drawn, much of it in the map's colours) */
    window_filling(&fill, map, NULL, 0, 2000000);
    assert(window_filling(&fill, map, &all, 1, 2100000) && !window_filling(&fill, map, &all, 1, 2100000+WINDOW_FILL_US));
    /* A talk: the words' box, then the replies' below it; the map between them doesn't count, nor do other words in
     * the same box. The inventory over them, a trade, is waited for again. */
    window_filling(&fill, map, NULL, 0, 4000000);
    assert(window_filling(&fill, map, talk+1, 1, 4100000));
    memcpy(live, map, sizeof live);
    memcpy(live, whole, 60*320);
    assert(!window_filling(&fill, live, talk+1, 1, 4110000));
    assert(window_filling(&fill, live, talk, 2, 4200000));
    memcpy(live + 125*320, whole + 125*320, 75*320);
    assert(!window_filling(&fill, live, talk, 2, 4210000) && !window_filling(&fill, live, talk, 2, 4220000));
    assert(!window_filling(&fill, live, talk+1, 1, 4230000));
    assert(window_filling(&fill, live, &all, 1, 4300000));
    memset(live, 200, sizeof live);
    assert(!window_filling(&fill, live, &all, 1, 4310000));
    /* The replies listed while the words' box is half drawn, and drawn first: the words are still waited for. */
    window_filling(&fill, map, NULL, 0, 5000000);
    assert(window_filling(&fill, map, talk+1, 1, 5001000));
    memcpy(live, map, sizeof live);
    memcpy(live, whole, 29*320);
    assert(window_filling(&fill, live, talk+1, 1, 5002000) && window_filling(&fill, live, talk, 2, 5003000));
    memcpy(live + 130*320, whole + 130*320, 60*320);
    assert(window_filling(&fill, live, talk, 2, 5004000));
    memcpy(live, whole, 54*320);
    assert(!window_filling(&fill, live, talk, 2, 5005000));
    /* The replies gone again before they are drawn: nothing left to wait for. */
    window_filling(&fill, map, NULL, 0, 6000000);
    memcpy(live, map, sizeof live);
    assert(window_filling(&fill, live, talk, 2, 6001000));
    memcpy(live, whole, 54*320);
    assert(window_filling(&fill, live, talk, 2, 6002000) && !window_filling(&fill, live, talk+1, 1, 6003000));
    /* An item's parchment over a chest, closed: the game takes it off its list first, then draws the chest again, then the map
     * beside it. Waited for till all of it is gone from the chest's box, a second at most. */
    static WindowLift lift;
    static uint8_t chest[64000], card[64000];
    WindowStack open = {.boxes = {{40,20,100,60}, {90,50,120,70}}, .count = 2}, alone = {.boxes = {{90,50,120,70}}, .count = 1}, none = {0};
    memcpy(chest, map, sizeof chest);
    for (int y = 55; y < 120; y++) memset(chest + y*320+100, 210, 110);
    memcpy(card, chest, sizeof card);
    for (int y = 20; y < 80; y++) memset(card + y*320+40, 220, 100);
    assert(!window_lifting(&lift, map, &none, 1000) && !window_lifting(&lift, chest, &alone, 2000));
    assert(!window_lifting(&lift, chest, &open, 3000) && !window_lifting(&lift, card, &open, 4000));   /* (opening: not this one's) */
    assert(window_lifting(&lift, card, &alone, 5000));
    memcpy(live, card, sizeof live);
    for (int y = 55; y < 120; y++) memset(live + y*320+100, 210, 110);
    assert(window_lifting(&lift, live, &alone, 6000));                /* (the chest whole again, a strip beside it left) */
    assert(!window_lifting(&lift, chest, &alone, 7000) && !window_lifting(&lift, card, &alone, 8000));
    window_lifting(&lift, chest, &alone, 9000);
    window_lifting(&lift, card, &open, 10000);
    assert(window_lifting(&lift, card, &alone, 11000) && !window_lifting(&lift, card, &alone, 11000+WINDOW_FILL_US));
    window_lifting(&lift, chest, &alone, 3000000);
    window_lifting(&lift, card, &open, 3001000);
    assert(window_lifting(&lift, card, &alone, 3002000));
    WindowStack other = {.boxes = {{0,150,50,20}, {90,50,120,70}}, .count = 2};
    assert(!window_lifting(&lift, card, &other, 3003000));          /* (another one opened: at once) */
    window_lifting(&lift, card, &none, 3004000);
    assert(!window_lifting(&lift, card, &alone, 3005000));
    /* A third over the two, and two closed one after the other: what is left of either is waited for. */
    WindowStack three = {.boxes = {{100,60,60,40}, {40,20,100,60}, {90,50,120,70}}, .count = 3};
    static uint8_t third[64000];
    window_lifting(&lift, chest, &alone, 4000000);
    window_lifting(&lift, card, &open, 4001000);
    memcpy(third, card, sizeof third);
    for (int y = 60; y < 100; y++) memset(third + y*320+100, 230, 60);
    window_lifting(&lift, third, &three, 4002000);
    assert(window_lifting(&lift, third, &open, 4003000) && window_lifting(&lift, third, &alone, 4004000));
    memcpy(live, chest, sizeof live);
    for (int y = 80; y < 100; y++) memset(live + y*320+100, 230, 60);
    assert(window_lifting(&lift, live, &alone, 4005000) && !window_lifting(&lift, chest, &alone, 4006000));
    /* The chest drawn again over the parchment, with the parchment still listed (the mod's T), then closed: waited for all the
     * while, a second at most for each. A new line of the parchment's own is not that. */
    window_lifting(&lift, chest, &open, 5000000);
    window_lifting(&lift, card, &open, 5001000);
    memcpy(live, card, sizeof live);
    for (int y = 30; y < 40; y++) memset(live + y*320+45, 5, 80);
    assert(!window_lifting(&lift, live, &open, 5002000) && !window_lifting(&lift, card, &open, 5003000));
    memcpy(live, card, sizeof live);
    for (int y = 55; y < 120; y++) memset(live + y*320+100, 210, 110);
    assert(window_lifting(&lift, live, &open, 5004000) && window_lifting(&lift, live, &alone, 5005000));
    assert(!window_lifting(&lift, chest, &alone, 5006000));
    window_lifting(&lift, chest, &open, 6000000);
    window_lifting(&lift, card, &open, 6001000);
    assert(window_lifting(&lift, live, &open, 6002000) && !window_lifting(&lift, live, &open, 6002000+WINDOW_FILL_US));
    assert(!window_lifting(&lift, live, &open, 7100000));
    /* The parchment already drawn as it is listed: its lit row moves at once, and its closing is waited for all the same, by
     * the chest from before it. Where that chest was not seen, the row still moves. */
    static uint8_t lit[64000];
    memcpy(lit, card, sizeof lit);
    for (int y = 60; y < 70; y++) memset(lit + y*320+45, 5, 80);
    for (int seen = 1; seen >= 0; seen--) {
        uint64_t t = seen ? 8000000 : 9000000;
        window_lifting(&lift, map, &none, t);
        if (seen) for (int i = 1; i < 4; i++) window_lifting(&lift, chest, &alone, t+i*WINDOW_LEAD_US);
        window_lifting(&lift, card, &alone, t+310000);
        assert(!window_lifting(&lift, card, &open, t+320000) && !window_lifting(&lift, lit, &open, t+330000));
        assert(!window_lifting(&lift, card, &open, t+340000) && !window_lifting(&lift, lit, &open, t+345000));
        assert(!window_lifting(&lift, card, &open, t+350000));
        assert(window_lifting(&lift, card, &alone, t+360000) == seen && !window_lifting(&lift, chest, &alone, t+370000));
    }
    return 0;
}
