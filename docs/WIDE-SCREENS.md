# Screens in the wide view

With `DS_WIDE` on (the default), the 1920×1080 canvas never falls back to the stock picture
stretched to 4:3 with dark bars. Each frame takes one of these presentations, in this order, in
both games (`runtime/wide.c`, `wide_present`):

| Presentation | When | Where |
|---|---|---|
| Wide map | screen word 1 (SL DS:0BC9h, Ravager DS:0DABh) and a ready wide picture | [Shattered Lands](SHATTERED-LANDS-WIDE.md), [Ravager](RAVAGER-WIDE-MAP.md) |
| Own wide layout | screen word 2, top window a conversation (3007/3008, 12500/12501), the inventory or shop (13500) or the item box over it (15502) | `runtime/wide_screens.c` |
| Window layer | screen word 2, any other window stack | `runtime/wide_windows.c` |
| Creation with its information panel | screen word 0, a creation window up (SL 3011–3013, Ravager 19503–19505), and the Obsidian Loader's index | `runtime/wide_creation.c` |
| Whole picture at 5× | anything else: title, intro, main menu, character creation in a stock game, cut scenes, a load in progress, a map flip whose wide draw was abandoned | `wide_present` |

The window ids are the game's own (the `+08h` word of each record in the activation list, SL
DS:A12Fh, Ravager DS:A105h, count two bytes below). The same ids serve both games: game menu
10500, options 16500, questions 14000, USE and the character sheet 11500, overhead map 3004
(Ravager 19502), learn and train 17500–17502. The census of every id is in the mod's research
draft (mod pull request 573, closed once its screens were built), kept at
[`reports/2026-12-widescreen-screens.md`](https://github.com/daaki85/darksun-obsidian-edition/blob/299918cd655e4be42c6ba362a7d593f52b32aaf7/reports/2026-12-widescreen-screens.md).

## The pointer off the game's screen

Over a part of the canvas with no place in the game's 320×200 screen (the stone around a window or
a 5× screen, the creation board's parchment and widened stone, a redrawn sheet's own columns, the
wide map past the game's own view) the game is not told where the mouse is, and its pointer stays
at the edge of its screen, cut there. So the program hides the game's pointer and draws the game's
own pointer shape itself where the mouse is (`runtime/wide_pointer.c`): off the board on the 5×
screens, over every window over the map (a talk box is drawn again from its words, so no game
pixel of it shows the game's pointer), everywhere on the creation board (which moves STORE and RECALL lower, and
leaves room past the board's right edge), and everywhere on the wide map, at the interface's 5×
whatever the zoom. The shape is kept from the mouse point the game drew it for (DS:A133h in
Shattered Lands, A109h in Wake of the Ravager), so a pointer drawn a picture late does not shift.

With the mouse on the creation board itself the game's arrow is where the mouse is, so it is not
taken out: ours is drawn right over it, at the place the board shows the game's point, whole past
the board's edge where the game's is cut. Taking it out put back an older picture under it, and
the game lights an option or button as the arrow comes onto it: half-lit letters and lines smeared
from a button's edge stayed behind. (The stock game in DOSBox wipes no letters: its arrow only
covers them.)

The shape comes from the pointer marks the lifter puts on the game's pointer routine in the mod's
builds. An arrow can come without the mark: Wake of the Ravager's menus and creation copy theirs
from the page they drew it on, and Shattered Lands puts its arrow back from a saved copy after a
click or a redraw. There the arrow is found in a 24-pixel box at the place the game says it drew it
(SL DS:A13Fh, Ravager DS:A115h): just moved, it is what differs from what the picture had there
before; resting, it is where most of the last shape is found in its colours (what changes under a
resting arrow, a figure walking past or a scene drawn in, is not taken for it). A move that also
changed the picture right around the box (8 or more pixels in an 8-pixel band, outside where the
arrow was before) is taken as resting: Wake of the Ravager lights the reply line the arrow comes
onto, and those letters once rode along with the pointer. Once the game has drawn its pointer
marked, the box takes no shape of its own any more: it looks for one of the last 16 whole shapes the
game drew marked (7 in 8 of its pixels on the screen, where the game says it drew it), and the rest
of the box is picture. Learning from what changed let lit options, reply letters, a button's edge or
a piece of an icon ride along with the pointer off the board. A new picture (more
than 3,200 pixels changed around the box at once: a fade, another screen) makes what lay under the
box unknown; a pointer hidden there takes the picture beside it in its row, unless the game's
other Mode X page holds the same picture without the arrow (31 in 32 of the pixels within 6 of it
the same, and different under it): then what lies under it is read from that page
(`wide_pointer_hide_from`; a screen opened by a key with the mouse still, Shattered Lands' Effects,
had its letters smeared). A picture caught while
the game has its arrow lifted does not drop ours: only 30 pictures in a row without it do (the game
hid it). A pointer cut by the screen's edge is not taken for the shape, which once left a thin bar.
Only one copy of a marked pointer is taken for the shape: the group of its pixels (each within 2 of
the next) nearest where the game says it drew it. The game can be caught with its arrow drawn twice
in one picture, both marked; taken whole, that pair was the shape, and ours showed as two arrows a
fixed distance apart (Daaki's Windows video, 8 December; not seen on Linux). The other copy is still
hidden; the log's `[wide] the game's pointer was in ... twice` line says when it happens.
A map pass copies nothing still marked as the pointer's into the wide picture, nor most of a copy
of the current shape or any shape the game drew lately at one of its last places, marked or not
(`wide_pointer_left_copies`): after a right click changed the shape, the game's unmarked pointer
stayed in the map as a no-walk sign at the map's size.
Wherever ours is drawn, every other whole copy of the shape the game draws now is hidden too (from
the picture beside it in its row), if it lies where the game said it drew its pointer in the last 8
places or where the mouse is (2 pixels either way): the picture is read while the game moves its
arrow, so it can hold the arrow where the game has not yet said it is, or not yet taken it from
where it was. Not a copy anywhere, nor of a shape it drew once: an item or spell the pointer
carried is also the picture in its square, and those vanished (Daaki's videos, 7 December). The
inventory and shop board is drawn from a picture two pictures old, and there such a copy trailed
ours at a fixed distance (Daaki's double pointer, Windows, 7 December). The log's `[wide] ... stray`
line says when it happens.

A speaker's words come to the redrawn box in the pieces the game prints them in, with the game's own
line breaks: its scripts give a break as a piece of its own (`"Citizens of Draj!"`, `"\n"`, `"Before
you is..."`), and the spaces sit inside the pieces (`"Do not worry, "`, `"Gerakis"`, `". Your turn"`).
The box keeps each break and a blank line between paragraphs, as the game's 4:3 box shows them; when
that is too tall, the blank lines go, then the breaks become spaces. (Before, the breaks were dropped
and the sentences ran together: "Draj!Before", Notaku's "mind.In the meantime".)

The talk boxes are drawn wider than the game's, but their controls column (MORE, the arrows) keeps
the square 5×, for drawing and for clicks, its last pixel just inside the box's bevel: stretched
with the rest, MORE's arrow ran into the bevel, and set against the box's very edge (where the game
draws it) the bevel laid over it cut the arrow's right side. The reply the game lights under its pointer is lit the same in the redrawn replies, in the game's
colour. The game's own reply lines are read in its reply box, each line in one ink: Shattered Lands'
at their fixed places (the first 17 rows below the box's top, then every 8: so close that a
hanging letter joins two lines, which ran two replies into one when they were found by the blank
rows between them), Wake of the Ravager's as bands of warm ink; the lit line is the one in an ink of its own (Shattered Lands' red against its orange,
Wake of the Ravager's red against its yellow; with two replies, the ink seen when none was lit, else
the redder; a lone reply, Continue, when its ink is red: green under half its red). A point on a redrawn reply is handed to the game at the middle of that reply's own
line: Shattered Lands' lines sit higher and closer than the redrawn rows (a yes-or-no box's under
its heading), so a point by height lit and chose the reply below.

While a speaker's words are up with no replies, a click off the talk box still reaches the game, at
the point the stock screen at 5× has there (kept on the screen): the game takes a click anywhere to
go on, as on its own screen.

On the zoomed-out map, the rim (the map around the game's 320x200 view) gives the game the open
point of its view on the line from the middle to the mouse, for the mouse's moves and right clicks
too: the game shows its pointer for the mode it is in there and a right click there changes the
mode, so the pointer we draw at the mouse is always the mode chosen (it stayed on one shape before).

## The inventory and shop board

With the inventory (13500) under the windows on top, the board is redrawn at 16:9 from the game's
own background (`runtime/conversation_art.c`, the player's `RESOURCE.GFF`), with the game's printed
lines moved onto it ink for ink (`runtime/wide_screens.c`); in a shop the merchant's goods are read
from its lists (`runtime/shop_shelf.c`). The game draws an item box a picture before it lists its
window, so the board is taken from the newest of the last few pictures without the box.

- **The item box** (15502) is drawn on a parchment docked where the character sheet is: the box's
  picture, its name, its lines as labelled rows (Value, Hands, Material, Small / Large, Hit,
  Weapon) and, after INFO, who can use it. INFO and the power square keep their own hit boxes
  there; a click elsewhere on the parchment closes the box, as on the game's own.
- **Windows over the board** (the portrait menu, a spell's text, INFO's list, a shop's question)
  open at 5× where their corner lies on the wide board, kept on the screen, with a soft shadow in
  place of the game's black block.
- **Under the message bar**, with the Obsidian Edition: each member's classes in white (a priest's
  class, cleric, druid or ranger, in its sphere's colour as the game's VIEW CHARACTER screen writes
  it, with no "(water)" after it), then the kits in gold. A kit line too long for its row keeps
  each kit's name and drops what follows its comma, then breaks between kits onto a second row
  (the lines drawn closer, so the second row clears the purse's frame), and only then is written
  smaller. The sheet's READ (languages) and a natural attack's THAC0 (a thri-kreen's claws and
  bite) come from the same place.
- **The attributes** (Daaki's layout, 0.2.6): the AC row is `AC DEF REAC PSI`, the next `THAC0 AGE Born <day>`
  (the label gold, the day white), the year the character was born on the line under the day at the same x
  (`BORN_YEAR_Y` 348); Saving Throws, Skills, Weapons and what follows are 8 pixels lower (`SHEET_DROP`), the
  weapon rows 36 apart (`WEAPON_ROW_H`, as the saving throws), started 10 higher when there are four (a thri-kreen's
  two hands, a missile and its bite). The birthday is the Calendar of Tyr's, the Loader's (`tyrcalendar.py`).

That text is the Loader's (its `widesheet.py`), in two files named in environment variables:
`DS_WIDE_SHEETS` (`DSS1`: each member's classes, kits, languages and natural attacks, then each member's birthday
and birth year, 24 and 40 bytes, NUL-ended: a file without them shows no Born line) and
`DS_WIDE_ITEMS` (`DSI2` to `DSI4`: by the name the item box shows, a weapon's kind, the hands each
member needs and its trait). The party file is read whole and checked: a failed or short read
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

### The learn, train and dual-class windows

CHOOSE A SPELL (17500), the psionic powers (17501) and the dual-class choice (17502) are small
windows of small icons. When one is the only window over the map (a level-up), it is drawn larger,
centred: as large as fits with a 40-pixel margin, at most 8× (CHOOSE A SPELL's 189×117 at 8×,
1512×936), over the darkened map, its clicks through the same transform (`window_zoom`).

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
first row) and the byte two on (the sphere: 80h air, 40h earth, 20h fire, 10h water). Beside CON, under the
alignment, `BORN: 16 FORTUARY` is the character's birthday on the Calendar of Tyr, worked out here from the name
on the creature being made (SL DS:11A0h, +28h; Ravager DS:142Dh, +21h) and the sheet's race (`creation_birthday`:
the same sum as the Loader's `tyrcalendar.birthday`, so the inventory shows the same day later). Titles and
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
warrior's weapon specs, DSCLOG's 3021) are drawn as a level-up's over the map: as large as fits
(`window_zoom`, up to 8×; the weapon window's 182 lines stay 5×), centred over the darkened
board as it was before the window opened, its clicks through the same transform. The window counts as up while
it is anywhere in the game's window list, and for a quarter of a second after it leaves it: after each
pick the game takes it out and puts it back at the end while it redraws it, and taken for closed then it
was drawn small on the live board and the picture of the board behind it taken with it in. That picture
is kept until a pick window has been gone 0.6 s. The window's outline is the one its first 0.4 s showed
(the game repaints the box's cut corners beside the rollers after a pick). A window as wide as the screen and
nearly as tall over the board that is not one of creation's (VIEW CHARACTER, 11500, after a
spellcaster's last pick, the board still in the list under it) ends the creation layout: the whole
picture at 5×.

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
place is of a level the turn allows (`pick_autoclick`), and a spell above it is taken back and the
window opened again. What each window changed is put back once the picks end: the slot's known
spells (SL a byte a spell at DS less B56h, 168h + 8Ah a member; the sequel's bits at DS + 3D62h
less 47E0h, 39Ch + 15 a member), its sheet (the mod's new spells are bits there: SL +45h 10h, 20h,
40h, 08h, 80h and +43h 80h, the sequel +3Fh and +3Dh), the sheet on show (the window moves
DS:119Ch / DS:1429h to the slot's) and the screen (`vga_keep`, `vga_back`: the windows leave their
picture behind). While a window is up the board's reading stands still. A diamond over the button
marks the picks all made; a second press starts them over. At DONE the helpers open CHOOSE A SPELL
for the picks as ever, and each is clicked by its icon's pixels (ICON 21000 + the spell; LEVEL
until it shows), out of sight behind "Learning the spells picked"; one never found is left to the
player. Tests `sl-mod-board-spells` and `wotr-mod-board-spells` (`creation_index = true`: the
runner writes the index with the mod's `creationinfo`).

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
the power), the discipline button pressed for a psionicist until it shows, behind "Learning the
powers picked"; the pointer is moved off the icons after each click (one under it is drawn lit). A
power never offered is skipped. Tests `sl-mod-board-psionics` (a 3rd-level psionicist's ten) and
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
press. The buttons keep their places whichever are shown (the row reaches left under DONE: the words
at STORE's size are wider than the parchment). Tests `sl-mod-board-weapons` (a 3rd-level gladiator's
two) and `wotr-mod-board-weapons` (a 7th-level gladiator's three), each pressing WEAPONS twice and
checking the sheet's spec bytes after DONE and that DONE opened no weapon window (`log_lacks`, a
runner key for lines a log must not have).

**The pick buttons are carved as STORE and RECALL** (2026-12-14, Daaki: they looked a little
different): each button's ends and face are STORE's own pixels from the live board (guest 88,185,
52 x 15, its right outline column in SL included), and its word is a texel a pixel in the class
buttons' capitals, two texels apart as STORE's letters are, in STORE's letters' own colours read
from the board (the light at 92,188 on a stroke's left and top edge, the middle tone at 92,189
inside, the shadow at 97,188 a texel right of and below the strokes), so both games' buttons
match their own STORE. Widths follow the words; the row is centred under the parchment. The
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

`tests/wide_units.sh` builds and runs the C tests of the window mask, the hit regions and the creation panel's index (no game
needed; CI runs it). `DS_WIDE_PROBE=1` logs every change of screen word and window stack
(`[wide-probe] seconds screen=N n=count [id x,y wxh] ...`), the way to identify a new screen.
`DS_WIDE_MEMDUMP=file` writes the guest's first megabyte (upper memory too) to file.N at each change the probe logs, and once a second as well with `DS_WIDE_MEMDUMP_EVERY=1` (for finding what a screen reads). `DS_WIDE_DUMP=file` writes, at each window-layer frame, the live picture (64,000 bytes), the map
picture it is compared with (64,000 little-endian words, FFFEh HUD, FFFFh pointer), the mask
(64,000 bytes) and the palette (256 ARGB words).

## Calendar of Tyr

The Obsidian Edition Loader handles a date click in the log. It reads the character creation
art and font from the installed game. A private file named by `DS_CALENDAR` belongs to one launch.
The Loader initializes it with `?`. The window replies with `W` for 480×270 or `C` for 320×200.
On a click the Loader atomically replaces that byte with `TYR1`, a byte for wide mode, a zero-based
month byte, four inclusive button rectangles (left, top, right, bottom as little-endian 16-bit
coordinates) and twelve RGB24 pages. Closing restores the layout byte.

The window waits for the game thread to pause at an interrupt poll before showing a page.
The window keeps publishing its status, with byte 39 set while paused. The Loader can still
detect an unresponsive window without reporting a stopped game. Browsing and closing need
no further communication with the Loader.
