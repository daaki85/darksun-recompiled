# Shattered Lands at 640×360

The wide view draws the game's map at 3× on a 1920×1080 canvas (the mouse wheel zooms it from 2× to 5×: [Zoom](#zoom)). The interface and pointer use 5×. A fresh window opens at 960×540. A remembered window keeps its size. Every other screen has a wide presentation too: [Wide screens](WIDE-SCREENS.md). `DS_WIDE=0` gives the original 4:3 picture throughout. Wake of the Ravager's wide map works the same way, with its own drawing: [Ravager at 640×360](RAVAGER-WIDE-MAP.md).

## What a flip does

At the game's CRTC start-address write, the runtime reads the logical page table at graphics CS:0006h, and the camera and region at DS:1178h, 117Ah and 117Ch. The world is 2048×1568. A window starts 160 pixels left and 80 above the real camera. Four 320×200 views spaced 320 across and 160 down cover that window. Each source camera is clamped to 0..1728 and 0..1368. Cropping in world coordinates leaves black beyond the map. In a sampled 40-row page overlap, the pens agreed on 25,600 of 25,600 indexed pixels, Gedron on 76,800 of 76,800 and the fight on 102,398 of 102,400. On a full redraw the lower page supplies the overlap. Subsequent flips shift the retained indices by the camera displacement. Horizontal or vertical movement redraws two pages over the exposed strip, diagonal movement three. A region change, a return from a modal screen or a displacement at least 320 pixels horizontally or 160 vertically redraws all four. Pages holding a figure are redrawn as described under [Figures in the outer map](#figures-in-the-outer-map); otherwise at rest one quadrant refreshes per flip. The center is drawn by a pass too ([One picture](#one-picture-the-center-from-the-passes)).

The whole-view routine is 19BF:00F1h in the 00A0h load layout (linear 19CE1h, the prototype's 213E1h at its higher load address). Its terrain and object calls are 2260Eh and 1E5D2h. Each shifted pass calls those with the arguments of the original routine. At the real camera the runtime runs the two interface calls, 1A34Ah and 1A308h, against tagged VGA planes to identify interface pixels. It captures the game's pointer with 2A04Dh. The compositor applies the palette, the game's own marks over the center ([One picture](#one-picture-the-center-from-the-passes)), the centered interface, the helper's panel at bottom right and the pointer. The Loader and its helper still own the panel contents and controls.

In both games the host skips the helper's VGA copy of the combat log. The window keeps a copy of the log with each map snapshot. Just before uploading the picture it draws the log at 5× and then the pointer. It restores the covered pixels in reverse order, even when the pointer is outside the window. A busy frame can therefore reuse a clean canvas. Screenshots include both layers. `tests/wide_panel_layer.c` checks the border and the restored canvas during diagonal movement at all five zoom levels.

A pass gets a private CPU, 1,114,112 bytes of conventional/HMA storage and a copy of the VGA planes, latches and graphics/sequencer state. The live RAM copy costs one linear copy per pass; it leaves out the two marks the Loader finds the game's memory by ("DARKSUN-RECOMPILED" at FFFC0h and the BIOS date at FFFF5h, runtime/wide_copy.h), or the Loader takes the copy for the game. Sprite loads can seek an open DOS file or evict a sprite into XMS. Each pass keeps private file offsets and copies referenced XMS blocks at 4 KiB granularity. A service outside the implemented set abandons the speculative frame and displays the original one. The register and address inventory gives the three measured write sets and the replay method. [Redraw writes](research/SL-WIDE-REDRAW-WRITES.md)

At the start the runtime compares eight bytes at each of Shattered Lands' five draw entries, just beyond the helper's six-byte terrain patch there. When one differs,
the wide view stays off and the log names the address.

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
with a profile, at WORLD_COLLECT's center (its picture's middle across, the
depth below its top less its rise), whether or not the game's draw list holds
it, so the wide rim has the braziers and bearers the middle has. The radii and
tables are the helper's (the mod's `dos/light_sizes.inc`, 15 and 15 bytes
right after the profiles; a helper of before 2026-12-08 has other bytes there
and gets that helper's sizes from the program). Bands use the
helper's inclusive spans, draw order and original source colors. The
center, drawn by a pass too, is remapped with the rest; the UI pixels and the
game's own marks laid over the center keep the colors they were drawn in. Only
the live center (`DS_WIDE_LIVE_CENTRE=1`, or the live page shown while no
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
`DS_WIDE_LIGHT=0` or while the live page is shown, the helper's tables are used.
They are worked out beside it in any case, for the comparisons with the game's page. `tests/wide_light.c`.

**The street and the rooms, each in its light** (2026-12-30; both games). `LIT1` is the light where the leader stands, in a house or outdoors. On an
area with houses the Loader tells the other light too (`LIT2`, 12 bytes at FFF10h: 1, the open sky's, or 2, the houses', then its color as `LIT1` has it), and `light_places` in
`wide.c` puts `LIGHT_OTHER` in the code of each dot that is in it. The area's map of the open sky (`wide_sun.h`) says which squares are which. A wall seen from the front is as light as
the ground before it, a wall that runs down the map as its room, a window as what lies behind it, and people and things as the ground they stand on. It needs
Moving shadows (the map of the sky) and Lifelike light (the walls' feet): with either off the whole picture is in the leader's light.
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
a second. By night a dot's color takes its light, the richer color twice and the glow, which is
too much to work out for every picture. So `shown_line` keeps each dot's color with
what it came from (`ShownFrom`): its number, marks (a figure's among them), light, glow and
place in the area. While these are the same, so is the color. What all dots share (the
hour, the sheet of richer colors, a window over the map) voids every kept color when it
changes, and so does a palette in which more than 64 numbers change at once. Fewer are
water or embers: those numbers are left out until they have been still for three seconds.
Dots in a figure that glides and magic items' shines are worked out each time.
**A new input to a dot's color must go into `ShownFrom` or `ShownBy`**, or old colors stay
on the screen.

**Zoomed out** the map has half a million dots, too many to look at each. So they are looked at in spans of 64: a span that was good since the last
redraw of the map (`map_made`) is copied as it is, and after a redraw its numbers, marks,
light and glow are compared as a whole. Only a span that differs has its dots looked at.
**Whatever changes the map's dots, marks, light or glow must count up `map_made`**, as
`redraw` does.

**A thing's shade** lies on dots that don't change when the thing goes (the jann's tents).
So when a dot of the richer sheet turns from thing to ground or back (`RichMap.turns`), the
colors kept within `RICH_REACH` dots of it are forgotten (`shown_forget`). They are right
again in the next picture; `DS_WIDE_CHECK_SHOWN=1` counts them in the one between, some
dozens of dots when an area comes up or a thing goes.

A picture takes 3 to 5 ms of work with this, by day and by night, at 3x and 2x (median, headless on Linux, in the slave pens and in Tyr). Without it, it
took up to 17.

`DS_WIDE_SHOWN=0` works everything out each time. `DS_WIDE_CHECK_SHOWN=1` does both and,
with `DS_WIDE_STATS=1`, prints how many shown colors were wrong (none in either game). `tests/wide_shown.c`.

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
  even, x0.74, as DARK has it. That also draws the walls' shadows on the sequel's dirt, which has
  few darker numbers of the 256.
- **The game's page** is a moment older or newer than the pass, so puffs and
  shadows differ in it: such dots (`soft_only`) are no marks to lay on the map.
- A pass that draws its floor again for a far figure's shadow does so after its
  page is read; the marks are read with the page, or they were the second floor's.

`DS_WIDE_SOFT=0` turns it off, and so does `DS_WIDE_LIGHT=0`. `tests/wide_soft.c`.

### Richer map colors

(`runtime/wide_rich.c`, 2026-12-29; both games.) Each dot of the ground, the walls
and the things on the map is shown in a shade worked out for it. Its number stays, and so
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
- **Only the map's dots**: a dot whose number isn't the file's at that place is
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
  (`no_wall`), and which squares are doorways is worked out only when a wall or a door changes. The numbers are the same as
  those of a light laid dot by dot, which the tests work out too (`tests/light_by_dots.h`). One lantern's light takes about 3 ms and four
  lanterns' about 5, out of 17 to 35 ms for a whole new picture of the map (a walk at 21:00, at 1920x1080). `DS_WIDE_STATS=1` prints it
  (`[wide-light]`), and what the window takes to color a picture (`[wide-colors]`).

`DS_WIDE_RELIEF=0` turns it all off, `DS_WIDE_WALLS=0` only what stops the light. `tests/wide_relief.c`,
`tests/wide_walls.c` (the outlines too), `tests/wide_shown.c`, `tests/wide_shed.c`, `tests/wide_rays.c`.

## Zoom

The mouse wheel steps the map between five zooms, in quarters of a canvas
pixel per game pixel: 8, 10, 12, 16 and 20 (2×, 2.5×, 3×, 4×, 5×). Each
crop fills the 1920×1080 canvas with whole game pixels: 960×540, 768×432,
640×360, 480×270 and 384×216, so the original 320×200 view always fits
inside it. `DS_WIDE_ZOOM` (2 to 5) or `zoom=` in `dsun.ini` sets the
first one; the runtime writes `zoom=` back a second after the wheel stops.
The interface, the pointer and the helper's panel stay at 5×. At 5× the
original view lies exactly under the centered interface.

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
then shows centered at the map's zoom, not at the interface's 5x, so the view
does not jump out when the wide map arrives.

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

At 2× the crop is nine views of the game's 320×200, and one pass of a view costs about 1.1 ms for the floor and 3 to 4 ms for
the objects and figures (Linux container). Both games flip once a step of the camera (4 dots), so drawing every page with a creature in it at each step would
make the map scroll more slowly than in the original view.

`runtime/wide_kept.h` keeps the whole area as the passes drew it, ground, scenery and still figures, in cells of 4×4 dots. A step
copies the strips it uncovers from there, and at most one pass a step draws ahead of the camera, up to 64 dots. The figures that moved
or changed are drawn in close views, moving or not, in both games at every zoom. Night, the lights' circles and the wall's shade are
put on afterwards, so a change of the hour touches nothing that is kept.

What is kept is forgotten where it may no longer be true:

- a figure that moved or changed: its box, before and after (`choose_figure_boxes`);
- a door, a chest or another thing of the map that came, went or changed, also far from the window: 160 dots round it
  (`forget_changed_things`, from the draw list, which holds the whole area's);
- anything near the window drawn more than 5 seconds ago is drawn again, one pass at a time (`KEPT_OLD`);
- a load, a new area, a new zoom or a closed window: all of it.

Only the passes of a flip are kept. A tick can fall while the game puts away pieces of the ground, and a pass of that moment has blank
squares in the walls. The first 16 columns of a view are not kept either: the game leaves out part of a wall there.

On a scroll by the screen's edge, flips come every 15 to 21 ms (median; p95 30 to 37) at 2× and 3× in both games, about half of what they took without this
(Linux container, one game at a time). The original view steps every 14.3 ms. `DS_WIDE_KEPT=0` draws without it; `DS_WIDE_KEPT=2` forgets nothing, so that
`DS_WIDE_CHECK_STALE=1` can be seen to find what it should. `DS_WIDE_FILM=file` with `DS_WIDE_FILM_FROM` and `_TO` (seconds) writes the wide picture
60 times a second in a headless run, raw 1920×1080 BGRA (`runtime/wide_film.h`). Test: `tests/wide_kept.c`.

## Figures in the outer map

With the camera still, Shattered Lands flips its pages only about every
225 ms: it draws walkers straight onto the shown page. The live center sees
that at once, but the outer map is drawn at flips, so without more its figures would freeze,
lag and leave copies behind. So the runtime reads the
game's draw list (Shattered Lands' far pointer at DS:6690h with its count at
DS:1F72h, Wake of the Ravager's at DS:67B7h with DS:264Eh; eight bytes an
entry: x and y of the feet, two bytes of look, the thing's id, creatures
zero and up). On a flip, every page is drawn again that a creature outside
the live center overlaps, or that one moved or changed its look in. Between
flips, once none has come for 60 ms, a figure that moved or changed outside
the center redraws its pages on the guest's tick, at most every 25 ms and
at most a third of the game's time. Set `DS_WIDE_CHECK_STALE=1` (with `DS_WIDE_STATS=1`) to
check it: after each redraw it draws every page afresh and prints
`[wide-stale]` with the number of outer pixels that differ.

A pose is a change too. A blow, a spell or the end of a turn changes a
figure's frame without moving it, and a fight can go seconds without a flip
(up to 9.4 s while the party's turn waits), the game drawing the new frame on the shown page.
So each entry also carries its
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
while nothing changes, every half second, as `[wide-quiet] [wide-stale]`.

The Obsidian Edition's figures move while they stand, on this program alone (its `idle.py`): the game then flips
some nine times a second for as long as one is in view. The four pages meet in the middle of the picture, where the party
is, so one such figure there would have all four drawn at every flip, and a crowd would slow the game's clock.
With the camera still, `draw_close_views` therefore draws only what
changed, by as few 320×200 views as cover it, each set where the figures are (whole pages when one box is
bigger than a view), and one page in turn every 200 ms (`PAGE_TURN_US`). One wyvern then takes 8% of the game's time instead of 28%.
The timer's ticks that fall in passes longer than 20 ms, two or three views of a crowd, are delivered once the pass is over,
up to a tenth of a second's (`PIT_CATCH_UP` in `runtime/bios.c`), so the game's clock doesn't lose them.
These figures move only where the player sees them. The game knows its own 320×200 view alone, so at each redraw the program writes how much of
the map is seen in four words at 0040:00F4h, which the mod's routine reads (`view_seen` in `runtime/wide_view.h`; mod #1718).

Three rules keep that whole (#411, #412):

- The page in turn moves on only when its 200 ms are over, not at every flip. Else a steady rate of flips gives the same few pages every turn.
- The close views begin a tile further left than they need. The game leaves out part of a wall that begins left of its view, wrong in up to 16 columns.
- After a load, a new area or a closed window every flip draws the whole map for a second (`SETTLE_US`). The game still loads pictures then, a figure's
  shadow for one, which no entry shows.

One stale pixel can remain in a check, where two pages of the zoomed out map overlap.

Shadows need more (#412). The Obsidian Edition's helper casts them while
the floor is drawn, before the figures: from a figure's picture if the game has it in memory, else from that frame's shadow as last kept, or
another frame's. The game loads no picture of a figure far from its view. A pass loads the pictures itself, but in its copy of the memory, which is
thrown away. So `runtime/wide_shadows.h` notes what the helper keeps in the copy, and each pass begins with the shadows of the figures round its
view, put into the helper's table in the copy (the game's own memory is never written). A view with a figure whose frame isn't known yet is
drawn once more when the pass has learned it. Wake of the Ravager's helper keeps a frame as the figure is drawn, so each is learned at once; Shattered
Lands' as the floor is drawn, so its floor is drawn again for it, and as the game lets go of pictures even within a pass, a frame is asked for
three times at most (`SHADOW_TRIES`) and the one most like it is cast till then: nearest to it in width and height, then in number (`like_shadow`;
by number alone a long creature seen from the side can get the shadow of its front). It takes 17 µs of a pass's 6 ms, and 3 passes in 1,000 are drawn twice. A figure's box is drawn again as far down as a
shadow falls, 48 dots below its feet (`FIGURE_DOWN`; 24 was too few for a tall figure).

Such a figure moves by whole dots, each two to five pixels of the screen, which would show as jumps. So in the
picture shown, a dot of the map that changes in one of them goes from the old color to the new one over the time the step
lasts, 60 to 300 ms, at the window's own rate (`runtime/wide_ease.h`, `ease_figures`): a head a dot higher slides there. The passes' map stays as
it was drawn, and a figure that walks, strikes, turns or comes to rest changes at once (`thing_rest` says which is which, `TURN_US`), as
does everything when the map moves. So does the way it came, the last 0.3 to 0.6 seconds of it (`way_of`): the room round a standing figure
reaches over its neighbors, and a piece of one that has walked off would stay there, fading. A dot that takes a third color on its way keeps its time. It
takes no time of the game's. `DS_WIDE_EASE=0` shows each step at once. Test: `tests/wide_ease.c`.
The marks (what the game draws on its live page alone, `take_overlay`: a blow's burst with its damage, a missile) are never eased, though they lie over
such a figure (`mark_index`, `world_pixel`): eased, a burst of 0.4 seconds took 0.2 to come. Test: `burst_over_breathing` in `tests/wide_rest.c`.
Nor is a lasting spell's area (`publish_areas`: the draw list's copies, flag 20h): Storm of Vengeance's bolts were gray from the box of a breathing
figure down.

The tick redraws, and the zoom's redraw at rest, run only while the game's
own code runs outside its interrupts (`bios_game_level`). With the Obsidian
Edition the helper's INT 21h EXEC stays open the whole game, so that counts
as the game's level.

## The picture stands still

Both games center their 320x200 view on whoever acts, walks, strikes or is shot at (Shattered Lands 191F:01FFh and 0281h in the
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

A load shows in DARKRUN.GFF being made anew (`wide_file_made`), as the area can be the same one. (The area's own file is no sign of it: a save, a talk and a lock open that too.) A tunnel shows in the leader standing more than 160 dots from where they stood at the last
redraw (`placed_elsewhere`), outside a fight. H and Center glide in 0.35 s (`STILL_PAN_US`); with no ground in common there is no glide.

In the map's lower right corner the picture can go no farther, so there the log goes to the canvas's lower left instead
(`log_aside`, `log_left`): when whoever acts or leads is under it and wouldn't be on the other side (`spot_seen`). It comes back when they'd be
hidden there and not on the right, once the picture is out of that corner, and in a new area. `in_panel` is every hit test's.

Two other ways were tried and not chosen: a picture that goes to whoever acts out of sight, and one that slides along with the party.

Center and H are told by the view (`leader_asked`), as Shattered Lands centers on the leader by another routine than Wake.

A click beyond the game's view on somebody to look at, talk to or shoot needs the view there, as the games' finder knows only
that. `scroll_pass` sends it in one go with the game's own centering routine, and the click is given again 50 ms later
(`wide_rim_follow`).

`DS_WIDE_STILL=0` has the picture follow the game's view. `DS_WIDE_STATS=1` prints both (`camera=... picture=...`).

## Scrolling with the wheel pressed

The Obsidian Edition's helper scrolls the map while the wheel is held down and
the mouse moves (DSCLOG's SCROLLING): the game centers its view on the drag
and draws it again, a step at a time. Two things follow for the wide view:

- Shattered Lands draws the new camera's view on the page on show before the
  flip, so a present in between would show a half-drawn page (tiles out of line with
  the outer map, things not yet given the hour's colors). `hold_centre_till_flip` shows the last flip's
  own pass in the center (drawn with the outer map, at that flip's camera)
  while the camera variable differs from the flip's, for half a second after
  a flip at most. (A kept copy of the live page doesn't do instead: on a quick machine a steady
  drag sets the next camera straight after each flip, so the copy never agrees with the flip and goes stale.)
- Between steps Shattered Lands copies a whole page through the VGA latches
  (DSUN.EXE 2FFF8h). Both pages stay free of the pointer, so the copy
  carries only the background. See [the pointer layer](WIDE-SCREENS.md#the-pointer-layer).

## Scrolling at an edge

Both games scroll smoothly at the edge of their own view: four pixels a flip,
while the camera variable (SL DS:1178h/117Ah, Ravager DS:1408h/140Ah) jumps a
whole tile, 16 pixels, every fourth flip, ahead of the picture. The pixels in
between are an offset on the scroll routine's stack. Passes drawn at the
variable would put the outer map up to 12 pixels off the live center, and move it
in tile jumps while the center glides.

At each flip `true_view` matches the page just shown against the last flip's
cache within 24 pixels of the variable (a sample of every sixth pixel each
way, 0.3 to 0.6 ms), and where one place fits 95% of it the passes are drawn
there; a repeating floor that also fits a tile away loses to the nearer place.
`map.camera_x/y` is that real position, `map.var_x/y` the variable at the
flip, which `hold_centre_till_flip` and the between-flip redraws compare.

The game only scrolls when its pointer is at its own screen's edge, which lies
inside the wide window. Within `WIDE_SCROLL_EDGE` (12 canvas pixels) of the
window's edge `wide_rim_point` gives it that edge (x 0 or 319, y 0 or 199);
elsewhere in the outer map the point stays 16 pixels in from the left and top
and 34 from the right and bottom, so the game draws its pointer whole there,
in its current mode. The mouse driver's range reaches its end at guest column
319 and row 199 (639, not 638), or the right and bottom edges never scroll.
The same edge lies inside the window, where the game's view ends: Ravager
scrolls with its pointer on column 318 or 319, so a mouse resting
there would run the map on. `map_mouse` keeps the pointer `GAME_EDGE` (3) columns and rows in
from the game's edges, except within `WIDE_SCROLL_EDGE` of the window's own edge
(where the game's view meets it, zoomed in or at the map's end).

A drag with the wheel held (the mod's SCROLLING) moves the view by how far the
game's pointer has gone since the press, and that pointer stops at the edge of the game's
screen, which zoomed right out is a third of the window's width. So while the wheel is held `host.c` follows the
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

## One picture: the center from the passes

The whole view is drawn by passes from one copy of the game's state, the center too (`draw_centre`, a pass at the real view). So the
center and the outer map can't disagree, as they would if the center were the game's live page: two pictures of two moments, with every difference
showing at the center's edge. A redraw skips that pass when it
drew every page over the center anyway (Ravager from 3× in, every flip).

The live page still matters twice. It says when to draw: between flips a
change in its map pixels (a word over them, `live_map_key`, on the guest's
tick) draws the center again, with the figures' pages, at most every 25 ms and
a third of the game's time. And it holds what the game draws on its page alone,
outside the routines the passes call: the outline of the member whose turn it
is (it blinks), a blow's burst with its damage, a waiting member's hourglass. Right after a pass of the
center the two pictures show the same moment, so where they differ is such a
mark: `take_overlay` keeps those pixels in the live colors and the compositor
draws them over the center until the next comparison. The mod's floating texts
(the chance to hit, "Miss", a spell's name, the attacks of opportunity) are not
marks: they have a layer of their own ([below](#the-texts-over-figures)). A page that
differs in a quarter of its pixels or more is another view (a fade, the game
half way to a new camera): no marks then. The pointer has its own layer and
never enters this comparison.

The hour is no mark either (2026-12-30). When the light of the day changes, the game puts a new color table in and repaints its page piece by
piece, up to a second long, while the passes draw the whole map in the new light at once. The pieces not repainted yet must not pass for marks.
`runtime/wide_hours.h` keeps the last four tables gone by (`hours_turn`), and
`take_overlay` passes over a dot that is the map's number as one of them painted it (`hours_gone`). A table is forgotten once it explains fewer than 16 dots of a
comparison (`hours_looked`), so a real mark is not hidden for long. `DS_WIDE_HOURS=0` turns this off, and `old=` in the `[wide-centre]` line of
`DS_WIDE_STATS=1` counts the dots passed over. Test: `tests/wide_hours.c`.

A blow's burst isn't left to the comparison (2026-12-30), which would leave holes in it: a dot of the burst can have the number that stands there already, or
one that `soft_only` takes for the shade, dust or night light of what stands there. `tools/lift.py` (`burst_sites`) puts a `PORT_DAMAGE_BURST` before the
games' drawing of the burst and one before the flip that shows it (Shattered Lands' routine at file offset 8269Eh, the sequel's at 8F4D1h).
`runtime/vga.c` keeps a flag for each dot written between the two, on the game's own pages, until something is drawn over it, and
`take_overlay` makes every such dot a mark. The game puts back what was under the burst itself, which clears the flags. Tests:
`burst_by_night` in `tests/wide_rest.c`, and the flags in `tests/wide_pointer.c`.

If the live page's map differs from the last comparison's and no comparison
has come for 150 ms (an animation the game plays inside one call, with no
flip and no tick to draw on), the center is the live page, as before, until
one comes (`live_fallback_check`; `[wide-centre] live page shown: 1`).

A missile's or a spell bolt's flight (both games) is such a mark too, drawn on the live page with no flip and over before the quiet
that a redraw between flips waits for (`FIGURE_QUIET_US`). `wide_flight_step`, called at each of its steps (`flight_step` in
`runtime/bios.c`, which also gives the steps their time), makes the comparison every 8 ms while it flies.

`DS_WIDE_LIVE_CENTRE=1` shows the live page in the center instead. With
`DS_WIDE_STATS=1` each comparison prints `[wide-centre] different=N of M`, and
`DS_WIDE_CENTRE_DUMP=folder` (with `DS_WIDE_CENTRE_DUMP_MIN=N`) writes up to 60
of them as pictures: the live page beside the passes' center, the marks in
magenta.

### The texts over figures

The Loader writes each text into one of the helper's four label slots (`dsloader/labels.py`), and in DOS the helper
stamps it on the game's page about 60 times a second. The wide view can't copy that: a text would be cut where the
game's small screen has its boxes, and be gone while the camera moves. So `runtime/fight_text.c` draws them as
`runtime/panel.c` draws the log: `label_put`, the helper's routine that puts the pixels, asks `PORT_HOST_LABELS` and
returns (the guard is `tools/lift.py`'s, its address `tsr.host_labels` in the layout). The rest of the helper's label
routines go on: they keep where each label is, and Wake of the Ravager's `label_tick` reads the palette the Loader
picks the colors from.

- `fight_text_read` takes the slots and each figure's feet with each picture. A slot emptied for a moment while the
  Loader rewrites it keeps its text for 60 ms. A figure the game doesn't show gets none.
- `fight_text_place` puts each over its figure, centered. In a fight a text goes to the nearest place clear of the log,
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
colors have no bright green for healing's number, for one. A standing text has its full color in the mask's first row, which never has ink
(`standing_full`), with what the palette has nearest: a fade changes the one as it changes the other. A figure that falls leaves its texts where it stood, also a number that comes up to a second later (`stood`). A number waits
300 ms, since the game's red burst has it till then. They are drawn at 3 picture pixels a dot at least (`fight_text_scale`: numbers one
more), where the standing texts shrink to 2 zoomed out. A Loader that marks none gets standing texts.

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
`DS_WIDE_GLIDE=0` turns it off.

## Mouse and spawning

**Left click.** A left click on the wide rim sends the party to the clicked spot itself. The runtime keeps the spot in world coordinates (`wide_rim_click`) and presses a stand-in, since the game's screen is 320×200: the open view point nearest the edge on the line from the view's middle (160,100) towards the spot, stepping inward past interface pixels and the helper's panel; when the whole line is covered, the open point nearest the line's end at the edge. The game's routine that sends a member to a point of its screen (`DSUN.EXE` 1B097h, the sequel's 1E1E3h) adds the camera to that point and works on the map's squares from there. The lifter marks its entry (`PORT_WIDE_TEXT` 14), and there `walk_beyond` puts the clicked spot in the stand-in's place, a point past the screen's edge. The game's way finding goes up to 80 steps, more than the picture is wide at 2×, and says NO PATH FROM HERE only when the spot itself can't be reached. A spot nobody can stand on (the game's own test, bit 40h of the walk grid) becomes the open square nearest it, within three. The stand-in itself may be on a wall, so it must never decide whether there is a path. With a figure or a thing drawn at the spot, the spot is clicked itself once it lies 4 pixels inside the view (a press released 120 ms later), as the game finds what is under its pointer only there.

A click on somebody goes along when they walk on before it comes (`follow_thing`).

**The pointer's picture out there.** The game's routine that chooses it (SL file 1D66Ah, Wake 20498h; event 15, `pointer_beyond`) is given the spot under the
hand, not the stand-in. The finder it asks for the thing there (SL file 25B52h, Wake 29DBDh) looks in the game's view only. So for anybody beyond it
that finder is called once with its view put round the spot (`find_there`), and its answer is handed over when the routine asks (`wide_far_thing`; the lifted finder reads `PORT_WIDE_TEXT` first). The game loads a thing's picture when its view first comes near, and the finder passes over a thing without one: there the thing whose box lies over the spot is taken (`foremost_over`). Walls between, what can be used and a weapon's reach are the routine's own tests. It has none for the distance, which is never too far in its own view: beyond 20 squares by the game's own count (SL 0DD8Ch, Wake 102BCh), where a click says TOO FAR AWAY, the answer is nobody. In a fight it goes the same way. Once somebody is clicked and the map is on its way to them, the pointer stays theirs, though they move off from under the hand. The spell pointer has no ring in either game.

**A click on a far name.** While Alt is held out of a fight, the Obsidian Edition names the things nearest the hand anywhere in the picture (its `usable.py` reads the view's extent at 0040:00F4h and the hand's place at 0040:00FEh, `point_hand`). The mod's helper takes a click on a name in the game's own view only, so a click on one beyond it is taken here (`named_at`): its spot is the thing's picture, followed as the thing moves, and the last click goes to the name when that is in the view by then, else to the thing. The rings lie on the floor, so a change of the helper's ring table draws the pages beyond the view again and forgets what was kept of the area (`rings_shown`).

**A click that must land where it points.** In a party member's turn of a fight, and with the attack, look or a spell's pointer, a first click at the edge did harm: the member spent its movement on the way to the view's edge, and a spell or a shot went to the edge instead of its target. There the runtime makes no click at the edge. It holds the game's pointer at the view's edge towards the spot, so the game scrolls its map as it does for a mouse at its own screen's edge, and gives the one click once the spot is well inside the view and the camera has stood still for a moment. A change of turn, pointer or screen drops the click. Exploring with the walk pointer goes as above.

**Right click.** A right click on visible ground of the rim is passed to the game as a right click at the view's edge, far enough in that the game's pointer is drawn whole, so it changes the pointer's mode as on the original view (`wide_rim_point`). At the window's very edge the game is shown its own screen's edge, so it scrolls the map as there. A right click inside the view cancels a pending rim walk.

**Middle-button drag.** A middle press anywhere on the map, rim included, starts a drag (`wide_drag_point`): the game is given the press at the pointer's place in the view, or the view's middle when the pointer is outside it, and the drag goes by the hand from there. The mod scrolls the map with it.

**Retries.** A click waiting for the camera is dropped when the walker has stood still for a second, and by a new click, another pointer (a right click), an area change or thirty seconds. Only where the walk routine was never given the spot is the edge clicked again, five times at most. A left click made while the game's thread holds the map (a pass drawing a zoomed-out map can take a quarter of a second; the window waits 40 ms for it) is kept and tried again at each host loop for a second and a half, against the map as it is then: the walk to an earlier click stops at once, a newer click replaces the kept one, and an area change or a window opened drops it. Other buttons on the rim (a fourth or fifth mouse button) are not passed on.

**In tests.** `wheel=N` and `wideclick=` in input scripts use the same path; `DS_WIDE_STATS` logs `[wide-rim]` lines.

**At the map's edge.** The wide picture stands still once it meets the map's edge, 320 dots before the game's small view gets there at 2×. If the game scrolled
on, the way back would have to use those dots up first. So the camera stops where the picture does (`camera_range`), for the mouse at the window's edge, the right stick and the wheel's drag:

- `wide_scroll_stop` changes the point the game's main loop reads (INT 33h, 03h): the way goes by the hand's place in the window, and a way the picture can't go is left out, so along an edge the map still scrolls.
- `scroll_pass` (event 16, the main loop: SL file 1CA61h, Wake 201B2h) moves a camera that stands beyond, because the party is out there or a click needed it, back to the picture's place as the player scrolls back, by the game's own centering routine.
- `scroll_centre` (event 17, that routine: SL 1E871h, Wake 219E3h) does the same for the mod's helper, whose drag and whose scrolling in a foe's turn call it. The game's own calls are left alone: a shot's flight is waited for in its small view. So is the helper's redraw of the view where it is, which ends each of those centrings while the combat log is open: put back to the picture, it kept the arrow out of the view and the fight stood still.
- `drag_moved` doesn't count what the hand drags past the edge, so the map comes back with its first move back.

Following the party and scrolling to a clicked spot still take the game's view as far as the map goes. Without the mod there is no drag and no scrolling in a foe's turn; the rest is the same.

A click in the center goes to the game's own 320×200 mouse space; a tagged interface pixel or an open panel takes precedence. Ground in the center that lies under the helper's panel in the game's own screen (the panel is drawn at the canvas's corner instead, so the map shows there; an expanded log's rectangle spans the view's middle) cannot be clicked in the game: a left click there is taken as a rim click, towards the spot from the view's middle (the open point nearest it when that line is covered), and the spot is clicked once it is open. The ground at the native place of the game's own icons and status box, which are drawn at 5× elsewhere on the canvas, is taken the same way, and a right click on either ground changes the pointer as on the rim.

## Checks and timings

The first review's play checks and timings (Linux and Windows), the midnight lighting test and
the count of creatures appearing in the outer map are kept in
[research/SL-WIDE-REDRAW-WRITES.md](research/SL-WIDE-REDRAW-WRITES.md#phase-2s-first-review-checks-and-timings).
