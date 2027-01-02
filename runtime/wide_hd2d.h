/* The tilted view: the wide map stood up in 3D and drawn by the graphics card.
 *
 * Off by default. The game, its rules and the flat map go on as they are; this only draws another picture of the same moment, from
 * what wide.c reads of the game's memory: where the camera is, the draw list, the colors. The flat map still answers every click: each
 * dot of this picture knows which dot of the flat map it shows (hd2d_spot).
 *
 * The shape of an area (its walls, what stands and what lies) comes from a file beside the program, hd2d/ds1_41.hda (tools/hd2d/make_areas.py makes it).
 * An area without one is drawn flat as ever. F7 goes through the cameras.
 *
 * By ElWardoLoco, Preserver Engine project (MIT: tools/hd2d/LICENSE), with changes of ours. */
#ifndef WIDE_HD2D_H
#define WIDE_HD2D_H
#include <stdint.h>
#include "wide_hd2d_reach.h"

/* An entry of the game's draw list. OBJECT: the area's own, by its number (0: one of the game's things, by PICTURE and FRAME; -1: one of the party). X, Y: its
 * corner on the flat map; FOOT: the row it stands on; LIFT: how high above it
 * one of the area's own is drawn. */
typedef struct { int object, picture, frame, x, y, w, h, foot, at_x, at_y, lift, mirrored; } HdThing;
enum { HD_THINGS = 2048, HD_LIGHTS = 324, HD_MARKS = 1200 };
/* A mark the mod draws on the floor, its middle at the map's dot X, Y: a ring round a figure's feet (Tab's, Alt's), a small cross (the squares in reach). RGB: its color, 0 to 1. */
typedef struct { float x, y; int cross, thick; float rgb[3], strong; } HdMark;
/* A flame or a lamp as the flat map lights it (shed_night): on the map's dot X, Y, standing on row FOOT; WIDE: what it stands in. RADIUS and LEVEL as light_fall takes them
 * (wide_light.h); COOL: the coin's blue-white; DARK: magical darkness; GLOW: how far its glow goes, and how strong it and the halo are; RGB: their color. */
typedef struct { float x, y, foot; int wide, kind, cool, dark; uint8_t radius[3], level[3]; float glow, light, halo, rgb[3]; } HdLight;
typedef struct {
    int region, sequel, dim;
    double left, top;                       /* (the flat picture's corner on the map, and its size) */
    int w, h;
    int map_w, map_h;                       /* (the map's, as far as the game lets the view go) */
    float push_x, push_y;                   /* (how far the player has scrolled on beyond the flat picture's last place: -1 to 1, all the way) */
    float leader_x, leader_y;
    float hour[3];
    int lit;                                /* (1: the mod tells the hour; the light is Recompiled's own, all that follows. 0: the trial's) */
    int other_on; float other[3];           /* (1: OTHER is the light under the open sky, HOUR the houses'; 2 the other way round) */
    const uint8_t *sky;                     /* (128 by 98 squares: 0 under a roof; NULL: nothing here is under the sky) */
    int sun_on, strength; float lean, shade[3];     /* (wide_sun.h's: where shadows fall, how deep; what a whole one leaves) */
    const uint8_t *ground, *lift;           /* (2048 by 1568: the ground as painted, and out of the painted shade; 0: the same) */
    const uint8_t *keeps;                   /* (256: 1, the numbers the night leaves as they are) */
    const uint8_t *doors;                   /* (128 by 98: 2, a wall stops the light in the square; 1, a shut door; 0, nothing: a window too) */
    int lights; const HdLight *light;
    const uint8_t *fires; int fires_apart;  /* (the light of fires by day on each of 2048 by 1568 dots, and how many bytes lie between two: wide_rich.h's. NULL: none) */
    float warm[3];                          /* (what its most adds to a color now, in parts of it: 0 by night, when LIGHT has the fires) */
    const uint32_t *colors, *map_colors;    /* (256, 0xFFRRGGBB: the figures', and the map's, which Wake has lifted: wide_lift.h) */
    const uint8_t *mark;                    /* (320 by 200: what the game painted over its own picture itself, a splash or a bolt; 0: nothing. NULL: none) */
    int mark_x, mark_y;                     /* (its corner on the map) */
    int marks; const HdMark *floor;         /* (the mod's marks on the floor: under everybody's feet) */
    int things;
    HdThing thing[HD_THINGS];
} HdScene;

int hd2d_offered(void);                     /* (the player turned the view on: DS_HD2D=1 to 5, the camera it starts with. Without it F7 is the game's alone; F8 is ours only with DS_HD2D_STATS, for tests) */
int hd2d_wanted(void);                      /* (a camera other than the flat one is chosen) */
void hd2d_camera(int step);                 /* (F7: the next; also DS_HD2D=1 to 5) */
HdReach hd2d_reach(int w, int h, int map_w, int map_h);      /* (the camera's now; all 0 with the flat one) */
void hd2d_night(void);
/* SCENE into RGBA, W by H. 0: it can't be (no such area's file, no graphics card): draw the flat one. The window's thread. */
int hd2d_draw(const HdScene *scene, uint32_t *rgba, int w, int h);
/* The dot of the flat map shown at WX, WY of the last picture. 0: none. */
int hd2d_spot(int wx, int wy, float *x, float *y);
/* Where the last picture shows the map's dot X, Y of something that stands on row FOOT. 0: there was none. */
int hd2d_place(float x, float y, float foot, int *wx, int *wy);
#endif
