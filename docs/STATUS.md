# Status

## Since the 0.1.3 alpha (6 December 2026)

The latest release is the 0.1.3 alpha (2 December, for Obsidian Edition 2.20.3); what has changed
since is in CHANGELOG.md, "Unreleased". The largest change is the wide view (on by default; `DS_WIDE=0`
turns it off): a 16:9 map in both games with a zoom from 2x to 5x, and wide layouts for the talks, the
inventory, shops, character creation with the mod, and every other window (WIDE-SCREENS.md, SHATTERED-LANDS-WIDE.md,
RAVAGER-WIDE-MAP.md). The owner has played it on Windows in both games with the mod (the arena guard
fight, the sequel's merchant), and the suite runs the classic picture (`DS_WIDE=0`). What was played
through on the program is still the stretch below.

## The 0.1 alpha (30 November 2026, for Obsidian Edition 2.20.0)

Checked on this build, as a player's program has it (`-DGAME_BUILDS=none`, each game built from
its GOG folder by `--build-only`, the builder with GCC -O1, Linux): Shattered Lands 129 s, Wake of
the Ravager 117 s, Shattered Lands with the mod 216 s, the sequel with the mod 310 s, the transfer
utility 46 s; then the whole suite on those builds, all sixteen cases passed (the mod at its 2.20.0
helpers, DSCLOG f26095d5 and DSCLOG2 e435b624). On Windows, CI's windows job builds and starts each
of the four from the release zip itself (`tools/bench_title.sh`, `tools/release_smoke.sh`).
Played through on the program and compared with DOSBox, the latest stretches: Shattered Lands with the
mod into the sewers as far as the Tari warren, a rest and a fight at the fountain (the mod's
playtest logs of 29 and 30 November); the sequel with the mod through the Templar quarter to
Kalaobuta's fight (30 November). Past those, untested.

## Shattered Lands (GOG 1.10, DSUN.EXE 611,408 bytes)

**The game is in play.** The intro (SSI logo, AD&D screen, title card,
cinematic, scroll; Esc skips it), the main menu, START GAME, the decree and
the gladiators' cinematic, the first scene in the arena of Draj with its
dialogue, the scripted fight of Celgor the defiler against the rampager (the
combat view, turn by turn), and the party at the gate waiting to be moved: all
with no misses and no stack faults.

Clicking on the sand walks the party into the arena, the map scrolling with
it. CREATE CHARACTERS opens the roster (VIEW CHARACTER).

![The scripted fight](img/arena-fight.png)
![Walking into the arena](img/arena-walk.png)

![The arena's opening scene](img/arena-opening.png)
![The main menu](img/main-menu.png)

- Image: 52 overlay modules loaded, 935 stubs patched; Borland's overlay
  manager is kept from starting (its three entry points are native no-ops).
- Functions: ~2,370 found, ~178,000 instructions, 134 jump tables; all lift
  with no unhandled instructions.
- Start-up: Borland's run-time, SSI's VMEM on XMS, the GFF files, the save
  copy (DARKSAVE.GFF to DARKRUN.GFF), mode 13h, the keyboard and mouse hooks.
- Sound: the 16 Miles AIL 2 drivers in RESOURCE.GFF are translated too and run
  where the game loads them. Music: the Sound Blaster Pro FM driver runs
  against an emulated FM chip at its 120 Hz, and its register writes go to
  Nuked OPL3 and out through SDL (or to a file with `--wav`); the note log
  shows a drum intro and then the theme's melody and bass (not yet checked by
  ear). Digital sound: the Sound Blaster Pro digital driver runs against an
  emulated DSP, DMA channel 1 and IRQ 5, and streams the game's 8 kHz speech
  and effects into the mix.
- The runtime supplies its own SOUND.CFG (GOG's selects an MT-32, whose
  instrument file GOG does not ship).

## Checks

- `tools/difftest.py` over all 128 code segments: 28,894 distinct
  instructions, each lifted alone and run against Unicorn's x86 on two
  random register sets. One real disagreement (`imul r32, imm` with a
  sign-extended immediate), fixed by `patches/pcrecomp/0001`; the rest are
  the `mov r, cs` probe artefact. The same over Wake of the Ravager's 127
  segments: nothing but that artefact (a stray `lar` decoded from data in
  two segments needed a stub in the harness to let them build).
- The stack audit (`tools/lift.py --spcheck`, built into its own program:
  `DSUN=build/cmake-sp/dsun python3 tests/run.py`) over the Shattered
  Lands cases: intro, menu, start and the load report nothing. The fight,
  the walk and the save report one family of entries: forty points inside
  the map blitter at `1CAE` that data points at, which the finder made
  entries of, so a jump to one from the routine around it is lifted as a
  tail call; each ends in that routine's epilogue and so leaves the stack
  as the routine would, which the audit sees as the callee moving SP. The
  same for `17B4E` on the creation screen. The idiom is sound (the caller
  returns right after the tail call, which is where it was going), not a
  translation fault.
- The dice against DOSBox: the same scripted arena fight in DOSBox 0.74
  (the mod loaded, the Loader attached, driven by xdotool under Xvfb) and
  in this program with `DS_CLOCK` pinned to the second DOSBox started: the
  same saving throws (7, 5, 7, 10), the same damage, the same deaths, roll
  for roll. The game seeds its dice from the time of day once, at the main
  menu; the runs differ when the clocks do. `tools/dosbox_compare.sh` runs
  it. The Loader's log from this build lacks the lines it works out from
  the address `rand()` was called from (the lifter pushes a sentinel return
  address): see docs/DESIGN.md, "The mod".
- The stack audit over Wake of the Ravager's two cases: the sequel's
  Borland run-time at the same addresses as Shattered Lands' (the
  struct-by-value push, the start-up's argv builders) is the only thing it
  reports, and is on the audit's known-good list for both games.
- The character transfer against DOSBox: the same Shattered Lands save
  (the arena party of four, `tests/ref/arena.sav`) carried into the
  sequel's roster by the translated CHARTRAN.EXE and by the original under
  DOSBox 0.74 gives the same `CHARSAVE.GFF`, byte for byte, and the same
  exit code (211, the utility's own).
- Sixteen scripted regression tests (`tests/run.py`; the first ten here,
  the mod's four, `mt32-port` and `gus-port` besides): intro, menu, start, walk,
  create (a character rolled on CREATE CHARACTERS, kept, and the game started
  with it),
  save1-write and save2-load (Esc at the arena opens "Exit: save game?";
  the save is named and written, the game exits to DOS; the next run
  loads it from the title menu and is back at the arena), the two
  Wake of the Ravager cases, and transfer (the utility carries the arena
  party into the sequel's roster, its three screens checked against
  references).
- The picture against DOSBox (29 November, #30): the DAC's 6-bit values
  go to 8 bits as DOSBox takes them (`v << 2 | v >> 4`; `v * 255 / 63` put
  many colours one below DOSBox's, 64 for its 65, 165 for its 166), so a
  grab of the same scene matches DOSBox's pixel for pixel but for what
  moves (the sewers' views: the animated water and the pointer).

## Next

- Out of the pens: the way out is story (the pens' tasks after the arena),
  not a walk; a scripted route or a save from later in the game is needed
  to exercise it. Seven minutes of wandering the arena, with the Effects
  and inventory screens and the figure's menu opened, found no misses.
- Listen to the output on a machine with a sound device; compare timing
  against DOSBox.
- Clean up misses.txt handling (only real entry points should be kept).
- Windows: the build runs on the owner's machine now (both games found
  where GOG Galaxy put them, the mod's folder found beside the program).
  Its first runs found three faults no Linux run could: files opened in
  text mode (a GFF read stopped at a Ctrl-Z), `tmpfile()` wanting the
  drive's root (the runtime's SOUND.CFG stand-in failed and the game
  looked for an MT-32), and the mouse scaled twice (SDL's renderer
  already rewrites mouse events into its logical size). All three fixed;
  the owner has played on Windows since. Sound through a real
  device is still unheard; the audio callback path, run here through
  SDL's disk driver, gives continuous music.
- Wake of the Ravager: past Fayina's key (the mod's build reached it,
  29 November); CD volume through the mixer.
- MT-32 music (7 November): built. Munt's mt32emu is a submodule
  (third_party/munt, LGPL 2.1), built in as a static library with its C
  interface; runtime/mpu.c is an MPU-401 in UART mode at port 330h that
  feeds the game's MIDI to it and mixes its output into audio.c. With the
  player's ROMs (`mt32roms=` in dsun.ini, or DS_MT32_ROMS) the SOUND.CFG
  stand-in chooses GOG's own MT-32 configuration (mt32mpu.adv, ADV 2); the
  game's MT-32 driver detects the port and runs its timer (seen with
  DS_MT32_PORT=1, the port with nothing behind it). Unheard here: no ROMs in
  this container, and no sound device; the first listening is the owner's.
- Gravis UltraSound music (30 November; issue #1): runtime/gus.c stands in
  for UltraMID (vector 78h, the calls the GUS music driver, ADV 17, makes) and
  plays its MIDI from the player's GUS patches (`guspatches=` in dsun.ini, or
  DS_GUS_PATCHES: Gravis's patch folder by the game's UM*.INI map, or a
  TiMidity .cfg). With them the SOUND.CFG stand-in chooses ADV 17. The
  intro's 2,247 messages and 364 notes rendered to a WAV with freepats (as
  a .cfg, and named as Gravis's patches by UM206A.INI), level with the FM
  music; `gus-port` (DS_GUS_PORT=1, the stand-in with no patches) checks the
  driver finds it and sends its MIDI. Not heard through a real device here.
  Reading dsun.ini's `mt32roms=` came after the sound started, so only
  DS_MT32_ROMS worked; both settings are now read first.

Character creation turned up a mouse-driver bug: INT 33h functions 5 and 6
(button press and release information) answered with the button state
where the function number was tested, so the roster's pop-up menu (a
right click on a slot: NEW / ADD / CANCEL) never saw a click. They now
answer with the count and the position of the last press or release, as
the driver does. The input script gained `rclick=` and `rdrag=`.

## One program

Both games are built into the one `dsun`: every generated symbol carries
its game's tag (`ds1_fn_...`, `ds2_drv01_...`), each game is described by
a `GameDesc` (entry point, dispatch table, drivers, whether it has a CD) and
CMake writes the table of the games it found lifts for. The program
recognises a game folder by the size of its `DSUN.EXE`, finds `game/ds1`
and `game/ds2` on its own, and asks with a message box when both are
there. The Windows zip now carries both memory images.

**The character transfer** (Phase 7's party transfer) is the third program
built in: SSI's `CHARTRAN.EXE` from Wake of the Ravager's folder,
unpacked from LZEXE (`tools/unlzexe.py`), translated like the games (303
functions; plain program, no overlays) and started with `--transfer`, or
from the message box when both games are found. It runs in text mode,
which the runtime now draws (80x25 from B800:0000, Spleen's 8x16 font,
the BIOS cursor), with the BIOS character services and DOS console input
and output answered, and both game folders mounted as the `C:\DSUN` and
`C:\RAVAGER` it expects. The arena party goes into the sequel's roster
with the same bytes DOSBox produces (Checks above). What it does not
cover: a party with the Obsidian Edition's own items (the utility is the
original's).

## Shattered Lands with the Obsidian Edition mod

`tools/build_mod.sh` builds the mod's patched game (`DSUNLOG.EXE`) and its
resident helper (`DSCLOG.EXE`) into `build/ds1o`, an entry of the one
`dsun` beside the plain game (tag `ds1o`), run with `--mod
<mod>/obsidian-edition`, or chosen from the box of buttons when the
program finds the mod's folder in or beside its own (docs/DESIGN.md, "The
mod"). The helper loads
and stays resident, hooks DOS, the keyboard and the mouse, and answers the
patched game's interrupts; the game boots with the mod's data files
through its DOS hook, plays its intro, shows the menu, and START GAME
reaches the arena, where the scripted fight plays out and the party walks
in afterwards (the plain build's `walk` script). The converge loop finds
no missing functions over that 150-second run.

What it took is in the design notes: the frames of the mod's interrupts
carry the real return address and the code after each interrupt follows
where the handler sent the game; the helper's segment-table move is done
to the overlays at build time; its argument-byte calls and its stack-built
far jumps and returns back into the game are recognised; its near calls
check where the callee came back to, as one routine pops its return
address and jumps back through it later. Most of the time went on six ways
the frame's or a return address could be off, each of which sent the game
into the wrong code with a stack that no longer matched.

The mod's Loader reads this program: with the change made for it (the
mod repository's pull request 78, merged into its main branch after
2.12.3) it
finds the memory by the mark at F000:FFC0, attaches to the helper's ring,
and its dice log prints what the helper records: attached to a headless
run during the arena fight (`python3 -m dsloader dicelog --pid $(pgrep -x
dsun)`), it printed the announcer's lines, the party's kit lines, and the
fight's saving throws, damage and hit points as they happened.

The creation screen works in this build too (the mod's STORE and RECALL
probe stands in for the `mov cx` that sizes the click routine's switch; the
finder now reads it from the bytes the INT replaced). The walk and the
creation scripts run with no misses.

The mod's releases 2.6.0, 2.12.1 and 2.12.2 (84, 189 and then more commits past the
version first built here) build and run the same way: `tools/helper_symbols.py`
reads where each helper keeps the routines the builder must know about from
its source, so the moved code needs no table change. 2.12.1 keeps its big
buffers in the HMA through XMS, which the runtime now grants, and intercepts
the C library's heap calls; its 33 KB overlay-buffer reserve is refused
here, as there is no room for it above the overlays, and the helper falls
back to the game's heap as before (the runtime's DOS gives the game 608 KB,
more than DOSBox does, so nothing is lost). Its scene-player check turned
up a runtime fault: a loop closed through an interrupt whose handler keeps
interrupts off never let the timer through, and the screen stayed black;
pending interrupts are now delivered as soon as a handler's iret has them
on again. The 2.12.1 Loader attaches to the running program and reads the
whole fight, with the same dice as DOSBox rolls for the same clock. The
finder now follows the jumps the mod's INTs stand in for (`or ax,ax / jnz`
sites), whose targets its handlers reach by moving the return address.

The helper gets both its upper memory blocks (the ring below the BIOS area,
the panel in the HMA), so the combat-log panel can be drawn once the Loader
asks for it.

The Loader starts this program instead of DOSBox when it finds it, unzipped
into or beside the mod's folder, or once told where it is (`dsloader
launch --recompiled <path to dsun>`; both in the mod's main branch
since pull request 78): `launch`, `play` and the window's "Start the game"
run it with the game's folder and the mod's `dos` folder, and attach as
they do to DOSBox. The program expects its memory image at `build/ds1o`
beside itself, as the zip lays it out. The program started on its own
picks the mod's build when its `--cd` folder holds `DSUNLOG.EXE` (the
Loader's command line), with `--mod`, or from the choice box.

Seen working through the Loader's own window, started by `dsloader launch`
with the program (under a virtual display, driven by xdotool): the Loader
attaches to the program's memory, its party panel shows the characters,
its dice log fills with the arena fight's rolls, and L on the map opens
the mod's combat log in the game, drawn by the helper, and L again hides
it. That session also caught a mouse fault: a click whose press and
release fell between two polls of the mouse driver was lost; button
changes are queued now.

Every feature of the Loader, tried against the program the same way
(the change for it, then on 2.12.1): its unit tests, 1,272 of them, pass
under both Pythons here (the helper's emulated tests under the one with
Unicorn, the window's under a display); two that read the machine's own
settings are pinned to their own now. In the window: Characters, All
fields, Spells, Dialogue (the Announcer's lines captured from the game),
Dice log with details and text size, Memory tools (locate by name, record
bytes), Options, Freeze report (a zip with the memory image and the
report, in crash-logs), Reconnect. On the command line against the live
process: processes, find-text, dump, search and next (a value search
narrowed twice), dicelog; and save (a save file's party) and checks
(the scripts' skill checks) on their own. In the game: the combat log
on L. When the game is killed under the Loader it writes its crash
report, as it would for DOSBox closed from outside.

**A fault found by the feature tests, now fixed:** the helper is loaded at
B000 and, at 50-60 KB, spans B8000, the colour text screen, which the
text-mode support (the transfer utility's) cleared at start-up: that wiped
the helper's table of the data files it swaps for the mod's copies, so
every mod run before 29 October ran on the game's own GPLDATA, SEGOBJEX
and RESOURCE files, without the mod's icons, scripts, new people and
items, and the Loader never dressed the party's figures. With a resident
helper the text screen is now a buffer of the runtime's own. After the
fix the helper opens its copies (the log shows `D:\SEGOBJEX.GFF`), the
party's figures carry their gear (Gerakis's long sword at the belt, the
gythka over the shoulder, on the map, in fights and in the screens'
portraits), and the mod's game still converges clean on the arena
script. What was verified before the fix (the window, the dice log, the
combat log, the screens' numbers) did not depend on the copies.

The mod's features in the game itself, through the Loader, at the arena:
the names over the figures (Fireball and Fear float over their casters in
the scripted fight, with the mod's monster boxes), View Character with
the five saves, MOVE and THAC0, the inventory screen with THAC0, the
saves, REAC, DEF and each weapon's THAC0 (the Loader's numbers; the
game's own come back without it, as the mod says), the USE screen's
SPELLS LEFT line on the preserver's list and none on the psionic lists,
and the Effects screen's kit and weapon-spec lines (WILD FIGHTING,
SPECIALIZED IN LONG SWORD, GYTHKA; KIT: ARCANIST), and, after the fix
above, what the party wears drawn on their figures. Not reachable at the
arena, so not tried: the Look box (the party's first fight is later), a
charged item's box and a scroll (the party has none yet), the manual
check (the sewers), and the rule changes that show only in play.

The creation screen's features, through the Loader (29 October): the
screen opens from the roster's NEW with the mod's SUM line; the die
rerolls, one roll a click, and the dice log shows each score as "best of
four 4d4 (...) +4", the prime requisite raised, the six scores' sum and
the hit points and PSP; STORE keeps a roll and RECALL brings it back
after a reroll (the log shows the scores going back, the HP and PSP
with them); KITS opens the class's kit page (NO KIT, MYRMIDON, SENTINEL,
RAVAGER for a fighter); DONE opens the mod's PICK A WEAPON SPECIALTY
window, and the character made starts with the fuller gear (the log:
"starts with more gear: Sling"), which the Loader's Characters tab lists
with THAC0 by weapon, saves, move, attacks and the gear worn. The
class list works as in DOSBox: a human's one class is clicked off before
another is clicked on (checked against DOSBox 0.74 with the same clicks);
a gladiator's DONE then offers two weapon specialties. The kit rows did
not take a click here, nor in DOSBox with the Loader's dice log attached,
with the same clicks: whatever that is, it is not this program's.

The mod's 2.12.3 (its main branch, with the Loader's support for this
program merged in) builds and runs the same way; its helper moved the
overlays, so the addresses noted above the video memory are dropped with
the misses there and found again (build_mod.sh). Its 1,289 unit tests pass
under both Pythons here.

**A second fault found by these tests, now fixed:** RECALL ended the
program with "Stack overflow!". The helper restores the stored roll and
then jumps far into the middle of the die routine, with a frame it built
itself, to have the game show the hit points, PSP, AC and damage as
after a roll. A lifted function could only be entered at its start, so
the jump was left for the resume block of the click routine, which could
not continue there either, and the game went on with the helper's frame
still on the stack. Now a resume block that cannot continue notes the
address (`inside.txt` beside `misses.txt`, with the lifted functions on
the way there), and the lifter gives such an address an entry of its own
(`recomp_enter_ip`, a switch at the top of the function's body); an
address a caller on the way owns is left to that caller's resume block.

**A third fault, found against DOSBox and fixed:** after the arena bout
the party stayed one figure, where DOSBox with the mod shows all four at
the gate. The helper's SPREAD_GATHER knows a fight's end by the return
address in the gather routine's caller's frame, and lifted calls push a
stand-in offset there. The two call sites it reads (from the helper's
source, GATHER_FROM_FIGHT and its segment) now push their real return
address, which the runtime's dispatch takes as a return to the C caller
(`real_returns` in the layout). Watching guest bytes as they change
(`DS_PEEK=<lin>:<bytes>,...`) is what showed the flag never set.

In play, after the arena: the party stands at the gate spread out, four
figures (the mod's whole party in view), dressed and with shadows, and
walks together; View Character shows the mod's coloured multi-class
lines (Fighter/Druid/Psionic 2/2/2); a click on the templar at the
balcony gets the game's "Your attack is blocked by a magical ward";
the save window has the Loader's PAGE 1 to PAGE 4 buttons, PgDn and
PgUp turn its pages and the page shown is greyed; the inventory shows
each member's weapons with the mod's lines (the thri-kreen's chatkcha
with its three damage lines); the Effects screen shows the kit and
weapon-spec lines.

Later the same night, further: the party's first real fight (walked south
in the arena to the Monster Trainer's lines), through the Loader: the
mod's Tab chooses an enemy ("Chosen with Tab: Slig (18 HP) - Enter
attacks" in the dice log, then the Screamer Beetle), Enter attacks, the
game's end-of-move menu follows, several rounds with no miss; every screen
(V, I, U with the mod's PSIONICS and KINETICS tabs, E, M, O) opens and
closes; a save made from the EXIT menu (the game then exits, as it does)
is listed under its name in the mod's LOAD window and loads, the party
spread at the gate; the LOAD button looks greyed with the row chosen in
DOSBox too, and Enter loads. The Windows build was run under Wine 9 with
the mod: the picture fills the window, and the pointer sits under the
host's at the default size, after a resize to 480x360 and after one to
1600x978. docs/TEST-SESSION.md is the order to try things in on Windows.
The mod's branch moved to its 2.13 helper (and again, within the week); the
program follows it with `tools/build_mod.sh`, and what that took (6 November):

- **The middle mouse button never reached the game**: every button but the
  left had been passed as the right one, so the mod's map drag did nothing
  on the program. Fixed (runtime/host.c, bios.c; the input script has
  `mdrag=` for it).
- **RECALL with the 2.13 helper** ended in "Stack overflow!": the helper now
  reaches the die routine's tail through a frame the overlay manager may
  rewrite, and the tail's entry (RS_TAIL) had been noted by hand for the
  2.12 layout. build_image.py now reads RS_TAIL from the helper's source
  into the layout (`interior_entries`), and the lifter makes the helper's
  own `push cs / push word .label` continuations entries up front, so a new
  helper release needs fewer convergence runs (the pens path still found
  two more; `inside.txt` and `misses.txt` carry the rest).
- **A helper-match check at start**: the mod's DSCLOG.EXE is compared with
  the helper in the image; a different release is said plainly (a box and
  the log) instead of ending in missing code later.
- **The mod's build is in the regression suite**: `game = "ds1o"` cases run
  it with `$DS_MOD`; `mod-recall` (STORE, reroll, RECALL) and `mod-spread`
  (the party in view at the gate after the bout, then the middle-button
  drag) guard this week's faults. "Stack overflow" and a helper mismatch
  count as failures.
- The one-off hit-point drop seen on K'ratchek after a readied-spell click
  (1 November) did not come back: the same steps headless from the same
  save, with the dice log attached, change nothing. Kept on the watch list.

The mod released 2.17.0 and 2.17.1 on 11 November (psionic powers picked at
creation, the manual in the zip, Kurzak's doorway); the program was lifted
against 2.17.1's helper on 16 November (`entries/ds1o-11675dcf`), and what
that took:

- **The creation screen's die routine returned to nowhere**: the mod's
  least-scores patch (dos/least_scores.asm, in the game's own overlay code)
  learns where it runs with `call .here / .here: pop si`, and the lifter
  made the call a C call: the routine's tail ran twice and popped the
  caller's frame with it, so every convergence run died at second 55 with
  the stack ten bytes high. A call to the next instruction now pushes its
  address and goes on (tools/lift.py).
- **The helper's rules were off**: its rule switches live in its header,
  written by the mod's Loader when it attaches, so a headless run had none
  of them and DONE went straight to the roster, past 2.17's weapon window
  and psionic picks, with no way to reach that code. `DS_RULES=<hex>`
  (runtime/main.c) writes them as the Loader does, finding the header by
  its signature; the convergence and the suite set the Loader's defaults
  (`game.rules_from_settings`).
- **DONE's grants were taken for START GAME's**: the grant handler tells
  the two apart by the return address under its interrupt frame, where
  the lifted game had its stand-in, so every new character got the game's
  own powers and never its picks. DONE's calls to the grant routines now
  push the real address (build_image.py, `real_returns`, from
  `PSI_FROM_DONE` and `CR_FROM_DONE` in the helper's source).
- **The interior-entry switch** was written into the middle of a `goto` to
  a secondary entry when a helper function had both (a compile error on
  one relift). On its own line now.
- **Convergence, in parallel**: 2.17.1's helper needed about 190 entries
  (2.16's, seven): tools/converge_mod.sh runs four scripts side by side on
  their own copies of the game (RECALL, DONE with the weapon window and the
  four picks, the arena's start, the pens' USE screen) and keeps every
  helper-segment address a run reports until its stack goes, instead of
  one run after another keeping the first; a round takes four minutes and
  finds up to a dozen. The shared VEC_CR_SPELLS sites (the INT followed by
  the site's number, reached through `rl_sites`'s pushed address and
  `ret 2`) are why there are so many: each handler returns to the game
  through the dispatcher, and each is an entry.
- The suite's fourteen cases pass on the new build (the mod's three with
  2.17.1 and the rules on); the new `mod-done` covers DONE on the creation
  screen: PICK A WEAPON SPECIALTY, PICK A PSIONIC POWER with its discipline
  button and the list closing up after each of four picks, the roster.
- A fresh container's set-up: innoextract does not place GOG's starting
  saves (`__support/save`), without which the game quits at START GAME and
  the transfer utility finds no roster; tools/build_all.sh copies them.

Still untried: the Look box on a monster (the right-clicks missed them),
talking to the new people (Kalzith), a shop, a charged item, a scroll,
thief skills in play.

The mod released 2.18.0 (the kits rebalanced) and 2.19.0 to 2.19.2 (the
chance to hit, the squares in reach, quick saves and autosaves, the
journal); the program was lifted against 2.19.2's helper on 20 November
(`entries/ds1o-9c71bfc7`, the same helper as the mod's branch has now), and
what that took:

- **The rules never reached the helper**: its header's signature is
  `DSCLOGve` from 2.18 (`DSCLOGva` to 2.17; the last letter is the header's
  version), so `DS_RULES` found no header, said so, and every run went with
  the rules off. It now takes `DSCLOGv` and any version letter, as the
  Loader's dicelog.py does; the rule words are still at +170 and +270.
- **Convergence**: 157 helper entries (2.17.1's, 161), about forty rounds
  in all. The four scripts were not enough: the suite's `mod-spread`
  hung on the rampager's turn in the scripted bout (no miss logged, an entry
  in the middle of a function, then more), so tools/converge_mod.sh has a
  fifth run, the bout to its end (the suite case's own input).
- **Strays kept out**: a run gone astray once reported addresses in the
  video memory (ABxxx) and in the helper's header (B0154, B0172: its filter
  bytes and vector list, not code; the header runs to +1892). The script
  keeps only B0000-BFFFF now; the header's two were taken out by hand.
- Seven `UNHANDLED` instructions in the helper's segment (`into`, `jmp far
  si`, at B70F7 and BFA3E-BFA8A): data the finder reached through a call,
  never run by any of the five scripts or the suite.
- The suite's Shattered Lands and mod cases pass (intro, menu, start, walk,
  create, save1-write, save2-load, mt32-port, mod-recall, mod-spread,
  mod-done); the Wake of the Ravager and transfer cases were not run (the
  sequel was not built in that container, and nothing here touches it).

Not reached headless: the helper's code the Loader switches on through its
header rather than its rule words (the squares in reach, `squares_on` at
+1890; the figures' blending, `ghost_on` at +1828; the new members' gear,
`gear_due` at +1830). With the Loader attached that code runs, and any
entry it lacks is logged for the next build (misses.txt).

The program was lifted again on 28 November against the mod's
`obsidian-edition` branch (its helper `704822a3`, after the Ravager port's
#285 to #317 and the code audits), and what that took:

- **The helper's symbols had been wrong without a word since the code
  audit.** `tools/helper_symbols.py` read nasm's listing for its routines'
  places; the audit moved the shared routines into macros
  (`shared_routines.inc`), which a listing shows under `<1>` marks, so it
  found none, and the image builder fell back to helper 2.5.0's table. It
  now reads nasm's map file (`[map all]`), which gives every label's place
  in the file whatever section or macro it comes from.
- **The tails hold code**: TAIL_CALL and PL_CALL run routines in the
  helper's tail with CS the tail's segment; the layout now names every
  helper segment, and dispatch counts the whole helper as the helper's.
- **The intro stalled, black, for 40 seconds**, and the suite's three mod
  cases missed their screens. The mod's scene pointer (CINE_STEP, a site in
  the scene player's loop) now reaches its handler through a resume block,
  not an INT's return, and the handler runs with interrupts off, so every
  millisecond's poll found them off and the timer never fired. The
  runtime now delivers what is pending after helper code run from a resume
  block (`irq_if_on`, as after an INT's iret).
- **Convergence**: clean after nine rounds on the five scripts, five of them after the interrupt fix
  (`entries/ds1o-704822a3`).

**Into the sewers** (29 November, #27; the mod's play test,
`playtest/logs/2026-11-29-recompiled-sewers.md` there). From a save at the
slave pens' grate, with the Loader attached:

- **Loading stopped on three helper routines** no headless run reaches
  (`no function at B6BCD`, then BCBBE and BD4FE); three rounds of lifting
  cleared them (`entries/ds1o-5bed4834`).
- **Going down the grate hung on PLEASE WAIT**, with the mod or without.
  Leaving a region the game removes each map object, and for a party figure
  it first plays the figure's animation to its last frame: 8-byte frames
  from the animation's far pointer until one's third byte has bit 1 set.
  That pointer is null just then, so the frames are the interrupt table.
  Under DOS the walk ends at once (vector 8's segment); here every unused
  vector named F000 (low byte 00), and it never ended. Vectors 20h and up
  now name their stubs as F002:FDE0+V, the same bytes; the first 32 keep
  F000, which the Loader looks for to find the guest's memory.
- **Played on**, the program and DOSBox side by side: the sewers' first
  rooms, west to Mikquetzl's temple gate, the Tari guard and the Warren
  Chief, the same lines and the same pictures in both (after the palette
  fix above). The Loader's talk log missed some chosen replies here, which
  the game flashes for about 7 ms where DOSBox takes 27 to 40: the Loader
  now notes each one as it is flashed (the mod's pull request 390).

**The cahulaks' tangle** (29 November, #31). In a fight the program quit
with "Stack overflow!" at the cahulaks' tangle. The helper's REC_FRAME
pops its caller's return address and comes back by `jmp dx`; lifted, the
jump dispatched to an address no function starts at and left CS:IP as the
last callee had them, so the caller took it for a return elsewhere. A
helper's jump through a register now sets CS:IP to its target before the
dispatch, as a `ret` would leave them (`tools/lift.py`), and the caller's
check finds its own way back. The lists of the helper it was found on are
saved (`entries/ds1o-c195dd63`).

## Wake of the Ravager with the Obsidian Edition mod

`tools/build_mod.sh <mod> ravager` builds the mod's sequel, `DSUNLOG2.EXE`
and its helper `DSCLOG2.EXE`, into `build/ds2o` (docs/DESIGN.md, "Wake of
the Ravager with the mod"). It plays from the title through START GAME's
narrated cinematic to the first scene in Tyr, with the mod's Shattered
Lands portraits in the talk box (the suite's `wotr-mod-start`). The convergence
(`tools/converge_mod.sh <mod> ravager`, two scripts) is clean
(`entries/ds2o-2e4c72b4`, 757 entries with the helper's 739 seeded
routines; four rounds on the helper of the same day). What it took, beyond the design's list:

- **Three sites step past a whole far call.** The first convergence hung
  66 seconds into START GAME, the game sent back to 2D24Ch, which the
  lifted code had decoded as the middle of an instruction: FIG_KEEP's
  site there covers the first 3 bytes of a `call far` and returns past
  the segment left after it. The image builder now decodes the
  instruction a site cut and steps over all of it (`cut_skip`); PACE_PASS
  and PACE_DRAW are the same shape. AMMO_OKAY's three sites (the last
  arrow's fix, DSCLOG2 of 28 November) are not: INT, number and two NOPs
  over a 5-byte compare, the patch going on to change the jump after it.
  Counted as a cut there, the game came back to the NOPs, the middle of
  an instruction as lifted, and the first fight stalled on a thug's turn
  (the resume nesting deeper on every pass). A site is a cut now only when
  the instruction under the INT and its number runs past the patch's bytes.
- **The inventory's six ability scores were blank** (STR to CHR, in both
  ds2 and ds2o; everything else on the screen right). The game's printf
  (1403:612Ch) reaches its `%d` and `%s` handlers through a table,
  `repne scasb` over the format letters and then `call [di+61B8h]`, which
  the finder did not follow: the handlers had no function, and the call
  went nowhere. The finder now reads such a table (a `call [di+X]` with a
  `mov cx,N` and a `repne` before it: N words at X), which gives ds2 and
  ds2o ten functions, ds1 and ds1o nine; nothing else changed.
- **Whirlwind cast and did nothing** (29 November; DOSBox: 2d8 to each
  creature in the funnel, saves, "swept off its feet"). DSCLOG2's WW_SETUP
  rewrites the game at start-up to point at its own copy of the areas'
  table: 7 `mov ax, <segment>` in the resident code and the overlays'
  selector 3D0h in the segment table. The lifter baked the 7 immediates
  into the C, and the image builder baked the selector into the 63 overlay
  words fixed up from it, so the game never saw the copy. The helper's
  table (`ww_refs`, read through `tools/helper_symbols.py`'s CODE_REFS) now
  goes into the layout: `smc_words`, code words the lifted code reads from
  memory (lift16's `smc_imm`), and `smc_reads`, overlay words refreshed
  from the segment table's word before the instruction reads them, as the
  overlay manager would have fixed them up after WW_SETUP. Whirlwind then
  logged the same lines as in DOSBox and drew its funnel.
- **The same blind spot in Shattered Lands** (29 November): DSCLOG's SEG_MOVE moves
  the segments of selectors 3A8h (the spells' ground pictures, with the mod's
  new entries for Blade Barrier, Wall of Thorns, Fire Seeds and Whirlwind),
  3B8h and 3C0h into its own memory and rewrites their segment-table words.
  3B8h and 3C0h were known to the image builder; 3A8h was not, so 109 overlay
  words still pointed at the old copy (a diff of the running program's segment
  table against image.bin found it). The image builder now takes every
  `SEL_<name> equ` the helper's source names (`helper_symbols.moved_selectors`)
  and reads those overlay words from the segment table at run time, as for
  WW_SETUP. Whirlwind cast in the fountain fight then logged its damage,
  saves and sweeps and drew its funnel. Both mod builds' entry lists were
  saved for the helpers of the 29th (DSCLOG's TAIL_GO and TAIL_CALL ways back
  at `.back`, its FAR_GAME returns and WORN_ALL's `.item` visit added).
- The Loader (mod PR, `dsloader/launch.py`) starts the sequel on this
  program when it has `build/ds2o`, after preparing the sequel's files
  and widening its sheets as for DOSBox; DOSBox-X chosen in its settings
  still wins.

Compared with DOSBox (the mod's playtest kit, `playtest/ravload_recomp.sh`
beside `ravload.sh`; 28 November, after both fixes above): a DOSBox save
loads here and the reverse, each autosave after a fight loading in the
other program with the same inventory; the inventory screen value for
value with the Loader attached (its AGE, AC and damage lines are the
Loader's, so they show only with the dice log running); the walk to
Tyr's thieves, stopping at the same places; the thieves' fight under
Computer Control to its end, its kills, XP and autosave; a level up (a
test edit put Ar'Anda's preserver level one back), the same "gains a
level" box, CHOOSE A SPELL window and spells offered, the same spell
learnt and the same HP gain.

The dice log, compared with DOSBox's (28 November, after the real return
addresses at the call sites the helper reads, docs/DESIGN.md): the
thieves' fight here logs the round's initiative with its tie-breaks,
whose turn it is, each attack with its d20, THAC0 and modifiers, the
damage dice, the level up's hit-point roll and the fight's summary, the
same kinds of line as DOSBox's run of the same fight (the rolls
themselves differ from run to run in both). Shattered Lands' fountain
ambush (the playtest kit's `fountain-user`, `fightout.sh`) the same,
the mod's Tab line included (the Tab target comes from the Loader, so
the helper's code for it runs only with the Loader attached and
`converge_mod.sh`'s runs never reach it: its misses came from attached
plays, a manual dsun run appending them to the build's lists). The Loader's note "upper memory had no
room for the game's overlay buffer" showed here and not in DOSBox, but
was wrong here: the overlay manager's init, which asks for that buffer,
is answered natively (`NATIVE` in `tools/lift.py`), so the game takes no
buffer at all and its heap is the same as under DOSBox, block for block;
the mod's Loader leaves the note out on this program (the mod's #533,
1 December). What did leave Shattered Lands with the mod less memory
here was the program's load segment, 0800h, and the overlay modules the
helper's upper memory leaves no room for, moved below the video memory
(9872h): the dice log's "Memory is in pieces" showed from the arena on
(1 December: 44 KB spare with the map open, the largest piece 45,824
bytes). Since 1 December the PSP is at 0090h (below DOSBox's 0192h) and
the modules below the video memory are only the room missing (9973h):
65,040 bytes free in one piece with the map open at the slave pens.

Lifted again the same evening against the mod's helpers after its #338 and
DSCLOG2's FAR_NEAR fix (`entries/ds1o-f5ac075c`, `entries/ds2o-d4476dff`),
with two faults fixed: the sequel's clock stood still (the AIL timer routine
at 40A39h that chains to the BIOS's INT 8 runs on a stack in its own code
segment, and `note_miss` dropped any address in the stack's segment as code
built on the stack; now only when SS is the data segment), so the mod's M map
never closed; and the helper's ways back after a near CALL to a routine that
leaves by a pushed address (TAIL_CALL, TAIL_GO) are resume blocks, not
functions (lifted as functions, the fountain fight went astray at its start).

Lifted again on 29 November against the sequel's helper with Shattered
Lands' brief message box and the save pages (the mod's pull requests 372
and 374; `entries/ds2o-ce01bc40`): a notice's wait 0.04 s, the options'
MESSAGE DELAY slider adding its time, Space and a click closing it at
once. The LOAD SAVED GAME window's page buttons crashed the program at
first (a popped way back no convergence run reached); the mod's pull
request 377 returns with plain RETs, and `converge_mod.sh`'s Ravager runs
now open the window, turn its pages and close it (#26,
`entries/ds2o-7c659eb7`).

Not seen yet: the creation screen (the CREATE script finds no miss, but
nobody has looked at its pictures), the mod's sequel screens (quest list,
map controls) on this program.

## Wake of the Ravager (GOG 1.1, DSUN.EXE 634,416 bytes)

The same pipeline, pointed at `game/ds2` with `--args "-W0 -L"` and the CD
folder from `tools/cd_extract.py` on `D:`. 49 overlay modules, ~2,540
functions, 16 Miles drivers. It plays: SSI logo, title, the opening
cinematic from `1.FLI`, the main menu, START GAME, the narrated cinematic,
and the first scene in Tyr with its opening conversation, the speech
streaming through the Sound Blaster. Holding Shift skips the intro (the
game polls the BIOS shift state), so the menu is reachable in 8 seconds.
Its music is CD audio: `runtime/cd.c` answers MSCDEX's device requests
(table of contents from the lengths of GOG's `MUSIC/TrackNN.ogg`, PLAY,
STOP, RESUME, Q-channel position) and decodes the track being played
with stb_vorbis into the mix. A recording of the title screen matches
the decoded track 37 sample for sample (correlation 0.99).

![title](img/wotr-title.png) ![intro](img/wotr-intro.png)
![menu](img/wotr-menu.png) ![Tyr](img/wotr-tyr.png)

What it needed beyond Shattered Lands:

- Its `int86x` builds its interrupt stub on the stack in more shapes
  (`push bp / int / pop bp / retf`, `mov bp,[bp+d8] / int / retf n`);
  dispatch recognises all of them and no longer records stack addresses
  as missing functions.
- Its timer and keyboard handlers (installed through registers, not
  immediates) and a few pointer-called helpers were only found by the
  run-time miss list; four converge rounds in all.
- The BIOS keyboard handler keeps the shift state at 0040:0017.
- Its own `_INIT_` table, GPL handler table (DGROUP:30A) and overlay
  manager addresses in `tools/find_funcs.py` and `tools/lift.py`.

Two regression cases: `wotr-intro` (logo, title, cinematic, menu) and
`wotr-start` (Shift, START GAME, Tyr).

Not yet: play beyond the first conversation; the save-game folder (it writes `darkrun.gff` and reads
`CHARSAVE.GFF` in the game folder, as DOS did).
