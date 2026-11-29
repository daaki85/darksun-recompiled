# Changelog

What changed, newest first. The dates are the commits'.

## Unreleased (October to November 2026)

**A release can't carry the games' code** (29 November)
- `tools/check_release.py` reads the packed zip as a player gets it and refuses it if anything in it is
  made from a game: the builder's or a build's files (image.bin, game.dll, recomp_*.c, drv_*.c, the
  lift's lists), the games' own files, a text file defining a lifted routine, a program or library
  holding a lifted routine's symbol, or a `dsun.exe` built with games in it. The program now says which
  games it has linked in (CMake's games.c: `DSUN_BUILTIN_GAMES=`, `dsun --built-in`), and a release's must
  say none. `package_release.sh` runs it on the zip, and CI's release job runs its self-test (each kind
  of game code planted in a zip, refused) and the check before the zip is uploaded.

**Code audit, round four** (29 November; the mod's report: `reports/code-audit-2026-11-29-round-four.md`
in darksun-obsidian-edition)
- `runtime/main.c` had grown past 1,000 lines with the player-side builder (625 before #20, 1,013
  after #24). The modules' list and the builder (`KNOWN`, `built-from.txt`'s stamps, `games_init`,
  `run_builder`, `build_module`) are now `runtime/build.c`, with `runtime/build.h`; `main.c` keeps
  finding and starting the games (744 lines). Nothing else changes.
- On Windows, `DS_BUILD_ARGS` now goes after a space, as on Linux (it ran into the `--out` path's quote).

**The game built on the player's machine: faster, and ready for the mod's next release** (29 November)
- The builder compiles with GCC, which the zip now carries (cut down from MSYS2's MinGW-w64 GCC,
  `tools/pack_gcc.sh`), a file to each core: the game runs faster than a developer's build
  (about 1.4 to 1.5 times, against TinyCC's 0.35). TinyCC stays for when GCC fails.
- TinyCC's code about 40% faster: the translated code's memory, stack and flag helpers written
  without branches (`runtime/module_fast.h`), checked against `cpu.h`'s.
- A mod release newer than the program builds with every earlier release's entry lists carried onto
  its helper by label (`tools/entries_carry.py`, `entries/*/carry.txt`): on the helpers of 29
  November that held every routine a full convergence found. A run that reaches a routine the build
  missed makes the next start build again with it. CI checks each saved list can be carried.
- A module game reads its image from beside its module, not from `--build`.

**Built on the player's machine** (29 November)
- A release carries none of the games: `dsun.exe` is built with no game in it, and the first time
  it starts a game it builds that game's code from the player's own copy, with the builder the zip
  carries (`builder/`: `tools/build_game.py`, TinyCC, NASM and an embeddable Python), into
  `build/<tag>/game.dll` beside itself, and loads it (`runtime/dsmodule.h`, `runtime/modules.c`).
  A game takes 2 to 25 seconds; its translated code and image are byte for byte a developer's.
- The mod's builds are made again by themselves after a new release of its helper (`built-from.txt`
  records what each was made from); `--build-only` and `--rebuild`.
- `tools/package_release.sh` (with `tools/setup_builder_tools.sh`) makes the public zip and
  refuses to pack anything made from a game; the workflow builds it on every push.

**The program**
- Shattered Lands, Wake of the Ravager and the character transfer utility run as one native
  program on Linux and Windows: the games' code lifted to C (pcrecomp's lifter, with this
  project's finder, overlay handling and runtime), SDL2 for the window, sound through an OPL3
  emulation and the games' own AIL drivers, Wake's CD from its GOG image.
- Saves identical to DOSBox's; the transfer utility's CHARSAVE.GFF byte for byte DOSBox's.
- A choice box at start when more than one program can run; the games found where GOG put them;
  `dsun.ini` remembers the folders, the mod's folder, the window's size and full screen
  (`window=`, `fullscreen=`, `scale=`).
- The Obsidian Edition mod built in (`build/ds1o`): the mod's patched game and its resident
  helper lifted together; its Loader starts the program and reads it; its dice match DOSBox's.
- Lifted against the mod's 2.17.1 helper (`entries/ds1o-11675dcf`): the psionic picks at
  creation on the program (`DS_RULES`, the mod's rule switches as its Loader sets them; the real
  return address under the grant routines' frames); `tools/converge_mod.sh` runs four scripts
  side by side and keeps every helper address a run finds; a fourteenth suite case, `mod-done`.
- Lifted against the mod's 2.19.2 helper (`entries/ds1o-9c71bfc7`): `DS_RULES` finds the
  helper's header by `DSCLOGv` and its version letter (2.18's is `DSCLOGve`); a fifth convergence
  run, the arena's scripted bout to its end; the convergence keeps only the helper's segment.
- Lifted against the mod's helper after its code audits (`entries/ds1o-704822a3`): the helper's
  routines read from nasm's map (the listing had stopped showing them, and the build fell back
  to an old table without a word); the helpers' tails counted as their code.
- Wake of the Ravager with the Obsidian Edition (`build/ds2o`): the mod's patched sequel and
  DSCLOG2 lifted together, one overlay module below the video memory to make room, the CD on F:;
  a button in the choice box, `--game <ravager> --cd <mod>/dos` from the Loader; a suite case,
  `wotr-mod-start`, to Tyr. Compared with DOSBox past it: a fight, saves both ways, the
  inventory, a level up; two faults fixed on the way (a fight stalled at DSCLOG2's last-arrow
  check, taken for a cut instruction; the inventory's ability scores blank, the game's printf
  handlers reached through a table the finder now reads). The dice log as DOSBox's: the call
  sites whose return address the helper reads push the real one (`dice_return_sites`), so
  each attack's roll, initiative, whose turn, a level up's hit points and the fight's summary
  show here too, in both games.
- The mouse: SDL's logical coordinates, a queue with a 60 ms hold for the games' polling, the
  middle button for the mod's map drag; keys; F11 for full screen.
- Lifted against the mod's helpers of 28 November, after its #338 and DSCLOG2's FAR_NEAR fix
  (`entries/ds1o-f5ac075c`, `entries/ds2o-d4476dff`); a Shattered Lands fight and inventory
  played with the Loader attached, which `converge_mod.sh` does not reach.
- Lifted against the mod's sequel helper with Shattered Lands' brief message box (its pull
  request 372, with 374's save pages: `entries/ds2o-ce01bc40`, converged in three rounds); played:
  a notice's wait 0.04 s, on screen 0.04 to 0.06 s (ONLY ACTIVE CHAR CAN CAST on the USE screen,
  F5's GAME SAVED), the options' MESSAGE DELAY slider adding its time (50: 3.06 s), Space and a
  click closing it at once. Not yet working: the sequel's LOAD SAVED GAME window with 374's page
  buttons (no function at 48396 from its page_buttons, then a stack overflow).
- A text error screen that waits for a key; `dsun.log` beside the program; a crash handler that
  writes the call chain and the addresses for the next build.

- MT-32 music through Munt's mt32emu, with the player's own ROMs (`mt32roms=` in dsun.ini):
  an MPU-401 at port 330h, the games' own MT-32 driver, the output mixed with the digital sound.

**Faults found and fixed along the way** (docs/STATUS.md has each)
- The mod's least-scores patch's `call .here / pop si` was lifted as a call, and the creation
  screen's die routine returned with the stack ten bytes high (Obsidian Edition 2.17.1).
- The helper's rules were never on without its Loader, and DONE's grants were taken for START
  GAME's: no weapon window, no psionic picks (2.17.1).
- Interrupts and the mouse polled on time in loops the lifter's tick points miss.
- The mod's helper spans the text screen; the text-mode support no longer clears it.
- The helper's jumps into the middle of a routine (RECALL) enter it there; the call sites it
  reads return addresses from push real ones (the party in view after a fight).
- Wake of the Ravager's clock stood still: the sound library's timer routine that chains to the
  BIOS's INT 8 was taken for code built on the stack and never lifted, so the mod's M map never
  closed (its keys and waits are timed by the clock). The stack test now applies only when SS is
  the data segment.
- In the mod's helper, the code after a near CALL inside a lifted function is a way back from a
  routine that left by a pushed address (TAIL_CALL, TAIL_GO), not a function of its own (lifted
  as one, Shattered Lands' fountain fight went astray at its start).
- Whirlwind on the mod's sequel cast and did nothing: DSCLOG2 rewrites the game's words at start-up
  to point at its copy of the areas' table, and the lifter had baked the old ones into the C; those
  words are now read from memory (`smc_words`, `smc_reads`), and Whirlwind does as in DOSBox (#16).
- Windows: files opened in binary mode, a temp file where tmpfile() fails, the mouse not scaled
  twice.

**Tooling**
- `tools/build_all.sh`, `tools/entries.sh` (the converged entry lists kept per build and per
  helper release), `tools/converge_mod.sh`, `tools/package_windows.sh`, a regression suite
  (`tests/run.py`, fifteen cases, the mod's included) and a GitHub workflow for it.
