# Ravager at 640×360

The sequel's wide map is a 640×360 crop of the world at 3× on a 1920×1080 canvas, with the interface at 5×. The target is a Windows p95 of 33.3 ms or
better in each of town walking, combat and scrolling. Each route also needs the median, the p99 and a comparison of the center with the stock picture
of the same state.

The object pass takes most of the time: 31.8 of 42 ms for four pages in the first profile. Reading the pages out of the VGA planes took 0.3 ms, so a faster copy
there gains nothing. Each page is an independent, fresh draw: driving the game's incremental scroll at a displaced camera leaves old pixels. The
segment of logical page one is read at each flip. [Profile and addresses](research/RAVAGER-WIDE-REDRAW.md)

## Native sprite drawing

The resident PLNR entry at 14A87h and packed PLAN entry at 15952h are hot
inside the object pass. The speculative renderer decodes their palette
indices into host RAM. A cache hit validates the compressed bytes, including
the dictionary, since the game reuses resource addresses. A map change
clears the cache. The ordinary center still runs the guest entries.

Checked against a second guest draw from the same state: all 64,000 indices of each of 1,184 pages matched, across 37,200 native draws in Tyr, with
partly clipped sprites and packed PLAN.

**Don't cache blocks of the world** by their tiles and the draw-list entries near them. It was tried: 138 of 277 Tyr frames differed from a fresh draw,
even at the same block origin.

Figures outside the live center follow the game's draw list as in Shattered
Lands ([Figures in the outer map](SHATTERED-LANDS-WIDE.md#figures-in-the-outer-map)):
Tyr flips every 42 ms at rest, and between flips a figure that moves redraws
its pages on the guest's tick. Their shadows come from the passes too (`runtime/wide_shadows.h`, the same section).

A reduced rim rate, `DS_RAV_RIM_HZ=20` or `15` (the Obsidian Edition
Loader's **Wake of the Ravager's map edge**; any other value draws every
frame), changes the redraw: the compositor shifts the previous rim in world coordinates and
refreshes one quadrant per eligible flip, with a full fill after entry or a
large camera jump. These settings cap the refresh rate. The effective rate
also depends on guest flips. The center is still drawn at every flip, by its own pass
([one picture](SHATTERED-LANDS-WIDE.md#one-picture-the-center-from-the-passes)).
The packaged benchmark measures intervals between game flips and intervals
between completed 1920×1080 SDL software presentations separately.

The benchmark's fixed-time click route includes the game's waits for input, and its presentations can repeat a guest picture, so it counts new
pictures apart. It releases its synthetic click without sleeping the display thread.

**Frames in runs, mirrored frames and frames with more colors (2026-12-29).** The game has three routines for a frame: `0C93:8157` (PLNR), `0C93:9022`
(PLAN) and `0C93:672A` for Shattered Lands' packing in runs, which the Loader's party pictures have. The host draws all three, mirrored ones too
(`unpack_runs` in `runtime/ravager_blit.c`; a frame with a dot of color 0 is left to the game). `DS_WIDE_CHECK_RIM=1` in Tyr: 152 views, 0 dots apart.
A frame in runs that the Loader's `OWNCOLOR.DAT` knows (`runtime/own_colors.c`, by CRC-32) gives each dot a second number, in a palette of 256 more.
The marks (`wide_vga_own`, `marks` in `runtime/wide.c`) go with `map.world` through scrolling, `wide_kept.h`, easing and gliding, and the night's
light works on 768 colors. A fade is followed by a straight line fitted over the numbers no area changes (`own_fade`). The mark's top bit tells
people and creatures from the rest of the map.
*Shattered Lands* has such colors too, for a figure's dots in colors neither game has (a preserver and thief's hood): the file is `OWNHOME.DAT`, and
`mark_blit` marks the dots, on the map as in the windows. Without a frame in it nothing changes there.

**The lighter map (2026-12-29, `runtime/wide_lift.h`).** A dot without the figure's mark and without one of these added colors shows number 512 and up: the
area's color with its lightness (CIE L*) moved along 0, 3, 15, 47, 85, 100 to 0, 3, 28, 60, 89, 100, and up to 6 more of b* (yellow). Strong colors
(chroma 40 to 90) go less of the way, down to 0.3: all the way, a red awning turns orange. The first
two points keep the dark round a cave dark: with the curve from 0 to 8 it turns into a gray box. A fade is taken off the palette first and laid on
again after. The night's light falls on the lifted color. While the game's live page stands in the middle, and with `DS_WIDE_LIGHT=0`, nothing is lifted.

## Native tile copies, center parity and lighting

The 17A8Ah tile copy sets VGA write mode one and moves the four planes
together. A speculative pass can copy the four plane rows directly for a
complete, aligned 16×16 tile and preserve the final latches. Clipped tiles
take the guest path. The tile atlas is already decoded in VGA memory.
In Tyr this halved the median terrain pass (1.48 to 0.70 ms a page). The combined native tile and
sprite paths matched 712 fresh guest pages in an independent test.

The center test checks the entire 64,000-pixel source against stock VGA.
It also composes the 1080p canvas while the game is stopped and compares
the visible world at 3× and overlapping UI at 5× with their stock pixels.
It excludes the relocated cursor and the world obscured in the stock
source.

The lights follow Shattered Lands' ([Helper lighting](SHATTERED-LANDS-WIDE.md#helper-lighting-and-image-identification)),
with the sequel's own places: the `DSCLOGR1` helper, NIGHT at header +2138, the draw list at DS:67B7h
(count DS:264Eh) for the party's four lights, and the map's own lights from every thing with a
profile over the whole wide map, at the sizes the helper gives (`light_world` in `runtime/wide.c`).

## Zoom

The zoom is the player's, shared with Shattered Lands ([Zoom](SHATTERED-LANDS-WIDE.md#zoom)). A picture needs four pages of 320×200 from 3× in,
and nine at 2.5× and 2×.

A step of the camera copies most of what it uncovers from the area as already drawn, at every zoom, and draws the changed
figures alone ([scrolling zoomed out](SHATTERED-LANDS-WIDE.md#scrolling-zoomed-out-the-area-kept-as-drawn)).

The center is drawn by the passes as well, the game's own
marks kept over it ([one picture](SHATTERED-LANDS-WIDE.md#one-picture-the-center-from-the-passes)).
At a flip those marks are every pixel where the live page differs from the
passes, so the center comparison still matches the stock picture.

### Without the kept area

With `DS_WIDE_KEPT=0` a flip draws whole pages: all four from 3× in, and at 2.5× and 2×, as in Shattered Lands, the uncovered strip, the pages of draw-list entries that
are new or gone since the last redraw, and one page in turn. Two things hold for both ways:

- **Passes draw whole 320×200 pages.** Cropping them keeps the stock surface, whose addressing the guest's drawing relies on. Restricting the object
  search alone misses sprite pixels.
- **Draw-list entries are matched whole** (x, y, look and word), each with its thing's frame and picture, so a new pose
  draws its pages too ([figures](SHATTERED-LANDS-WIDE.md#figures-in-the-outer-map)). Ravager's entries can't be followed by their last word as Shattered
  Lands' are, because many share it (0E2h for a row of props).

The Windows benchmark times `DS_WIDE_ZOOM=2` and `5` beside the default and runs the center comparison at both.

## Windows software presentation

One Windows VM ran stock, four fresh pages and the 20 Hz rim in sequence at 1920×1080, before the native tile copy (0634ab0). Each cell
gives p50/p95/p99 milliseconds between completed SDL software presents.

| Mode | Tyr | Opening fight | Scrolling |
|---|---:|---:|---:|
| Stock | 2.30/3.07/3.38 | 2.30/2.60/2.69 | 2.33/3.26/3.40 |
| Four fresh pages | 3.71/11.10/14.53 | 3.40/12.41/12.41 | 3.81/12.15/13.53 |
| Reduced rim | 3.55/4.24/6.00 | 3.68/4.12/4.34 | 3.51/3.98/4.58 |

Repeated presents can hide slow production of new game pictures. The
benchmark therefore also records the first presentation of each distinct
flip and times the party-update or camera-update entry through that
presentation. It reports standalone redraws separately. [Windows route
and parity log](https://github.com/daaki85/darksun-recompiled/actions/runs/47039260097/job/144024775455)

With the 20 Hz rim, pixels of the rim can lag a fresh draw by up to three guest flips.
