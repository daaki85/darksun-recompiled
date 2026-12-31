/* The shorter ways runtime/wide_walls.c works out what stops a light, held against looking square by square and following every ray. */
#include "../runtime/wide_walls.c"
#include <assert.h>
#include <stdio.h>

enum { WALL = 0xC0, MAPS = 40 };
static uint8_t squares[WALLS_ROWS*WALLS_COLUMNS];

int main(void)
{
    unsigned open = 0, doors = 0;
    srand(7);
    for (int map = 0; map < MAPS; map++) {
        memset(squares, 0, sizeof squares);
        for (int n = rand() % 60; n > 0; n--) {
            int c = rand() % WALLS_COLUMNS, r = rand() % WALLS_ROWS, along = rand() & 1;
            for (int i = rand() % 20; i >= 0; i--) {
                int x = c + (along ? i : 0), y = r + (along ? 0 : i);
                if (x < WALLS_COLUMNS && y < WALLS_ROWS && rand() % 9) squares[y*WALLS_COLUMNS + x] = WALL;
            }
        }
        walls_now(squares, NULL);
        for (int r = -2; r < WALLS_ROWS+2; r++) for (int c = -1; c < WALLS_COLUMNS+2; c++) {
            int left = -9, right = -9, l = -9, t = -9, is = doorway(c, r, &left, &right);
            assert(is == doorway_in(c, r, &l, &t));
            assert(!is || (left == l && right == t));
            doors += (unsigned)is;
        }
        for (int n = 0; n < 4000; n++) {
            float x0 = (float)(rand() % 2060 - 6) + .5f, y0 = (float)(rand() % 1580 - 6) + .5f;
            int px = rand() % 2048, py = rand() % 1568, c = (int)floorf(x0/WALLS_SQUARE), r = (int)floorf(y0/WALLS_SQUARE), ec = px/WALLS_SQUARE, er = py/WALLS_SQUARE;
            if (!no_wall(c < ec ? c : ec, r < er ? r : er, c > ec ? c : ec, r > er ? r : er)) continue;
            assert(clear(x0, y0, (float)px+.5f, (float)py+.5f));
            open++;
        }
    }
    assert(open > 1000 && doors > 100);
    puts("wide rays ok: the walls between a flame and every dot, found the short way");
    return 0;
}
