/* The lights on the wide map, a row at a time (Dark Sun Recompiled alone).
 *
 * light_shed, light_aim and glow_shed (wide_light.h, wide_glow.h) say what a light gives each dot round it, and sight_of (wide_walls.h) how
 * much of that gets there. Asked dot by dot they took most of the time of a redraw at night: a lantern has some 45,000 dots, and each was
 * asked twice. What a light gives in the open is the same wherever it stands, so it is worked out once for each kind of light (a
 * STAMP), and how much gets there is worked out once a row for all three. The dots are what those functions make them, to the last bit
 * (tests/wide_shed.c). */
#ifndef WIDE_SHED_H
#define WIDE_SHED_H
#include "wide_glow.h"
#include "wide_light.h"
#include "wide_walls.h"

/* What one kind of light gives round it: STEP and AIM as far as FALL reaches, GLOW as far as SHINE does (2*reach+1 dots each way). */
typedef struct {
    LightFall fall;
    GlowFall shine;
    uint8_t *step;
    LightAim *aim;
    GlowDot *glow;
    int reach, glow_reach;                      /* (of what is worked out; 0: nothing) */
    size_t step_room, glow_room;
} LightStamp;

/* The stamp's fall, and (S not NULL) its glow. They are worked out again only when they have changed. 0: no memory. */
int stamp_fall(LightStamp *t, const uint8_t radius[3], const uint8_t level[3]);
int stamp_glow(LightStamp *t, const GlowSource *s);

/* The light T at (CX, CY) of the layer L, as far as S lets it (NULL: all of it): its steps on CODES (SHIFT as light_shed's), its directions on
 * AIMS (NULL: not) and its glow on GLOWS (NULL: not). */
void stamp_put(const LightLayer *l, uint16_t *codes, LightAim *aims, GlowDot *glows, const LightStamp *t, int cx, int cy, int shift, const LightSight *s);
#endif
