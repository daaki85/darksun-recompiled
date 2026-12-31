# Screens in the wide view

This page covers every screen but the map. Each game draws its wide map in its own way, on a page of its own:
[Shattered Lands](SHATTERED-LANDS-WIDE.md) and [Wake of the Ravager](RAVAGER-WIDE-MAP.md).

```text
+--------------------------- canvas, 1920x1080 ----------------------------+
|  the map: 640x360 dots of the world, each drawn 3 x 3                    |
|     +------------ the game's interface, 320x200 dots --------------+     |
|     |  over the map, each dot drawn 5 x 5: 1600x1000               |     |
|     +--------------------------------------------------------------+     |
+--------------------------------------------------------------------------+
```

The original game shows 320x200 dots. The wide map shows 640x360 dots of the world at the usual zoom of 3 (640 x 3 = 1920, 360 x 3 = 1080).
Another zoom shows more or less of the world on the same canvas. The interface doesn't zoom: it is always five times its size. The window then
scales the finished canvas to its size.

With `DS_WIDE` on (the default), the 1920×1080 canvas never falls back to the stock picture
stretched to 4:3 with dark bars. Each frame takes one of these presentations, in this order, in
both games (`runtime/wide.c`, `wide_present`):

| Presentation | When | Where |
|---|---|---|
| Wide map | screen word 1 (SL DS:0BC9h, Ravager DS:0DABh) and a ready wide picture | [Shattered Lands](SHATTERED-LANDS-WIDE.md), [Ravager](RAVAGER-WIDE-MAP.md) |
| Own wide layout | screen word 2, top window a conversation (3007/3008, 12500/12501), the inventory or shop (13500) or the item box over it (15502); the inventory at the main menu too (CREATE CHARACTERS, then VIEW CHARACTER's bag), where the game's word is 0 (`wide_screen_word`) | `runtime/wide_screens.c` |
| Window layer | screen word 2, any other window stack | `runtime/wide_windows.c` |
| Creation with its information panel | screen word 0, a creation window up (SL 3011–3013, Ravager 19503–19505), and the Obsidian Loader's index | `runtime/wide_creation.c` |
| Whole picture at 5× | anything else: title, intro, main menu, character creation in a stock game, cut scenes, a load in progress, a map flip whose wide draw was abandoned | `wide_present` |

While the game is paused, [the Loader's pages](#the-loaders-pages) (the calendar, the Journal, the world map, the keys) take the
place of the whole picture (`runtime/calendar.c`).

The window ids are the game's own (the `+08h` word of each record in the activation list, SL
DS:A12Fh, Ravager DS:A105h, count two bytes below). The same ids serve both games: game menu
10500, options 16500, questions 14000, USE and the character sheet 11500, overhead map 3004
(Ravager 19502), learn and train 17500–17502. The census of every id is in the mod's research
draft (mod pull request 573, closed once its screens were built), kept at
[`reports/2026-12-widescreen-screens.md`](https://github.com/daaki85/darksun-obsidian-edition/blob/299918cd655e4be42c6ba362a7d593f52b32aaf7/reports/2026-12-widescreen-screens.md).

## The pointer layer

The lifter brackets the game's pointer routine with PORT_POINTER_TAG in both the plain games
and the mod builds. In the wide view the VGA sends writes to either display page during this
call to a separate layer. The game still saves and restores its background. Shattered Lands
reads the clean pixels into its saved rectangle. Wake of the Ravager copies clean pixels from
the other page through the VGA latches. A repeated item or spell icon in a slot is ordinary
picture data. The compositor never searches for a matching icon.

During the intro the mod draws its own arrow. The build reads the helper's cp_pass,
cp_op and position symbols. The lifted call sends a word on the same port to identify
a draw or an erase. Both leave the display page clean.

The destination is at DS:A137h in Shattered Lands and DS:A10Dh in Wake of the Ravager.
The tip is four bytes earlier. The game records the destination eight bytes later when it
finishes. The host keeps the colours and mask from one completed call. When the game clips
a frame at the edge, the same sprite and frame can supply the clipped pixels from its previous
draw. A move into the margin before the first draw gets a small outlined arrow.

The game thread copies the page, palette, pointer and panel at flips and during game ticks
under the wide lock. The window draws the pointer last, at the mouse and at the scale of the
board, window or screen. On the map it stays at 5× at every zoom. The 4:3 view keeps the
game's VGA drawing and the marks that put it over the combat log.

Where no conversion takes the mouse (`wide_mouse`, then `wide_rim_point`), `wide_aside_point`
gives the game a point with nothing to light. No hover light then stays on under a mouse that has
left the game. Over the wide art beside a screen or window (the creation board's information
panel, the inventory's side), the point is the top of the game's screen (160, `GAME_EDGE`). Over
the black bars of a window that isn't 16:9, on the map, it is the middle of the view (160, 100), so
a point held at its edge doesn't go on scrolling. A move over the title bar or a grip takes the
same point, unless the window is being dragged or a button is held from the game. The black bars
and the title bar show the system pointer. The mouse's window place is posted again after a
resize. It is also posted after the game sets its own point (INT 33h function 04, the inventory
centring it as it opens), once the mouse has been seen over the window. A scripted point
(`--input move=`) is left to the script (`runtime/host.c`, `hand_move`). The tools that check all this are in [POINTER-TESTS.md](POINTER-TESTS.md).

## The inventory and shop board

With the inventory (13500) under the windows on top, the board is redrawn at 16:9 from the game's
own background (`runtime/conversation_art.c`, the player's `RESOURCE.GFF`), with the game's printed
lines moved onto it ink for ink (`runtime/wide_screens.c`); in a shop the merchant's goods are read
from its lists (`runtime/shop_shelf.c`). The game draws an item box a picture before it lists its
window, so the board is taken from the newest of the last few pictures without the box.

- **The item box** (15502) is drawn on a parchment docked where the character sheet is. It shows the
  box's picture, its name, its lines as labelled rows (Value, Weapon, Hands, Material, Hit,
  Small / Large or Damage) and, after INFO, who can use it. Under them come the Loader's rows of what the item does
  (saving throws, ability scores, its spell; hidden while INFO is up). The program finds them by the item itself, whose
  number is the box routine's own argument as it prints the first line (`read_box_item`), so two items of one name have
  their own, and leaves out a row the box prints already. Every word has to fit: `item_board` measures the
  board first (`board_words`) and, where it would run over, leaves out the item's description, then sets the rows closer,
  then names a power without its effect, then lets the last lines run beside INFO (#444). `tests/wide_item_fit.c` checks it
  in the games' own letters, where `game/ds1` and `game/ds2` have them. INFO and the power square keep their own hit boxes
  there; a click elsewhere on the parchment closes the box, as on the game's own.
- **The merchant's shelf** shows up to four of the game's six-item pages at once. With the mouse on a
  good of the game's own page, the game's point is put on that good in its hidden panel, so the game
  prints its name in the name strip as for any item. A good on another page gets the point once the
  mouse has rested on it a quarter of a second: the game's page is turned to it first, as a click there
  turns it. The name strip keeps the last name when the mouse leaves, as the game's own does.
- **Windows over the board** (the portrait menu, a spell's text, INFO's list, a shop's question)
  open at 5× where their corner lies on the wide board, kept on the screen, with a soft shadow in
  place of the game's black block.
- **The message bar** is eight of the game's dots shorter than the game's, to end before the sheet. A message that reaches the dots left out ("CANNOT USE TWO HEAVY
  WEAPONS") gives up dots between its words instead, the widest gap first (`runtime/message_bar.h`).
- **Under the message bar**, with the Obsidian Edition: each member's classes in white (a priest's
  class, cleric, druid or ranger, in its sphere's colour as the game's VIEW CHARACTER screen writes
  it, with no "(water)" after it), then the kits in gold. A kit line too long for its row keeps
  each kit's name and drops what follows its comma, then breaks between kits onto a second row
  (the lines drawn closer, so the second row clears the purse's frame), and only then is written
  smaller. The sheet's READ (languages) and a natural attack's THAC0 (a thri-kreen's claws and
  bite) come from the same place.
- **The attributes** (Daaki's layout, 0.2.6): the AC row is `AC DEF REAC PSI`, the next `THAC0 AGE Born <day>`
  (the label gold, the day white), the year the character was born on the line under the day at the same x
  (`BORN_YEAR_Y` 348). Each field has one place for every member, so nothing moves as the page turns from one to
  another (`DEF_X`, `REAC_X`, `PSI_X`, `AGE_X`, `BORN_X`), with room for the widest value before the next.
  Saving Throws, Skills, Weapons and what follows are 8 pixels lower (`SHEET_DROP`), the
  weapon rows 36 apart (`WEAPON_ROW_H`, as the saving throws), started 10 higher when there are four (a thri-kreen's
  two hands, a missile and its bite). The birthday is the Merchants' Calendar's, the Loader's (`tyrcalendar.py`).

That text is the Loader's (its `widesheet.py`), in two files named in environment variables:
`DS_WIDE_SHEETS` (`DSS1`: each member's classes, kits, languages and natural attacks, then each member's birthday
and birth year, 24 and 40 bytes, NUL-ended: a file without them shows no Born line) and
`DS_WIDE_ITEMS` (`DSI2` to `DSI4`: by the name the item box shows, a weapon's kind, the hands each
member needs and its trait; then `PWR1`: a count and, for each item with a power, its type, name, power,
charges and plus, five words, and up to six rows of a label and its text, 14 and 96 bytes, NUL-ended. A file without
it shows none). The party file is read whole and checked: a failed or short read
keeps the last good copy, and its rows go only after 3 seconds without the file (the Loader
closed). Each member's row is the one that matches the game's own sheet closest, or, for a copy
that has drifted further, the member's own row when its race, classes and kit are the sheet's;
`[wide-sheet]` log lines say what each read found and why a member matches none.

## The window layer

Every window above the map's own full-screen window (SL 3001, Ravager 19501) is drawn at the
interface's 5× in its stock place: guest (x, y) at canvas (160 + 5x, 40 + 5y), the same transform
as the HUD on the wide map, over the last wide map picture at half brightness (black when there is
none, as after a load). One mouse transform serves the whole stack, so every click, drag and
slider reaches the game where it did. The game's window list, its party and creation sheets and its
shop lists may lie below the video memory or in upper memory (C000h to FFFFh), where 0.2.3's big
blocks moved (`runtime/guest_data.h`): every read of them takes both.

Windows are not all rectangles: the menu's stone has spikes, the overhead map's frame has cut
corners, the question boxes cast a drop shadow. `window_mask` starts from each window's box grown
by 8 pixels (the shadow) and clears, from the outside in, every pixel that still shows the map as
it was in the last wide frame. What stays is what the window drew: its stone, its shadow, and the
game's HUD where it lies inside the box (the stock picture shows Ravager's status box over USE and
the overhead map; the HUD's pixels are taken from the frame's interface tags). The pointer's old
place matches anything. A pixel inside a window that happens to equal the map stays, since the
clearing only runs inward from the outside.

The Obsidian Edition's game menu (10500, 304×184 at 8,8) covers the game's HUD, so what its edge leaves of the HUD is cleared
like the map (`over_hud`), and so is the map the menu puts back where its button on the map was (`before_map`). The
options (16500) take the menu's place in the window list with the menu still drawn under them: its box is kept while they are up (`menu_box`).

### Shattered Lands' own colors in the sequel's windows (2026-12-29)

The Loader puts Shattered Lands' windows, buttons, portraits and item pictures into its copy of the sequel's `RESOURCE.GFF`, in the nearest of the
sequel's 256 colors. Its `OWNSCRN.DAT` holds the colors they had at home, frame by frame, and the wide view shows those (`runtime/own_colors.c`;
[the map's side](RAVAGER-WIDE-MAP.md#native-sprite-drawing)). 4:3 mode shows the game's own 256.

- The live screen's memory in `runtime/vga.c` has a mark beside each dot: the number a picture put there and its own number. `mark_blit`
  (`runtime/ravager_blit.c`) sets the marks just before the game draws the frame itself, and a copy inside video memory takes them along. A mark
  counts only while its dot still has that number, so letters and boxes drawn over it need no care.
- A framed window (the game menu, View Character, Use) is drawn into a part of another place: the game's table of drawing places has bit 40h at
  +C04h there, and the handle of the whole place where a page would be. The first version missed these.
- `own_ink` answers for a dot of the screen. What stands there now decides, also when it has no own color; a picture kept from before has its own
  answer (`own_ink_in`), or finds its number among the dot's last six. The other way round, a menu had red specks out of an older window.
- Pictures the program decodes itself (the boards, the parchment, the talk slab) ask `own_art_ink`.
- Colors that are no area's (a film's, the title picture's) show nothing of this (painted colors do, [below](#any-picture-in-more-colors-2026-12-30)): the numbers no area changes are then too far from a plain fade.

### The magic items' shine (2026-12-29)

(`runtime/shines.c`; both games, the windows and the map.) The games cycle a few of the palette's numbers, about 2.3 steps a second, and a magic
item's bright dots have those numbers. The Loader knows its items, so it writes `SHINES.DAT` (Wake of the Ravager's is `SHINES2.DAT`): the
frames that shine, each known by the CRC-32 of its size and numbers, their shining dots, and how each dot moves.

- **Ways**: a glint that passes once in three seconds; or fire, water, violet and sparks. The Loader chooses by the item (its
  `shines.py` has the lists). A frame that isn't in the file keeps the game's shine, and so does the 4:3 view.
- **Kinds**: a dot's way, place along the item and number underneath make its kind. All the icons of a game have about 5,400 kinds, and there is
  room for 16,384. A kind's color is worked out once a picture, from the area's palette as it is then, so a fade takes the shine along.
- **In the windows** a kind is one more color after the own ones (`SHINE_FIRST`), beside the live screen's dots like
  [the sequel's own colors](#shattered-lands-own-colors-in-the-sequels-windows-2026-12-29). **On the map** a dot's mark has the kind and the number
  under it: the night darkens the steel, not the shine.
- **A shine lasts as long as its picture** (30 December 2026). A dot is marked just before the game draws its frame, and any other write to it
  wipes the shine. A picture the program keeps (the inventory under an item's box, the pages of a shop) keeps its dots' marks beside it (`own_keep`,
  `own_ink_in`). At first a shine held while the dot had the same *number*, and each dot's last few were remembered: an item that had stood there left
  its shine on an empty slot, a cloak or the stone, on every dot with a number of its own, and one carried on the pointer on all it passed over.
- **Both games** draw every frame through the same routine (Shattered Lands' at load+FF2Ah). `tools/lift.py` has it call `mark_blit` first there
  too; the drawing itself stays the game's.
- A figure has a record for each thing that shines on it. The Loader adds those of a figure dressed anew while the game runs, and the program looks
  for more four times a second.

`DS_WIDE_SHINE=0` turns it off. `tests/shines.c`.

### Painted pictures (2026-12-30)

(`runtime/paints.c`; both games, the windows only.) The talk faces and inventory paintings have more colors than the palette holds. The Loader
writes `PAINTS.DAT` (Wake of the Ravager's is `PAINTS2.DAT`) at each start from the player's own files: the frames, each known by the CRC-32 of its
size and numbers, and red, green and blue for each dot. All 0 leaves a dot as it is.

- The first time a frame is drawn, its colors get places of their own after the shines' kinds (`PAINT_FIRST`), 48,640 in all; a picture
  has up to 3,900 of them, all of a game's about 190,000. With every place taken, a dot gets the nearest color there is.
  A dot's ink names its place, so the window layer moves, covers and clears it like any other dot.
- A color is as painted, whatever the area's palette is. It follows a fade the way
  [the sequel's own colors](#shattered-lands-own-colors-in-the-sequels-windows-2026-12-29) do.

`DS_WIDE_PAINT=0` turns it off. `tests/paints.c`.

### Any picture in more colors (2026-12-30)

(`runtime/paints.c`; both games, the windows, the map and the story scenes.) Every kind of picture can be shown in more colors than the palette
holds: figures, creatures, things, spells, missiles and the burst of a blow; icons, also held on the pointer, and the pointer itself; the windows'
stone and buttons; the story scenes and Wake of the Ravager's films. Nothing is painted yet, so all of it looks as it did. The Loader writes
`COLORS.DAT` (Wake's is `COLORS2.DAT`); the head of `paints.c` has its format, the mod's `dsloader/colors.py` makes it, and
its `playtest/colortest.py` paints every picture in a rainbow to try it.

- **Frames** are known by the CRC-32 of their size and numbers, as in `PAINTS.DAT`. The file may grow while the game runs: the Loader adds a
  figure dressed anew at its end.
- **Dots that move**: fire and water are numbers the games turn round. A painted dot of these has a color for each step. The step is told from the
  palette, by where the run's colors stand in it.
- **Story scenes** have palettes of their own, and the file has these. A frame painted for a scene shows while its palette is up, in a fade too. A
  palette counts as another one when more than a quarter of its numbers don't fit, since scenes turn some of theirs round.
- **A scene laid on the screen by the dot** (a dissolve) tells nothing of its colors. The last two scenes drawn give them, dot by dot
  (`paints_scene`). Films lay each picture over the last, so the whole screen is looked up as one frame each time it changes (`film_inks`).
- **On the map** a dot's mark is 64 bits, with room for its paint and that of a see-through figure over it (`DotMark`). The paint takes the light,
  shade and dust as the number's color does (`soft_painted`).
- **What the game draws on its live page alone** (a burst, a missile, the ring of a spell's reach) brings its paint along (`overlay_paint`).
  At night the game has changed the number for a darker one, and that is allowed for. A missile is drawn on the page not shown, then copied a word at
  a time, so the inks of the last two reads go with the writes that follow (`moved` in `runtime/vga.c`).
- **Still in the game's colors**: a figure that flashes in one color, for that moment, and Shattered Lands' ground and walls, which have
  [their sheet](SHATTERED-LANDS-WIDE.md#richer-map-colors).
- **Cost** (container, one game alone, zoom 2): with nothing painted, 0.2 ms more a picture in Shattered Lands (5.4 to 5.5) and 0.4 to 0.8 in Wake (2.4 to
  3.3), most of it the larger marks. With every picture painted, 5.7 and 3.9.

`DS_WIDE_PAINT=0` turns it off. `tests/paints.c`, `tests/vga_inks.c`, `tests/wide_pointer.c`, `tests/wide_soft.c`.

### The learn, train and dual-class windows

CHOOSE A SPELL (17500), the psionic powers (17501) and the dual-class choice (17502) are small
windows of small icons. Over the map (a level-up) they are drawn as every other window is, at 5× in their
stock place over the darkened map, whatever the map's zoom, and as creation draws them. Until 27 December
2026 a lone one was drawn at up to 8×: too large, and with no pointer, since the window's pointer layer
is made for 5× at most (`POINTER_SIDE`). `tests/wide_level_up.c` checks both.

## Character creation

With the Obsidian Edition, character creation is the stock board widened to 16:9 with its own
art: at 4× the 1920×1080 picture is 480×270 board texels. The game's stone behind the board (BMP
13001, from the resource file the game draws it from: Ravager's Obsidian build reads its
`RESOURC2.GFF`) fills them, its edges kept at the outside and its middle run on, out and back, so
there is no seam (`creation_fold`). The live board sits at texel (5, 35), guest (x, y) at canvas
(20 + 4x, 140 + 4y), where clicks reach it; wherever it differs from the bare stone (its parchment,
figures, words and buttons) it is drawn over the stone, so its own edge goes and the stone simply
continues. On the right a burned parchment (BMP 13005, its edges kept and its middle mirrored to
144×196 texels) lines up with the board's own patches, and carries the manual's words for what was
picked last: the race while no class is chosen (its lines, score changes, classes and notes), the
class (or each class of a multiclass character), the kit, the priest's sphere (what it is, and what
it may wield only for a character its sphere binds: a cleric, a cleric's kit, a Seeker, a Grove
Warden; the Battle Dancer's own rule instead) or the psionic discipline (what it is). The class, kit and sphere come from the creation sheet; the lists' marks, which the
game keeps outside it until DONE, from SL DS:4980h and Ravager DS:42C0h (the discipline: 80h the
first row) and the byte two on (the sphere: 80h air, 40h earth, 20h fire, 10h water). The board writes no
birthday (the free-looking row beside CON is the class's once one is chosen): the wide inventory shows it. Titles and
labels are in the class buttons' capitals; the text is in the game font in a dark ink, at the
board's own 4× (the manual's kit texts are kept short enough to fit whole; a race gives up its
last notes, and a title too long for the parchment, as PSYCHOMETABOLISM, sets its letters closer).
A class shows its line from the Player's Guide ("How it plays", its needs and hit die); a
kit its description, who may take it (a multiclass kit's race and classes), and what it gains and
costs, from KITS.md.

STORE and RECALL sit 8 texels lower than on the stock board, clear of the scores above them:
the game's own buttons are drawn there, the bare stone where they were, and the mouse over them
is moved back up for the game (the pointer drawn where the mouse is).

A new character's picks after DONE (its first spells, 17500; its psionic powers, 17501; a
warrior's weapon specs, DSCLOG's 3021) are drawn as a level-up's over the map: at 5× in their stock
place, over the darkened board as it was before the window opened. The window counts as up while
it is anywhere in the game's window list, and for a quarter of a second after it leaves it: after each
pick the game takes it out and puts it back at the end while it redraws it, and taken for closed then it
was drawn small on the live board and the picture of the board behind it taken with it in. That picture
is kept until a pick window has been gone 0.6 s. The window's outline is the one its first 0.4 s showed
(the game repaints the box's cut corners beside the rollers after a pick). A window as wide as the screen and
nearly as tall over the board that is not one of creation's (VIEW CHARACTER, 11500, after a
spellcaster's last pick, the board still in the list under it) ends the creation layout: the whole
picture at 5×.

**Only whole windows are shown.** The game opens, redraws and takes down a pick window in several
steps, and each step reached the screen: the window small on the bright board, an empty dark board,
pieces of the board inside the window. `show_window` now keeps the last whole picture of the window.
A small change (4 in 100 of the window's dots or fewer) shows at once; a larger one waits until the
picture has stood still for 0.1 s (0.25 s once the window is out of the game's list, 1 s at most);
a picture that is mostly board is no window. The board darkens together with the first whole window
(`pick_behind`), is bright again with the game's next picture after the window closes
(`wide_creation_published`), and stays up to 0.3 s until the next screen is drawn
(`wide_creation_leaving`). Test: `tests/wide_pick_window.c`.

**SPELLS under the parchment** (2026-12-13, both games with the mod; Daaki: the game's own windows,
not new ones) picks a preserver's first spells before DONE, on the game's own CHOOSE A SPELL. The
button shows once a preserver has spells due: as the helpers ask them at DONE, SL by preserver
level 2, 4, or 4 and two of up to 2nd, the sequel 1 at 1st level and from 2nd four of 1st level,
three of up to 2nd, two of up to 3rd and at 7th one of up to 4th, a Scholar one more 1st-level a
level. A press asks for the window; the game's thread opens it at its next tick outside an
interrupt (`wide_creation_tick`, from bios.c's `recomp_tick`), through the stub the helpers call
it by (SL DS less 4Ch, its 5Ch; the sequel DS less 30h, its 66h) for the new character's party
slot, once a spell, as the helpers do. That slot is the one whose creature came since the roster
(VIEW CHARACTER, 11500, nothing over it) was last read: the game makes it on NEW, before the board
(the sequel a moment after), and is looked for until it shows; EDIT gives none and no button. The
window opens at its highest page: LEVEL is clicked for the player until the spell in its first
place is of a level the turn allows (`pick_autoclick`: nine clicks that the game took, 30 seconds at most), and a spell above it is taken back and the
window opened again. What each window changed is put back once the picks end: the slot's known
spells (SL a byte a spell at DS less B56h, 168h + 8Ah a member; the sequel's bits at DS + 3D62h
less 47E0h, 39Ch + 15 a member), its sheet (the mod's new spells are bits there: SL +45h 10h, 20h,
40h, 08h, 80h and +43h 80h, the sequel +3Fh and +3Dh), the sheet on show (the window moves
DS:119Ch / DS:1429h to the slot's) and the screen (`vga_keep`, `vga_back`: the windows leave their
picture behind). While a window is up the board's reading stands still. A diamond over the button
marks the picks all made; a second press starts them over. At DONE the helpers open CHOOSE A SPELL
for the picks as ever, and each is clicked by its icon's pixels (ICON 21000 + the spell; LEVEL
until it shows), out of sight, with a stone plate in the place of the three buttons
("LEARNING SPELL 1 OF 4", `draw_learning`); one never found is left to the player.
Tests `sl-mod-board-spells` and `wotr-mod-board-spells` (`creation_index = true`: the runner
writes the index with the mod's `creationinfo`).

**PSIONICS beside it** (2026-12-14, both games with the mod's helpers from mod pull request #819)
picks a new character's psionic powers before DONE, on the game's own PICK A PSIONIC POWER (the
level up's pop-up: SL's stub DS less 4Ch, its 57h; the sequel's DS less 30h, its 61h). The helper's
header gets `BOARD_PSI` (+172) set around the call, and `BOARD_DISC` (+173: 0FFh a psionicist,
else the panel's discipline): the pop-up then opens for one pick, leaves out powers known, and its
discipline button turns through all three for a psionicist only. The button shows once a class is
chosen and powers are due, as the helpers' PSI_GRANT counts them from the game's table (SL 3974:0, a
psionicist's row at +1Ch + 11 x its level, anyone else's at +6 + 11 x its discipline, 11 entries;
the sequel's 3EEF:0, a psionicist's 20 at +15h, anyone else's five at +6 + 5 x its discipline):
each power but Mind Blank, and in the sequel Detonate, which every mind is given at DONE (both are
counted known while the board's pop-up is up, so it leaves them out as DONE's does). Each window's
power is read from the slot's power bytes (SL DS less 4356h-37F0h, +77h; the sequel DS + 3E71h
less 47E0h, +9CDh; 22h a member; known: SL bits 3-7, the sequel 1-7), and all are put back after,
with the discipline shown (SL DS:9CE2h, the sequel DS:9D7Bh, a byte a member). At DONE the helpers'
pop-up for the picks gets each clicked by its icon (SL ICON 3000 + the power, the sequel 21235 +
the power), the discipline button pressed for a psionicist until it shows, with the plate
"LEARNING POWER 1 OF 4"; the pointer is moved off the icons after each click (one
under it is drawn lit). A power never offered is skipped. Tests `sl-mod-board-psionics` (a 3rd-level psionicist's ten) and
`wotr-mod-board-psionics` (a 7th-level psionicist's sixteen).

**WEAPONS beside them** (2026-12-14, both games with the mod's helpers from mod pull request #821;
Daaki: the game's own window) picks a warrior's (or a Battle Mage's, Crusader's, Mind Warrior's or
Swashbuckler's) weapon specs before DONE, on the game's own weapon window (3021, the psionicists'
pop-up in weapon mode). The helper does the asking itself: `BOARD_WEAPONS`, whose offset is the
header's +174 (in the helper's segment; its first bytes a JMP SHORT over `BOARD_WHO` and
`BOARD_SPECS`), is called far with the member pushed and the game's DS. It clears the sheet's specs
for the while as DONE's `AGE_PUT` would (the sequel's are left, as its DONE leaves them), asks as
DONE's `CR_WEAPONS` does (SL `LV_CHECK`, the sequel `WP_ASK` with no defaults on EXIT), keeps the
kinds picked (`BOARD_SPECS`, kind + 1 each: SL 4, the sequel 8; `BOARD_WHO` the member + 1) and puts
the sheet back. At DONE `BOARD_PUT` puts them in before the helper asks, so no weapon window opens
then unless picks are left. The button shows once specs are due, as `LV_DUE` counts them (a gladiator
2, 3 from 6th level, 4 from 9th; a fighter or ranger 1; else one of those four kits 1), and only
with a helper that has `BOARD_WEAPONS`; a new board clears `BOARD_WHO`, and so does another race,
class, kit or sphere once picks were made (not while a pick window is up, so DONE keeps them; #207). The weapon window is bigger
than the psionicists' and could not open while the creation screen held its pictures under
DOSBox ("Failed to open window": why the helpers ask after DONE there); on Recompiled, whose far
heap has room above 1 MB (#172), it opens from the board in both games, and again after a second
press. The buttons shown are packed against the parchment's right edge, so one that isn't due leaves no gap (all
three at STORE's size are wider than the parchment, so their row reaches left under DONE). Tests `sl-mod-board-weapons` (a 3rd-level gladiator's
two) and `wotr-mod-board-weapons` (a 7th-level gladiator's three), each pressing WEAPONS twice and
checking the sheet's spec bytes after DONE and that DONE opened no weapon window (`log_lacks`, a
runner key for lines a log must not have).

**While a pick button's window is up the game gets no key presses** (24 December 2026, both games). The window runs inside the
board, so the board's and the character screens' own keys still counted: Escape left creation without the character, and E turned
the psionics window into the EFFECTS page with no way out. `runtime/host.c` asks `wide_creation_window` before it hands on a key
that goes down (one that comes up always goes on, so none stays held). The windows after DONE are the game's own and keep the
game's keys. A press beside any of these windows is taken by `wide_creation_press`: the picture maps it to the game's screen, where
the board under the window has its DONE and EXIT, and a click on `WEAPONS`' place made the character inside the open spells window.

**The pick buttons are carved as STORE and RECALL** (2026-12-14, Daaki: they looked a little
different): each button's ends and face are STORE's own pixels from the live board (guest 88,185,
52 x 15, its right outline column in SL included), and its word is a texel a pixel in the class
buttons' capitals, two texels apart as STORE's letters are, in STORE's letters' own colours read
from the board (the light at 92,188 on a stroke's left and top edge, the middle tone at 92,189
inside, the shadow at 97,188 a texel right of and below the strokes), so both games' buttons
match their own STORE. Widths follow the words; the row ends at the parchment's right edge. The
diamond over a finished button takes the same light and shadow.

The Loader writes the text (its `dsloader/creationinfo.py`, read from the manual itself so the
two never differ) to its launch folder and names the file in `DS_WIDE_CREATION`: plain ASCII,
`DSC1` then one record a subject (`class 3` or `kit RACE CLASSES N`, then `title`, `text`, `need`,
`gives`, `costs` and `limits` lines, then `end`; `race N` with `scores`, `notes` and `classes`,
`sphere N` with `text` and `wield`, `multi CLASSES` with `text`, `uses`, `need` and `limits` for several classes and no kit, a title too long for a line going on after a slash; `discipline N` with `text`, and `about` if the mod gives one, shown under Psionics). The panel follows the creation sheet (far pointer SL
DS:119Ch, Ravager DS:1429h; race, classes and kit byte at +18h/+21h/+43h, Ravager +12h/+1Bh/+3Dh)
every 50 ms. A stock game has no index, and its creation stays the whole picture at 5×.

## The whole picture at 5×

Screens with no map behind them show the stock 320×200 picture at a square 5× (1600×1000) in the
middle, on the picture's own background: the colour of its four corners when they agree (the SSI
logo's dark blue, the menu's black), else colour 0, the monitor's border. Clicks inside the
picture reach the game; the margin takes none. The art is the original's; nothing new is drawn.

## Checking

`tests/wide_units.sh` builds and runs the wide view's C tests; CI runs it. Only the words of the item box need a game: they are
read in its letters where `game/ds1` or `game/ds2` has them. `DS_WIDE_PROBE=1` logs every change of screen word and window stack
(`[wide-probe] seconds screen=N n=count [id x,y wxh] ...`), the way to identify a new screen.
`DS_WIDE_MEMDUMP=file` writes the guest's first megabyte (upper memory too) to file.N at each change the probe logs, and once a second as well with `DS_WIDE_MEMDUMP_EVERY=1` (for finding what a screen reads). `DS_WIDE_DUMP=file` writes, at each window-layer frame, the live picture (64,000 bytes), the map
picture it is compared with (64,000 little-endian words, FFFEh HUD, FFFFh pointer), the mask
(64,000 bytes) and the palette (256 ARGB words).

## The Loader's pages

The Merchants' Calendar, the Journal, the world map and the Keys page are pages the Obsidian Edition's Loader draws and this
window shows over the paused game. The Loader handles a click on the date in the log and on the four pages' buttons in the
mod's game menu. It reads the character creation art and font from the installed game. A private file named by `DS_CALENDAR`
belongs to one launch. The Loader initializes it with `?`. The window replies with `W` for 480×270 or `C` for 320×200, then `P`:
it takes `PAG1` packets. A third letter tells of a game controller: none without one, `G` with one connected, `S` when
`controllerswap=1` changes its A and B over. The window writes the word again when a controller is plugged in or taken away, and
the Loader puts the controller's buttons on its Keys page by it.

From the click on a page's button in the game menu until the page is up, the window keeps the menu's picture (`calendar_awaited` in
`runtime/calendar.c`). The game's thread notes the click at its polls (`note_click`): the button's number is in the word the mod's menu
keeps (`wide_page_clicked`: SL DS:1CF3h, Ravager DS:1F7Eh), and the Loader may wipe it between two of the window's looks. The game closes its menu
and is parked two pictures after the map is back. The keys J, C, O and K leave the same numbers there (the mod's helper, `MAP_KEYS`), and the key of
the page that is up closes it (`own_key`). Keys, clicks and moves meanwhile are kept from it; Escape gives the wait up. It
also ends when the Loader hasn't seen the click after 2 seconds, has sent no page after 10, or answers with a packet of no pages.
The log has `[page] up N ms after the click`.

A page has the game's own pointer, at the interface's size (`point`; `wide_page_pointer` gives the dots, in the 4:3 view too, where
`wide_pointer_tag` keeps the shape while the game goes on drawing it). The black bars and the title bar show the system pointer.

The game's thread waits in `page_hold` (`runtime/bios.c`) at a poll for interrupts while a page is up. No timer interrupt reaches the
game, so its clock and its fights stand still; what plays by itself goes on. The music driver of *Shattered Lands* is called 120 times a second, as the
game's own timer calls it, and the Sound Blaster's interrupts are delivered so that a sound ends where it should.
*Wake of the Ravager*'s CD track plays from the sound device's side and needs nothing. A page waits up to 0.2 s for a poll where an
interrupt could be delivered; if none comes, it opens anyway, and *Shattered Lands* is silent under it.

On a click the Loader atomically replaces those bytes with a packet. All its numbers are little-endian:

- `PAG1`; a byte each for wide mode, an answer (below), the first page and the number of pages (64 at most);
- for each page, a byte with its number of buttons (64 at most) and the buttons: left, top, right and bottom
  (16-bit, inclusive), a 16-bit target and a byte for the key that does the same (0 none, 1 Left, 2 Right,
  3 Home, 4 Up, 5 Down);
- the pages as RGB24;
- for each page and each of its buttons in the same order, the button's rectangle twice as RGB24: as it looks under
  the pointer, and pressed.

A button acts when the mouse is let go on the button it was pressed on, as the games' own do; a page's number is its
target, `FFFFh` closes, and `8000h` + a number asks the Loader. For an ask the window writes `R` and
the 16-bit number, keeps the page shown and waits for the next packet, marked as an answer. An answer that comes after
the player closed the screen shows nothing. An answer of no
pages closes them. The mouse wheel is Up and Down. Escape always closes. Closing restores the layout bytes.

A Loader from before `PAG1` sends `TYR1`: a byte for wide mode, a zero-based month byte, four button rectangles and twelve
RGB24 pages.

The window waits for the game thread to pause at an interrupt poll before showing a page.
The window keeps publishing its status, with byte 39 set while paused. The Loader can still
detect an unresponsive window without reporting a stopped game. Browsing and closing need
no further communication with the Loader; an ask does.
