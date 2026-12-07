# Shattered Lands at 640×360

Phase 2 renders the game's map at 3× on a 1920×1080 canvas (the mouse wheel zooms it from 2× to 5×: [Zoom](#zoom)). The interface and pointer use 5×. A fresh window opens at 960×540. A remembered window keeps its size. Every other screen has a wide presentation too: [Wide screens](WIDE-SCREENS.md). `DS_WIDE=0` gives the original 4:3 picture throughout. Wake of the Ravager's wide map works the same way, with its own drawing: [Ravager at 640×360](RAVAGER-WIDE-MAP.md).

## What a flip does

At the game's CRTC start-address write, the runtime reads the logical page table at graphics CS:0006h, and the camera and region at DS:1178h, 117Ah and 117Ch. The world is 2048×1568. A window starts 160 pixels left and 80 above the real camera. Four 320×200 views spaced 320 across and 160 down cover that window. Each source camera is clamped to 0..1728 and 0..1368. Cropping in world coordinates leaves black beyond the map. In a sampled 40-row page overlap, the pens agreed on 25,600 of 25,600 indexed pixels, Gedron on 76,800 of 76,800 and the fight on 102,398 of 102,400. On a full redraw the lower page supplies the overlap. Subsequent flips shift the retained indices by the camera displacement. Horizontal or vertical movement redraws two pages over the exposed strip, diagonal movement three. A region change, a return from a modal screen or a displacement at least 320 pixels horizontally or 160 vertically redraws all four. Pages holding a figure are redrawn as described under [Figures in the outer map](#figures-in-the-outer-map); otherwise at rest one quadrant refreshes per flip. The centre is drawn by a pass too ([One picture](#one-picture-the-centre-from-the-passes)).

The whole-view routine is 19BF:00F1h in the 00A0h load layout (linear 19CE1h, the prototype's 213E1h at its higher load address). Its terrain and object calls are 2260Eh and 1E5D2h. Each shifted pass calls those with the arguments of the original routine. At the real camera the runtime runs the two interface calls, 1A34Ah and 1A308h, against tagged VGA planes to identify interface pixels. It captures the game's pointer with 2A04Dh. The compositor applies the palette, the game's own marks over the centre ([One picture](#one-picture-the-centre-from-the-passes)), the centred interface, the helper's panel at bottom right and the pointer. The game continues to own the panel contents and controls.

A pass gets a private CPU, 1,114,112 bytes of conventional/HMA storage and a copy of the VGA planes, latches and graphics/sequencer state. The live RAM copy costs one linear copy per pass; it leaves out the two marks the Loader finds the game's memory by ("DARKSUN-RECOMPILED" at FFFC0h and the BIOS date at FFFF5h, runtime/wide_copy.h), or the Loader takes the copy for the game. Sprite loads can seek an open DOS file or evict a sprite into XMS. Each pass keeps private file offsets and copies referenced XMS blocks at 4 KiB granularity. A service outside the implemented set abandons the speculative frame and displays the original one. The register and address inventory gives the three measured write sets and the replay method. [Redraw writes](research/SL-WIDE-REDRAW-WRITES.md)

### Helper lighting and image identification

The cache holds the original palette indices. On each map flip the compositor
reads the installed SL helper’s tail segment (header +1834) and NIGHT offset
(+1901). With the pass enabled and the floor visible it remaps the entire
world crop from the current table. The extended LIGHTNIGHT layout supplies
five additional tables and four equipment bytes. For things 0–3 present in
the draw list at DS:6690h (count DS:1F72h), the host places each light at the
same world position as the helper, eight pixels above the feet. Bands use the
helper’s inclusive spans, draw order and original source colours. UI pixels
and the live centre have already passed through their own drawing paths.

The midnight test combined phase 2 with #556’s helper. A private fixture
used the active DAC and the Loader’s table builder to publish midnight and
a torch on thing 0. The pens, Gedron and the fountain fight showed the
blue table in the outer area. In the pens the fixture held the camera to
let a walking carrier cross the native edge. Its feet moved from (1780,404)
to (1752,376) while its centre stayed 8–20 pixels beyond the native right
edge. The pool followed it across the rim. A separate Gedron walk starting
on indoor floor 195 at tile (67,62) used the warm interior table. In the
fountain fight at camera (728,1368), consecutive captures showed animation
in the right rim. The three two-flip replay comparisons on this revision
matched for both native pixels and guest state, including fight state 2.

Startup compares eight bytes at each of the five SL draw entries (just
beyond the helper’s six-byte terrain patch at that entry). Flipping one bit in
a private test image at linear 1E5D2h disabled wide rendering and logged
the mismatched address. Stock and #556 images passed.

## Zoom

The mouse wheel steps the map between five zooms, in quarters of a canvas
pixel per game pixel: 8, 10, 12, 16 and 20 (2×, 2.5×, 3×, 4×, 5×). Each
crop fills the 1920×1080 canvas with whole game pixels: 960×540, 768×432,
640×360, 480×270 and 384×216, so the original 320×200 view always fits
inside it. `DS_WIDE_ZOOM` (2 to 5) or `zoom=` in `dsun.ini` sets the
first one; the runtime writes `zoom=` back a second after the wheel stops.
The interface, the pointer and the helper's panel stay at 5×. At 5× the
original view lies exactly under the centred interface.

The wheel only asks. The next map flip applies the zoom on the guest
thread, sets the crop and redraws every page, so the compositor and the
mouse always use the zoom the cache was drawn at. A still map need not
flip at all (the pens with nobody walking): when no flip has applied the
zoom within 100 ms, the game's next tick outside an interrupt redraws the
pages at the last flip's camera, region and page, provided the camera and
region have not moved since; the interface layers keep that flip's. The
host maps the pointer again once the zoom is in. A window over the map, or
another screen, leaves the wheel alone, and so does the helper's combat log
panel: over it the wheel only scrolls the log (the Loader's wheel hook reads
the notches while the game's pointer is over the panel).

If that tick's pass gives up (it may not use a port beyond the VGA's
sequencer, graphics registers and the palette's read position), the cache,
crop and insets are put back as they were, the map stays on show at the old
zoom, and the next flip applies the new one. Before the game's first flip on
a map (a new map fades in first) there is no wide map yet; the stock picture
then shows centred at the map's zoom, not at the interface's 5x, so the view
does not jump out when the wide map arrives.

Checks on this revision: in the stock pens (pens-after-arena) the wheel
stepped through all five zooms with the party standing still, and at 2×
clicks in the centre walked the party with one-, two- and three-page
strip redraws and no seams. In Ravager's Tyr (ravager-after-ambush) the
centre comparison matched all 64,000 stock pixels on 221 flips at 2× and
368 at 5×, and the native rim decoder matched 1,997 and 1,472 fresh guest
pages. On the Linux developer machine nine Ravager pages took 25.2 ms
median and 32.9 ms p95 against 9.3 and 15.9 ms for four.

As many pages as cover the crop are drawn along each side, the first at the
crop's edge and the last at its far edge: two by two from 3× in, three by
three at 2.5× and 2×. The strip a camera move uncovers always lies in the
outermost page, so a move still redraws only that column or row, and at rest
one page a flip refreshes in turn; pages with figures in them follow the
figures, as below. A crop wider than a small world sits in its
middle with black around it. The arithmetic is `runtime/wide_zoom.h`;
`tests/wide_zoom.c` checks each level's crop, page cover and the canvas to
crop mapping both ways.

## Figures in the outer map

With the camera still, Shattered Lands flips its pages only about every
225 ms: it draws walkers straight onto the shown page. The live centre sees
that at once, but the outer map is drawn at flips, so its figures froze,
lagged their walk by a few frames, left a copy behind and were cut in half
where they crossed the edge of the live centre. The runtime now reads the
game's draw list (Shattered Lands' far pointer at DS:6690h with its count at
DS:1F72h, Wake of the Ravager's at DS:67B7h with DS:264Eh; eight bytes an
entry: x and y of the feet, two bytes of look, the thing's id, creatures
zero and up). On a flip, every page is drawn again that a creature outside
the live centre overlaps, or that one moved or changed its look in. Between
flips, once none has come for 60 ms, a figure that moved or changed outside
the centre redraws its pages on the guest's tick, at most every 25 ms and
at most a third of the game's time. A pens walk had 81 of 341 flips with
stale outer pixels before (up to 229), 0 of 343 after, and 0 of the ticks;
Tyr after the ambush in Wake of the Ravager had 0 of 145 flips and 0 of 39
ticks. Set `DS_WIDE_CHECK_STALE=1` (with `DS_WIDE_STATS=1`) to repeat the
check: after each redraw it draws every page afresh and prints
`[wide-stale]` with the number of outer pixels that differ.

A pose is a change too. A blow, a spell or the end of a turn changes a
figure's frame without moving it, and a fight can go seconds without a flip
(Tyr's thieves in Wake of the Ravager: up to 9.4 s while the party's turn
waits), the game drawing the new frame on the shown page. Matched by the
draw list alone, a figure outside the live centre stayed in its attack in
the outer map (Daaki's report, 2026-12-06). So each entry also carries its
thing's look: its picture, cache slot and the frame drawn with its width and
height (Shattered Lands' things at DS:6694h, 20h bytes each: +0Fh the slot,
+11h the frame, +18h the picture; Wake of the Ravager's at DS:67BBh, 25h
bytes: +10h, +12h, +19h; a thing's +1 is its entry in the list, which is
how Ravager's entries, whose last word names no thing, are tied to theirs).
The Obsidian Edition's see-through figures (a party member hidden in
shadows, an invisible creature) change with nothing in the game's own state:
when the helper's STEALTH bits (header +204) or GHOST_TAB change, every
figure's page is drawn again, as the helper itself redraws the whole view.
`DS_WIDE_QUIET_CHECK=1` (with the two above) also checks the outer map
while nothing changes, every half second, as `[wide-quiet] [wide-stale]`:
in the thieves' fight 397 of 737 such checks found up to 147 stale pixels
before, 0 of 733 after.

The tick redraws, and the zoom's redraw at rest, run only while the game's
own code runs outside its interrupts (`bios_game_level`). With the Obsidian
Edition the helper's INT 21h EXEC stays open the whole game, so that counts
as the game's level; before, the zoom's redraw at rest never ran with the
mod.

## Scrolling with the wheel pressed

The Obsidian Edition's helper scrolls the map while the wheel is held down and
the mouse moves (DSCLOG's SCROLLING): the game centres its view on the drag
and draws it again, a step at a time. Two things the wide view did with that:

- Shattered Lands draws the new camera's view on the page on show before the
  flip, so a present in between put a half-drawn page (tiles out of line with
  the outer map, things not yet given the hour's colours) where the old
  camera's picture belonged. `hold_centre_till_flip` shows the last flip's
  own pass in the centre (drawn with the outer map, at that flip's camera)
  while the camera variable differs from the flip's, for half a second after
  a flip at most. (The first try kept a copy of the live page from the last
  picture whose camera agreed with the flip's. On a quick Windows machine a
  steady drag sets the next camera straight after each flip, so no picture
  saw them agree: the copy went stale and the centre trailed the outer map
  by a step or two, the view tearing at the centre's edges as it moved.)
- Between the steps the game copies a whole page onto the one on show
  (DSUN.EXE 2FFF8h, latch mode) with its arrow already at the mouse's new
  place, drawn by no pointer routine, so it has no pointer mark: it stood
  beside the arrow drawn at the mouse, a white tick or a second arrow.
  `mark_copied_pointer` finds it where the game says its pointer is (or the
  flip had it), as the shape the flip's pass drew, and marks it as pointer.

## Scrolling at an edge

Both games scroll smoothly at the edge of their own view: four pixels a flip,
while the camera variable (SL DS:1178h/117Ah, Ravager DS:1408h/140Ah) jumps a
whole tile, 16 pixels, every fourth flip, ahead of the picture. The pixels in
between are an offset on the scroll routine's stack. Passes drawn at the
variable put the outer map up to 12 pixels off the live centre, and it moved
in tile jumps while the centre glided: Daaki's recording of 5 December, and in
the stock pens at 2.5x 22 of 51 moving frames changed only the centre or only
the outer map (Ravager's after-ambush house: 24 of 90).

At each flip `true_view` matches the page just shown against the last flip's
cache within 24 pixels of the variable (a sample of every sixth pixel each
way, 0.3 to 0.6 ms), and where one place fits 95% of it the passes are drawn
there; a repeating floor that also fits a tile away loses to the nearer place.
`map.camera_x/y` is that real position, `map.var_x/y` the variable at the
flip, which `hold_centre_till_flip` and the between-flip redraws compare. After
it: 0 of 26 and 0 of 91 such frames.

The game only scrolls when its pointer is at its own screen's edge, which lies
inside the wide window. Within `WIDE_SCROLL_EDGE` (12 canvas pixels) of the
window's edge `wide_rim_point` gives it that edge (x 0 or 319, y 0 or 199);
elsewhere in the outer map the point stays 16 pixels in from the left and top
and 34 from the right and bottom, so the game draws its pointer whole there,
in its current mode. The mouse driver's range reaches its end at guest column
319 and row 199 (639, not 638), or the right and bottom edges never scroll.
The same edge lies inside the window, where the game's view ends: Ravager
scrolls with its pointer on column 318 or 319, and with the mouse resting
there the map ran on into the walls past the arena (Daaki's recording,
6 December). `map_mouse` keeps the pointer `GAME_EDGE` (3) columns and rows in
from the game's edges, except within `WIDE_SCROLL_EDGE` of the window's own edge
(where the game's view meets it, zoomed in or at the map's end).

A drag with the wheel held (the mod's SCROLLING) moves the view by how far the
game's pointer has gone since the press, and that pointer stops at the game's
own screen: the drag stopped there, and the rim point's mapping (`wide_rim_point`,
for the outer map) then threw the view about. Zoomed right out the game's screen
is a third of the window's width. While the wheel is held `host.c` follows the
mouse in map pixels from the window's corner (`wide_drag_point`, so the game's
view moving in the window where the map meets its edge changes nothing) and,
where the game's pointer would go past 24 pixels of its screen's edge on its
way out, lets the drag go and takes it again from the far side (a release and
a press each held until the mod's handler has had it, `queue_button(..., 1)`:
the mod takes the two told together for no drag). It lets go well inside the
edges, or Ravager scrolls by itself at the release. A drag can start anywhere
on the map (from the game's middle when the press is outside its screen). The
view then moves one map pixel for each one the hand moves, within a few pixels
(the mod keeps the view to 8-pixel steps, at each new press too), at 2x, 3x
and 5x in both games.

The thin dark lines along the tiles' edges in the same recording were the
game's own (the floor of a redrawn rectangle skipped its last row on a
tile's first row, so the helper's night colours went on it twice); the mod
mends it in both games (`floor_rect_last_row`).

## One picture: the centre from the passes

Until 7 December the centre was the game's live 320×200 page and only the
outer map came from passes: two pictures of two moments, joined at the
centre's edge. Every difference between them showed there: the outer map in
tile jumps while the centre scrolled four pixels a flip (before `true_view`),
figures split at the edge, a centre trailing the outer map on a drag, the
game's half drawn next view. Daaki asked for one solution to these
(2026-12-07): now the whole view is drawn by passes from one copy of the
game's state, the centre too (`draw_centre`, a pass at the real view), so the
centre and the outer map cannot disagree. A redraw skips that pass when it
drew every page over the centre anyway (Ravager from 3× in, every flip).

The live page still matters twice. It says when to draw: between flips a
change in its map pixels (a word over them, `live_map_key`, on the guest's
tick) draws the centre again, with the figures' pages, at most every 25 ms and
a third of the game's time. And it holds what the game draws on its page alone,
outside the routines the passes call: the outline of the member whose turn it
is (it blinks), the mod's hit chance over the foe under the pointer, a blow's
burst with its damage, a waiting member's hourglass. Right after a pass of the
centre the two pictures show the same moment, so where they differ is such a
mark: `take_overlay` keeps those pixels in the live colours and the compositor
draws them over the centre until the next comparison. In the pens' walk the
two differed in 0 to 400 pixels a flip (dust and shadows a moment apart); in
Shattered Lands' fountain fight 211 for the blinking outline. A page that
differs in a quarter of its pixels or more is another view (a fade, the game
half way to a new camera): no marks then. The game's arrow is never a mark
(an arrow copied without its tag is found as `mark_copied_pointer` finds it,
and no mark is drawn where the pointer is now).

If the live page's map differs from the last comparison's and no comparison
has come for 150 ms (an animation the game plays inside one call, with no
flip and no tick to draw on), the centre is the live page, as before, until
one comes (`live_fallback_check`; `[wide-centre] live page shown: 1`). A whole
fountain fight in Shattered Lands did that twice, a Ravager fight 64 times,
for a frame or two each.

Checked as well: Minute Meteors in the fountain fight (the casting sparkle
and the spell's floating name show), Ravager's damage bursts, hourglass and
turn outline, a talk box and a look box over the map, and the night's colours
(`nightprobe.py 1`: the centre matched the game's own page to the pixel).

Cost: `tools/bench_wide.py`'s Shattered Lands walk flipped every 26.6 ms median
(27.1 ms with the live centre); standing in the pens among many figures a flip
drew 5 pages instead of 4 (17.3 ms against 12.6 ms in the container); Ravager at 3× the same flips as before
(median 31.6 ms against 33.2 ms still, 43.7 against 44.1 ms moving), at 2× 6 ms
more a flip. `DS_WIDE_LIVE_CENTRE=1` puts the live centre back. With
`DS_WIDE_STATS=1` each comparison prints `[wide-centre] different=N of M`, and
`DS_WIDE_CENTRE_DUMP=folder` (with `DS_WIDE_CENTRE_DUMP_MIN=N`) writes up to 60
of them as pictures: the live page beside the passes' centre, the marks in
magenta.

### Glide: an even scroll pace

The games step the camera 4 pixels a flip, and flips come unevenly (Ravager
30-45 ms apart), so on a 60 Hz screen the map moved 0 or 6 window pixels a
frame. With the whole view one picture, `start_glide` (in `wide_flip`) keeps
the picture shown before the step and each present draws the map short of its
place by the part of the step not yet due, over the pace of the last steps
(an average of their spacing, 15-80 ms). The view so trails the game by up to
one step (about 30-40 ms); the strip the old picture lacks at the leading
edge (1-3 pixels at the start of a glide) comes from it. Only steps of 16
pixels or less glide; a zoom, an area change or a still camera ends it.
`DS_WIDE_GLIDE=0` turns it off. Modelled on the flip times of a Ravager edge
scroll in Tyr, a 60 Hz screen moved {0: 47, 6: 55} window pixels a frame
without it and mostly 3-4 (spread 0.9 against 3.0) with it. The container
presents only about once a flip, so the gain doesn't show in its recordings.

## Mouse and spawning

A left click on the wide rim walks the party there in two steps, since the game only takes a point of its own 320×200 view. The runtime keeps the spot in world coordinates and clicks the open view point nearest the edge on the line from the view's middle (160,100) towards it, stepping inward past interface pixels and the helper's panel. Each host loop then checks the spot against the camera: once it lies 4 pixels inside the view, the runtime clicks it there (a press released 120 ms later). If the camera has not moved for a second, it clicks the edge again, five times at most; a new click, an area change, another screen or ten seconds drop it. Other buttons on the rim are ignored. In the stock pens at 2×, a click at canvas (600,525) sent the party 144 pixels west and the follow-up click landed at view (4,92); in Ravager's Tyr the camera pauses between steps, and two clicks at the top and bottom of the 2× rim reached their spots after three and two edge clicks. `wheel=N` and `wideclick=` in input scripts use the same path; `DS_WIDE_STATS` logs `[wide-rim]` lines.

Before the rim clicks, the wide rim ignored clicks. The live centre projects to the game's existing 320×200 mouse space. A tagged interface pixel or an open panel takes precedence. In a 960×540 window, a click at (50,245) left the pens party at (1672,344), the camera at (1512,240) and the guest pointer at (253,46). A centre click at (524,241) delivered (189,80) to the game.

The fountain ambush created five new creature entries with feet in the outer band in the wide sample. Their x coordinates were 1128–1144 at camera x=728, 80–96 pixels beyond the real view's right edge. A Gedron walk saw one new non-party creature in the rim and the short pens walk saw none. These are counts for these routes. The sampler compared slot and creature identity in the 520-entry combatant table at (load+3972h):0C36h and feet at DS:669Dh/669Fh, stride 32. A region change resets the comparison. Moving the same existing figure into view does not count. Avoiding the scripted pop-in would require a separate game/mod change to the spawn placement relative to the game camera, including scripts that place their own ambushers.

## Play checks

| Check | Observation |
|---|---|
| Pens, fountain-user fight, Gedron street | Two successive native flips matched in both replay processes for all three checkpoints. |
| Stock SL | Walks in the pens and Gedron. The opening fight entered states 2 and 3 and returned to 0. Saved to slot 2 and loaded it. The overhead map and character inventory displayed at native resolution. |
| SL with Obsidian | Pens and Gedron walks. The fountain fight finished after 38 fightout.sh passes with fight_on 0. A separate pens session wrote SAVQ02.SAV, loaded it from the QUICK page, walked and opened the overhead map. |
| Wake of the Ravager | The stock Draxan ambush reached fight state 2, then 3, then 2 at 3CB0:0019h. The captures remained 320×200. |
| Wide off | The menu regression passed. A stock inventory frame and a load-menu frame also matched the original #57 executable pixel for pixel. The stock and Obsidian generated directories passed their SHA-256 checks. The play logs above contained no “no function” lines. |

Gedron used the game's own region-start command in a disposable image. The Loader playtest used its memory-file interface with a test-only Linux allocator mapping. The review folder contains eight 1920×1080 PNGs. The native comparisons use the nearest-neighbour 1440×1080 fit and side bars of the phase 1 window. Captures and local fixtures stay outside Git.

## Timing before the first review

The walk times the scripted opening, including the fight, under a fixed DOS clock. Guest flips and CPU composition are measured independently on the guest and display threads. The measurements exclude display-driver upload and physical scanout. Run tools/bench_wide.py with the player and the SL game directory to repeat the paired test.

| Linux developer build (GCC 14, -O1) | Samples | Median | p95 |
|---|---:|---:|---:|
| Native map flip interval | 413 | 14.19 ms | 31.67 ms |
| Wide map flip interval | 489 | 14.34 ms | 34.04 ms |
| Four new pages and interface | 8 | 30.57 ms | 94.23 ms |
| Cached pages and interface | 484 | 1.04 ms | 1.30 ms |
| 1080p CPU composition | 2,630 | 1.07 ms | 1.86 ms |

The Linux median flip interval increased 1.1%. Camera changes can exceed a 16.67 ms frame, particularly in the opening sequence. The sample counts differ because the route runs in wall time. On a separate warm pens walk, 21 four-page refreshes took 17.68 ms median and 22.40 ms p95.

| GitHub Windows, release GCC module | Samples | Median | p95 |
|---|---:|---:|---:|
| Native map flip interval | 151 | 14.24 ms | 22.68 ms |
| Wide map flip interval | 87 | 14.28 ms | 66.53 ms |
| Four new pages and interface | 11 | 10.45 ms | 12.92 ms |
| Cached pages and interface | 79 | 0.65 ms | 0.72 ms |
| 1080p CPU composition | 2,857 | 1.14 ms | 1.54 ms |

The Windows median game cadence held. The high-percentile interval grew on both systems. These wall-clock routes reached different numbers of flips, so the interval comparison alone cannot attribute every long frame to the renderer. A firm 60 Hz guarantee remains open. [Windows runner](https://github.com/daaki85/darksun-recompiled/actions/runs/47017650363/job/143952844177)

The Linux title test used the same linked stock game objects and four simultaneous pairs of 28-second runs with CPU assignments reversed between pairs. Median throughput was 32,145 polls/s on phase 2 and 24,959 on main (51e1e35). All four pairs cleared the 3% slowdown limit. Absolute samples varied with host load.

## Walking after the first review

The Linux 150-second opening route measured a native flip interval of
14.21 ms median and 35.02 ms p95 (413 flips). Wide measured 16.50 ms
median and 34.55 ms p95 (493 flips). A one-page refresh including UI cost
7.49 ms median and 11.45 ms p95 across this route. The eight multi-page
fills cost 24.74 ms median and 42.41 ms p95. CPU composition measured
1.07 ms median and 4.63 ms p95. Runs use wall-clock input and may spend
different numbers of flips at a given location. Each reported slow
interval is now paired with its preceding guest redraw in the benchmark log.

On the Windows runner, wide p95 was 22.62 ms over 418 flips and native
p95 was 23.46 ms over 415 flips. Their medians were 14.20 and 14.21 ms.
A one-page refresh cost 2.82/3.52 ms median/p95, a page fill 7.72/13.16 ms
and 1080p composition 0.68/1.07 ms. The 15-second interval followed a
10.28 ms redraw. [Windows walk and per-frame results](https://github.com/daaki85/darksun-recompiled/actions/runs/47033516151/job/144005344927)

## Changes shared with phase 1

The display and mouse routing are in runtime/host.c. The shared VGA file supplies tagged scratch planes, scanline addressing and palette conversion. The panel file exposes the helper's existing picture and hides its old rectangle only in private guest memory. BIOS, DOS and dispatch isolate services reached by the guest draw. CMake includes the new renderer, legacy image tests explicitly select DS_WIDE=0 and the build workflow runs the walk benchmark. Phase 2 changes neither the lift nor the mod.
