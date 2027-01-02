/* sound_place.h - stereo and a light echo for the digital effects (Dark Sun Recompiled alone, 2027-01-02; sound_place.c). */
#ifndef SOUND_PLACE_H
#define SOUND_PLACE_H
#include "runtime.h"

/* Who asks for a sound (PORT_SOUND_FROM's values; tools/lift.py, SOUND_FROM): what the asking routine's frame holds. */
enum {
    SOUND_ASKED = 0,      /* the games' sound routine itself, entered: after one of the others, or from nobody known */
    SOUND_PICTURE = 1,    /* [BP+6]: the record of the figure's picture (a step of its animation) */
    SOUND_FIGURE = 2,     /* [BP+6]: the figure's number */
    SOUND_FIGURE8 = 3,    /* [BP+8]: the figure's number */
    SOUND_SPOT = 4,       /* [BP+0Ch]: x and y on the map */
    SOUND_MISSED = 5,     /* the figure a blow was meant for, in the game's data */
    SOUND_LANDS = 6,      /* a spell where it lands: [BP+8] the figure, or below 0 the spot, between [BP+0Eh] and [BP+12h] */
    SOUND_SCRIPT = 7      /* a script's: no place, but it is heard where the party is */
};

extern int g_sound_stereo, g_sound_echo;      /* dsun.ini's stereo=0 and echo=0, or DS_SOUND_STEREO=0 and DS_SOUND_ECHO=0 */

void sound_place_event(CPU *cpu, int from);   /* (the game's thread) */
void sound_place_start(void);                 /* the card begins a clip (the game's thread) */
void sound_place_picture(int x, int y, int w);/* the wide picture shown: its middle and its width on the map (the game's thread) */
void sound_place_mix(int voice_l, int voice_r, int *left, int *right);    /* one frame of it (the sound device's thread) */
int sound_underground(int sequel, int region, int x, int y);
#endif
