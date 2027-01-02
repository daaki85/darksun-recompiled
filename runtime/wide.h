#ifndef DS_WIDE_H
#define DS_WIDE_H

#include "runtime.h"
#include "wide_windows.h"
#include "wide_soft.h"
#include "panel_colors.h"

/* WIDE_W x WIDE_H holds the widest crop, 2x zoom's 960x540 (wide_zoom.h). */
enum { WIDE_W = 960, WIDE_H = 540, WIDE_OUTPUT_W = 1920, WIDE_OUTPUT_H = 1080 };
extern int wide_drawing; /* guest thread only */
int bios_game_level(void); /* the game's own code running, outside its interrupts (bios.c) */
void wide_interrupt(CPU *cpu, int vec);
void wide_returns_save(void);
void wide_returns_restore(void);
void wide_xms_reset(void);
void wide_dos_reset(void);
void wide_dos_read(CPU *cpu);
void wide_file_made(const char *name);   /* (the running game's: a save is loaded) */
void wide_init(void);
void wide_text_event(CPU *cpu, int kind);
void wide_screen_text(CPU *cpu, int kind);
void wide_sample_windows(CPU *cpu);
unsigned wide_inventory_member(CPU *cpu);
void wide_screens_read(CPU *cpu, unsigned ds, int ravager, int screen);
int wide_shop_ready(void);
int wide_shop_more(void);
int wide_shop_hover(int wx, int wy, int *x, int *y);
void wide_shop_close(void);
void wide_shop_draw(uint32_t *dst,const uint32_t *palette,const uint8_t *live);
int wide_shop_press(int x,int y,int button);
void wide_shop_mouse(int *x,int *y,int *b);
int wide_screen_word(CPU *cpu, unsigned ds, int ravager, int word);   /* the game's screen word, 2 for the main menu's inventory too */
int wide_screen_inventory(void);
int wide_screen_open(void);
int wide_screen_filling(const uint8_t *live, uint64_t now);
int wide_screen_lifting(const uint8_t *live, uint64_t now);
int wide_screen_talk(void);
int wide_screen_answering(uint64_t now);
int wide_screen_plain(void);     /* one of the games' other windows, in its stock place at 5x */
int wide_talk_press(int x, int y);       /* a left click in a talk (wide_screens.c), under the lock */
int wide_talk_key(int step);
int wide_talk_page(int step);            /* the same for the window's thread */
int wide_screen_hit(int x, int y, int *gx, int *gy);
/* How large the open screen's pixels are drawn (the pointer drawn off it, wide_pointer.h). */
int wide_screen_pointer_scale(void);
void wide_screen_draw(uint32_t *dst, const uint32_t *palette, const uint8_t *live, const uint8_t *pointer,
                      const uint16_t *before, const uint16_t *map, const WindowSteps *steps);
void wide_flip(CPU *cpu);
void wide_frame_scope(int kind);
void wide_store_scope(int on);   /* (the game is moving its pictures about in memory: no pass from a tick) */
void wide_abort(const char *service);
void wide_pass_tick(CPU *cpu);
void wide_flight_step(CPU *cpu);   /* (a missile or a spell's bolt was drawn a step on: bios.c) */
typedef struct { unsigned passes, runaways; int drawing; uint32_t pass_ms, window_waited_ms; const char *holder; } WideStatus;
void wide_status(WideStatus *out);
void bios_status(void);  /* the Loader's status record (bios.c), after each frame */  /* (the window's thread: for bios_status) */  /* (recomp_tick in a pass: the budget again, or a runaway's end) */
int wide_enabled(void);
int wide_active(void);
int wide_present(uint32_t *rgba);
int wide_window_background(uint32_t *rgba);
void wide_window_overlays(uint32_t *rgba, int inside, int x, int y);
void wide_window_restore(uint32_t *rgba);
unsigned wide_presented_sequence(int wide);
int wide_benchmark_in_fight(void);
int wide_mouse(int wx, int wy, int *x, int *y);
void wide_untilt(int *wx, int *wy);   /* (the tilted view: wide_hd2d.h) */
/* What game point (X,Y), the last one a function here gave, is (POINT_OFF_LOG, POINT_STANDS_IN: wide_view.h). */
int wide_place(int x, int y);
/* The map's zoom (wide_zoom.h quarters): set before play, stepped by the wheel. */
void wide_zoom_set(int quarters);
int wide_zoom_get(void);
int wide_zoom_wheel(int steps, int wx, int wy);
int wide_zoom_settled(void);
/* Clicks on the map around the original view walk the party there (wide.c). */
int wide_rim_click(int wx, int wy, int *x, int *y);
/* A left click on the wide picture, on the view or the map around it: 1 with the game's point in *X,*Y. A click
 * the busy map could not take is kept a second and a half and tried again by wide_rim_follow. */
int wide_left_click(int wx, int wy, int *x, int *y);
/* The mouse over the map around the game's view: the open view point on its way there (as a
 * rim click walks to), for the game's pointer and right clicks; 0 elsewhere. The game shows
 * the pointer of its chosen mode there (walk, look, talk...), and a right click there turns
 * the mode as anywhere on its own screen. */
int wide_rim_point(int wx, int wy, int *x, int *y);
/* The game's point for a hand no conversion takes (the new art beside a screen or window, the black bars):
 * a spot with nothing on it, so whatever the game lit under its last point goes out (wide.c). */
int wide_aside_point(int wx, int wy, int *x, int *y);
/* The mouse anywhere over the wide map, in map pixels from the window's corner (a drag with the
 * wheel held follows it there); 0 off the map (a window open, a full screen). */
int wide_drag_point(int wx, int wy, int *x, int *y);
void wide_drag_end(void);
/* H pressed: the wide picture, which stands still while the game moves its own view in it, goes along with that view to
 * the leader. */
void wide_centre_key(void);
/* When the game menu was last seen open (host_us; its Center does what H does). */
uint64_t wide_menu_seen(void);
/* The game's point its main loop reads to scroll the map from its screen's edge: off the edge where the wide picture
 * has no further to go. */
void wide_scroll_stop(int *x, int *y);
/* 1 when the program itself answers the game's finder, about the thing under a hand beyond the game's view (AX). */
int wide_far_thing(CPU *cpu);
/* The next click of a rim click under way, in the game's points: 1 a click, 2 the point alone (the
 * hand held there while the map scrolls to a fight's or a pointer's target), 0 nothing now. */
int wide_rim_follow(int *x, int *y);
/* A step to make with the arrow key, onto a way out in the row or column the games never show: 1 up, 2 left, 0 none. */
int wide_way_out(void);
void wide_rim_cancel(void);
extern int wide_world_objects, wide_world_terrain;
int ravager_tile(CPU *cpu);
extern unsigned ravager_native_draws, ravager_native_tiles;
int ravager_blit(CPU *cpu);
int ravager_object(CPU *cpu);
void ravager_object_done(CPU *cpu);
void ravager_camera(int x, int y);        /* (where the view of the pass drawn next stands) */
extern unsigned ravager_native_objects, ravager_video_writes;
void ravager_clear_sprites(void);
void wide_vga_sprite(unsigned page, int x, int y, unsigned w, unsigned h, const uint8_t *pixels, const uint16_t *colors, int mirrored);
extern DotMark wide_own_mark;
void wide_pointer_tag(int on);
void wide_game_cells(int *events, int *ix, int *iy, int *mode);
void wide_cine_pointer(CPU *cpu, uint16_t pos);
/* The game's pointer as ARGB dots, WIDE_POINTER_MAX each way (0: nothing there), its corner DX, DY from its tip:
 * for the Loader's pages, with the game's thread parked (calendar.c). */
void wide_page_pointer(uint32_t *dots, int *dx, int *dy);
/* 1 between a click on one of the mod's own buttons in the game menu and the Loader's seeing it. */
int wide_page_clicked(void);
/* 1 with the map the screen, as the game's own word has it. */
int wide_map_up(void);
int wide_pointer_pixel(unsigned address, unsigned plane, uint8_t colour);
void wide_pointer_painted(unsigned address, unsigned plane, uint8_t number, uint16_t ink);     /* (what is drawn there next: wide_pointer.h) */
void wide_vga_begin(void);
void wide_vga_end(void);
void wide_vga_portrait_rows(unsigned page,int y,uint8_t rows[7][48]);
void wide_vga_page(int seg, uint8_t *pixels);
void wide_vga_own(int seg, DotMark *marks);
/* The helper's shade, dust and see-through figures, told by how it draws them, get marks of their own in the passes from now on
 * (wide_soft.h). FAR_SEG: its far block, 0: none do; LIGHT: its table of lighter colors in there; GHOSTS: the see-through figures' block. */
void wide_vga_soft(unsigned far_seg, unsigned light, unsigned ghosts);
extern SoftPairs wide_soft_pairs;               /* (what shade and dust made of the numbers in the passes) */
/* A pass's floor is drawn, its walls and things not yet: SHADE, if not NULL, may change the marks first (0: it changed none), then the edges
 * of its shade and dust are made soft (soft_floor). */
void wide_vga_soften(CPU *cpu, int seg, int (*shade)(DotMark *marks, const uint8_t *numbers));
/* The helper draws a see-through figure's dot at X, Y of the view: that dot's own number in the figure's picture, from
 * OWN_FIRST on its own color; 0: not known (ravager_blit.c). AGAIN: a figure or a plane like the last call's. */
uint32_t see_through_dot(CPU *cpu, int x, int y, int again);
int wide_vga_inked(void);                      /* (own_colors.h: the windows' marks) */
void wide_vga_ink(int on);
void wide_vga_frame(void);
void wide_vga_inks(unsigned origin, int pitch, int x, int y, unsigned w, unsigned h, const uint8_t *pixels, const uint16_t *colors, int mirrored,
                   const int clip[4]);
void wide_vga_page_inks(int seg, uint16_t *inks);
void wide_vga_live_inks(uint16_t *inks);
int wide_vga_film(void);                  /* (the page is a film's, mode 13h as it is) */
/* Of each dot the game drew on the page on show with a painted color (paints.h): its number then, times 65536, and its ink; 0: another. */
void wide_vga_live_paints(uint32_t *paints);
void wide_vga_mask(int seg, uint8_t *mask);
void wide_vga_mark(int tag);
void wide_vga_palette(uint32_t *pal);
void wide_vga_pan(int on);                 /* (whether the wide_vga_live ones follow the panning by dots) */
void wide_vga_steady(int on);              /* (... and read the page as if the screen didn't shake) */
void wide_vga_shaken(int *dx, int *dy);    /* (the dots the shaking moves the picture by) */
void wide_vga_live(uint8_t *pixels, uint8_t *pointer);
void wide_vga_live_burst(uint8_t *burst);      /* (which of its dots are a blow's burst with its damage) */
recomp_fn dispatch_lookup(unsigned lin);
void panel_hide_in_pass(CPU *copy);
void panel_colors(PanelColors *colors);             /* (of the picture panel_picture gives) */
int panel_picture(int screen_h, const uint8_t **pic, int *x, int *y, int *w, int *h);
/* What NAME is set to in the environment (NULL: not set), read once and kept in a copy of its own.
 * On Windows SDL_getenv answers every name in one buffer, so a value held while another name was
 * asked for became that one's: the item file's name replaced the party's file's, which was never
 * read there (no class lines, READ or claw/bite THAC0 on Daaki's PC, 2026-12-08). */
const char *wide_env(const char *name);
#endif
