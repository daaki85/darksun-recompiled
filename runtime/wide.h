#ifndef DS_WIDE_H
#define DS_WIDE_H

#include "runtime.h"

enum { WIDE_W = 640, WIDE_H = 360, WIDE_OUTPUT_W = 1920, WIDE_OUTPUT_H = 1080 };
extern int wide_drawing; /* guest thread only */
void wide_interrupt(CPU *cpu, int vec);
void wide_returns_save(void);
void wide_returns_restore(void);
void wide_xms_reset(void);
void wide_dos_reset(void);
void wide_dos_read(CPU *cpu);
void wide_init(void);
void wide_flip(CPU *cpu);
void wide_frame_scope(int kind);
void wide_abort(const char *service);
int wide_enabled(void);
int wide_active(void);
int wide_present(uint32_t *rgba);
unsigned wide_presented_sequence(int wide);
int wide_benchmark_in_fight(void);
int wide_mouse(int wx, int wy, int *x, int *y);
extern int wide_world_objects, wide_world_terrain;
int ravager_tile(CPU *cpu);
extern unsigned ravager_native_draws, ravager_native_tiles;
int ravager_blit(CPU *cpu);
void ravager_clear_sprites(void);
void wide_vga_sprite(unsigned page, int x, int y, unsigned w, unsigned h, const uint8_t *pixels);
void wide_vga_begin(void);
void wide_vga_end(void);
void wide_vga_page(int seg, uint8_t *pixels);
void wide_vga_mask(int seg, uint8_t *mask);
void wide_vga_mark(int tag);
void wide_vga_palette(uint32_t *pal);
void wide_vga_live(uint8_t *pixels, uint8_t *pointer);
recomp_fn dispatch_lookup(unsigned lin);
void panel_hide_in_pass(CPU *copy);
int panel_picture(int screen_h, const uint8_t **pic, int *x, int *y, int *w, int *h);
#endif
