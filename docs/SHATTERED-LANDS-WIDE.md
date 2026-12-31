# Shattered Lands at 640×360

Phase 2 renders the game's map at 3× on a 1920×1080 canvas (the mouse wheel zooms it from 2× to 5×: [Zoom](#zoom)). The interface and pointer use 5×. A fresh window opens at 960×540. A remembered window keeps its size. Every other screen has a wide presentation too: [Wide screens](WIDE-SCREENS.md). `DS_WIDE=0` gives the original 4:3 picture throughout. Wake of the Ravager's wide map works the same way, with its own drawing: [Ravager at 640×360](RAVAGER-WIDE-MAP.md).

## What a flip does

At the game's CRTC start-address write, the runtime reads the logical page table at graphics CS:0006h, and the camera and region at DS:1178h, 117Ah and 117Ch. The world is 2048×1568. A window starts 160 pixels left and 80 above the real camera. Four 320×200 views spaced 320 across and 160 down cover that window. Each source camera is clamped to 0..1728 and 0..1368. Cropping in world coordinates leaves black beyond the map. In a sampled 40-row page overlap, the pens agreed on 25,600 of 25,600 indexed pixels, Gedron on 76,800 of 76,800 and the fight on 102,398 of 102,400. On a full redraw the lower page supplies the overlap. Subsequent flips shift the retained indices by the camera displacement. Horizontal or vertical movement redraws two pages over the exposed strip, diagonal movement three. A region change, a return from a modal screen or a displacement at least 320 pixels horizontally or 160 vertically redraws all four. Pages holding a figure are redrawn as described under [Figures in the outer map](#figures-in-the-outer-map); otherwise at rest one quadrant refreshes per flip. The centre is drawn by a pass too ([One picture](#one-picture-the-centre-from-the-passes)).

The whole-view routine is 19BF:00F1h in the 00A0h load layout (linear 19CE1h, the prototype's 213E1h at its higher load address). Its terrain and object calls are 2260Eh and 1E5D2h. Each shifted pass calls those with the arguments of the original routine. At the real camera the runtime runs the two interface calls, 1A34Ah and 1A308h, against tagged VGA planes to identify interface pixels. It captures the game's pointer with 2A04Dh. The compositor applies the palette, the game's own marks over the centre ([One picture](#one-picture-the-centre-from-the-passes)), the centred interface, the helper's panel at bottom right and the pointer. The Loader and its helper still own the panel contents and controls.

In both games the host skips the helper's VGA copy of the combat log. The window keeps a copy of the log with each map snapshot. Just before uploading the picture it draws the log at 5× and then the pointer. It restores the covered pixels in reverse order, even when the pointer is outside the window. A busy frame can therefore reuse a clean canvas. Screenshots include both layers. `tests/wide_panel_layer.c` checks the border and the restored canvas during diagonal movement at all five zoom levels.

A pass gets a private CPU, 1,114,112 bytes of conventional/HMA storage and a copy of the VGA planes, latches and graphics/sequencer state. The live RAM copy costs one linear copy per pass; it leaves out the two marks the Loader finds the game's memory by ("DARKSUN-RECOMPILED" at FFFC0h and the BIOS date at FFFF5h, runtime/wide_copy.h), or the Loader takes the copy for the game. Sprite loads can seek an open DOS file or evict a sprite into XMS. Each pass keeps private file offsets and copies referenced XMS blocks at 4 KiB granularity. A service outside the implemented set abandons the speculative frame and displays the original one. The register and address inventory gives the three measured write sets and the replay method. [Redraw writes](research/SL-WIDE-REDRAW-WRITES.md)

### Helper lighting and image identification

The cache holds the original palette indices. On each map flip the compositor
reads the installed SL helper's tail segment (header +1834) and NIGHT offset
(+1901). With the pass enabled and the floor visible it remaps the entire
world crop from the current table. The extended LIGHTNIGHT layout supplies
five additional tables and four equipment bytes. For things 0–3 present in
the draw list at DS:6690h (count DS:1F72h), the host places each light at the
same world position as the helper, eight pixels above the feet. After the
equipment bytes, WLD1, WORLD_ON and the map things' profiles (a kind 1-5 and
the flame's depth, a thing; the kind's top bit is the Loader's mark for a
thing standing in a light, masked off) give the map's own lights: every thing
with a profile, at WORLD_COLLECT's centre (its picture's middle across, the
depth below its top less its rise), whether or not the game's draw list holds
it, so the wide rim has the braziers and bearers the middle has. The radii and
tables are the helper's (the mod's `dos/light_sizes.inc`, 15 and 15 bytes
right after the profiles; a helper of before 2026-12-08 has other bytes there
and gets its own sizes from the program). Bands use the
helper's inclusive spans, draw order and original source colours. The
centre, drawn by a pass too, is remapped with the rest; the UI pixels and the
game's own marks laid over the centre keep the colours they were drawn in. Only
the live centre (`DS_WIDE_LIVE_CENTRE=1`, or the live page shown while no
comparison comes) shows the game's own picture, already tinted by the helper.

**In full color** (`runtime/wide_light.h`, 2026-12-28; both games). The helper's
tables give each color the nearest of the same 256, which leaves about 37 of
Shattered Lands' 217 colors at midnight. So the map keeps its daylight numbers,
and a light code stands beside each dot: the steps of firelight and of the
blue-white lights (0-63 each), or a depth of magical darkness. A dot's color is
its number's row for that code, worked out from the live palette when first
asked for, so cycling colors and fades go on in the light. The Loader tells the
hour's light itself: 12 bytes at FFFD8h, after the program's name, written only
where the program put `LIT1` at its start. With an older mod, with
`DS_WIDE_LIGHT=0` or while the live page is shown, the helper's tables are used
as before; they are still worked out beside it, for the comparisons with the
game's own page. `tests/wide_light.c`.

**The street and the rooms, each in its light** (2026-12-30; both games). The hour's light went by where the leader stands, for the whole picture: from
inside a house the street at midnight was as light as the room, and from the street the rooms were as dark as it. On an area with houses the Loader
now tells the other light too (`LIT2`, 12 bytes at FFF10h: 1, the open sky's, or 2, the houses', then its color as `LIT1` has it), and `light_places` in
`wide.c` puts `LIGHT_OTHER` in the code of each dot that is in it. The area's map of the open sky (`wide_sun.h`) says which squares are which. A wall seen from the front is as light as
the ground before it, a wall that runs down the map as its room, a window as what lies behind it, and people and things as the ground they stand on. It needs
Moving shadows (the map of the sky) and Lifelike light (the walls' feet): with either off the whole picture is in the leader's light, as before.
`tests/wide_walls.c`, `tests/wide_light.c`.

### The lights' reach and glow

(`runtime/wide_glow.h`, 2026-12-29; both games.) The helper's lights reach 30 pixels
(torch), 44 (lantern) and 60 (coin). `book_reaches` in `wide.c` puts the *Player's
Handbook*'s in their place (p. 118, Table 63; 5 feet are a square of 16 pixels, *Combat &
Tactics* p. 11): candle 16, torch 48, lantern 96, campfire 112, bonfire 160, continual
light 192. The book has no brazier, which stays a torch, nor banked coals (24, as before).
The darkness lantern keeps its 60. The helper gives every open fire one kind, so
`fire_kind` tells campfires (8) and bonfires (9) by their picture, game by game.

Over that lies a glow: each dot holds the lights' color that falls on it (`light`)
and a halo close round a flame (`halo`). `glow_color` adds them to the dot's color in
the night. `light` never takes it past its color by day; only the halo does.

While the map is drawn so, the program writes `BOOK` at FFFE4h, behind the Loader's 12
bytes of light. The Loader then uses the same reaches for the rules (who stands in a light
at night: the mod's `worldlights.py`, whose picture lists must stay the same as
`fire_kind`'s). Without the mark it keeps the helper's sizes, as in DOSBox.
`DS_WIDE_GLOW=0` turns off the glow, the reaches and the mark, and so does
`DS_WIDE_LIGHT=0`; `DS_WIDE_GLOW=light,halo,reach` tries other strengths (`1,1,1` as
shipped). `tests/wide_glow.c`.

### The colors kept between pictures

(`runtime/wide_shown.h`, 2026-12-30; both games.) The window shows the map as often as the
screen can, 120 times a second and more; the game changes a few of its dots some ten times
a second. By night a dot's color takes its light, the richer color twice and the glow, and
all of it was worked out for every picture. Now `shown_line` keeps each dot's color with
what it came from (`ShownFrom`): its number, marks (a figure's among them), light, glow and
place in the area. While these are the same, so is the color. What all dots share (the
hour, the sheet of richer colors, a window over the map) voids every kept color when it
changes, and so does a palette in which more than 64 numbers change at once. Fewer are
water or embers: those numbers are left out until they have been still for three seconds.
Dots in a figure that glides and magic items' shines are worked out each time, as before.
**A new input to a dot's color must go into `ShownFrom` or `ShownBy`**, or old colors stay
on the screen.

**Zoomed out** the map has half a million dots, and looking at each still took 7 of a
picture's 9 ms. So they are looked at in spans of 64: a span that was good since the last
redraw of the map (`map_made`) is copied as it is, and after a redraw its numbers, marks,
light and glow are compared as a whole. Only a span that differs has its dots looked at.
**Whatever changes the map's dots, marks, light or glow must count up `map_made`**, as
`redraw` does.

**A thing's shade** lies on dots that don't change when the thing goes (the jann's tents).
So when a dot of the richer sheet turns from thing to ground or back (`RichMap.turns`), the
colors kept within `RICH_REACH` dots of it are forgotten (`shown_forget`). They are right
again in the next picture; `DS_WIDE_CHECK_SHOWN=1` counts them in the one between, some
dozens of dots when an area comes up or a thing goes.

Milliseconds of work a picture (median, headless on Linux), in 0.3.4 and now:

| Scene | 3x, day | 3x, night | 2x, day | 2x, night |
| --- | --- | --- | --- | --- |
| Slave pens, standing | 4.9, 3.2 | 8.8, 3.7 | 8.5, 3.8 | 15.4, 4.9 |
| Slave pens, walking | 4.7, 3.4 | 8.4, 4.1 | 8.7, 3.8 | 15.8, 4.8 |
| Tyr, standing | 6.7, 3.0 | 10.5, 3.3 | 9.0, 3.6 | 16.2, 4.2 |
| Tyr, walking | 6.0, 3.2 | 9.6, 3.4 | 9.1, 3.8 | 16.6, 4.5 |

`DS_WIDE_SHOWN=0` works everything out as before. `DS_WIDE_CHECK_SHOWN=1` does both and,
with `DS_WIDE_STATS=1`, prints how many shown colors were wrong: none in either game, by day
and by night, standing and walking, at 2x and while the wheel zooms, nor in Shattered Lands'
fountain fight or behind its inventory. `tests/wide_shown.c`.

### Soft shade, dust and see-through figures

(`runtime/wide_soft.h`, 2026-12-29; both games.) The helper draws all three by
changing a dot's number for another of the 256: DARK's for a shadow, LIGHT's in a
pattern of dots for dust, BLEND's for a hidden or invisible figure. The map keeps
those numbers, for the comparisons, and beside each such dot a mark (32 bits,
`own_colors.h`): the number before, how deep the shade, how thick the dust, the
figure's own number. The picture works the color out from these, in the dot's light.

- **Telling them apart** (`soft_mark` in `vga.c`): the helper reads a dot and
  writes the same place, one plane at a time, and its registers say through which
  table: DS:BX DARK's, FS the far block's with BP the dot for dust, BH a figure's
  dot. Rings and marked squares use the same tables with other registers, and stay
  as drawn. A helper that drew these in another way would show its own numbers.
  The far block can lie past 1 MB (in the HMA): no 20-bit wrap there.
- **Soft edges** (`soft_floor`, after a pass's floor and before its objects): a
  shadow's edge over a dot each way, a puff's dots averaged over four, on ground
  that takes dust alone.
- **How deep**: Shattered Lands' shade is the one its artists painted beside their
  walls (red x0.83, green x0.69, blue x0.72, measured in the pens); the sequel's is
  even, x0.74, DARK's own. The sequel's dirt has few darker numbers, so its walls'
  shadows were blotches or missing there, and now show as they do on stone.
- **The game's page** is a moment older or newer than the pass, so puffs and
  shadows differ in it: such dots (`soft_only`) are no marks to lay on the map.
- A pass that draws its floor again for a far figure's shadow does so after its
  page is read; the marks are read with the page, or they were the second floor's.

`DS_WIDE_SOFT=0` turns it off, and so does `DS_WIDE_LIGHT=0`. No slower to show; a
pass's floor takes about 0.2 ms more (container, zoom 3). `tests/wide_soft.c`.

### Richer map colors

(`runtime/wide_rich.c`, 2026-12-29; both games.) Each dot of the ground, the walls
and the things on the map is shown in a shade of its own. Its number stays, and so
does what the games draw: a sheet of small changes, as large as the area, is laid
over the color of a dot as the picture is put together (`richer` in `wide.c`).

- **The sheet** is worked out when the game opens an area's file (`rich_opened`, called
  from `dos.c`), on a thread of its own: about a second here, 64 MB kept. The thread draws the
  area from the player's files (tiles, the things of `ETAB` from number 1000 up, walls) and
  works on that picture. Until it is there the map has its old colors.
- **What changes**: sand and dirt shift slowly, by the ground's own color round
  about; each brick and paving stone, as its dark edges cut it out, differs a
  little; rock is lit at its rim and darker at its foot; things are rounded; water
  is deeper away from its shore; lava is hottest in the middle; lava and fires light
  what is near.
- **Where water is** can't be told by color, so a table has each area's tiles and
  pictures (`waters`). Fires go by their pictures (`fires`, from the mod's
  `worldlights.py`), and lava by the numbers that cycle.
- **Only the map's own dots**: a dot whose number isn't the file's at that place is
  something else (a person, an open door) and keeps its color. Lava, water and
  fire move, so there any number of theirs will do.
- **The shade beside a thing** is kept apart from the other changes, with the way to the nearest
  dot of that thing. Once the ground was seen there the thing is gone, and its shade with it.
- **Night**: the change comes after the dot's light. The light of fires goes as
  the hour grows dark, and is left to the map's own lights then; lava still glows.

`DS_WIDE_RICH=0` turns it off, and so do `DS_WIDE_SOFT=0` and `DS_WIDE_LIGHT=0`.
`DS_WIDE_STATS` tells how long a sheet took. `tests/wide_rich.c`.

### Moving shadows

(`runtime/wide_sun.c`, 2026-12-30; both games, with the mod's Loader.) Under the open sky, shadows
follow the game's clock.

- **Direction and length**: each dot of height throws the shadow half a dot down, and to the side by
  half the tangent of the sun's angle from noon, two dots at most (`sun_now`). That is left in the
  morning and right in the evening. The shade the artists painted by the walls is 15:00's.
- **Night**: one moon casts softer shadows from 18:30 to midnight, another from 3:00 to dawn. From
  midnight to 3:00 there are none. Near fires and carried lights the moon's shade fades.
- **The painted shade is lifted first**: in Shattered Lands' seven walled maps the numbers of shaded
  ground go back to the lit ones. The new shade is as deep, and of the same tint, as the painted one was.
  A number counts anywhere, only where the walls shade the ground at 15:00, or there and in every square
  with an eighth of such dots (the arena's).
- **What casts**: walls, stalls, tents, trees, rocks, bone fences and figures. Doors in walls cast nothing.
  A fence throws the shadow of its picture's outline, so light falls between the bones. One that runs up
  the screen (the arena's sides) throws one a bone (`pales`). A gate that opens throws its second frame's
  (`sun_open`), at once (`sun_stale`).
- **Shade drawn into a picture** (Shattered Lands' bones, rocks, crystals and cacti) is taken out too:
  dots of the ground's shade numbers that hang together and reach the picture's edge (`sun_shade`). The
  Loader names the pictures and the numbers. The floor shows there again once a view's things are drawn
  (`sun_unshade`). Shade that is a picture of its own, beside cacti and crystals, goes the same way. Where the shade falls on another thing, it stays; so does a wagon's and the pale tree's.
- **What the Loader tells**: `SUNSHADE.DAT` (Wake: `SUNSHAD2.DAT`) says where the sky is, where walls
  stand and which pictures cast; the hour comes in the eight bytes at FFFE8h, once the program
  has put `SUN1` there. Without either, shadows are as the games have them.
- **Cost**: an area's shade is cast again each quarter of a game hour, in 0.4 to 28 ms.

`DS_WIDE_SUN=0` turns it off. `tests/wide_sun.c`.

### Lifelike light

(`runtime/wide_relief.c`, `runtime/wide_walls.c`, 2026-12-30; both games, with **Full color light** and
**Richer map colors**.) The ground has slopes, and light stops at what stands in its way.

- **Slopes**: worked out from the tiles with the rest of an area's sheet, on its thread. A light dot is
  high and a dark one low. The tiles are painted as lit from the upper left, as at 15:00, so that light is
  taken off a dot before the light of the hour, a fire or a carried light is put on. The picture is as
  drawn at 15:00.
- **Glints, thrown back light, lava**: water and wet mud glint toward a light. Lit ground throws a little
  light on what is round it. Lava has a halo.
- **Walls**: the game's live map of ways (DS:0556h, Wake DS:0538h) says where a wall or a shut door is
  (C0h). A light sees a square or it doesn't, with soft edges. Most of Tyr's windows are marked as open to
  sight there (40h), so light falls through them; a few are solid, and stay dark.
- **Things and people**: a post for each picture that casts a shadow by the sun, and for each figure,
  shades the ground away from a light. The shade is the look alone: the rules count walls. On the ground
  it is drawn dot by dot from the picture's outline (`runtime/wide_cut.c`), as from a flame 60 dots up:
  dark right under the feet, sharp there, softer and wider further out. The sun's shadows of figures, trees and pillars use the
  same outlines.
- **What stands is lit by its foot**, not by the ground behind it, so a wall or a door is lit whole. A
  flame on a wall counts from the ground in front of it.
- **What the Loader is told**: `WALL` at FFFD4h, beside `BOOK` at FFFE4h, while walls stop the light. The
  Loader then asks for a clear line to the light in its night rule.
- **Cost**: 1.6 to 2.6 ms each time the light is worked out (about ten times a second), against 0.7 to 1.0
  without. A picture that changes whole takes 1.5 to 2.5 ms more, and one that doesn't change no more.
- **Laid a row at a time** (`runtime/wide_shed.c`, 2026-12-31): what a kind of light gives in the open is worked out once, and
  kept for the next light like it. A light then goes on the map a row at a time, as far as the walls let it. Its light, its
  direction and its glow go on together. Where no wall stands anywhere between a flame and a dot, no ray is followed
  (`no_wall`), and which squares are doorways is worked out only when a wall or a door changes. The numbers are those of the
  old way, dot by dot, which the tests keep (`tests/light_by_dots.h`). Measured
  on a walk at 21:00 at 1920x1080, the light's middle time went from 5.5 to 3.2 ms with one lantern and from 10.5 to 5.2 ms with
  four (Wake: 5.2 to 3.2 and 9.8 to 5.6), out of 17 to 35 ms for a whole new picture of the map. `DS_WIDE_STATS=1` prints it
  (`[wide-light]`), and what the window takes to color a picture (`[wide-colors]`).

`DS_WIDE_RELIEF=0` turns it all off, `DS_WIDE_WALLS=0` only what stops the light. `tests/wide_relief.c`,
`tests/wide_walls.c` (the outlines too), `tests/wide_shown.c`, `tests/wide_shed.c`, `tests/wide_rays.c`.

Startup compares eight bytes at each of the five SL draw entries (just
beyond the helper's six-byte terrain patch at that entry). Flipping one bit in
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

## Scrolling zoomed out: the area kept as drawn

At 2× the crop is nine views of the game's own 320×200, and one pass of a view costs about 1.1 ms for the floor and 3 to 4 ms for
the objects and figures (Linux container). A step of the camera (4 dots in both games) drew every page a creature stood in: all nine
in Shattered Lands' pens, five to seven in Tyr. As a game flips once a step, the map also scrolled more slowly than in the original view.

`runtime/wide_kept.h` keeps the whole area as the passes drew it, ground, scenery and still figures, in cells of 4×4 dots. A step now
copies the strips it uncovers from there, and at most one pass a step draws ahead of the camera, up to 64 dots. The figures that moved
or changed are drawn in close views, moving or not, in both games at every zoom. Night, the lights' circles and the wall's shade are
put on afterwards as before, so a change of the hour touches nothing that is kept.

What is kept is forgotten where it may no longer be true:

- a figure that moved or changed: its box, before and after (`choose_figure_boxes`);
- a door, a chest or another thing of the map that came, went or changed, also far from the window: 160 dots round it
  (`forget_changed_things`, from the draw list, which holds the whole area's);
- anything near the window drawn more than 5 seconds ago is drawn again, one pass at a time (`KEPT_OLD`);
- a load, a new area, a new zoom or a closed window: all of it.

Only the passes of a flip are kept. A tick can fall while the game puts away pieces of the ground, and a pass of that moment has blank
squares in the walls. The first 16 columns of a view are not kept either: the game leaves out part of a wall there.

A scroll by the screen's edge, median and p95 between flips (Linux container, one game at a time):

| Scene and zoom | before | now |
|---|---|---|
| Shattered Lands' pens, 2× | 57 / 86 ms | 16 / 30 ms |
| Shattered Lands' pens, 3× | 42 / 86 ms | 15 / 36 ms |
| Wake of the Ravager's Tyr, 2× | 34 to 42 / 57 ms | 21 / 37 ms |
| Wake of the Ravager's Tyr, 3× | 29 / 54 ms | 17 / 36 ms |

The original view steps every 14.3 ms. `DS_WIDE_KEPT=0` draws as before; `DS_WIDE_KEPT=2` forgets nothing, so that
`DS_WIDE_CHECK_STALE=1` can be seen to find what it should. `DS_WIDE_FILM=file` with `DS_WIDE_FILM_FROM` and `_TO` (seconds) writes the wide picture
60 times a second in a headless run, raw 1920×1080 BGRA (`runtime/wide_film.h`). Test: `tests/wide_kept.c`.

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

The Obsidian Edition's figures move while they stand, on this program alone (its `idle.py`): the game then flips
some nine times a second for as long as one is in view. The four pages meet in the middle of the picture, where the party
is, so one wyvern there had all four drawn at every flip: 28% of the game's time on a slow computer, and a crowd of 15 took 49% and
slowed the game's clock from 96 to 70 a second. With the camera still, `draw_close_views` now draws only what
changed, by as few 320×200 views as cover it, each set where the figures are (whole pages when one box is
bigger than a view), and one page in turn every 200 ms (`PAGE_TURN_US`). The same wyvern takes 8% of the time, with the
clock at 96, and the crowd's clock is at 82 to 90; Wake of the Ravager's fight went from 59% to 29%, its clock from 88 to 95.
Both games had 0 stale pixels in every check (`DS_WIDE_CHECK_STALE`).
What the clock still lost were the timer's ticks in passes longer than 20 ms, two or three views of a crowd: they are now delivered once the pass is over,
up to a tenth of a second's (`PIT_CATCH_UP` in `runtime/bios.c`). The slave pens' crowd went from 95 to 96, and with every processor busy from 78 to 92.
These figures move only where the player sees them. The game knows its own 320×200 view alone, so at each redraw the program writes how much of
the map is seen in four words at 0040:00F4h, which the mod's routine reads (`view_seen` in `runtime/wide_view.h`; mod #1718).

Three gaps in that were closed later (#411, #412). The page in turn moved on at every flip, also when its 200 ms weren't over,
so a steady rate of flips gave the same few pages every turn (at 12 a second one column of nine pages); now only a turn that is
taken counts. The game leaves out part of a wall that begins left of its view, wrong in up to 16 columns, so the close views begin a tile
further left and don't show it (in the pens a strip of 8×16 pixels changed back and forth). And after a load, a new area or a closed window
the game still loads pictures, a figure's shadow for one, which no entry shows: for a second (`SETTLE_US`) every flip draws the whole map.
Loaded and with the menu opened and closed, the pens then had at most one stale pixel in a check (before: up to 464) and Tyr none (up to
60,882). That pixel lies where two pages of the zoomed out map overlap. At rest the map takes the same time as before (8% in the pens).

The shadows had a gap of their own (#412), which showed most with the figures that move while they stand. The Obsidian Edition's helper casts them while
the floor is drawn, before the figures: from a figure's picture if the game has it in memory, else from that frame's shadow as last kept, or
another frame's. The game loads no picture of a figure far from its own view, so out in the wide map a figure had none, or another step's, by
what happened to be in memory at each pass. A pass loads the pictures itself, but in its copy of the memory, which is
thrown away. Now `runtime/wide_shadows.h` notes what the helper keeps in the copy, and each pass begins with the shadows of the figures round its
view, put into the helper's table in the copy (the game's own memory is never written). A view with a figure whose frame isn't known yet is
drawn once more when the pass has learned it. Wake of the Ravager's helper keeps a frame as the figure is drawn, so each is learned at once; Shattered
Lands' as the floor is drawn, so its floor is drawn again for it, and as the game lets go of pictures even within a pass, a frame is asked for
three times at most (`SHADOW_TRIES`) and the one most like it is cast till then: nearest to it in width and height, then in number (`like_shadow`;
by number alone the red horror, long from the side, had the shadow of its front for its first 10 to 20 seconds). At rest in the pens with the dice log attached (the
Loader switches Shattered Lands' shadows on) some 60% of the checks had stale pixels, up to 721; now 6 of 400 had, up to 18, besides the pixel above.
Tyr had 16 of 1,010, up to 90, and now none of 1,338. It takes 17 µs of a pass's 6 ms, and 3 passes in 1,000 are drawn twice. A figure's box is drawn again as far down as a
shadow falls, 48 dots below its feet (`FIGURE_DOWN`; 24 left the end of a tall figure's shadow behind when it changed).

Such a figure moves by whole dots, each two to five pixels of the screen, so its breath went up and down in jumps. In the
picture shown, a dot of the map that changes in one of them now goes from the old colour to the new one over the time the step
lasts, 60 to 300 ms, at the window's own rate (`runtime/wide_ease.h`, `ease_figures`): a head a dot higher slides there. The passes' map stays as
it was drawn, and a figure that walks, strikes, turns or comes to rest changes at once (`thing_rest` says which is which, `TURN_US`), as
does everything when the map moves. So does the way it came, the last 0.3 to 0.6 seconds of it (`way_of`): the room round a standing figure
reaches over its neighbours, and a piece of one that had walked off stayed there, fading. A dot that takes a third colour on its way keeps its time. It takes no time of the game's, and the window's thread took 48 of 100 with it and 47 without, on a machine that
draws without a graphics card (nine figures in view). `DS_WIDE_EASE=0` shows each step at once. Test: `tests/wide_ease.c`.
The marks (what the game draws on its live page alone, `take_overlay`: a blow's burst with its damage, a missile) are never eased, though they lie over
such a figure (`mark_index`, `world_pixel`): eased, a burst of 0.4 seconds took 0.2 to come. Test: `burst_over_breathing` in `tests/wide_rest.c`.
Nor is a lasting spell's area (`publish_areas`: the draw list's copies, flag 20h): Storm of Vengeance's bolts were gray from the box of a breathing
figure down.

The tick redraws, and the zoom's redraw at rest, run only while the game's
own code runs outside its interrupts (`bios_game_level`). With the Obsidian
Edition the helper's INT 21h EXEC stays open the whole game, so that counts
as the game's level; before, the zoom's redraw at rest never ran with the
mod.

## The picture stands still

Both games centre their 320x200 view on whoever acts, walks, strikes or is shot at (Shattered Lands 191F:01FFh and 0281h in the
file, Wake 1C5F:018Ch), and draw a flight only in that view and wait for it there. So the game's view is left to move as it
likes, and the wide picture has a camera of its own (`runtime/wide_still.h`: `still`, the place the game's view would have in the
picture's middle). It never moves by itself (Daaki, 30 December 2026). `place_picture` sets it at each redraw, by what moved the game's view:

| What moved it | The picture |
| --- | --- |
| a new area, a saved game loaded, a tunnel's other end, or the wide view just put up | is there at once |
| scrolling at the window's edge, the right stick, the helper's scrolling in a foe's turn | goes along with the view, which is first brought to the picture (`scroll_pass`) |
| a drag with the wheel | is where the hand has the map, however far that was at once (`hand_put_x`) |
| H, Center in the game menu, a click on the area map | glides to the view |
| the game itself | stays, also when the party walks out of it or somebody acts out of sight |

A load shows in DARKRUN.GFF being made anew (`wide_file_made`), as the area can be the same one: Wake then came up without the party in
the picture when the player had scrolled away before. (The area's own file is no sign of it: a save, a talk and a lock open that too.) A tunnel shows in the leader standing more than 160 dots from where they stood at the last
redraw (`placed_elsewhere`), outside a fight. H and Center glide in 0.35 s (`STILL_PAN_US`); with no ground in common there is no glide.

In the map's lower right corner the picture can go no farther, so there the log goes to the canvas's lower left instead
(`log_aside`, `log_left`): when whoever acts or leads is under it and wouldn't be on the other side (`spot_seen`). It comes back when they'd be
hidden there and not on the right, once the picture is out of that corner, and in a new area. `in_panel` is every hit test's.

From 0.3.1 to 0.3.4 the picture went to whoever acted out of sight, near its edge or under the log. Ways that slid along with the party
instead were tried, and not chosen.

Center and H are told by the view (`leader_asked`), as Shattered Lands centres on the leader by another routine than Wake.

A click beyond the game's view on somebody to look at, talk to or shoot needs the view there, as the games' finder knows only
that. `scroll_pass` sends it in one go with the game's own centring routine, and the click is given again 50 ms later
(`wide_rim_follow`).

`DS_WIDE_STILL=0` has the picture follow the game's view as before 0.3.1. Counted at 2x (`DS_WIDE_STATS=1`, the lines
`camera=... picture=...`): Wake's opening fight 31 moves of the game's view and none of the picture, Shattered Lands' fountain fight 52 and 2.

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
- Between steps Shattered Lands copies a whole page through the VGA latches
  (DSUN.EXE 2FFF8h). Both pages stay free of the pointer, so the copy
  carries only the background. See [the pointer layer](WIDE-SCREENS.md#the-pointer-layer).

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
is (it blinks), a blow's burst with its damage, a waiting member's hourglass. Right after a pass of the
centre the two pictures show the same moment, so where they differ is such a
mark: `take_overlay` keeps those pixels in the live colours and the compositor
draws them over the centre until the next comparison. The mod's floating texts
(the chance to hit, "Miss", a spell's name, the attacks of opportunity) are not
marks: they have a layer of their own ([below](#the-texts-over-figures)). In the pens' walk the
two differed in 0 to 400 pixels a flip (dust and shadows a moment apart); in
Shattered Lands' fountain fight 211 for the blinking outline. A page that
differs in a quarter of its pixels or more is another view (a fade, the game
half way to a new camera): no marks then. The pointer has its own layer and
never enters this comparison.

The hour is no mark either (2026-12-30). When the light of the day changes, the game puts a new color table in and repaints its page piece by
piece, up to a second long, while the passes draw the whole map in the new light at once. The pieces not repainted yet were taken for marks: dark or
light rectangles over walls and ground, in both games. `runtime/wide_hours.h` now keeps the last four tables gone by (`hours_turn`), and
`take_overlay` passes over a dot that is the map's number as one of them painted it (`hours_gone`). A table is forgotten once it explains fewer than 16 dots of a
comparison (`hours_looked`), so a real mark is not hidden for long. `DS_WIDE_HOURS=0` is the way before, and `old=` in the `[wide-centre]` line of
`DS_WIDE_STATS=1` counts the dots passed over. Test: `tests/wide_hours.c`.

A blow's burst isn't left to the comparison (2026-12-30). A dot of it with the number that stands there already was no mark, and
neither was one that `soft_only` takes for the shade, dust or night light of what stands there. By night that is up to 144 of the 256
numbers (six bands of night, 24 numbers each), so the burst and its damage had holes with the figure showing through: 13 dots of a burst of 500
over a lit fighter in the fountain fight, and those that were equal. Now `tools/lift.py` (`burst_sites`) puts a `PORT_DAMAGE_BURST` before the
games' drawing of the burst and one before the flip that shows it (Shattered Lands' routine at file offset 8269Eh, the sequel's at 8F4D1h).
`runtime/vga.c` keeps a flag for each dot written between the two, on the game's own pages, until something is drawn over it, and
`take_overlay` makes every such dot a mark. The game puts back what was under the burst itself, which clears the flags. Tests:
`burst_by_night` in `tests/wide_rest.c`, and the flags in `tests/wide_pointer.c`.

If the live page's map differs from the last comparison's and no comparison
has come for 150 ms (an animation the game plays inside one call, with no
flip and no tick to draw on), the centre is the live page, as before, until
one comes (`live_fallback_check`; `[wide-centre] live page shown: 1`). A whole
fountain fight in Shattered Lands did that twice, a Ravager fight 64 times,
for a frame or two each.

A missile's or a spell bolt's flight (both games) is such a mark too, drawn on the live page with no flip and over before the quiet
that a redraw between flips waits for (`FIGURE_QUIET_US`). `wide_flight_step`, called at each of its steps (`flight_step` in
`runtime/bios.c`, which also gives the steps their time), makes the comparison every 8 ms while it flies.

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

### The texts over figures

The Loader writes each text into one of the helper's four label slots (`dsloader/labels.py`), and in DOS the helper
stamps it on the game's page about 60 times a second. Up to 0.3.1 the wide view copied that: a text was cut where the
game's own small screen has its boxes (they lie elsewhere here), was gone while the camera moved, stayed behind the
combat log with its figure, and left pieces for the next one to lie on. `runtime/fight_text.c` draws them now as
`runtime/panel.c` draws the log: `label_put`, the helper's routine that puts the pixels, asks `PORT_HOST_LABELS` and
returns (the guard is `tools/lift.py`'s, its address `tsr.host_labels` in the layout). The rest of the helper's label
routines go on: they keep where each label is, and Wake of the Ravager's `label_tick` reads the palette the Loader
picks the colours from.

- `fight_text_read` takes the slots and each figure's feet with each picture. A slot emptied for a moment while the
  Loader rewrites it keeps its text for 60 ms. A figure the game doesn't show gets none.
- `fight_text_place` puts each over its figure, centred. In a fight a text goes to the nearest place clear of the log,
  the portraits, the status box, the window's edges and the texts that came before it. Out of a fight it stays where
  the helper reckons it (`LABEL_WHERE`), because the names Alt shows are clicked there.
- `draw_texts` in `runtime/wide.c` draws them after the map and before the log and the pointer, moving with the map as
  it glides, a whole number of picture pixels a dot. With the wide view off, `wide_texts_overlay` does it on the
  game's own picture.

What happens to a figure (a miss, damage, what came of a spell) comes marked as a moving text (2026-12-30): two bytes at the end of
the mask's last row, its kind and its tenths of a second. `keep_moving` keeps it in a list of 12, and the mark's 80h, written back,
tells the Loader that the slot is free, so each blow has a text of its own. `place_moving` piles a figure's texts with the newest at
the foot; a new one pushes the others up in 120 ms, all rise 8 dots in their time, and each fades in its last 350 ms. A new one stays at least as long as those over it, which would drop back as it went. A count (the arrows left) takes the last one's
place over the same figure. The two rows above the mark have the ink in full color (`full_of`), so both games show the same: the sequel's 256
colors have no bright green, and healing's number was grey there. A standing text has its full color in the mask's first row, which never has ink
(`standing_full`), with what the palette has nearest: a fade changes the one as it changes the other. A figure that falls leaves its texts where it stood, also a number that comes up to a second later (`stood`). A number waits
300 ms, since the game's red burst has it till then. They are drawn at 3 picture pixels a dot at least (`fight_text_scale`: numbers one
more), where the standing texts shrink to 2 zoomed out. A Loader that marks none gets its texts drawn as before.

It takes 0.1 ms a picture with four of the longest texts. `DS_FIGHT_TEXT=0` leaves the texts to the helper.
`tests/fight_text.c` is its test; the mod's `playtest/textfilm.py` films a fight and counts the frames in which a text
isn't whole.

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

**Left click.** A left click on the wide rim sends the party to the clicked spot itself. The runtime keeps the spot in world coordinates (`wide_rim_click`) and presses a stand-in, since the game's screen is 320×200: the open view point nearest the edge on the line from the view's middle (160,100) towards the spot, stepping inward past interface pixels and the helper's panel; when the whole line is covered, the open point nearest the line's end at the edge. The game's routine that sends a member to a point of its screen (`DSUN.EXE` 1B097h, the sequel's 1E1E3h) adds the camera to that point and works on the map's squares from there. The lifter marks its entry (`PORT_WIDE_TEXT` 14), and there `walk_beyond` puts the clicked spot in the stand-in's place, a point past the screen's edge. The game's way finding goes up to 80 steps, more than the picture is wide at 2×, and says NO PATH FROM HERE only when the spot itself can't be reached. A spot nobody can stand on (the game's own test, bit 40h of the walk grid) becomes the open square nearest it, within three. With a figure or a thing drawn at the spot, the spot is clicked itself once it lies 4 pixels inside the view (a press released 120 ms later), as the game finds what is under its pointer only there.

Until 27 December 2026 the stand-in was where the party went first, and the spot was clicked when the camera had followed. A stand-in on a wall was refused with NO PATH FROM HERE, though the clicked floor beyond it lay open in plain sight.

A click on somebody goes along when they walk on before it comes (`follow_thing`).

**The pointer's picture out there.** The game's routine that chooses it (SL file 1D66Ah, Wake 20498h; event 15, `pointer_beyond`) was asked about the stand-in too, and showed "no way" over clear floor when a wall stood at the view's edge. It is given the spot under the hand. The finder it asks for the thing there (SL file 25B52h, Wake 29DBDh) looks in the game's own view only, so over anybody beyond it the look pointer kept its red ring though the click worked. Now that finder is called once with its view put round the spot (`find_there`), and its answer is handed over when the routine asks (`wide_far_thing`; the lifted finder reads `PORT_WIDE_TEXT` first). The game loads a thing's picture when its view first comes near, and the finder passes over a thing without one: there the thing whose box lies over the spot is taken (`foremost_over`; on 27 December 2026 three bodies 18 squares off in Wake kept the ring till the view had been there). Walls between, what can be used and a weapon's reach are the routine's own tests. It has none for the distance, which is never too far in its own view: beyond 20 squares by the game's own count (SL 0DD8Ch, Wake 102BCh), where a click says TOO FAR AWAY, the answer is nobody. In a fight it goes the same way. Once somebody is clicked and the map is on its way to them, the pointer stays theirs, though they move off from under the hand. The spell pointer has no ring in either game.

**A click on a far name.** While Alt is held out of a fight, the Obsidian Edition names the things nearest the hand anywhere in the picture (its `usable.py` reads the view's extent at 0040:00F4h and the hand's place at 0040:00FEh, `point_hand`). The mod's helper takes a click on a name in the game's own view only, so a click on one beyond it is taken here (`named_at`): its spot is the thing's picture, followed as the thing moves, and the last click goes to the name when that is in the view by then, else to the thing. The rings lie on the floor, so a change of the helper's ring table draws the pages beyond the view again and forgets what was kept of the area (`rings_shown`).

**A click that must land where it points.** In a party member's turn of a fight, and with the attack, look or a spell's pointer, a first click at the edge did harm: the member spent its movement on the way to the view's edge, and a spell or a shot went to the edge instead of its target. There the runtime makes no click at the edge. It holds the game's pointer at the view's edge towards the spot, so the game scrolls its map as it does for a mouse at its own screen's edge, and gives the one click once the spot is well inside the view and the camera has stood still for a moment. A change of turn, pointer or screen drops the click. Exploring with the walk pointer goes as above.

**Right click.** A right click on visible ground of the rim is passed to the game as a right click at the view's edge, far enough in that the game's pointer is drawn whole, so it changes the pointer's mode as on the original view (`wide_rim_point`). At the window's very edge the game is shown its own screen's edge, so it scrolls the map as there. A right click inside the view cancels a pending rim walk.

**Middle-button drag.** A middle press anywhere on the map, rim included, starts a drag (`wide_drag_point`): the game is given the press at the pointer's place in the view, or the view's middle when the pointer is outside it, and the drag goes by the hand from there. The mod scrolls the map with it.

**Retries.** A click waiting for the camera is dropped when the walker has stood still for a second, and by a new click, another pointer (a right click), an area change or thirty seconds. Only where the walk routine was never given the spot is the edge clicked again, five times at most, as before. A left click made while the game's thread holds the map (a pass drawing a zoomed-out map can take a quarter of a second; the window waits 40 ms for it) is kept and tried again at each host loop for a second and a half, against the map as it is then: the walk to an earlier click stops at once, a newer click replaces the kept one, and an area change or a window opened drops it. Other buttons on the rim (a fourth or fifth mouse button) are not passed on.

**Observed.** On 27 December 2026, both games at 2×: 14 of 14 far clicks on open ground in Wake arrived, 15 to 41 squares off, and in Shattered Lands' slave pens walks of up to 46 steps round walls; the build before missed 7 of 7 of the pens' clicks. With the look pointer, Dinos 17 squares off and Arslan 9, a door 17 squares off, a body 13 and a pair of sandals 9, with and without Alt's names. In the Grey Isles the Cliff's arch, beyond the top of the game's view, took NO PATH before and lets the party in now. `wheel=N` and `wideclick=` in input scripts use the same path; `DS_WIDE_STATS` logs `[wide-rim]` lines.

**At the map's edge.** The wide picture stands still once it meets the map's edge, but the game scrolled on until its own small view got there, 320 dots further at 2×. Nothing moved meanwhile, and the way back had to use those dots up first: 1.0 to 1.5 s at the window's edge. Now the camera stops where the picture does (`camera_range`), for the mouse at the window's edge, the right stick and the wheel's drag:

- `wide_scroll_stop` changes the point the game's main loop reads (INT 33h, 03h): the way goes by the hand's place in the window, and a way the picture can't go is left out, so along an edge the map still scrolls.
- `scroll_pass` (event 16, the main loop: SL file 1CA61h, Wake 201B2h) moves a camera that stands beyond, because the party is out there or a click needed it, back to the picture's place as the player scrolls back, by the game's own centring routine.
- `scroll_centre` (event 17, that routine: SL 1E871h, Wake 219E3h) does the same for the mod's helper, whose drag and whose scrolling in a foe's turn call it. The game's own calls are left alone: a shot's flight is waited for in its small view.
- `drag_moved` doesn't count what the hand drags past the edge, so the map comes back with its first move back.

Following the party and scrolling to a clicked spot still take the game's view as far as the map goes. Without the mod there is no drag and no scrolling in a foe's turn; the rest is the same.

A click in the centre goes to the game's own 320×200 mouse space; a tagged interface pixel or an open panel takes precedence. Ground in the centre that lies under the helper's panel in the game's own screen (the panel is drawn at the canvas's corner instead, so the map shows there; an expanded log's rectangle spans the view's middle) cannot be clicked in the game: a left click there is taken as a rim click, towards the spot from the view's middle (the open point nearest it when that line is covered), and the spot is clicked once it is open. The ground at the native place of the game's own icons and status box, which are drawn at 5× elsewhere on the canvas, is taken the same way, and a right click on either ground changes the pointer as on the rim.

## Checks and timings

The first review's play checks and timings (Linux and Windows), the midnight lighting test and
the count of creatures appearing in the outer map are kept in
[research/SL-WIDE-REDRAW-WRITES.md](research/SL-WIDE-REDRAW-WRITES.md#phase-2s-first-review-checks-and-timings).
