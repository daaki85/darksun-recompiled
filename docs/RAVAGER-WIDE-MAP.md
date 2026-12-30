# Ravager at 640×360

The target is a 640×360 world crop at 3× on a 1920×1080 canvas, with the
native interface at 5×. Acceptance is a Windows p95 of 33.3 ms or better
in each of town walking, combat and scrolling. Each route also needs the
median, p99 and a same-state native-centre comparison. Daaki's decision
supersedes the decorative-frame recommendation in the earlier reuse study.

## Starting measurements

| Linux research workload | Measurement |
|---|---:|
| Four fresh pages while walking, median | 50.6 ms |
| Object passes in that batch, median | 38.7 ms |
| Nine-page terrain, total | 13.19 ms |
| Nine-page objects, total | 138.35 ms |
| Within those objects, per-object draw | 94.58 ms |
| Within those objects, unresolved record setup | 36.74 ms |
| Previous one-page reuse, moving p95 | 44.8 ms |

The direct terrain and object passes issue zero scroll calls or retrace
polls. Driving the native incremental scroll at a displaced camera leaves
old pixels. Four independent fresh pages are the comparison image. Their
logical page-one segment is read on each flip. The nine-page and walking
samples use different checkpoints. [Profile and addresses](research/RAVAGER-WIDE-REDRAW.md)

### Profile before changing the renderer

A local Linux probe timed four independent page draws at 12 moving
after-ambush Tyr checkpoints. Each checkpoint had a warm-up. Times below
are component medians in ms per four-page batch.

| Component | ms |
|---|---:|
| Total through indexed stitch and final restore | 42.04 |
| Terrain | 2.96 |
| Object scan, preparation and drawing | 31.80 |
| Guest memory save and restore, including 16 MiB XMS | 6.84 |
| VGA plane save and restore | 0.09 |
| Read the indexed pages from the VGA planes | 0.32 |
| Composite pages into the indexed world crop | 0.03 |
| Incremental scroll | 0.00 |

The snapshot also restores CPU state, index registers and latches. Those
operations and call overhead are in the total. Medians need not sum. This
primitive benchmark stops before RGBA conversion, interface composition
and presentation. Those costs belong in the end-to-end route measurement.
The object path is the first target. A plane-copy optimization alone could
save at most a tenth of a millisecond here.

## Native sprite drawing

The resident PLNR entry at 14A87h and packed PLAN entry at 15952h are hot
inside the object pass. The speculative renderer decodes their palette
indices into host RAM. A cache hit validates the compressed bytes, including
the dictionary, since the game reuses resource addresses. A map change
clears the cache. The ordinary centre still runs the guest entries.

The first PLNR-only experiment reduced median Tyr flip intervals from
71.78 to 44.89 ms and p95 from 96.47 to 66.17 ms on Linux. That version
handled fully visible sprites. The next version includes partial clipping
and packed PLAN. An independent 58-second Tyr run compared all 64,000
indices of each accelerated page with a second guest draw from the same
state. All 1,184 pages matched across 37,200 native draws. These parity
runs include the VGA planes selected on each flip and exclude timing.

The expanded native decoder alone measured 33.14/58.79 ms median/p95
in town and 43.91/110.35 ms in the opening fight on Linux. A separate
world-block experiment keyed 320×200 blocks by tile IDs plus the nearby
eight-byte draw-list entries and 37-byte object records from the pass's
search rectangle. Against a fresh four-page crop, 138 of 277 Tyr frames
differed, up to 102 pixels per frame. Even at the identical block origin
a cache hit could differ from a fresh draw. The runtime omits that cache.

Figures outside the live centre follow the game's draw list as in Shattered
Lands ([Figures in the outer map](SHATTERED-LANDS-WIDE.md#figures-in-the-outer-map)):
Tyr flips every 42 ms at rest, and between flips a figure that moves redraws
its pages on the guest's tick. Their shadows come from the passes too (`runtime/wide_shadows.h`, the same section).

A reduced rim rate, `DS_RAV_RIM_HZ=20` or `15` (the Obsidian Edition
Loader's **Wake of the Ravager's map edge**; any other value draws every
frame), changes the redraw: the compositor shifts the previous rim in world coordinates and
refreshes one quadrant per eligible flip, with a full fill after entry or a
large camera jump. These settings cap the refresh rate. The effective rate
also depends on guest flips. The centre is still drawn at every flip, by its own pass
([one picture](SHATTERED-LANDS-WIDE.md#one-picture-the-centre-from-the-passes)).
The packaged benchmark measures intervals between game flips and intervals
between completed 1920×1080 SDL software presentations separately.

With a 20 Hz target for the complete rim, one Linux software-display walk
measured 7.79/29.64/36.33 ms between town presentations and
8.07/30.43/35.40 ms while scrolling (median/p95/p99). Those presentations
can repeat a guest picture. The corresponding new-picture intervals were
40.70/503.66/510.43 ms in town and 50.67/228.47/400.32 ms on camera
changes. The fixed-time click route includes the game's waits for input.
The benchmark releases its synthetic click without sleeping the display
thread during measurement.

**Frames in runs, mirrored frames and colors of their own (2026-12-29).** The game has three routines for a frame: `0C93:8157` (PLNR), `0C93:9022`
(PLAN) and `0C93:672A` for Shattered Lands' packing in runs, which the Loader's party pictures have. The host now draws all three, mirrored ones too
(`unpack_runs` in `runtime/ravager_blit.c`; a frame with a dot of color 0 is left to the game). `DS_WIDE_CHECK_RIM=1` in Tyr: 152 views, 0 dots apart.
A frame in runs that the Loader's `OWNCOLOR.DAT` knows (`runtime/own_colors.c`, by CRC-32) gives each dot a second number, in a palette of 256 more.
The marks (`wide_vga_own`, `marks` in `runtime/wide.c`) go with `map.world` through scrolling, `wide_kept.h`, easing and gliding, and the night's
light works on 768 colors. A fade is followed by a straight line fitted over the numbers no area changes (`own_fade`). The mark's top bit tells
people and creatures from the rest of the map. Drawing took no longer: 9.5 ms a map and 4.0 ms a picture, 10.0 and 4.1 with `DS_WIDE_OWN=0`.
*Shattered Lands* has such colors too, for a figure's dots in colors neither game has (a preserver and thief's hood): the file is `OWNHOME.DAT`, and
`mark_blit` marks the dots, on the map as in the windows. Without a frame in it nothing changes there.

**The lighter map (2026-12-29, `runtime/wide_lift.h`).** A dot without the figure's mark and without a color of its own shows number 512 and up: the
area's color with its lightness (CIE L*) moved along 0, 3, 15, 47, 85, 100 to 0, 3, 28, 60, 89, 100, and up to 6 more of b* (yellow). Strong colors
(chroma 40 to 90) go less of the way, down to 0.3: all the way, a red awning was orange. The first
two points keep the dark round a cave dark: with the curve from 0 to 8 it was a gray box. A fade is taken off the palette first and laid on
again after. The night's light falls on the lifted color. While the game's live page stands in the middle, and with `DS_WIDE_LIGHT=0`, nothing is lifted.

## Native tile copies, centre parity and lighting

The 17A8Ah tile copy sets VGA write mode one and moves the four planes
together. A speculative pass can copy the four plane rows directly for a
complete, aligned 16×16 tile and preserve the final latches. Clipped tiles
take the guest path. The tile atlas is already decoded in VGA memory.
Across 280 same-state paired calls in Tyr, alternating which renderer ran
first, the median terrain pass fell from 1.476 to 0.702 ms per page. The
median pass handled 228 tiles natively. The combined native tile and
sprite paths matched 712 fresh guest pages in an independent test.

The centre test checks the entire 64,000-pixel source against stock VGA.
It also composes the 1080p canvas while the game is stopped and compares
the visible world at 3× and overlapping UI at 5× with their stock pixels.
It excludes the relocated cursor and the world obscured in the stock
source. The final-canvas comparison passed on 178 flips in that tile run.

With #556's actual DSCLOG2 helper and the Loader's midnight tables, a Tyr
checkpoint changed 164,485 rim indices. A fixture placed one lantern
carrier two pixels beyond the centre's right edge in the private lighting
snapshot. The light remap changed 1,247 rim indices beyond the ambient
tint on that frame. The fixture uses the stock drawn background.

The lights follow Shattered Lands' ([Helper lighting](SHATTERED-LANDS-WIDE.md#helper-lighting-and-image-identification)),
with the sequel's own places: the `DSCLOGR1` helper, NIGHT at header +2138, the draw list at DS:67B7h
(count DS:264Eh) for the party's four lights, and the map's own lights from every thing with a
profile over the whole wide map, at the sizes the helper gives (`light_world` in `runtime/wide.c`).

The sprite implementation also passed a two-process replay in Tyr and in
the opening ambush. Both following native frames matched across 256,000
RGBA bytes each, along with CPU state, 1.0625 MiB of conventional memory,
16 MiB of XMS, VGA state and guest resource positions. With the Tyr Ogg
track playing, the host audio decoder's file position could differ by
4,096 bytes between forked runs. With the soundtrack omitted from the
private Tyr fixture the complete 18,417,041-byte state records also
matched on both flips. The combat replay included its soundtrack.

## Windows software presentation

The same Windows VM ran stock, four fresh pages and the 20 Hz trial in
sequence at 1920×1080 (0634ab0, prior to the native tile copy). Each cell
gives p50/p95/p99 milliseconds between completed SDL software presents.

| Mode | Tyr | Opening fight | Scrolling |
|---|---:|---:|---:|
| Stock | 2.30/3.07/3.38 | 2.30/2.60/2.69 | 2.33/3.26/3.40 |
| Four fresh pages | 3.71/11.10/14.53 | 3.40/12.41/12.41 | 3.81/12.15/13.53 |
| Reduced rim | 3.55/4.24/6.00 | 3.68/4.12/4.34 | 3.51/3.98/4.58 |

Stock and full-rate town guest-flip p95 were 499.85 and 499.51 ms. The
corresponding scrolling p95 were 377.38 and 317.36 ms. The fight had
only six guest flips in each run, with p95 of 21.78 and 23.23 ms.
Repeated presents can hide slow production of new game pictures. The
benchmark therefore also records the first presentation of each distinct
flip and times the party-update or camera-update entry through that
presentation. It reports standalone redraws separately. [Windows route
and parity log](https://github.com/daaki85/darksun-recompiled/actions/runs/47039260097/job/144024775455)

Against a fresh same-state image, 259 Linux flips of the 20 Hz walking
trial differed on 17/5,925/25,599 rim pixels (median/p95/maximum).
Differences persisted up to three guest flips. Capture and timing use
separate runs.

### Zoom

The zoom is the player's, shared with Shattered Lands ([Zoom](SHATTERED-LANDS-WIDE.md#zoom)). A picture needs four pages of 320×200 from 3× in,
and nine at 2.5× and 2×.

Since 0.3.1 a step of the camera copies most of what it uncovers from the area as already drawn, at every zoom, and draws the changed
figures alone ([scrolling zoomed out](SHATTERED-LANDS-WIDE.md#scrolling-zoomed-out-the-area-kept-as-drawn)). From 3× in Ravager
then no longer draws every page each flip; with `DS_WIDE_KEPT=0` it does.

Since 7 December the centre is drawn by the passes as well, the game's own
marks kept over it ([one picture](SHATTERED-LANDS-WIDE.md#one-picture-the-centre-from-the-passes)).
At a flip those marks are every pixel where the live page differs from the
passes, so the centre comparison still matches the stock picture.

#### Earlier: how each flip redrew its pages, before 0.3.1

This is what led to the way above. `DS_WIDE_KEPT=0` still draws so.

The narrower trial (`DS_RAV_WIDTH=512`, 512×288 at 3.75×) became the
player's zoom, shared with Shattered Lands: [Zoom](SHATTERED-LANDS-WIDE.md#zoom).
It showed that cropping four full 320×200 pages keeps the stock surface,
whose addressing guest drawing relies on; restricting the object search
alone missed sprite pixels, and cropping alone does not remove an object
pass. So every zoom draws whole pages: four from 3× in (480×270 at 4×,
384×216 at 5×), nine at 2.5× and 2×. Redrawing all nine each flip cost
Ravager 32.4 ms median and 47.8 ms p95 a redraw on a 2× Tyr walk
(ravager-after-ambush, Linux), with 43.0/64.2 ms between flips.

So at nine pages Ravager redraws as Shattered Lands does
([figures](SHATTERED-LANDS-WIDE.md)): the uncovered strip, the pages of
draw-list entries that are new or gone since the last redraw, and one page
in turn on every flip. Ravager's draw list cannot be followed by its last
word as Shattered Lands' is: many entries share it (0E2h for a row of
props; 456 of 875 entries in Tyr are 0 or more), so every entry looked
moved and every page was drawn. Entries are matched whole (x, y, look and
word) instead, each with its thing's frame and picture, so a new pose
draws its pages too ([figures](SHATTERED-LANDS-WIDE.md#figures-in-the-outer-map)). On the same walk a redraw took 9.8 ms median and
21.3 ms p95 (2 to 5 pages mostly), 20.0/33.2 ms between flips.
`DS_WIDE_CHECK_STALE` found 223 of 539 flips with outer pixels differing
from a fresh draw, at most 17 (12 at p95), and ticks at most 44: poses
that lag. From 3× in Ravager still draws every page each flip. The centre
comparison at 2× still matched all 64,000 stock pixels on 318 flips. The
Windows benchmark times `DS_WIDE_ZOOM=2` and `5` beside the default and
runs the centre comparison at both.
