/* wide_pointer.c: the pointer drawn over the wide view's own drawings (runtime/wide_pointer.c). */
#include "../runtime/wide_pointer.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d %s\n", __FILE__, __LINE__, #c); failures++; } } while (0)

int main(void)
{
    static WidePointer p;
    static uint8_t live[64000], pointer[64000], out[64000], none[64000];
    static uint32_t pal[256], dst[100*80];
    for (int i = 0; i < 256; i++) pal[i] = 0xff000000u | i;
    /* A board of 7s; the game's pointer, a 2x3 block of 200 with its tip at (50,40) (the mouse) */
    memset(live, 7, sizeof live);
    for (int y = 40; y < 43; y++) for (int x = 50; x < 52; x++) { live[y*320+x] = 200; pointer[y*320+x] = 1; }
    wide_pointer_track(&p, live, pointer, 50, 40);
    CHECK(p.have_shape && p.seen && p.dx == 0 && p.dy == 0);
    /* What was under it the first time is the pointer's own colour; learn the board from a picture
     * with the pointer elsewhere, then hide it at its old place */
    static uint8_t live2[64000], pointer2[64000];
    memset(live2, 7, sizeof live2);
    live2[10*320+10] = 200; pointer2[10*320+10] = 1;   /* (a one-pixel pointer, the mouse at 9,9) */
    wide_pointer_track(&p, live2, pointer2, 9, 9);
    CHECK(p.dx == 1 && p.dy == 1 && p.mask[0][0] && !p.mask[0][1]);
    wide_pointer_track(&p, live, pointer, 50, 40);
    wide_pointer_hide(&p, live, pointer, out, none);
    CHECK(out[40*320+50] == 7 && out[42*320+51] == 7 && out[0] == 7);
    for (int i = 0; i < 64000; i++) if (none[i]) { CHECK(!"pointer mask left"); break; }
    /* Hiding in place (out == live) works too */
    memcpy(out, live, sizeof out);
    wide_pointer_hide(&p, out, pointer, out, none);
    CHECK(out[41*320+51] == 7);
    /* Drawn at 4x where the mouse is: its tip there, clipped at the picture's edge */
    wide_pointer_draw(&p, dst, 100, 80, pal, 20, 30, 4);
    CHECK(dst[30*100+20] == pal[200] && dst[(30+11)*100+20+7] == pal[200]);
    CHECK(dst[(30+12)*100+20] == 0 && dst[30*100+28] == 0 && dst[29*100+20] == 0);
    memset(dst, 0, sizeof dst);
    wide_pointer_draw(&p, dst, 100, 80, pal, 96, 78, 4);
    CHECK(dst[78*100+99] == pal[200] && dst[79*100+96] == pal[200]);
    /* A pointer cut by the screen's edge (a sliver at x 319) keeps the shape it had */
    static uint8_t edge[64000];
    edge[50*320+319] = 1;
    wide_pointer_track(&p, live2, edge, 318, 50);
    CHECK(p.seen && p.dx == 0 && p.dy == 0 && p.mask[2][1]);
    /* The box way: a pointer with no mark, found against what was under it before */
    static WidePointer q;
    static uint8_t board[64000], marks[64000];
    memset(board, 9, sizeof board);
    wide_pointer_track_box(&q, board, marks, 100, 100, 24, 24, 101, 101);  /* (nothing there yet) */
    CHECK(!q.seen);
    board[60*320+60] = 200; board[61*320+60] = 200;                     /* the arrow, now at 60,60 */
    wide_pointer_track_box(&q, board, marks, 59, 59, 24, 24, 60, 60);
    CHECK(q.seen && marks[60*320+60] && marks[61*320+60] && !marks[62*320+60] && q.dx == 0 && q.dy == 0);
    wide_pointer_hide(&q, board, marks, out, none);
    CHECK(out[60*320+60] == 9 && out[61*320+60] == 9);
    /* A pointer resting there (the mouse off the board) is still found long after */
    for (int n = 0; n < 500; n++) wide_pointer_track_box(&q, board, marks, 59, 59, 24, 24, 60, 60);
    CHECK(q.seen && marks[60*320+60] && marks[61*320+60]);
    /* A new picture under a resting pointer: what lies under the box is unknown, left alone,
     * but an arrow of the shape it had, where the game says it drew it, is still found */
    static uint8_t faded[64000];
    memset(faded, 4, sizeof faded);
    faded[60*320+60] = 200; faded[61*320+60] = 200;
    wide_pointer_track_box(&q, faded, marks, 59, 59, 24, 24, 60, 60);
    CHECK(q.seen && q.ox == 0 && q.oy == 0 && marks[60*320+60] && marks[61*320+60] && !marks[62*320+60]);
    CHECK(q.clean[62*320+60] == 9);   /* (the unknown not taken for clean) */
    faded[60*320+60] = 4;                         /* half of it (another pointer there): not it */
    wide_pointer_track_box(&q, faded, marks, 59, 59, 24, 24, 60, 60);
    CHECK(!q.seen && !marks[61*320+60]);
    faded[60*320+60] = 4; faded[61*320+60] = 4;                    /* the game hid it: nothing found */
    wide_pointer_track_box(&q, faded, marks, 59, 59, 24, 24, 60, 60);
    CHECK(!q.seen && !marks[60*320+60]);
    /* A marked pointer, then the mark gone (Shattered Lands puts its pointer back from a copy) */
    static WidePointer r;
    static uint8_t tagged[64000];
    memset(board, 9, sizeof board);
    wide_pointer_track(&r, board, tagged, 0, 0);
    board[30*320+30] = 200; tagged[30*320+30] = 1;
    r.at_x = r.at_y = 30;   /* (where the game says it drew it, as the caller sets it) */
    wide_pointer_track(&r, board, tagged, 30, 30);
    for (int n = 0; n < 200; n++) wide_pointer_track_box(&r, board, marks, 29, 29, 24, 24, 30, 30);
    CHECK(r.seen && marks[30*320+30]);
    /* The arrow moves onto a reply line that lights up as it comes (the line runs on past the
     * box): the lit letters are not taken into its shape */
    static WidePointer t;
    static uint8_t page[64000], seen_at[64000];
    memset(page, 9, sizeof page);
    page[50*320+50] = 200; page[51*320+50] = 200;
    wide_pointer_track_box(&t, page, seen_at, 49, 49, 24, 24, 50, 50);
    page[50*320+50] = 9; page[51*320+50] = 9;
    page[50*320+60] = 200; page[51*320+60] = 200;                   /* moved ten to the right */
    wide_pointer_track_box(&t, page, seen_at, 59, 49, 24, 24, 60, 50);
    CHECK(t.have_shape && t.mask[1][0] && !t.mask[1][4]);
    for (int x = 40; x < 120; x++) if (x != 60) page[53*320+x] = 77; /* the line under it lit */
    page[50*320+60] = 9; page[51*320+60] = 9;
    page[50*320+64] = 200; page[51*320+64] = 200;
    wide_pointer_track_box(&t, page, seen_at, 63, 49, 24, 24, 64, 50);
    CHECK(t.seen && seen_at[50*320+64] && !seen_at[53*320+70]);
    int lit = 0;
    for (int y = 0; y < WIDE_POINTER_MAX; y++) for (int x = 0; x < WIDE_POINTER_MAX; x++) lit += t.mask[y][x];
    CHECK(lit == 2);
    /* Shapes the game drew marked are the only ones the box way takes: the arrow comes onto an
     * option that lights up inside the box (Daaki's "ER" carried off with the pointer), and later
     * the game shows its other, known shape unmarked (a menu's arrow after the map's ring) */
    static WidePointer k;
    static uint8_t scr[64000], tag[64000], got[64000];
    memset(scr, 9, sizeof scr);
    wide_pointer_track(&k, scr, tag, 0, 0);
    for (int y = 0; y < 3; y++) for (int x = 0; x < 3; x++) { scr[(20+y)*320+20+x] = 200; tag[(20+y)*320+20+x] = 1; }
    k.at_x = k.at_y = 20;
    wide_pointer_track(&k, scr, tag, 20, 20);                        /* the arrow, a 3x3 block */
    memset(tag, 0, sizeof tag);
    memset(scr, 9, sizeof scr);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { scr[(40+y)*320+40+x] = 150; tag[(40+y)*320+40+x] = 1; }
    k.at_x = k.at_y = 40;
    wide_pointer_track(&k, scr, tag, 40, 40);                        /* the ring, a 4x4 block */
    CHECK(k.known_count == 2);
    memset(scr, 9, sizeof scr);
    for (int y = 0; y < 3; y++) for (int x = 0; x < 3; x++) scr[(70+y)*320+80+x] = 200;
    for (int x = 84; x < 92; x++) scr[71*320+x] = 77;                /* letters lit beside it, in the box */
    wide_pointer_track_box(&k, scr, got, 79, 69, 24, 24, 80, 70);
    int carried = 0;
    for (int y = 0; y < WIDE_POINTER_MAX; y++) for (int x = 0; x < WIDE_POINTER_MAX; x++) carried += k.mask[y][x];
    CHECK(k.seen && carried == 9 && k.shape[0][0] == 200 && k.dx == 0 && k.dy == 0);
    CHECK(got[70*320+80] && got[72*320+82] && !got[71*320+86]);
    memset(scr, 9, sizeof scr);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) scr[(30+y)*320+100+x] = 150;
    wide_pointer_track_box(&k, scr, got, 99, 29, 24, 24, 100, 30);
    CHECK(k.seen && k.shape[0][0] == 150 && k.mask[3][3]);
    /* and nothing it knows there: no shape made up from what changed */
    memset(scr, 9, sizeof scr);
    for (int x = 120; x < 130; x++) scr[50*320+x] = 77;
    wide_pointer_track_box(&k, scr, got, 119, 49, 24, 24, 120, 50);
    CHECK(k.shape[0][0] == 150 && k.mask[3][3] && !k.mask[0][9]);
    /* Other whole copies of a shape it knows (the game's arrow caught where it was a moment
     * before, Daaki's trailing double pointer on the shop board) join it, to be hidden from
     * the picture beside them; the one found and a part of one are left */
    static WidePointer w;
    static uint8_t two[64000], wtag[64000], wgot[64000], wout[64000], wnone[64000];
    memset(two, 9, sizeof two);
    wide_pointer_track(&w, two, wtag, 0, 0);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { two[(20+y)*320+20+x] = 150; wtag[(20+y)*320+20+x] = 1; }
    two[20*320+20] = 151;
    w.at_x = w.at_y = 20;
    wide_pointer_track(&w, two, wtag, 20, 20);                       /* learnt marked: 16 pixels */
    CHECK(w.known_count == 1);
    memset(two, 9, sizeof two);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
        two[(100+y)*320+200+x] = 150;                                /* where the game says */
        two[(93+y)*320+218+x] = 150;                                 /* and a copy up and right */
        two[(150+y)*320+10+x] = 150;                                 /* and half of one */
    }
    two[100*320+200] = 151; two[93*320+218] = 151; two[150*320+10] = 151;
    for (int x = 10; x < 14; x++) two[152*320+x] = two[153*320+x] = 9;
    for (int x = 216; x < 224; x++) two[95*320+x] = x < 218 || x > 221 ? 33 : two[95*320+x]; /* a line beside it */
    wide_pointer_place(&w, 218, 93);                                 /* (the game drew it there before) */
    wide_pointer_place(&w, 200, 100);
    w.at_x = 200; w.at_y = 100;
    wide_pointer_track_box(&w, two, wgot, 199, 99, 24, 24, 200, 100);
    CHECK(w.seen && wgot[100*320+200] && !wgot[93*320+218]);
    /* a whole copy away from its way (an item or spell once carried, in its square) is picture */
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) two[(60+y)*320+60+x] = 150;
    two[60*320+60] = 151;
    CHECK(wide_pointer_strays(&w, two, wgot, 200, 100) == 1);
    CHECK(!wgot[60*320+60] && !wgot[63*320+63]);
    CHECK(wgot[93*320+218] && wgot[96*320+221] && !wgot[150*320+10] && !wgot[92*320+218]);
    wide_pointer_hide(&w, two, wgot, wout, wnone);
    CHECK(wout[93*320+219] == 9 && wout[96*320+221] == 9 && wout[100*320+201] == 9);
    CHECK(wout[95*320+219] == 33 || wout[95*320+219] == 9);          /* (the row's own picture beside it) */
    CHECK(wout[150*320+10] == 151);                                  /* (the half copy is picture) */
    CHECK(wout[60*320+60] == 151 && wout[62*320+62] == 150);
    CHECK(wide_pointer_strays(&w, wout, wnone, 200, 100) == 0);
    /* nor is a copy of a shape it drew once and draws no more (Daaki's videos: the spell icon
     * the pointer carried to cast Bless gone from the effects, the armour from the backpack) */
    static WidePointer v;
    static uint8_t three[64000], vtag[64000], vgot[64000];
    memset(three, 9, sizeof three);
    wide_pointer_track(&v, three, vtag, 0, 0);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { three[(20+y)*320+20+x] = 150; vtag[(20+y)*320+20+x] = 1; }
    v.at_x = v.at_y = 20; wide_pointer_place(&v, 20, 20);
    wide_pointer_track(&v, three, vtag, 20, 20);                     /* the icon carried */
    memset(three, 9, sizeof three); memset(vtag, 0, sizeof vtag);
    for (int y = 0; y < 3; y++) for (int x = 0; x < 5; x++) { three[(40+y)*320+40+x] = 70; vtag[(40+y)*320+40+x] = 1; }
    v.at_x = v.at_y = 40; wide_pointer_place(&v, 40, 40);
    wide_pointer_track(&v, three, vtag, 40, 40);                     /* the arrow again */
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) three[(20+y)*320+20+x] = 150;   /* the icon in its square */
    memcpy(vgot, vtag, sizeof vgot);
    CHECK(v.known_count == 2 && wide_pointer_strays(&v, three, vgot, 40, 40) == 0 && !vgot[21*320+21]);
    /* The game caught with its arrow drawn twice in one picture, both marked (at its new place
     * and not yet taken from the old, 21 right and 9 up): the copy at its place is the shape,
     * not the pair (ours was drawn as two arrows a fixed distance apart, Daaki's Windows video,
     * 8 December), and the other copy is still hidden */
    static WidePointer d;
    static uint8_t dpic[64000], dtag[64000], dout[64000], dnone[64000];
    memset(dpic, 9, sizeof dpic);
    wide_pointer_track(&d, dpic, dtag, 0, 0);
    for (int y = 0; y < 6; y++) for (int x = 0; x <= y; x++) {
        dpic[(100+y)*320+100+x] = 150; dtag[(100+y)*320+100+x] = 1;   /* at its place */
        dpic[(91+y)*320+121+x] = 150;  dtag[(91+y)*320+121+x] = 1;    /* the old copy */
    }
    d.at_x = d.at_y = 100;
    wide_pointer_track(&d, dpic, dtag, 100, 100);
    CHECK(d.seen && d.split == 1 && d.ox == 0 && d.oy == 0 && d.mask[5][5] && d.mask[0][0]);
    int dpix = 0;
    for (int y = 0; y < WIDE_POINTER_MAX; y++) for (int x = 0; x < WIDE_POINTER_MAX; x++) dpix += d.mask[y][x];
    CHECK(dpix == 21);                                               /* one arrow's pixels, not two */
    CHECK(d.known_count == 1);
    for (int y = 0; y < WIDE_POINTER_MAX; y++) for (int x = 0; x < WIDE_POINTER_MAX; x++)
        CHECK(!d.known[0].mask[y][x] || (x <= 5 && y <= 5));
    wide_pointer_hide(&d, dpic, dtag, dout, dnone);
    CHECK(dout[93*320+122] == 9 && dout[103*320+101] == 9);          /* both copies out of the picture */
    /* one copy drawn whole keeps the whole of it, with a pixel's gap inside it too */
    memset(dtag, 0, sizeof dtag); memset(dpic, 9, sizeof dpic);
    for (int y = 0; y < 8; y++) { dpic[(50+y)*320+50] = 150; dtag[(50+y)*320+50] = 1; dpic[(50+y)*320+52] = 151; dtag[(50+y)*320+52] = 1; }
    d.at_x = d.at_y = 50;
    wide_pointer_track(&d, dpic, dtag, 50, 50);
    CHECK(d.split == 1 && d.mask[0][0] && d.mask[7][2] && d.shape[7][2] == 151);
    /* A pointer resting while a new picture came under it (a screen opened by a key from the
     * game's menu, the mouse still): with the page not on show holding that picture around it,
     * what lies under it comes from there, not smeared from the row (8 December, "GYT?KA") */
    {
        static WidePointer r;
        static uint8_t pic[64000], tag[64000], other[64000], otag[64000], rout[64000], rnone[64000];
        memset(pic, 3, sizeof pic);
        wide_pointer_track(&r, pic, tag, 0, 0);               /* (the old picture, no pointer) */
        for (int i = 0; i < 64000; i++) pic[i] = (uint8_t)(20 + (i % 320) % 7);   /* (letters: a new picture) */
        memcpy(other, pic, sizeof other);
        for (int y = 60; y < 66; y++) for (int x = 80; x < 84; x++) { pic[y*320+x] = 250; tag[y*320+x] = 1; }
        r.at_x = 80; r.at_y = 60;
        wide_pointer_track(&r, pic, tag, 80, 60);
        wide_pointer_hide_from(&r, pic, tag, other, otag, rout, rnone);
        int right = 1;
        for (int y = 60; y < 66; y++) for (int x = 80; x < 84; x++) right &= rout[y*320+x] == other[y*320+x];
        CHECK(right);
        /* a page not on show with another picture around it is not taken */
        static uint8_t other2[64000];
        memset(other2, 9, sizeof other2);
        wide_pointer_hide_from(&r, pic, tag, other2, otag, rout, rnone);
        CHECK(rout[62*320+81] != 9);
        /* nor one with the pointer there too */
        memcpy(other2, pic, sizeof other2);
        wide_pointer_hide_from(&r, pic, tag, other2, otag, rout, rnone);
        CHECK(rout[62*320+81] != 250);
    }
    /* A picture with no pointer keeps the shape it had */
    static uint8_t blank[64000];
    wide_pointer_track(&p, live2, blank, 0, 0);
    CHECK(p.have_shape && !p.seen && p.dx == 0 && p.dy == 0 && p.mask[2][1]);
    /* The game's pointer left unmarked at a place it had lately, in a shape it drew marked before
     * (the no-walk sign after a right click, the mouse gone off the game's screen: Ravager, 8
     * December), joins the pointer; the same shape at no such place, and half of one, are picture */
    static WidePointer lq;
    static uint8_t qpic[64000], qtag[64000], qgot[64000];
    memset(qpic, 9, sizeof qpic);
    wide_pointer_track(&lq, qpic, qtag, 0, 0);
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { qpic[(20+y)*320+20+x] = 160 + x; qtag[(20+y)*320+20+x] = 1; }
    lq.at_x = lq.at_y = 20; wide_pointer_place(&lq, 20, 20);
    wide_pointer_track(&lq, qpic, qtag, 20, 20);                      /* the sign, marked */
    memset(qpic, 9, sizeof qpic); memset(qtag, 0, sizeof qtag);
    for (int y = 0; y < 3; y++) for (int x = 0; x < 5; x++) { qpic[(80+y)*320+80+x] = 70; qtag[(80+y)*320+80+x] = 1; }
    lq.at_x = lq.at_y = 80; wide_pointer_place(&lq, 80, 80);
    wide_pointer_track(&lq, qpic, qtag, 80, 80);                      /* the arrow now, elsewhere */
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) {
        qpic[(20+y)*320+20+x] = 160 + x;                             /* the sign left where it was */
        qpic[(150+y)*320+150+x] = 160 + x;                           /* the same picture away from its way */
    }
    qpic[(10)*320+10] = 160; qpic[(10)*320+11] = 161;                /* (half a sign at a place it never had) */
    memcpy(qgot, qtag, sizeof qgot);
    CHECK(wide_pointer_left_copies(&lq, qpic, qgot) == 1);
    CHECK(qgot[20*320+20] && qgot[23*320+23] && !qgot[150*320+150] && !qgot[10*320+10] && qgot[80*320+80]);
    /* and one left with a few pixels of another shape in it (the sign with an arrow's tip), tip and all;
     * the game's own pointer at its place, marked, stays as it is */
    memcpy(qgot, qtag, sizeof qgot);
    qpic[20*320+20] = 70; qpic[21*320+20] = 70; qpic[20*320+21] = 70;
    CHECK(wide_pointer_left_copies(&lq, qpic, qgot) == 1 && qgot[23*320+23] && qgot[20*320+20]);   /* (the tip too) */
    CHECK(qgot[80*320+80] == 1);
    if (failures) return 1;
    printf("wide pointer: ok\n");
    return 0;
}
