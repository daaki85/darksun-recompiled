# How it works

```text
your GOG copy ──> builder ──> game module ──> runtime ──> window and sound
 (DSUN.EXE)      (builder/)   (game.dll,      (dsun)
                               game.so)         ^  ^
your GOG copy's data files ─────────────────────┘  │
the mod's Loader (optional) ───────────────────────┘
```

In words: the builder reads `DSUN.EXE` from the player's own copy, translates it to C and compiles it into a game module. The
runtime, `dsun`, loads that module and stands in for DOS and the PC's hardware around it: files, screen, mouse, timer and sound. It reads the game's
data files from the same copy as the game asks for them. With the Obsidian Edition, the mod's Loader runs beside it. It prepares the patched
`DSUN.EXE` that the builder reads, starts the program, and shows the dice log. Nothing made from a game leaves the player's computer.

## The pipeline

1. **`tools/build_image.py`** builds the guest's memory as DOS would leave it
   at the program's first instruction. The layout: DOS's Program Segment Prefix
   (PSP; not the psionic strength points of the player's glossary) at segment
   0090, low, as DOS puts a program (DOSBox has it at 0192); the resident image at
   00A0 with its 4,853 MZ relocations applied; and **every overlay module loaded
   at once**, from C000 up (52 modules, 247 KB, ending at FDE3). For each module
   it does what Borland's overlay manager (VROOMM) does when it loads one: copy the code, apply the module's relocation table (segment-table byte
   offsets replaced by the segments they name), and rewrite each of its entry
   stubs from `INT 3Fh` to `JMP FAR entry:segment`. From then on an overlay
   call is a far call to a stub that jumps into code that never moves, and the
   overlay manager is never entered for it. The format is the one OpenDS
   documents (`docs/overlay-formats.md` there).

   The overlays go above the video memory because DOS never hands that out,
   so they cost the game no conventional memory. That is free because the
   game is given XMS and no EMS (whose page frame would sit there), the
   configuration the Obsidian Edition's launcher already uses.

   **At run time the overlays' code leaves the first megabyte** (`runtime/code_names.c`).
   Each module gets a segment name of its own (F010h-F06Fh, which stand for
   no memory) and its bytes are copied past the XMS pool (`DS_CODE_SHADOW`); the translated code's
   address helpers (`DS_LIN`, `SEG_OFF`) map a name to that copy and every other segment to
   `(seg << 4) + off`. The lifter writes the names into the code (`SEG_xxxx` in the C, the
   stubs' far jumps and the modules' descriptors through `GameDesc.code_refs`), so `push cs` and
   the overlay manager's tables carry them; dispatch keys stay the image's linear addresses
   (`code_key`), so the entry lists don't change. The modules' old place is memory again: an
   address there reached by a plain segment gets a key no function has (a sound driver loaded at
   C9F0h is the driver's, not the module that sat there), the modules that sat below the video
   memory give the game back the top of conventional memory (its PSP's top is A000h again), and
   upper memory from the helper's end (or C000h) to F000h is free. The helper takes its blocks
   there first; Borland's farmalloc, farfree and farrealloc are hooked at their entry
   (`recomp_far_heap`) and serve every block of 2 KB or more from what is left, with a Borland
   block's header (its paragraphs at seg:0, the pointer at seg:4) so the game's guard-byte wrapper
   works unchanged. Smaller blocks, and big ones once upper memory is full, go to Borland's heap,
   and so does an upper block that farrealloc must grow when no piece up there is big enough
   (that one call is left to the game's own farrealloc, which asks the hooked farmalloc and farfree).
   `DS_FAR_HEAP=0` turns the hook off; `DS_HEAP_TRACE=1` logs each block. F000h up stays free for
   the BIOS's stubs and the Loader's fake tables. With the mod, at the arena gate (the mod-spread
   replay) Shattered Lands has 203,488 B free, and Wake of the Ravager at Tyr
   (wotr-mod-start) 306,640 B; DOSBox gives them 96,960 and 69,312 with a map open.

2. **`tools/find_funcs.py`** finds the functions: recursive descent from the
   entry point, every overlay entry, Borland's `_INIT_` table, every call
   target, every `push bp / mov bp, sp`, and the addresses earlier runs
   reported as misses. Code segments are exact, from the Borland segment table
   in the EXE, so every function knows its CS. Jump tables (Borland's switch)
   are followed, and so is a table of handlers picked by a scan (`mov cx,N`,
   `repne scasb` over N letters, `call [di+X]`: the printf's format letters,
   whose `%d` handler the inventory's scores go through).

3. **`tools/lift.py`** translates each function to C with pcrecomp's lift16.
   Each function is decoded against its code segment's base, so instruction
   addresses are IPs and near branches wrap at 64 KB as on the CPU. A far call
   to an overlay stub calls the stub's target directly.

   With `OPENDS=<a checkout of OpenDS>` (or by hand: `python3 tools/syms.py build/ds1
   game/ds1/DSUN.EXE <opends>/tools/ovr-map/syms/ds1.toml`), `tools/syms.py` turns OpenDS's curated
   function catalog into `build/<game>/symbols.json`, and the lifter puts each name, with its
   confidence, in a comment above the function's C. The functions keep their address names. The
   catalog's resident rows are file offsets and its overlay rows (module, offset), as `build_image.py`
   lays them out; `syms.py` checks every row against the image and says which ones do not start at a
   function.

4. **`runtime/`** is the PC the C runs on:
   - `bios.c`: the interrupt vector table, BIOS services, PIC and PIT, port
     I/O, the mouse driver (INT 33h) and an XMS driver (16 MB). Every vector
     starts out pointing at a native handler; when the game installs its own,
     interrupts through that vector run the game's code with a real
     FLAGS/CS/IP frame, and its `call far [old]` reaches the native one.
   - `dos.c`: INT 21h, files in the game folder (case-insensitive), memory as
     real MCB chains.
   - `vga.c`: a VGA at register level: the four planes, write modes, latches,
     Map Mask and CRTC start address that Mode X uses, the DAC, and a 70 Hz
     retrace (one that passes while the program works between two of the game's reads
     is shown at the next read, so a wait of 15 retraces takes 0.2 s: `vga_was_away`).
   - `host.c`: SDL2 window, keyboard and mouse, scripted input for headless
     runs; the game runs on its own thread with a 256 MB stack.
   - `dispatch.c`: calls through addresses known only at run time, by linear
     address; misses are written out for the next build.

### Both games in one program

`tools/lift.py` names every function with its game's tag (`ds1_fn_00A00`)
and ends `recomp_dispatch.c` with a `GameDesc`: title, EXE name and size,
load segment, entry point, stack, the dispatch table, the drivers
(`lift_drivers.py` writes `drv_table.c` with `ds1_drivers`), and whether
the game has a CD. CMake collects every `build/<tag>/gen` it finds
(`GAME_BUILDS`) and writes `games.c` with the table of them; the runtime
only ever looks at `g_game`. A game folder is recognized by the size of its
`DSUN.EXE`, so `--game` is all that names a game. Without it the program
looks in the places that [PLAYING.md](PLAYING.md#where-it-looks-for-the-games) lists and opens
the start-up picker (`runtime/picker.c`). Every message to the player is drawn in the
picker's look too (`tell_player` in `build.c`: a gold title, short lines, OK and, with a log, Show
the log); SDL's plain box is kept only for when no window of our own can be made.

### Built on the player's machine: the games as modules

A release carries none of the games: the translated code is SSI's program in another form, so it is
made on the player's machine from their copy, as the mod's Loader patches the player's files.
The release's `dsun.exe` is built with no game linked in (`GAME_BUILDS=none`); beside it,
`builder/` holds `tools/build_game.py` with the tools it runs (a small copy of this repository's
layout: `tools/`, `runtime/`'s headers, pcrecomp's decoder and lifter, `entries/`), GCC and TinyCC
on both systems, NASM, and a trimmed Python 3 (python-build-standalone; it
runs `build_game.py` with `-E -s`, and keeps Tcl/Tk for the mod's Loader; `runtime/build.c` takes `$PYTHON` if set, else the
release's own Python, else `python3` on the PATH). `tools/setup_builder_tools.sh` and
`tools/setup_builder_tools_linux.sh` make or fetch the builder's tools, CI's `gcc-pack` and
`gcc-pack-linux` jobs cut MSYS2's MinGW-w64 GCC and Ubuntu 22.04's GCC down to what a module's
compile reads (`tools/pack_gcc.sh`, `tools/pack_gcc_linux.sh`; the Linux copy's `bin/gcc` wrapper
points it at its own headers, start files and C library wherever the release is unpacked, and its
needed shared libraries stay in the bundle), `tools/package_release.sh` packs the Windows zip and
`tools/package_linux.sh` the Linux tarball and AppImage (the same folder with `AppRun`, a desktop
entry and an icon), refusing to pack anything made from a game, and `tools/check_release.py`
refuses the finished archive if it holds any.

`build_game.py <tag> --game <folder> --out build/<tag>` does for one game what
`tools/build_all.sh` and `tools/build_mod.sh` do (the image, the kept entry-point lists, the
finder, the lifter, the drivers; for the mod's builds, the plain game's lists moved to the mod's
places and the helper's routines read with NASM), so its `gen/` and `image.bin` are byte for byte
a developer's, and then compiles `gen/` with `runtime/module_stubs.c` into a module,
`build/<tag>/game.dll` (`game.so`). With GCC (`-O1` less three passes that cost much and gain nothing measurable, and told to keep its memory small, `FASTER`;
as many files at once as the cores, 16 at most, and 80% of the free memory hold, each file's need by its size and
reckoned again as each file ends; a file that fails beside others, or runs
past 30 minutes with others still compiling, is compiled again alone; a translated routine past 150,000
characters of C, `GIANT_FUNCTION`, at `-Og` in a copy of its file under `obj/`: a little over a minute and a half
for a build with the mod on four cores) the game runs faster than a developer's own build; with TinyCC (seconds) at about a third of GCC's speed,
so TinyCC is what the builder falls back on when GCC fails, or is not there (`--cc` picks one). The
translated code calls `runtime/module_fast.h`'s inline helpers for the memory, the stack and the
flags rather than `cpu.h`'s functions: written for a compiler that doesn't optimize (no branch for
a flag, one load or store for a word, the rare cases in `module_stubs.c`), and checked against
`cpu.h`'s on every 8- and 16-bit input and millions of 32-bit ones.
It writes `built-from.txt`: the builder's format and the sizes and CRC-32s of the files it read.
While it works it writes a progress line each second: started by the program (not headless) with
`--progress-pipe`, the builder prints the line on its output and the program draws it in its own
build window (`meter_open`, `meter_update` in `runtime/picker.c`; Escape or closing it hides the
window and the build goes on), and a failed build's last error goes into the program's message
**The build stopped**; run by hand in a terminal, it redraws the line at the terminal's foot and
the window's title. It also writes `progress.json` in the build folder every two seconds (the game, state, percent, step,
what it is doing, the time so far and left, its pid), which the mod's Loader reads for its status
line; a finished build keeps its steps' times in `build/step-times.json` for the next estimate.

A module can't link against the program on every system, so the program hands it a table when it
loads it (`runtime/dsmodule.h`, `runtime/modules.c`): the two dozen runtime functions the
translated code calls (the interrupts, the ports, dispatch, the memory hooks, the tick, `trace`)
and pointers to the three variables it reads (`g_drv_seg`, `g_recomp_tick_budget`,
`recomp_enter_ip`, which `runtime.h` turns into reads through those pointers under `DS_MODULE`).
The stubs in the module forward through the table; one X-macro list makes both sides. The module
checks the table's version and the sizes of `CPU` and `GameDesc`, and refuses another program's.

`main.c` (with `build.c`, which holds the modules' list and the builder, and `loader_start.c`, which hands the picker's Obsidian Edition to the mod's Loader) starts with the games linked in, adds the modules it finds in `build/<tag>` (beside the
program, or in the data folder; for a developer's program in the checkout's `build` too, but never in the folder it was
started from, which may be anybody's: a module is run as it is loaded) whose `built-from.txt` has the current format, and stands in for
the rest with what it knows of each (`KNOWN`: its tag, files and sizes), so the games are found as
before. When the chosen game is a stand-in, or a mod build whose helper or patched game is not the
one its `built-from.txt` names, it asks, runs the builder in a window of its own and waits, loads
the new module and goes on (`--build-only` stops there; the mod's Loader needs nothing more, since
it attaches whenever the game comes up; `--rebuild` builds again). A game linked in is never
rebuilt.

A mod release newer than the program has no lists of its own in `entries/`. Each saved mod list has
a `carry.txt` beside it (`tools/entries_carry.py`, written by `tools/entries.sh save`): its addresses
in the helper written as a label of nasm's map plus a count of instructions with a checksum of
them, the game's overlays as an offset in their module (the image builder fits the modules into what
memory the helper leaves, so each moves its own way), and the game's own code as it is. The builder reads every release's `carry.txt`
against the player's helper and keeps what still matches (`entries=carried`); on today's helpers
that held every routine a full convergence found. A run that still reaches a routine the build
missed adds it to `misses.txt`, and the next start, seeing more there than `built-from.txt`
counted (`misses=`), builds again with it (the lists of the same helper kept whole). With nothing
to carry (no nasm, no helper source) the builder warns, and the program shows **The game may stop partway**.

### Both games for the mod

The Obsidian Edition needs both games installed, whichever one is played (`main.c`, "the Obsidian Edition needs
both games"). Its Loader checks and asks (`dsloader/bothgames.py`); this program passes the folder it knows as
`DS_OTHER_GAME`, and the Loader passes back the one it has when it starts the game, which `dsun.ini` keeps. A copy
the program can't play counts too and is kept as `ds1files=` or `ds2files=`. Every folder found must hold DSUN.EXE,
RESOURCE.GFF and SEGOBJEX.GFF (Shattered Lands) or OBJEX.GFF (Wake of the Ravager), files with their names in any
case, and pictures listed in each archive: a program left behind when the rest was moved isn't the game, nor is a copy
that stopped (`runtime/game_files.c`, #387, #407, #418). When in doubt a copy counts. The Loader has the same rule, and both are tested on the cases in
`tests/unit/whole_copies.py` (the same file as the mod's `tests/whole_copies.py`). A start without the Loader
(`--mod`, or the picker when the Loader can't run) asks by itself (`ask_other_game`). A run with `--headless` is not
checked, nor is a game without the mod.

### RecompLauncher and the data folder

`recomplauncher.json` (at the top of both release archives) gives RecompLauncher the games' two
folder inputs, a tile for each game (the mod's two need both inputs), a setup step and the saves and log folders. The setup step is
`dsun --prepare --game-ds1=<folder> --game-ds2=<folder>` (the single-argument form is what a dropped input
leaves behind). Those two are `--game` with a check that the folder holds that game; a wrong one prints
RecompLauncher's `wrong-input <id> <reason>` line, so its setup opens that row again. `prepare_game` in `runtime/build.c` takes each `--game=<folder>`, checks
`game_built` and, when the module in `build/<tag>` is not current, runs the builder through
`build_module_impl` with a `BuildOutput` that turns the `--progress-pipe` lines (`NN% | step ...`)
into RecompLauncher's `progress 0.NN <text>` lines and sends the rest to standard error; a current
module prints `progress 1 Already built` without running the builder. `tools/build_game.py`
removes `built-from.txt` before it starts and writes it only when done, so a canceled build never
looks current. A build that fails or is stopped puts the one before it back (`keep_build`, `put_back`).

`--data <folder>` (or `RECOMPLAUNCHER_DATA`, which RecompLauncher sets; `--data` wins) moves
everything the program writes under that folder: `dsun.ini`, `build/` (`g_data`, `runtime/main.c`;
the builder folder stays beside the program), `cache/<tag>` for Wake of the Ravager's unpacked CD,
`dsun.log` on both systems and `saves/<game>`. `runtime/dos.c` keeps the saves overlay
(`dos_saves_dir`): the games' saves and rosters at C:'s root (`SAVE01.SAV` to `SAVE10.SAV`, the
mod's `SAVB`, `SAVC`, `SAVD` and `SAVQ` pages, `CHARSAVE.GFF`, `DARKSAVE.GFF`, `DARKRUN.GFF`)
resolve to the saves folder; a save only in the game folder is read there and written here, and a
search of C:\ lists both folders with the game folder's shadowed copies left out. The game folder's own
saves are never deleted or renamed: `<SAVE>.deleted` in the saves folder, holding that copy's size,
time and CRC-32, stands for its deletion (`gone_note`; the mod's `ownsaves.gone` reads it too), and another save
put there later is seen again. The party transfer maps both games' folders the same way (`dos_mount_saves`).
`saves_ready` (`main.c`) writes 1 MB there first and stops the start when it can't.

With a data folder or without, what a game writes in a save stays in memory (`OwnSave`) until the game closes the handle it wrote by. Then all of it
goes to a new file, which takes the save's place in one step, whoever else has the save open. If it can't, as on a full disk or for a read-only
save, the player is asked to try again (`g_save_refused`, `host.c`'s box), each time with the bytes in memory, also while the window is
being shut (`saves_first`). Before that the save's own list of pieces is read back (`reads_back`): after a save that failed, the games leave `DARKRUN.GFF`
open, never write its list, and then copy a file that can't be loaded over a good save, with no error (ElWardoLoco's find; the mod mends it in the game,
`save_always_closed`). The player keeps the older save unless they click *Save anyway*; with no box to ask in, it isn't made and the game is told. A commit (AH=68h) puts no save on the disk: both games keep to one handle on a save and close it, and Wake commits the roster
while a part of it is taken out. Only the save slots and the roster take this way. These are all the files that the games open for writing, seen with `strace` in both, with the mod and without (new game, visits, travel,
save, quick save, load, save and exit, creation screens, party transfer):

| File | When the games write it | How | Who else reads it while a game runs |
| --- | --- | --- | --- |
| `SAVEnn.SAV`, `SAVBnn` to `SAVDnn`, `SAVQnn` | at a save: made, closed, opened, a copy of `DARKRUN.GFF` written in one go, closed | new file | the mod: its Loader's lists and copies, the freeze report. Before the close they find the older one, never a part |
| `CHARSAVE.GFF` | after each save from the SAVE window (not a quick save), in the creation screens, and by the transfer utility for Wake; open for a moment each time | new file | the mod: the freeze report, a transferred party's ceramic pieces (Wake) |
| `DARKRUN.GFF` | made anew at each load, then at each change of area and before each save | in place, as DOS, and in memory, which is what the game reads: a full disk, or the same game started twice, never gets into a save. Written whole again if another program deleted or changed it, and to a new file if it was made one with another, such as the save just made of it (a save that is a link to it gets a file of its own first: `way_apart`) | the mod: the world map and travel, the freeze report |
| `DARKSAVE.GFF` | never: copied to `DARKRUN.GFF` as a new game starts | in place, if ever | the mod: the freeze report |
| `RGNxx.GFF`, `OBJEX.GFF` | never, though they are opened for writing | in place, if ever | the mod's Loader |

The Journal, worn powers and the rest of what the mod shows come from the game's memory, or from files of the mod's own; its area test copies saves only
before a game starts and after it ends.
The rules, and what no program can rule out, are at the top of `runtime/own_saves.h`;
`tests/own_saves.c` puts a failure, a stop or another program at every call that `dos.c` makes to the system.

### The Obsidian Edition a release carries

`tools/fetch_mod.sh` puts the mod, at the commit `packaging/obsidian-edition.txt` names, in the
release's `obsidian-edition/` folder, whole, with its license, a `SOURCE.txt` and a list of its files
(`FILES.txt`). The translated helper
must be one this release has entry lists for, which is why the two ship together:
`tools/check_release.py` refuses a release whose `DSCLOG.EXE` or `DSCLOG2.EXE` has none.
`find_mod_root` takes the mod that was started last (`mod=` in `dsun.ini`, `own` for this one), or a newer one if there is any, and
`settle_older_mod` asks before a newer one, or any other than the last, starts. Its **Start fresh** copies nothing: `tools/carry_mod.py --fresh` only
notes the old folders in `carried-over.txt`, so that they aren't asked about again. `--obsidian --game=DIR` starts it: without a data folder the Loader runs in that folder;
with one, `tools/start_mod.py` keeps a copy in the data folder (a launcher's update replaces the
release's folder, and the Loader writes in its own), puts back any file of `FILES.txt` that is missing there and any
`.py` file cut short, leaves every other file alone as the player's, and waits for the Loader, so the launcher sees a
game running until its window closes. `main.c` names the saves' folder to the Loader in
`DS_LOADER_SAVES`; the mod's saves have folders apart (`setup_saves`), as the unmodded Wake of the
Ravager can't read the Loader's bigger character sheets.

### The character transfer utility

`CHARTRAN.EXE` (Wake of the Ravager's folder) is a third program in the
same table, tag `ct`, with `exe` naming it, so the game-finding code (which
only looks at `DSUN.EXE`s) leaves it alone and `--transfer` picks it. It
is LZEXE 0.91-packed: `tools/unlzexe.py` unpacks it (the decompressor's
header gives the real entry, stack and sizes; the relocation table is a
list of spans after it; the data is the usual bit-coded LZ stream), and
`build_image.py --original` records the packed file's size, which is what
the program checks in the game folder. A plain program has no overlay
segment table, so its code segments are the segments its relocations name
below DGROUP (Borland links code first), each running to the next.

It is a Borland conio program: it writes the screen at B800:0000 itself
and asks the BIOS for the cursor and the mode, and its prompts go through
DOS. The runtime draws text mode when the mode is 0-3 or 7
(`runtime/vga.c`: 80x25 cells, 8x16 glyphs from `runtime/font8x16.h`, made
from Spleen's BDF by `tools/mkfont.py`, in code page 437 order; the
cursor from the BIOS data area), the window's texture is 640x400 and the
logical size follows the mode's width at 4:3. `runtime/bios.c` answers
INT 10h's cursor, scroll, character and string services, and
`runtime/dos.c`'s console (`con_out`, `con_key`, `con_line`) sends DOS
output to the text screen (and the log) and reads keys and lines from the
BIOS keyboard, for the character and buffered-input calls and for reads of
handle 0. The two game folders are mounted as `C:\DSUN` and `C:\RAVAGER`
(`dos_mount`: a first path component that names a mount stands for that
host folder), the utility's defaults, so a player need only press Enter.

## Things the game does that needed handling

- **The overlay manager** still has its init in Borland's `_INIT_` table and
  two routines the game calls to cache overlays in EMS/XMS; all three are
  answered natively (`NATIVE` in `tools/lift.py`), so the manager never
  installs INT 3Fh.
- **`_setargv`** pops its own return address and later jumps to it. Under
  the lifter that address is the sentinel FFFF every call site pushes, so a
  jump to offset FFFF is a return to the C caller (`runtime/dispatch.c`).
- **Code that jumps into the middle of an instruction** (Borland's start-up)
  gives two overlapping decodings; `lift.py` makes the fall-through of such an
  instruction an explicit jump.
- **The intro waits on the music.** A cutscene advances when the XMIDI
  sequence sends callback value 7Fh, so the music driver has to really run.
  The AIL drivers are translated (`tools/lift_drivers.py`) against a code
  segment that is a variable, and `runtime/aildrv.c` recognizes a loaded
  driver by its bytes. The FM chip (`runtime/opl.c`) keeps its own clock, a
  microsecond per port access as on the ISA bus, because the drivers time its
  timers with loops of port reads.

- **Borland's switches** come in three shapes: a dense table bounded by
  `cmp bx, N`; a sparse list of word values followed by the arms; and the same
  with dword values (`mov eax, cs:[bx]` / `add bx, 4` / `add cx, cx` /
  `add bx, cx`), whose arms start 4N bytes into the list. The finder must know
  the shape to find the arms; a wrong shape sends real arms to the dispatcher
  as misses, and a miss seeded as a function is entered as one, with the
  stack of a function it is not.
- **The GPL interpreter's opcode handlers** are reached only through a table
  of near pointers in DGROUP (`NEAR_TABLES` in the finder); most have
  Borland's frameless prologue (`cmp [stack_base], sp / ja / call overflow`),
  which the finder also scans for.

- **`mov bx, imm / call bx`**: Borland's run-time picks helper routines
  that way (the huge-pointer arithmetic in segment 1D69). An immediate loaded
  into a register in a function that calls or jumps through a register is
  seeded as an entry when it decodes as code.
- **DOS files** are raw descriptors, not stdio: the game interleaves reads
  and writes on one handle without seeking, which stdio does not allow.

## The mod (Obsidian Edition)

The mod is three things: a patched `DSUN.EXE` (`DSUNLOG.EXE`: several hundred
small changes, the Loader's `gamepatch.PATCHES`, most replacing a few bytes of code with an `INT` the helper
answers), the helper `DSCLOG.EXE` (a resident DOS program, source in
`dos/dsclog.asm`, that answers those interrupts, hooks DOS's file opens,
the keyboard and the mouse, and keeps a ring of dice rolls), and the
Python Loader, which prepares the files, starts DOSBox and reads the
ring out of its memory. `tools/build_mod.sh` turns the first two into an
entry of the one program (tag `ds1o`, "Shattered Lands (Obsidian
Edition)", chosen with `--mod`, from the choice box, or by a `--cd` folder
holding `DSUNLOG.EXE`):

- The Loader's own `prepare_patched_game` writes `DSUNLOG.EXE` and the
  mod's copies of the data files into `<mod>/dos`, exactly as it does
  before starting DOSBox.
- `tools/build_image.py --mod <mod> --tsr <mod>/dos/DSCLOG.EXE` builds the
  image from the patched EXE and loads the helper at `B000` the way DOS's
  `lh` would (PSP, environment, image at PSP+10h); `B000-BFFF` is free in
  mode 13h. The runtime runs the helper's entry first; its `INT 21h AH=31h`
  (stay resident) comes back to the host through a `longjmp`, and the game
  starts. The helper links upper memory in and asks for two blocks "high
  only, best fit": its ring and its combat-log panel. The image lays the
  helper's environment right above its install stack and the overlays
  right above that, and what the overlays leave below the BIOS area (whose
  interrupt stubs and XMS entry sit at the top of `F000`, from `FE00`) is
  the first block the runtime's DOS gives out; the HMA (`FFFF:0000`) is the
  second. The blocks are in the layout (`umb`) and the `GameDesc`; the ring
  fits the first best, the panel takes the HMA.
- The patched code's `INT`s go through the interrupt vector table to the
  helper's lifted handlers like any other. Two things about them need the
  lifter's help. Some sites carry data after the `INT` (a site number the
  handler steps over, or the segment of a far call it replaced), so
  `build_image.py` records those sites from `gamepatch.PATCHES` and the
  decoder lengthens the `INT` by that much. And a handler may send the game
  on elsewhere by changing the return address in the interrupt frame, so
  the frame carries the real `CS:IP` (the lifter sets them before each such
  `INT`), the lifted `iret` pops them back into `cpu->cs:ip`, and the code
  after the `INT` compares: when they differ it jumps there through a
  switch over the function's labels, or dispatches outside it. A handler
  that jumps straight into the middle of the game's code instead (one
  does, after a far call it replaced) finds no function there; inside an
  interrupt handler dispatch takes that as the same thing and only moves
  `CS:IP`.
- `--cd <mod>/dos` makes that folder drive D:, where the helper's DOS hook
  sends the opens of the data files it replaced.
- The helper's `SEG_MOVE`: at the game's first file open it points two
  entries of the game's segment table (a small stack, the monster kinds'
  table) at a block of its own and copies them there, so the new spells'
  records can take the old place; under DOS every overlay loaded after that
  is relocated with the changed table. The overlays here are relocated at
  build time, so `build_image.py` gives those two selectors the helper's
  segments from the start (the copy still happens at run time).
- Where the helper keeps the routines the builder has to know about (the
  three below, and `seg_space`) comes from its source: `build_image.py`
  assembles `dsclog.asm` with nasm and reads nasm's map file
  (`tools/helper_symbols.py`), after checking the assembled bytes equal the
  EXE, so a new helper moves nothing out from under the build; without nasm
  it falls back to a built-in table (helper 2.5.0's offsets). The map, not
  the listing: the helper is built of sections that each number their
  labels from 0, and the routines both helpers share come from macros in
  `shared_routines.inc`, which the listing marks `<1>`. Reading the listing,
  the builder found none of them once the mod's code audit made them shared
  (2026-11-27) and fell back to the old table without a word; the build now
  prints where it put the inline-argument routines.
- Three of the helper's routines are called as `call X / db ARG`, and
  DSCLOG's `tail_go` (since the mod's code audit, #425) as `call tail_go /
  dw ROUTINE`: they read the bytes after the call through their return
  address and return past them,
  and one recognizes its caller by that address. The decoder lengthens
  such calls by the argument (not the one call the recognized caller makes,
  which has none), and every near call in the helper pushes its real return
  address instead of the lifter's sentinel. The helper's lifted `ret` pops
  that address into `cpu->ip`, and the code after the call compares it with
  the one it expects, the way the code after an `INT` does: one routine
  (`text_enter`) pops its return address, saves registers and jumps back
  through it, so the rest of its caller has already run (to the `iret` at
  its end) by the time the C call returns, and must not run again.
- DSCLOG's calls into the game (`push cs / call far_game / dw SEG, OFF`, its
  GAME_FAR macro, and `th_far` built on it) come back by another way: FAR_GAME
  RETFs to the game's routine, and that routine's RETF lands past the two
  words, a place no call the finder follows leads to. `helper_symbols.
  code_labels` seeds every such way back, found in the assembled segment by
  the call's bytes; before it (2026-11-30) a rest's pass crashed the program
  on two the convergence runs had never reached.
- An `INT` standing in for `mov cx, N` (the creation screen's click routine,
  whose handler does the mov itself) hides the size of the Borland switch
  that follows it from the finder, which then lifts the `jmp cs:[bx+table]`
  as a dispatch instead of a switch. The layout carries the bytes every
  mod `INT` replaced (`int_originals`) and the finder reads the `mov cx`
  from there.
- The lifter's calls push a sentinel return address (FFFFh), not the real
  one, except where the mod's helper reads it. The helper records each
  `rand()` call with the code after the call and after the call to
  `rand()`'s caller (its frame's `[BP+2]`), and the Loader's dice log tells
  the rolls apart by those bytes (each attack's d20, initiative and whose
  turn it is, the damage dice, a level up's hit points, the fight's summary
  built from them). So `tools/lift.py` (`dice_return_sites`) works out from
  the call graph every call to a game routine holding one of the mod's INTs
  (`rand()` starts with one; the probes are INTs too) and every call to a
  routine that calls one of those, and pushes the real address there:
  about 2,200 call sites in Shattered Lands, 1,600 in the sequel. The runtime
  keeps the addresses pushed by the calls now running (`recomp_real_return_*`);
  a `ret`/`retf` popping one of them is a return to its C caller, as with the
  sentinel. Pushing the real address at every call instead broke start-up
  (the AIL code calls an `iret` stub with `push cs / call`, and other idioms
  leave the popped address meaningless). With real addresses the helper
  takes the paths it takes under DOSBox, some never run here before: they
  came in as misses and a convergence round lifted them.
- Interrupts come through at the lifter's tick points (loop back-edges) and
  are delivered there when the game has them enabled. A loop the game
  closes through one of the mod's INTs (2.12.1's scene-player check, whose
  handler runs with interrupts off) spends the tick budget on polls that
  find them off, and the timer never fires: `run_guest_interrupt` now
  delivers what is pending as soon as a handler's iret has them on again.
  Found as a black screen with the game spinning at 340,000 INTs a second.
- A poll that finds the game's interrupts off with one pending holds it (`g_irq_held`):
  from then on every tick point and function entry looks, and the first with interrupts
  on delivers it. The regular polls alone (2000 ticks, or 32 function entries and a
  millisecond, apart) can fall at the same places of a loop each time round, all with
  interrupts off: Wake's opening then waited for ever for its narrator's second piece
  of speech, in an unoptimized build (issue 388).
- The 2.12.1 helper keeps its big buffers (ring, panel, shadow cache, text)
  in the HMA, asked for through XMS function 01h, which the runtime now
  grants; the HMA is then off the DOS allocator's list (`g_hma_owner`).
  Its 33 KB overlay-buffer reserve is still refused (no room above the
  overlays) and it falls back to the game's heap as before.
- A far return to an address that is not a function's entry goes through
  `recomp_return`: inside an interrupt handler, into the middle of lifted
  game code (below the video memory or in an overlay), it is the helper
  sending the game on, and only CS:IP move; anywhere else it is a miss. The
  resume check follows every one of the mod's INTs, since any handler may
  move the return address. `DS_TRACE_INT=all` prints the registers around
  every user-vector interrupt, which is how a handler that leaves the stack
  off is found.

### The Loader's settings, and a start without the Loader

A switch of the Loader's Options tab that isn't at its default is passed as a variable: **Wide view** off as `DS_WIDE=0`,
**Smooth scrolling** off as `DS_WIDE_GLIDE=0`, **Full color light** off as `DS_WIDE_LIGHT=0`, **Lighter map in Wake of the
Ravager** off as `DS_WIDE_LIFT=0`, **Richer map colors** off as `DS_WIDE_RICH=0`, **Moving shadows** off as `DS_WIDE_SUN=0`, **Lifelike light** off as `DS_WIDE_RELIEF=0`, **Map zoom at the start** as `DS_WIDE_ZOOM`,
**Wake of the Ravager's map edge** (20 or 15 times a second) as `DS_RAV_RIM_HZ`, **Show FPS** as `DS_FPS=1 since` and the time
of the click, **MT-32 ROMs** as `DS_MT32_ROMS`, **GUS patches** as `DS_GUS_PATCHES` and **Full log** as `DS_LOG=full`. A switch
at its default passes nothing: the program then uses a variable set by hand, if any, or else the `dsun.ini` line (`zoom=`,
`fps=1`, `mt32roms=`, `guspatches=`, `log=full`). The wide view, smooth scrolling, the full color light and the map edge's rate
have no such line, so their built-in default applies (on, on, on, every frame).

Without the Loader, the game with the mod lacks everything the Loader switches on: the kits and the other rules, the choices on
the creation screen, the shadows, the dust, the outfits on the map and scrolling with the middle button. For tests it starts
that way with `dsun.exe --mod "C:\path\to\obsidian-edition"` (`DS_RULES=<hex>` sets the rules), or from the picker with
`DS_NO_LOADER=1`. Then the program asks for the other game itself, and remembers it in `dsun.ini` (`ds1=` or `ds2=`; `ds1files=`
or `ds2files=` for a copy it can't play).

The Loader starts Wake of the Ravager on this program when it has the build `ds2o` or can make it (its `builder` folder), and
DOSBox otherwise. The game reads the CD's files from the plain sequel's `cd` folder, as drive F: (D: is the mod's folder).

### The combat log's panel, drawn by the program

The mod's helpers show the Loader's combat log as a panel over the map (bottom right, 180 pixels
wide). Under DOS the helper copies the panel's picture into video memory and keeps it there with a
dozen hooks: the game's scroll copied the panel along with the map (stray copies until the next
redraw), and its page flips showed the map without it for a frame or two (flicker). Here the
program draws the panel itself, on top of each picture it shows (`runtime/panel.c`), so the panel is
never in the game's video memory: the first step of the interface as a layer of its own, under
which a wider map can later be drawn.

- `tools/build_image.py` finds the helper's routine `panel_blit` and the variables its `panel_live`
  reads (shown, the page it was put on, the game's DS) in nasm's map of the helper's source, and the
  game's places the source names by `equ` (`SCREEN_IS`, `SHOWN_PAGE`, the pointer's words and its
  routine `POINTER_SEG:POINTER_ON`): the layout's `tsr.host_panel`, the GameDesc's `host_panel`
  (runtime.h's `HP_*`). A helper without them draws its panel itself, as before.
- `tools/lift.py` makes `panel_blit` return at once when the program draws the panel (it asks with
  `in PORT_HOST_PANEL`), and wraps the game's routine putting its pointer on in `out
  PORT_POINTER_TAG` 1 and 0. The helper keeps everything else: whether the panel is on, its place
  and height, its clicks (kept from the game), its bookkeeping of the page it was put on.
- `vga.c` marks the bytes of the planes written while the pointer routine runs (and carries the
  mark through latch copies, as the pointer moves between pages); `panel_overlay` draws the panel
  where the helper's `panel_live` would say it is on screen, leaving those pixels, so the pointer
  stays over the panel. That is the 4:3 view's way. The wide view draws the panel and then the
  pointer on the window's canvas just before it is shown, and puts the map back under both after
  ([the combat log's layer](SHATTERED-LANDS-WIDE.md), [the pointer layer](WIDE-SCREENS.md#the-pointer-layer)).
- The panel's colors are in full, the same in both games (`runtime/panel_colors.h`, 2026-12-30). The Loader's `LOGCOLOR.DAT` on drive D:
  has red, green and blue for each of 24 numbers; `panel_colors_start` reads it as the game starts and leaves `LOG1` in the BIOS's free
  bytes, and the Loader then draws its picture in those numbers and sets the byte after. A fade is told from the area's palette as the
  helper last read it. Without the file, or with an older Loader, the numbers are the palette's. `DS_LOG_COLORS=0` does the same.
  `tests/panel_colors.c`.
- `DS_HOST_PANEL=0` leaves the panel to the helper, as under DOS.

### Wake of the Ravager with the mod (`ds2o`)

The mod's port to the sequel is the same three things: the patched copy
`DSUNLOG2.EXE` (some 900 patches, `ravager.PATCHES`, about a third of them
`INT F5h` and a site number, the helper's `SITE`), the helper `DSCLOG2.EXE` (`dos/dsclog2.asm`, header
`DSCLOGR1`) and the Loader's `dsloader/ravager.py`, which writes both and
the data files' copies (`RESOURC2.GFF`, `GPLDAT2.GFF`, `OBJEX2.GFF`, the
regions) into `<mod>/dos`, and widens the roster's and the saves'
character sheets to 48h bytes in the game folder at each start.
`tools/build_mod.sh <mod> ravager` builds it (tag `ds2o`), with what
differs from Shattered Lands':

- **The patches and sites** come from `ravager.PATCHES` (the EXE's size
  tells the games apart); a `SITE` INT always carries its number byte. Three
  sites (`fig_keep`, `pace_pass`, `pace_draw`) put the INT and its number over
  the first 3 bytes of a 5-byte `call far`, read the segment left behind and
  come back past it: the builder decodes the instruction the patch cut and
  steps over the whole of it (`cut_skip`), else the lifted code would carry
  on in the middle of the call (the first convergence hung there, at 2D24Ch,
  66 seconds into START GAME). A cut is an instruction that runs past the
  patch's bytes: AMMO_OKAY's patch puts NOPs after the number and goes on
  to change the jump after the compare, and its handler comes back to the
  NOPs, so it steps over the number alone.
- **The helper's symbols**: `kit_is_b`, `cr_is` and `cr_is_back` (no `cb_is`,
  no `SEG_MOVE`), from `dsclog2.asm`; without nasm the build stops, since
  there is no old table to fall back on.
- **Two code segments**: DSCLOG2's MZ header starts it in its install
  section, a segment past the code that stays, which calls its routines
  through a segment it works out and puts its handlers in the vectors. The
  layout has the resident segment (`code_cs`, `GameDesc.tsr_code`) beside the
  start (`tsr_cs`), and the routines' labels (every label of its own line
  followed by an instruction, `helper_symbols.code_labels`) seed the finder:
  722 of them, where a run would find one at a time. The seeds also take
  the routines whose address is stored for a later call (`mov word
  [cs:we_visit], .item`, WORN_ALL's visit; a local label as nasm's map names
  it, `aoo_bare.item`): the finder sees the store, not the call, and the
  attacks of opportunity's AOO_BARE visit was first reached in a fight
  (2026-11-30, no convergence run fights). The tail (and its
  buffers, `tailz`) is a code segment too, for both helpers: TAIL_CALL and
  PL_CALL run routines there with CS the tail's segment, so the layout keeps
  every helper segment (`tsr.segs`) and its end (`GameDesc.tsr_end`), and
  dispatch counts all of `[tsr_code, tsr_end)` as the helper's.
- **Memory**: the sequel's 49 overlay modules (3F29h paragraphs) and DSCLOG2
  (1253h) don't fit together between `B000` and the BIOS stubs, so the
  builder puts some modules at the top of conventional memory, below the
  video memory, and the game's memory ends there (its PSP's "first segment
  past ours", which `dos.c`'s memory chain now follows). Shattered Lands'
  DSCLOG with its upper-memory blocks (`UMB_WANT_SL`) is short of room the
  same way. `low_modules` picks the modules closest to the shortfall
  (every paragraph there is one the game's heap loses): three in each game
  since 2026-12-01, exactly the 68Dh (Shattered Lands) and 62Bh (the
  sequel) paragraphs missing, where the two biggest had taken 101h and 1A2h
  more. (Since December 2026 the runtime moves every module out of the first
  megabyte at start, above, so where the image puts them only names them.) The area starts at 9973h and 99D5h; the game took at most 8240h
  paragraphs from its PSP in play. `tools/entries_remap.py` moves saved
  entry lists when the modules move. The helper's
  segment runs past `C0000`, so "the game's code" in dispatch is everything
  outside the helper's own 64 KB rather than outside `B0000-BFFFF`.
- **Drives**: the mod's folder is D: as for Shattered Lands, and the CD is
  F: (`g_disc_dir`, MSCDEX answering for drive 5), as the Loader mounts it
  in DOSBox (`ravager.CD_DRIVE`); `--game <ravager> --cd <mod>/dos`, the
  Loader's command line, picks `ds2o`.
- **Rules**: `DS_RULES` finds DSCLOG2's header by `DSCLOGR`; its rule words
  are at DSCLOG's places, and the convergence and the suite mask them with
  `ravager.RULES_PORTED`, as the Loader does.

The helper's ring buffer is what the Loader reads; the runtime plants
DOSBox's BIOS date at `F000:FFF5`, which the Loader's memory search looks
for, so the same Loader can read this program once it accepts its process
name.

For the Loader's freeze report the window's thread writes a status record after every frame at
`F000:FF40`, the 128 bytes below the program's name (`"DSRSTAT1"`, `bios_status` in
`runtime/bios.c`, which gives the layout): the window's clock, the functions entered, the timer
ticks delivered, the map passes run and run away, how long the window has gone without the map
and who held it, and the last 16 functions entered. A clock that stops means the window stopped;
counters that stop mean the game's thread did.

## The wide view

With `DS_WIDE` on (the default) the window shows a 16:9 picture: the map around the game's own
320x200 view is drawn by running the game's map drawing on a copy of its memory (a *map pass*),
and the interface is laid over it at 5x. Its pages are its own:
[WIDE-SCREENS.md](WIDE-SCREENS.md) (which screen gets which presentation, the pointer, the
inventory board, the window layer, character creation), [SHATTERED-LANDS-WIDE.md](SHATTERED-LANDS-WIDE.md) (the map, the
night's colors and lights over it, the zoom, the figures in the outer map) and [RAVAGER-WIDE-MAP.md](RAVAGER-WIDE-MAP.md) (the sequel's
map drawing). The measurements behind them are in research/RAVAGER-WIDE-REDRAW.md,
research/RAVAGER-REDRAW-WRITES.md and research/SL-WIDE-REDRAW-WRITES.md.

- A map pass has no timer, interrupts or Loader, so code that waits on one never ends. A pass
  gives up after half a second of its thread's own processor time (`host_thread_us`: a computer busy
  with other programs doesn't count against it), or after two seconds by the clock, the map shows the
  plain picture for three seconds, and dsun.log says where the copy's code was (`a map pass ran away`).
  Then the game's next tick draws the map again, as a still map need not flip (`map_when_rested`). When it was a
  tick's pass that gave up, only the ticks rest: the game's flips go on drawing the map. The window's thread never waits on a
  pass: busy, it shows the last picture again, and after two seconds of that it logs who holds the
  map (`runtime/wide.c`).
- No pass begins on a tick while the game is putting a picture in its memory. To make room it moves the other
  pictures down over the gaps, and only then corrects their addresses; a pass on a copy of that moment reads a
  figure from another picture's bytes, whose rows may never end. The two routines that lead there
  (`store_ways` in `tools/lift.py`: Shattered Lands 1E93:2A3A and 2C76, Wake of the Ravager's `ds2_fn_259F7`
  and `ds2_fn_25D68`) report their start and end (`PORT_PICTURE_STORE`, `wide_store_scope`).
- The copy leaves out the marks the Loader finds the game's memory by (`runtime/wide_copy.h`),
  or the Loader would take the copy for the game.
- The Obsidian Edition's Loader hands the wide screens their text in files it names in
  environment variables: `DS_WIDE_CREATION` ([the creation parchment](WIDE-SCREENS.md#character-creation)),
  `DS_WIDE_ITEMS` and `DS_WIDE_SHEETS` ([the inventory board](WIDE-SCREENS.md#the-inventory-and-shop-board)),
  and `DS_CALENDAR` ([the Loader's pages](WIDE-SCREENS.md#the-loaders-pages): the calendar, the Journal, the world map and the keys).
- That Loader starts this program before the mod's copies of the game's files are all made, as a build reads none of them but the
  patched program and the helper: `DS_LOADER_START` names the file that says when they are (`runtime/loader_files.c`). The
  question and the build go on meanwhile; the game waits. When they won't come, the question closes and no game starts. The
  program answers in `<that file>-answer` as soon as it knows: `G`, the game will be played, or `N`, it won't (Build both, `--build-only`). The
  Loader changes the player's saves for the mod only after `G`, so Not now, which just ends the program (exit code 0),
  leaves them as they were.

## Checking the translation

`tools/difftest.py` runs pcrecomp's `difftest16` over every code segment of
the built image: each distinct instruction is lifted alone, compiled, run on
random registers and memory, and compared with Unicorn's x86 on the eight
registers, the five arithmetic flags and a hash of memory. (`mov r, cs` is
reported because the probe has no code segment; in a real build CS is a
per-function constant.)

## Translations of the game's text

[TRANSLATING.md](TRANSLATING.md) is the translator's side; this is how.

- **The program's strings** (`tools/game_strings.py`, after `find_funcs.py` and before `lift.py`,
  when `DSUN_STRINGS.TXT` is beside the game's `DSUN.EXE`): a translation that fits is written in
  place; a longer one goes after the game's data, which grows by the bytes needed. Borland's
  start-up sizes DGROUP from its BSS's end, a constant in its code (`add di, END`, `mov cx, END`)
  and in two words of its own (DS:9Ah and 9Ch, the near heap's start and the stack check's
  limit): raising the three moves the stack up, and the new text sits between the BSS and it,
  where the start-up never clears. Every reference to a moved string then points at its new
  place: 16-bit immediates in code with DS, SS or DGROUP's segment named within 12 instructions
  (functions that load DS themselves, the graphics library's, are left out), far pointers in
  data (the offset, then DGROUP), and near pointers in tables found by their neighbors (the
  spell names). Shattered Lands has 19,252 bytes of room; of its ~720 strings, 58 have nothing
  found pointing at them (mostly the start-up's and the library's error messages). The builder
  stamps the file's size and CRC in `built-from.txt` (`strings=`), and `runtime/build.c` builds
  the game again when it changes. Every line is looked up in the game as it was before any is
  written, so a translation that is another line's English is not translated again
  (`tests/unit/test_game_strings.py`, on a built game: `python3 -m unittest discover tests/unit`).
- **8-bit text** (`build_image.py`, both games): the scripts' kind-2 string reader's `shl dl, 2`
  becomes NOPs (`GPL_KIND2`), so kind 2 is a byte a character. The font's routines in the graphics
  library and the game's text windows took the character through `cbw`, which made every code
  past 7Fh negative: the width came from before the table (each such letter broke the line) and
  the draw routine drew nothing. The library's width and draw routines now read the low byte only,
  and the game's own two width loads are `movzx` (`FONT_8BIT`, `FONT_8BIT_GAME`). Each piece is
  found by its bytes, once in each game, or nothing is changed.

## Debugging aids

- `--headless --seconds N --shots DIR` and scripted `--input`.
- `DS_CLOCK=<seconds since 1970>`: the date and time DOS reports start
  there (plus the time the program has run, in UTC) instead of at the
  computer's clock. The game seeds its dice from the time of day once, at
  the main menu, so two runs with the same script then roll the same dice;
  the regression tests set it, and the DOSBox comparison pins DOSBox's
  start second the same way.
- `tools/lift.py --spcheck`: every function reports a stack or BP it leaves
  unbalanced.
- `DS_WATCH=<linear>`: every write to an address, with the call chain.
- `DS_HOST_PANEL=0`: the mod's combat log panel drawn by its helper into video memory, as
  under DOS, not by the program over the picture (`runtime/panel.c`).
- `DS_RULES=<hex>`: the mod's rule switches (its Loader's `game.RULE_*`,
  all 32 bits) written into the helper's header after it installs, as the
  Loader does when it attaches. Without a Loader the helper's rules are
  off, and its rule-gated code (the creation screen's weapon window and
  psionic picks, among much else) never runs: the convergence and the
  suite set the Loader's defaults (`game.rules_from_settings`).
- `DS_PAD_PLAY="SECONDS:STEP ..."`: a pretend game controller plays the steps, counted from the first window's opening, in every
  window, the picker and the mod's pages included (`play` in `runtime/pad.c`). A step: `a`, `dpup/500` (a button by SDL's name, held
  that many ms, 120 without), `righty=100` (an axis put there, in hundredths, and left), `go=640,400` (the left stick steers the
  pointer to that point of the window). `DS_CONTROLLER=0` reads no controller.
  `DS_ALLY=1` plays a ROG Ally in Desktop mode: with a controller there and unused, a moving mouse brings the Control Mode tip.
- `DS_DIV0_TRACE=1`: a divide error's line adds the call chain. `DS_DIALOG_SHOT=<file.bmp>`: saves a
  picker message's picture and closes it; `DS_PROGRESS_SHOT=<file.bmp>`: saves the build window's
  picture at each update (`DS_DIALOG_SHOT` too when this is not set). `tests/unit/test_build_meter.py`
  replays recorded builder lines into the build window and its failure message, and
  `tests/unit/test_build_choice.py` checks which build is played and when one is made again, given
  `DS_METER_EXE`, a Linux `dsun` configured with `-DGAME_BUILDS=none`. `DS_WIDE_ITEM_TRACE`, `DS_WIDE_SHOP_TRACE`: log the item
  parchment's and the shop shelf's reads. `DS_RAV_REFERENCE=1`: the sequel's outer map drawn by the
  game's own sprite code instead of the native one. `DS_BUILD_ARGS`: extra arguments for the builder.
  `DS_BUILD_JOBS=N`: the builder's GCC runs at once (default: the cores, at most 16, fewer when the free memory
  holds fewer). `DS_BUILD_PLAIN=1`: no live progress line at the foot of a terminal running the builder (one that
  can't redraw; the title and `progress.json` stay). `DS_TRACE_PICKS=1`: the wide creation board's
  pick buttons log the powers due and the game windows that open (`[picks]` lines).
- A miss prints the call chain and the bytes at the address; a timeout prints
  the last functions entered and where the game is.
- `DS_SP_WATCH=<ss>:<sp>` (hex): the call chain the first time that stack goes below the mark.
- `DS_NO_AUDIO=1` starts no sound; `DS_QUIET=1` writes no trace lines at all.
- `DS_TRACE_XMS`, `DS_TRACE_OPL`, `DS_TRACE_IRQ` (the timer's interrupts, a line a second);
  `DS_DUMP=<linear>:<n>` prints memory at each
  miss; `DS_SITES=1` prints the host frames of a miss, for
  `gdb -batch -ex "info line *(fn_XXXXX+0xNN)" build/cmake/dsun`, which names
  the generated line. A lifted function that ends in a dispatch is a tail
  call and does not appear in backtraces: the frame shown is its caller.

## Sound

The Miles AIL 2 drivers (`ADV` chunks in `RESOURCE.GFF`) are translated like
the game (`tools/lift_drivers.py`), each against a code segment that is a
variable, and `runtime/aildrv.c` recognizes a loaded driver by its first 256
bytes and runs the translated function at the offset called. Below them is
the card:

- `opl.c`: the FM chip's ports (AdLib and Sound Blaster addresses), its two
  timers and status (the drivers time the timers with loops of port reads, so
  the chip's clock advances a microsecond per access), and the Sound
  Blaster's mixer (ports 224h and 225h): its registers are kept and read
  back, and its voice, FM and master volumes are worked out as gains for
  `audio.c` ([how loud](#how-loud-dosboxs-levels)). Every FM register write
  is timestamped and handed to `audio.c`.
- `sb.c`: the DSP (reset, version 3.02, speaker, time constant, single-cycle
  and auto-init 8-bit DMA, F2h's interrupt), the 8237's registers, IRQ 5, and
  the DMA stream read from guest memory as the audio clock consumes it. A
  sample goes out at 256 times its 8-bit value, and the output moves along a
  straight line from each sample to the next.
- `audio.c`: Nuked OPL3 rendered in order of the writes' times, a little
  behind real time, mixed with the DMA stream, each under the mixer's
  volumes (the four of them handed over from the game's thread as one number,
  so a frame never has half of a change: `tests/audio_gains.c`); out through
  SDL, or to a WAV (`--wav`: what the device plays, or with no device what
  the loop renders), and always rendered even without a device, since the
  DMA clock and its interrupts live in that rendering. With no device the
  program's loop renders it, and a stall of the loop is rendered whole when
  it comes back, up to 5 seconds (`CATCH_UP_US`), so the cards' clock keeps
  the PC's time.

### Where a sound comes from

Both games play every digital effect through one routine, one at a time, in mono. A dozen places call it in Shattered Lands and 19 in Wake of
the Ravager (the list: ElWardoLoco's decompile), and nearly all of them have the figure or the spot at hand. The stack can't say who called, because the
translated code pushes no real return addresses. So `tools/lift.py` (`SOUND_FROM`) writes a `PORT_SOUND_FROM` before each of these calls and at the routine's
start, and prints how many it found. `runtime/sound_place.c` then works out the place:

- **The listener** is the middle of the picture shown, not the game's camera: the wide picture stands still while the game moves its view. Without the wide view it
  is the camera's 320x200. The place is compared with it again every 256 frames, as the map can scroll under a sound.
- **Left and right** at constant power, 85 % of the way to one ear at the picture's edge, and quieter with the distance: about 4 dB at the edge.
- **No place**: a script's sound (talk, doors, the arena's crowd), a menu's, the sequel's spoken lines (`SPCHnn.VOC`, which don't go through the routine). They
  stay in the middle and reach the output to the last bit as before.
- **The echo** is a Schroeder reverberator with Moorer's damped combs, over in about a second. It rings on the maps in `sound_underground`, a list made
  by hand from the pictures of the maps. A clip with its echo is as loud as without.
- **`DS_SOUND_STATS=1`** writes each sound with its place to the log.

Tests: `tests/sound_place.c`.

### How loud: DOSBox's levels

The program plays every kind of sound as loud as DOSBox 0.74 does, the
emulator GOG sells both games in, set up as GOG sets it up (a Sound Blaster
16, its mixer on). The games depend on it: their digital driver (`sbpdig.adv`)
turns the card's mixer down for every sound it starts, writing register 04h
(the voice volume, a left and a right nibble) from the game menu's SOUND
EFFECT VOLUME and the sound's own volume: 77h at both games' own setting
(63 of 127), 99h for a sound played at 80, 11h for Shattered Lands' arena
crowd, FFh at the bar's top. DOSBox 0.74's rules, read from its source
(`sblaster.cpp`, `mixer.cpp`, `adlib.cpp`) and then measured:

- **A volume nibble n** is the volume 2n + 1 of 31, and each step under 31
  takes 1.3 dB off: 77h is 20.8 dB down, 99h 15.6 dB, FFh nothing. The voice
  (04h) and the FM (26h) work so; the **master** (22h) is over both and linear,
  (2n + 1) / 31. A mixer reset (register 00h) puts all three back to full.
  `opl.c` keeps the sixteen gains as a table in 8192ths, the numbers DOSBox's
  own arithmetic gives.
- **An 8-bit sample** is worth 256 times itself, and DOSBox's mixer joins a
  stream's samples by straight lines, reaching a sample's level as the next
  is taken. Held at each sample's level instead, a hissing sound came out up
  to 2.7 dB louder with the same loudest sample.
- **The FM chip's** samples count twice.
- **A CD's tracks** don't pass the card's mixer and have no volume of their
  own (DOSBox 0.74 answers MSCDEX's audio channel control and the mixer's CD
  register without acting on either): a track plays at the level it was
  recorded at. The MT-32 and the UltraSound are not behind the mixer either.

Checked against DOSBox 0.74-3 itself, with the mod's playtest kit (its
`playtest/logs/2026-12-13-recompiled-sound-levels.md`): a full-scale square
wave played there at each of the voice volume's sixteen steps, two master
volumes and after a reset gave the numbers `tests/sb_mixer.c` now demands of
the program, to the sample; eight of Shattered Lands' sounds and thirty of
Wake of the Ravager's (at the game's own volume and at full) came out within
0.02 dB RMS of DOSBox's on the program; the sequel's CD music within 0.06 dB;
Shattered Lands' FM music, with the same driver chosen in DOSBox, within
0.2 dB over 88 seconds (two different emulations of the chip). Before, the
mixer's registers were kept and nothing else, and every sample was played at
64 times itself: 8.8 dB over DOSBox at the games' own volume, 12 dB under at
full, the FM music 6 dB under and the CD's 1.4 dB under.

- `mpu.c`: an MPU-401 in UART mode at port 330h, feeding the MT-32 driver's
  MIDI to Munt's mt32emu (the player's ROMs).
- `gus.c`: Gravis's UltraMID, as far as the GUS music driver (ADV 17) uses
  it. The driver looks for "ULTRAMID" at offset 0103h of the segments that
  vectors 78h-7Fh point to and far-calls that vector with a function number
  in AX: 10h sends a MIDI byte (CL), 16h asks whether the music may be served
  now (nonzero: yes) and 17h ends that, 1Ah and 1Bh start and stop, 0Bh
  passes a sequence's event list and 0Eh comes with its start. The stand-in is
  the text at FFE1:0103 (F000:FF13), vector 78h at FFE1:0120, and
  `dispatch.c` answers calls there. The MIDI is queued with its time and
  played by a small wavetable synthesizer from Gravis-format patches (.pat),
  the player's own, found by the game's UltraMID map (UM206A.INI, UM206.INI,
  UM200.INI) or a TiMidity configuration.

- `cd.c`: the CD-ROM's audio side for Wake of the Ravager. MSCDEX's "send
  device request" (INT 2Fh AX=1510h) arrives with a device request block;
  IOCTL reads answer the table of contents (built from the lengths of GOG's
  `MUSIC/TrackNN.ogg`, with the data image as track 1 and the two-second
  Red Book offset), the Q-channel position and the audio status; PLAY,
  STOP and RESUME drive a stb_vorbis decoder whose output `audio.c` mixes in
  at the OPL's rate. A track ends where its sound ends (a file cut short
  too), and a `TrackNN.ogg` that cannot be opened keeps its number with two
  seconds that play nothing. HSG sector numbers count from the data, Red Book
  addresses from two seconds before it. `DS_TRACE_CD` prints every request.

`tools/bench_ravager_wide.py` sets these for Wake of the Ravager: `DS_RAV_DISPLAY_STATS=1` measures the display
of a run with a window, and `DS_RAV_BATTLE_INPUT` is the input script such a run plays in a fight;
`DS_WIDE_CHECK_CENTRE=1` and `DS_WIDE_CHECK_RIM=1` compare the wide map's middle and its outer pages with the
game's own drawing and log how many pixels differ.

`DS_OPL_LOG=file` writes every FM register write with its time, and a replay
through the chip offline tells whether a problem is in the stream or in the
rendering.

## References

- [OpenDS](https://github.com/VirInvictus/opends): the overlay format,
  symbols for both games, the GPL script VM, file formats.
- [Exhume / Underworld Exhumed](https://github.com/abedegno/Exhume) (MIT):
  Borland/VROOMM ports of Ultima Underworld 1 and 2, with AIL 2's drivers in C
  from Miles' public-domain source, Nuked OPL3 and libmt32emu behind them.
  The likely source of the synthesizer side.
- [soloscuro](https://gitea.com/paulofthewest/soloscuro): an engine
  reimplementation of Dark Sun (stalled 2023); formats and scripts.
- [DeSt](https://github.com/NancySadkov/dest) (CC0): SSI's Stronghold, also
  Borland with FBOV overlays; its `mzap` flattens such an EXE for Ghidra.
