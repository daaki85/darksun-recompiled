#ifndef DS_WIDE_CREATION_H
#define DS_WIDE_CREATION_H
/* The wide character creation: the stock board at 4x on the left and, from
 * the Obsidian Loader's index (DS_WIDE_CREATION, its creationinfo.py), the
 * manual's words for the class or kit being made on a stone panel at the
 * right. A stock game has no index: creation stays square 5x. */
#include <stddef.h>
#include <stdint.h>

enum { CREATION_SCALE = 4, CREATION_LEFT = 24, CREATION_TOP = 140,
       CREATION_PANEL_X = 1336, CREATION_PANEL_W = 560, CREATION_ENTRIES = 96 };

typedef struct { const char *key, *title, *text, *need, *gives, *costs; } CreationEntry;

/* Parse an index ("DSC1" then key / field lines / "end" records). DATA is
 * kept and changed in place. Returns the number of records, 0 if not one. */
int creation_index_parse(char *data, size_t length);
const CreationEntry *creation_find(const char *key);
/* The subjects of the character being made, as its sheet has them: its kit
 * when one is chosen, else its classes (one record each). Returns how many. */
int creation_subjects(int race, const uint8_t classes[3], int kit_byte, const CreationEntry *out[3]);

#ifndef CREATION_PURE
#include "runtime.h"
void wide_creation_read(CPU *cpu, unsigned ds, int ravager, int screen);
int wide_creation_draw(uint32_t *dst, const uint32_t *palette, const uint8_t *live);
/* 1 when the creation layout is up: *HIT says whether (WX,WY) is on the board. */
int wide_creation_mouse(int wx, int wy, int *x, int *y, int *hit);
#endif
#endif
