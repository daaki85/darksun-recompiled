/* Shattered Lands map projection. All guest calls run synchronously at the game's
 * page flip on a private CPU, conventional memory and VGA aperture. */
#include "wide_hd2d.h"
#include "wide.h"
#include "pointer_test.h"
#include "shop_shelf.h"
#include "conversation_art.h"
#include "wide_creation.h"
#include "wide_zoom.h"
#include "wide_hours.h"
#include "wide_copy.h"
#include "wide_pointer.h"
#include "wide_windows.h"
#include "wide_things.h"
#include "fight_text.h"
#include "wide_shadows.h"
#include "wide_view.h"
#include "wide_light.h"
#include "wide_glow.h"
#include "wide_shed.h"
#include "wide_walls.h"
#include "wide_lift.h"
#include "wide_shown.h"
#include "wide_rich.h"               /* (richer colors: DS_WIDE_RICH=0 without) */
#include "own_colors.h"
#include "paints.h"
#include "wide_ease.h"
#include "wide_kept.h"
#include "wide_still.h"
#include "wide_fade.h"
#include "host_names.h"
#include "sound_place.h"
#include <SDL.h>
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>

typedef struct {
    int camera_x, camera_y, region, page, ready;
    int partial;                 /* (a tick's pass gave up: whole pages, but not all of one moment. The next flip draws it all) */
    int var_x, var_y;            /* (the game's camera variable at that flip) */
    unsigned sequence;
    uint8_t world[WIDE_H][WIDE_W], visible[WIDE_H][WIDE_W];
    uint8_t ui[64000], ui_colour[64000];
    int mouse_x, mouse_y, mouse_seen;
} WideMap;

static WideMap map;
/* (the game's own screen at the interface's 5x, in the middle of the canvas) */
enum { UI_LEFT = (WIDE_OUTPUT_W - 320*5)/2, UI_TOP = (WIDE_OUTPUT_H - 200*5)/2 };
/* The menu button, X0,Y0 to X1,Y1 of the game's screen, moved by DX,DY on the canvas (place_button). */
typedef struct { int on, x0, y0, x1, y1, dx, dy; } Button;
static Button button;
static inline int on_button(int x, int y) { return button.on && x >= button.x0 && x < button.x1 && y >= button.y0 && y < button.y1; }
/* The guest viewport moves within the host viewport at a world boundary. */
static int world_left, world_top, inset_x = 160, inset_y = 80;
/* The picture's own camera (wide_still.h). DS_WIDE_STILL=0: the game's, as before. */
static StillView still;
static int still_on = 1;
enum { FOLLOW_US = 500000 };
static uint64_t hand_scrolls_till, follow_till;     /* (the player scrolls the map now; asked to see what the game shows) */
enum { ROUNDING = 16 };                             /* (dots between a view asked for and the game's own, which it rounds) */
static int hand_put_x, hand_put_y;                  /* the last view the hand's drag asked the game for */
static volatile int overhead_click;                 /* (the overhead map takes a click: the next centring is the player's) */
static int zoom_tick_failed;   /* a zoom a tick could not draw (zoom_when_still): the next flip does */
static unsigned refresh_quadrant;
static int pages;
static uint8_t lit[WIDE_H][WIDE_W];
/* The night in full color (wide_light.h): the light on each dot, beside the daylight numbers in map.world. LIT, the helper's
 * own nearest of the 256, is still what the game's page is compared with. DS_WIDE_LIGHT=0 shows LIT itself, as before. */
static uint16_t light[WIDE_H][WIDE_W], before_light[WIDE_H][WIDE_W];
static LightRecord hour;                    /* (hour.on: LIGHT is good for the map as it is) */
static LightRecord other_hour;              /* (the light in the houses while the leader is out of them, or the street's from inside one) */
static int light_on = 1, light_cool, before_lit;
/* The lights' own colors further off and the halo round a flame (wide_glow.h). DS_WIDE_GLOW=0: none. */
static GlowDot glow[WIDE_H][WIDE_W], before_glow[WIDE_H][WIDE_W];
static int glow_on = 1, glowing, before_glowing;
static float glow_light = 1, glow_halo = 1, glow_reach = 1;
/* The colors the map's dots were last shown in (wide_shown.h). DS_WIDE_SHOWN=0: each worked out anew for every picture, as before;
 * DS_WIDE_CHECK_SHOWN=1: worked out as well, and the two compared. */
static Shown shown_dots;
static int shown_on = 1, check_shown;
static unsigned shown_wrong, shown_asked, shown_made;
static uint32_t map_made = 1;               /* (the map's redraws so far: every change of its dots is made in one) */
static LightRows light_rows[2][2];             /* (the picture's palette, and the map's own behind a window) */
static int night, retained;
enum { NIGHT_BANDS = HOURS_BANDS };
static uint8_t night_bands[NIGHT_BANDS][256];   /* (the helper's tables of the hour and its lights) */
static Hours hours;                         /* (those the game's page may still show. DS_WIDE_HOURS=0: not looked at) */
static int hours_on = 1;
enum { WIDE_SCROLL_EDGE = 12 };   /* (canvas pixels: the window's edge that scrolls the map) */
enum { GAME_EDGE = 3 };           /* (the game's own screen's outer columns and rows, kept from its pointer) */
static int centre_from_pass;    /* (hold_centre_till_flip) */
/* Two scenes of the sequel's are drawn over its map, on its page alone: the Tarrasque's death and the breaking of the
 * Elderbrain's tank. The window jumped from the wide map to the small page for them, and only after half a second
 * (bare_page). Now the map stays, as drawn when the scene begins (its creature is gone from the map by then), and what each
 * picture changes on the page is laid over it, until a picture reaches round the page: from there on the page fills the window. */
static enum { SCENE_NONE, SCENE_COMING, SCENE_ON_MAP, SCENE_WHOLE } map_scene;
enum { SCENE_EDGE = 60, SCENE_SCALE = 24 };     /* (6x: the page's width is the window's, with ten rows over above and below) */
static uint8_t scene_page[64000];       /* (the page before its first picture) */
static int scene_flips;                 /* (flips to come after it, of two pages, that can have the creature yet: its dots are no marks) */
static int scene_on_map(void) { return map_scene == SCENE_COMING || map_scene == SCENE_ON_MAP; }

/* The whole map from the passes, the centre too (one_picture below); 0 with
 * DS_WIDE_LIVE_CENTRE=1: the game's live page in the centre, as before. */
static int one_picture = 1, centre_wanted, centre_fresh, box_wanted;
/* What the game drew on its live page that no pass draws, from the last
 * moment the two were compared (take_overlay), in the centre's 320x200. */
static uint8_t overlay[64000], overlay_colour[64000];     /* (OVERLAY 2: a painted dot in the light there, overlay_paint) */
static uint32_t overlay_paint[64000];        /* (its number and its ink, wide_vga_live_paints) */
static int overlay_x, overlay_y, overlay_valid;
static uint32_t overlay_key;
static uint64_t overlay_at;
/* The status box as the game drew it anew (draw_ui) beside the live page's at the same moment: a blow's
 * splash lies on the live page over both the map and the box, and the box stands elsewhere at five times
 * its size here, so the splash showed on it a second time (#382). Where the two differ is a mark, which goes
 * on the map with the others, and the box shows what is under it (take_status, box_mark). */
static uint8_t box[64000], box_under[64000], box_live[64000];
static int box_known, box_marked;
enum { BOX_HOLD_US = 150000 };   /* (a change not compared yet: the last box this long, then the live page's) */
/* The live page's map differs from the last comparison's, and no
 * comparison came for a while: the game is drawing with no flip and no tick
 * to draw passes on (an animation inside one call), so the centre is the
 * live page, as before one_picture, until one comes (live_fallback_check). */
enum { LIVE_FALLBACK_US = 150000 };
static int live_fallback;
/* Glide (one_picture): the game scrolls four pixels a flip, but flips at an
 * uneven pace (30 to 45 ms apart, Ravager in Tyr), so a picture shown at a
 * steady rate moved one step, two or none. A small camera step is shown
 * spread over the time the flips take: the map is drawn GLIDE_X/Y crop
 * pixels short of its place at the flip, the gap closing as the time of a
 * flip passes. The view trails the game by up to one step. Pixels the
 * shift brings in from past the crop's edge come from the picture before
 * the flip. DS_WIDE_GLIDE=0 shows each step at once. */
enum { GLIDE_MOST = 16, GLIDE_SHORTEST_US = 15000, GLIDE_LONGEST_US = 80000 };
static int glide_on = 1, glide_x, glide_y, glide_us = 33000;
static uint64_t glide_at, last_step_at;
static DotMark before_shown[WIDE_H][WIDE_W];
static uint8_t before_visible[WIDE_H][WIDE_W];
static int before_ready;
static int before_left, before_top;         /* (where in the area it was) */
static SunMap *sun_map;                      /* (what casts shade in the area shown, wide_sun.h; NULL: nothing, or not worked out yet) */
static SunNow sun;                           /* (how it falls; not ON: as the games' and the helper's always did. DS_WIDE_SUN=0) */
static RichMap *sheet;                      /* (the area's richer colors, wide_rich.h; NULL: none, or not worked out yet) */
static LightAim aim[WIDE_H][WIDE_W];         /* (where the light of the fires near a dot comes from; good while HOUR is on) */
static ReliefSky relief_now;                /* (the sun's or moon's part in the light on slopes now, wide_relief.h) */
static int walls_on = 1;                    /* (walls, things and people stop the lights, wide_walls.h. DS_WIDE_WALLS=0: nothing does) */
static float light_left = 1;                /* (how much of the area's light a fade has left, wide_relief.h's glints and glows too) */
static float relief_dark;                   /* (how much of it is the fires': all by night, none by day) */
static unsigned sheet_fires;                /* (how much of the light of fires, of 256) */
static unsigned sheet_share = 256;          /* (how much of them shows, of 256: they come in softly over a map already seen) */
/* The figures that move while they stand glide from step to step (wide_ease.h). DS_WIDE_EASE=0 shows each step at once. */
static int ease_on = 1;
static uint32_t centre_seen;
static uint64_t centre_passes;
/* The last wide map frame's 320x200 picture, and
 * whether the stock picture is showing at 5x on black (any other screen). */
static uint16_t before_windows[64000];
static WindowSteps before_steps;
static uint16_t before_map[64000];     /* the map's own pixels then, under the HUD too (0xFFFF: not drawn) */
static int before_x, before_y;             /* the game's view then */
static int have_before, fallback;
/* The pointer over the wide view's own drawings (wide_pointer.h): the mouse's
 * last place on the wide picture, and whether the game was told of it. */
static WidePointer host_pointer;
static int mouse_wx, mouse_wy, mouse_known, mouse_off_game;
static uint32_t world_palette[256];
/* Pictures with colors of their own, and the figures' dots told from the ground's (own_colors.h; Wake of the Ravager): each dot's
 * mark beside map.world, and the marks of the page last drawn. */
static DotMark marks[WIDE_H][WIDE_W], page_marks[64000];
static int soft_on;                          /* (wide_soft.h: shade, dust and see-through figures in full color) */
static int lift_on, lifted;                 /* (wide_lift.h: wanted, and in the picture last shown) */
static SDL_mutex *lock;
static unsigned ds, gfx;
static int ravager, camera, screen_offset, region_offset, pointer_pos;
static int min_x, min_y, end_x = 2048, end_y = 1568;
static recomp_fn terrain, objects, icons, status, draw_pointer;
/* the pass's memory: the guest's (MEM_SIZE), nothing of the XMS pool (bios.c keeps the pass's copy of
 * that), and the overlays' code past it (code_names.h), which the pass reads through their names */
static uint8_t *memory;
static CPU guest;
int wide_drawing, wide_world_objects, wide_world_terrain;
static int native_sprites, rim_hz;
/* The zoom the cache was drawn at, its crop, and the one the player asked for. */
static int zoom = ZOOM_DEFAULT, crop_w = 640, crop_h = 360;
static SDL_atomic_t zoom_wanted = {ZOOM_DEFAULT};
static uint64_t last_rim_page;
static jmp_buf escape;
static const char *failure;
static int stats, check_stale;
static Kept kept_map = {1};          /* (wide_kept.h; .on 0: as before it) */
static unsigned things_changed;       /* (forget_changed_things: how many so far) */
static int keep_passes;               /* (a flip's redraw alone: a tick can fall while the game puts away the ground's pieces or a
                                       * picture, and what a pass draws of that moment, a blank tile of a wall say, is not to stay) */
static uint64_t last_flip;
static SDL_atomic_t flip_sequence, benchmark_fight;
int wide_benchmark_in_fight(void) { return SDL_AtomicGet(&benchmark_fight); }
static unsigned frame_depth, frame_kind;
static uint64_t frame_start, frame_end;

const char *wide_env(const char *name)
{
    static struct { const char *name; char *value; } kept[16];
    static SDL_SpinLock lock;   /* (the game's thread and the window's both ask) */
    const unsigned places = sizeof kept / sizeof *kept;
    unsigned i = 0;
    SDL_AtomicLock(&lock);
    while (i < places && kept[i].name && strcmp(kept[i].name, name)) i++;
    if (i < places && !kept[i].name) {
        const char *value = SDL_getenv(name);
        kept[i].value = value ? host_to_utf8(value) : NULL;
        kept[i].name = name;
    }
    const char *value = i < places ? kept[i].value : SDL_getenv(name);   /* (no place left: as it comes) */
    SDL_AtomicUnlock(&lock);
    return value;
}

void wide_frame_scope(int kind)
{
    if (!stats || !ravager || wide_drawing) return;
    if (kind) {
        if (!frame_depth++) { frame_kind = kind; frame_start = host_us(); }
    } else if (frame_depth && !--frame_depth) frame_start = 0;
}
/* The game is putting a picture in its memory (PORT_PICTURE_STORE; tools/lift.py says where). When the
 * memory is full it lets old pictures go and moves the others down over the gaps, and only then puts
 * their addresses right. A tick can fall in between, and a map pass begun there on a copy of that moment
 * drew a figure from another picture's bytes: its rows had no end, and the pass ran for its whole half
 * second (a fight's blow or kill, whose new pictures need the room; both games). So no tick draws the
 * map in there; one a moment later does. A flip never comes from in there, so it ends a count that a
 * routine left on its way out of an error would keep. */
static int store_depth;
void wide_store_scope(int on)
{
    if (wide_drawing) return;                /* (a pass's own, on its copy) */
    if (on) store_depth++;
    else if (store_depth) store_depth--;
}

/* Whether a tick may draw the map now. */
static int pass_resting(void);
static int area_loaded(CPU *cpu);
static int tick_may_draw(void) { return bios_game_level() && !store_depth && !pass_resting() && area_loaded(g_cpu); }

static _Thread_local unsigned sampled_sequence;

unsigned wide_presented_sequence(int wide)
{
    return wide ? sampled_sequence : (unsigned)SDL_AtomicGet(&flip_sequence);
}

void wide_abort(const char *service)
{
    failure = service;
    longjmp(escape, 1);
}

/* A pass gives up when it runs too long. Its guest code runs on a copy of
 * the game's memory with no timer, no interrupts and no Loader, so a loop
 * that waits on any of them (a BIOS tick, a helper's answer) never ends
 * there. The tick budget was the only bound, and at INT_MAX it let such a
 * pass hold the lock for many seconds: the window stopped answering and
 * Windows closed the game (Daaki's freeze after the guard fight,
 * 2026-12-05). Now the budget comes in chunks and the time decides: a
 * page takes a few milliseconds (100 at most, measured), half a second is
 * a runaway. That is the thread's own processor time: on a computer busy
 * with other work a sound pass can take that long by the clock, and the
 * map gave way to the plain picture for it (#377). A pass that only waits
 * has no such time, so the clock has a limit of its own. After a runaway
 * the map rests a while, so a cause that stays does not stall every flip,
 * and is then drawn again (map_when_rested). */
enum { PASS_CHUNK = 1 << 20, PASS_MOST_US = 500000, PASS_HOLD_MOST_US = 1500000, PASS_REST_US = 3000000,
       PASS_CLOCK_US = 2000000, PASS_HOLD_CLOCK_US = 3000000, PASS_REST_MOST_US = 60000000 };
/* A redraw runs up to nine pages (eighteen checking the rim) and a shop
 * one per shelf page, all under one hold of the lock the window's thread
 * waits on: so the hold has its limits too, well inside the five seconds
 * after which Windows calls the window not responding. */
static uint64_t pass_began, pass_began_own, hold_began, hold_began_own, pass_rest_until;
static int pass_runaways;
static unsigned pass_count;

static void hold_begin(void) { hold_began = host_us(); hold_began_own = host_thread_us(); }

void wide_pass_tick(CPU *cpu)
{
    uint64_t now = host_us(), spent = now - pass_began, spent_own = host_thread_us() - pass_began_own;
    if (spent_own < PASS_MOST_US && spent < PASS_CLOCK_US &&
        (!hold_began || (host_thread_us() - hold_began_own < PASS_HOLD_MOST_US && now - hold_began < PASS_HOLD_CLOCK_US))) {
        g_recomp_tick_budget = PASS_CHUNK;
        return;
    }
    pass_rest_until = now + PASS_REST_US;
    if (pass_runaways++ < 20)
        fprintf(stderr, "[wide] a map pass ran away (%llu ms, %llu of them its own, the copy's code at %04X:%04X): "
                "the map rests for %d s\n", (unsigned long long)(spent / 1000), (unsigned long long)(spent_own / 1000),
                cpu->cs, cpu->ip, PASS_REST_US / 1000000);
    wide_abort("runaway redraw");
}

/* Whether the map rests after a runaway pass (wide_pass_tick). */
static int pass_resting(void)
{
    return pass_rest_until && host_us() < pass_rest_until;
}

/* The lock, from the window's thread: never a long wait there (the window
 * must keep answering Windows), so a busy lock is tried for a moment and
 * then left: the caller does without this time. If the game's thread holds
 * it for seconds, dsun.log says where. Game-thread holders note themselves
 * (game_lock). */
static const char *volatile lock_holder;
static uint64_t window_waiting_since;
static unsigned window_lock_misses;     /* (how often the window has done without the map: wide_left_click) */
static int window_lock(void)
{
    uint64_t began = host_us();
    while (SDL_TryLockMutex(lock) != 0) {
        uint64_t now = host_us();
        if (now - began >= 40000) {
            window_lock_misses++;
            if (!window_waiting_since) window_waiting_since = began;
            else if (now - window_waiting_since > 2000000) {
                const char *who = lock_holder;
                fprintf(stderr, "[wide] the game's thread has held the map for %.1f s (%s%s)\n",
                        (now - window_waiting_since) / 1e6, who ? who : "?", wide_drawing ? ", in a pass" : "");
                window_waiting_since = now;
            }
            return 0;
        }
        SDL_Delay(1);
    }
    window_waiting_since = 0;
    return 1;
}

/* For the status record the Loader's freeze report reads (bios_status):
 * the passes run and run away, how long the one running has taken, and how
 * long the window has gone without the map and who held it then. Read from
 * the window's thread, so only a moment's picture. */
void wide_status(WideStatus *out)
{
    uint64_t now = host_us(), began = pass_began, waiting = window_waiting_since;
    const char *who = lock_holder;
    out->passes = pass_count;
    out->runaways = (unsigned)pass_runaways;
    out->drawing = wide_drawing;
    out->pass_ms = wide_drawing && began && now > began ? (uint32_t)((now - began) / 1000) : 0;
    out->window_waited_ms = waiting && now > waiting ? (uint32_t)((now - waiting) / 1000) : 0;
    out->holder = waiting ? who : NULL;
}

static void game_lock(const char *who)
{
    SDL_LockMutex(lock);
    lock_holder = who;
}

void wide_init(void)
{
    const char *setting = getenv("DS_WIDE");
    ravager = !strcmp(g_game->tag, "ds2") || !strcmp(g_game->tag, "ds2o");
    if (!ravager && strcmp(g_game->tag, "ds1") && strcmp(g_game->tag, "ds1o")) return;
    const char *wanted = getenv("DS_WIDE_ZOOM");
    if (wanted) wide_zoom_set((int)(atof(wanted)*4+0.5));
    const char *rate = ravager ? getenv("DS_RAV_RIM_HZ") : NULL;
    if (rate && (!strcmp(rate,"15") || !strcmp(rate,"20"))) rim_hz = atoi(rate);
    native_sprites = ravager && !getenv("DS_RAV_REFERENCE");
    stats = getenv("DS_WIDE_STATS") != NULL;
    check_stale = getenv("DS_WIDE_CHECK_STALE") != NULL;
    const char *stands = getenv("DS_WIDE_STILL");
    if (stands) still_on = atoi(stands) != 0;
    const char *full_color = getenv("DS_WIDE_LIGHT");
    light_on = !(full_color && !strcmp(full_color, "0"));
    const char *lift = getenv("DS_WIDE_LIFT");
    lift_on = light_on && !(lift && !strcmp(lift, "0"));
    const char *soft = getenv("DS_WIDE_SOFT");
    const char *glows = getenv("DS_WIDE_GLOW");
    glow_on = light_on && !(glows && !strcmp(glows, "0"));
    if (glows && glow_on) sscanf(glows, "%f,%f,%f", &glow_light, &glow_halo, &glow_reach);
    soft_on = light_on && !(soft && !strcmp(soft, "0"));
    soft_steps(ravager);
    const char *rich = getenv("DS_WIDE_RICH");
    int colors = !(rich && !strcmp(rich, "0"));
    if (soft_on && (colors || wide_sun_on())) rich_start(ravager, colors);
    const char *keeps_shown = getenv("DS_WIDE_SHOWN");
    shown_on = !keeps_shown || atoi(keeps_shown);
    check_shown = getenv("DS_WIDE_CHECK_SHOWN") != NULL;
    const char *glide = getenv("DS_WIDE_GLIDE");
    glide_on = !(glide && !strcmp(glide, "0"));
    const char *steps = getenv("DS_WIDE_HOURS");
    hours_on = !(steps && !strcmp(steps, "0"));
    const char *keeps = getenv("DS_WIDE_KEPT");
    kept_map.on = keeps ? atoi(keeps) : 1;    /* (2: a check's, nothing forgotten: it must find figures left behind) */
    const char *stops = getenv("DS_WIDE_WALLS");
    walls_on = !(stops && !strcmp(stops, "0"));
    const char *ease = getenv("DS_WIDE_EASE");
    ease_on = !(ease && !strcmp(ease, "0"));
    const char *live_centre = getenv("DS_WIDE_LIVE_CENTRE");
    one_picture = !(live_centre && !strcmp(live_centre, "1"));
    unsigned load = g_game->entry_cs;
    ds = load + (ravager ? 0x47E0 : 0x4356);
    gfx = load + (ravager ? 0x0BF3 : 0x0980);
    camera = ravager ? 0x1408 : 0x1178;
    screen_offset = ravager ? 0x0DAB : 0x0BC9;
    region_offset = ravager ? 0x140C : 0x117C;
    pointer_pos = ravager ? 0xA115 : 0xA13F;
    if (setting && !strcmp(setting, "0")) return;
    if (g_game->tsr_cs && !panel_host()) return;
    /* Offsets relative to the EXE load address in both the plain and helper lifts.
     * These are the four far calls inside the game's whole-view routine. */
    struct Signature { unsigned offset; uint8_t bytes[8]; };
    static const struct Signature sl[] = {
        /* The helper patches the first six terrain bytes. */
        {0x21C0E + 6, {0x56,0x57,0x8B,0x76,0x06,0x83,0x3E,0x44}},
        {0x1DBD2, {0x55,0x8B,0xEC,0x83,0xEC,0x20,0x50,0x1E}},
        {0x1994A, {0x55,0x8B,0xEC,0x56,0x57,0x8B,0x7E,0x06}},
        {0x19908, {0x55,0x8B,0xEC,0x56,0x57,0x8B,0x76,0x06}},
        {0x2964D, {0x55,0x8B,0xEC,0x83,0xEC,0x10,0x56,0x57}},
    };
    static const struct Signature ds2[] = {
        {0x2661C + 6, {0x56,0x57,0x8B,0x76,0x06,0x80,0x3E,0xEA}},
        {0x21BAE, {0x55,0x8B,0xEC,0x83,0xEC,0x20,0x50,0x1E}},
        {0x1CCFE, {0x55,0x8B,0xEC,0x56,0x57,0x8B,0x7E,0x06}},
        {0x1CCBB, {0x55,0x8B,0xEC,0x56,0x8B,0x76,0x06,0x8A}},
        {0x2E062, {0x55,0x8B,0xEC,0x83,0xEC,0x10,0x56,0x57}},
        {0x14087, {0xC8,0x1C,0,0,0x1E,0x56,0x57,0x06}},
        {0x14F52, {0xC8,0x1C,0,0,0x1E,0x56,0x57,0x06}},
        {0x1708A, {0xC8,0x06,0,0,0x1E,0x06,0x50,0x53}},
    };
    const struct Signature *signatures = ravager ? ds2 : sl;
    for (unsigned i = 0; i < (ravager ? sizeof ds2 / sizeof *ds2 : sizeof sl / sizeof *sl); i++) {
        unsigned addr = load * 16 + signatures[i].offset;
        if (addr + 8 > MEM_SIZE || memcmp(g_cpu->mem + addr, signatures[i].bytes, 8)) {
            trace("[wide] disabled: unexpected %s image at %05X\n", g_game->tag, addr);
            return;
        }
    }
    terrain = dispatch_lookup(load * 16 + signatures[0].offset - 6);
    objects = dispatch_lookup(load * 16 + signatures[1].offset);
    icons = dispatch_lookup(load * 16 + signatures[2].offset);
    status = dispatch_lookup(load * 16 + signatures[3].offset);
    draw_pointer = dispatch_lookup(load * 16 + signatures[4].offset);
    if (terrain && objects && icons && status && draw_pointer) lock = SDL_CreateMutex();
}

static void start_pass(CPU *cpu, int x, int y)
{
    wide_dos_reset();
    wide_xms_reset();
    guest = *cpu;
    if (!memory) memory = calloc(1, DS_CODE_SHADOW + MEM_SIZE);
    wide_copy_unmarked(memory, cpu->mem, MEM_SIZE);   /* (no mark the Loader would take it by) */
    { uint32_t lo, hi; code_shadow_range(&lo, &hi);
      if (hi > lo) memcpy(memory + lo, cpu->mem + lo, hi - lo); }
    guest.mem = memory;
    panel_hide_in_pass(&guest);
    guest.ds = ds;
    mem_write16(&guest, ds, camera, x);
    mem_write16(&guest, ds, camera+2, y);
    wide_vga_begin();
    g_recomp_tick_budget = PASS_CHUNK;
    pass_count++;
    pass_began = host_us();
    pass_began_own = host_thread_us();
}

/* Whether the game has an area to draw. The games' floor routine returns at once without one: after QUIT the games put the area
 * away and then fade its last picture out for two seconds. A pass drew nothing there, so every page of the wide map was the same
 * picture of the game's page, side by side (issue 506). */
enum { AREA_LOADED = 0x2F44, AREA_LOADED_WAKE = 0x29EA };       /* (a word, and a byte) */
static int area_loaded(CPU *cpu)
{
    return ravager ? mem_read8(cpu, ds, AREA_LOADED_WAKE) : mem_read16(cpu, ds, AREA_LOADED);
}

/* The game's things as CPU's memory has them (wide_things.c reads them). */
static Things things(CPU *cpu) { return (Things){cpu, ds, ravager}; }

static void call_view(recomp_fn fn, int words)
{
    push16(&guest, guest.cs);
    push16(&guest, 0xFFFF);
    fn(&guest);
    guest.sp += words * 2;
}

static int clamp(int v, int max)
{
    return v < 0 ? 0 : v > max ? max : v;
}

static void draw_floor(int x, int y, int native)
{
    push16(&guest, y);
    push16(&guest, x);
    push16(&guest, 1);
    wide_world_terrain = native;
    call_view(terrain, 3);
    wide_world_terrain = 0;
}

/* The view at X, Y as the game draws it, its figures with the shadows the passes before learned (wide_shadows.h). Where one
 * has none yet, this pass, which has loaded its picture by now, learns it, and the view is drawn once more. (Wake's helper
 * has kept it with the figure drawn; Shattered Lands' keeps it as the floor is drawn, so the floor is drawn again for it.) */
static uint64_t part_us[4]; static unsigned part_n;   /* (DS_WIDE_STATS: the copy, floor, objects, reading back) */
static uint64_t part_from;
static void part_begin(void) { if (stats) part_from = host_us(); }
static void part_end(int i) { if (stats) { uint64_t t = host_us(); part_us[i] += t - part_from; part_from = t; } }
/* Where the helper keeps what it draws shade, dust and see-through figures through (its header: +142 the far block, SL's +236 and
 * the sequel's +1926 LIGHT in it, SL's +1826 and the sequel's +1984 the see-through figures' block). */
static void soft_begin(void)
{
    unsigned hdr = g_game ? g_game->tsr_code : 0, far_seg = 0, light = 0;
    if (soft_on && hdr && hdr*16u + 2000 <= MEM_SIZE && !memcmp(guest.mem + hdr*16u, ravager ? "DSCLOGR1" : "DSCLOGvf", 8)) {
        far_seg = mem_read16(&guest, hdr, 142);
        light = mem_read16(&guest, hdr, ravager ? 1926 : 236);
        if (far_seg*16u + light + 256 > MEM_SIZE) far_seg = 0;
    }
    wide_vga_soft(far_seg, light, far_seg ? mem_read16(&guest, hdr, ravager ? 1984 : 1826) : 0);
}

/* The floor of the pass at PASS_X, PASS_Y with the hour's shade (wide_vga_soften's SHADE). */
static uint8_t figure_shade[64000];
static int pass_x, pass_y;
static int shade_floor(DotMark *floor, const uint8_t *numbers) { return sun_floor(sun_map, floor, numbers, figure_shade, sun, pass_x, pass_y); }

static void render_world_page(CPU *cpu, int x, int y, int page, int native, uint8_t *pixels)
{
    Things g = things(&guest);
    for (int again = 0; again < 2; again++) {
        part_begin(); part_n++;
        start_pass(cpu, x, y);
        soft_begin();
        ShadowTable table = shadow_table(g, g_game->tsr_code);
        int wanted = 0;
        if (table.at) {
            learn_shadows(&table);
            ShadowFall fall = {sun.lean, figure_shade};
            memset(figure_shade, 0, sizeof figure_shade);
            wanted = lend_shadows(g, &table, x, y, sun.on && sun.strength ? &fall : NULL);
        }
        pass_x = x; pass_y = y;
        part_end(0);
        draw_floor(x, y, native);
        wide_vga_soften(&guest, page, sun.on ? shade_floor : NULL);
        int unshade = sun.on && sun_bare_in(sun_map, x, y);
        static uint8_t floor_numbers[64000];
        static DotMark floor_marks[64000];
        if (unshade) { wide_vga_page(page, floor_numbers); wide_vga_own(page, floor_marks); }
        part_end(1);
        push16(&guest, 3);
        push16(&guest, 1);
        ravager_camera(x, y);
        push16(&guest, y);
        push16(&guest, x);
        wide_world_objects = native;
        call_view(objects, 4);
        wide_world_objects = 0;
        part_end(2);
        wide_vga_page(page, pixels);
        wide_vga_own(page, page_marks);
        if (unshade) sun_unshade(sun_map, page_marks, pixels, floor_marks, floor_numbers, x, y);
        part_end(3);
        if (wanted && !again && !ravager) draw_floor(x, y, native);
        if (table.at) learn_shadows(&table);
        if (!wanted || !found_shadows()) break;
    }
    if (kept_map.on && keep_passes) kept_put(&kept_map, pixels, page_marks, x, y, kept_second(host_us()));
}

/* Copy the entire usable part of this page. In a diagonal move the
 * vertical and horizontal strips share their corner page. */
static void put_page(const uint8_t *pixels, int x, int y, int wx, int wy, int dest_x, int dest_y);
static void draw_page(CPU *cpu, int left, int top, int col, int row, int page)
{
    int dest_x = zoom_page_origin(col, zoom_pages(crop_w, 320), crop_w, 320);
    int dest_y = zoom_page_origin(row, zoom_pages(crop_h, 200), crop_h, 200);
    int wx = left + dest_x, wy = top + dest_y;
    int x = min_x + clamp(wx-min_x, end_x-min_x-320), y = min_y + clamp(wy-min_y, end_y-min_y-200);
    static uint8_t pixels[64000], reference[64000];
    render_world_page(cpu, x, y, page, native_sprites, pixels);
    if (native_sprites && getenv("DS_WIDE_CHECK_RIM")) {
        render_world_page(cpu, x, y, page, 0, reference);
        int different = 0;
        for (unsigned i = 0; i < sizeof pixels; ++i) different += pixels[i] != reference[i];
        fprintf(stderr, "[rav-rim] camera=%d,%d different=%d native_draws=%u tiles=%u objects=%u\n", x, y, different, ravager_native_draws, ravager_native_tiles, ravager_native_objects);
    }
    pages++;
    put_page(pixels, x, y, wx, wy, dest_x, dest_y);
}

/* A page drawn at camera X,Y into the cache: its part inside the cache's
 * 320x200 window at world WX,WY (cache DEST_X,DEST_Y). */
static void put_page(const uint8_t *pixels, int x, int y, int wx, int wy, int dest_x, int dest_y)
{
    int width = crop_w-dest_x < 320 ? crop_w-dest_x : 320, height = crop_h-dest_y < 200 ? crop_h-dest_y : 200;
    int first = clamp(x - wx, width), end = clamp(x + 320 - wx, width);
    if (first == end) return;
    for (int r = clamp(y - wy, height); r < clamp(y + 200 - wy, height); r++) {
        const uint8_t *from = pixels + (wy+r-y)*320 + (wx+first-x);
        uint8_t *to = map.world[dest_y+r] + dest_x+first;
        memcpy(to, from, end-first);
        memcpy(marks[dest_y+r] + dest_x+first, page_marks + (from - pixels), (end-first)*sizeof **marks);
    }
}

/* The centre, the game's own 320x200 view at X,Y, drawn by a pass like the
 * outer map instead of taken from the game's live page (one_picture). The
 * live page and the outer map were two pictures of two moments, joined at
 * the centre's edge: the live page scrolled by four pixels while the passes
 * stood at the camera variable's whole tiles, it showed what the game drew
 * between flips (or half of the next camera's view), and every difference
 * showed as a seam, a jump or a figure split at that edge. Drawn from the
 * same copy of the game's state as the outer map, the two cannot disagree.
 * The live page now only says when something in the centre moved
 * (centre_when_still). */
static void draw_centre(CPU *cpu, int x, int y, int page)
{
    static uint8_t pixels[64000];
    render_world_page(cpu, x, y, page, native_sprites, pixels);
    pages++;
    centre_passes++;
    int wx = x > world_left ? x : world_left, wy = y > world_top ? y : world_top;    /* (its part in the picture) */
    put_page(pixels, x, y, wx, wy, wx-world_left, wy-world_top);
}

/* Keep the crop inside the world; a world smaller than the crop sits in its middle. */
static int crop_origin(int want, int low, int high, int crop)
{
    if (high-low <= crop) return low - (crop-(high-low))/2;
    return low + clamp(want-low, high-low-crop);
}

/* The camera's first and last places that move the flat picture, both the same where the map is no larger than it; and how many dots
 * the player scrolls on beyond them for the tilted view, which shows less (wide_hd2d_reach.h): none for the flat one. */
typedef struct { int x0, x1, y0, y1, left, up, down; } PictureRange;
static PictureRange picture_range(void)
{
    PictureRange p = {min_x + (crop_w-320)/2, end_x - crop_w + (crop_w-320)/2, min_y + (crop_h-200)/2, end_y - crop_h + (crop_h-200)/2, 0, 0, 0};
    if (p.x1 <= p.x0) p.x0 = p.x1 = (min_x + end_x - 320)/2;
    if (p.y1 <= p.y0) p.y0 = p.y1 = (min_y + end_y - 200)/2;
    HdReach r = hd2d_reach(crop_w, crop_h, end_x - min_x, end_y - min_y);
    p.left = hd_travel(r.across, crop_w, end_x - min_x, 320);
    p.up = hd_travel(r.behind, crop_h, end_y - min_y, 200);
    p.down = hd_travel(r.before, crop_h, end_y - min_y, 200);
    return p;
}

/* The figures in the cached outer map. A page that only shifts with the
 * camera, or waits its turn at rest, keeps figures where they stood when
 * it was last drawn: they lag, leave copies behind and split at the edge
 * of the live centre. And a still camera hardly flips (Shattered Lands'
 * pens: one flip in about 225 ms), the game drawing what moves straight
 * onto the shown page, so the outer map would stand still between flips
 * while the centre moves.
 *
 * So the outer map follows the creatures. The draw list (SL DS:6690h with
 * DS:1F72h entries, Ravager DS:67B7h with DS:264Eh; 8 bytes each: x, y of
 * the feet, 2 bytes, the thing) holds every creature of the region, live,
 * with a thing number of 0 or more (the map's own objects have negative
 * ones), and its 2 bytes change with the figure's look (a walker's 0Eh
 * becomes 8Eh). On a flip every page is drawn again that a creature
 * outside the live centre overlaps, or one that moved or changed its look,
 * where it is and where it was (Ravager draws every page on a flip
 * anyway). Once the flips stop for FIGURE_QUIET_US (Ravager flips about
 * every 55 ms at rest), the pages of those that moved or changed their
 * look are drawn on the game's ticks, FIGURE_TICK_US apart at least and at
 * most a third of the game's time. The box is the tallest figure with its
 * shadow (half its height down from its lowest dot, which an arm reaching
 * out puts up to 22 below its feet), dust and selection ring.
 *
 * A pose is a change too. A blow, a spell or a turn ends without a move, and
 * in a fight the game may not flip for seconds (Tyr's thieves: 9 s), drawing
 * the figure's new frame on the shown page: the outer map kept the old one,
 * a figure frozen in its attack. So each entry carries its thing's picture,
 * cache slot and frame drawn (SL's thing DS:6694h + 20h n: +0Fh slot, +11h
 * frame, width, height, +18h picture; Ravager's DS:67BBh + 25h n: +10h, +12h,
 * +19h; the thing's +1 is its entry in the list). And the mod's see-through
 * figures (a party member hidden in shadows, an invisible creature) turn
 * solid or see-through with no change in the game's state: the helper's
 * STEALTH bits and GHOST_TAB, changed, draw every figure's pages again. */
enum { FIGURE_LEFT = 48, FIGURE_RIGHT = 64, FIGURE_UP = 104, FIGURE_DOWN = 48,
       FIGURES_MAX = 1024, FIGURE_IDS = 4096, PENDING_MAX = 256, FIGURE_TICK_US = 25000,
       FIGURE_QUIET_US = 60000, PAGE_TURN_US = 200000, SETTLE_US = 1000000, FLIGHT_MARK_US = 8000 };
typedef struct { int x0, y0, x1, y1; } Box;
typedef struct { int id, x, y, look; unsigned pose; } Figure;
static Figure seen[FIGURES_MAX], now_figures[FIGURES_MAX];
static int seen_count, now_count, seen_valid;
static Box redraw_boxes[3*FIGURES_MAX + PENDING_MAX], pending[PENDING_MAX];
static int redraw_count, pending_count;
static uint64_t next_figure_redraw, last_flip_redraw;

/* How far a figure's shadow reaches to the left (WAY -1) or right now. */
static int sun_reach(int way) { return sun.on && sun.lean*(float)way > 0 ? (int)(sun.lean*(float)way*SUN_ROWS) + 1 : 0; }

static Box figure_box(int x, int y)
{
    /* (a shadow that follows the clock can reach further: from the middle of the figure) */
    int left = sun_reach(-1) + FIGURE_LEFT/2, right = sun_reach(1) + FIGURE_LEFT/2;
    return (Box){x-(left > FIGURE_LEFT ? left : FIGURE_LEFT), y-FIGURE_UP, x+(right > FIGURE_RIGHT ? right : FIGURE_RIGHT), y+FIGURE_DOWN};
}

static int read_figures(CPU *cpu, Figure *out)
{
    int found = 0;
    DrawList list = draw_list(things(cpu));
    unsigned off = list.off, seg = list.seg, count = list.count;
    /* (Ravager's entries name no thing: the things name their entries) */
    static int16_t owner[4096];
    if (ravager) {
        unsigned n = count < 4096 ? count : 4096;
        for (unsigned i = 0; i < n; i++) owner[i] = -1;
        for (unsigned t = 0; t < RAV_THINGS_MAX; t++) {
            unsigned at = RAV_THINGS + t*RAV_THING_SIZE, entry = mem_read16(cpu, ds, at+1);
            if (mem_read8(cpu, ds, at) != 0xFF && entry < n) owner[entry] = (int16_t)t;
        }
    }
    for (unsigned i = 0; i < count && i < 4096 && found < FIGURES_MAX; i++) {
        uint16_t record = off + i*8;
        int id = (int16_t)mem_read16(cpu, seg, record+6);
        if (id < 0 || id >= FIGURE_IDS) continue;
        int thing = ravager ? owner[i] : id < SL_THINGS_MAX && mem_read16(cpu, ds, SL_THINGS + id*SL_THING_SIZE + 1) == i ? id : -1;
        out[found++] = (Figure){id, (int16_t)mem_read16(cpu, seg, record), (int16_t)mem_read16(cpu, seg, record+2),
                                mem_read16(cpu, seg, record+4), thing >= 0 ? thing_pose(things(cpu), (unsigned)thing) : 0};
    }
    return found;
}

/* The mod's see-through figures, as one word: the helper's STEALTH (header
 * +204, a party member hidden) and GHOST_TAB (a bit a thing, the Loader's:
 * SL's in GHOST_SEG (+1826) at 2100h, Ravager's in the far block (+142) at
 * the offset in +1992). 0 with no helper. */
static unsigned see_through(CPU *cpu)
{
    unsigned hdr = g_game ? g_game->tsr_code : 0;
    if (!hdr || hdr*16u + 2000 > MEM_SIZE || memcmp(cpu->mem + hdr*16u, ravager ? "DSCLOGR1" : "DSCLOGvf", 8)) return 0;
    unsigned key = mem_read16(cpu, hdr, 204) + 1;
    unsigned seg = mem_read16(cpu, hdr, ravager ? 142 : 1826), tab = ravager ? mem_read16(cpu, hdr, 1992) : 0x2100;
    if (seg && seg*16u + tab + 79 <= MEM_SIZE)
        for (unsigned k = 0; k < 79; k++) key = key*31 + mem_read8(cpu, seg, tab+k);
    return key;
}

/* The rings under things, as one word: which have one (the helper's RING_TAB, the Loader's: a byte a thing, while
 * its RINGS_ON is set; header +244 and +246, in the far block, +142). They lie on the floor, so what is kept of
 * the map and the pages beyond the game's view are drawn again when they come or go. */
static unsigned rings_shown(CPU *cpu)
{
    enum { FAR_SEG = 142, RINGS_ON = 244, RING_TAB = 246, THINGS_RINGED = 520 };
    unsigned hdr = g_game ? g_game->tsr_code : 0;
    if (!hdr || hdr*16u + 2000 > MEM_SIZE || memcmp(cpu->mem + hdr*16u, ravager ? "DSCLOGR1" : "DSCLOGvf", 8)) return 0;
    unsigned seg = mem_read16(cpu, hdr, FAR_SEG), tab = mem_read16(cpu, hdr, RING_TAB), key = 0;
    if (!mem_read16(cpu, hdr, RINGS_ON) || !seg || seg*16u + tab + THINGS_RINGED > MEM_SIZE) return 0;
    for (unsigned k = 0; k < THINGS_RINGED; k++) {
        unsigned ring = cpu->mem[seg*16u + tab + k];
        if (ring) key = key*31 + (k+1)*8 + ring;
    }
    return key;
}

static void add_box(Box b)
{
    if (redraw_count < (int)(sizeof redraw_boxes / sizeof *redraw_boxes)) redraw_boxes[redraw_count++] = b;
}

static void defer_box(Box b)
{
    if (pending_count < PENDING_MAX) pending[pending_count++] = b;
    else pending[PENDING_MAX-1] = (Box){INT_MIN/2, INT_MIN/2, INT_MAX/2, INT_MAX/2};  /* (every page, next flip) */
}

static int in_view(Box b, int vx, int vy)
{
    return b.x0 >= vx && b.y0 >= vy && b.x1 <= vx+320 && b.y1 <= vy+200;
}

/* The boxes of the creatures whose place changed since the last redraw:
 * where each was and where it is. Returns how many changed. */
static int figure_order(const void *a, const void *b)
{
    const Figure *p = a, *q = b;
    if (p->y != q->y) return p->y < q->y ? -1 : 1;
    if (p->x != q->x) return p->x < q->x ? -1 : 1;
    if (p->id != q->id) return p->id < q->id ? -1 : 1;
    if (p->look != q->look) return p->look < q->look ? -1 : 1;
    return p->pose < q->pose ? -1 : p->pose > q->pose;
}

/* Wake of the Ravager's last word is no creature number: many entries
 * share it (a kind of picture, 0E2h for a whole row of props). So there an
 * entry is matched whole, x, y, look and word: an entry that is new, or
 * gone, is a figure that moved or changed, at its place. */
static int changed_entries(Box *out, int max, int *inside, int vx, int vy)
{
    static Figure was[FIGURES_MAX], is[FIGURES_MAX];
    memcpy(was, seen, seen_count * sizeof *seen);
    memcpy(is, now_figures, now_count * sizeof *now_figures);
    qsort(was, seen_count, sizeof *was, figure_order);
    qsort(is, now_count, sizeof *is, figure_order);
    int changed = 0, i = 0, j = 0;
    *inside = 1;
    while (i < seen_count || j < now_count) {
        int order = i == seen_count ? 1 : j == now_count ? -1 : figure_order(&was[i], &is[j]);
        if (!order) { i++; j++; continue; }
        const Figure *f = order < 0 ? &was[i++] : &is[j++];
        Box b = figure_box(f->x, f->y);
        if (changed < max) out[changed] = b;
        changed++;
        if (!in_view(b, vx, vy)) *inside = 0;
    }
    return changed;
}

static int changed_figures(Box *out, int max, int *inside, int vx, int vy)
{
    if (ravager) return changed_entries(out, max, inside, vx, vy);
    static uint16_t stamp[FIGURE_IDS], generation;
    static int where[FIGURE_IDS];
    int changed = 0;
    *inside = 1;
    if (!++generation) { memset(stamp, 0, sizeof stamp); generation = 1; }
    for (int i = 0; i < seen_count; i++) { stamp[seen[i].id] = generation; where[seen[i].id] = i; }
    for (int i = 0; i < now_count; i++) {
        const Figure *f = &now_figures[i];
        int old = stamp[f->id] == generation ? where[f->id] : -1;
        if (old >= 0) stamp[f->id] = 0;
        if (old >= 0 && seen[old].x == f->x && seen[old].y == f->y && seen[old].look == f->look &&
            seen[old].pose == f->pose) continue;
        Box b[2] = {figure_box(f->x, f->y), old >= 0 ? figure_box(seen[old].x, seen[old].y) : figure_box(f->x, f->y)};
        for (int k = 0; k < 2; k++) {
            if (changed < max) out[changed] = b[k];
            changed++;
            if (!in_view(b[k], vx, vy)) *inside = 0;
        }
    }
    for (int i = 0; i < seen_count; i++) {     /* gone since */
        if (stamp[seen[i].id] != generation) continue;
        Box b = figure_box(seen[i].x, seen[i].y);
        if (changed < max) out[changed] = b;
        changed++;
        if (!in_view(b, vx, vy)) *inside = 0;
    }
    return changed;
}

/* The map's own things (the draw list's entries with no creature's number: doors, chests, what a script puts down): where one
 * came, went or changed since the last redraw, what is kept of the area is forgotten (wide_kept.h). The game holds the whole
 * area's, so also those far from the window. */
static void forget_changed_things(CPU *cpu)
{
    enum { ROUND = 160, THINGS_MOST = 4096 };       /* (no picture reaches further from its entry's place) */
    static Figure was[THINGS_MOST], is[THINGS_MOST];
    static int were;
    DrawList list = draw_list(things(cpu));
    int n = 0, i = 0, j = 0;
    for (unsigned e = 0; e < list.count && e < THINGS_MOST; e++) {
        uint16_t record = (uint16_t)(list.off + e*8);
        int id = (int16_t)mem_read16(cpu, list.seg, record+6);
        if (id >= 0) continue;
        is[n++] = (Figure){id, (int16_t)mem_read16(cpu, list.seg, record), (int16_t)mem_read16(cpu, list.seg, record+2),
                           mem_read16(cpu, list.seg, record+4), 0};
    }
    qsort(is, n, sizeof *is, figure_order);
    while (seen_valid && (i < were || j < n)) {
        int order = i == were ? 1 : j == n ? -1 : figure_order(&was[i], &is[j]);
        if (!order) { i++; j++; continue; }
        const Figure *f = order < 0 ? &was[i++] : &is[j++];
        kept_forget(&kept_map, f->x-ROUND, f->y-ROUND, f->x+ROUND, f->y+ROUND);
        things_changed++;
    }
    memcpy(was, is, n * sizeof *is);
    were = n;
}

static void keep_figures(void)
{
    memcpy(seen, now_figures, now_count * sizeof *now_figures);
    seen_count = now_count;
    seen_valid = 1;
}

/* The boxes for page_has_figure: on a flip (TICK 0) every creature not
 * wholly inside the live centre (whatever its entry and thing don't show),
 * and on flips and ticks the creatures that moved or changed their look or
 * pose since the last redraw, where they were and where
 * they are. A change wholly inside the live centre, with the camera still
 * and nothing else to draw, is put off (the centre shows it already) until
 * a redraw that draws pages for figures anyway or a camera move. Returns
 * 0 when no page need be drawn for them. After a full redraw it only
 * notes where they are. */
static int thin_poses, close_views;
static int choose_figure_boxes(CPU *cpu, int camera_moved, int tick, int vx, int vy)
{
    redraw_count = 0;
    now_count = read_figures(cpu, now_figures);
    if (kept_map.on == 1) forget_changed_things(cpu);
    if (!seen_valid) { keep_figures(); return 0; }
    int inside, max = (int)(sizeof redraw_boxes / sizeof *redraw_boxes) - PENDING_MAX;
    int changed = changed_figures(redraw_boxes, max, &inside, vx, vy);
    keep_figures();
    static unsigned ghosts, rings;
    unsigned ghosts_now = see_through(cpu), rings_now = rings_shown(cpu);
    if (ghosts_now != ghosts) { ghosts = ghosts_now; changed = max+1; }
    if (rings_now != rings) { rings = rings_now; changed = max+1; }
    if (changed > max) { changed = 1; redraw_boxes[0] = (Box){INT_MIN/2, INT_MIN/2, INT_MAX/2, INT_MAX/2}; inside = 0; }
    redraw_count = changed;
    for (int i = 0; kept_map.on == 1 && i < changed; i++)
        kept_forget(&kept_map, redraw_boxes[i].x0, redraw_boxes[i].y0, redraw_boxes[i].x1, redraw_boxes[i].y1);
    int outside = 0;
    /* Zoomed out, Wake of the Ravager leaves still figures (what their
     * entry and thing don't show) to the page drawn in turn on every flip
     * (draw_world): nine fresh pages a flip there cost about 25 ms. Moves,
     * new looks and new poses stay every flip. */
    /* (close_views: Shattered Lands with the camera still, which draws what
     * changed alone, and one page in turn) */
    int poses = !tick && !thin_poses && !close_views;
    for (int i = 0; poses && i < now_count; i++) {
        Box b = figure_box(now_figures[i].x, now_figures[i].y);
        if (!in_view(b, vx, vy)) { add_box(b); outside++; }
    }
    if (!camera_moved && !outside && (inside || !changed)) {
        for (int i = 0; i < redraw_count; i++) defer_box(redraw_boxes[i]);
        redraw_count = 0;
        return 0;
    }
    for (int i = 0; i < pending_count; i++) add_box(pending[i]);
    pending_count = 0;
    return redraw_count > 0;
}

static void forget_figures(void) { seen_count = now_count = pending_count = redraw_count = seen_valid = 0; }

static int page_has_figure(int x0, int y0, int x1, int y1)
{
    for (int i = 0; i < redraw_count; i++) {
        const Box *b = &redraw_boxes[i];
        if (b->x0 < x1 && b->x1 > x0 && b->y0 < y1 && b->y1 > y0) return 1;
    }
    return 0;
}

static void compare_fresh(CPU *cpu, int page, int tick);

/* The game's own marks on its map, kept over the passes' centre. Some of
 * what the game shows is drawn on its live page alone, outside the routines
 * the passes call: the blinking outline of the member whose turn it is, the
 * mod's hit chance over the foe under the pointer, a blow's burst with its
 * damage, the hourglass of a waiting member. Right after a pass of the
 * centre (or with every page over it drawn) the passes' picture and the live
 * page show the same moment, so where they differ is such a mark: those
 * pixels are kept, in the live page's colours, and shown over the centre
 * until the next comparison. A live page that differs almost everywhere is
 * another view (the game half way to a new camera, a fade): no marks then. */
static uint32_t map_key(const uint8_t *shown, const uint8_t *tags, int with_box)
{
    uint32_t key = 2166136261u;
    for (int i = 0; i < 64000; i++)
        if ((!map.ui[i] || (with_box && box[i])) && !tags[i]) key = (key ^ shown[i]) * 16777619u;
    return key;
}

/* Right after draw_ui, of this same moment. The game may change a figure's hit points a while before it paints
 * the box again, so the live page's box is held against the one it showed last as well as the new one, and is
 * the one it differs least from. What still differs is a mark if its colours aren't the box's own. */
static void take_status(void)
{
    static uint8_t shown[64000], tags[64000], was[64000];
    wide_vga_live(shown, tags);
    int moved = memcmp(was, box, sizeof was) != 0;
    unsigned from_last = 0, from_new = 0, different = 0, foreign = 0;
    uint8_t own[256] = {0};
    for (int i = 0; i < 64000; i++) {
        if (!box[i]) continue;
        own[map.ui_colour[i]] = 1;
        if (tags[i]) continue;
        from_new += shown[i] != map.ui_colour[i];
        from_last += shown[i] != box_under[i];
    }
    if (moved || from_new <= from_last)
        for (int i = 0; i < 64000; i++) if (box[i]) box_under[i] = map.ui_colour[i];
    memcpy(was, box, sizeof was);
    for (int i = 0; i < 64000; i++) {
        if (!box[i]) continue;
        box_live[i] = tags[i] ? box_under[i] : shown[i];
        if (box_live[i] == box_under[i]) continue;
        different++;
        foreign += !own[box_live[i]];
    }
    box_marked = 2*foreign > different;
    if (!box_marked) for (int i = 0; i < 64000; i++) if (box[i]) box_under[i] = box_live[i];
    box_known = 1;
    if (stats && different) fprintf(stderr, "[wide-box] different=%u foreign=%u\n", different, foreign);
}

/* The box's pixel I with the live page showing SHOWN there. */
static int box_mark(int i, unsigned shown)
{
    return box_known && box_marked && box[i] && box_live[i] != box_under[i] && shown == box_live[i];
}

/* Whether the live page's box is another than the last one compared (LIVE; under the pointer, POINTER, not known). */
static int box_changed(const uint8_t *live, const uint8_t *pointer)
{
    for (int i = 0; i < 64000; i++) if (box[i] && !pointer[i] && live[i] != box_live[i]) return 1;
    return 0;
}

/* The dot I of the live page, which shows SHOWN there, is a mark. PAINTED: what it was painted with, if it still is: at night the game has
 * changed its number for the nearest in the hour's light. */
static void overlay_dot(int i, uint8_t shown, uint32_t painted)
{
    uint8_t number = (uint8_t)(painted >> 16);
    overlay[i] = 1;
    overlay_colour[i] = shown;
    overlay_paint[i] = 0;
    if (!painted) return;
    if (number == shown) { overlay_paint[i] = painted; return; }
    for (int b = 0; night && b < NIGHT_BANDS; b++)
        if (night_bands[b][number] == shown) { overlay[i] = 2; overlay_paint[i] = painted; return; }
}

/* Who stood where as the marks were taken: for the tilted view, which draws who stands there now. A dot by which somebody's two poses differed is no mark once they are gone. */
static struct { int id, x, y, w, h; } overlay_stood[256];
static int overlay_standing;
static uint8_t burst[64000];
static int thing_drawn(Things g, unsigned id, int *x, int *y, int *w, int *h)
{
    unsigned at = thing_at(g, id);
    if (mem_read8(g.cpu, g.ds, at) == 0xFF) return 0;
    ThingPlace p = thing_place(g, id);
    *x = p.x; *y = p.y; *w = p.w; *h = p.h;
    return p.w && p.h && mem_read8(g.cpu, g.ds, at) & 0x10;
}
static void overlay_who(void)
{
    overlay_standing = 0;
    if (!g_cpu) return;
    Things g = things(g_cpu);
    for (unsigned id = 0; id < (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX) && overlay_standing < 256; id++) {
        int x, y, w, h;
        if (!thing_drawn(g, id, &x, &y, &w, &h) || x + w < map.camera_x || y + h < map.camera_y || x > map.camera_x + 320 || y > map.camera_y + 200) continue;
        overlay_stood[overlay_standing].id = (int)id; overlay_stood[overlay_standing].x = x; overlay_stood[overlay_standing].y = y;
        overlay_stood[overlay_standing].w = w; overlay_stood[overlay_standing++].h = h;
    }
}
/* MARK, the marks as the tilted view has them, without the dots left of who has gone from there since (a blow's burst stays). */
static void overlay_gone(uint8_t *mark)
{
    Things g = things(g_cpu);
    for (int i = 0; i < overlay_standing; i++) {
        int x, y, w, h, was_x = overlay_stood[i].x, was_y = overlay_stood[i].y;
        if (thing_drawn(g, (unsigned)overlay_stood[i].id, &x, &y, &w, &h) && abs(x - was_x) < 8 && abs(y - was_y) < 8) continue;
        for (int r = 0; r < overlay_stood[i].h; r++) for (int c = 0; c < overlay_stood[i].w; c++) {
            int ox = was_x + c - world_left - overlay_x, oy = was_y + r - world_top - overlay_y;
            if (ox >= 0 && oy >= 0 && ox < 320 && oy < 200 && !burst[oy*320 + ox]) mark[oy*320 + ox] = 0;
        }
    }
}

static void take_overlay(void)
{
    static uint8_t shown[64000], tags[64000];
    static uint32_t paints[64000];
    wide_vga_live_paints(paints);
    wide_vga_live(shown, tags);
    wide_vga_live_burst(burst);
    unsigned different = 0, seen = 0, old = 0;
    for (int i = 0; i < 64000; i++) {
        int cx = i % 320 + inset_x, cy = i / 320 + inset_y;
        overlay[i] = 0;
        if (cx < 0 || cy < 0 || cx >= crop_w || cy >= crop_h) continue;      /* (the game's view reaches past the picture) */
        if (!tags[i] && map.visible[cy][cx] && box_mark(i, shown[i])) overlay_dot(i, shown[i], paints[i]);
        if (map.ui[i] || tags[i] || !map.visible[cy][cx]) continue;
        seen++;
        /* (a burst is a mark whole: by night so many numbers pass for one another's shade that it had holes, the figure showing through) */
        if (burst[i]) { overlay_dot(i, shown[i], paints[i]); different++; continue; }
        if (shown[i] == (night ? lit[cy][cx] : map.world[cy][cx])) continue;
        DotMark mark = marks[cy][cx];
        uint8_t number = map.world[cy][cx], painted = soft_number(mark, number);
        if (sun.on && sun_map) painted = sun_painted(sun_map, world_left+cx, world_top+cy, painted);     /* (the game's page has the shade we took off) */
        int left_out = 0;                                                                               /* (or the shade in a thing's picture) */
        for (int open = 0; sun.on && sun_map && !(mark & OWN_FIGURE) && !left_out && open < 2; open++) {
            uint8_t shade = sun_left_out(sun_map, world_left+cx, world_top+cy, open);
            left_out = shade && soft_only(&wide_soft_pairs, 0, shade, shown[i], night ? night_bands[0] : NULL, NIGHT_BANDS);
        }
        if (left_out) continue;
        if (hours_on && (hours_gone(&hours, mark, number, shown[i]) || hours_gone(&hours, 0, painted, shown[i]))) { old++; continue; }
        different++;
        if (soft_on && (soft_only(&wide_soft_pairs, mark, number, shown[i], night ? night_bands[0] : NULL, NIGHT_BANDS)
                     || soft_only(&wide_soft_pairs, 0, painted, shown[i], night ? night_bands[0] : NULL, NIGHT_BANDS))) continue;
        overlay_dot(i, shown[i], paints[i]);
    }
    hours_looked(&hours);
    overlay_valid = different*4 < seen && !scene_flips;
    overlay_who();
    overlay_key = map_key(shown, tags, 0);
    overlay_at = host_us();
    overlay_x = inset_x;
    overlay_y = inset_y;
    if (stats) fprintf(stderr, "[wide-centre] different=%u old=%u of %u%s\n", different, old, seen, overlay_valid ? "" : " (another view)");
    static int dumps;
    static unsigned last_dumped;
    const char *dir = getenv("DS_WIDE_CENTRE_DUMP"), *least = getenv("DS_WIDE_CENTRE_DUMP_MIN");
    if (dir && different && different != last_dumped && different >= (unsigned)(least ? atoi(least) : 1) && dumps < 60) {
        /* (a test's: the live page beside the passes' centre, the marks in magenta) */
        last_dumped = different;
        char name[512];
        snprintf(name, sizeof name, "%s/c%03d.ppm", dir, dumps++);
        FILE *f = fopen(name, "wb");
        if (!f) return;
        fprintf(f, "P6 640 200 255\n");
        for (int r = 0; r < 200; r++) for (int half = 0; half < 2; half++) for (int c = 0; c < 320; c++) {
            int i = r*320+c;
            if (half && (r+inset_y < 0 || c+inset_x < 0 || r+inset_y >= crop_h || c+inset_x >= crop_w)) { fwrite("\0\0", 1, 3, f); continue; }
            unsigned v = half ? (night ? lit[r+inset_y][c+inset_x] : map.world[r+inset_y][c+inset_x]) : shown[i];
            uint32_t rgb = half && overlay[i] ? 0xFF00FF : world_palette[v];
            fputc(rgb>>16&255, f); fputc(rgb>>8&255, f); fputc(rgb&255, f);
        }
        fclose(f);
    }
}

/* The dots of what the game hid after its last flip before the scene (the tank): the flat map keeps it, drawn before, while the tilted
 * view draws who stands there now and has these from the page, as it has the scene's. */
static uint8_t scene_left[64000];

/* The scene's picture on the game's page now, as marks over the map. */
static int scene_reaches_round(const uint8_t *shown, const uint8_t *tags)
{
    int edge = 0, all = 0;
    for (int i = 0; i < 64000; i++) {
        if (shown[i] == scene_page[i] || tags[i]) continue;
        all++;
        edge += i < 320 || i >= 64000-320 || i%320 == 0 || i%320 == 319;
    }
    return edge > SCENE_EDGE || all > 64000/2;
}

static void scene_marks(void)
{
    static uint8_t shown[64000], tags[64000];
    static uint32_t paints[64000];
    wide_vga_live_paints(paints);
    wide_vga_live(shown, tags);
    if (scene_reaches_round(shown, tags)) { map_scene = SCENE_WHOLE; return; }
    for (int i = 0; i < 64000; i++) {
        int cx = i % 320 + inset_x, cy = i / 320 + inset_y;
        overlay[i] = 0;
        if (cx < 0 || cy < 0 || cx >= crop_w || cy >= crop_h || tags[i] || shown[i] == scene_page[i]) continue;
        overlay_dot(i, shown[i], paints[i]);
    }
    overlay_valid = 1;
    overlay_key = map_key(shown, tags, 0);
    overlay_at = host_us();
    overlay_x = inset_x;
    overlay_y = inset_y;
}

/* Shattered Lands with the camera still: what changed, by as few passes as
 * cover it, each the game's 320x200 view set where the figures are. The
 * cache's own pages meet in the middle of the picture, where the party is:
 * one figure there that moves while it stands (the mod's idle animations)
 * lay on all four, and had all four drawn some nine times a second. A box
 * wholly inside the centre is left to its own pass when CENTRE is drawn.
 * The game leaves out part of a wall that begins left of its view, so the
 * view's first EDGE columns aren't shown but at the map's own edge.
 * Returns 0 for a change too big for one view: every page then. */
static int draw_close_views(CPU *cpu, int page, int centre, int cx, int cy)
{
    enum { EDGE = 16, VIEW_W = 320-16-EDGE, VIEW_H = 200-16 };   /* (the views start at whole tiles) */
    static uint8_t pixels[64000];
    static Box left_over[sizeof redraw_boxes / sizeof *redraw_boxes];
    int n = 0;
    for (int i = 0; i < redraw_count; i++) {
        Box b = redraw_boxes[i];
        if (centre && in_view(b, cx, cy)) continue;
        int lo_x = world_left > min_x ? world_left : min_x, hi_x = world_left+crop_w < end_x ? world_left+crop_w : end_x;
        int lo_y = world_top > min_y ? world_top : min_y, hi_y = world_top+crop_h < end_y ? world_top+crop_h : end_y;
        if (b.x0 < lo_x) b.x0 = lo_x;
        if (b.y0 < lo_y) b.y0 = lo_y;
        if (b.x1 > hi_x) b.x1 = hi_x;
        if (b.y1 > hi_y) b.y1 = hi_y;
        if (b.x0 >= b.x1 || b.y0 >= b.y1) continue;
        if (b.x1-b.x0 > VIEW_W || b.y1-b.y0 > VIEW_H) return 0;
        left_over[n++] = b;
    }
    while (n) {
        Box v = left_over[0];
        int kept = 0;
        for (int i = 1; i < n; i++) {
            Box b = left_over[i], u = {b.x0 < v.x0 ? b.x0 : v.x0, b.y0 < v.y0 ? b.y0 : v.y0,
                                       b.x1 > v.x1 ? b.x1 : v.x1, b.y1 > v.y1 ? b.y1 : v.y1};
            if (u.x1-u.x0 <= VIEW_W && u.y1-u.y0 <= VIEW_H) v = u;
            else left_over[kept++] = b;
        }
        n = kept;
        int x = min_x + clamp(((v.x0-min_x) & ~15) - EDGE, end_x-min_x-320), y = min_y + clamp((v.y0-min_y) & ~15, end_y-min_y-200);
        render_world_page(cpu, x, y, page, native_sprites, pixels);
        pages++;
        /* (the view's part inside the cache) */
        int from = x > min_x ? x+EDGE : x, wx = from < world_left ? world_left : from, wy = y < world_top ? world_top : y;
        put_page(pixels, x, y, wx, wy, wx-world_left, wy-world_top);
    }
    return 1;
}

/* One pass into what is kept of the area, where X0..X1, Y0..Y1 has a gap (kept_gap). */
static int draw_gap(CPU *cpu, int x0, int y0, int x1, int y1, const int *hole, uint16_t now, int dx, int dy, int page)
{
    static uint8_t pixels[64000];
    int x, y;
    if (!kept_gap(&kept_map, x0, y0, x1, y1, hole, now, dx, dy, &x, &y)) return 0;
    render_world_page(cpu, x, y, page, native_sprites, pixels);
    pages++;
    return 1;
}

/* The strips a step of the camera uncovers, from what is kept; what isn't there yet is drawn first. */
static int kept_strips(CPU *cpu, int left, int top, int dx, int dy, int page)
{
    int right = left+crop_w, bottom = top+crop_h;
    const Box strip[2] = {{dx > 0 ? right-dx : left, top, dx > 0 ? right : left-dx, bottom},
                          {left, dy > 0 ? bottom-dy : top, right, dy > 0 ? bottom : top-dy}};
    for (int i = 0; i < 2; i++) {
        const Box *b = &strip[i];
        if (i ? !dy : !dx) continue;
        /* (only a flip's passes are kept: a tick's strip not there is left to the pages) */
        for (int n = 0; keep_passes && draw_gap(cpu, b->x0, b->y0, b->x1, b->y1, NULL, 0, dx, dy, page); n++) if (n == 12) return 0;
        if (!kept_whole(&kept_map, b->x0, b->y0, b->x1, b->y1)) return 0;
        kept_get(&kept_map, map.world[0], marks[0], WIDE_W, left, top, b->x0, b->y0, b->x1, b->y1);
    }
    return 1;
}

/* The combat log's panel lies in the canvas's lower right corner; in the lower left one while LOG_LEFT (log_aside). */
static volatile int log_left;
static int panel_x(int pw, int left) { return left ? 0 : WIDE_OUTPUT_W - 5*pw; }
static int in_panel(int wx, int wy, int pw, int ph, int left)
{
    int x = panel_x(pw, left);
    return wx >= x && wx < x + 5*pw && wy >= WIDE_OUTPUT_H - 5*ph && wy < WIDE_OUTPUT_H;
}

static int held_map_on(void);
/* How well map spot (X,Y) can be seen with the picture's camera at AT_X, AT_Y: 0 out of the picture, 1 in it but close to
 * its edge or under the interface or the combat log, 2 well. (At the map's own edge the picture can come no nearer.) */
static int spot_seen_with(int at_x, int at_y, int x, int y, int log_left)
{
    enum { IN = 40 };
    int left = crop_origin(at_x-(crop_w-320)/2, min_x, end_x, crop_w), top = crop_origin(at_y-(crop_h-200)/2, min_y, end_y, crop_h);
    int cx = x - left, cy = y - top;
    if (cx < 0 || cy < 0 || cx >= crop_w || cy >= crop_h) return 0;
    if ((cx < IN && left > min_x) || (cy < IN && top > min_y) || (cx >= crop_w-IN && left+crop_w < end_x) ||
        (cy >= crop_h-IN && top+crop_h < end_y)) return 1;
    int wx = zoom_to_canvas(cx, zoom), wy = zoom_to_canvas(cy, zoom), px, py, pw, ph;
    const uint8_t *pic;
    if (panel_picture(200, &pic, &px, &py, &pw, &ph) && in_panel(wx, wy, pw, ph, log_left)) return 1;
    if (wx < UI_LEFT || wy < UI_TOP || wx >= UI_LEFT + 1600 || wy >= UI_TOP + 1000) return 2;
    return map.ui[(wy-UI_TOP)/5*320 + (wx-UI_LEFT)/5] ? 1 : 2;
}
static int spot_seen(int at_x, int at_y, int x, int y) { return spot_seen_with(at_x, at_y, x, y, log_left); }

/* In the map's lower right corner the picture can go no farther, and a whole fight went on under the log (the playtests of
 * 27 December 2026, the Underdark's way in). The log goes to the other side then, for map spot (X,Y), and comes back
 * once the picture is out of that corner. */
static void log_aside(int x, int y)
{
    int at_x, at_y;
    still_place(&still, &at_x, &at_y);
    int right = crop_origin(at_x-(crop_w-320)/2, min_x, end_x, crop_w) + crop_w >= end_x;
    int foot = crop_origin(at_y-(crop_h-200)/2, min_y, end_y, crop_h) + crop_h >= end_y;
    if (!right || !foot) log_left = 0;
    else if (spot_seen_with(at_x, at_y, x, y, !log_left) > spot_seen(at_x, at_y, x, y)) log_left = !log_left;
}

/* Whoever acts or leads: their number, and the middle of their figure on the map. 0: nobody stands on it. */
static int whose_turn(void);
static int actor_spot(CPU *cpu, unsigned *who, int *x, int *y)
{
    Things g = things(cpu);
    *who = whose_turn() & 0xFFFF;
    if (*who >= (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX) || thing_rest(g, *who).how == THING_NOWHERE) return 0;
    ThingPlace p = thing_place(g, *who);
    *x = p.x + p.w/2;
    *y = p.y - (int8_t)mem_read8(cpu, ds, thing_at(g, *who) + (ravager ? 0x0E : 0x0D)) + p.h/2;
    return 1;
}

/* The party put elsewhere in the same area at once (a tunnel's other end, a load): no walk goes so far between two redraws.
 * Such a place is come to as a new area is. */
enum { PLACED_JUMP = 160 };
typedef struct { int known, x, y, turn; } PlacedAt;
static int placed_elsewhere(PlacedAt *was, int turn, int x, int y)
{
    int jump = was->known && was->turn == turn && (abs(x - was->x) > PLACED_JUMP || abs(y - was->y) > PLACED_JUMP);
    *was = (PlacedAt){1, x, y, turn};
    return jump;
}

/* The party asked back into the middle: H, or Center in the game menu. The games centre the view on the leader then, each
 * in its own way, so it is told by the view: the leader in it soon after the key, or a jump to them soon after the menu. */
static uint64_t centre_key;
static int leader_asked(CPU *cpu, int x, int y, int jump)
{
    enum { ASKED_US = 1000000, JUMP_LEAST = 17 };
    uint64_t now = host_us();
    if (now - centre_key > ASKED_US && (jump < JUMP_LEAST || now - wide_menu_seen() > ASKED_US)) return 0;
    unsigned leader = mem_read16(cpu, (uint16_t)(g_game->entry_cs + (ravager ? 0x3C13 : 0x3781)), 0x369);
    if (leader >= (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX)) return 0;
    ThingPlace p = thing_place(things(cpu), leader);
    return p.x >= x && p.x < x + 320 && p.y >= y && p.y < y + 200;
}

/* The picture's camera for a redraw with the game's view at X, Y (wide_still.h). */
static void still_within(void);
enum { ARRIVING_US = 1200000 };         /* (how long after an area's first drawing the game's moves are still the arrival) */
/* The games make DARKRUN.GFF, the game as it runs, anew at each load of a save, and at no other time. The area can be the
 * same one then: Wake came up without the party when the player had moved the picture away first (30 December 2026). */
static int save_loaded;
void wide_file_made(const char *name)
{
    const char *base = name;
    for (const char *c = name; *c; c++) if (*c == '\\' || *c == '/' || *c == ':') base = c + 1;
    if (!strcasecmp(base, "DARKRUN.GFF")) save_loaded = 1;
}
static void place_picture(CPU *cpu, int x, int y, int region, int tick)
{
    static PlacedAt was;
    static uint64_t arriving_till;      /* (a new area: the game draws first, then centres on the party, 0.15 s later in Wake's museum) */
    uint64_t now = host_us();
    unsigned who;
    int at_x, at_y, stands = actor_spot(cpu, &who, &at_x, &at_y);
    int arrived = map.region != region || (save_loaded && !tick);
    if (arrived) save_loaded = 0;
    if (whose_turn() >> 16) was.known = 0;                  /* (a fight's spells may put somebody elsewhere: that is no arrival) */
    else if (stands && placed_elsewhere(&was, whose_turn(), at_x, at_y)) arrived = 1;
    if (arrived) arriving_till = now + ARRIVING_US;
    int moved = x != still.game_x || y != still.game_y;
    if (leader_asked(cpu, x, y, abs(x - still.game_x) + abs(y - still.game_y))) follow_till = now + FOLLOW_US;
    StillWhy why = !still_on || !one_picture || arrived ? STILL_AREA : now < follow_till ? STILL_FOLLOW :
                   now < hand_scrolls_till && abs(x - hand_put_x) <= ROUNDING && abs(y - hand_put_y) <= ROUNDING ? STILL_HELD :
                   held_map_on() || now < hand_scrolls_till ? STILL_HAND :
                   moved && !tick && now < arriving_till ? STILL_AREA : STILL_GAME;
    if (tick && why != STILL_AREA) return;
    if (why == STILL_AREA) log_left = 0;
    if (why == STILL_HAND) still_within();
    if (stats && why == STILL_AREA) fprintf(stderr, "[wide-still] arrived at %d,%d\n", x, y);
    still_next(&still, x, y, why, now, crop_w, crop_h);
    if (why == STILL_GAME && stands) log_aside(at_x, at_y);
}

/* All that stands in the area shades the ground anew. */
static unsigned sun_things;                  /* (THINGS_CHANGED then) */
static void cast_sun(CPU *cpu)
{
    uint64_t from = host_us();
    sun_cast(sun_map, things(cpu), sun);
    sun_things = things_changed;
    if (stats) fprintf(stderr, "[wide-sun] area=%d minute=%d lean=%.2f strength=%d moon=%d us=%llu\n", sun_map->region, sun.minute, sun.lean,
                       sun.strength, sun.moon, (unsigned long long)(host_us()-from));
}

/* The hour's shadows for the area REGION, before it is drawn; 1: they have changed, everywhere or where a gate has opened. */
static int turn_sun(CPU *cpu, int region)
{
    SunMap *was_map = sun_map;
    SunNow was = sun;
    sun_map = soft_on ? rich_sun(region) : NULL;
    sun = sun_map ? sun_now(cpu->mem + SUN_AT) : (SunNow){0};
    if (sun_map != was_map) soft_fall(sun_map ? sun_map->left : soft_whole[ravager != 0]);
    if (sun_map == was_map && sun.on == was.on && sun.lean == was.lean && sun.strength == was.strength && !(sun.on && sun.strength && sun_stale(sun_map, things(cpu)))) return 0;
    if (sun_map && (sun_map != was_map || sun.on != was.on || sun.lean != was.lean || !sun.strength != !was.strength || sun_stale(sun_map, things(cpu)))) cast_sun(cpu);
    return 1;
}

static int draw_world(CPU *cpu, int x, int y, int region, int page, int tick)
{
    /* A new zoom takes effect here, on the guest thread, so the cache, its
     * crop and the insets always agree for the compositor and the mouse. */
    int wanted = SDL_AtomicGet(&zoom_wanted), rezoom = wanted != zoom && !tick;   /* (never a figures tick's) */
    if (rezoom) {
        zoom_tick_failed = 0;
        zoom = wanted;
        crop_w = zoom_crop_w(zoom);
        crop_h = zoom_crop_h(zoom);
    }
    static int seen_x, seen_y;
    int view_moved = x != seen_x || y != seen_y;            /* (the game's view, in the picture or with it) */
    seen_x = x; seen_y = y;
    place_picture(cpu, x, y, region, tick);
    int left = crop_origin(still.x-(crop_w-320)/2, min_x, end_x, crop_w);
    int top = crop_origin(still.y-(crop_h-200)/2, min_y, end_y, crop_h);
    int dx = left-world_left, dy = top-world_top;
    world_left = left;
    world_top = top;
    inset_x = x-left;
    inset_y = y-top;
    int cols = zoom_pages(crop_w, 320), rows = zoom_pages(crop_h, 200);
    /* (Wake of the Ravager draws every page on a flip from 3x in, a tick only
     * those of the figures. Zoomed out, nine pages a flip cost it about 25 ms,
     * so there it draws as Shattered Lands does: the uncovered strip, the
     * pages of figures that moved or changed, and one page in turn every
     * flip, which keeps still figures' poses within nine flips.) */
    int must = turn_sun(cpu, region) || rezoom || !map.ready || map.partial || map.region != region || abs(dx) >= 320 || abs(dy) >= 160;
    int still = one_picture && !must && !dx && !dy && !rim_hz;
    /* (a second of whole maps after a load, a new area or a closed window: the
     * game still loads pictures then, a figure's shadow say, which no figure's
     * entry shows, and each page came right at its turn only) */
    static uint64_t settled_at;
    if (must && (!map.ready || map.partial || map.region != region)) settled_at = host_us() + SETTLE_US;
    int settling = still && !tick && host_us() < settled_at;
    int keeps = kept_map.on && one_picture && !rim_hz;
    int full = must || settling || (ravager && !rim_hz && !tick && cols*rows <= 4 && !still && !keeps);
    thin_poses = ravager && cols*rows > 4;
    if (!full && (dx || dy)) {
        int x0 = dx < 0 ? -dx : 0, n = crop_w - abs(dx);
        int start = dy < 0 ? crop_h-1 : 0, step = dy < 0 ? -1 : 1;
        for (int i = 0, r = start; i < crop_h; i++, r += step) {
            if (r+dy >= 0 && r+dy < crop_h) {
                memmove(map.world[r]+x0, map.world[r+dy]+x0+dx, n);
                memmove(marks[r]+x0, marks[r+dy]+x0+dx, n*sizeof **marks);
            }
        }
    }
    int idle = !full && !dx && !dy && !tick;
    unsigned count = cols*rows, next = count;   /* (none) */
    close_views = still || (keeps && !full);
    if (rim_hz && !full) {
        uint64_t now = host_us();
        int due = now-last_rim_page >= 1000000u/(count*rim_hz);
        next = due ? refresh_quadrant++ % count : count;
        if (due) last_rim_page = now;
    } else if (close_views && !full && !tick) {
        /* (only a turn that is taken moves on to the next page: counted at every
         * flip, a steady rate of flips gave the same few pages every turn) */
        static uint64_t next_turn;
        uint64_t now = host_us();
        if (now >= next_turn) {
            next = refresh_quadrant++ % count;
            next_turn = now + PAGE_TURN_US;
        }
    } else if (idle || (thin_poses && !tick)) next = refresh_quadrant++ % count;
    if (must) forget_figures();
    if (keeps) {
        kept_area(&kept_map, min_x, min_y, end_x, end_y, 1);
        if (must || settling) kept_clear(&kept_map);
    }
    int figures = choose_figure_boxes(cpu, dx || dy || view_moved, tick, x, y);
    if (sun.on && sun.strength && things_changed != sun_things) cast_sun(cpu);      /* (a thing came or went, and what is kept round it is forgotten) */
    int centre = one_picture && (!tick || centre_wanted);
    centre_wanted = 0;
    centre_fresh = centre;
    if (tick && !must && !figures && !centre) {
        static uint64_t next_quiet_check;
        if (check_stale && getenv("DS_WIDE_QUIET_CHECK") && host_us() >= next_quiet_check) {
            next_quiet_check = host_us() + 500000;
            fprintf(stderr, "[wide-quiet] ");
            compare_fresh(cpu, page, 2);
        }
        return 0;
    }
    int kept_strip = keeps && !full && (dx || dy) && kept_strips(cpu, left, top, dx, dy, page);
    int centre_left = 0;   /* (pages over the centre not drawn now) */
    int close = close_views && figures && draw_close_views(cpu, page, centre, x, y);
    for (int row = 0; row < rows; row++) for (int col = 0; col < cols; col++) {
        int px = left + zoom_page_origin(col, cols, crop_w, 320), py = top + zoom_page_origin(row, rows, crop_h, 200);
        int strip = !kept_strip && !rim_hz && ((dx && col == (dx > 0 ? cols-1 : 0)) || (dy && row == (dy > 0 ? rows-1 : 0)));
        int over_centre = px < x+320 && px+320 > x && py < y+200 && py+200 > y;
        centre_left += over_centre;
        if (full || ((idle || rim_hz || thin_poses) && next == (unsigned)(row*cols+col)) ||
            strip ||
            (figures && !close && page_has_figure(px, py, px+320, py+200)))
            { draw_page(cpu, left, top, col, row, page); centre_left -= over_centre; }
    }
    /* (every page over it drawn: the centre is in them, of this same moment) */
    if (centre && centre_left) draw_centre(cpu, x, y, page);
    if (keeps && !full && keep_passes) {        /* (one pass ahead of the camera, at rest one now and then on every side) */
        static uint64_t next_ahead;
        const int window[4] = {left, top, left+crop_w, top+crop_h};
        int still = !dx && !dy;
        if ((!still || host_us() >= next_ahead) &&
            draw_gap(cpu, left - (dx < 0 || still ? KEPT_AHEAD : 0), top - (dy < 0 || still ? KEPT_AHEAD : 0),
                     left+crop_w + (dx > 0 || still ? KEPT_AHEAD : 0), top+crop_h + (dy > 0 || still ? KEPT_AHEAD : 0), window, kept_second(host_us()), dx, dy, page))
            next_ahead = host_us() + 100000;
    }
    if (tick && !pages) return 0;   /* (the moves were beyond the crop) */
    int first = clamp(min_x-left, crop_w), end = clamp(end_x-left, crop_w);
    memset(map.visible, 0, sizeof map.visible);
    for (int r = clamp(min_y-top, crop_h); r < clamp(end_y-top, crop_h); r++)
        memset(map.visible[r]+first, 1, end-first);
    return 1;
}

/* The map is shown in full color: its light is known, and all of it is the passes' own. (With the live page in the middle, as when
 * no pass gets through, the whole map shows the helper's numbers, or the middle stood out.) */
static int exact(void) { return night && hour.on && one_picture && !live_fallback; }

/* Keep the cache in the game's original colours. Remapping after the crop
 * lets a new quarter-hour, room or carrier position affect every tile on
 * the same flip. The Loader publishes these tables behind the NIGHT mark. */
/* Row Y's columns within R of a light at (CX, CY), FROM up to TO. */
static void light_columns(int cx, int cy, int r, int y, int *from, int *to)
{
    int d = abs(y-cy), w = r-d/2;
    if (2*(r-d) < w) w = 2*(r-d);
    *from = clamp(cx-w, crop_w);
    *to = clamp(cx+w+1, crop_w);
}

/* The number the dot at X, Y is shown by: its picture's own from OWN_FIRST on, else the area's (FULL: by daylight, for a row of
 * light_rows; without it the night's nearest of the 256, which has no room for others). */
static inline DotMark dot_number(int x, int y, int full)
{
    if (night && !full) return lit[y][x];
    DotMark mark = marks[y][x];
    if (mark & OWN_NUMBER) return OWN_FIRST + (mark & 255) + (mark & SOFT_ALL);
    int soft = (mark & OWN_AREA) && one_picture && !live_fallback;
    return (soft ? (mark & 255) + (mark & SOFT_ALL) : map.world[y][x]) + (lifted && !(mark & OWN_FIGURE) ? LIFT_FIRST : 0);
}

/* PAL, after it the pictures' own colors, and PAL lifted, both changed as a fade has changed PAL. The game's live page in the
 * map's middle has neither, so then nothing is lifted. */
static const uint32_t *all_colors(const uint32_t *pal, uint32_t *all)
{
    static uint32_t home[256], steady[256];
    int known = own_palette(home, steady);
    memcpy(all, pal, 256*sizeof *all);
    memcpy(all + OWN_FIRST, pal, 256*sizeof *all);
    memcpy(all + LIFT_FIRST, pal, 256*sizeof *all);
    /* (dust's white: as bright as the brightest of the palette is now, so it fades with the rest) */
    unsigned most = 0;
    for (int i = 0; i < 256; i++) for (int at = 0; at < 24; at += 8) if ((pal[i] >> at & 255) > most) most = pal[i] >> at & 255;
    all[SOFT_WHITE] = 0xFF000000 | most*0x010101u;
    lifted = known && ravager && lift_on && one_picture && !live_fallback;
    light_left = 1;
    if (!known) return all;
    OwnFade fade = own_fade(steady, pal);
    if (!fade.plain) light_left = own_fade_left(&fade);
    for (int i = 0; i < 256; i++) all[OWN_FIRST + i] = own_fade_color(&fade, home[i]);
    if (lifted) lift_colors(pal, &fade, all + LIFT_FIRST);
    return all;
}

/* What a light does (light_world's kinds, less one; after the HELPER_KINDS the ones only the picture tells, fire_kind). */
enum { CONTINUAL = 3-1, DARKNESS = 6-1, COOL_TORCH = 7-1, COOL_LANTERN = 8-1, HELPER_KINDS = 8, CAMPFIRE = 8, BONFIRE = 9, KINDS = 10 };

/* What stands in the lights' way (wide_walls.h): the walls and shut doors as the game's map of ways has them now, and the things and people. LIT_LAYER.feet is how far
 * below each dot the foot of what is drawn there is. */
enum { LIGHTS_MAX = 4 + 320, POSTS_MAX = 512 };
static uint8_t lit_feet[WIDE_H][WIDE_W];
static LightLayer lit_layer;
static LightPost posts[POSTS_MAX];
static const LightSight *sights[LIGHTS_MAX];    /* (what each light reaches; NULL: all there is) */
/* Whether a figure shows at row Y, column X of the view: Wake's are marked as they are drawn, and in Shattered Lands the dot is neither the area's ground nor its things. */
static int somebody(int y, int x)
{
    if (ravager) return (marks[y][x] & OWN_FIGURE) != 0;
    int ax = lit_layer.left + x, ay = lit_layer.top + y;
    if ((unsigned)ax >= RICH_W || (unsigned)ay >= RICH_H) return 0;
    const RichDot *dot = &sheet->dot[ay][ax];
    return marks[y][x] & OWN_NUMBER || (map.world[y][x] != dot->number[0] && map.world[y][x] != dot->number[1]);
}
static void stand_figures(CPU *cpu, unsigned helper, int *count)
{
    static uint32_t of[WIDE_H][WIDE_W], round;                  /* (the dots a figure's outline has said this time) */
    Things g = things(cpu);
    DrawList list = draw_list(g);
    round++;
    for (int by_outline = 1; by_outline >= 0; by_outline--) for (unsigned n = 0; n < (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX); n++) {
        unsigned slot, step;
        int fx, fy, mirrored;
        uint64_t key = figure_key(g, helper, n, &slot, &step);
        if (!key) continue;
        ThingPlace p = thing_place(g, n);
        int kept_at = figure_outline(key, p.w, p.h);
        const uint8_t *outline = kept_at < 0 ? NULL : shadows.slot[kept_at];
        for (unsigned e = 0; (e = figure_stands(g, list, n, e, &fx, &fy, &mirrored)) != 0; ) {
            int bottom = fy + (outline ? outline[6] : p.h-1), half = p.w/5 < 4 ? 4 : p.w/5 > 14 ? 14 : p.w/5;
            if (fx + 256 < lit_layer.left || fx > lit_layer.left + crop_w + 256 || bottom + 256 < lit_layer.top || bottom > lit_layer.top + crop_h + 256) continue;
            if (by_outline && *count < POSTS_MAX) posts[(*count)++] = (LightPost){fx + p.w/2, bottom - 2, half, 72, .6f, shadow_cut(kept_at), outline ? (mirrored ? outline[5] - p.w/2 : p.w/2) : 0, mirrored};
            for (int i = 0; by_outline && outline && i < outline[7]; i++) {       /* (the outline has every other row) */
                const uint8_t *run = outline + 8 + 3*i;
                int x = fx + (mirrored ? outline[5] - run[1] - run[2] : run[1]) - lit_layer.left;
                for (int up = run[0]; up <= run[0]+1; up++) {
                    int y = bottom - up - lit_layer.top;
                    if (y < 0 || y >= crop_h) continue;
                    for (int c = clamp(x, crop_w); c < clamp(x + run[2], crop_w); c++)
                        if (somebody(y, c)) { lit_feet[y][c] = (uint8_t)(up+1); of[y][c] = round; }
                }
            }
            if (by_outline) continue;
            /* (a raised arm or a staff's end is not in the outline, and may reach past the picture the place is of) */
            for (int y = clamp(fy - 12 - lit_layer.top, crop_h); y < clamp(bottom+1 - lit_layer.top, crop_h); y++)
                for (int c = clamp(fx - 12 - lit_layer.left, crop_w); c < clamp(fx + p.w + 12 - lit_layer.left, crop_w); c++)
                    if (of[y][c] != round && somebody(y, c) && bottom - lit_layer.top - y < 255) {
                        lit_feet[y][c] = (uint8_t)(bottom - lit_layer.top - y + 1); of[y][c] = round;
                    }
        }
    }
}
static void stand_things(CPU *cpu, int *count)
{
    Things g = things(cpu);
    DrawList list = draw_list(g);
    for (unsigned e = 0; e < list.count && e < 4096 && *count < POSTS_MAX; e++) {
        uint16_t at = (uint16_t)(list.off + e*8);
        int id = (int16_t)mem_read16(cpu, list.seg, at+6);
        unsigned flags = mem_read8(cpu, list.seg, at+5);
        if (flags & 0x10 || id <= -RICH_OBJECTS || (id >= 0 && id >= (ravager ? RAV_THINGS_MAX : SL_THINGS_MAX))) continue;
        int which = id < 0 ? sheet->post_of[-id] : sheet->post_of_picture[thing_picture(g, (unsigned)id)];
        if (!which) continue;
        const RichPost *p = &sheet->post[which-1];
        int x = (int16_t)mem_read16(cpu, list.seg, at) - p->dx + (flags & 0x80 ? p->w - p->x : p->x), y = (int16_t)mem_read16(cpu, list.seg, at+2) - p->dy + p->y;
        if (x + 256 < lit_layer.left || x > lit_layer.left + crop_w + 256 || y + 256 < lit_layer.top || y > lit_layer.top + crop_h + 256) continue;
        int length = 2*p->tall;
        posts[(*count)++] = (LightPost){x, y, p->half, length < 30 ? 30 : length > 130 ? 130 : length, .8f, p->cut, p->x, (flags & 0x80) != 0};
    }
}
/* A shut door (one of the game's things, not in the area's file as the sheet has it) is seen from the front too. SQUARES: the map of ways. */
static void stand_doors(CPU *cpu, const uint8_t *squares)
{
    Things g = things(cpu);
    for (unsigned n = 0; n < (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX); n++) {
        if (thing_rest(g, n).how == THING_NOWHERE) continue;
        ThingPlace p = thing_place(g, n);
        int c = (p.x + p.w/2)/WALLS_SQUARE, r = (p.y + p.h - 1)/WALLS_SQUARE, foot = p.y + p.h, x0 = p.x - lit_layer.left, y0 = p.y - lit_layer.top;
        if (p.h < WALLS_SQUARE || p.x < 0 || p.y < WALLS_SQUARE || c >= WALLS_COLUMNS || r >= WALLS_ROWS) continue;
        if (x0 >= crop_w || y0 >= crop_h || x0 + p.w <= 0 || y0 + p.h <= 0) continue;
        if (!walls_shut(squares, c, r) && !walls_shut(squares, c, r-1)) continue;
        for (int down = 0; down < 4 && walls_shut(squares, c, foot/WALLS_SQUARE); down++) foot = (foot/WALLS_SQUARE+1)*WALLS_SQUARE + 1;
        for (int y = clamp(y0, crop_h); y < clamp(y0 + p.h, crop_h); y++) {
            enum { GAP = 4 };                   /* (a dot of it may have the ground's number: what lies between two that differ is its too) */
            int last = -GAP-1, up = foot - lit_layer.top - y;
            for (int x = clamp(x0, crop_w); up < WALL_OVER && x < clamp(x0 + p.w, crop_w); x++) {
                int ax = lit_layer.left + x, ay = lit_layer.top + y;
                DotMark mark = marks[y][x];
                if ((unsigned)ax >= RICH_W || (unsigned)ay >= RICH_H) continue;
                uint8_t is = (mark & (OWN_AREA | MARK_SHINE)) == OWN_AREA ? (uint8_t)mark : map.world[y][x];
                if (!(mark & OWN_NUMBER) && (is == sheet->dot[ay][ax].number[0] || (sun_map && is == sun_map->ground[ay][ax]))) continue;
                for (int c = x - last <= GAP ? last+1 : x; c <= x; c++) if (!lit_feet[y][c]) lit_feet[y][c] = (uint8_t)up;
                last = x;
            }
        }
    }
}
static int walls_stop(void) { return walls_on && sheet && sheet->has_relief; }
/* Which dots of the map are in the other light than the leader's (OTHER_PLACE): the street's, seen from inside a house, or the houses' from the street. What
 * stands is in the light it stands in; a wall seen from the front, in that of the ground before it, so a house's back wall is as light as its room
 * and its front as dark as the street. FEET: the walls' alone, as LIT_FEET was before the things and people stood in it. */
static uint8_t other_place[WIDE_H][WIDE_W];
static int other_known;
/* (a window in a wall's picture, by the wall's dots over it and under it: how far down the wall's foot is; 0: none) */
static int window_foot(int ax, int ay)
{
    static const int far[3] = {12, 24, 40};
    int foot = 0, over = 0;
    for (int i = 0; i < 3 && !foot; i++) {
        unsigned of = ay + far[i] < RICH_H ? sheet->relief[ay+far[i]][ax].foot : 0;
        if (of & FOOT_FACE && of != WALL_BESIDE) foot = far[i] + (int)(of & ~(unsigned)FOOT_FACE);
    }
    for (int i = 0; i < 3 && foot && !over; i++) {
        unsigned of = ay >= far[i] ? sheet->relief[ay-far[i]][ax].foot : 0;
        over = of & FOOT_FACE && of != WALL_BESIDE && abs((int)(of & ~(unsigned)FOOT_FACE) - far[i] - foot) <= 2;
    }
    return over ? foot : 0;
}
/* The row of the area whose ground gives the light to the dot of its ground or walls at AX, AY. */
static int lit_row(int ax, int ay)
{
    /* (how far before a wall's foot its ground is looked at, how far behind it what a window shows is, and how much higher than its foot
     * the top of a wall that runs down the map is drawn) */
    enum { BEFORE = SUN_SQUARE/2, BEHIND = 3*SUN_SQUARE, RAISED = 3*SUN_SQUARE };
    unsigned of = sheet->relief[ay][ax].foot;
    int at = ay;
    if (of == WALL_BESIDE) at += RAISED;
    else if (of) at += (int)(of & ~(unsigned)FOOT_FACE) + (of & FOOT_FACE ? BEFORE : -1);
    else if (ravager && (of = (unsigned)window_foot(ax, ay)) != 0) at += (int)of - BEHIND;
    return at < 0 ? 0 : at < RICH_H ? at : RICH_H-1;
}
/* ... and whether that is open ground, for the square C, R of the area: worked out when it is first on the map, and again once a door has opened. */
static const uint8_t *open_dots(const uint8_t *squares, int c, int r, int row)
{
    static uint8_t dots[WALLS_ROWS][WALLS_COLUMNS][SUN_SQUARE][SUN_SQUARE], made[WALLS_ROWS][WALLS_COLUMNS];
    static uint8_t open[WALLS_ROWS][WALLS_COLUMNS];
    static const void *by_sun, *by_sheet;
    static int region = -1;
    static unsigned turn;
    if (by_sun != sun_map || by_sheet != sheet || region != sun_map->region || turn != walls_turn()) {
        by_sun = sun_map; by_sheet = sheet; region = sun_map->region; turn = walls_turn();
        memset(made, 0, sizeof made);
        if (ravager) for (int i = 0; i < WALLS_ROWS*WALLS_COLUMNS; i++) open[i/WALLS_COLUMNS][i%WALLS_COLUMNS] = sun_map->sky[i/WALLS_COLUMNS][i%WALLS_COLUMNS] != 0;
        else walls_open(squares, sun_map->sky, open);
    }
    if (!made[r][c]) for (int y = 0; y < SUN_SQUARE; y++) for (int x = 0; x < SUN_SQUARE; x++)
        dots[r][c][y][x] = open[lit_row(c*SUN_SQUARE + x, r*SUN_SQUARE + y)/SUN_SQUARE][c];
    made[r][c] = 1;
    return dots[r][c][row];
}
static void light_places(const uint8_t *squares, const uint8_t feet[WIDE_H][WIDE_W])
{
    int sky = other_hour.on == 1;
    for (int y = 0; y < crop_h; y++) for (int x = 0, to; x < crop_w; x = to) {
        int ax = lit_layer.left + x, ay = lit_layer.top + y;
        uint8_t *out = &other_place[y][x];
        to = x + SUN_SQUARE - (ax & (SUN_SQUARE-1));
        if (to > crop_w) to = crop_w;
        if ((unsigned)ax >= RICH_W || (unsigned)ay >= RICH_H) { memset(out, 0, (size_t)(to-x)); continue; }
        const uint8_t *open = open_dots(squares, ax/SUN_SQUARE, ay/SUN_SQUARE, ay%SUN_SQUARE) + ax%SUN_SQUARE;
        for (int i = 0; i < to-x; i++) out[i] = open[i] == sky;
        if (!memcmp(&lit_feet[y][x], &feet[y][x], (size_t)(to-x))) continue;
        for (int i = x; i < to; i++) if (lit_feet[y][i] != feet[y][i] && lit_feet[y][i] < WALL_OVER)
            other_place[y][i] = (sun_sky(sun_map, lit_layer.left + i, ay + lit_feet[y][i] - 1) != 0) == sky;
    }
    other_known = 1;
}
/* wall_foot of every dot of the view into FEET: a square's are worked out when it is first on the map, and again once a door has opened. */
static void feet_of_walls(uint8_t feet[WIDE_H][WIDE_W])
{
    static uint8_t area[RICH_H][RICH_W], made[WALLS_ROWS][WALLS_COLUMNS];
    static const void *by_sheet;
    static int region = -1;
    static unsigned turn;
    if (by_sheet != sheet || region != sheet->region || turn != walls_turn()) {
        by_sheet = sheet; region = sheet->region; turn = walls_turn();
        memset(made, 0, sizeof made);
    }
    int x0 = -lit_layer.left < 0 ? 0 : -lit_layer.left, x1 = RICH_W - lit_layer.left < crop_w ? RICH_W - lit_layer.left : crop_w;
    for (int y = 0; y < crop_h; y++) {
        int ay = lit_layer.top + y;
        if ((unsigned)ay >= RICH_H || x0 >= x1) { memset(feet[y], 0, (size_t)crop_w); continue; }
        int first = (lit_layer.left+x0)/WALLS_SQUARE, last = (lit_layer.left+x1-1)/WALLS_SQUARE, r = ay/WALLS_SQUARE;
        for (int c = first; c <= last; c++) {
            if (made[r][c]) continue;
            made[r][c] = 1;
            for (int v = r*WALLS_SQUARE; v < (r+1)*WALLS_SQUARE; v++) for (int u = c*WALLS_SQUARE; u < (c+1)*WALLS_SQUARE; u++)
                area[v][u] = (uint8_t)wall_foot(u, v, sheet->relief[v][u].foot);
        }
        memset(feet[y], 0, (size_t)x0);
        memcpy(feet[y]+x0, area[ay] + lit_layer.left+x0, (size_t)(x1-x0));
        memset(feet[y]+x1, 0, (size_t)(crop_w-x1));
    }
}
static void stand_in_light(CPU *cpu, unsigned helper, int left, int top, int found, const int *cx, const int *foot, const int *kind, uint8_t far[][3])
{
    for (int i = 0; i < found; i++) sights[i] = NULL;
    if ((!found && !other_hour.on) || !walls_stop()) return;
    unsigned at = ravager ? 0x538 : 0x556, off = mem_read16(cpu, ds, at), seg = mem_read16(cpu, ds, at+2);
    if (!seg || seg*16u + off + WALLS_ROWS*WALLS_COLUMNS > MEM_SIZE) return;
    static uint8_t wall_feet[WIDE_H][WIDE_W];
    int count = 0;
    lit_layer = (LightLayer){WIDE_W, crop_w, crop_h, left, top, lit_feet[0]};
    walls_now(cpu->mem + seg*16u + off, sheet->slim);
    /* (with no light but the hour's only who stands where is asked) */
    if (!found) { memset(lit_feet, 0, sizeof lit_feet); memset(wall_feet, 0, sizeof wall_feet); }
    else {
        feet_of_walls(wall_feet);
        for (int y = 0; y < crop_h; y++) memcpy(lit_feet[y], wall_feet[y], (size_t)crop_w);
    }
    if (found) stand_things(cpu, &count);
    stand_doors(cpu, cpu->mem + seg*16u + off);
    stand_figures(cpu, helper, &count);
    if (other_hour.on) light_places(cpu->mem + seg*16u + off, wall_feet);
    walls_posts(posts, count);
    for (int i = 0; i < found && i < SIGHTS_MOST; i++)
        if (kind[i] != DARKNESS) sights[i] = walls_sight(left + cx[i], foot[i], (int)((float)far[kind[i]][0]*1.25f*(glow_reach > 1 ? glow_reach : 1)) + 1);
}

/* What each kind of light glows with: S is worked out for the hour's DARK (glow_dark); 0: K has no glow now. */
static float glow_dark(void)
{
    float dark = 1.35f*(1 - (hour.rgb[0] + 2*hour.rgb[1])/3);
    return dark > 1 ? 1 : dark;
}
static int glow_of(int k, float dark, const uint8_t radius[3], GlowSource *s)
{
    static const float flame[3] = {1.f, .56f, .20f}, lantern[3] = {1.f, .70f, .34f}, coin[3] = {.42f, .66f, 1.f};
    int cool = k == CONTINUAL || k == COOL_TORCH || k == COOL_LANTERN;
    if (k == DARKNESS || (cool && !light_cool)) return 0;
    *s = (GlowSource){radius[0]*1.25f*glow_reach, k == 3 ? 12 : 40, .30f*dark*glow_light, .16f*dark*glow_halo, {0, 0, 0}};
    memcpy(s->rgb, cool ? coin : k == 1 ? lantern : flame, sizeof s->rgb);
    return 1;
}

/* The light on every dot in full color: the FOUND lights' soft falls, their glow (the darker the hour, the more of it: none by day), then
 * magical darkness over them; where it meets continual light, both cancel to the hour's own. */
static void shed_lights(int found, const int *cx, const int *cy, const int *kind, uint8_t radius[][3], uint8_t level[][3],
                        const uint8_t *table)
{
    static LightStamp stamps[KINDS];
    static const uint8_t deep[3] = {1, 2, 3};
    int darkness = 0;
    light_cool = memcmp(table, table + 4*256, 256) != 0;        /* (by day the Loader has the coin add nothing) */
    float dark = glow_dark();
    if (glow_on && dark > .02f && found) { memset(glow, 0, sizeof glow); glowing = 1; }
    LightLayer view = {WIDE_W, crop_w, crop_h, lit_layer.left, lit_layer.top, lit_feet[0]};
    for (int i = 0; i < found; i++) {
        int k = kind[i], shift = k == CONTINUAL || k == COOL_TORCH || k == COOL_LANTERN ? LIGHT_STEPS : 1;
        GlowSource s;
        if (k == DARKNESS) { darkness = 1; continue; }
        if (!stamp_fall(&stamps[k], radius[k], level[k])) continue;
        int glows = glowing && glow_of(k, dark, radius[k], &s) && stamp_glow(&stamps[k], &s);
        stamp_put(&view, light[0], sheet && sheet->has_relief ? aim[0] : NULL, glows ? glow[0] : NULL, &stamps[k], cx[i], cy[i], shift, sights[i]);
    }
    if (!darkness) return;
    static LightFall falls[2];                  /* (the dark's, and continual light's) */
    static uint16_t dark_at[WIDE_H][WIDE_W], coins[WIDE_H][WIDE_W];
    memset(dark_at, 0, sizeof dark_at);
    memset(coins, 0, sizeof coins);
    light_fall(&falls[0], radius[DARKNESS], deep);
    light_fall(&falls[1], radius[CONTINUAL], level[CONTINUAL]);
    for (int i = 0; i < found; i++)
        if (kind[i] == DARKNESS || kind[i] == CONTINUAL)
            light_shed(kind[i] == DARKNESS ? dark_at[0] : coins[0], WIDE_W, crop_w, crop_h, &falls[kind[i] == CONTINUAL], cx[i], cy[i], 1);
    for (int y = 0; y < crop_h; y++) for (int x = 0; x < crop_w; x++) {
        if (dark_at[y][x]) light[y][x] = coins[y][x] ? 0 : (uint16_t)(LIGHT_DARK + dark_at[y][x]);
        if (glowing && light[y][x] >= LIGHT_DARK) memset(&glow[y][x], 0, sizeof glow[y][x]);     /* (it lets no light in) */
    }
}

/* RADIUS as the Player's Handbook has it (glow_book, wide_glow.h). The bands inside keep the helper's shares. The Loader reads
 * BOOK_AT for the rules: who stands in a light is then its business by the same reaches (worldlights.py's BOOK). */
static void book_reaches(uint8_t radius[][3])
{
    for (int k = 0; k < KINDS; k++) {
        int was = radius[k][0];
        for (int b = 0; glow_book[k] && was && b < 3; b++) radius[k][b] = (uint8_t)(radius[k][b]*glow_book[k]/was);
    }
}

/* The lit ground throws some light back on what stands beside it: GLOW gets it, in the ground's colors. */
static void throw_back(void)
{
    enum { CELL = 8, W = WIDE_W/CELL + 1, H = WIDE_H/CELL + 1, FAR = 2 };
    static float cell[3][H][W], next[3][H][W];
    if (!glowing || !sheet || !sheet->has_relief) return;
    int w = (crop_w + CELL-1)/CELL, h = (crop_h + CELL-1)/CELL, any = 0;
    memset(cell, 0, sizeof cell);
    for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) for (int i = 0; i < 4; i++) {
        int px = x*CELL + 2 + 4*(i & 1), py = y*CELL + 2 + 2*(i & 2);
        if (px >= crop_w || py >= crop_h || light[py][px] >= LIGHT_DARK) continue;
        int warm = light[py][px]%LIGHT_STEPS, cool = light[py][px]/LIGHT_STEPS;
        if (!(warm | cool)) continue;
        uint32_t c = world_palette[map.world[py][px]];
        any = 1;
        cell[0][y][x] += (float)(c >> 16 & 255)*(float)(warm > cool ? warm : cool*.75f);
        cell[1][y][x] += (float)(c >> 8 & 255)*(warm > cool ? .74f*(float)warm : .9f*(float)cool);
        cell[2][y][x] += (float)(c & 255)*(warm > cool ? .42f*(float)warm : (float)cool);
    }
    if (!any) return;
    for (int k = 0; k < 3; k++) for (int pass = 0; pass < 2; pass++) {
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float s = 0;
            for (int d = -FAR; d <= FAR; d++) s += x+d >= 0 && x+d < w ? cell[k][y][x+d] : 0;
            next[k][y][x] = s;
        }
        for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) {
            float s = 0;
            for (int d = -FAR; d <= FAR; d++) s += y+d >= 0 && y+d < h ? next[k][y+d][x] : 0;
            cell[k][y][x] = s/((2*FAR+1)*(2*FAR+1));
        }
    }
    const float much = .22f/(4*(LIGHT_STEPS-1));
    for (int y = 0; y < crop_h; y++) {
        float fy = ((float)y + .5f)/CELL - .5f;
        if (fy < 0) fy = 0;
        int cy = (int)fy < h-1 ? (int)fy : h > 1 ? h-2 : 0;
        fy -= (float)cy;
        for (int cx = 0; cx < w; cx++) {
            float a[3], b[3], sum = 0;
            int right = cx+1 < w ? cx+1 : cx, x0 = cx*CELL + CELL/2;
            for (int k = 0; k < 3; k++) {
                a[k] = much*(cell[k][cy][cx]*(1-fy) + cell[k][cy+1][cx]*fy);
                b[k] = (much*(cell[k][cy][right]*(1-fy) + cell[k][cy+1][right]*fy) - a[k])/CELL;
                sum += a[k] + b[k]*CELL;
            }
            if (sum < 1) continue;
            for (int x = cx ? x0 : 0; x < x0+CELL && x < crop_w; x++) for (int k = 0; k < 3; k++) {
                float v = a[k] + b[k]*(float)(x-x0);
                if (v > 0) glow_add(&glow[y][x].light[k], (unsigned)v);
            }
        }
    }
}

/* What shed_night found, for the tilted view (wide_hd2d.h): the same lights, which it sheds in its own way. */
static HdLight tilt_light[LIGHTS_MAX];
static int tilt_lights;
static uint8_t tilt_doors[WALLS_ROWS*WALLS_COLUMNS];
static void tilt_lit(CPU *cpu, int left, int top, int found, const int *cx, const int *cy, const int *foot, const int *wide, const int *kind, uint8_t radius[][3], uint8_t level[][3], const uint8_t *table)
{
    static const float flame[3] = {1.f, .56f, .20f}, lantern[3] = {1.f, .70f, .34f}, coin[3] = {.42f, .66f, 1.f};
    static const uint8_t deep[3] = {1, 2, 3};
    float dark = 1.35f*(1 - (hour.rgb[0] + 2*hour.rgb[1])/3);
    int adds = memcmp(table, table + 4*256, 256) != 0;
    if (!glow_on || dark < 0) dark = 0;
    if (dark > 1) dark = 1;
    tilt_lights = 0;
    for (int i = 0; i < found; i++) {
        int k = kind[i], cool = k == CONTINUAL || k == COOL_TORCH || k == COOL_LANTERN;
        if (cool && !adds) continue;
        HdLight *l = &tilt_light[tilt_lights++];
        *l = (HdLight){.x = (float)(left + cx[i]), .y = (float)(top + cy[i]), .foot = (float)foot[i], .wide = wide[i], .kind = k, .cool = cool, .dark = k == DARKNESS,
                       .glow = k == DARKNESS ? 0 : radius[k][0]*1.25f*glow_reach, .light = .30f*dark*glow_light, .halo = .16f*dark*glow_halo};
        memcpy(l->radius, radius[k], 3); memcpy(l->level, k == DARKNESS ? deep : level[k], 3);
        memcpy(l->rgb, cool ? coin : k == 1 ? lantern : flame, sizeof l->rgb);
    }
}
/* The squares that stop a light: the walls and the shut doors, as the flat map has them (walls_now). */
static void tilt_stops(CPU *cpu, Things g)
{
    memset(tilt_doors, 0, sizeof tilt_doors);
    unsigned at = ravager ? 0x538 : 0x556, off = mem_read16(cpu, ds, at), seg = mem_read16(cpu, ds, at+2);
    if (!walls_stop() || !seg || seg*16u + off + WALLS_ROWS*WALLS_COLUMNS > MEM_SIZE) return;
    const uint8_t *squares = cpu->mem + seg*16u + off;
    for (int i = 0; i < WALLS_ROWS*WALLS_COLUMNS; i++) if ((squares[i] & WALLS_SHUT) == WALLS_SHUT && !sheet->slim[i]) tilt_doors[i] = 2;
    for (unsigned n = 0; n < (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX); n++) {
        if (thing_rest(g, n).how == THING_NOWHERE) continue;
        ThingPlace p = thing_place(g, n);
        int r = (p.y + p.h - 1)/WALLS_SQUARE, c0 = (p.x + 4)/WALLS_SQUARE, c1 = (p.x + p.w - 5)/WALLS_SQUARE;
        if (p.h < WALLS_SQUARE || p.x < 0 || p.y < WALLS_SQUARE || r >= WALLS_ROWS || c1 >= WALLS_COLUMNS) continue;
        for (int up = 0; up < 2; up++) for (int c = c0; c <= c1; c++) {
            uint8_t *is = &tilt_doors[(r-up)*WALLS_COLUMNS + c];
            if (!*is) continue;
            *is = 1;
        }
    }
}

static void shed_night(CPU *cpu, int left, int top)
{
    tilt_lights = 0;
    glowing = 0;
    night = 0;
    hour.on = other_hour.on = 0;
    unsigned hdr = g_game->tsr_code;
    if (!hdr || !(ravager ? mem_read8(cpu, ds, 0x29EA) : mem_read16(cpu, ds, 0x2F44))) return;
    if (ravager && memcmp(cpu->mem + hdr*16u, "DSCLOGR1", 8)) return;
    unsigned at = mem_read16(cpu, hdr, 1834)*16u + mem_read16(cpu, hdr, ravager ? 2138 : 1901);
    if (at < 10 || at + 257 > MEM_SIZE || !cpu->mem[at] ||
        memcmp(cpu->mem + at - 5, "NIGHT", 5)) return;
    const uint8_t *table = cpu->mem + at + 1;
    night = 1;
    for (int y = 0; y < crop_h; y++)
        for (int x = 0; x < crop_w; x++) lit[y][x] = table[map.world[y][x]];
    if (light_on) hour = light_record(cpu->mem + LIGHT_RECORD_AT);
    if (hour.on && sun_map) other_hour = light_record_of(cpu->mem + OTHER_RECORD_AT, "LIT2");
    memset(light, 0, sizeof light);
    memset(aim, 0, sizeof aim);
    for (int b = 0; b < NIGHT_BANDS; b++) memcpy(night_bands[b], at + 1541 <= MEM_SIZE ? table + 256*b : table, 256);
    if (at + 1541 > MEM_SIZE || memcmp(cpu->mem + at-10, "LIGHT", 5)) return;
    /* After the tables: the party's four lights (1 torch, 2 lantern, 3 the
     * coin and other continual light, 6 continual darkness, 7 and 8 the
     * coin's blue-white as small as a torch's and a lantern's), then WLD1,
     * WORLD_ON and the map things' profiles (a kind 1-8 and the flame's depth
     * below the picture's top, a thing), then the helpers' radii and tables
     * (light_sizes.inc's LIGHT_SIZE_TABLES: 15 and 15), then DARK and the
     * dark's three radii, COOL (a helper that has kinds 7 and 8), the dark's
     * three tables from the ninth on. A profile's kind has three marks in its top
     * bits, not for drawing (LIT_BITS there): the thing stands in a light, or in
     * magical darkness, or sees by night. */
    enum { LIGHT_MARKS = 0xE0 };
    enum { DARK_PAGE = 9 };
    const uint8_t *equipment = table + 1536;
    const uint8_t *world = equipment + 4, *profiles = world + 5, *sizes = profiles + 640;
    int world_on = at + 1541 + 5 + 640 + 30 <= MEM_SIZE && !memcmp(world, "WLD1", 4) && world[4];
    /* (a helper of before 2026-12-08 had other words past the profiles: its
     * own sizes, the right way round; the torch's and the coin's had been
     * swapped here) */
    static const uint8_t before[30] = {20,13,6, 29,19,9, 40,28,15, 10,6,2, 14,9,4,
                                       1,2,3, 1,2,2, 1,4,5, 1,1,2, 1,1,2};
    uint8_t radius[KINDS][3], level[KINDS][3];
    int ours = at + 1541 + 5 + 640 + 30 <= MEM_SIZE && !memcmp(world, "WLD1", 4);
    for (int k = 0; k < 15 && ours; k++)
        ours = sizes[k] && sizes[k] <= 80 && (k % 3 == 0 || sizes[k] < sizes[k-1]) && sizes[15+k] && sizes[15+k] <= 5;
    for (int k = 0; k < 15; k++) {
        radius[k/3][k%3] = ours ? sizes[k] : before[k];
        level[k/3][k%3] = ours ? sizes[15+k] : before[15+k];
    }
    const uint8_t *dark = sizes + 30;
    int has_dark = at + 1 + (DARK_PAGE+3)*256 <= MEM_SIZE && !memcmp(world, "WLD1", 4) && !memcmp(dark, "DARK", 4);
    memcpy(radius[DARKNESS], has_dark ? dark + 4 : before, 3);
    int kinds = !has_dark ? 5 : memcmp(dark + 7, "COOL", 4) ? DARKNESS+1 : HELPER_KINDS;
    memcpy(radius[COOL_TORCH], radius[0], 3);
    memcpy(radius[COOL_LANTERN], radius[1], 3);
    memcpy(level[COOL_TORCH], level[CONTINUAL], 3);
    memcpy(level[COOL_LANTERN], level[CONTINUAL], 3);
    for (int k = CAMPFIRE; k <= BONFIRE; k++) { memcpy(radius[k], radius[0], 3); memcpy(level[k], level[0], 3); }
    uint8_t far[KINDS][3];
    int book = hour.on && glow_on;
    memcpy(far, radius, sizeof far);
    if (book) book_reaches(far);
    memcpy(g_cpu->mem + BOOK_AT, book ? "BOOK" : "\0\0\0", 4);
    memcpy(g_cpu->mem + WALLS_AT, book && walls_stop() ? "WALL" : "\0\0\0", 4);
    if (!(equipment[0] | equipment[1] | equipment[2] | equipment[3]) && !world_on) return;
    /* Same draw list, centre, inclusive row spans and ordering as DSCLOG's
     * carrier_light.inc. Reapply each band to the original colour. The map's
     * own lights (WORLD_COLLECT's) come from every thing with a profile, not
     * the draw list alone: the wide view shows more than the game's view. */
    static int cx[LIGHTS_MAX], cy[LIGHTS_MAX], kind[LIGHTS_MAX], foot[LIGHTS_MAX], wide[LIGHTS_MAX];     /* (FOOT: where it stands on the ground, a row of the area) */
    int found = 0, seen = 0;
    DrawList list = draw_list(things(cpu));
    unsigned off = list.off, seg = list.seg, count = list.count;
    for (unsigned n = 0; n < (ravager ? 4 : count) && found < 4; n++) {
        unsigned i = ravager ? mem_read16(cpu, ds, 0x67BC + n*0x25) : n;
        if (i >= count) continue;
        uint16_t record = off + i*8;
        unsigned id = mem_read16(cpu, seg, record+6);
        if (id >= 4 || (seen & (1<<id)) || !equipment[id] ||
            (equipment[id] > 3 && (equipment[id] <= DARKNESS || equipment[id] > kinds))) continue;
        if (ravager && id != n) continue;
        seen |= 1<<id;
        kind[found] = equipment[id]-1;
        wide[found] = 16;
        cx[found] = (int16_t)mem_read16(cpu, seg, record) - left;
        foot[found] = (int16_t)mem_read16(cpu, seg, record+2);
        cy[found++] = (int16_t)mem_read16(cpu, seg, record+2) - top - 8;
    }
    for (unsigned t = 0; world_on && t < 320; t++) {
        unsigned k = profiles[2*t] & ~LIGHT_MARKS;
        if (!k || k > (unsigned)kinds) continue;
        unsigned at_thing = thing_at(things(cpu), t);
        if (ravager && mem_read8(cpu, ds, at_thing) == 0xFF) continue;
        int width = mem_read8(cpu, ds, at_thing + (ravager ? 0x13 : 0x12));
        int lift = (int8_t)mem_read8(cpu, ds, at_thing + (ravager ? 0x0E : 0x0D));
        int x = (int16_t)mem_read16(cpu, ds, at_thing+3) + width/2 - left;
        int y = (int16_t)mem_read16(cpu, ds, at_thing+5) + profiles[2*t+1] - lift - top;
        if (book) k = fire_kind(k, mem_read16(cpu, ds, at_thing + (ravager ? 0x19 : 0x18)), ravager);
        int r = far[k-1][0];
        if (x < -r || y < -r || x >= crop_w+r || y >= crop_h+r) continue;
        kind[found] = k-1;
        wide[found] = width;
        cx[found] = x;
        foot[found] = y + top;
        int stands = (int16_t)mem_read16(cpu, ds, at_thing+5) + mem_read8(cpu, ds, at_thing + (ravager ? 0x14 : 0x13)) - 1;
        if (stands > foot[found]) foot[found] = stands;
        cy[found++] = y;
    }
    if (hour.on) {
        stand_in_light(cpu, hdr, left, top, found, cx, foot, kind, far);
        shed_lights(found, cx, cy, kind, far, level, table);
        tilt_lit(cpu, left, top, found, cx, cy, foot, wide, kind, far, level, table);
        throw_back();
    }
    int darkness = 0;
    for (int b = 0; b < 3; b++) for (int i = 0; i < found; i++) {
        if (kind[i] == DARKNESS) { darkness = 1; continue; }
        int r = radius[kind[i]][b];
        const uint8_t *band = table + 256*level[kind[i]][b];
        for (int y = clamp(cy[i]-r+1, crop_h); y < clamp(cy[i]+r, crop_h); y++) {
            int from, to;
            light_columns(cx[i], cy[i], r, y, &from, &to);
            for (int x = from; x < to; x++) lit[y][x] = band[map.world[y][x]];
        }
    }
    /* Magical darkness over every light (DSCLOG's DARK_ROW): where it meets
     * continual light, both cancel to the hour's own light. */
    for (int y = 0; darkness && y < crop_h; y++) {
        uint8_t continual[WIDE_W] = {0};
        for (int i = 0; i < found; i++) {
            int r = radius[CONTINUAL][0], from, to;
            if (kind[i] != CONTINUAL || abs(y-cy[i]) >= r) continue;
            light_columns(cx[i], cy[i], r, y, &from, &to);
            if (to > from) memset(continual + from, 1, to - from);
        }
        for (int b = 0; b < 3; b++) for (int i = 0; i < found; i++) {
            int r = radius[DARKNESS][b], from, to;
            if (kind[i] != DARKNESS || abs(y-cy[i]) >= r) continue;
            light_columns(cx[i], cy[i], r, y, &from, &to);
            for (int x = from; x < to; x++)
                lit[y][x] = table[256*(continual[x] ? 0 : DARK_PAGE+b) + map.world[y][x]];
        }
    }
}

static void light_world(CPU *cpu, int left, int top)
{
    other_known = 0;
    shed_night(cpu, left, top);
    if (!other_hour.on) return;
    if (!other_known) stand_in_light(cpu, g_game->tsr_code, left, top, 0, NULL, NULL, NULL, NULL);      /* (no light burns here) */
    if (!other_known) { other_hour.on = 0; return; }
    for (int y = 0; y < crop_h; y++) for (int x = 0; x < crop_w; x++) if (other_place[y][x]) light[y][x] |= LIGHT_OTHER;
}

/* Only the game thread touches the unfinished stroke. The game sets the
 * destination eight bytes before the position it records on return. */
static WidePointer stroke, completed;
static int capturing;
static WidePointer cine, cine_draw;
static enum { CINE_IDLE, CINE_DRAW, CINE_ERASE } cine_op;

/* The helper saves the background and later restores pixels of the
 * matching colour. Both writes stay off the clean display page. */
void wide_cine_pointer(CPU *cpu, uint16_t pos)
{
    if (pos) {
        cine_op = pos == 0xffff ? CINE_ERASE : CINE_DRAW;
        if (cine_op == CINE_DRAW) {
            memset(&cine_draw, 0, sizeof cine_draw);
            cine_draw.at_x = cine_draw.tip_x = mem_read16(cpu, g_game->tsr_code, pos);
            cine_draw.at_y = cine_draw.tip_y = mem_read16(cpu, g_game->tsr_code, pos+2);
        }
        vga_tag(1);
    } else {
        vga_tag(0);
        if (cine_op == CINE_DRAW) wide_pointer_finish(&cine, &cine_draw);
        cine.seen = cine_op == CINE_DRAW && cine.have_shape;
        cine_op = CINE_IDLE;
    }
}

/* (in the 4:3 view too, where the game goes on drawing its pointer itself: the shape is for the Loader's pages) */
void wide_pointer_tag(int on)
{
    if (cine_op || !ds) return;
    capturing = on;
    if (on) {
        memset(&stroke, 0, sizeof stroke);
        stroke.at_x = (int16_t)mem_read16(g_cpu, ds, pointer_pos-8);
        stroke.at_y = (int16_t)mem_read16(g_cpu, ds, pointer_pos-6);
        stroke.tip_x = (int16_t)mem_read16(g_cpu, ds, pointer_pos-12);
        stroke.tip_y = (int16_t)mem_read16(g_cpu, ds, pointer_pos-10);
        stroke.mode = mem_read16(g_cpu, ds, ravager ? 0x1440 : 0x11B8);
        /* The sprite handle and frame are the arguments to the games'
         * width and height calls, including carried items and spells. */
        stroke.kind = mem_read16(g_cpu, ds, pointer_pos+0x28);
        stroke.sprite = mem_read32(g_cpu, ds, pointer_pos+0x30);
    } else wide_pointer_finish(&completed, &stroke);
}

int wide_pointer_pixel(unsigned address, unsigned plane, uint8_t colour)
{
    if (cine_op == CINE_ERASE) return 1;
    if (cine_op == CINE_DRAW) return wide_pointer_write(&cine_draw, address, plane, colour);
    return capturing && wide_pointer_write(&stroke, address, plane, colour) && lock;
}

void wide_pointer_painted(unsigned address, unsigned plane, uint8_t number, uint16_t ink)
{
    if (cine_op == CINE_DRAW) wide_pointer_paint(&cine_draw, address, plane, number, ink);
    else if (!cine_op && capturing) wide_pointer_paint(&stroke, address, plane, number, ink);
}

/* The word where the game menu's click search leaves the number of a button of the mod's (its gamepatch.big_menu), as
 * the mod's helper does for a page's key on the map (J, C, O, K), until the Loader has seen it: 8001h the Journal, 8002h the calendar,
 * 8004h the world map, 8005h the keys. 8003h, the combat log, opens no page. Gives that number, 0 for none. */
int wide_page_clicked(void)
{
    if (!ds || !g_cpu || !g_game->tsr_cs) return 0;
    unsigned button = mem_read16(g_cpu, ds, ravager ? 0x1F7E : 0x1CF3);
    return button >= 0x8001 && button <= 0x8005 && button != 0x8003 ? (int)button : 0;
}

int wide_map_up(void) { return ds && g_cpu && mem_read16(g_cpu, ds, screen_offset) == 1; }

enum { AREAS_MOST = 8 };     /* (the lasting spells' areas publish_eased looks for: more are eased as before) */

/* The display thread reads this copy under the wide lock. It never walks
 * the VGA planes while the game is updating them. */
static struct {
    uint8_t pixels[64000], tags[64000], panel[64000];
    uint32_t palette[256];
    int screen, region, camera_x, camera_y, pw, ph, log_left;
    PanelColors log_colors;      /* (its numbers' colors: panel_colors.h) */
    WidePointer pointer;
    FightTexts texts;            /* the names floating over figures (fight_text.c) */
    struct { Box box; uint16_t ms; } eased[RAV_THINGS_MAX+AREAS_MOST];     /* (0 ms: a figure on its way or a spell's area, whose dots change at once) */
    int eased_count;
    int shake_x, shake_y;        /* (a scene on the map: the game's dots the window is moved by) */
} picture;

/* The lasting spells' areas (a storm, a cloud, a wall): each thing the games draw as many copies, with the box round them
 * all. Their drops and bolts are there at once and gone at once, over a breathing figure too: eased, a bolt was gray and
 * lingered from the figure's box down. */
static void publish_areas(CPU *cpu)
{
    enum { COPY = 0x20 };
    struct { unsigned thing; Box box; } area[AREAS_MOST];
    int areas = 0;
    DrawList list = draw_list(things(cpu));
    for (unsigned i = 0; list.seg && i < list.count; i++) {
        unsigned at = list.off + 8*i, n = mem_read16(cpu, list.seg, at+6);
        if (!(mem_read8(cpu, list.seg, at+5) & COPY) || n >= RAV_THINGS_MAX) continue;
        ThingPlace p = thing_place(things(cpu), n);
        int x = (int16_t)mem_read16(cpu, list.seg, at), y = (int16_t)mem_read16(cpu, list.seg, at+2);
        Box b = {x-p.w, y-p.h, x+p.w, y+p.h};
        int k = 0;
        while (k < areas && area[k].thing != n) k++;
        if (k == AREAS_MOST) continue;
        if (k == areas) { area[areas].thing = n; area[areas++].box = b; continue; }
        if (b.x0 < area[k].box.x0) area[k].box.x0 = b.x0;
        if (b.y0 < area[k].box.y0) area[k].box.y0 = b.y0;
        if (b.x1 > area[k].box.x1) area[k].box.x1 = b.x1;
        if (b.y1 > area[k].box.y1) area[k].box.y1 = b.y1;
    }
    for (int k = 0; k < areas; k++) {
        picture.eased[picture.eased_count].box = area[k].box;
        picture.eased[picture.eased_count++].ms = 0;
    }
}

/* The figures that move while they stand, for the window (wide_ease.h): where each may change the map, and how long
 * its step lasts; after them those on their way, who may pass before them. (There is room round the frame: the last one may
 * have been wider or taller, as a wing beat's are, and the shadow falls to the right and down.) A figure that comes to rest
 * or turns takes its new stance at once, never through a mix of two: for TURN_US, by when the map shows it. */
enum { TURN_US = 300000 };
/* ... and where each has been on its way, the last TURN_US and up to as long before: the place it left lies in the room
 * round a standing one, and what it left there would fade like a ghost of it. */
static Box box_round(Box a, Box b)
{
    if (a.x0 >= a.x1) return b;
    if (b.x0 >= b.x1) return a;
    return (Box){a.x0 < b.x0 ? a.x0 : b.x0, a.y0 < b.y0 ? a.y0 : b.y0, a.x1 > b.x1 ? a.x1 : b.x1, a.y1 > b.y1 ? a.y1 : b.y1};
}
static Box way_of(unsigned n, Box at, uint64_t now)
{
    static struct { Box lately, before; uint64_t since; } ways[RAV_THINGS_MAX];
    if (now - ways[n].since >= TURN_US) {
        ways[n].before = now - ways[n].since < 2*TURN_US ? ways[n].lately : (Box){0};
        ways[n].lately = (Box){0};
        ways[n].since = now;
    }
    ways[n].lately = box_round(ways[n].lately, at);
    return box_round(ways[n].before, ways[n].lately);
}
static void publish_eased(CPU *cpu)
{
    static struct { unsigned stance; uint64_t since; } stood[RAV_THINGS_MAX];
    picture.eased_count = 0;
    if (!ease_on || picture.screen != 1) return;
    uint64_t now = host_us();
    for (int busy = 0; busy < 2; busy++) for (unsigned n = 0; n < RAV_THINGS_MAX; n++) {
        ThingRest rest = thing_rest(things(cpu), n);
        if (!busy && (rest.how != THING_IDLE || rest.stance != stood[n].stance)) {
            stood[n].stance = rest.how == THING_IDLE ? rest.stance : 0;
            stood[n].since = now;
        }
        int glides = rest.how == THING_IDLE && now - stood[n].since >= TURN_US;
        if (busy ? glides || (rest.how != THING_BUSY && rest.how != THING_IDLE) : !glides) continue;
        ThingPlace p = thing_place(things(cpu), n);
        int left = sun_reach(-1), right = sun_reach(1) > p.h ? sun_reach(1) : p.h;
        picture.eased[picture.eased_count].box = busy ? way_of(n, (Box){p.x-left, p.y, p.x+p.w+right, p.y+p.h*3/2}, now)
                                                      : (Box){p.x-(left > p.w/2 ? left : p.w/2), p.y-p.h/2, p.x+p.w+right, p.y+p.h*3/2};
        picture.eased[picture.eased_count++].ms = busy ? 0 : rest.ms < EASE_LEAST_MS ? EASE_LEAST_MS :
                                                  rest.ms > EASE_MOST_MS ? EASE_MOST_MS : rest.ms;
    }
    publish_areas(cpu);
}

static int fight_on(void)
{
    return mem_read16(g_cpu, (uint16_t)(ds - (ravager ? 0x47E0 - 0x3C10 : 0x4356 - 0x377E)), 0x19) != 0;
}

/* The map's colours through the game's fades (wide_fade.h). A rest that ends at another hour comes back in the light it
 * began in, and the hour's own came with the next picture: a third of a second of daylight in the night. So the map
 * stays dark till it is drawn again (or HOLD_US), and rises then as the game's does. The page the game leaves up once the
 * map is gone keeps to the map's fade (Shattered Lands, after a defeat: dots of the figures stood on it in full colour). */
enum { HOLD_US = 600000, RISE_US = 200000 };
static uint64_t lit_drawn;          /* when the map's light was last worked out */
static void fade_map(uint64_t now)
{
    static WideFade fade;
    static uint64_t left_dark, rises;
    static int was_dark, stays_faded;
    int came = was_dark;
    was_dark = 0;
    const int first = ravager ? 16 : 1;
    if (picture.screen != 1) {
        left_dark = 0;
        WideFade end = fade;                                    /* (FADE itself waits for the map to come back) */
        if (stays_faded) wide_fade(&end, picture.palette, first);
        stays_faded = stays_faded && end.on;
        return;
    }
    wide_fade(&fade, picture.palette, first);
    stays_faded = fade.on;
    if (fade.dark) { was_dark = night; left_dark = 0; return; }
    if (came && fade.on) { left_dark = now; rises = 0; }
    if (!left_dark) return;
    if (!rises && (lit_drawn > left_dark || now - left_dark > HOLD_US)) rises = now;
    if (rises && now - rises >= RISE_US) { left_dark = 0; return; }
    wide_fade_cap(picture.palette, rises ? (int)(255*(now - rises)/RISE_US) : 0);
}

/* The shade under Wake's figures as the party enters an area. DSCLOG2 mixes it through a table made from the palette, at the
 * area's first drawing (DARK_CHECK), and looks at the palette again only a second later. Here the loading picture's palette
 * is often still in at that drawing, and that second's shade was bright green (the playtest of 2026-12-27). So a palette that
 * changes in an area's first seconds has the helper make the table anew at once. SHADE_WAITS: till it has, and the view has
 * been drawn with it. */
enum { SHADE_NEW_US = 4000000 };
static int shade_waits;
static void shade_new_area(CPU *cpu)
{
    static const uint8_t code[] = { 0x2E,0x3B,0x16,0,0, 0x74,0x0B, 0x2E,0x89,0x16,0,0, 0x2E,0xC6,0x06,0,0,0 };
    static uint8_t *ready;
    static uint32_t seen[256];
    static uint64_t entered;
    static int region = -1, looked;
    if (!ravager || !g_game->tsr_code || picture.screen != 1) { region = -1; shade_waits = 0; return; }
    if (!looked) {
        looked = 1;
        uint8_t *from = cpu->mem + g_game->tsr_code*16u;
        for (unsigned i = 0, k; !memcmp(from, "DSCLOGR1", 8) && i + sizeof code < 0xFFF0 && !ready; i++) {
            for (k = 0; k < sizeof code && (from[i+k] == code[k] || k == 3 || k == 4 || k == 10 || k == 11 || k == 15 || k == 16); k++) {}
            if (k == sizeof code && from[i+3] == from[i+10] && from[i+4] == from[i+11]) ready = from + (from[i+15] | from[i+16] << 8);
        }
        trace("[wide] the helper's shade table: %s\n", ready ? "found" : "not found");
    }
    if (!ready) return;
    uint64_t now = host_us();
    if (region != picture.region) { region = picture.region; entered = now; memset(seen, 0, sizeof seen); }
    if (now - entered < SHADE_NEW_US && memcmp(seen + 32, picture.palette + 32, sizeof seen - 32*sizeof *seen)) {
        memcpy(seen, picture.palette, sizeof seen);
        *ready = 0;
        shade_waits = 1;
    } else if (shade_waits == 1 && *ready) shade_waits = 2;     /* (the next flip draws with it) */
}

/* Wake of the Ravager's films are no frames of the games' drawing: a new picture is laid on the last a piece at a time. So the whole screen is
 * looked up as one frame each time it has changed, and a picture half laid keeps the colors of the dots that are the same. */
static void film_inks(const uint8_t *pixels, uint16_t *inks)
{
    static uint8_t was[64000];
    static uint16_t was_inks[64000];
    if (!paints_known(ravager, NULL)) { memset(inks, 0, 64000*sizeof *inks); return; }
    if (memcmp(was, pixels, sizeof was)) {
        memset(inks, 0, 64000*sizeof *inks);
        if (!paints_ink(pixels, 320, 200, inks)) for (int i = 0; i < 64000; i++) if (pixels[i] == was[i]) inks[i] = was_inks[i];
        memcpy(was, pixels, sizeof was);
        memcpy(was_inks, inks, sizeof was_inks);
    }
    memcpy(inks, was_inks, sizeof was_inks);
}

static void publish_picture(CPU *cpu)
{
    if (capturing || cine_op) return;
    wide_vga_steady(scene_on_map());
    wide_vga_pan(!scene_on_map() && (!map.ready || map_scene == SCENE_WHOLE));
    picture.shake_x = picture.shake_y = 0;
    if (map_scene == SCENE_ON_MAP) wide_vga_shaken(&picture.shake_x, &picture.shake_y);
    wide_vga_live(picture.pixels, picture.tags);
    {
        static uint16_t inks[64000];
        if (wide_vga_film()) film_inks(picture.pixels, inks);
        else { wide_vga_live_inks(inks); paints_scene(picture.pixels, inks); }
        own_shown(picture.pixels, inks, 1);
    }
    wide_creation_published(cpu);
    wide_vga_palette(picture.palette);
    picture.screen = wide_screen_word(cpu, ds, ravager, mem_read16(cpu, ds, screen_offset));
    if (scene_on_map()) picture.screen = 1;
    fade_map(host_us());
    picture.region = mem_read16(cpu, ds, region_offset);
    shade_new_area(cpu);
    picture.camera_x = (int16_t)mem_read16(cpu, ds, camera);
    picture.camera_y = (int16_t)mem_read16(cpu, ds, camera+2);
    publish_eased(cpu);
    picture.pointer = completed;
    picture.pointer.seen = completed.have_shape && !mem_read16(cpu, ds, ravager ? 0x332C : 0x3C46)
                           && mem_read16(cpu, ds, pointer_pos+0x40) != 0xffff;
    /* A tick can fall between the helper's erase and redraw. Keep the
     * last shape through the same short hide as the game's pointer. */
    if (cine.seen || !completed.have_shape) picture.pointer = cine;
    const uint8_t *pic;
    int x, y;
    picture.pw = picture.ph = 0;
    picture.log_left = log_left;
    if (panel_picture(200, &pic, &x, &y, &picture.pw, &picture.ph)) {
        memcpy(picture.panel, pic, picture.pw * picture.ph);
        panel_colors(&picture.log_colors);
    }
    /* (under a window none is read: a cure's, cast from the USE screen, waits in its slot for the map) */
    if (picture.screen == 1) fight_text_read(cpu, things(cpu), fight_on(), &picture.texts);
    else memset(&picture.texts, 0, sizeof picture.texts);
}

static void draw_ui(CPU *cpu, int x, int y, int page)
{
    start_pass(cpu, x, y);
    wide_vga_mark(1);
    push16(&guest, 1);
    call_view(icons, 1);
    wide_vga_mask(page, box);        /* (the icons, till the box is in) */
    push32(&guest, 1);
    call_view(status, 2);
    wide_vga_mask(page, map.ui);
    for (int i = 0; i < 64000; i++) box[i] = map.ui[i] && !box[i];
    wide_vga_page(page, map.ui_colour);
}

static void check_composite(int source_differences, const uint32_t *native, const uint32_t *palette,
                            const uint8_t *source, const uint8_t *pointer);

/* DS_WIDE_CHECK_STALE (a test's): after each redraw, the whole crop drawn
 * afresh and compared with the cache outside the live centre; the cache is
 * put back, so the run plays as without the check. */
static void compare_fresh(CPU *cpu, int page, int tick)
{
    static uint8_t kept[sizeof map.world];
    static DotMark kept_marks[WIDE_H][WIDE_W];
    memcpy(kept, map.world, sizeof kept);
    memcpy(kept_marks, marks, sizeof marks);
    int kept_pages = pages;
    /* (each view without its first columns, which the games draw wrong: by as many as that takes) */
    static uint8_t pixels[64000];
    int keeping = keep_passes;
    keep_passes = 0;
    for (int at_y = world_top; at_y < world_top+crop_h; at_y += 200) for (int at_x = world_left; at_x < world_left+crop_w; at_x += 304) {
        int x = min_x + clamp(at_x-16-min_x, end_x-min_x-320), y = min_y + clamp(at_y-min_y, end_y-min_y-200);
        render_world_page(cpu, x, y, page, native_sprites, pixels);
        int from = x > min_x ? x+16 : x, wx = from > at_x ? from : at_x;
        put_page(pixels, x, y, wx, at_y, wx-world_left, at_y-world_top);
    }
    keep_passes = keeping;
    unsigned different = 0, rim = 0;
    int x0 = WIDE_W, y0 = WIDE_H, x1 = 0, y1 = 0;
    for (int y = 0; y < crop_h; y++) for (int x = 0; x < crop_w; x++) {
        if (!map.visible[y][x] || (x >= inset_x && x < inset_x+320 && y >= inset_y && y < inset_y+200)) continue;
        rim++;
        if (map.world[y][x] == kept[y*sizeof *map.world + x]) continue;
        different++;
        if (x < x0) x0 = x;
        if (x > x1) x1 = x;
        if (y < y0) y0 = y;
        if (y > y1) y1 = y;
    }
    memcpy(map.world, kept, sizeof kept);
    memcpy(marks, kept_marks, sizeof marks);
    pages = kept_pages;
    fprintf(stderr, "[wide-stale] %s different=%u rim=%u", tick ? "tick" : "flip", different, rim);
    if (different) fprintf(stderr, " within %d,%d %d,%d", world_left+x0, world_top+y0, world_left+x1, world_top+y1);
    fprintf(stderr, " things=%u\n", things_changed);
}

/* A redraw that gave up leaves the map to the next flip, and a still map
 * (a fight that waits for the player's move) need not flip at all: the
 * small plain picture stayed until something moved (#377). So the view the
 * map is owed is kept, and map_when_rested draws it. */
static struct {
    int on, x, y, region, page, var_x, var_y;
    uint64_t at;        /* (not before) */
    unsigned rest;      /* (doubled each time it fails again) */
} owed;
static void owe_map(CPU *cpu, int x, int y, int region, int page)
{
    owed.on = 1;
    owed.x = x; owed.y = y;
    owed.region = region;
    owed.page = page;
    owed.var_x = (int16_t)mem_read16(cpu, ds, camera);
    owed.var_y = (int16_t)mem_read16(cpu, ds, camera+2);
}

/* The last whole map and where it lies in its crop, kept while a pass draws over it: one that gives up
 * leaves half a map, maybe at another zoom or place, and the old one is put back. */
static void keep_map(int restore)
{
    static uint8_t world[WIDE_H][WIDE_W], visible[WIDE_H][WIDE_W], kept_lit[WIDE_H][WIDE_W];
    static uint16_t kept_light[WIDE_H][WIDE_W];
    static DotMark kept_marks[WIDE_H][WIDE_W];
    static LightRecord kept_hour, kept_other;
    static int was[8];
    int *now[] = { &zoom, &crop_w, &crop_h, &world_left, &world_top, &inset_x, &inset_y, &night };
    for (int i = 0; i < 8; i++) if (restore) *now[i] = was[i]; else was[i] = *now[i];
    memcpy(restore ? map.world : world, restore ? world : map.world, sizeof world);
    memcpy(restore ? marks : kept_marks, restore ? kept_marks : marks, sizeof marks);
    memcpy(restore ? map.visible : visible, restore ? visible : map.visible, sizeof visible);
    if (night) memcpy(restore ? lit : kept_lit, restore ? kept_lit : lit, sizeof lit);
    if (restore) { hour = kept_hour; other_hour = kept_other; } else { kept_hour = hour; kept_other = other_hour; }
    if (hour.on) memcpy(restore ? light : kept_light, restore ? kept_light : light, sizeof light);
}

/* The map pages (and with ui the interface layers) from the game's state
 * now, on a private copy of it. Called with the lock held. */
static void redraw(CPU *cpu, int x, int y, int region, int page, int ui, int tick)
{
    pages = 0;
    int kept = !tick && retained && map.region == region, was_in_x = inset_x, was_in_y = inset_y;
    if (kept) keep_map(0);
    int budget = g_recomp_tick_budget, interrupt_depth = g_in_int;
    uint16_t enter_ip = recomp_enter_ip;
    uint64_t start = stats ? host_us() : 0;
    failure = NULL;
    hold_begin();
    wide_returns_save();
    wide_drawing = 1;
    volatile int drawn = 1;
    if (!setjmp(escape)) {
        drawn = draw_world(cpu, x, y, region, page, tick);
        if (drawn && check_stale) compare_fresh(cpu, page, tick);
        if (drawn) {
            uint64_t lit_from = stats ? host_us() : 0;
            light_world(cpu, world_left, world_top);
            if (stats) fprintf(stderr, "[wide-light] us=%llu\n", (unsigned long long)(host_us() - lit_from));
            hours_turn(&hours, night ? night_bands[0] : NULL, soft_on ? &wide_soft_pairs : NULL);
            lit_drawn = host_us();
        }
        if (ui || (drawn && box_wanted)) { box_known = 0; draw_ui(cpu, x, y, page); if (one_picture) take_status(); }
        box_wanted = 0;
        if (drawn && centre_fresh) take_overlay();   /* (after the interface's layers: they are not marks) */
    }
    wide_vga_end();
    wide_returns_restore();
    wide_world_objects = wide_world_terrain = wide_drawing = 0;
    hold_began = 0;
    recomp_enter_ip = enter_ip;
    g_in_int = interrupt_depth;
    g_recomp_tick_budget = budget;
    map_made++;
    /* A tick's pass that gave up leaves the cache as the last redraw
     * drew it: keep showing it, and draw it all at the next flip. A flip's
     * leaves the map to the plain picture, and the last whole one, if it is
     * this area's, to dim behind a window that opens meanwhile (a talk box
     * stood on black). */
    int abandoned_tick = tick && failure;
    map.partial = failure != NULL;
    if (!abandoned_tick) {
        map.ready = !failure;
        retained = !failure || kept;
        if (failure && kept) keep_map(1);
    }
    if (failure) {
        owe_map(cpu, x, y, region, page);
        owed.rest = !owed.rest ? PASS_REST_US : owed.rest < PASS_REST_MOST_US/2 ? 2*owed.rest : PASS_REST_MOST_US;
        owed.at = host_us() + owed.rest;
    } else if (!tick) memset(&owed, 0, sizeof owed);
    if (retained) wide_vga_palette(world_palette);
    if (stats && ravager) map.sequence = SDL_AtomicGet(&flip_sequence);
    map.camera_x = x;
    map.camera_y = y;
    map.region = region;
    map.page = page;
    if (inset_x != was_in_x || inset_y != was_in_y) host_hand_again();     /* (another point of the game's under the hand) */
    if (!failure) view_seen(cpu, inset_x, inset_y, crop_w, crop_h);   /* (the figures the mod moves while they stand) */
    if (stats && drawn) fprintf(stderr, "[wide] region=%x camera=%d,%d picture=%d,%d pages=%d us=%llu %s%s\n",
        region,x,y,world_left,world_top,pages,(unsigned long long)(host_us()-start),failure ? failure : "ok",
        ui ? "" : tick ? " figures" : " zoom");
    if (stats && drawn && part_n) fprintf(stderr, "[wide-parts] passes=%u copy=%llu floor=%llu objects=%llu read=%llu\n", part_n,
        (unsigned long long)part_us[0], (unsigned long long)part_us[1], (unsigned long long)part_us[2], (unsigned long long)part_us[3]);
    memset(part_us, 0, sizeof part_us); part_n = 0;
}

/* A still map need not flip at all (the pens with nobody walking), so a
 * new zoom that no flip has applied within a tenth of a second is drawn
 * here, from the game's next tick outside an interrupt, at the camera,
 * region and page of the last flip. The interface layers keep that flip's. */
static SDL_atomic_t zoom_asked_ms;
static void zoom_when_still(CPU *cpu)
{
    int wanted = SDL_AtomicGet(&zoom_wanted);
    if (wanted == zoom || wanted == zoom_tick_failed || !tick_may_draw()) return;
    unsigned asked = (unsigned)SDL_AtomicGet(&zoom_asked_ms);
    if ((unsigned)(host_us()/1000) - asked < 100) return;
    int x = (int16_t)mem_read16(cpu, ds, camera), y = (int16_t)mem_read16(cpu, ds, camera+2);
    int region = mem_read16(cpu, ds, region_offset);
    game_lock(__func__);
    if (map.ready && !map.partial && !fallback && mem_read16(cpu, ds, screen_offset) == 1 && !wide_screen_open() &&
        x == map.var_x && y == map.var_y && region == map.region) {
        x = map.camera_x; y = map.camera_y;
        /* A pass that gives up here leaves the map as it was, at its zoom
         * (keep_map): go on showing that, for the flip to redo. */
        redraw(cpu, x, y, region, map.page, 0, 0);
        if (failure) {
            map.ready = retained;
            map.partial = 0;
            zoom_tick_failed = wanted;
        }
    }
    SDL_UnlockMutex(lock);
}

/* The picture on its way to the game's view (still.panning), and one the player asked for with no flip since. */
static void pan_when_still(CPU *cpu)
{
    enum { PAN_STEP_US = 16000 };
    static uint64_t next;
    uint64_t now = host_us();
    if (!still.panning && now >= follow_till) return;
    if (now < next || now - last_flip_redraw < PAN_STEP_US || !tick_may_draw()) return;
    int x = (int16_t)mem_read16(cpu, ds, camera), y = (int16_t)mem_read16(cpu, ds, camera+2);
    game_lock(__func__);
    if (map.ready && !map.partial && !fallback && mem_read16(cpu, ds, screen_offset) == 1 && !wide_screen_open() &&
        x == map.var_x && y == map.var_y && mem_read16(cpu, ds, region_offset) == map.region && SDL_AtomicGet(&zoom_wanted) == zoom)
        redraw(cpu, map.camera_x, map.camera_y, map.region, map.page, 0, 0);
    SDL_UnlockMutex(lock);
    next = host_us() + (host_us() - now) + PAN_STEP_US;
}

/* The creatures between flips (see choose_figure_boxes):
 * from the game's ticks outside an interrupt, at the last flip's camera
 * and page, while the map shows nothing over it. */
/* What the game's live page shows of the map (no interface, no pointer),
 * as one word: a change says the centre must be drawn again (one_picture). */
static uint32_t live_map_key(void)
{
    static uint8_t shown[64000], tags[64000];
    wide_vga_live(shown, tags);
    return map_key(shown, tags, 1);
}

static int box_differs(void)
{
    static uint8_t shown[64000], tags[64000];
    wide_vga_live(shown, tags);
    return box_changed(shown, tags);
}

static void figures_when_still(CPU *cpu)
{
    if (!tick_may_draw()) return;
    uint64_t now = host_us();
    if (now < next_figure_redraw || now - last_flip_redraw < FIGURE_QUIET_US) return;
    next_figure_redraw = now + FIGURE_TICK_US;
    int x = (int16_t)mem_read16(cpu, ds, camera), y = (int16_t)mem_read16(cpu, ds, camera+2);
    int region = mem_read16(cpu, ds, region_offset);
    game_lock(__func__);
    if (map.ready && !map.partial && !fallback && mem_read16(cpu, ds, screen_offset) == 1 && !wide_screen_open() &&
        x == map.var_x && y == map.var_y && region == map.region &&
        (SDL_AtomicGet(&zoom_wanted) == zoom || SDL_AtomicGet(&zoom_wanted) == zoom_tick_failed))
    {
        uint32_t key = one_picture ? live_map_key() : 0;
        centre_wanted = key != centre_seen;
        centre_seen = key;
        box_wanted = centre_wanted && box_differs();
        redraw(cpu, map.camera_x, map.camera_y, region, map.page, 0, 1);
        /* (a redraw takes at most a third of the game's time: Tyr's street
         * keeps all of Ravager's pages busy, about 9 ms each) */
        uint64_t spent = host_us() - now;
        if (3*spent > FIGURE_TICK_US) next_figure_redraw = now + 3*spent;
    }
    SDL_UnlockMutex(lock);
}

/* A missile or a spell's bolt was drawn a step further on (flight_step in bios.c), on the game's live
 * page alone and with no flip, and its whole flight takes less than FIGURE_QUIET_US: the live page is
 * compared here, on the guest's thread, so that it shows as a mark over the centre. The flip at the
 * flight's end compares again, and the mark is gone. */
void wide_flight_step(CPU *cpu)
{
    static uint64_t next;
    uint64_t now = host_us();
    if (!lock || !one_picture || now < next) return;
    next = now + FLIGHT_MARK_US;
    int x = (int16_t)mem_read16(cpu, ds, camera), y = (int16_t)mem_read16(cpu, ds, camera+2);
    game_lock(__func__);
    if (map.ready && !map.partial && !fallback && mem_read16(cpu, ds, screen_offset) == 1 && !wide_screen_open() &&
        x == map.var_x && y == map.var_y && mem_read16(cpu, ds, region_offset) == map.region)
        take_overlay();
    SDL_UnlockMutex(lock);
}

/* Where the game's view really is. Shattered Lands scrolls at an edge by four
 * pixels a flip while its camera variable moves a whole tile, 16 pixels,
 * every fourth flip: the pixels between are an offset kept on its stack. Passes
 * at the variable put the outer map up to 12 pixels off the live centre, and it
 * moved in tile jumps while the centre glided. The page just shown is matched
 * against the last flip's cache within 24 pixels of the variable; where one
 * place fits it (95% of a sample of its pixels), the passes are drawn there.
 * A new area, zoom or region, or no good fit, keeps the variable. */
static void start_glide(int may, int dx, int dy)
{
    sound_place_picture(world_left + crop_w/2, world_top + crop_h/2, crop_w);      /* (the sounds come from their places in it) */
    uint64_t now = host_us();
    if (!may || (!dx && !dy) || abs(dx) > GLIDE_MOST || abs(dy) > GLIDE_MOST) {
        glide_x = glide_y = 0;
        before_ready = 0;
        if (!may || dx || dy) last_step_at = 0;
        return;
    }
    /* (the pace: the last steps' spacing, a step after a rest as quick as the shortest) */
    if (last_step_at && now - last_step_at < GLIDE_LONGEST_US*2) {
        int gap = (int)(now - last_step_at);
        glide_us = (3*glide_us + (gap < GLIDE_SHORTEST_US ? GLIDE_SHORTEST_US : gap > GLIDE_LONGEST_US ? GLIDE_LONGEST_US : gap)) / 4;
    } else glide_us = GLIDE_SHORTEST_US*2;
    last_step_at = now;
    glide_x = dx;
    glide_y = dy;
    glide_at = now;
    before_ready = 1;
}

/* The glide's offset now, in 1/64 crop pixels: how far short of its place the map is drawn. */
static void glide_offset(int *ox, int *oy)
{
    *ox = *oy = 0;
    if (!glide_x && !glide_y) return;
    uint64_t now = host_us();
    if (now >= glide_at + (uint64_t)glide_us) { glide_x = glide_y = 0; return; }
    int64_t rest = (int64_t)(glide_at + glide_us - now) * 64 / glide_us;   /* (64 at the flip, 0 at the end) */
    *ox = (int)(glide_x * rest);
    *oy = (int)(glide_y * rest);
}

static void true_view(int *x, int *y, int region)
{
    if (!map.ready || map.partial || map.region != region || SDL_AtomicGet(&zoom_wanted) != zoom) return;
    static uint8_t shown[64000], tags[64000];
    uint64_t began = stats ? host_us() : 0;
    wide_vga_live(shown, tags);
    enum { REACH = 24, STEP = 6 };
    int best_x = *x, best_y = *y;
    unsigned best = UINT_MAX, at_variable = UINT_MAX;
    for (int dy = -REACH; dy <= REACH; dy++) for (int dx = -REACH; dx <= REACH; dx++) {
        int vx = *x + dx, vy = *y + dy, ox = vx - world_left, oy = vy - world_top;
        if (vx < min_x || vx > end_x-320 || vy < min_y || vy > end_y-200 ||
            ox < 0 || oy < 0 || ox + 320 > crop_w || oy + 200 > crop_h) continue;
        unsigned bad = 0, seen = 0;
        for (int sy = 3; sy < 200; sy += STEP) for (int sx = 2; sx < 320; sx += STEP) {
            int i = sy*320 + sx;
            if (map.ui[i] || tags[i] || !map.visible[oy+sy][ox+sx]) continue;
            seen++;
            bad += shown[i] != (night ? lit[oy+sy][ox+sx] : map.world[oy+sy][ox+sx]);
            if (bad*20 > seen + 200) break;   /* (already a poor fit) */
        }
        if (seen < 500) continue;
        unsigned score = bad*1000/seen;
        if (!dx && !dy) at_variable = score;
        /* (a repeating floor fits a whole tile away too: the nearest place wins a tie) */
        if (score < best || (score == best && abs(dx) + abs(dy) < abs(best_x - *x) + abs(best_y - *y))) {
            best = score; best_x = vx; best_y = vy;
        }
    }
    if (best <= 50 && best < at_variable) { *x = best_x; *y = best_y; }
    if (stats) fprintf(stderr, "[wide-view] variable fit %u, best %u at %d,%d, %llu us\n", at_variable, best,
                       best_x, best_y, (unsigned long long)(host_us() - began));
}

/* Whether the flips rest too: a tick's pass that gave up was the tick's moment, not a flip's, so the
 * flips draw the map all the while, and rest it only once one of theirs gives up (until it is drawn). */
static int flip_gave_up;

/* The map a redraw gave up on, or a flip came for while it rested, drawn
 * from the game's next tick after the rest (owed). */
static void map_when_rested(CPU *cpu)
{
    uint64_t now = host_us();
    if (!owed.on || now < owed.at || !tick_may_draw()) return;
    owed.at = now + 100000;    /* (a window over the map, or the view moved: its flip draws it, or this then) */
    int x = (int16_t)mem_read16(cpu, ds, camera), y = (int16_t)mem_read16(cpu, ds, camera+2);
    int region = mem_read16(cpu, ds, region_offset);
    game_lock(__func__);
    if (mem_read16(cpu, ds, screen_offset) == 1 && !wide_screen_open() &&
        x == owed.var_x && y == owed.var_y && region == owed.region) {
        if (map.ready && !map.partial && map.region == region) {    /* (a new zoom that gave up: zoom_when_still has it again) */
            zoom_tick_failed = 0;
            owed.on = 0;
        } else {
            if (ravager) ravager_clear_sprites();
            int page = owed.page, view_x = x, view_y = y;
            redraw(cpu, owed.x, owed.y, region, page, 1, 0);
            if (!failure) {
                flip_gave_up = 0;
                /* (the flips while it rested could not be matched with a map) */
                true_view(&view_x, &view_y, region);
                if ((view_x != x || view_y != y) && (view_x != map.camera_x || view_y != map.camera_y))
                    redraw(cpu, view_x, view_y, region, page, 1, 0);
            }
            start_glide(0, 0, 0);
            map.var_x = x;
            map.var_y = y;
            if (one_picture && map.ready) centre_seen = live_map_key();
            last_flip_redraw = host_us();
        }
    }
    SDL_UnlockMutex(lock);
}

/* The area's squares that run something when stepped on, a door's among them: the game's two lists of 13-byte records, of single
 * squares and of boxes (+4 column, +6 row, +8 width, +9 height of a box, +0Bh the next record). Start with {0}. */
typedef struct { int col, row, w, h, list, at, seen; } Step;
static int display_x(int x), display_y(int y);
static int next_step(CPU *cpu, Step *s)
{
    unsigned heads = (unsigned)ds - (ravager ? 0x47E0 - 0x3C10 : 0x4356 - 0x377E), records = ravager ? 0x40C0 : 0x42CC;
    unsigned off = mem_read16(cpu, ds, records), seg = mem_read16(cpu, ds, records+2);
    for (; s->list < 2; s->list++, s->seen = 0) {
        int at = s->seen ? s->at : mem_read16(cpu, heads, s->list ? 0x09 : 0x05);
        if (at == 0xFFFF || s->seen++ > 1000) continue;
        unsigned record = off + at*13;
        s->col = mem_read16(cpu, seg, record+4);
        s->row = mem_read16(cpu, seg, record+6);
        s->w = s->list ? mem_read8(cpu, seg, record+8) : 1;
        s->h = s->list ? mem_read8(cpu, seg, record+9) : 1;
        s->at = mem_read16(cpu, seg, record+0x0B);
        return 1;
    }
    return 0;
}

/* The menu button stands at five times its size over a map drawn smaller, and hid a doorway at the corner where the view goes
 * no further: a click on the doorway opened the inventory (Wake's Upper Mines, the playtest of 2026-12-27). There it stands
 * in the window's own corner. */
static void place_button(CPU *cpu, int x, int y)
{
    enum { CORNER = 14, ICON_W = 60, ICON_H = 40 };        /* (clear of the edge that scrolls) */
    int x0 = ICON_W, y0 = ICON_H, x1 = 0, y1 = 0;
    button.on = 0;
    if (x > min_x+16 && x > 16 && y > min_y+16 && y > 16) return;
    for (int r = 0; r < ICON_H; r++) for (int c = 0; c < ICON_W; c++)
        if (map.ui[r*320 + c]) {
            if (c < x0) x0 = c;
            if (c >= x1) x1 = c+1;
            if (r < y0) y0 = r;
            if (r >= y1) y1 = r+1;
        }
    if (x1 <= x0 || x1 == ICON_W || y1 == ICON_H) return;
    int left = UI_LEFT + 5*x0, top = UI_TOP + 5*y0, w = 5*(x1-x0), h = 5*(y1-y0), hides = 0;
    Step s = {0};
    while (next_step(cpu, &s)) {
        if (s.w * s.h > 8) continue;                        /* (no doorway: a part of a room) */
        int sx = display_x(s.col*16 - x), sy = display_y(s.row*16 - y), ex = display_x((s.col+s.w)*16 - x), ey = display_y((s.row+s.h)*16 - y);
        if (ex > left && sx < left+w && ey > top && sy < top+h) hides = 1;
        if (ex > CORNER && sx < CORNER+w && ey > CORNER && sy < CORNER+h) return;
    }
    if (hides) button = (Button){ 1, x0, y0, x1, y1, CORNER-left, CORNER-top };
}

/* The view came to another place at once (a new area, a tunnel's other end, a load) with the hand still at the window's edge
 * from the click that led there: the edge scrolled the party off the screen (the playtest of 2026-12-27). So the edge rests
 * till the hand has been away from it. */
enum { EDGE_JUMP = 160 };       /* (map pixels between two flips: no scroll or walk goes so far) */
static volatile int edge_rests;
static void rest_edge(int region, int x, int y)
{
    static int was_region = -1, was_x, was_y;
    if (region != was_region || abs(x-was_x) > EDGE_JUMP || abs(y-was_y) > EDGE_JUMP) {
        edge_rests = 1;
        host_hand_again();
    }
    was_region = region; was_x = x; was_y = y;
}

/* The scene's page as it is shown now, at a flip and between them: the flash after the tank is filled in on the page itself. */
static void scene_picture(CPU *cpu)
{
    publish_picture(cpu);
    scene_marks();
    if (map_scene == SCENE_WHOLE) publish_picture(cpu);
}

static struct { int x, y; } flipped;     /* (the game's camera at its last flip: wide_texts_overlay) */
void wide_flip(CPU *cpu)
{
    if (cpu->cs != gfx || wide_drawing) return;
    flipped.x = (int16_t)mem_read16(cpu, ds, camera);
    flipped.y = (int16_t)mem_read16(cpu, ds, camera+2);
    if (!lock && !stats) return;
    store_depth = 0;
    int screen = mem_read16(cpu, ds, screen_offset);
    int x = (int16_t)mem_read16(cpu, ds, camera), y = (int16_t)mem_read16(cpu, ds, camera+2);
    int region = mem_read16(cpu, ds, region_offset), page = mem_read16(cpu, gfx, 6);
    if (stats && ravager) {
        int in_fight = mem_read16(cpu, g_game->entry_cs+0x3C10, 0x19);
        SDL_AtomicSet(&benchmark_fight, screen == 1 && in_fight >= 2);
        int seq = SDL_AtomicAdd(&flip_sequence, 1) + 1;
        uint64_t now = host_us();
        if (screen == 1 && frame_start)
            fprintf(stderr,"[rav-update] seq=%d kind=%u begin=%llu\n",
                    seq,frame_kind,(unsigned long long)(frame_start > frame_end ? frame_start : frame_end));
        if (screen == 1 && last_flip) {
            /* The after-ambush save parks three party members outside the
             * world. Track the first active member, which can be slot two. */
            unsigned pos = 0x67C5;
            for (unsigned i = 0; i < 4; i++, pos += 37) {
                if (mem_read16(cpu,ds,pos) < mem_read16(cpu,ds,0x14DB) &&
                    mem_read16(cpu,ds,pos+2) < mem_read16(cpu,ds,0x14DD)) break;
                if (i == 3) { pos = 0x67C5; break; }
            }
            fprintf(stderr, "[rav-flip] at=%llu dt=%llu camera=%d,%d fight=%u seq=%d leader=%d,%d\n",
                    (unsigned long long)now, (unsigned long long)(now-last_flip), x, y,
                    in_fight, seq,
                    (int16_t)mem_read16(cpu,ds,pos), (int16_t)mem_read16(cpu,ds,pos+2));
        }
    }
    if (stats) {
        uint64_t now = host_us();
        if (screen == 1 && last_flip)
            fprintf(stderr, "[wide-flip] interval_us=%llu camera=%d,%d\n",
                    (unsigned long long)(now - last_flip), x, y);
        last_flip = screen == 1 ? now : 0;
    }
    if (!lock) { if (stats && ravager) frame_end=host_us(); return; }
    game_lock(__func__);
    if (map_scene == SCENE_ON_MAP) {
        scene_picture(cpu);
        SDL_UnlockMutex(lock);
        return;
    }
    if (map_scene == SCENE_COMING) screen = 1;
    publish_picture(cpu);
    if (ravager) {
        min_x = (int16_t)mem_read16(cpu, ds, 0x14D7);
        min_y = (int16_t)mem_read16(cpu, ds, 0x14D9);
        end_x = (int16_t)mem_read16(cpu, ds, 0x14DB);
        end_y = (int16_t)mem_read16(cpu, ds, 0x14DD);
    }
    int on_map = screen == 1 && x >= min_x && x <= end_x-320 && y >= min_y && y <= end_y-200 &&
                 (page == 0xA000 || page == 0xA400);
    if (!on_map || (flip_gave_up && pass_resting())) {
        if (on_map) owe_map(cpu, x, y, region, page);
        else owed.on = 0;
        map.ready = 0;
        SDL_UnlockMutex(lock);
        return;
    }
    if (ravager && (!map.ready || map.partial || map.region != region)) ravager_clear_sprites();
    int view_x = x, view_y = y;
    true_view(&view_x, &view_y, region);
    int was_x = world_left, was_y = world_top, was_zoom = zoom;
    int could_glide = one_picture && glide_on && map.ready && !map.partial && map.region == region &&
                      SDL_AtomicGet(&zoom_wanted) == zoom;
    if (could_glide) {
        before_lit = exact();
        before_left = world_left; before_top = world_top;
        for (int r = 0; r < crop_h; r++) for (int c = 0; c < crop_w; c++) before_shown[r][c] = dot_number(c, r, before_lit);
        memcpy(before_visible, map.visible, sizeof before_visible);
        if (before_lit) for (int r = 0; r < crop_h; r++) memcpy(before_light[r], light[r], crop_w*sizeof **light);
        before_glowing = before_lit && glowing;
        if (before_glowing) for (int r = 0; r < crop_h; r++) memcpy(before_glow[r], glow[r], crop_w*sizeof **glow);
    }
    keep_passes = 1;
    redraw(cpu, view_x, view_y, region, page, 1, 0);
    keep_passes = 0;
    rest_edge(region, world_left, world_top);     /* (the picture's place: scroll_pass moves the camera alone) */
    if (!failure) place_button(cpu, view_x, view_y);
    flip_gave_up = failure != NULL;
    if (shade_waits == 2 && !failure) shade_waits = 0;
    start_glide(could_glide && !failure && zoom == was_zoom, world_left - was_x, world_top - was_y);
    map.var_x = x;
    map.var_y = y;
    if (one_picture && map.ready) centre_seen = live_map_key();
    last_flip_redraw = host_us();
    if (scene_flips) scene_flips--;
    /* Run independently of the timed route. Compare the exact live-centre
     * source against the stock display while the game is stopped at the flip. */
    if (ravager && !failure && getenv("DS_WIDE_CHECK_CENTRE") && !g_game->tsr_cs) {
        static uint32_t native[640*400], palette[INK_COLORS];
        static uint8_t source[64000], mask[64000];
        int width, height;
        vga_render(native, &width, &height);
        wide_vga_live(source, mask);
        wide_vga_palette(palette);
        own_window_colors(palette, palette);
        int differences = 0;
        for (int i = 0; i < 64000; i++) differences += native[i] != palette[source[i]];
        if (width == 320 && height == 200)
            check_composite(differences,native,palette,source,mask);
        else
            fprintf(stderr,"[rav-centre-error] unexpected size %dx%d\n",width,height);
    }
    if (stats && ravager) frame_end = host_us();
    SDL_UnlockMutex(lock);
}

/* LEFT without all but its largest patch, by squares of 8 dots: of two drawings of the map, somebody's breath and a few floor dots differ too. */
static void largest_patch(uint8_t *left)
{
    enum { W = 40, H = 25 };
    uint8_t patch[W*H];
    int size[W*H+1] = {0}, queue[W*H], patches = 0, best = 0;
    for (int c = 0; c < W*H; c++) {
        int n = 0;
        for (int d = 0; d < 64; d++) n += left[(c/W*8 + d/8)*320 + c%W*8 + d%8];
        patch[c] = n >= 16 ? 255 : 0;
    }
    for (int c = 0; c < W*H; c++) {
        if (patch[c] != 255 || patches == 254) continue;
        int from = 0, to = 0;
        queue[to++] = c; patch[c] = (uint8_t)++patches;
        while (from < to) {
            int at = queue[from++], near[4] = { at%W ? at-1 : at, at%W < W-1 ? at+1 : at, at >= W ? at-W : at, at < W*(H-1) ? at+W : at };
            for (int k = 0; k < 4; k++) if (patch[near[k]] == 255) { patch[near[k]] = (uint8_t)patches; queue[to++] = near[k]; }
        }
        size[patches] = to;
        if (to > size[best]) best = patches;
    }
    for (int i = 0; i < 64000; i++) if (!best || patch[i/320/8*W + i%320/8] != best) left[i] = 0;
}

/* SCENE_LEFT: the map drawn once more, and where it is another now. Only for the tilted view: the flat one goes on with what it has.
 * For the tank alone: the Tarrasque is on the map no more, and by then its scene has let go of the ground's squares, so the map came out in pieces. */
static void scene_hidden(CPU *cpu)
{
    static uint8_t was[200][320];
    memset(scene_left, 0, sizeof scene_left);
    if (map_scene != SCENE_ON_MAP || !hd2d_wanted()) return;
    for (int draw = 0; draw < 2; draw++) {
        for (int y = 0; y < 200; y++) for (int x = 0; x < 320; x++) {
            int cx = x + inset_x, cy = y + inset_y;
            uint8_t dot = cx >= 0 && cy >= 0 && cx < crop_w && cy < crop_h ? map.world[cy][cx] : 0;
            if (draw) scene_left[y*320 + x] = dot != was[y][x];
            was[y][x] = dot;
        }
        if (!draw) redraw(cpu, map.camera_x, map.camera_y, map.region, map.page, 0, 0);
    }
    largest_patch(scene_left);
}

/* The game's routine for such a scene entered (PORT_WIDE_TEXT 21), about to read its first picture (22; 24, where it has
 * hidden what stood there, the tank), and done (23). */
static void scene_event(CPU *cpu, int kind)
{
    game_lock(__func__);
    if (kind == 21) map_scene = map.ready && one_picture && !wide_screen_open() ? SCENE_COMING : SCENE_NONE;
    else if (kind == 23) {
        if (map_scene == SCENE_ON_MAP || map_scene == SCENE_WHOLE) { overlay_valid = 0; overlay_at = host_us(); scene_flips = 2; }      /* (the last picture's dots go with the scene) */
        map_scene = SCENE_NONE;
    }
    else if (map_scene == SCENE_COMING) {
        static uint8_t tags[64000];
        map_scene = map.ready ? SCENE_ON_MAP : SCENE_NONE;
        publish_picture(cpu);
        wide_vga_live(scene_page, tags);
        if (kind == 24) scene_hidden(cpu);
        else memset(scene_left, 0, sizeof scene_left);
        if (map_scene == SCENE_ON_MAP) scene_marks();
    }
    SDL_UnlockMutex(lock);
}

static int shop_painting;           /* (the game is drawing its six goods again: none are known till it is done) */
static uint64_t shop_redrawn_at;    /* (when it began, 0 once the wide shop is laid out again; see shop_redrawing) */

/* Window activation and guest drawing run on this thread. Publish the
 * resolved handles before handing the game its next mouse event. */
void wide_sample_windows(CPU *cpu)
{
    static int previous=-1;
    if (!lock || wide_drawing) return;
    static uint64_t next_picture;
    uint64_t sample = host_us();
    if (sample >= next_picture && !capturing) {
        next_picture = sample + 8000;
        game_lock(__func__);
        if (map_scene == SCENE_ON_MAP) scene_picture(cpu);
        else publish_picture(cpu);
        SDL_UnlockMutex(lock);
    }
    map_when_rested(cpu);
    zoom_when_still(cpu);
    pan_when_still(cpu);
    figures_when_still(cpu);
    int screen=wide_screen_word(cpu,ds,ravager,mem_read16(cpu,ds,screen_offset));
    static int probe=-1;
    if (probe<0) probe=getenv("DS_WIDE_PROBE")!=NULL;
    if (screen==0) {              /* the creation panel follows the sheet */
        static uint64_t next_creation;
        uint64_t now=host_us();
        if (now>=next_creation) {
            next_creation=now+50000;
            game_lock(__func__);
            wide_creation_read(cpu,ds,ravager,screen);
            SDL_UnlockMutex(lock);
        }
    }
    if (screen!=2 && previous==screen && !probe) return;
    static uint64_t next_sample;
    uint64_t now=host_us();
    if (previous==screen && now<next_sample) return;
    next_sample=now+4000;
    previous=screen;
    game_lock(__func__);
    wide_screens_read(cpu,ds,ravager,screen);
    if (!shop_painting) shop_redrawn_at=0;
    SDL_UnlockMutex(lock);
}

static PanelRect shop_more_guest;
static unsigned shop_base,shop_object,shop_records,shop_total;   /* shop_base: the shop module's code as dispatch knows it (code_key) */
static uint8_t preview[SHELF_PAGES][64000];
static ShelfPage shown, shelf[SHELF_PAGES];
static ShelfPage *drawing_page;
static int shop_ready,have_stock_heads,refreshing_stock;
static unsigned stock_heads[3];
static uint64_t next_stock_check;
static enum { SHOP_IDLE, SHOP_TURN, SHOP_WAIT, SHOP_PRESS, SHOP_RELEASE } shop_action;
static ShelfOffer selected;
static unsigned selected_buyer,selected_seller,target_page;
static int select_button,turn_only,shop_then;   /* (shop_then: a good clicked while the page only turned) */
static uint64_t shop_deadline,shop_started;

int wide_shop_ready(void) { return shop_ready; }
int wide_shop_more(void) { return shop_total>SHELF_CAPACITY; }

void wide_shop_close(void)
{
    shop_ready=shop_base=have_stock_heads=shop_painting=0;
    shop_redrawn_at=0;
    shop_action=SHOP_IDLE;
}

/* The games draw a shop's page again after a sale or a question. Till its goods are read again the wide shop was drawn as an
 * inventory without one, the game's narrow panel at its right (issue 502): the last canvas stays up, a second at most. */
enum { SHOP_REDRAW_US = 1000000 };
static int shop_redrawing(void) { return shop_redrawn_at && host_us() - shop_redrawn_at < SHOP_REDRAW_US; }

unsigned wide_inventory_member(CPU *cpu)
{
    /* The inventory opener stores its customer argument in this window state. */
    return mem_read16(cpu,g_game->entry_cs+(ravager?0x3e71:0x3931),ravager?0xb44:0x25b);
}

static int shop_preview(CPU *cpu,unsigned page_at,unsigned page,recomp_fn prepare,recomp_fn draw,
                        ShelfPage *target,uint8_t *pixels)
{
    if (pass_resting()) return 0;
    int budget=g_recomp_tick_budget,depth=g_in_int;
    uint16_t enter=recomp_enter_ip;
    failure=NULL;
    wide_returns_save();
    wide_drawing=1;
    wide_vga_ink(1);
    volatile unsigned expected_mask=0;
    drawing_page=target;
    if (!setjmp(escape)) {
        start_pass(cpu,mem_read16(cpu,ds,camera),mem_read16(cpu,ds,camera+2));
        mem_write16(&guest,ds,page_at,target->page);
        push16(&guest,shop_object);
        push32(&guest,shop_records);
        call_view(prepare,3);
        if (mem_read16(&guest,ds,page_at)==target->page) {
            for (int slot=0;slot<6;slot++) {
                unsigned ref=mem_read16(&guest,ds,(ravager?0x9b7a:0x9408)+2*slot);
                if (ref!=0xffff) expected_mask|=1u<<slot;
                push16(&guest,slot);
                call_view(draw,1);
            }
            wide_vga_page(page,pixels);
            static uint16_t inks[64000];
            wide_vga_page_inks(page,inks);
            own_shown(pixels,inks,0);
        }
    }
    wide_vga_end();
    wide_vga_ink(0);
    wide_returns_restore();
    wide_drawing=0;
    recomp_enter_ip=enter;
    g_in_int=depth;
    g_recomp_tick_budget=budget;
    drawing_page=NULL;
    if (failure || !expected_mask) return 0;
    for (unsigned i=0;i<6;i++)
        if (((expected_mask>>i)&1u)!=(target->offers[i].price[0]!=0)) return 0;
    return 1;
}

static void shop_page(CPU *cpu)
{
    unsigned page_at=ravager?0x2932:0x2ed0;
    unsigned current=mem_read16(cpu,ds,page_at);
    unsigned page=mem_read16(cpu,gfx,6);
    recomp_fn prepare=dispatch_lookup(shop_base+(ravager?0x555:0x55a));
    recomp_fn draw=dispatch_lookup(shop_base+(ravager?0x82d:0x831));
    shown.page=current;
    shown.seller=shop_object;
    shown.buyer=wide_inventory_member(cpu);
    memset(shelf,0,sizeof shelf);
    shop_ready=0;
    if (!shop_total || current*6>=shop_total || !prepare || !draw ||
        (page!=0xa000 && page!=0xa400) || !conversation_art_load(ravager,g_game->tsr_cs!=0)) return;
    PanelRect face,sell;
    if (!inventory_shop_rects(&face,&sell,&shop_more_guest)) return;
    for (unsigned i=0;i<6;i++) {
        unsigned ref=mem_read16(cpu,ds,(ravager?0x9b7a:0x9408)+2*i);
        if ((ref!=0xffff)!=(shown.offers[i].price[0]!=0)) return;
    }
    unsigned first=current-current%SHELF_PAGES;
    hold_begin();
    for (unsigned p=0;p<SHELF_PAGES;p++) {
        ShelfPage *target=&shelf[p];
        target->page=first+p;
        if (target->page==current) { *target=shown; continue; }
        if (target->page*6>=shop_total) continue;
        target->seller=shown.seller;
        target->buyer=shown.buyer;
        if (!shop_preview(cpu,page_at,page,prepare,draw,target,preview[p])) { hold_began=0; return; }
    }
    hold_began=0;
    shop_ready=1;
    if (getenv("DS_WIDE_SHOP_TRACE")) {
        fprintf(stderr,"[shop] page=%u seller=%u buyer=%u offers=%u ready=%d purse=%u\n",
                shown.page,shown.seller,shown.buyer,shop_total,shop_ready,
                mem_read32(cpu,g_game->entry_cs+(ravager?0x3c13:0x3781),0x357));
        for (unsigned p=0;p<SHELF_PAGES;p++) for (unsigned i=0;i<6;i++) {
            const ShelfOffer *f=&shelf[p].offers[i];
            if (f->price[0]) fprintf(stderr,"[shop-offer] page=%u slot=%u record=%u item=%u quote=%s\n",
                f->page,f->slot,f->record,f->item,f->price);
        }
    }
    if (shop_action==SHOP_WAIT && (shown.page!=target_page || shown.buyer!=selected_buyer ||
        shown.seller!=selected_seller || (!turn_only && !shelf_same_offer(&shown,&selected))))
        shop_action=SHOP_IDLE;
}

/* Run the same prepare and paint pair used by native MORE, without changing
 * pages or sending input. Enter only from the native idle event wait. The
 * guest keeps its new slot/quote records so the next click sees the repaint. */
static int shop_swallow;   /* (the player's button held after a routed press: kept up) */

static void refresh_buyback(CPU *cpu)
{
    if (refreshing_stock || !shop_base || !have_stock_heads || cpu->ds!=ds) return;
    uint64_t now=host_us();
    if (now<next_stock_check) return;
    next_stock_check=now+100000;
    unsigned heads[3];
    game_lock(__func__);
    int changed=shop_action==SHOP_IDLE && wide_screen_inventory() &&
        shop_object==mem_read16(cpu,ds,ravager?0x1a30:0x179c) &&
        shop_records==mem_read32(cpu,ds,ravager?0x6199:0x542a) &&
        shelf_stock_heads(cpu,ds,ravager,g_game->entry_cs,shop_object,heads) &&
        memcmp(stock_heads,heads,sizeof heads)!=0;
    SDL_UnlockMutex(lock);
    if (!changed) return;
    if (getenv("DS_WIDE_SHOP_TRACE")) fprintf(stderr,"[shop] buyback repaint\n");
    recomp_fn prepare=dispatch_lookup(shop_base+(ravager?0x555:0x55a));
    recomp_fn paint=dispatch_lookup(shop_base+(ravager?0x739:0x73d));
    if (!prepare || !paint) return;
    CPU saved=*cpu;
    refreshing_stock=1;
    push16(cpu,shop_object);
    push32(cpu,shop_records);
    push16(cpu,cpu->cs);
    push16(cpu,0xffff);
    prepare(cpu);
    cpu->sp+=6;
    push16(cpu,saved.cs);
    push16(cpu,0xffff);
    paint(cpu);
    *cpu=saved;
    refreshing_stock=0;
}

static void walk_beyond(CPU *cpu), pointer_beyond(CPU *cpu), scroll_pass(CPU *cpu), scroll_centre(CPU *cpu);     /* (beyond the game's view: below) */

/* A window doesn't open with an item grabbed. The games open a thing's window on the button's press, and take an item
 * from a slot on its release: with a slot of the new window under the pointer, the release of the very click that
 * opened it took the item out (30 December 2026: 4 of 9 openings in a player's film). So a release whose press
 * opened a window is kept from what lies under it there. Without the wide view too.
 * event_taken: an event just taken off the game's queue (PORT_WIDE_TEXT 19; AX its kind, 2 the mouse's; at SS:SP the
 * far pointer to it, at +0Ch what happened: 2 the left button down, 4 up).
 * mouse_told: a part of a window about to be told what the mouse did on it (PORT_WIDE_TEXT 20; at SS:SP+10h what,
 * 20h the left button let go; the routine tells nothing for 0). The rest of the release stays the game's: moved or
 * dropped whole, a right click on the new window's frame no longer closed it. */
static int press_windows = -1;      /* (how many windows were open at the press; -1: no press waits for its release) */
static int release_kept;            /* (the last release's press opened a window) */
static void event_taken(CPU *cpu)
{
    if (cpu->ax != 2) return;
    unsigned off = mem_read16(cpu,cpu->ss,cpu->sp), seg = mem_read16(cpu,cpu->ss,(uint16_t)(cpu->sp+2));
    unsigned what = mem_read16(cpu,seg,(uint16_t)(off+0x0c));
    int open = mem_read16(cpu,ds,ravager?0xa103:0xa12d);
    if (what & 2) { press_windows = open; release_kept = 0; }
    else if (what & 4) { release_kept = press_windows >= 0 && open > press_windows; press_windows = -1; }
}

static void mouse_told(CPU *cpu)
{
    uint16_t at = (uint16_t)(cpu->sp+0x10);
    if (release_kept && mem_read16(cpu,cpu->ss,at) == 0x20) mem_write16(cpu,cpu->ss,at,0);
}

void wide_text_event(CPU *cpu,int kind)
{
    if (kind==19 || kind==20) {
        if (!ds || wide_drawing) return;
        if (kind==19) event_taken(cpu); else mouse_told(cpu);
        return;
    }
    if (!lock) return;
    if (kind==7 && drawing_page) { shelf_read_quote(cpu,ds,ravager,drawing_page); return; }
    if (wide_drawing) return;
    if (kind==11) { refresh_buyback(cpu); return; }
    if (kind>=21 && kind<=24) { scene_event(cpu,kind); return; }
    if (kind==16) { scroll_pass(cpu); return; }
    if (kind==15) { pointer_beyond(cpu); return; }
    if (kind==18) { overhead_click = 1; return; }
    game_lock(__func__);
    if (kind==5) {
        shop_base=code_key(cpu->cs,0);   /* (cs is the module's name since #172: never cs*16) */
        shop_records=mem_read32(cpu,cpu->ss,cpu->sp+4);
        shop_object=mem_read16(cpu,cpu->ss,cpu->sp+8);
        if (shop_action==SHOP_WAIT && shop_object==selected_seller &&
            wide_inventory_member(cpu)==selected_buyer)
            mem_write16(cpu,ds,ravager?0x2932:0x2ed0,target_page);
        have_stock_heads=shelf_stock_heads(cpu,ds,ravager,g_game->entry_cs,shop_object,stock_heads);
        next_stock_check=host_us()+100000;
        shop_ready=shop_total=0;
        shop_painting=1;
        shop_redrawn_at=host_us();
        memset(&shown,0,sizeof shown);
    } else if (kind==6 && shop_base) { shop_page(cpu); shop_painting=0; }
    else if (kind==7) shelf_read_quote(cpu,ds,ravager,&shown);
    else if (kind==8) shop_total=mem_read16(cpu,cpu->ss,cpu->bp-2);
    else if (kind==14) walk_beyond(cpu);
    else if (kind==17) scroll_centre(cpu);
    else wide_screen_text(cpu,kind);
    SDL_UnlockMutex(lock);
}

void wide_shop_draw(uint32_t *dst,const uint32_t *palette,const uint8_t *live)
{
    for (unsigned p=0;p<SHELF_PAGES;p++) {
        const ShelfPage *page=&shelf[p];
        const uint8_t *frame=page->page==shown.page?live:preview[p];
        for (unsigned i=0;i<6;i++) {
            const ShelfOffer *f=&page->offers[i];
            if (!f->price[0]) continue;
            PanelRect r=shelf_cell(page->page,i);
            const int zoom=4;
            /* (the box alone, its 18 columns and 17 rows: the dots round it are the game's own panel, and those over it
             *  were the shadow of the price above, a violet line over every good from the second row down) */
            for (int y=zoom;y<18*zoom;y++) for (int x=zoom;x<19*zoom;x++)
                dst[(r.y+y)*WIDE_OUTPUT_W+r.x+(r.w-20*zoom)/2+x]=palette[own_ink_in(frame,(f->y-18+y/zoom)*320+f->x-10+x/zoom)];
            int scale=3;
            while (scale>1 && conversation_line_width(f->price,scale)>r.w-8) scale--;
            int width=conversation_line_width(f->price,scale);
            conversation_line(dst,r.x+(r.w-width)/2,r.y+18*zoom,f->price,scale,0xffffdf40);

        }
    }
}

int wide_shop_press(int wx,int wy,int button)
{
    if (!lock || (button!=1 && button!=2) || !window_lock()) return 0;
    if (fallback && wide_creation_press(wx,wy,button)) { SDL_UnlockMutex(lock); return 1; }
    int consumed=!fallback && button==1 && wide_talk_press(wx,wy);
    if (wide_screen_inventory() && shop_ready) {
        for (unsigned p=0;p<SHELF_PAGES;p++) for (unsigned i=0;i<6;i++) {
            const ShelfPage *page=&shelf[p];
            if (!panel_contains(shelf_cell(page->page,i),wx,wy)) continue;
            consumed=1;
            /* (a page being turned to under the resting hand, wide_shop_hover: the good clicked meanwhile is
             *  taken up once it has turned. Such a click was lost.) */
            int turning=turn_only && (shop_action==SHOP_TURN || shop_action==SHOP_WAIT) &&
                        target_page/SHELF_PAGES==page->page/SHELF_PAGES;
            if ((shop_action!=SHOP_IDLE && !turning) || !page->offers[i].price[0]) continue;
            if (turning) { selected=page->offers[i]; select_button=button; shop_then=1; continue; }
            selected=page->offers[i];
            selected_buyer=shown.buyer;selected_seller=shown.seller;
            target_page=page->page;select_button=button;turn_only=0;
            shop_started=host_us();shop_deadline=0;
            shop_action=page->page==shown.page?SHOP_PRESS:SHOP_TURN;
        }
        if (button==1 && wide_shop_more() && panel_contains(shelf_more_button(),wx,wy)) {
            consumed=1;
            if (shop_action==SHOP_IDLE) {
                selected_buyer=shown.buyer;selected_seller=shown.seller;
                unsigned next=shown.page-shown.page%SHELF_PAGES+SHELF_PAGES;
                target_page=next*6<shop_total?next:0;
                turn_only=1;shop_then=0;shop_deadline=0;shop_started=host_us();shop_action=SHOP_TURN;
            }
        }
    }
    SDL_UnlockMutex(lock);
    return consumed;
}

/* A key that turns a speech's page (wide_talk_key). */
int wide_talk_page(int step)
{
    if (!lock || !window_lock()) return 0;
    int taken=!fallback && wide_talk_key(step);
    SDL_UnlockMutex(lock);
    return taken;
}

/* The hand over the shelf (the pointer tests, 20 December 2026: a good's name never showed, the hand's moves
 * there went nowhere). On a good of the game's own page the game's point is put on that good in its six-item
 * panel, so the game lights it and prints its name as for any item. A good on another page of the shelf is not
 * in the game's panel: once the hand has rested on it a moment, the game's page is turned to it (as a click
 * there turns it first) and the point then put on it. shop_hover_* is the window thread's, read by the game's
 * mouse poll (wide_shop_mouse), both under the lock. */
enum { SHOP_HOVER_REST = 250000 };   /* (µs on a good of another page before its page is turned to) */
static int shop_hover_on, shop_hover_page, shop_hover_slot, shop_hover_turned;
static uint64_t shop_hover_since;

static const ShelfOffer *shelf_offer_at(int wx,int wy)
{
    for (unsigned p=0;p<SHELF_PAGES;p++) for (unsigned i=0;i<6;i++) {
        const ShelfPage *page=&shelf[p];
        if (page->offers[i].price[0] && panel_contains(shelf_cell(page->page,i),wx,wy)) return &page->offers[i];
    }
    return NULL;
}

int wide_shop_hover(int wx,int wy,int *x,int *y)
{
    if (!lock || !window_lock()) return 0;
    const ShelfOffer *f=wide_screen_inventory() && shop_ready ? shelf_offer_at(wx,wy) : NULL;
    int on_page=0;
    if (!f) shop_hover_on=0;
    else {
        if (!shop_hover_on || shop_hover_page!=(int)f->page || shop_hover_slot!=(int)f->slot) {
            shop_hover_on=1; shop_hover_page=f->page; shop_hover_slot=f->slot;
            shop_hover_since=host_us(); shop_hover_turned=0;
        }
        on_page=f->page==shown.page;
        if (on_page) { *x=f->x; *y=f->y-8; }
        else { *x=160; *y=GAME_EDGE; }    /* (nothing lit until its page is turned to: wide_aside_point's spot) */
    }
    SDL_UnlockMutex(lock);
    if (f) ptest_answer(on_page ? "shelf" : "shelf-other");
    return f!=NULL;
}

/* Only the guest mouse poll delivers a routed click. The initial MORE click
 * builds the native page and recomputes its quote. A changed party member,
 * offer, quantity or price cancels the requested transaction. */
void wide_shop_mouse(int *x,int *y,int *b)
{
    if (!lock || wide_drawing) return;
    game_lock(__func__);
    uint64_t now=host_us();
    /* After a routed press the player's own button, still down, is not a second
     * press where the box it opened now lies (its power square over the shelf). */
    if (shop_swallow) {
        if (*b) *b=0;
        else shop_swallow=0;
    }
    if (shop_action!=SHOP_IDLE) {
        *b=0;
        if (now-shop_started>3000000 || !wide_screen_inventory()) shop_action=SHOP_IDLE;
        else if (shop_action==SHOP_TURN) {
            *x=shop_more_guest.x+shop_more_guest.w/2;*y=shop_more_guest.y+shop_more_guest.h/2;*b=1;
            shop_action=SHOP_WAIT;
            shop_deadline=now+120000;
        } else if (shop_action==SHOP_WAIT) {
            *x=shop_more_guest.x+shop_more_guest.w/2;*y=shop_more_guest.y+shop_more_guest.h/2;
            if (now<shop_deadline) *b=1;
            else if (shop_ready && shown.page==target_page) {
                shop_action=turn_only?SHOP_IDLE:SHOP_PRESS;
                shop_deadline=now+80000;
                if (turn_only && shop_then) {        /* (the good clicked as it turned: here, or a turn further) */
                    shop_action=selected.page==shown.page?SHOP_PRESS:SHOP_TURN;
                    target_page=selected.page;turn_only=0;shop_started=now;
                }
            }
        } else if (shop_action==SHOP_PRESS && now>=shop_deadline) {
            if (!shop_ready || selected_seller!=shop_object || selected_buyer!=wide_inventory_member(g_cpu) ||
                selected_seller!=shown.seller || selected_buyer!=shown.buyer ||
                !shelf_same_offer(&shown,&selected) || !shelf_record_matches(g_cpu,ds,ravager,&selected)) {
                shop_action=SHOP_IDLE;
            } else {
                if (getenv("DS_WIDE_SHOP_TRACE")) fprintf(stderr,"[shop-click] page=%u slot=%u item=%u quote=%s\n",
                    selected.page,selected.slot,selected.item,selected.price);
                *x=selected.x;*y=selected.y-8;*b=select_button;
                shop_action=SHOP_RELEASE;shop_deadline=now+120000;
            }
        } else if (shop_action==SHOP_RELEASE) {
            *x=selected.x;*y=selected.y-8;
            if (now<shop_deadline) *b=select_button;
            else { shop_action=SHOP_IDLE; shop_swallow=1; }
        }
    }
    /* the hand resting on the shelf: its good under the game's point, its page turned to first when it is
     * another (once for each rest: a turn that did not land is not tried again until the hand moves) */
    if (shop_action==SHOP_IDLE && shop_hover_on && !*b) {
        if (!wide_screen_inventory() || !shop_ready) shop_hover_on=0;
        else if ((unsigned)shop_hover_page==shown.page) {
            const ShelfOffer *f=&shown.offers[shop_hover_slot];
            if (f->price[0]) { *x=f->x; *y=f->y-8; }
        } else if (!shop_hover_turned && now-shop_hover_since>=SHOP_HOVER_REST) {
            shop_hover_turned=1;
            selected_buyer=shown.buyer;selected_seller=shown.seller;
            target_page=shop_hover_page;turn_only=1;shop_then=0;shop_deadline=0;shop_started=now;shop_action=SHOP_TURN;
        }
    }
    SDL_UnlockMutex(lock);
}

int wide_enabled(void) { return lock != NULL; }

int wide_active(void)
{
    if (!lock || !g_cpu || mem_read16(g_cpu, ds, screen_offset) != 1) return 0;
    game_lock(__func__);
    int ready = map.ready;
    SDL_UnlockMutex(lock);
    return ready;
}

/* Compose on the 1080-line reference canvas. SDL applies one final fit to the window. */
static void block(uint32_t *rgba, int x, int y, int size, uint32_t colour)
{
    for (int r = 0; r < size; r++)
        for (int c = 0; c < size; c++) rgba[(y+r)*WIDE_OUTPUT_W+x+c] = colour;
}

/* The place in the overlay of a mark at X, Y: what the game has put on its live page alone, such as a blow's red burst with its
 * damage (take_overlay), or -1. */
static inline int mark_index(int x,int y,const uint8_t *pointer)
{
    if (!one_picture || !overlay_valid || live_fallback) return -1;
    int ox = x - overlay_x, oy = y - overlay_y, i = oy*320+ox;
    /* (not where the game's pointer is now: ours is drawn there, as over the live centre) */
    return ox >= 0 && ox < 320 && oy >= 0 && oy < 200 && overlay[i] && (!map.ui[i] || box[i] || map_scene == SCENE_ON_MAP) && !pointer[i]
           ? i : -1;
}

/* The color of the map's dot at X, Y, by number, into INDEX (0: outside the map), without the marks over it.
 * FULL: the daylight number, for a row of light_rows. */
static inline int world_index(int x,int y,const uint8_t *live,const uint8_t *pointer,int full,DotMark *index)
{
    int there = map.visible[y][x];
    if (there) *index = dot_number(x, y, full);
    if (x >= inset_x && x < inset_x+320 && y >= inset_y && y < inset_y+200) {
        int i = (y-inset_y)*320 + x-inset_x;
        if (!map.ui[i] && !pointer[i] && !centre_from_pass && (!one_picture || live_fallback))
            { *index = live[i]; there = 1; }
    }
    return there;
}

/* How long the map's dots take to change now, in 4 ms (0: at once), and what each shows (wide_ease.h). */
static uint8_t ease_time[WIDE_H][WIDE_W];
static EaseDot eased_dots[WIDE_H][WIDE_W];
static uint16_t ease_now, ease_picture;

/* The next picture's: what stands where, in the map as it is now. The dots begin afresh with another view of it. */
static void ease_figures(void)
{
    static int shown[5];
    static Box marked[RAV_THINGS_MAX];
    static int marks;
    const int view[5] = {world_left, world_top, zoom, map.region, night};
    ease_picture += memcmp(shown, view, sizeof view) ? 2 : 1;
    memcpy(shown, view, sizeof shown);
    ease_now = (uint16_t)(host_us()/1000);
    for (int i = 0; i < marks; i++)
        for (int y = marked[i].y0; y < marked[i].y1; y++) memset(ease_time[y]+marked[i].x0, 0, marked[i].x1-marked[i].x0);
    marks = 0;
    for (int i = 0; i < picture.eased_count; i++) {
        Box b = picture.eased[i].box;
        b = (Box){b.x0-world_left, b.y0-world_top, b.x1-world_left, b.y1-world_top};
        if (b.x0 < 0) b.x0 = 0;
        if (b.y0 < 0) b.y0 = 0;
        if (b.x1 > crop_w) b.x1 = crop_w;
        if (b.y1 > crop_h) b.y1 = crop_h;
        if (b.x0 >= b.x1 || b.y0 >= b.y1) continue;
        /* (where two stand close the quicker one's time counts: at the slower one's its wings would never be there. The ones on
         * their way come last: 0) */
        uint8_t takes = (uint8_t)(picture.eased[i].ms/4);
        for (int y = b.y0; y < b.y1; y++) for (int x = b.x0; x < b.x1; x++)
            if (!takes || !ease_time[y][x] || takes < ease_time[y][x]) ease_time[y][x] = takes;
        marked[marks++] = b;
    }
}

/* INDEX (dot_number's) at X, Y of the area as it stands in the light CODE. */
static inline DotMark moonlit(int x, int y, DotMark index, unsigned code)
{
    code %= LIGHT_OTHER;
    /* (a moon's shade goes where a fire or a lantern lights the ground) */
    unsigned shade = index >> SHADE_AT & SHADE_MOST, near_by = code < LIGHT_DARK ? code/LIGHT_STEPS > code%LIGHT_STEPS ? code/LIGHT_STEPS : code%LIGHT_STEPS : 0;
    if (!sun.moon || !shade || !near_by || !sun_sky(sun_map, x, y)) return index;
    shade = near_by >= LIGHT_MIDDLE ? 0 : (shade*(LIGHT_MIDDLE-near_by) + LIGHT_MIDDLE/2)/LIGHT_MIDDLE;
    return (index & ~SOFT_SHADE) | (DotMark)shade << SHADE_AT;
}

/* COLOR, that of INDEX (dot_number's) at X, Y of the area, a little richer. An own number is a picture's from the other game, and by the
 * night's nearest of the 256 (FULL is 0) nothing can be told from it. */
static inline uint32_t richer(int x, int y, DotMark index, uint32_t color, int full)
{
    unsigned number = index & KEY_NUMBER;
    if (!sheet || (night && !full) || (number >= OWN_FIRST && number < LIFT_FIRST) || number >= OWN_ALL) return color;
    unsigned turns = sheet->turns;
    int moves = sun.on && sun_sky(sun_map, x, y);
    /* (the sheet has the ground out of its painted shade: rich_make) */
    if (sun_map && !sun.on && sun_sky(sun_map, x, y) && sun_map->lift[y][x] && (uint8_t)number == sun_map->ground[y][x]) number = sun_map->lift[y][x];
    uint32_t rich = rich_color(sheet, x, y, (uint8_t)number, color, sheet_fires, !moves);
    if (sheet->turns != turns) shown_forget(&shown_dots, x, y, RICH_REACH);     /* (a thing has gone or come: its shade too) */
    return sheet_share == 256 ? rich : color_mix(color, rich, sheet_share);
}

/* The sheet of the area on the map. One that comes after the map (a slow computer) fades in, over half a second. */
static void use_sheet(void)
{
    enum { SOFT_MS = 500 };
    static int bare = -1;                       /* (the area last shown without one) */
    static uint64_t from;
    sheet = rich_sheet(map.region);
    /* The light of fires goes as the hour's grows dark: there the map's own lights do it. The morning's is nearly the day's. */
    float day = !night ? 1 : hour.on ? (hour.rgb[0] + hour.rgb[1] + hour.rgb[2])/3 : 0;
    sheet_fires = day >= .9f ? 256 : day <= .65f ? 0 : (unsigned)((day-.65f)*256/.25f);
    if (!sheet) { bare = map.region; return; }
    if (bare == map.region) from = host_us();
    bare = -1;
    uint64_t ms = (host_us() - from)/1000;
    sheet_share = !from || ms >= SOFT_MS ? 256 : (unsigned)(ms*256/SOFT_MS);
}

/* COLOR, that of INDEX (dot_number's) at X, Y of the area, as its light falls on its slope (wide_relief.h): the sky's where it is under one and out of the
 * shade, and that of the fires near it (FROM, by the light CODE; NULL: none). A FIGURE has no slope, only lava's glow before it. */
static inline uint32_t on_slope(int x, int y, DotMark index, uint32_t color, const LightAim *from, unsigned code, int figure, int full)
{
    if (!sheet || !sheet->has_relief || (night && !full) || (unsigned)x >= RICH_W || (unsigned)y >= RICH_H) return color;
    const ReliefDot *relief = &sheet->relief[y][x];
    float share = (float)sheet_share/256;
    unsigned number = index & KEY_NUMBER, halo = (unsigned)((float)relief->halo*share*light_left);
    if (figure || (number >= OWN_FIRST && number < LIFT_FIRST) || number >= OWN_ALL) return relief_halo(color, halo/3);
    const RichDot *dot = &sheet->dot[y][x];
    int sky = sun.on ? sun_sky(sun_map, x, y) : 0;
    number &= 255;
    if (sun_map && !sun.on && sun_sky(sun_map, x, y) && sun_map->lift[y][x] && number == sun_map->ground[y][x]) number = sun_map->lift[y][x];
    int layer = dot->number[1] == number;
    if (!number || (!layer && dot->number[0] != number)) {
        if (!(dot->is & sheet->like[number])) return relief_halo(color, halo/3);     /* (somebody, or something that wasn't there) */
        layer = dot->number[1] != 0;
    }
    ReliefAim fire = {0, 0};
    int cool = 0;
    code %= LIGHT_OTHER;
    if (from && code < LIGHT_DARK) {
        fire.x = relief_dark*(float)from->x/AIM_ONE; fire.y = relief_dark*(float)from->y/AIM_ONE;
        cool = code/LIGHT_STEPS > code%LIGHT_STEPS;
    }
    float open = 0;
    if (sky) { open = 1 - (float)(index >> SHADE_AT & SHADE_MOST)/SHADE_ONE; if (open < 0) open = 0; }
    color = relief_color(color, relief->slope[layer], relief->wet[layer], &relief_now, open, fire, cool, share, light_left);
    return relief_halo(color, halo);
}

/* The color of the map's dot INDEX (dot_number's) at X, Y: in its light if FULL, richer, with the glow on it. DAY: the palette as it is. */
static inline uint32_t lit_color(int x, int y, DotMark index, const uint32_t *day, LightRows rows[2], int figure, int full)
{
    if (full) index = moonlit(world_left+x, world_top+y, index, light[y][x]);
    uint32_t color = soft_color(full ? light_row_of(rows, light[y][x]) : day, index);
    if (!figure) color = richer(world_left+x, world_top+y, index, color, full);
    if (full && glowing) {
        uint32_t bright = soft_color(day, index);
        if (!figure) bright = richer(world_left+x, world_top+y, index, bright, full);
        color = glow_color(color, bright, &glow[y][x]);
    }
    return on_slope(world_left+x, world_top+y, index, color, full ? &aim[y][x] : NULL, light[y][x], figure, full);
}

/* Row Y of the map in the colors all but the game's own marks and the gliding figures have, into OUT: each kept from the picture
 * before where nothing of it has changed (wide_shown.h; shown_begin comes first). PLAIN: no dot is taken for a figure's. */
static void shown_line(int y, uint32_t *out, const uint32_t *day, LightRows rows[2], int plain, int full)
{
    int wy = world_top + y, row = shown_row(wy), to;
    ShownMap *m = shown_dots.map;
    for (int x = 0; x < crop_w; x = to) {
        int wx = world_left + x, from = wx & (SHOWN_SPAN-1), n = SHOWN_SPAN - from;
        if (n > crop_w - x) n = crop_w - x;
        to = x + n;
        ShownFrom f = {map.world[y]+x, map.visible[y]+x, marks[y]+x, full ? light[y]+x : NULL, full && glowing ? glow[y]+x : NULL,
                       full && sheet && sheet->has_relief ? aim[y]+x : NULL};
        int at = wx & (SHOWN_SIDE-1);
        ShownSpan *span = &m->span[row][at/SHOWN_SPAN];
        if (!shown_good(&shown_dots, wx, wy, from, from+n, map_made, &f)) {
            int from_was, to_was, restless = 0;
            span = shown_renew(&shown_dots, wx, wy, from, from+n, map_made, &from_was, &to_was);
            for (int i = 0; i < n; i++) {
                DotMark index = dot_number(x+i, y, full);
                restless |= !shown_keeps(&shown_dots, index);
                if (from+i >= from_was && from+i < to_was && shown_dot_same(m, row, at+i, &f, i)) continue;
                shown_made += check_shown;
                shown_dot_keep(m, row, at+i, &f, i, !f.visible[i] ? 0xFF000000 :
                               lit_color(x+i, y, index, day, rows, !plain && (f.mark[i] & OWN_FIGURE), full));
            }
            span->restless = (uint8_t)restless;
        }
        memcpy(out+x, m->color[row]+at, (size_t)n*sizeof *out);
        if (span->restless) for (int i = 0; i < n; i++) {
            DotMark index = dot_number(x+i, y, full);
            if (f.visible[i] && !shown_keeps(&shown_dots, index))
                out[x+i] = lit_color(x+i, y, index, day, rows, !plain && (f.mark[i] & OWN_FIGURE), full);
        }
    }
    if (!check_shown) return;
    shown_asked += (unsigned)crop_w;
    for (int x = 0; x < crop_w; x++)
        shown_wrong += out[x] != (!map.visible[y][x] ? 0xFF000000 : lit_color(x, y, dot_number(x, y, full), day, rows,
                                                                              !plain && (marks[y][x] & OWN_FIGURE), full));
}

/* The color of the map's dot INDEX at X, Y in a figure that glides from step to step (wide_ease.h). */
static inline uint32_t eased_color(int x, int y, DotMark index, const uint32_t *day, int full)
{
    const uint32_t *pal = full ? light_row_of(light_rows[0], light[y][x]) : day;
    if (full) index = moonlit(world_left+x, world_top+y, index, light[y][x]);
    int figure = (marks[y][x] & OWN_FIGURE) != 0;
    uint32_t color = ease_dot(&eased_dots[y][x], index, ease_time[y][x]*4u, ease_now, ease_picture, pal);
    if (!figure) color = richer(world_left+x, world_top+y, index, color, full);
    if (full && glowing) {
        uint32_t bright = soft_color(day, index);
        if (!figure) bright = richer(world_left+x, world_top+y, index, bright, full);
        color = glow_color(color, bright, &glow[y][x]);
    }
    return on_slope(world_left+x, world_top+y, index, color, full ? &aim[y][x] : NULL, light[y][x], figure, full);
}

/* The color of the overlay's dot I, which is at X, Y of the map. */
static inline uint32_t mark_color(int x, int y, int i, const uint32_t *pal, int full)
{
    uint32_t painted = overlay_paint[i];
    if (!painted || (overlay[i] == 2 && !full)) return pal[overlay_colour[i]];
    return soft_painted(overlay[i] == 2 ? light_row_of(light_rows[0], light[y][x]) : pal, painted & 0xFFFF, painted >> 16);
}

static inline uint32_t world_pixel(int x,int y,const uint32_t *pal,const uint8_t *live,const uint8_t *pointer,int ease,int full)
{
    /* (a mark is there at once and gone at once: a blow's burst lasts 0.4 seconds, and eased like the standing figure
     * under it, it was half gone before it had come) */
    int over = mark_index(x, y, pointer);
    if (over >= 0) return mark_color(x, y, over, pal, full);
    DotMark index = 0;
    if (!world_index(x, y, live, pointer, full, &index)) return 0xFF000000;
    if (ease && ease_time[y][x]) return eased_color(x, y, index, pal, full);
    return lit_color(x, y, index, pal, light_rows[0], (marks[y][x] & OWN_FIGURE) != 0, full);
}

/* Whether the map's colors can be kept: not where its middle is the game's live page, nor by the night's nearest of the 256. */
static int shown_can(int full) { return shown_on && shown_dots.map && one_picture && !live_fallback && (!night || full); }

/* Row Y of the map as the window shows it, into OUT: world_pixel's for each of its dots. */
static void world_line(int y, uint32_t *out, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer, int ease, int full)
{
    if (!shown_can(full)) {
        for (int x = 0; x < crop_w; x++) out[x] = world_pixel(x, y, pal, live, pointer, ease, full);
        return;
    }
    shown_line(y, out, pal, light_rows[0], 0, full);
    for (int x = 0; ease && x < crop_w; x += 8) {
        uint64_t any;
        memcpy(&any, ease_time[y]+x, sizeof any);
        for (int i = x; any && i < x+8 && i < crop_w; i++)
            if (ease_time[y][i] && map.visible[y][i]) out[i] = eased_color(i, y, dot_number(i, y, full), pal, full);
    }
    int oy = y - overlay_y;
    for (int ox = 0; overlay_valid && oy >= 0 && oy < 200 && ox < 320; ox += 8) {
        uint64_t any;
        memcpy(&any, overlay + oy*320 + ox, sizeof any);
        for (int x = overlay_x+ox; any && x < overlay_x+ox+8; x++) {
            int index = x >= 0 && x < crop_w ? mark_index(x, y, pointer) : -1;
            if (index >= 0) out[x] = mark_color(x, y, index, pal, full);
        }
    }
    /* (a gliding figure's dot moves on each time it is asked for, so it isn't asked for twice) */
    for (int x = 0; check_shown && x < crop_w; x++)
        shown_wrong += !(ease && ease_time[y][x]) && out[x] != world_pixel(x, y, pal, live, pointer, ease, full);
}

/* Position of a native-centre coordinate on the display, before UI placement. */
static int display_x(int x) { return zoom_to_canvas(x+inset_x, zoom); }
static int display_y(int y) { return zoom_to_canvas(y+inset_y, zoom); }
static int native_x(int x) { return zoom_to_crop(x, zoom)-inset_x; }
static int native_y(int y) { return zoom_to_crop(y, zoom)-inset_y; }

/* Scale the crop to the whole canvas: each crop row is worked out once,
 * spread over its canvas columns, then copied down its canvas rows. With
 * dim set it is the darkened backdrop behind an open window. */
static void glide_world(uint32_t *rgba, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer, int gx, int gy);
static void scale_world(uint32_t *rgba, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer,
                        int dim, int backdrop)
{
    static uint32_t line[WIDE_W];
    static int column[WIDE_OUTPUT_W], columns_for = -1;
    if (columns_for != zoom) {
        for (int x = 0; x < WIDE_OUTPUT_W; x++) column[x] = zoom_to_crop(x, zoom);
        columns_for = zoom;
    }
    int gx = 0, gy = 0;
    if (!dim) glide_offset(&gx, &gy);
    if (!dim) ease_figures();
    int full = exact();
    use_sheet();
    relief_now = relief_sky(sun.on, sun.lean, sun.strength, sun.moon);
    float bright = night && hour.on ? (hour.rgb[0] + hour.rgb[1] + hour.rgb[2])/3 : 1;
    relief_dark = bright > .95f ? 0 : 1.6f*(1-bright) > 1 ? 1 : 1.6f*(1-bright);
    static uint32_t all[LIGHT_ROW];            /* (its light's place 0: by day) */
    pal = all_colors(dim ? world_palette : pal, all);
    if (full) light_use(&light_rows[dim][0], pal, hour.rgb, ravager, light_cool);
    if (full && other_hour.on) light_use(&light_rows[dim][1], pal, other_hour.rgb, ravager, light_cool);
    if (shown_on) {
        ShownBy by;
        memset(&by, 0, sizeof by);
        by.sheet = sheet; by.region = map.region; by.fires = (int)sheet_fires; by.share = (int)sheet_share;
        by.full = full; by.dim = dim; by.night = night;
        if (full) { memcpy(by.hour, hour.rgb, sizeof hour.rgb); if (other_hour.on) memcpy(by.hour + 3, other_hour.rgb, sizeof other_hour.rgb); by.glowing = glowing; by.cool = light_cool; }
        by.lifted = lifted; by.sun = sun.on ? sun_map : NULL; by.moon = sun.moon; by.paint = paint_turn;
        if (sun.on && sheet && sheet->has_relief) { by.lean = sun.lean; by.strength = (float)sun.strength; }
        shown_begin(&shown_dots, pal, &by, (uint32_t)(host_us()/1000));
    }
    if (gx || gy) { glide_world(rgba, pal, live, pointer, gx, gy); return; }
    int previous = -1;
    for (int row = 0; row < WIDE_OUTPUT_H; row++) {
        uint32_t *dst = rgba + row*WIDE_OUTPUT_W;
        int y = zoom_to_crop(row, zoom);
        if (y == previous) { memcpy(dst, dst-WIDE_OUTPUT_W, WIDE_OUTPUT_W*sizeof *dst); continue; }
        previous = y;
        if (!dim) world_line(y, line, pal, live, pointer, 1, full);
        else if (!backdrop) memset(line, 0, sizeof line);
        else {
            if (shown_can(full)) shown_line(y, line, pal, light_rows[1], 1, full);
            else for (int x = 0; x < crop_w; x++)
                line[x] = map.visible[y][x] ? lit_color(x, y, dot_number(x, y, full), pal, light_rows[1], 0, full) : 0;
        }
        if (dim) for (int x = 0; x < crop_w; x++) line[x] = 0xff000000|((line[x]>>1)&0x007f7f7f);
        for (int x = 0; x < WIDE_OUTPUT_W; x++) dst[x] = line[column[x]];
    }
}

/* scale_world during a glide: the crop drawn GX/64, GY/64 crop pixels short
 * of its place, each canvas pixel at its own crop pixel; a pixel past the
 * crop's edge from the picture before the flip, where the map was then. */
static void glide_world(uint32_t *rgba, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer, int gx, int gy)
{
    enum { PAD = GLIDE_MOST + 2 };
    static uint32_t line[WIDE_W + 2*PAD];
    static int column[WIDE_OUTPUT_W];
    for (int x = 0; x < WIDE_OUTPUT_W; x++) column[x] = ((x*4*64/zoom - gx) >> 6) + PAD;
    int previous = INT_MIN, full = exact();
    for (int row = 0; row < WIDE_OUTPUT_H; row++) {
        uint32_t *dst = rgba + row*WIDE_OUTPUT_W;
        int y = (row*4*64/zoom - gy) >> 6;
        if (y == previous) { memcpy(dst, dst-WIDE_OUTPUT_W, WIDE_OUTPUT_W*sizeof *dst); continue; }
        previous = y;
        int inside = y >= 0 && y < crop_h;
        if (inside) world_line(y, line + PAD, pal, live, pointer, 0, full);
        for (int x = -PAD; x < crop_w + PAD; x++) {
            uint32_t colour = 0xFF000000;
            if (inside && x == 0) x = crop_w;       /* (world_line's) */
            if (before_ready) {
                int bx = x + glide_x, by = y + glide_y;
                if (bx >= 0 && bx < crop_w && by >= 0 && by < crop_h && before_visible[by][bx]) {
                    DotMark index = before_shown[by][bx];
                    int left = before_left+bx, top = before_top+by, lit = full && before_lit;
                    if (lit) index = moonlit(left, top, index, before_light[by][bx]);
                    colour = richer(left, top, index, soft_color(lit ? light_row_of(light_rows[0], before_light[by][bx]) : pal, index), lit);
                    if (full && before_glowing)
                        colour = glow_color(colour, richer(left, top, index, soft_color(pal, index), lit), &before_glow[by][bx]);
                    colour = on_slope(left, top, index, colour, NULL, 0, 0, lit);
                }
            }
            line[x + PAD] = colour;
        }
        for (int x = 0; x < WIDE_OUTPUT_W; x++) dst[x] = line[column[x]];
    }
}

/* Where the stock picture shows when there is no wide map: q quarters a
 * pixel (20, the interface's 5x, but the map's zoom on the map screen),
 * centred. Set by the compositor, read by the mouse; under the lock. */
static int fallback_q = 20, fallback_w = 1600, fallback_h = 1000, fallback_left = UI_LEFT, fallback_top = UI_TOP;
static void set_fallback_scale(int q)
{
    fallback_q = q;
    fallback_w = 320*q/4;
    fallback_h = 200*q/4;
    fallback_left = (WIDE_OUTPUT_W - fallback_w)/2;
    fallback_top = (WIDE_OUTPUT_H - fallback_h)/2;
}

/* The tilted view of this moment (wide_hd2d.h) in place of the flat map; 0: not wanted, or not to be had here. */
static int tilted, tilted_edge;
/* For the checks: every fifth dot of the bare tilted picture against the flat map's dot it says it shows; and those near somebody. */
static void check_tilt(const uint32_t *rgba, const uint32_t *pal, const HdScene *s)
{
    int n[2] = {0}, same[2] = {0}, out = 0;
    for (int wy = 2; wy < WIDE_OUTPUT_H; wy += 15) for (int wx = 2; wx < WIDE_OUTPUT_W; wx += 15) {
        float x, y;
        if (!hd2d_spot(wx, wy, &x, &y)) continue;
        int cx = (int)floorf(x) - world_left, cy = (int)floorf(y) - world_top, who = 0, ok = 0;
        if (cx < 1 || cy < 1 || cx >= crop_w-1 || cy >= crop_h-1) { out++; continue; }
        for (int i = 0; i < s->things && !who; i++) { const HdThing *t = &s->thing[i]; who = t->object <= 0 && x >= t->x && x < t->x+t->w && y >= t->y && y < t->y+t->h; }
        uint32_t a = rgba[wy*WIDE_OUTPUT_W + wx];
        for (int d = 0; d < 9 && !ok; d++) {        /* (a dot's own edge: the one beside it will do) */
            uint32_t b = pal[map.world[cy + d/3 - 1][cx + d%3 - 1]];
            if (d%2 == 0 && d != 4) continue;
            ok = abs((int)(a >> 16 & 255) - (int)(b >> 16 & 255)) < 8 && abs((int)(a >> 8 & 255) - (int)(b >> 8 & 255)) < 8 && abs((int)(a & 255) - (int)(b & 255)) < 8;
        }
        n[who]++; same[who] += ok;
        if (getenv("DS_HD2D_MISS") && !ok) fprintf(stderr, "[miss] %d %d %d %d %d\n", wx, wy, world_left+cx, world_top+cy, who);
    }
    /* (and the other way: a dot of the ground put back on the picture) */
    int back[5] = {0};
    for (int wy = 7; wy < WIDE_OUTPUT_H; wy += 45) for (int wx = 7; wx < WIDE_OUTPUT_W; wx += 45) {
        float x, y; int px, py;
        if (!hd2d_spot(wx, wy, &x, &y) || !hd2d_place(x, y, y, &px, &py)) continue;
        int off = abs(px-wx) > abs(py-wy) ? abs(px-wx) : abs(py-wy);
        back[off <= 1 ? 0 : off <= 4 ? 1 : off <= 12 ? 2 : off <= 40 ? 3 : 4]++;
    }
    fprintf(stderr, "[hd2d-check] put back: %d within 1 dot, %d within 4, %d within 12, %d within 40, %d further\n", back[0], back[1], back[2], back[3], back[4]);
    fprintf(stderr, "[hd2d-check] ground and walls %d of %d, somebody %d of %d, beyond the flat picture %d\n", same[0], n[0], same[1], n[1], out);
}
/* For the checks too: how bright each place of the tilted picture is beside the same place of the flat one, the mean of 25 dots each. */
static void check_light(const uint32_t *rgba, const uint32_t *flat)
{
    double sum[3] = {0}, off = 0, xx = 0, yy = 0, xy = 0, x1 = 0, y1 = 0; int n = 0, near_by[3] = {0};
    for (int wy = 20; wy < WIDE_OUTPUT_H-20; wy += 12) for (int wx = 20; wx < WIDE_OUTPUT_W-20; wx += 12) {
        float x, y;
        if (!hd2d_spot(wx, wy, &x, &y)) continue;
        int fx = zoom_to_canvas((int)floorf(x) - world_left, zoom) + 1, fy = zoom_to_canvas((int)floorf(y) - world_top, zoom) + 1;
        if (fx < 8 || fy < 8 || fx >= WIDE_OUTPUT_W-8 || fy >= WIDE_OUTPUT_H-8) continue;
        double a[3] = {0}, b[3] = {0};
        for (int d = 0; d < 25; d++) for (int k = 0; k < 3; k++) {
            a[k] += rgba[(wy + (d/5-2)*3)*WIDE_OUTPUT_W + wx + (d%5-2)*3] >> (16-8*k) & 255; b[k] += flat[(fy + (d/5-2)*3)*WIDE_OUTPUT_W + fx + (d%5-2)*3] >> (16-8*k) & 255;
        }
        double la = (a[0]+a[1]+a[2])/75, lb = (b[0]+b[1]+b[2])/75, apart = fabs(la-lb);
        for (int k = 0; k < 3; k++) sum[k] += (a[k]-b[k])/25;
        off += apart; n++; near_by[apart < 8 ? 0 : apart < 20 ? 1 : 2]++;
        x1 += la; y1 += lb; xx += la*la; yy += lb*lb; xy += la*lb;
    }
    if (n) fprintf(stderr, "[light-check] %d places: tilted %.1f flat %.1f bright of 255; apart %.1f; red %+.1f green %+.1f blue %+.1f; within 8 %d%%, 20 %d%%; alike %.3f\n", n, x1/n, y1/n, off/n, sum[0]/n, sum[1]/n, sum[2]/n,
                   100*near_by[0]/n, 100*(near_by[0]+near_by[1])/n, (n*xy - x1*y1)/sqrt((n*xx - x1*x1)*(n*yy - y1*y1)));
}
/* The mod's marks on the floor, for the tilted view: the rings (RINGS_SHOWN's, and Wake's for the enemy chosen with Tab, HIT_TARGET), and the squares in reach of whoever's
 * turn it is (SQUARES_ON, SQ_MAP in the helper's PSP; SQ_AOO in its tail: a walk there draws a blow). Red in a fight, gold out of one, as the Loader makes their colors. */
static int floor_marks(CPU *cpu, Things g, HdMark *out, int most)
{
    enum { FAR_SEG = 142, RINGS_ON = 244, RING_TAB = 246, HIT_TARGET = 256, SQ_MAP = 0x5C, SIDE = 32, LYING = 4, TAIL_SEG = 1834 };
    unsigned hdr = g_game ? g_game->tsr_code : 0;
    if (!hdr || hdr*16u + 2100 > MEM_SIZE || memcmp(cpu->mem + hdr*16u, ravager ? "DSCLOGR1" : "DSCLOGvf", 8)) return 0;
    unsigned seg = mem_read16(cpu, hdr, FAR_SEG), tab = seg*16u + mem_read16(cpu, hdr, RING_TAB), chosen = ravager ? mem_read16(cpu, hdr, HIT_TARGET) : 0xFFFF;
    int n = 0, fight = whose_turn() >> 16 != 0;
    float dim = night && hour.on ? (float)(hour.rgb[0] + hour.rgb[1] + hour.rgb[2])/3 : 1;
    if (dim < .6f) dim = .6f;
    HdMark red = {.rgb = {.94f*dim, .1f*dim, .07f*dim}, .strong = .92f}, gold = {.rgb = {dim, .84f*dim, .25f*dim}, .strong = .75f}, light = {.cross = 1, .rgb = {dim, .97f*dim, .82f*dim}, .strong = .5f};
    unsigned things_most = ravager ? RAV_THINGS_MAX : SL_THINGS_MAX, foot = ravager ? 10 : 9;
    if (mem_read16(cpu, hdr, RINGS_ON) && seg && tab + 520 <= MEM_SIZE) for (unsigned id = 0; id < things_most && n < most; id++) {
        unsigned kind = cpu->mem[tab + id];
        if (id == chosen) kind = 2;
        if (!kind) continue;
        unsigned at = thing_at(g, id);
        ThingPlace p = thing_place(g, id);
        HdMark m = fight ? red : gold;
        m.thick = (kind & 3) == 2;
        m.x = (float)(int16_t)mem_read16(cpu, ds, at + foot); m.y = (float)(int16_t)mem_read16(cpu, ds, at + foot + 2);
        if (kind & LYING) { m.x = (float)(p.x + p.w/2); m.y = (float)(p.y + p.h - 4); }
        out[n++] = m;
    }
    if (mem_read16(cpu, hdr, ravager ? 1924 : 1890)) {
        const uint8_t *map_bits = cpu->mem + hdr*16u - 0x100 + SQ_MAP;
        unsigned tail = mem_read16(cpu, hdr, TAIL_SEG), off = mem_read16(cpu, hdr, ravager ? 2032 : 208), blow = tail && off ? tail*16u + off : 0;
        for (int bit = 0; bit < SIDE*SIDE && n < most; bit++) if (map_bits[2 + bit/8] >> bit%8 & 1) {
            HdMark m = light;
            if (blow && blow + SIDE*SIDE/8 <= MEM_SIZE && cpu->mem[blow + bit/8] >> bit%8 & 1) { m = red; m.cross = 1; }
            m.x = (float)((map_bits[0] + bit%SIDE)*16 + 8); m.y = (float)((map_bits[1] + bit/SIDE)*16 + 8);
            out[n++] = m;
        }
    }
    return n;
}
/* How far the player has scrolled on beyond the flat picture's last place, for the tilted view: -1 to 1 each way. The games scroll by
 * steps and the flat picture's glide stands still there, so it follows in its own time. */
static float pushed(int at, int low, int high, int travel)
{
    float v = at < low ? (float)(at - low) : at > high ? (float)(at - high) : 0;
    return !travel ? 0 : v < (float)-travel ? -1 : v > (float)travel ? 1 : v/(float)travel;
}
static void tilt_push(HdScene *s)
{
    enum { FOLLOWS_US = 60000 };
    static uint64_t last;
    static int region = -1, was_zoom;
    static float x, y;
    PictureRange p = picture_range();
    uint64_t now = host_us(), gone = now - last;
    float to_x = pushed(still.x, p.x0, p.x1, p.left), to_y = pushed(still.y, p.y0, p.y1, still.y < p.y0 ? p.up : p.down);
    float part = region != map.region || was_zoom != zoom || gone > 1000000 ? 1 : 1 - expf(-(float)gone/FOLLOWS_US);
    x += (to_x - x)*part; y += (to_y - y)*part;
    last = now; region = map.region; was_zoom = zoom;
    s->map_w = end_x - min_x; s->map_h = end_y - min_y;
    s->push_x = x; s->push_y = y;
}

/* The Tarrasque stands on the map as two figures. Once it is dead the game takes one of them away at once and the other, its tail and
 * claws, seconds later with no flip between, so that its page never shows half of it. N things without the one left alone. */
enum { TARRASQUE_FRONT = 11001, TARRASQUE_BACK = 11002 };
static int whole_tarrasque(HdThing *thing, int n)
{
    int halves = 0, kept = 0;
    for (int i = 0; i < n; i++) halves |= thing[i].picture == TARRASQUE_FRONT ? 1 : thing[i].picture == TARRASQUE_BACK ? 2 : 0;
    if (!halves || halves == 3) return n;
    for (int i = 0; i < n; i++) if (thing[i].picture != TARRASQUE_FRONT && thing[i].picture != TARRASQUE_BACK) thing[kept++] = thing[i];
    return kept;
}

static int tilt_world(uint32_t *rgba, const uint32_t *pal, int dim)
{
    static HdScene s;
    if (!hd2d_wanted() || (!map.ready && !dim) || !g_cpu) return 0;
    Things g = things(g_cpu);
    DrawList list = draw_list(g);
    int gx = 0, gy = 0, leader = whose_turn() & 0xFFFF;
    if (!dim) glide_offset(&gx, &gy);
    s.region = map.region; s.sequel = ravager; s.dim = dim; s.colors = pal;
    static uint32_t all[LIGHT_ROW];
    all_colors(pal, all);
    s.map_colors = lifted ? all + LIFT_FIRST : pal;
    s.left = world_left - gx/64.; s.top = world_top - gy/64.; s.w = crop_w; s.h = crop_h;
    tilt_push(&s);
    for (int k = 0; k < 3; k++) s.hour[k] = night && hour.on ? (float)hour.rgb[k] : 1;
    /* (the Loader's record of the hour is there by day too, when nothing is darker: then NIGHT is off and the sun still falls) */
    s.lit = light_on && g_game->tsr_cs && (sun.on || (night && hour.on) || !memcmp(g_cpu->mem + LIGHT_RECORD_AT, "LIT1", 4));
    s.other_on = night && hour.on ? other_hour.on : 0;
    for (int k = 0; k < 3; k++) { s.other[k] = (float)other_hour.rgb[k]; s.shade[k] = sun_map ? sun_map->left[k] : soft_whole[ravager != 0][k]; }
    use_sheet();
    s.fires = sheet ? &sheet->dot[0][0].fire : NULL; s.fires_apart = sizeof(RichDot);
    for (int k = 0; k < 3; k++) s.warm[k] = sheet ? (float)rich_glow[255][k]/1024*(float)(sheet_fires*sheet_share)/65536 : 0;
    tilt_stops(g_cpu, g);
    s.sky = sun_map ? sun_map->sky[0] : NULL; s.ground = sun_map ? sun_map->ground[0] : NULL; s.lift = sun_map ? sun_map->lift[0] : NULL;
    s.sun_on = sun.on; s.strength = sun.strength; s.lean = sun.lean;
    s.lights = night && hour.on ? tilt_lights : 0; s.light = tilt_light; s.doors = tilt_doors;
    static uint8_t keeps[256];
    for (int i = 0; i < 256; i++) keeps[i] = ravager ? i < 32 : i < 16 || (i >= 240 && i < 249);
    s.keeps = keeps;
    s.things = 0;
    for (unsigned e = 0; list.seg && e < list.count && e < 4096 && s.things < HD_THINGS; e++) {
        uint16_t rec = (uint16_t)(list.off + e*8);
        int x = (int16_t)mem_read16(g_cpu, list.seg, rec), y = (int16_t)mem_read16(g_cpu, list.seg, rec+2), id = (int16_t)mem_read16(g_cpu, list.seg, rec+6);
        unsigned flags = mem_read8(g_cpu, list.seg, rec+5);
        HdThing *t = &s.thing[s.things];
        if (flags & 0x10 || (id >= 0 && id >= (ravager ? RAV_THINGS_MAX : SL_THINGS_MAX))) continue;
        *t = (HdThing){.object = id < 0 ? -id : id < 4 ? -1 : 0, .at_x = x, .at_y = y, .foot = y, .lift = (int8_t)mem_read8(g_cpu, list.seg, rec+4), .mirrored = (flags & 0x80) != 0};
        if (id >= 0) {
            ThingPlace p = thing_listed(g, (unsigned)id, x, y, t->lift, flags);
            t->x = p.x; t->y = p.y; t->w = p.w; t->h = p.h;
            t->picture = (int)thing_shown(g, (unsigned)id); t->frame = (int)thing_frame(g, (unsigned)id);
            if (id == leader) { s.leader_x = (float)x; s.leader_y = (float)y; }
        }
        s.things++;
    }
    if (ravager) s.things = whole_tarrasque(s.thing, s.things);
    static HdMark floor_mark[HD_MARKS];
    s.floor = floor_mark; s.marks = dim ? 0 : floor_marks(g_cpu, g, floor_mark, HD_MARKS);
    static uint8_t mark[64000];
    s.mark = NULL;
    if (!dim && one_picture && overlay_valid && !live_fallback) {
        for (int i = 0; i < 64000; i++) mark[i] = !overlay[i] || map.ui[i] ? 0 : overlay_colour[i] ? overlay_colour[i] : 255;
        if (map_scene == SCENE_ON_MAP) { for (int i = 0; i < 64000; i++) if (scene_left[i] && !mark[i] && !map.ui[i]) mark[i] = scene_page[i] ? scene_page[i] : 255; }
        else overlay_gone(mark);
        s.mark = mark; s.mark_x = world_left + overlay_x; s.mark_y = world_top + overlay_y;
    }
    int ok = hd2d_draw(&s, rgba, WIDE_OUTPUT_W, WIDE_OUTPUT_H);
    if (ok && !dim && getenv("DS_HD2D_CHECK")) check_tilt(rgba, pal, &s);
    return ok;
}
/* A hand on the tilted view, as the spot of the flat map that shows the same dot: every click goes on from there as ever. What lies over
 * the map (the interface, the log) and the picture's edge, which scrolls it, stay as they are. */
void wide_untilt(int *wx, int *wy)
{
    float x, y;
    const uint8_t *pic;
    int px, py, pw, ph, ux = (*wx - UI_LEFT)/5, uy = (*wy - UI_TOP)/5;
    if (!tilted || !lock || *wx < WIDE_SCROLL_EDGE || *wy < WIDE_SCROLL_EDGE || *wx >= WIDE_OUTPUT_W-WIDE_SCROLL_EDGE || *wy >= WIDE_OUTPUT_H-WIDE_SCROLL_EDGE) return;
    if (panel_picture(200, &pic, &px, &py, &pw, &ph) && in_panel(*wx, *wy, pw, ph, log_left)) return;
    if (!window_lock()) return;
    int on_map = !fallback && map.ready && !wide_screen_open() && !(*wx >= UI_LEFT && *wy >= UI_TOP && ux < 320 && uy < 200 && map.ui[uy*320 + ux]);
    if (on_map && hd2d_spot(*wx, *wy, &x, &y)) {
        int tx = zoom_to_canvas((int)floorf(x) - world_left, zoom) + 1, ty = zoom_to_canvas((int)floorf(y) - world_top, zoom) + 1, m = WIDE_SCROLL_EDGE + 8;
        if (tx < m || ty < m || tx > WIDE_OUTPUT_W-1-m || ty > WIDE_OUTPUT_H-1-m) tilted_edge++;
        if (getenv("DS_HD2D_STATS")) fprintf(stderr, "[hd2d] hand %d,%d: map %.1f,%.1f, flat %d,%d\n", *wx, *wy, x, y, tx, ty);
        *wx = clamp(tx-m, WIDE_OUTPUT_W-1-2*m) + m;
        *wy = clamp(ty-m, WIDE_OUTPUT_H-1-2*m) + m;
    }
    SDL_UnlockMutex(lock);
}

static void compose(uint32_t *rgba, const uint32_t *pal, const uint8_t *live, const uint8_t *pointer)
{
    uint64_t from = stats ? host_us() : 0;
    tilted = tilt_world(rgba, pal, 0);
    static int checks = -1; if (checks < 0) checks = getenv("DS_HD2D_LIGHTCHECK") != NULL;
    if (tilted && checks && checks++ < 12) { static uint32_t flat[WIDE_OUTPUT_W*WIDE_OUTPUT_H]; scale_world(flat, pal, live, pointer, 0, 0); check_light(rgba, flat); }
    if (!tilted) scale_world(rgba, pal, live, pointer, 0, 0);
    if (stats) fprintf(stderr, "[wide-colors] us=%llu\n", (unsigned long long)(host_us() - from));
    static uint64_t changed_at;
    int changed = box_known && box_changed(live, pointer), hold;
    if (!changed) changed_at = 0;
    else if (!changed_at) changed_at = host_us();
    hold = box_known && (!changed || host_us() - changed_at < BOX_HOLD_US);
    for (int i = 0; i < 64000; i++) {
        if (!map.ui[i]) continue;
        unsigned colour = pointer[i] || centre_from_pass || map_scene == SCENE_ON_MAP ? map.ui_colour[i] : hold && box[i] ? box_under[i] : live[i];
        int aside = on_button(i % 320, i / 320);
        block(rgba, UI_LEFT + (i % 320)*5 + aside*button.dx, UI_TOP + (i / 320)*5 + aside*button.dy, 5, pal[own_ink((unsigned)i, (uint8_t)colour)]);
    }
}

static void check_composite(int source_differences, const uint32_t *native, const uint32_t *palette,
                            const uint8_t *source, const uint8_t *pointer)
{
    static uint32_t *output;
    if (!output) output = malloc(WIDE_OUTPUT_W * WIDE_OUTPUT_H * sizeof *output);
    if (!output) { fprintf(stderr,"[rav-centre-error] allocation failed\n"); return; }
    compose(output,palette,source,pointer);
    unsigned world = 0, ui = 0, different = 0;
    for (int y = display_y(0); y < display_y(200); y++) for (int x = display_x(0); x < display_x(320); x++) {
        int layer = (y-UI_TOP)/5*320 + (x-UI_LEFT)/5;
        int i = native_y(y)*320 + native_x(x);
        if (x >= UI_LEFT && x < UI_LEFT+1600 && y >= UI_TOP && y < UI_TOP+1000 && map.ui[layer]) { i = layer; ui++; }
        else if (map.ui[i]) continue; /* Stock has the bar over the underlying map pixel. */
        else world++;
        if (!pointer[i])
            different += output[y*WIDE_OUTPUT_W+x] != native[i];
    }
    /* The timed host can exit during a flip. Publish both results together
     * once the final pixel has been compared. */
    fprintf(stderr,"[rav-centre] source=%d world=%u ui=%u different=%u\n",
            source_differences,world,ui,different);
}

/* The camera moved and the game is drawing the view for it, on the page on
 * show when the map was still (Shattered Lands draws there between flips):
 * that page, half drawn for the new camera, would go where the old camera's
 * picture belongs, its tiles out of line with the outer map and its things
 * not yet given the hour's colours, until the flip. Till then the centre is
 * the last flip's own pass, which drew it with the outer map at that flip's
 * camera; for half a second after a flip at most. (A copy of the live page
 * kept from when the cameras last agreed went stale on a quick machine: a
 * steady drag sets the next camera straight after each flip, so no picture
 * saw them agree, and the centre trailed the outer map by several steps.) */
static void hold_centre_till_flip(void)
{
    int x = picture.camera_x, y = picture.camera_y;
    centre_from_pass = (x != map.var_x || y != map.var_y) && host_us() - last_flip_redraw < 500000;
}

static void live_fallback_check(const uint8_t *live, const uint8_t *tags)
{
    int was = live_fallback;
    live_fallback = one_picture && map.ready && host_us() - overlay_at >= LIVE_FALLBACK_US &&
                    map_key(live, tags, 0) != overlay_key;
    if (stats && live_fallback != was) fprintf(stderr, "[wide-centre] live page shown: %d\n", live_fallback);
}

/* (for the pointer tests' report: the kind of picture last composed and the pointer's flags then) */
static const char *report_view = "screen";
static int report_own, report_screen;
static uint32_t report_palette[256];

static void draw_fallback(uint32_t *rgba, const uint32_t *pal, const uint8_t *live)
{
    /* Continue a plain background (the four corners agree); otherwise
     * the border colour, index 0, as on the monitor. */
    unsigned edge = live[0]==live[319] && live[0]==live[63680] && live[0]==live[63999] ? live[0] : 0;
    for (int i = 0; i < WIDE_OUTPUT_W*WIDE_OUTPUT_H; i++) rgba[i] = pal[edge];
    /* The map before the game's first flip on it (a new map fades in
     * first): at the map's own zoom, so that it does not show at 5x and
     * then jump out once the wide map is drawn. */
    for (int y = 0; y < fallback_h; y++) {
        if (fallback_top+y < 0 || fallback_top+y >= WIDE_OUTPUT_H) continue;    /* (a scene's whole picture, over the window's height) */
        uint32_t *dst = rgba + (fallback_top+y)*WIDE_OUTPUT_W + fallback_left;
        const uint8_t *src = live + (y*4/fallback_q)*320;
        for (int x = 0; x < fallback_w; x++) {
            int at = x*4/fallback_q;
            dst[x] = pal[own_ink_now((unsigned)(src - live + at), src[at])];
        }
    }
}

/* The display keeps its own log with the palette and pointer for this frame.
 * A busy lock repeats all three, even if the game has since resized the log.
 * The retained map and the pixels used to identify windows never contain it. */
static struct {
    int w, h, x;                    /* (X: its left on the canvas) */
    uint8_t pixels[320*200];
    PanelColors colors;
} display_panel;

static void select_panel(int on_map)
{
    display_panel.w = on_map ? picture.pw : 0;
    display_panel.h = on_map ? picture.ph : 0;
    display_panel.x = panel_x(display_panel.w, picture.log_left);
    memcpy(display_panel.pixels, picture.panel, display_panel.w * display_panel.h);
    display_panel.colors = picture.log_colors;
}

/* Expand one planar row at a time, anchored to the canvas at every zoom. */
static void draw_panel(uint32_t *rgba)
{
    int w = display_panel.w, h = display_panel.h;
    if (!w || !h) return;
    uint32_t colors[256];
    panel_colors_now(&display_panel.colors, report_palette, colors);
    for (int y = 0; y < h; y++) {
        const uint8_t *src = display_panel.pixels + y*w;
        uint32_t *row = rgba + (WIDE_OUTPUT_H - 5*(h-y))*WIDE_OUTPUT_W + display_panel.x;
        for (int x = 0; x < w; x++) {
            uint32_t colour = colors[src[(x%4)*(w/4) + x/4]];
            for (int i = 0; i < 5; i++) row[5*x+i] = colour;
        }
        for (int i = 1; i < 5; i++) memcpy(row + i*WIDE_OUTPUT_W, row, 5*w*sizeof *row);
    }
}

/* The interface's pieces (the portraits, the status box) as boxes on the canvas: what lies in one run of its
 * columns, and of rows there. */
static int interface_boxes(TextBox *out, int most)
{
    int n = 0;
    for (int x = 0, x1; x < 320; x = x1) {
        uint8_t row[200] = {0};
        for (x1 = x; x1 < 320; x1++) {
            int any = 0;
            for (int y = 0; y < 200; y++) if (map.ui[y*320 + x1]) row[y] = any = 1;
            if (!any) break;
        }
        for (int y = 0, y1; y < 200 && x1 > x; y = y1 + 1) {
            for (y1 = y; y1 < 200 && row[y1]; y1++) ;
            int aside = on_button(x, y), dx = aside*button.dx, dy = aside*button.dy;
            if (y1 > y && n < most)
                out[n++] = (TextBox){UI_LEFT + 5*x + dx, UI_TOP + 5*y + dy, UI_LEFT + 5*x1 + dx, UI_TOP + 5*y1 + dy};
        }
        if (x1 == x) x1++;
    }
    return n;
}

/* The names over figures, last of all but the log and the pointer: with the map under them as it glides. */
static TextBox text_place[TEXT_MOST];      /* (where the wide picture last had them: wide_rim_click) */
static void draw_texts(uint32_t *rgba, const uint32_t *pal, int gx, int gy)
{
    memset(text_place, 0, sizeof text_place);
    if (!fight_text_any(&picture.texts)) return;
    TextBox keep_off[TEXT_KEEP_OFF], place[TEXT_MOST];
    int n = 0;
    if (display_panel.w && display_panel.h)
        keep_off[n++] = (TextBox){display_panel.x, WIDE_OUTPUT_H - 5*display_panel.h,
                                  display_panel.x + 5*display_panel.w, WIDE_OUTPUT_H};
    n += interface_boxes(keep_off + n, TEXT_KEEP_OFF - n);
    TextScale scale = fight_text_scale(zoom);
    static FightTexts moved;                    /* (on the tilted view: with their figures, where that shows them) */
    const FightTexts *texts = &picture.texts;
    if (tilted) {
        moved = picture.texts;
        for (int i = 0; i < TEXT_SLOTS + TEXT_MOVING; i++) {
            FightText *f = i < TEXT_SLOTS ? &moved.slot[i] : &moved.moving[i - TEXT_SLOTS];
            int wx, wy, *x = f->put ? &f->put_x : &f->feet_x, *y = f->put ? &f->put_y : &f->feet_y, half = f->put ? f->w/2 : 0;
            if (!f->number || !hd2d_place((float)(*x + half), (float)*y, (float)*y, &wx, &wy)) continue;
            *x = (wx*256/zoom + world_left*64 - gx)/64 - half;
            *y = (wy*256/zoom + world_top*64 - gy)/64;
        }
        texts = &moved;
    }
    fight_text_place(texts, (TextView){world_left*64 - gx, world_top*64 - gy, zoom}, scale,
                     WIDE_OUTPUT_W, WIDE_OUTPUT_H, keep_off, n, place);
    fight_text_draw(texts, place, scale, rgba, WIDE_OUTPUT_W, WIDE_OUTPUT_H, pal, NULL);
    memcpy(text_place, place, sizeof place);
}

/* The names on the game's own picture, with no wide map: the view is that of its last flip (the camera is set
 * for the next one before the map is drawn there). */
static int on_pointer(int x, int y) { return vga_pointer_at(x, y); }
void wide_texts_overlay(uint32_t *rgba, int w, int h, const uint32_t *pal)
{
    enum { BOXES = 40 };                                /* (the game's boxes at the top of its screen, in a fight) */
    static FightTexts texts;
    if (lock || !ds || !g_cpu) return;
    if (mem_read16(g_cpu, ds, screen_offset) != 1) return;
    fight_text_read(g_cpu, things(g_cpu), fight_on(), &texts);
    const uint8_t *pic;
    TextBox keep_off[2] = {{0, 0, w, BOXES}}, place[TEXT_MOST];
    TextScale scale = {1, 1, 1};                        /* (the game's own dots) */
    int x, y, pw, ph, n = 1;
    if (panel_picture(h, &pic, &x, &y, &pw, &ph)) keep_off[n++] = (TextBox){x, y, x+pw, y+ph};
    fight_text_place(&texts, (TextView){flipped.x*64, flipped.y*64, 4}, scale, w, h, keep_off, n, place);
    fight_text_draw(&texts, place, scale, rgba, w, h, pal, on_pointer);
}

/* The view moved after the last picture without a window (a click while the map scrolled): the map a window
 * stands on is the view's now, or the game's own bright map showed in a frame round it. */
static void before_view(void)
{
    int dx = inset_x + picture.camera_x - map.camera_x, dy = inset_y + picture.camera_y - map.camera_y;
    for (int i = 0; i < 64000; i++) {
        int mx = i % 320 + dx, my = i / 320 + dy;
        int drawn = mx >= 0 && mx < WIDE_W && my >= 0 && my < WIDE_H && map.visible[my][mx];
        before_map[i] = drawn ? night ? lit[my][mx] : map.world[my][mx] : 0xFFFF;
        if (!(before_windows[i] & WINDOW_HUD) || before_windows[i] == 0xFFFF) before_windows[i] = before_map[i];
    }
    window_steps(&before_steps, NULL);
    before_x = picture.camera_x;
    before_y = picture.camera_y;
}

/* The window retains the clean canvas while the game is busy. Its pointer
 * still follows the hand on each display refresh. */
static int draw_x, draw_y, draw_scale;

/* On the way from one map to the next the last canvas stays up while the game's own page is no picture to show. The new map's
 * page is there a third of a second before its first flip, small in the middle of the black screen, in Wake often of the place
 * the last map's camera stood at; and the map the party leaves is still on the page when the screen is no map's any more, so it
 * jumped to the menus' size for a moment (the playtest of 2026-12-27). */
enum { ARRIVE_US = 4000000, LEAVE_US = 500000 };
/* The last page of a screen that is no map's: the loading picture, on Wake's way to another area. It is on the page still
 * once the screen is the map's, and a load that took longer than ARRIVE_US then showed it at the map's size, small in the
 * middle of the black screen (the playtest of 2026-12-28). */
static uint8_t whole_page[64000];
static int whole_kept;
static int whole_page_stays(void)
{
    int same = 0;
    for (int i = 0; whole_kept && i < 64000; i++) same += whole_page[i] == picture.pixels[i];
    return same > 64000*9/10;          /* (all but where the pointer stood) */
}
static int between_maps(int screen, int modal)
{
    static uint8_t left[64000];
    static uint32_t left_palette[256];
    static uint64_t since;
    static int on_map, waits;
    uint64_t now = host_us();
    /* (a window on the way) */
    if (modal || screen == 2) { waits = 0; if (!map.ready) on_map = 0; return 0; }
    if (screen == 1 && map.ready && waits > 0 && shade_waits && now - since < ARRIVE_US) return 1;
    if (screen == 1 && map.ready) {
        memcpy(left, picture.pixels, sizeof left);
        memcpy(left_palette, picture.palette, sizeof left_palette);
        on_map = 1;
        waits = 0;
        return 0;
    }
    if (screen != 1) { memcpy(whole_page, picture.pixels, sizeof whole_page); whole_kept = 1; }
    if (screen == 1) {
        if (!on_map && !waits) { waits = 1; since = now; }
        return waits && now - since < ARRIVE_US;
    }
    /* (Shattered Lands puts PLEASE WAIT on that page: shown) */
    if (on_map) { on_map = 0; waits = -ravager; since = now; }
    if (waits < 0 && now - since < LEAVE_US && !memcmp(left_palette + 32, picture.palette + 32, sizeof left_palette - 32*sizeof *left_palette)) {
        int same = 0;
        for (int i = 0; i < 64000; i++) same += left[i] == picture.pixels[i];
        if (2*same > 64000) return 1;
    }
    waits = 0;
    return 0;
}

enum { BARE_PAGE_US = 500000 };
/* The main menu's inventory just closed: the game takes it off its list first and draws VIEW CHARACTER or the menu after,
 * and for that moment its picture, the inventory still, would show at 4:3. 1 while it is still more than half there. */
static int inventory_leaving(int screen, int modal)
{
    static uint8_t last[64000];
    static uint64_t since;
    if (modal) { memcpy(last, picture.pixels, sizeof last); since = host_us(); return 0; }
    if (screen != 0 || !since) { since = 0; return 0; }
    int same = 0;
    for (int i = 0; i < 64000; i++) same += last[i] == picture.pixels[i];
    if (2*same > 64000 && host_us() - since < BARE_PAGE_US) return 1;
    since = 0;
    return 0;
}

/* The game's page between a window and the map, or the map and a window: neither. On a slow computer the map's first picture
 * after a window can take seconds, and the page, the closed window still on it, then stood at 4:3 in a gray frame (issue 500):
 * after a window it is waited out for as long as most of it is still that window's picture. Another picture, or a page after the
 * map, is shown after BARE_PAGE_US. */
enum { BARE_PAGE_MOST_US = 10000000 };
static int bare_page(int screen, int modal)
{
    static uint8_t last[64000];
    static uint64_t since;
    static int window;
    if (map_scene == SCENE_WHOLE) { since = 0; return 0; }
    if (modal || (screen==1 && map.ready)) {
        window = modal;
        memcpy(last, picture.pixels, sizeof last);
        since = host_us();
        return 0;
    }
    if (screen != 2 || !since) return 0;
    uint64_t waited = host_us() - since;
    if (waited < BARE_PAGE_US || waited >= BARE_PAGE_MOST_US || !window) return waited < BARE_PAGE_US;
    int same = 0;
    for (int i = 0; i < 64000; i++) same += last[i] == picture.pixels[i];
    return 2*same > 64000;
}

/* Between two boxes of one talk the game goes back to its map while the script reads the next words or gives the party
 * something, and the bright map flashed there (issue 512: a tenth of a second, and over a second on a slow computer). The
 * map's main loop makes no pass till the script is done, so without one since the box the last canvas stays: two seconds
 * at most, and no longer than the map stands as it was first drawn (somebody a script moves is shown at once). */
enum { TALK_GAP_US = 2000000, TALK_GAP_DOTS = 40 };
static SDL_atomic_t loop_passes;        /* (counted by scroll_pass) */
static int talk_going_on(int screen, int modal)
{
    static uint8_t page[64000], page_pointer[64000];
    static uint64_t since;
    static int passes, drawn;
    if (modal) {
        since = wide_screen_talk() ? host_us() : 0;
        passes = SDL_AtomicGet(&loop_passes);
        drawn = 0;
        return 0;
    }
    if (!since) return 0;
    if (screen == 2) { since = host_us(); return 0; }       /* (bare_page's) */
    int differ = 0;
    if (screen != 1 || !passes || passes != SDL_AtomicGet(&loop_passes) || host_us() - since >= TALK_GAP_US) differ = 64000;
    else if (!drawn) {
        memcpy(page, picture.pixels, sizeof page);
        memcpy(page_pointer, picture.tags, sizeof page_pointer);
        drawn = 1;
    } else for (int i = 0; i < 64000; i++) differ += page[i] != picture.pixels[i] && !page_pointer[i] && !picture.tags[i];
    if (differ < TALK_GAP_DOTS) return 1;
    since = 0;
    return 0;
}

/* The whole window moved by DX, DY, as the game's shaking moves its screen; what comes in at an edge is that edge's dots. */
static void shake_canvas(uint32_t *rgba, int dx, int dy)
{
    dx = clamp(dx+64, 128) - 64; dy = clamp(dy+64, 128) - 64;
    for (int n = 0; n < WIDE_OUTPUT_H; n++) {
        int y = dy > 0 ? WIDE_OUTPUT_H-1-n : n, from = clamp(y-dy, WIDE_OUTPUT_H-1);
        uint32_t *row = rgba + y*WIDE_OUTPUT_W;
        if (from != y) memcpy(row, rgba + from*WIDE_OUTPUT_W, WIDE_OUTPUT_W*sizeof *row);
    }
    for (int y = 0; dx && y < WIDE_OUTPUT_H; y++) {
        uint32_t *row = rgba + y*WIDE_OUTPUT_W, edge = row[dx > 0 ? 0 : WIDE_OUTPUT_W-1];
        if (dx > 0) memmove(row+dx, row, (WIDE_OUTPUT_W-dx)*sizeof *row); else memmove(row, row-dx, (WIDE_OUTPUT_W+dx)*sizeof *row);
        for (int x = 0; x < abs(dx); x++) row[dx > 0 ? x : WIDE_OUTPUT_W-1-x] = edge;
    }
}

static int wide_background(uint32_t *rgba, int window)
{
    if (!lock || !g_cpu) return 0;
    if (vga_text_mode()) return 0;      /* (the game is leaving: DOS's black screen, not the map in its colors) */
    if (!window_lock()) return -1;
    int screen = picture.screen;
    int modal = screen==2 && wide_screen_open();
    /* The game opens and closes a window with its bare page on show, and a
     * script can have work to do before the map is back (ten heaps of coins
     * laid down after a message: a quarter of a second). Keep the last canvas
     * until the map or the next window is there. */
    if (bare_page(screen, modal)) {
        SDL_UnlockMutex(lock);
        return -1;
    }
    if (between_maps(screen, modal) || inventory_leaving(screen, modal) || wide_screen_filling(picture.pixels, host_us()) ||
        wide_screen_lifting(picture.pixels, host_us()) || shop_redrawing() || talk_going_on(screen, modal) ||
        wide_screen_answering(host_us())) {
        SDL_UnlockMutex(lock);
        return -1;
    }
    if (screen==0 && wide_creation_leaving(picture.palette, picture.pixels)) {
        SDL_UnlockMutex(lock);
        return -1;
    }
    static uint32_t pal[INK_COLORS];
    own_window_colors(picture.palette, pal);
    paints_now(pal);
    paints_window(pal);
    shines_now(pal, host_us());
    shines_window(pal);           /* (over the painted ones too) */
    uint8_t *live = picture.pixels, *pointer = picture.tags;
    host_pointer = picture.pointer;
    report_screen = screen;
    memcpy(report_palette, pal, sizeof report_palette);
    /* The hand can move back from a margin before the first draw.
     * Keep it visible as the intro changes films and opens the menu. */
    int intro = window && screen == 0 && !map.ready;
    if (!host_pointer.have_shape && (intro || (mouse_known && mouse_off_game && screen == 0)))
        wide_pointer_initial(&host_pointer, pal);
    fallback = !modal && (!map.ready || screen!=1);
    if (!modal && map.ready && screen==1 && !wide_screen_open()) {
        hold_centre_till_flip();
    } else centre_from_pass = 0;
    live_fallback_check(live, pointer);
    int board = fallback && screen==0 && wide_creation_board();
    /* A short hide while the game updates a window must not blink the pointer. */
    static unsigned hidden;
    if (host_pointer.seen) hidden = 0;
    else if (hidden < 30) hidden++;
    int own_pointer = host_pointer.have_shape && (intro || hidden < 30 || mouse_off_game);
    report_own = own_pointer;
    report_view = modal ? "window" : board ? "board" : fallback ? "screen" : "map";
    int cx = mouse_wx, cy = mouse_wy, scale = 5;
    if (!mouse_known) {
        cx = UI_LEFT + 5*host_pointer.tip_x;
        cy = UI_TOP + 5*host_pointer.tip_y;
    }
    if (fallback) {
        /* Title, menus, creation and cut scenes: the stock picture at the
         * interface's square 5x, centred on black (the map, below, at its zoom). */
        set_fallback_scale(map_scene == SCENE_WHOLE ? SCENE_SCALE : screen==1 && !whole_page_stays() ? SDL_AtomicGet(&zoom_wanted) : 20);
        if (screen==0) retained=have_before=0;
        if (screen==0 && wide_creation_draw(rgba, pal, live, pointer)) {
            scale = wide_creation_pointer_scale();
            if (!mouse_known) wide_creation_pointer_at(host_pointer.tip_x, host_pointer.tip_y, &cx, &cy);
        } else {
            draw_fallback(rgba, pal, live);
            if (screen==1) {        /* (the map's small picture, till the wide one is drawn) */
                TextBox place[TEXT_MOST];
                TextScale scale = fight_text_scale(fallback_q);
                TextView view = {picture.camera_x*64 - fallback_left*256/fallback_q, picture.camera_y*64 - fallback_top*256/fallback_q, fallback_q};
                fight_text_place(&picture.texts, view, scale, WIDE_OUTPUT_W, WIDE_OUTPUT_H, NULL, 0, place);
                fight_text_draw(&picture.texts, place, scale, rgba, WIDE_OUTPUT_W, WIDE_OUTPUT_H, pal, NULL);
            }
            scale = fallback_q >= 18 ? 5 : fallback_q/4;
            if (!mouse_known) {
                cx = fallback_left + host_pointer.tip_x * fallback_q / 4;
                cy = fallback_top + host_pointer.tip_y * fallback_q / 4;
            }
        }
    } else if (modal) {
        int backdrop = retained && map.region == picture.region;
        if (!backdrop && wide_screen_plain()) {
            /* (a window a script opens on the way into an area, before the wide map's first picture there:
             * the game's own, whole, or the window stood on black) */
            set_fallback_scale(20);
            draw_fallback(rgba, pal, live);
        } else {
            if (!backdrop || !tilt_world(rgba, world_palette, 1)) scale_world(rgba, pal, live, pointer, 1, backdrop);
            if (have_before && (before_x != picture.camera_x || before_y != picture.camera_y)) before_view();
            wide_screen_draw(rgba, pal, live, pointer, backdrop && have_before ? before_windows : NULL, before_map, &before_steps);
        }
        scale = wide_screen_pointer_scale();
    } else {
        select_panel(1);
        int gx = 0, gy = 0;
        glide_offset(&gx, &gy);
        compose(rgba, pal, live, pointer);
        draw_texts(rgba, pal, gx, gy);
        if (!mouse_known) {
            cx = display_x(host_pointer.tip_x);
            cy = display_y(host_pointer.tip_y);
        }
        int shown = 0, other = 0;
        for (int i = 0; i < 64000; i++) {
            int mx = i % 320 + inset_x, my = i / 320 + inset_y;
            before_windows[i] = map.ui[i] ? WINDOW_HUD | live[i] : live[i];
            int inside = mx >= 0 && my >= 0 && mx < crop_w && my < crop_h;
            before_map[i] = inside && map.visible[my][mx] ? night ? lit[my][mx] : map.world[my][mx] : 0xFFFF;
            if (map.ui[i] || before_map[i] == 0xFFFF) continue;
            shown++;
            other += before_map[i] != live[i];
        }
        /* (a window's last picture, its place in the game's list already gone: the creation board, after a new character's DONE.
         * What stands under the next window is the map all the same) */
        int not_map = 2*other > shown;
        if (not_map)
            for (int i = 0; i < 64000; i++) before_windows[i] = map.ui[i] ? WINDOW_HUD | map.ui_colour[i] : before_map[i];
        if (not_map || !have_before || before_x != picture.camera_x || before_y != picture.camera_y) window_steps(&before_steps, NULL);
        if (!not_map) window_steps(&before_steps, live);
        before_x = picture.camera_x;
        before_y = picture.camera_y;
        have_before = 1;
    }
    if (!fallback && !modal && (picture.shake_x || picture.shake_y)) shake_canvas(rgba, picture.shake_x*zoom/4, picture.shake_y*zoom/4);
    select_panel(!fallback && !modal);
    draw_x = cx;
    draw_y = cy;
    draw_scale = scale;
    if (!fallback && stats && ravager) sampled_sequence = map.sequence;
    SDL_UnlockMutex(lock);
    return 1;
}

/* The picture's palette, or while the picture fades the one the pointer had before it. */
static const uint32_t *pointer_palette(void)
{
    static PointerColours kept;
    const uint32_t *colours = wide_pointer_colours(&kept, &host_pointer, report_palette, host_us()/1000);
    host_pointer.steady = colours != report_palette;
    return colours;
}

void wide_page_pointer(uint32_t *dots, int *dx, int *dy)
{
    uint32_t now[256];
    const uint32_t *colours = now;
    WidePointer p = lock ? host_pointer : completed;
    if (lock) { colours = pointer_palette(); p.steady = host_pointer.steady; }
    else wide_vga_palette(now);
    if (!p.have_shape) wide_pointer_initial(&p, colours);
    for (int y = 0; y < WIDE_POINTER_MAX; y++)
        for (int x = 0; x < WIDE_POINTER_MAX; x++)
            dots[y*WIDE_POINTER_MAX + x] = p.mask[y][x] ? wide_pointer_dot(&p, x, y, colours) | 0xFF000000u : 0;
    *dx = p.dx;
    *dy = p.dy;
}

/* Headless runs and the game's own snapshots have no SDL window. */
int wide_present(uint32_t *rgba)
{
    static int shown;
    int fresh = wide_background(rgba, 0);
    if (fresh < 0) return shown;
    if (check_shown && shown_asked) {
        fprintf(stderr, "[wide-shown] wrong=%u made=%u of=%u\n", shown_wrong, shown_made, shown_asked);
        shown_wrong = shown_made = shown_asked = 0;
    }
    if (fresh) draw_panel(rgba);
    if (fresh && report_own)
        wide_pointer_draw(&host_pointer, rgba, WIDE_OUTPUT_W, WIDE_OUTPUT_H, pointer_palette(),
                          draw_x, draw_y, draw_scale);
    return shown = fresh;
}

/* Save only the rectangle covered by the log. panel_picture bounds it
 * to the native 320x200 screen, at the interface's fixed 5x scale. */
static uint32_t panel_under[320*200*25];
static void panel_background(uint32_t *rgba, int restore)
{
    int w = 5*display_panel.w, h = 5*display_panel.h;
    for (int y = 0; y < h; y++) {
        uint32_t *row = rgba + (WIDE_OUTPUT_H-h+y)*WIDE_OUTPUT_W + display_panel.x;
        if (restore) memcpy(row, panel_under+y*w, w*sizeof *row);
        else memcpy(panel_under+y*w, row, w*sizeof *row);
    }
}

int wide_window_background(uint32_t *rgba)
{
    static int shown;
    int fresh = wide_background(rgba, 1);
    if (fresh >= 0) shown = fresh;
    return shown;
}

/* Keep the canvas clean between uploads. Save only the rectangle under
 * this layer, including any pixels clipped by the canvas edge. */
enum { POINTER_SIDE = WIDE_POINTER_MAX * WINDOW_SCALE };
static uint32_t under[POINTER_SIDE][POINTER_SIDE];
static SDL_Rect covered;

void wide_window_overlays(uint32_t *rgba, int inside, int x, int y)
{
    panel_background(rgba, 0);
    draw_panel(rgba);
    covered.h = 0;
    if (!inside || !report_own) return;
    int side = WIDE_POINTER_MAX * draw_scale;
    SDL_Rect area = { x + host_pointer.dx * draw_scale, y + host_pointer.dy * draw_scale, side, side };
    SDL_Rect canvas = { 0, 0, WIDE_OUTPUT_W, WIDE_OUTPUT_H };
    if (side > POINTER_SIDE || !SDL_IntersectRect(&area, &canvas, &covered)) return;
    for (int i = 0; i < covered.h; i++)
        memcpy(under[i], rgba + (covered.y+i)*WIDE_OUTPUT_W + covered.x, covered.w * sizeof *rgba);
    wide_pointer_draw(&host_pointer, rgba, WIDE_OUTPUT_W, WIDE_OUTPUT_H, pointer_palette(), x, y, draw_scale);
    ptest_drawn(x, y, draw_scale);
}

void wide_window_restore(uint32_t *rgba)
{
    for (int i = 0; i < covered.h; i++)
        memcpy(rgba + (covered.y+i)*WIDE_OUTPUT_W + covered.x, under[i], covered.w * sizeof *rgba);
    panel_background(rgba, 1);
}

void wide_zoom_set(int quarters) { SDL_AtomicSet(&zoom_wanted, zoom_nearest(quarters)); }
int wide_zoom_get(void) { return SDL_AtomicGet(&zoom_wanted); }

/* Whether the map on show is drawn at the zoom asked for. */
int wide_zoom_settled(void)
{
    if (!lock) return 1;
    if (!window_lock()) return 0;
    int settled = zoom == SDL_AtomicGet(&zoom_wanted);
    SDL_UnlockMutex(lock);
    return settled;
}

/* The wheel zooms the map itself, not a window over it nor another screen,
 * and not over the combat log's panel: there the wheel scrolls the log (the
 * Loader's wheel hook reads it), and zooming as well shook the map under it.
 * (wx,wy) is the pointer on the canvas, or negative when not known.
 * Returns whether the zoom changed; the next map flip redraws at it. */
int wide_zoom_wheel(int steps, int wx, int wy)
{
    if (!lock || !steps) return 0;
    const uint8_t *pic;
    int px, py, pw, ph;
    if (wx >= 0 && wy >= 0 && panel_picture(200, &pic, &px, &py, &pw, &ph) && in_panel(wx, wy, pw, ph, log_left)) return 0;
    if (!window_lock()) return 0;
    int on_map = !fallback && map.ready && !wide_screen_open();
    SDL_UnlockMutex(lock);
    if (!on_map) return 0;
    int before = SDL_AtomicGet(&zoom_wanted), after = zoom_step(before, steps);
    SDL_AtomicSet(&zoom_asked_ms, (int)(unsigned)(host_us()/1000));
    SDL_AtomicSet(&zoom_wanted, after);
    return after != before;
}

/* A click on the map around the original view. The spot is kept in world coordinates.
 *
 * A walk goes there at once: the game's press is a stand-in, a point of its own 320x200 view near the edge on
 * the line to the spot, and where the game reads that point to send the party off (walk_beyond, on its thread)
 * it is given the spot itself, on the map beyond its view. Its own way finding does the rest: up to 80 steps,
 * more than the picture is wide at 2x. (Until 27 December 2026 the party was sent to the stand-in first. Where
 * that lay on a wall the game said NO PATH FROM HERE for clear floor in plain sight beyond it, above the view
 * most of all, where a wall's face hides the floor behind it.) With somebody or something at the spot, the
 * spot is clicked once more when the camera has brought it into the view (wide_rim_follow): the game finds
 * what is under its pointer there only. A new click, another pointer, an area change or ten seconds drop it.
 * A game whose walk was never asked for the point (another program's build) is sent on as before: the edge,
 * and after a second's standstill the edge again, five times at most. */
static struct { int pending, x, y, region, tries, still_x, still_y, turn, pointer, scroll; uint64_t deadline, still_since;
                int edge_x, edge_y, sent, named, thing, thing_x, thing_y, centred; } rim;
/* (EDGE: the stand-in pressed. SENT: the walk was given the spot. THING: what is there, or -1, last seen at THING_X,
 * THING_Y; NAMED: clicked by its name. CENTRED: the game's view was sent to the spot in one go, scroll_pass.) */

/* That is a walk's click, out of a fight. A spell, an attack or a look acts on the very spot the game is
 * given: a Conjure Fire Elemental aimed at the outer map came at the view's edge instead. So with another
 * pointer than the walk's, and in a fight with any, the game scrolls first: its point is held at its own
 * screen's edge on the spot's side, as a hand would, till the spot is in the view and the map still. Then
 * the spot itself is clicked, once. With the picture standing still (wide_still.h) the view goes there in one go
 * instead (scroll_pass), and scrolls only if the main loop hasn't seen to that in half a second. */
enum { WALK_POINTER = 1, SCROLL_STILL_US = 200000, CENTRED_US = 50000, CENTRE_WAIT_US = 500000 };
static int pointer_mode(void) { return ds ? mem_read16(g_cpu, ds, ravager ? 0x1440 : 0x11B8) : WALK_POINTER; }
/* Another pointer taken up since a click made with WAS: the click is dropped, a walk's too (its spot, once in
 * the view, was attacked with the sword a right click had changed the arrow to on the way). 0 is no choice of
 * the player's: the sequel puts it there while it moves its map to a spot, and the pointer back after. */
static int other_pointer(int was) { int now = pointer_mode(); return now && now != was; }

/* Whose turn it is (out of a fight, the leader), and whether a fight is on: a click waiting for the map is
 * that one's alone. The next member walked off for it when the turn had passed. */
static int whose_turn(void)
{
    if (!ds) return 0;
    return fight_on() << 16 | mem_read16(g_cpu, ds, ravager ? 0x426D : 0x4979);
}
/* (a left click the busy map could not take, kept: wide_left_click) */
static struct { int on, wx, wy, region, window; uint64_t since; } click_later;
enum { RIM_IN = 4 };                         /* (how far in from the view's edge a spot is clicked itself) */
static int seen_region = -1, seen_window;   /* (the map's area and whether a window was up, when last seen) */

static int rim_open(int x, int y)
{
    return x >= 0 && y >= 0 && x < 320 && y < 200 && !map.ui[y*320 + x];
}

/* The figures and things within the game's view in a fight, a few pixels round each: the game's point for a hand
 * beyond the view is kept off them (wide_rim_point). It lay on whoever stood where the line met the view's edge,
 * and the game lit that one and the Loader gave its chance to hit, with the hand on another foe (27 December 2026). */
enum { RIM_ROUND = 3, RIM_BOXES = 64 };
static TextBox rim_box[RIM_BOXES];
static int rim_boxes;
static void rim_figures(void)
{
    rim_boxes = 0;
    if (!ds || !fight_on()) return;
    Things g = things(g_cpu);
    for (unsigned n = 0; n < (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX) && rim_boxes < RIM_BOXES; n++) {
        if (thing_rest(g, n).how == THING_NOWHERE) continue;
        ThingPlace p = thing_place(g, n);
        int rise = (int8_t)mem_read8(g_cpu, ds, thing_at(g, n) + (ravager ? 0x0E : 0x0D));
        TextBox b = {p.x - map.camera_x - RIM_ROUND, p.y - rise - map.camera_y - RIM_ROUND, 0, 0};
        b.x1 = b.x0 + p.w + 2*RIM_ROUND;
        b.y1 = b.y0 + p.h + 2*RIM_ROUND;
        if (b.x1 > 0 && b.y1 > 0 && b.x0 < 320 && b.y0 < 200) rim_box[rim_boxes++] = b;
    }
}
static int rim_clear(int x, int y)
{
    for (int i = 0; i < rim_boxes; i++)
        if (x >= rim_box[i].x0 && x < rim_box[i].x1 && y >= rim_box[i].y0 && y < rim_box[i].y1) return 0;
    return 1;
}

/* The wide view draws the combat log's panel at the canvas's corner, and the map where the panel lies in the
 * game's own screen: the expanded log's 130 rows cover the view's middle there. A point of the map in that
 * rectangle is given to the game as it is, and the game told that it is not the log's (wide_place; panel.c's
 * panel_event_begin): the mod's helper kept every press there for the log, so foes in the middle of the picture
 * could be neither pointed at nor attacked (the playtest of 27 December 2026; before, #237, #246 and #250 sent
 * the party towards such a spot, and a fight scrolled the map to and fro for it).
 * given: what the last point given was: the map's own (0), the panel's own with the hand on it, or a stand-in. */
enum { GIVEN_PANEL = 1, GIVEN_STAND_IN };
static int given;
int wide_place(int x, int y)
{
    const uint8_t *pic;
    int px, py, pw, ph;
    int off_log = given != GIVEN_PANEL && panel_picture(200, &pic, &px, &py, &pw, &ph) &&
                  x >= px && x < px+pw && y >= py && y < py+ph;
    int hand = map.ready && !fallback && mouse_known && mouse_wx >= 0 && mouse_wy >= 0 && mouse_wx < WIDE_OUTPUT_W && mouse_wy < WIDE_OUTPUT_H;
    return (off_log ? POINT_OFF_LOG : 0) | (given == GIVEN_STAND_IN ? POINT_STANDS_IN : 0) |
           (hand ? point_hand(zoom_to_crop(mouse_wx, zoom), zoom_to_crop(mouse_wy, zoom)) : 0);
}

/* Whether view point (NX,NY) is ground the game cannot be given: outside its own view, or in it under its
 * interface (map.ui; drawn at the canvas's own 5x place, so the map shows at the native one). The hand is
 * not on the interface here: wide_mouse took that. */
static int ground_out_of_reach(int nx, int ny) { return !rim_open(nx, ny); }

/* The open view point nearest the edge on the line from the middle to (tx,ty), off every figure of rim_box,
 * kept ml, mt, mr and mb pixels in from the left, top, right and bottom. */
static int rim_edge_within(int tx, int ty, int ml, int mt, int mr, int mb, int *x, int *y)
{
    double dx = tx-160, dy = ty-100, t = 1;
    if (160+dx > 319-mr) t = (319-mr-160)/dx;
    if (160+dx < ml && (ml-160)/dx < t) t = (ml-160)/dx;
    if (100+dy > 199-mb && (199-mb-100)/dy < t) t = (199-mb-100)/dy;
    if (100+dy < mt && (mt-100)/dy < t) t = (mt-100)/dy;
    int ideal_x = 160 + (int)(dx*t), ideal_y = 100 + (int)(dy*t);
    for (; t > 0.05; t -= 0.02) {
        int ex = 160 + (int)(dx*t), ey = 100 + (int)(dy*t);
        if (rim_open(ex, ey) && rim_clear(ex, ey)) { *x = ex; *y = ey; return 1; }
    }
    /* Every point of that line covered: the open point within the margins nearest the line's end at the edge. */
    int best = -1;
    for (int vy = mt; vy <= 199-mb; vy++)
        for (int vx = ml; vx <= 319-mr; vx++) {
            if (map.ui[vy*320 + vx] || !rim_clear(vx, vy)) continue;
            int d = (vx-ideal_x)*(vx-ideal_x) + (vy-ideal_y)*(vy-ideal_y);
            if (best < 0 || d < best) { best = d; *x = vx; *y = vy; }
        }
    return best >= 0;
}

static int rim_edge(int tx, int ty, int *x, int *y) { return rim_edge_within(tx, ty, 6, 6, 6, 6, x, y); }

/* The window's edge, which scrolls the map (WIDE_SCROLL_EDGE): there the game is shown its own
 * screen's edge (edge_point: for window pixel W of SIZE on one axis, 0 or LAST; elsewhere V, kept
 * within LOW..HIGH). */
static int at_window_edge(int wx, int wy)
{
    return !edge_rests && (wx < WIDE_SCROLL_EDGE || wx >= WIDE_OUTPUT_W - WIDE_SCROLL_EDGE ||
                           wy < WIDE_SCROLL_EDGE || wy >= WIDE_OUTPUT_H - WIDE_SCROLL_EDGE);
}
static int edge_point(int w, int size, int last, int v, int low, int high)
{
    if (edge_rests) return v < low ? low : v > high ? high : v;
    return w < WIDE_SCROLL_EDGE ? 0 : w >= size - WIDE_SCROLL_EDGE ? last : v < low ? low : v > high ? high : v;
}

/* The map's squares, 16 dots each way: whether the way finding may end on square (TX,TY), the game's own test (bit
 * 40h: walls, shut doors, furniture and whoever stands there). */
enum { SQUARES_ACROSS = 128, SQUARES_DOWN = 98, SQUARE_BARRED = 0x40 };
static int alt_held(void) { return mem_read8(g_cpu, 0x40, 0x17) & 8; }

/* A thing whose name, one of those Alt shows, is at window point (WX,WY): its number, else -1. The game's own click on
 * a name (the helper's NAME_HIT) knows those in its own view. */
static int named_at(int wx, int wy)
{
    if (!alt_held() || fight_on()) return -1;
    for (int i = 0; i < TEXT_SLOTS; i++) {
        TextBox b = text_place[i];
        if (picture.texts.slot[i].number && wx >= b.x0 && wx < b.x1 && wy >= b.y0 && wy < b.y1) return picture.texts.slot[i].thing;
    }
    return -1;
}

/* The spot of a thing clicked by its name: its picture's middle, wherever it is now. In the game's view with its name
 * still up, the name's (*X, *Y from the camera): that click is the thing's though somebody stands in front. */
static void named_spot(int cam_x, int cam_y, int *x, int *y)
{
    ThingPlace p = thing_place(things(g_cpu), rim.thing);
    int rise = (int8_t)mem_read8(g_cpu, ds, thing_at(things(g_cpu), rim.thing) + (ravager ? 0x0E : 0x0D));
    rim.x = p.x + p.w/2; rim.y = p.y - rise + p.h/2;
    *x = rim.x - cam_x; *y = rim.y - cam_y;
    for (int i = 0; alt_held() && i < TEXT_SLOTS; i++) {
        const FightText *f = &picture.texts.slot[i];
        if (!f->number || !f->put || f->thing != rim.thing) continue;
        int nx = f->put_x + f->w/2 - cam_x, ny = f->put_y + f->h/2 - cam_y;
        if (nx >= RIM_IN && ny >= RIM_IN && nx < 320-RIM_IN && ny < 200-RIM_IN && rim_open(nx, ny)) { *x = nx; *y = ny; }
    }
}

/* The game can be clicked at (X,Y) of its own view: on the map, clear of its icons and boxes. */
static int in_reach(int x, int y) { return x >= RIM_IN && y >= RIM_IN && x < 320-RIM_IN && y < 200-RIM_IN && rim_open(x, y); }

static int square_open(CPU *cpu, int tx, int ty)
{
    unsigned at = ravager ? 0x538 : 0x556, off = mem_read16(cpu, ds, at), seg = mem_read16(cpu, ds, at+2);
    if (!seg || tx < 0 || ty < 0 || tx >= SQUARES_ACROSS || ty >= SQUARES_DOWN) return 0;
    return !(mem_read8(cpu, seg, (uint16_t)(off + ty*SQUARES_ACROSS + tx)) & SQUARE_BARRED);
}

/* The figure or thing whose picture's box lies over map spot (X,Y), the foremost, or -1; UNSEEN: of those only that the
 * game shows but has no picture loaded for (word 10h in Wake, 0Fh in Shattered Lands). */
static int foremost_over(CPU *cpu, int x, int y, int unseen)
{
    enum { SHOWN = 0x10, NO_PICTURE = 0xFFFF };
    Things g = things(cpu);
    int found = -1, lowest = INT_MIN;
    for (unsigned n = 0; n < (unsigned)(ravager ? RAV_THINGS_MAX : SL_THINGS_MAX); n++) {
        if (thing_rest(g, n).how == THING_NOWHERE) continue;
        if (unseen && (!(mem_read8(cpu, ds, thing_at(g, n)) & SHOWN) ||
                       mem_read16(cpu, ds, thing_at(g, n) + (ravager ? 0x10 : 0x0F)) != NO_PICTURE)) continue;
        ThingPlace p = thing_place(g, n);
        int top = p.y - (int8_t)mem_read8(cpu, ds, thing_at(g, n) + (ravager ? 0x0E : 0x0D));
        if (x >= p.x && x < p.x + p.w && y >= top && y < top + p.h && top + p.h > lowest) { found = (int)n; lowest = top + p.h; }
    }
    return found;
}

/* Any of them: a click there is made once more, on the spot itself, when it is in the view. */
static int thing_over(CPU *cpu, int x, int y) { return foremost_over(cpu, x, y, 0); }

/* The clicked spot goes along with whoever stood there, when they walk on before the click comes. */
static void follow_thing(void)
{
    if (rim.named || rim.thing < 0) return;
    ThingPlace p = thing_place(things(g_cpu), rim.thing);
    rim.x += p.x - rim.thing_x; rim.y += p.y - rim.thing_y;
    rim.thing_x = p.x; rim.thing_y = p.y;
}

/* Map spot (*X,*Y), or the middle of the open square nearest it when nobody can stand there; 0 with none within three. */
static int open_spot(CPU *cpu, int *x, int *y)
{
    enum { NEAREST_SQUARES = 3 };
    int tx = *x >> 4, ty = *y >> 4, best = -1;
    if (square_open(cpu, tx, ty)) return 1;
    for (int dy = -NEAREST_SQUARES; dy <= NEAREST_SQUARES; dy++)
        for (int dx = -NEAREST_SQUARES; dx <= NEAREST_SQUARES; dx++)
            if (square_open(cpu, tx+dx, ty+dy) && (best < 0 || dx*dx + dy*dy < best)) {
                best = dx*dx + dy*dy; *x = (tx+dx)*16 + 8; *y = (ty+dy)*16 + 8;
            }
    return best >= 0;
}

/* What the pointer is on beyond the game's view, for the game's routine that chooses its picture: that routine asks its
 * finder (the thing at a point of the screen), which knows the game's own view only and said nobody was there, so the
 * look pointer kept its ring over people the party could look at. */
enum { NO_THING = 0xFFFF, LOOK_POINTER = 2, LOOK_SQUARES = 20 };
static struct { int asked; uint16_t x, y, thing; } far_thing;

/* A far routine of the game called with N words, the first pushed last; its AX. */
static uint16_t ask_game(CPU *cpu, uint32_t file_place, const uint16_t *word, int n)
{
    recomp_fn routine = dispatch_lookup(g_game->entry_cs*16u + file_place);
    if (!routine) return NO_THING;
    CPU saved = *cpu;
    while (n--) push16(cpu, word[n]);
    push16(cpu, saved.cs);
    push16(cpu, 0xffff);
    routine(cpu);
    uint16_t answer = cpu->ax;
    *cpu = saved;
    return answer;
}

/* The thing at map spot (X,Y) by the game's own finder, its view put with the spot in its corner for this once: there,
 * since the mod's helper looks at the same point for a name Alt shows in the real view. The finder leaves the bounds of
 * the view it was given (four words) and which entries of the draw list are in it (two): put back. */
static uint16_t find_there(CPU *cpu, int x, int y)
{
    static const uint16_t left[2][6] = { {0x5744, 0x5746, 0x5748, 0x574A, 0x57C8, 0x57CA}, {0x6563, 0x6565, 0x6567, 0x6569, 0x656F, 0x6571} };
    uint16_t was[6], ask[4] = { (uint16_t)x, (uint16_t)y, 0, 0 };
    for (int i = 0; i < 6; i++) was[i] = mem_read16(cpu, ds, left[ravager][i]);
    uint16_t found = ask_game(cpu, ravager ? 0x24BBD : 0x20752, ask, 4);
    for (int i = 0; i < 6; i++) mem_write16(cpu, ds, left[ravager][i], was[i]);
    return found;
}

/* How far thing N is from the party's leader in squares, as the game counts for TOO FAR AWAY. */
static int squares_off(CPU *cpu, unsigned n)
{
    unsigned leader = mem_read16(cpu, (uint16_t)(g_game->entry_cs + (ravager ? 0x3C13 : 0x3781)), 0x369), at = ravager ? 0x0A : 0x09;
    uint16_t from = thing_at(things(cpu), leader), to = thing_at(things(cpu), n);
    uint16_t ask[4] = { (uint16_t)(mem_read16(cpu, ds, from+at) >> 4), (uint16_t)(mem_read16(cpu, ds, from+at+2) >> 4),
                        (uint16_t)(mem_read16(cpu, ds, to+at) >> 4), (uint16_t)(mem_read16(cpu, ds, to+at+2) >> 4) };
    return (int16_t)ask_game(cpu, ravager ? 0xB0BC : 0x898C, ask, 4);
}

/* That routine entered (PORT_WIDE_TEXT 15; at SS:SP+4 the point's x and y): with a stand-in at the view's edge it said
 * "no way" of a wall there while the hand was on clear floor beyond. It is given the spot under the hand, and its
 * finder's answer is made ready (wide_far_thing). The rest is the routine's own: walls between, what can be used, a
 * weapon's reach. It has no word on the distance, which can't be too far in its own view: over somebody too far to be
 * looked at, the answer is nobody. */
static void pointer_beyond(CPU *cpu)
{
    enum { POINT = 4 };
    far_thing.asked = 0;
    if (cpu->ds != ds) return;
    game_lock(__func__);
    int beyond = given == GIVEN_STAND_IN && mouse_known && map.ready && !fallback &&
                 mouse_wx >= 0 && mouse_wy >= 0 && mouse_wx < WIDE_OUTPUT_W && mouse_wy < WIDE_OUTPUT_H;
    int x = world_left + zoom_to_crop(mouse_wx, zoom), y = world_top + zoom_to_crop(mouse_wy, zoom);
    int known = beyond ? named_at(mouse_wx, mouse_wy) : -1;
    /* (clicked already, the map on its way there: the thing clicked, though it moves off from under the hand) */
    int clicked = rim.pending && rim.scroll && rim.thing >= 0 && map.ready && !fallback;
    if (clicked) { known = rim.thing; x = rim.x; y = rim.y; }
    SDL_UnlockMutex(lock);
    if (!beyond && !clicked) return;
    uint16_t thing = known >= 0 ? (uint16_t)known : find_there(cpu, x, y);
    /* (the game loads a thing's picture when its view first comes near, and its finder passes over one without) */
    if (thing == NO_THING) { int unseen = foremost_over(cpu, x, y, 1); if (unseen >= 0) thing = (uint16_t)unseen; }
    if (thing != NO_THING && pointer_mode() == LOOK_POINTER && squares_off(cpu, thing) > LOOK_SQUARES) thing = NO_THING;
    /* (a bed or a haystack is nobody to the finder: a walk clicked there goes to the floor beside it) */
    if (thing == NO_THING && pointer_mode() == WALK_POINTER && thing_over(cpu, x, y) >= 0) open_spot(cpu, &x, &y);
    far_thing.x = (uint16_t)(x - (int16_t)mem_read16(cpu, ds, camera));
    far_thing.y = (uint16_t)(y - (int16_t)mem_read16(cpu, ds, camera+2));
    far_thing.thing = thing;
    far_thing.asked = 1;
    mem_write16(cpu, cpu->ss, (uint16_t)(cpu->sp + POINT), far_thing.x);
    mem_write16(cpu, cpu->ss, (uint16_t)(cpu->sp + POINT + 2), far_thing.y);
}

/* The game's finder entered (at SS:SP+4 the camera's x and y and the point's): 1 when the pointer's routine asks about
 * the spot it was given above, with the answer in AX, and the finder returns at once. */
int wide_far_thing(CPU *cpu)
{
    enum { POINT = 8 };
    if (!far_thing.asked || cpu->ds != ds || mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + POINT)) != far_thing.x ||
        mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + POINT + 2)) != far_thing.y) return 0;
    far_thing.asked = 0;
    cpu->ax = far_thing.thing;
    return 1;
}

/* The game's routine that sends a member to a point of the screen, about to read it (PORT_WIDE_TEXT 14; at SS:SP+4
 * the member, x and y). When the point is the stand-in of a click beyond the view, it is given the clicked spot,
 * which may lie outside the screen: the routine adds the camera and works on the map from there. A spot nobody
 * can stand on (a person, a chest, a wall's face) becomes the open square nearest it, within three. */
enum { WALK_POINT = 4, FAR_WALK_US = 30000000 };
static void walk_beyond(CPU *cpu)
{
    if (!rim.pending || rim.scroll || rim.sent || map.region != rim.region) return;
    int x = (int16_t)mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + WALK_POINT + 2));
    int y = (int16_t)mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + WALK_POINT + 4));
    if (abs(x - rim.edge_x) > 1 || abs(y - rim.edge_y) > 1) return;      /* (some other walk's) */
    int spot_x = rim.x, spot_y = rim.y;
    if (!open_spot(cpu, &spot_x, &spot_y)) return;              /* (nowhere near it: the stand-in, as before) */
    mem_write16(cpu, cpu->ss, (uint16_t)(cpu->sp + WALK_POINT + 2), (uint16_t)(spot_x - (int16_t)mem_read16(cpu, ds, camera)));
    mem_write16(cpu, cpu->ss, (uint16_t)(cpu->sp + WALK_POINT + 4), (uint16_t)(spot_y - (int16_t)mem_read16(cpu, ds, camera+2)));
    rim.sent = 1;
    rim.deadline = host_us() + FAR_WALK_US;
    if (!rim.named && rim.thing < 0) rim.pending = 0;      /* (bare ground: the party is on its way, all done) */
    if (stats) fprintf(stderr, "[wide-rim] walk to %d,%d for %d,%d%s\n", spot_x, spot_y, rim.x, rim.y,
                       rim.pending ? ", then a click there" : "");
}

int wide_rim_click(int wx, int wy, int *x, int *y)
{
    if (!lock || !window_lock()) return 0;
    int done = 0;
    rim.pending = 0;
    if (!fallback && map.ready && !wide_screen_open() &&
        wx >= 0 && wy >= 0 && wx < WIDE_OUTPUT_W && wy < WIDE_OUTPUT_H) {
        int cx = zoom_to_crop(wx, zoom), cy = zoom_to_crop(wy, zoom);
        int nx = cx-inset_x, ny = cy-inset_y, named = ground_out_of_reach(nx, ny) ? named_at(wx, wy) : -1;
        int spot_x = world_left + cx, spot_y = world_top + cy;
        if (named >= 0) {
            rim.thing = named;
            named_spot(map.camera_x, map.camera_y, &nx, &ny);
            spot_x = rim.x; spot_y = rim.y;
        }
        /* (or a spot of the view itself the game cannot be sent to: the ground at the native place of the
         *  icons and the status box. The party is sent towards it, on the line from the middle, as to a
         *  spot outside, and the spot clicked once it is open.) */
        if (map.visible[cy][cx] && (named >= 0 || ground_out_of_reach(nx, ny)) && rim_edge(nx, ny, x, y)) {
            rim.x = spot_x;
            rim.y = spot_y;
            rim.named = named >= 0;
            rim.thing = rim.named ? named : thing_over(g_cpu, spot_x, spot_y);
            if (rim.thing >= 0) { ThingPlace p = thing_place(things(g_cpu), rim.thing); rim.thing_x = p.x; rim.thing_y = p.y; }
            rim.region = map.region;
            rim.tries = 1;
            rim.centred = 0;
            rim.edge_x = *x;
            rim.edge_y = *y;
            rim.sent = 0;
            rim.turn = whose_turn();
            rim.pointer = pointer_mode();
            rim.scroll = rim.pointer != WALK_POINTER || rim.turn >> 16;
            rim.still_x = map.camera_x;
            rim.still_y = map.camera_y;
            rim.still_since = host_us();
            rim.deadline = rim.still_since + 10000000;
            rim.pending = 1;
            given = GIVEN_STAND_IN;
            done = !rim.scroll;             /* (to scroll to: wide_rim_follow holds the game's point) */
            if (stats) fprintf(stderr, "[wide-rim] click %d,%d: world %d,%d, %s %d,%d\n", wx, wy, rim.x, rim.y,
                               rim.scroll ? "scrolled to, not" : "edge", *x, *y);
        }
    }
    SDL_UnlockMutex(lock);
    return done;
}

int wide_rim_point(int wx, int wy, int *x, int *y)
{
    if (!lock || !window_lock()) return 0;
    int found = 0;
    if (!fallback && map.ready && !wide_screen_open() &&
        wx >= 0 && wy >= 0 && wx < WIDE_OUTPUT_W && wy < WIDE_OUTPUT_H) {
        int cx = zoom_to_crop(wx, zoom), cy = zoom_to_crop(wy, zoom);
        int nx = cx-inset_x, ny = cy-inset_y;
        /* (far enough in that the game's pointer, hanging right and down from its point,
         * is drawn whole, in the mode the game is in) */
        found = map.visible[cy][cx] && ground_out_of_reach(nx, ny);
        if (found) {
            rim_figures();
            found = rim_edge_within(nx, ny, 16, 16, WIDE_POINTER_MAX+2, WIDE_POINTER_MAX+2, x, y);
            rim_boxes = 0;                  /* (a click's walk minds the ground alone) */
            if (!found) found = rim_edge_within(nx, ny, 16, 16, WIDE_POINTER_MAX+2, WIDE_POINTER_MAX+2, x, y);
        }
        /* At the window's edge the game is shown its own screen's edge there, so it scrolls
         * the map as at its own edge; anywhere else in the outer map it is not (the point
         * stays a few pixels in, as for a click). */
        if (found && at_window_edge(wx, wy)) {
            *x = edge_point(wx, WIDE_OUTPUT_W, 319, nx, 0, 319);
            *y = edge_point(wy, WIDE_OUTPUT_H, 199, ny, 0, 199);
        }
        if (found) given = GIVEN_STAND_IN;
        if (found) ptest_answer(at_window_edge(wx, wy) ? "rim-edge" : "rim");
    }
    SDL_UnlockMutex(lock);
    return found;
}

/* The player's own scrolling at the map's edge. The wide picture shows more than the game's 320x200 view and stands
 * still once it meets the edge, but the game scrolled on until its own small view got there, 320 dots further at 2x,
 * with nothing to see; the way back had to use those up first (Daaki, 27 December 2026). So the camera stops where
 * the picture does: at the window's edge (the mouse, the right stick) the game is told of no edge there, and a drag
 * with the wheel goes no further. The view may still stand beyond, with the party there, or to click a spot at the
 * map's edge (rim.scroll): scrolling back then starts from where the picture is. */
typedef struct { int x0, x1, y0, y1; } CameraRange;     /* the camera's places that move the picture, in the game's steps of 8; both ends the same: none do */
static struct { int on, x, y, out_x, out_y, was_x, was_y, apart_x, apart_y; } held_map;   /* the wheel's drag: the camera it asks for, the point given, the hand; the game's view from there at its start */
static int held_map_on(void) { return held_map.on; }

static CameraRange camera_range(void)
{
    PictureRange p = picture_range();
    CameraRange r = {p.x0 - p.left, p.x1 + p.left, p.y0 - p.up, p.y1 + p.down};
    if (r.x0 < r.x1) { r.x0 &= ~7; r.x1 = (r.x1 + 7) & ~7; }
    if (r.y0 < r.y1) { r.y0 &= ~7; r.y1 = (r.y1 + 7) & ~7; }
    return r;
}

static int within(int v, int low, int high) { return v < low ? low : v > high ? high : v; }
/* The picture's camera no further out than the picture goes. H or a new area leaves it at the game's own place, which
 * near the map's edge is beyond that, and the player's scrolling, held within it, then never met it: the edge of the
 * window moved nothing (27 December 2026). */
static void still_within(void)
{
    CameraRange r = camera_range();
    still.x = within(still.x, r.x0, r.x1);
    still.y = within(still.y, r.y0, r.y1);
}

/* Which way the hand at the window's edge scrolls, -1, 0 or 1 across and down. */
static void edge_way(int *x, int *y)
{
    *x = *y = 0;
    if (!mouse_known || mouse_wx < 0 || mouse_wy < 0 || !at_window_edge(mouse_wx, mouse_wy)) return;
    *x = mouse_wx < WIDE_SCROLL_EDGE ? -1 : mouse_wx >= WIDE_OUTPUT_W - WIDE_SCROLL_EDGE;
    *y = mouse_wy < WIDE_SCROLL_EDGE ? -1 : mouse_wy >= WIDE_OUTPUT_H - WIDE_SCROLL_EDGE;
}

static int scrolling_by_hand(void) { return map.ready && !fallback && !wide_screen_open() && !(rim.pending && rim.scroll); }

/* Which way the games scroll for a point (X,Y) of their screen at its edge: eight ways by the line from the middle, so
 * a point low on the right edge goes down as well (SL file 1E5F9h, 1CAB4h). 0 with a point off the edge. */
static int game_way(int x, int y, int *way_x, int *way_y)
{
    int dx = x-160, dy = y-100;
    *way_x = *way_y = 0;
    if (x > 0 && x < 318 && y > 0 && y < 199) return 0;
    if (abs(dy) > abs(dx)*50/160) *way_y = dy < 0 ? -1 : 1;
    if (abs(dx) > abs(dy)*80/100) *way_x = dx < 0 ? -1 : 1;
    return 1;
}
static int loop_way_x, loop_way_y;      /* (the last pass's of the map's main loop) */

/* The camera of the picture on show, which the player's scrolling starts from: the game's own view may stand elsewhere in
 * it (wide_still.h). A few dots between the two are the game's rounding. */
static int picture_camera(CPU *cpu, int *x, int *y)
{
    *x = (int16_t)mem_read16(cpu, ds, camera); *y = (int16_t)mem_read16(cpu, ds, camera+2);
    if (!still_on || !map.ready || (abs(*x - still.x) <= ROUNDING && abs(*y - still.y) <= ROUNDING)) return 0;
    *x = still.x; *y = still.y;
    return 1;
}
static void hand_scrolls(void) { hand_scrolls_till = host_us() + 300000; }

/* The camera (*X,*Y) as the player's scrolling WAY_X, WAY_Y may have it: no further out than the picture
 * goes. 1 if that moved it. */
static int scroll_kept(int *x, int *y, int way_x, int way_y)
{
    CameraRange r = camera_range();
    int was_x = *x, was_y = *y;
    if (r.x0 < r.x1 && ((way_x < 0 && *x > r.x1) || (way_x > 0 && *x < r.x0))) *x = within(*x, r.x0, r.x1);
    if (r.y0 < r.y1 && ((way_y < 0 && *y > r.y1) || (way_y > 0 && *y < r.y0))) *y = within(*y, r.y0, r.y1);
    return *x != was_x || *y != was_y;
}

/* The game's main loop asks where the pointer is (INT 33h, 03h), to scroll the map from its screen's edge: the way goes
 * by the hand's place in the window (the game's own view stands off the picture's middle near the map's edge: the foot
 * of the picture scrolled left as well), and with the picture at the map's edge one way, a point that scrolls the
 * other way alone, or none. */
void wide_scroll_stop(int *x, int *y)
{
    if (!lock || wide_drawing) return;
    int way_x, way_y;
    if (!game_way(*x, *y, &way_x, &way_y)) { loop_way_x = loop_way_y = 0; return; }
    game_lock(__func__);
    if (scrolling_by_hand() && !held_map.on && mouse_known && at_window_edge(mouse_wx, mouse_wy)) {
        CameraRange r = camera_range();
        int cx, cy, was_x = way_x, was_y = way_y, hand_x, hand_y;
        picture_camera(g_cpu, &cx, &cy);
        edge_way(&hand_x, &hand_y);
        game_way(hand_x ? (hand_x < 0 ? 0 : 319) : mouse_wx*320/WIDE_OUTPUT_W,
                 hand_y ? (hand_y < 0 ? 0 : 199) : mouse_wy*200/WIDE_OUTPUT_H, &way_x, &way_y);
        int go_x = r.x0 == r.x1 || (way_x < 0 ? cx <= r.x0 : cx >= r.x1) ? 0 : way_x;
        int go_y = r.y0 == r.y1 || (way_y < 0 ? cy <= r.y0 : cy >= r.y1) ? 0 : way_y;
        loop_way_x = way_x; loop_way_y = way_y;
        if (go_x != was_x || go_y != was_y) {
            if (go_x || go_y) { *x = !go_x ? 160 : go_x < 0 ? 0 : 319; *y = !go_y ? 100 : go_y < 0 ? 0 : 199; }
            else { *x = within(*x, 2, 316); *y = within(*y, 2, 197); }
        }
    } else if (scrolling_by_hand() && !held_map.on && mouse_known) {
        /* the hand is inside the window: the point is an old one, from a window that has closed since (a click right of a
         * talk box: 319), and the map would run to its corner till the mouse moved (27 December 2026) */
        loop_way_x = loop_way_y = 0;
        *x = within(*x, 2, 316); *y = within(*y, 2, 197);
    }
    SDL_UnlockMutex(lock);
}

/* Each pass of the map's main loop (PORT_WIDE_TEXT 16): a camera beyond the picture, when the player scrolls back from
 * there, is first put where the picture is, by the game's own routine (a point of the map, 1 to draw it). */
static void scroll_pass(CPU *cpu)
{
    static int moving;
    if (moving || cpu->ds != ds || !mem_read16(cpu, ds, ravager ? 0xD9C : 0xBB6)) return;
    SDL_AtomicAdd(&loop_passes, 1);
    recomp_fn centre = dispatch_lookup(g_game->entry_cs*16u + (ravager ? 0x1C7E3 : 0x19471));
    game_lock(__func__);
    int x, y, scrolls = (loop_way_x || loop_way_y) && scrolling_by_hand() && !held_map.on;
    int apart = picture_camera(cpu, &x, &y) && scrolls;
    int move = scrolling_by_hand() && !held_map.on && scroll_kept(&x, &y, loop_way_x, loop_way_y);
    move = centre && (move || apart);
    if (scrolls) hand_scrolls(); else hand_scrolls_till = 0;
    /* (a click on somebody beyond the game's view, for its look, talk or weapon: the view goes there in one go) */
    if (centre && still_on && rim.pending && rim.scroll && !rim.centred && map.region == rim.region && !wide_screen_open()) {
        rim.centred = 1;
        if (!in_reach(rim.x - map.camera_x, rim.y - map.camera_y)) { x = rim.x - 160; y = rim.y - 100; move = 1; }
    }
    overhead_click = 0;
    SDL_UnlockMutex(lock);
    if (!move) return;
    if (stats) fprintf(stderr, "[wide-scroll] camera %d,%d to %d,%d\n", (int16_t)mem_read16(cpu, ds, camera),
                       (int16_t)mem_read16(cpu, ds, camera+2), x, y);
    CPU saved = *cpu;
    moving = 1;
    cpu->flags &= ~FLAG_IF;         /* (the game draws its pointer from the mouse's interrupt: not in the middle of this) */
    push16(cpu, 1);
    push16(cpu, (uint16_t)(y + 100));
    push16(cpu, (uint16_t)(x + 160));
    push16(cpu, saved.cs);
    push16(cpu, 0xffff);
    centre(cpu);
    moving = 0;
    *cpu = saved;
}

/* That routine about to centre the view on a point (PORT_WIDE_TEXT 17; at SS:SP+4 its x and y) for the mod's helper, whose
 * drag and whose scrolling in a foe's turn go by it: no further than the picture. The game's own calls are left be: a
 * shot's flight is waited for in its own small view. Nor is the view drawn again where it is (the helper's VIEW_AGAIN,
 * for its combat log): in Shattered Lands each centring of a shot's flight ends in one. Put back where the picture is, the
 * view left the arrow outside it each time, and the fight stood still while the hand was at the edge or held the map
 * (1 January 2027). */
static void scroll_centre(CPU *cpu)
{
    enum { POINT = 4, STEP_MOST = 16 };
    if (overhead_click) { overhead_click = 0; follow_till = host_us() + FOLLOW_US; }
    if (!g_game->tsr_cs || mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + 2)) != g_game->tsr_code || !scrolling_by_hand()) return;
    int x = (int16_t)mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + POINT)) - 160;
    int y = (int16_t)mem_read16(cpu, cpu->ss, (uint16_t)(cpu->sp + POINT + 2)) - 100;
    int step_x = x - (int16_t)mem_read16(cpu, ds, camera), step_y = y - (int16_t)mem_read16(cpu, ds, camera+2);
    if (!step_x && !step_y) return;
    CameraRange r = camera_range();
    int way_x, way_y;
    edge_way(&way_x, &way_y);
    if (!held_map.on && !way_x && !way_y) return;
    if (held_map.on) { x = held_map.x; y = held_map.y; }
    else {
        int from_x, from_y;
        if (abs(step_x) > STEP_MOST || abs(step_y) > STEP_MOST) return;       /* (its own way back to the player's view) */
        if (picture_camera(cpu, &from_x, &from_y)) { x = from_x + step_x; y = from_y + step_y; }
    }
    hand_scrolls();
    if (held_map.on || way_x) x = r.x0 == r.x1 ? still.x : within(x, r.x0, r.x1);
    if (held_map.on || way_y) y = r.y0 == r.y1 ? still.y : within(y, r.y0, r.y1);
    hand_put_x = x; hand_put_y = y;
    mem_write16(cpu, cpu->ss, (uint16_t)(cpu->sp + POINT), (uint16_t)(x + 160));
    mem_write16(cpu, cpu->ss, (uint16_t)(cpu->sp + POINT + 2), (uint16_t)(y + 100));
}

/* The hand moved in a drag to map pixel (X,Y) of the window: what is past the picture's last place is not counted, so
 * that the map comes back with the hand's first move back. */
static void drag_moved(int x, int y)
{
    if (!held_map.on) {
        CameraRange r = camera_range();
        int from_x = still_on ? still.x : map.camera_x, from_y = still_on ? still.y : map.camera_y;
        held_map.x = within(from_x, r.x0, r.x1); held_map.y = within(from_y, r.y0, r.y1);
        held_map.out_x = x; held_map.out_y = y;
        held_map.apart_x = map.camera_x - held_map.x; held_map.apart_y = map.camera_y - held_map.y;
        held_map.on = 1;
    } else {
        CameraRange r = camera_range();
        int to_x = within(held_map.x - (x - held_map.was_x), r.x0, r.x1), to_y = within(held_map.y - (y - held_map.was_y), r.y0, r.y1);
        held_map.out_x -= to_x - held_map.x - held_map.apart_x; held_map.out_y -= to_y - held_map.y - held_map.apart_y;
        held_map.apart_x = held_map.apart_y = 0;
        held_map.x = to_x; held_map.y = to_y;
    }
    held_map.was_x = x; held_map.was_y = y;
}

/* H: leader_asked, above. */
void wide_centre_key(void) { centre_key = host_us(); }

void wide_drag_end(void)
{
    if (!lock) return;
    SDL_LockMutex(lock);
    held_map.on = 0;
    SDL_UnlockMutex(lock);
}

int wide_drag_point(int wx, int wy, int *x, int *y)
{
    if (!lock) return 0;
    static int was_on_map;
    if (!window_lock()) {
        /* (the map busy a moment: the drag's next move counts this one too) */
        if (was_on_map) { *x = held_map.on ? held_map.out_x : zoom_to_crop(wx, zoom); *y = held_map.on ? held_map.out_y : zoom_to_crop(wy, zoom); }
        return was_on_map;
    }
    int on_map = !fallback && map.ready && !wide_screen_open();
    if (on_map) {
        /* (in the map's pixels from the window's corner: the game's view moves in the window
         * where the map meets its edge, and the drag goes by the hand) */
        drag_moved(zoom_to_crop(wx, zoom), zoom_to_crop(wy, zoom));
        *x = held_map.out_x;
        *y = held_map.out_y;
        /* (the pointer drawn is ours, at the mouse: the game's is wherever the drag left it) */
        mouse_wx = wx; mouse_wy = wy; mouse_known = 1; mouse_off_game = 1;
        map.mouse_x = wx; map.mouse_y = wy; map.mouse_seen = 1;
    } else held_map.on = 0;
    was_on_map = on_map;
    SDL_UnlockMutex(lock);
    return on_map;
}

void wide_rim_cancel(void)
{
    if (!lock) return;
    click_later.on = 0;
    SDL_LockMutex(lock);         /* (held at most half a second by the game's thread: a pass gives up then) */
    rim.pending = 0;
    SDL_UnlockMutex(lock);
}

/* A left click on the wide picture: on the game's view, a window or the panel (wide_mouse), or on the map
 * around the view (wide_rim_click). 1 with the game's point to click in *X, *Y.
 *
 * A click made while the game's thread draws the map (a pass at 2x can take a quarter of a second) finds
 * the map busy: it was dropped, and the walk to an earlier click went on, in the other direction perhaps
 * (Codex, #238). Such a click is kept a second and a half and tried again at each turn of the window's loop
 * (wide_rim_follow), against the map as it is then; the walk to the earlier one is dropped at once. A newer
 * click replaces it, and a window opened or an area changed meanwhile drops it. */

static int left_click(int wx, int wy, int *x, int *y, uint64_t since)
{
    unsigned misses = window_lock_misses;
    click_later.on = 0;
    /* Each step in turn: the shop's shelf and the creation panel, the view and the windows over it (the
     * combat log's panel among them), then the map around the view. A step that could not have the map
     * says nothing about where the click was: the next must not take it as outside that step (a press of
     * the expanded log's minus, its hit test timed out, then walked the party right as a click on the
     * ground beside the panel, Codex #245). So once the map is missed the click is kept whole, and tried
     * again from the first step. */
    if (wide_shop_press(wx, wy, 1)) { wide_rim_cancel(); return 0; }
    if (lock && window_lock_misses != misses) goto keep;
    if (wide_mouse(wx, wy, x, y)) { wide_rim_cancel(); return 1; }
    if (lock && window_lock_misses != misses) goto keep;
    if (wide_rim_click(wx, wy, x, y)) return 1;
    if (lock && window_lock_misses != misses) goto keep;
    return 0;
keep:
    rim.pending = 0;                           /* (the window's thread's alone: the earlier walk is over) */
    click_later.on = 1; click_later.wx = wx; click_later.wy = wy; click_later.since = since;
    click_later.region = seen_region; click_later.window = seen_window;
    if (stats) fprintf(stderr, "[wide-rim] click %d,%d: the map busy, kept\n", wx, wy);
    return 0;
}

/* The games never show a map's first row and column (their view stops 16 pixels in), and five ways out in the two games lie
 * there alone: Wake's tunnel under the Cloud Tops is one. A click goes no further than the square before it, so the party
 * stood in front of a way out nobody could see or click (the playtest of 2026-12-27). A walk's click on the squares before
 * one is kept here, and once the leader stands there the arrow key's step is made for the player. */
static struct { int on, region, turn, left, first, last; uint64_t until, still; int col, row; } way_out;
/* Whether one of the area's STEPS lies in the hidden row (or column, LEFT) alone, at ALONG. Its first and last square in *FIRST,
 * *LAST. */
static int step_beyond(int left, int along, int *first, int *last)
{
    Step s = {0};
    while (next_step(g_cpu, &s)) {
        int from = left ? s.row : s.col;
        if ((left ? s.col : s.row) || (left ? s.w : s.h) != 1 || along < from || along >= from + (left ? s.h : s.w)) continue;
        *first = from;
        *last = from + (left ? s.h : s.w) - 1;
        return 1;
    }
    return 0;
}

static void look_for_way_out(int wx, int wy)
{
    way_out.on = 0;
    if (!lock || !ds || !window_lock()) return;
    int col = (world_left + zoom_to_crop(wx, zoom)) / 16, row = (world_top + zoom_to_crop(wy, zoom)) / 16;
    int walk = !fallback && map.ready && !wide_screen_open() && pointer_mode() == WALK_POINTER && !(whose_turn() >> 16);
    way_out.region = map.region;
    SDL_UnlockMutex(lock);
    if (!walk) return;
    if (row == 1 && step_beyond(0, col, &way_out.first, &way_out.last)) way_out.left = 0;
    else if (col == 1 && step_beyond(1, row, &way_out.first, &way_out.last)) way_out.left = 1;
    else return;
    way_out.turn = whose_turn();
    way_out.until = host_us() + 15000000;
    way_out.still = 0;
    way_out.on = 1;
}

/* 1 for a step up, 2 for a step left, once the leader stands before the way out clicked; 0 for none (yet). */
int wide_way_out(void)
{
    enum { STILL_US = 250000 };
    if (!way_out.on) return 0;
    uint64_t now = host_us();
    int leader = whose_turn();
    if (now > way_out.until || leader != way_out.turn || leader > 3 || pointer_mode() != WALK_POINTER ||
        mem_read16(g_cpu, ds, screen_offset) != 1 || mem_read16(g_cpu, ds, region_offset) != way_out.region) {
        way_out.on = 0;
        return 0;
    }
    unsigned feet = ravager ? 0x67C5 + leader*0x25 : 0x669D + leader*32;
    int col = mem_read16(g_cpu, ds, feet) / 16, row = mem_read16(g_cpu, ds, feet+2) / 16;
    if (col != way_out.col || row != way_out.row || !way_out.still) { way_out.col = col; way_out.row = row; way_out.still = now; }
    int along = way_out.left ? row : col, before = way_out.left ? col : row;
    if (before != 1 || along < way_out.first || along > way_out.last || now - way_out.still < STILL_US) return 0;
    way_out.on = 0;
    if (stats) fprintf(stderr, "[wide] the way out beyond the map's edge at %d,%d\n", col, row);
    return 1 + way_out.left;
}

int wide_left_click(int wx, int wy, int *x, int *y)
{
    look_for_way_out(wx, wy);
    return left_click(wx, wy, x, y, host_us());
}

/* The game's point that scrolls the map till view point (NX,NY) is open: its screen's edge on that side.
 * For a point in the view under the game's interface, the edge it moves away from it by. */
static void scroll_point(int nx, int ny, int *x, int *y)
{
    int in_view = nx >= RIM_IN && ny >= RIM_IN && nx < 320-RIM_IN && ny < 200-RIM_IN;
    *x = nx < RIM_IN ? 0 : nx >= 320-RIM_IN ? 319 : in_view ? 160 : nx;
    *y = ny < RIM_IN ? 0 : ny >= 200-RIM_IN ? 199 : in_view ? (ny < 100 ? 0 : 199) : ny;
}

/* What moves as long as a walk to a clicked spot goes on: the walker once sent there (the camera can stand while
 * they cross the view), before that the camera. */
static void walk_place(int *x, int *y)
{
    *x = map.camera_x; *y = map.camera_y;
    if (!rim.sent) return;
    ThingPlace p = thing_place(things(g_cpu), whose_turn() & 0xFFFF);
    *x = p.x; *y = p.y;
}

/* 1 to click the game at *X, *Y; 2 to hold its point there with no button (the map scrolling to a spot);
 * 0 for neither. */
int wide_rim_follow(int *x, int *y)
{
    if (!lock) return 0;
    if (click_later.on) {                      /* (a click the busy map kept back: once more now) */
        if (host_us() - click_later.since > 1500000) click_later.on = 0;
        else if (window_lock()) {
            seen_region = map.region; seen_window = wide_screen_open();
            int same = click_later.region < 0 ||        /* (none seen before it: nothing to compare) */
                       (seen_region == click_later.region && seen_window == click_later.window);
            SDL_UnlockMutex(lock);
            if (!same) click_later.on = 0;
            else {
                if (stats) fprintf(stderr, "[wide-rim] the kept click %d,%d, once more\n", click_later.wx, click_later.wy);
                return left_click(click_later.wx, click_later.wy, x, y, click_later.since);
            }
        } else return 0;
    }
    if (!window_lock()) return 0;
    seen_region = map.region; seen_window = wide_screen_open();
    int click = 0;
    uint64_t now = host_us();
    if (rim.pending && (now > rim.deadline || fallback || !map.ready || map.region != rim.region ||
                        whose_turn() != rim.turn || other_pointer(rim.pointer)))
        rim.pending = 0;
    if (rim.pending && !wide_screen_open()) {
        follow_thing();
        int nx = rim.x - map.camera_x, ny = rim.y - map.camera_y, at_x, at_y;
        if (rim.named) named_spot(map.camera_x, map.camera_y, &nx, &ny);
        int open = in_reach(nx, ny);
        if (rim.scroll) {
            int moved = map.camera_x != rim.still_x || map.camera_y != rim.still_y;
            if (moved) { rim.still_x = map.camera_x; rim.still_y = map.camera_y; rim.still_since = now; }
            if (open) { *x = nx; *y = ny; }
            else if (still_on && !rim.centred && now - rim.still_since < CENTRE_WAIT_US) { *x = rim.edge_x; *y = rim.edge_y; }
            else scroll_point(nx, ny, x, y);
            click = 2;
            if (open && now - rim.still_since > (rim.centred ? CENTRED_US : SCROLL_STILL_US)) { click = 1; rim.pending = 0; }
            else if (now - rim.still_since > 1000000) click = rim.pending = 0;      /* (as far as the map goes) */
            if (stats && !rim.pending) fprintf(stderr, "[wide-rim] scrolled to camera %d,%d: %s %d,%d\n",
                                               map.camera_x, map.camera_y, click ? "click" : "out of reach", nx, ny);
        } else if (open) {
            *x = nx; *y = ny;
            click = 1;
            rim.pending = 0;
            if (stats) fprintf(stderr, "[wide-rim] reached: click %d,%d for %d,%d\n", nx, ny, rim.x, rim.y);
        } else if (walk_place(&at_x, &at_y), at_x != rim.still_x || at_y != rim.still_y) {
            rim.still_x = at_x;
            rim.still_y = at_y;
            rim.still_since = now;
        } else if (now - rim.still_since > 1000000) {
            /* The camera has stopped short a second: walk to the edge again
             * (Ravager's camera pauses between steps), or give up. */
            if (!rim.sent && rim.tries++ < 6 && rim_edge(nx, ny, x, y)) { click = 1; rim.edge_x = *x; rim.edge_y = *y; }
            else rim.pending = 0;
            if (stats) fprintf(stderr, "[wide-rim] stopped short at camera %d,%d: %s\n", map.camera_x, map.camera_y,
                               click ? "edge again" : "given up");
            rim.still_since = now;
        }
    }
    if (click) given = click == 1 && !rim.pending ? 0 : GIVEN_STAND_IN;   /* (else the edge, or the point that scrolls) */
    SDL_UnlockMutex(lock);
    return click;
}

static int map_mouse(int wx, int wy, int *x, int *y);

int wide_mouse(int wx, int wy, int *x, int *y)
{
    if (wx >= WIDE_SCROLL_EDGE && wx < WIDE_OUTPUT_W - WIDE_SCROLL_EDGE &&
        wy >= WIDE_SCROLL_EDGE && wy < WIDE_OUTPUT_H - WIDE_SCROLL_EDGE) edge_rests = 0;
    int hit = map_mouse(wx, wy, x, y);
    if (lock && !window_lock()) return hit;
    mouse_wx = wx;
    mouse_known = 1;
    mouse_wy = wy;
    mouse_off_game = !hit;
    if (lock) SDL_UnlockMutex(lock);
    return hit;
}

static int map_mouse(int wx, int wy, int *x, int *y)
{
    const uint8_t *pic;
    int px, py, pw, ph;
    if (!window_lock()) { ptest_answer("busy"); return 0; }
    given = 0;
    int on_board;
    if (fallback && wide_creation_mouse(wx, wy, x, y, &on_board)) {
        SDL_UnlockMutex(lock);
        ptest_answer(on_board ? "creation" : "creation-off");
        return on_board;
    }
    if (fallback || wide_screen_open()) {
        int hit=fallback ? wx>=fallback_left && wy>=fallback_top && wx<fallback_left+fallback_w && wy<fallback_top+fallback_h
                         : wide_screen_hit(wx,wy,x,y);
        if (fallback && hit) { *x=(wx-fallback_left)*4/fallback_q; *y=(wy-fallback_top)*4/fallback_q; }
        SDL_UnlockMutex(lock);
        ptest_answer(fallback ? (hit ? "screen" : "screen-off") : (hit ? "window" : "window-off"));
        return hit;
    }
    map.mouse_x = wx;
    map.mouse_y = wy;
    map.mouse_seen = 1;
    SDL_UnlockMutex(lock);
    int left = log_left;
    if (panel_picture(200, &pic, &px, &py, &pw, &ph) && in_panel(wx, wy, pw, ph, left)) {
        *x = px + (wx - panel_x(pw, left)) / 5;
        *y = py + (wy - (WIDE_OUTPUT_H - 5*ph)) / 5;
        given = GIVEN_PANEL;
        ptest_answer("panel");
        return 1;
    }
    if (!window_lock()) return 0;
    int bx = (wx - button.dx - UI_LEFT) / 5, by = (wy - button.dy - UI_TOP) / 5;
    int aside = on_button(bx, by) && map.ui[by*320 + bx];
    SDL_UnlockMutex(lock);
    if (aside) { *x = bx; *y = by; ptest_answer("ui"); return 1; }
    if (wx >= UI_LEFT && wy >= UI_TOP && wx < UI_LEFT + 1600 && wy < UI_TOP + 1000) {
        int ux = (wx - UI_LEFT) / 5, uy = (wy - UI_TOP) / 5;
        if (!window_lock()) return 0;
        int ui = map.ui[uy*320 + ux] && !on_button(ux, uy);
        SDL_UnlockMutex(lock);
        if (ui) { *x = ux; *y = uy; ptest_answer("ui"); return 1; }
    }
    if (!window_lock()) return 0;   /* (the zoom and insets change in the game's passes: read them under the lock) */
    if (wx < display_x(0) || wx >= display_x(320) || wy < display_y(0) || wy >= display_y(200)) {
        SDL_UnlockMutex(lock);
        ptest_answer("map-off");
        return 0;
    }
    *x = clamp(native_x(wx), 319);
    *y = clamp(native_y(wy), 199);
    int covered = map.ui[*y*320 + *x];
    SDL_UnlockMutex(lock);
    /* The game scrolls with its pointer on its screen's outer columns or rows (Ravager at
     * x 318), which lie inside the wide window: there the map ran on with the mouse still.
     * The pointer stays off them, but at the window's own edge (where the game's view
     * meets it, the map zoomed in or at its end). */
    if (!covered) {
        *x = edge_point(wx, WIDE_OUTPUT_W, 319, *x, GAME_EDGE, 319-GAME_EDGE);
        *y = edge_point(wy, WIDE_OUTPUT_H, 199, *y, GAME_EDGE, 199-GAME_EDGE);
    }
    ptest_answer(covered ? "map-covered" : "map");
    return !covered;
}

/* The game's point for a hand that no conversion above takes: over the wide picture's own art beside a
 * screen or window (the creation board's info box, the inventory sheet's redrawn side), or over the black
 * bars of a window that is not 16:9. Holding the last point there left the option, portrait, backpack
 * square or name line under it lit while the hand was away (the pointer tests on main, both games, 20
 * December 2026). A screen or window is given the top of the game's screen, in from its edge: the stone
 * or frame above every screen's options, with nothing to light. The map is given the middle of the game's
 * view for a hand in the bars, so that a point held at its edge does not go on scrolling it there (the
 * bars are the desktop's, Daaki's choice); beside the view inside the picture the rim answers instead. */
int wide_aside_point(int wx, int wy, int *x, int *y)
{
    if (!lock || !window_lock()) return 0;
    int aside = fallback || wide_screen_open();
    SDL_UnlockMutex(lock);
    if (aside) { *x = 160; *y = GAME_EDGE; ptest_answer("aside"); return 1; }
    if (wx >= 0 && wy >= 0 && wx < WIDE_OUTPUT_W && wy < WIDE_OUTPUT_H) return 0;
    *x = 160; *y = 100;
    ptest_answer("bars");
    return 1;
}

/* The pointer tests' trace: the game's own mouse cells (the map of the games' pointer code, 20 December 2026):
 * whether its handler queues events (SL DS:3CF3h, Wake DS:33D9h), and its pointer's mode by what it is over
 * (SL 38D1:0630, Wake 3D72:0635: 0 the plain arrow, 2 an item drawn with it, 3 a drag) with the item's drawn
 * place (SL A167h/A169h, mode A185h; Wake A13Dh/A13Fh, A15Bh). Read without the lock: a word may be a tick
 * old. -1 everywhere before the game is known. */
void wide_game_cells(int *events, int *ix, int *iy, int *mode)
{
    *events = *ix = *iy = *mode = -1;
    if (!ds || !g_cpu) return;
    *events = mem_read8(g_cpu, ds, ravager ? 0x33D9 : 0x3CF3);
    *ix = (int16_t)mem_read16(g_cpu, ds, ravager ? 0xA13D : 0xA167);
    *iy = (int16_t)mem_read16(g_cpu, ds, ravager ? 0xA13F : 0xA169);
    *mode = (int16_t)mem_read16(g_cpu, ds, ravager ? 0xA15B : 0xA185);
}

/* ---- the pointer tests' report (pointer_test.h) ---- */
unsigned wide_lock_misses(void) { return window_lock_misses; }

void wide_pointer_report(PointerReport *r)
{
    if (!lock || !g_cpu) return;
    r->view = report_view;
    r->screen = report_screen;
    r->zoom = zoom; r->inset_x = inset_x; r->inset_y = inset_y;
    r->fallback_q = fallback_q; r->fallback_left = fallback_left; r->fallback_top = fallback_top;
    r->game_x = host_pointer.at_x; r->game_y = host_pointer.at_y;
    r->tip_x = host_pointer.tip_x; r->tip_y = host_pointer.tip_y;
    r->mode = host_pointer.mode;
    r->own_pointer = report_own; r->cover = 0; r->host_map = mouse_known && host_pointer.have_shape;
    r->off_game = mouse_off_game; r->seen = host_pointer.seen; r->mouse_wx = mouse_wx; r->mouse_wy = mouse_wy;
    r->have_shape = host_pointer.have_shape; r->shape_dx = host_pointer.dx; r->shape_dy = host_pointer.dy;
    memcpy(r->shape, host_pointer.shape, sizeof r->shape); memcpy(r->mask, host_pointer.mask, sizeof r->mask);
    memcpy(r->palette, report_palette, sizeof report_palette);
}
