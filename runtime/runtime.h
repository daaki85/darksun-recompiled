/*
 * runtime.h - what the recompiled game calls into, and what the runtime's
 * parts share.
 *
 * The lifted code (build/<game>/gen) runs against pcrecomp's CPU model
 * (cpu.h: registers, flat 1 MB + HMA memory, flags). It leaves the machine
 * through four doors: software interrupts, port I/O, calls and jumps through
 * addresses known only at run time, and the interrupt poll on loop back-edges.
 * The runtime is a small PC behind those doors: DOS, the BIOS, a VGA, the PIT
 * and PIC, a mouse driver and an XMS driver.
 */
#ifndef DS_RUNTIME_H
#define DS_RUNTIME_H

#define RECOMP_MEM_HOOK 1      /* the VGA's planes sit behind A000 */
#define RECOMP_IRQ 1           /* timer and keyboard interrupts */
#define RECOMP_TRACE 1         /* remember the last functions entered */

#include <stdint.h>
#ifdef DS_MODULE
/* Compiled into a module (dsmodule.h): the runtime's variables the translated code reads are the
 * program's, reached through the pointers its table hands the module. */
extern int *ds_tick_budget;
extern uint16_t *ds_drv_seg, *ds_enter_ip;
#define g_recomp_tick_budget (*ds_tick_budget)
#define recomp_enter_ip (*ds_enter_ip)
#define g_drv_seg ds_drv_seg
#endif
#include "code_names.h"    /* SEG_OFF: the overlays' code by its own names (before cpu.h) */
#include "cpu.h"
#ifdef DS_MODULE
#include "module_fast.h"      /* cpu.h's hottest helpers inline: TinyCC inlines nothing */
#endif
#include <stdio.h>

/* ---- calls the generated code makes -------------------------------------- */
void int_handler(CPU *cpu, int vec);
void dos_int21(CPU *cpu);
void bios_int10(CPU *cpu);
void bios_int16(CPU *cpu);
void mouse_int33(CPU *cpu);
uint8_t  port_in8(CPU *cpu, uint16_t port);
void     port_out8(CPU *cpu, uint16_t port, uint8_t val);
uint16_t port_in16(CPU *cpu, uint16_t port);
void     port_out16(CPU *cpu, uint16_t port, uint16_t val);
int  recomp_dispatch(CPU *cpu, unsigned seg, unsigned off);
void dispatch_near(CPU *cpu, unsigned seg, unsigned off);
void dispatch_far(CPU *cpu, unsigned seg, unsigned off);
void recomp_div0(const char *kind);
void recomp_missing(CPU *cpu, const char *name);
void recomp_unlifted(CPU *cpu, unsigned lin);

typedef void (*recomp_fn)(CPU *);
typedef struct { unsigned addr; recomp_fn fn; } DispEntry;

/* A translated Miles driver: recognised in memory by the CRC of its first
 * SIG_LEN bytes, its functions by offset (tools/lift_drivers.py). */
typedef struct { unsigned off; recomp_fn fn; } DrvEntry;
typedef struct { int id; uint32_t crc; unsigned size; const DrvEntry *fns; } DrvImage;
#define SIG_LEN 256
#ifndef DS_MODULE
extern uint16_t g_drv_seg[64];
#endif

/* One translated game (tools/lift.py writes one of these per game). */
typedef struct {
    const char *tag, *title, *exe;
    unsigned exe_size;
    uint16_t psp, entry_cs, entry_ip, ss, sp;
    const DispEntry *dispatch; int ndispatch;
    const DrvImage *drivers; const int *ndrivers;
    const char *cd_sub;          /* folder under the game's with the CD's files, if it has a CD */
    const char *build;           /* name of the build folder (build/<build>) */
    const char *variant;         /* "" or "obsidian": the mod's patched game with its helper */
    uint16_t tsr_psp, tsr_cs, tsr_ip, tsr_ss, tsr_sp;   /* the resident helper to run first, if any (its install's start) */
    uint16_t tsr_code;           /* the segment the helper's resident code runs in (DSCLOG's is its start's; DSCLOG2 installs from a later segment) */
    const char *tsr_exe;         /* the helper's file in the mod's dos folder (DSCLOG.EXE, DSCLOG2.EXE) */
    unsigned tsr_end;            /* the linear end of the helper's code that stays (its segment and its tail's code and buffers) */
    const unsigned (*ranges)[2]; int nranges;           /* [start, end) of every lifted function, by start */
    const uint16_t (*umb)[2]; int numb;                 /* upper memory blocks (segment, paragraphs) for the helper */
    const unsigned *host_panel;  /* the helper's combat log panel, drawn by the program (HP_*, panel.c); NULL: by the helper */
    /* The overlay modules' code under names of its own (code_names.h): for each, its name, the
     * segment the image (and the lift, and the dispatch table) gave it, and its size in bytes; and
     * the image's words that hold a module's segment (its stubs' far jumps, its descriptor), which
     * the runtime rewrites to the name. */
    const uint32_t (*code_names)[3]; int ncode_names;
    const unsigned *code_refs; int ncode_refs;
} GameDesc;
/* GameDesc.host_panel: what tools/build_image.py found in the helper's source (tsr.host_panel), in
 * this order. Linear addresses of the helper's routine and variables, then the numbers its `equ`
 * lines give (the game's offsets in its DS and its page routines' segment), then the linear
 * address of the game's routine that puts its pointer on. */
enum { HP_BLIT, HP_SHOWN, HP_PSEG, HP_PAGE, HP_POINTER_DS, HP_OFF, HP_SEG, HP_TOP, HP_ROWS,
       HP_X0, HP_W, HP_H_MOST, HP_SHOWN_PAGE, HP_SCREEN_IS, HP_POINTER_HIDE, HP_POINTER_WAS,
       HP_POINTER_KIND, HP_POINTER, HP_COUNT };
/* The ports the translated code uses to ask the program (tools/lift.py's guards; panel.c) */
#define PORT_HOST_PANEL 0x0D5A       /* in: 1 if the program draws the panel (the helper's copy skips) */
#define PORT_HOST_LABELS 0x0D56      /* in: 1 if the program draws the names over figures (fight_text.c; the helper's label_put skips) */
#define PORT_WIDE_TEXT 0x0D5F       /* observe screen text on the guest thread */
#define PORT_RAVAGER_FRAME 0x0D5E    /* benchmark scope around a native update or draw */
#define PORT_RAVAGER_TILE 0x0D5D
#define PORT_RAVAGER_PLNR 0x0D5C     /* in: private wide pass handled this sprite */
#define PORT_RAVAGER_OBJECT 0x0D59   /* in: private wide pass drew this object; out: the game drew it */
#define PORT_PICTURE_STORE 0x0D57    /* out 1: the game is putting a picture in its memory, 0: done */
#define PORT_FLIGHT_STEP 0x0D58      /* out: a missile or a spell's bolt was drawn a step on */
#define PORT_DAMAGE_BURST 0x0D55     /* out 1: a blow's burst with its damage is being drawn, 0: done */
#define PORT_SOUND_FROM 0x0D54       /* out: who asks for the sound that comes next (sound_place.h's numbers) */
#define PORT_POINTER_TAG 0x0D5B      /* out 1: the game's pointer routine entered, 0: left */
extern const GameDesc *g_game;                /* the one running */
/* A button of the start-up picker. MOD: the Obsidian Edition's. STATE: PICK_BUILD or PICK_LAUNCH, the
 * word before the label (the game is built yet, or not), with a Rebuild button beside a built one. */
enum { PICK_PLAIN, PICK_BUILD, PICK_LAUNCH, PICK_TRANSFER };
typedef struct { const char *label, *note; int mod, state; } PickEntry;
/* The picker's line that a newer version of this program is out (main.c gives it, new_release.c has the answer; NULL: no line).
 * NEWER: its number once known, never waiting; OPEN: its page in the browser, 0 when none opened; STOP: no such line from now on. */
typedef struct { const char *(*newer)(void); int (*open)(void); void (*stop)(void); int shown; } PickNews;
extern PickNews *g_pick_news;                 /* picker.c */
extern const char *g_release_version;         /* picker.c: this program's number, for the picker's foot; NULL: none is shown */
typedef struct BuildMeter BuildMeter;
BuildMeter *meter_open(const char *game, int mod);
BuildMeter *meter_open_unpacking(const char *game);     /* the same window while GAME's files come out of an installer */
void hd2d_areas(const GameDesc *g, const char *game_dir, const char *mod_dos, int headless);   /* the HD-2D view's areas, made or brought up to date if the player turned it on */
BuildMeter *meter_open_areas(const char *game, int mod);        /* the same while the HD-2D view's areas are made */
void meter_update(BuildMeter *m, const char *line);
void meter_close(BuildMeter *m);
int picker_choose(const PickEntry *e, int n, int first, int *rebuild);   /* picker.c: the one chosen, -1 none; *REBUILD 1 for its Rebuild, -1 with no window to be had */
int picker_ask(const char *game, int mod, const char *title, const char *body, const char *yes, const char *no, const char *both);   /* picker.c: 1 yes, 0 no, 2 both (BOTH not NULL), -1 no window */
int picker_keep(const char *game, int mod, const char *title, const char *body, const char *keep, const char *anyway);   /* 1 ANYWAY; 0, or Return or Escape; -1 no window */
int picker_ask_of(const char *game, int mod, const char *title, const char *body, const char *const *labels, int k);   /* picker.c: which of K buttons, LABELS from the right (the last is Escape's), -1 no window */
int picker_list(const char *game, int mod, const char *title, const char *body, const PickEntry *e, int n, const char *extra);   /* picker.c: which of E (LABEL, and NOTE under it), N for the button EXTRA, -1 Back, -2 no window */
int picker_tell(const char *game, int mod, const char *title, const char *body, const char *extra);   /* picker.c: a message; 1 EXTRA, 0 OK, -1 no window */
extern const GameDesc *g_games[];             /* the ones this program can start: built in, from modules, or to be built (main.c) */
extern int g_ngames;
extern const GameDesc *const g_builtin_games[];   /* the ones linked in (games.c, written by CMake; none in a release) */
extern const int g_nbuiltin_games;
extern const char g_builtin_marker[];          /* "DSUN_BUILTIN_GAMES=none" in a release (tools/check_release.py) */
void helper_site_enter(CPU *cpu);            /* an INT's handler starts (CS:IP in its frame) ... */
void helper_site_leave(CPU *cpu);            /* ... and is back */
extern int g_in_int;                          /* depth of guest interrupt handlers running */
void dispatch_reset_depth(void);
void recomp_return(CPU *cpu, unsigned seg, unsigned off);
void host_remember_window(int w, int h);      /* dsun.ini: the window's size and full screen, written at exit (main.c) */
void host_remember_fullscreen(int on);
void host_remember_zoom(int quarters);       /* dsun.ini: zoom=, the wide map's zoom */
void host_remember_fps(int on);              /* dsun.ini: fps=, the frames-a-second display */
extern volatile unsigned g_game_pictures;     /* how many pictures the game has finished (bios.c: it shows its other page) */
int recomp_real_return_push(unsigned lin);     /* a call site pushed its real return address (the helper reads it); 0: list full */
void recomp_real_return_pop(void);
void recomp_real_return_pop_to(unsigned lin);
int recomp_real_return_is(unsigned seg, unsigned off);
extern uint16_t recomp_enter_ip;              /* a function entered in the middle starts at this ip (0: at its start) */
void recomp_inside_miss(unsigned seg, unsigned off);   /* an interior address nothing enters at: noted for the next build */
int recomp_far_heap(CPU *cpu, int kind);       /* Borland's farmalloc (0), farfree (1), farrealloc (2) entered: 1 = answered here (code_names.c) */
void code_names_setup(CPU *cpu);               /* the overlays' code to its names, the room it took freed (code_names.c) */
unsigned code_key(unsigned seg, unsigned off); /* the linear address dispatch knows code by: the image's, for a module's name */
uint16_t code_name_of(uint16_t seg);
void code_shadow_range(uint32_t *lo, uint32_t *hi);    /* the part of the memory array the modules' code is in (none: lo == hi) */           /* a module's name for the segment the image gave it (the segment itself if none) */
void dos_set_psp(uint16_t psp);
void dos_mount(const char *name, const char *dir);   /* C:\<name> stands for this host folder */
void dos_saves_dir(const char *dir);                 /* the saves' folder in place of the game folder (NULL: none) */
void dos_mount_saves(const char *name, const char *dir);   /* the same for the folder C:\<name> stands for */

/* ---- the machine ---------------------------------------------------------- */
extern CPU *g_cpu;
extern const char *g_game_dir;

/* Native entry points the guest reaches by far call or through the IVT:
 * BIOS default interrupt handlers (one per vector) and the XMS driver. */
#define BIOS_SEG        0xF000u
#define BIOS_VEC_OFF    0xFE00u          /* F000:FE00 + vector (the memory below is an upper block for the mod's helper) */
#define XMS_ENTRY_OFF   0xFF00u          /* F000:FF00 */
#define BIOS_LIN(o)     ((BIOS_SEG << 4) + (o))

void dos_init(CPU *cpu);
void dos_service(CPU *cpu);
void bios_init(CPU *cpu);
void bios_service(CPU *cpu, int vec);
void xms_service(CPU *cpu);
void mouse_service(CPU *cpu);
void run_guest_interrupt(CPU *cpu, int vec);   /* through the IVT */

/* Interrupt controller and timer */
void irq_raise(int irq);
void pit_write(uint16_t port, uint8_t val);
uint8_t pit_read(uint16_t port);
void irq_poll(CPU *cpu);                         /* deliver what is pending */
void irq_if_on(CPU *cpu);                        /* deliver what is pending, if interrupts are on */
extern int g_irq_held;                           /* one waits for the guest to turn its interrupts on */
void recomp_tick_timed(CPU *cpu);                /* a poll, when a millisecond has passed since the last of these */
/* At every lifted function's entry, the program's ENTERED-th: a timed poll every 32nd, and one held is looked
 * at on every entry, those 32nds too (in a loop of 64 entries they can be the only ones with interrupts on). */
static inline void irq_at_entry(CPU *cpu, unsigned long entered)
{
    if (!(entered & 31)) recomp_tick_timed(cpu);
    if (g_irq_held) irq_if_on(cpu);
}

/* VGA */
void vga_init(void);
uint8_t vga_port_in(uint16_t port);
void vga_was_away(uint64_t from, uint64_t to);   /* the program's own work kept the game from its ports meanwhile (host_us) */
void vga_port_out(uint16_t port, uint8_t val);
void vga_set_mode(CPU *cpu, int mode);
int  vga_mode(void);
int  vga_text_mode(void);                          /* modes 0-3 and 7: text, drawn 640x400 */
void bios_teletype(CPU *cpu, uint8_t ch);          /* one character at the cursor (INT 10h AH=0Eh) */
uint8_t *bios_text_mem(CPU *cpu);                  /* the text screen's cells: B800:0000, or the runtime's own under a resident helper */
void vga_render(uint32_t *rgba, int *w, int *h);   /* the screen as shown */
void vga_tag(int on);                         /* the game's pointer routine running: its writes marked (panel.c) */
void vga_burst(int on);                       /* a blow's red burst being drawn: its dots marked (vga.c) */
void vga_keep(void);                         /* the planes kept, and put back (wide_creation.c) */
void vga_back(void);
int vga_pointer_at(int x, int y);             /* the shown page's pixel (x, y) the pointer's (panel.c) */
void panel_colors_start(CPU *cpu);                                       /* panel.c: the log's colors, read from the Loader's file */
void panel_overlay(uint32_t *rgba, int w, int h, const uint32_t *pal);   /* panel.c: the combat log's panel over the picture */
void wide_texts_overlay(uint32_t *rgba, int w, int h, const uint32_t *pal);   /* wide.c: the names over figures, with no wide map */
int panel_host(void);                         /* panel.c: 1 if the program draws the panel */
int panel_port_in(uint16_t port, uint8_t *v);  /* panel.c: PORT_HOST_PANEL */
int panel_event_begin(CPU *cpu, int off_log);   /* panel.c: a mouse event told to the mod's helper */
void panel_event_end(CPU *cpu, int was);
int panel_port_out(uint16_t port, uint8_t v);  /* panel.c: PORT_POINTER_TAG */
void vga_save_bmp(const char *path);
extern volatile unsigned long g_vga_frames;      /* retraces the game waited on */

/* The host: clock, window, input */
uint64_t host_us(void);
uint64_t host_thread_us(void);   /* the processor time the calling thread has had (host_thread.c) */
void host_sleep_us(unsigned us);
#define SB_IRQ 5                                    /* the Sound Blaster's (sb.c) */
#define AIL_MUSIC_HZ 120                            /* the service rate in every music driver's description */
int ail_music_plays(void);                          /* (aildrv.c) the game's timer was serving a music driver just now */
void ail_serve_music(CPU *cpu);                     /* one strike's service of it */
int  host_key_pop(uint16_t *word, int peek);     /* BIOS keyboard buffer */
uint8_t host_scancode(void);                     /* port 60h */
void host_mouse(int *x, int *y, int *buttons, int *place);   /* place: what the point is (wide_view.h) */
void host_mouse_set(int x, int y);
void host_hand_again(void);           /* the game's point worked out from the player's mouse again */
int mouse_events_pending(void);   /* (bios.c: mouse events the handler has not had yet) */
int  host_headless(void);

void trace(const char *fmt, ...);
void fatal(const char *fmt, ...);

#endif
