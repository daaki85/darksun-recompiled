# Status

Where Dark Sun Recompiled stands. What changed when is in [CHANGELOG.md](../CHANGELOG.md); how the
work got here, phase by phase, is in [research/STATUS-HISTORY.md](research/STATUS-HISTORY.md); what
comes next, by phase, is in [PLAN.md](PLAN.md).

## The release

The latest release is the **0.3.5 alpha** (for Obsidian Edition 3.0.5): a Windows zip,
a Linux tarball and a Linux AppImage. Each builds a game from the player's own GOG copy on its first start
([RELEASE.md](RELEASE.md)). What each brought is in its notes ([0.3.5](releases/v0.3.5-alpha.md), [0.3.4](releases/v0.3.4-alpha.md), [0.3.3](releases/v0.3.3-alpha.md), [0.3.2](releases/v0.3.2-alpha.md), [0.3.1](releases/v0.3.1-alpha.md), [0.3.0](releases/v0.3.0-alpha.md), [0.2.7](releases/v0.2.7-alpha.md), [0.2.6](releases/v0.2.6-alpha.md), [0.2.5](releases/v0.2.5-alpha.md), [0.2.4](releases/v0.2.4-alpha.md), [0.2.3](releases/v0.2.3-alpha.md), [0.2.2](releases/v0.2.2-alpha.md), [0.2.1](releases/v0.2.1-alpha.md),
[0.2.0](releases/v0.2.0-alpha.md)).

## The games

| | Plays | Played through on the program | Regression cases |
|---|---|---|---|
| Shattered Lands (GOG 1.10, `DSUN.EXE` 611,408 bytes) | the intro, menu, character creation, the arena, saving and loading | the arena and the slave pens (the plain game) | intro, menu, start, walk, create, save1-write, save2-load |
| Shattered Lands with the Obsidian Edition | as above, with the mod's helper, the Loader attached | into the sewers as far as the Tari warren; a rest and a fight at the fountain (29 and 30 November) | mod-recall, mod-spread, mod-done, mod-game-menu, sl-mod-board-spells, sl-mod-board-psionics, sl-mod-board-weapons, sl-mod-board-class-change, sl-mod-board-psionicist-back |
| Wake of the Ravager (GOG 1.1, `DSUN.EXE` 634,416 bytes) | the intro, menu, START GAME, the first scene in Tyr, its CD music | the first conversation in Tyr | wotr-intro, wotr-start |
| Wake of the Ravager with the Obsidian Edition | as above, with the mod's helper | through the Templar quarter to Kalaobuta's fight (30 November) | wotr-mod-start, wotr-mod-recall, wotr-mod-board-spells, wotr-mod-board-psionics, wotr-mod-board-weapons, wotr-mod-board-class-change, wotr-mod-board-psionicist-back |
| The character transfer (`CHARTRAN.EXE`) | carries a Shattered Lands party into the sequel's roster | the arena party, byte for byte as DOSBox | transfer |

Two kinds of evidence are in the table, and they answer different questions:

- **Played through** says how far a player has got in each game on this program. Past those stretches only parts have
  been tried, with the mod and from saves made for it (24 and 25 December, the
  [mod's play logs](https://github.com/daaki85/darksun-obsidian-edition/tree/obsidian-edition/playtest/logs)). In Shattered
  Lands: the Grey Isles' and Draj's maps, talks and some of their fights, rests, some thirty spells, a shop and trips by the
  world map. In Wake of the Ravager: a thieves' fight and an inn's paid night in Tyr, a party brought over by the mod's
  Loader, and a look at a few areas further on.
- **Regression cases** are the automated runs that compare the program with DOSBox. With the music
  devices' two (`mt32-port` and `gus-port`) there are twenty-six in all (`tests/run.py`).

**The wide view** (on by default; `DS_WIDE=0` gives the original 4:3 picture): a 16:9 map in both
games, the mouse wheel zooming it from 2x to 5x, and wide layouts for talks, the inventory, shops,
character creation with the mod (its board picks a new character's spells, psionic powers and weapon
specialties before DONE), and every other window ([WIDE-SCREENS.md](WIDE-SCREENS.md),
[SHATTERED-LANDS-WIDE.md](SHATTERED-LANDS-WIDE.md), [RAVAGER-WIDE-MAP.md](RAVAGER-WIDE-MAP.md)). Play: the
owner has played it on Windows in both games with the mod (the arena guard fight, the sequel's
merchant). Tests: the regression cases run the classic picture, but for the wide creation board's eight
(`*-mod-board-*`, `DS_WIDE=1`). The wide view has its own unit checks (`tests/wide_*`) and pointer tests ([POINTER-TESTS.md](POINTER-TESTS.md)).

**Memory.** The overlays' code runs from above the first megabyte and the game's big blocks
(its picture pool, sound buffers, the drivers) come from the upper memory that frees, so both games
have more free memory than in DOSBox with a map open (with the mod, Shattered Lands about twice as much,
Wake of the Ravager over four times: [DESIGN.md](DESIGN.md), "The pipeline").
Played on it so far: the regression cases and the scripted runs in the pull request that made it.

**Windows and Linux.** The owner plays both games with the mod on Windows. CI builds the Windows zip
and starts each game from it, and builds the Linux download, starts it on Ubuntu and Fedora and builds
Shattered Lands with it.

## The checks

What is held against the original, and how ([RELEASE.md](RELEASE.md), "The checks", says when each runs):

- Every instruction form in both games' code segments, lifted alone and run against Unicorn's x86
  (`tools/difftest.py`).
- The stack audit (`tools/lift.py --spcheck`): nothing but known-good idioms in either game.
- The dice against DOSBox: the same scripted arena fight, roll for roll, with the clock pinned
  (`tools/dosbox_compare.sh`).
- The picture against DOSBox: a grab of the same scene matches pixel for pixel but for what moves.
- The character transfer against DOSBox: the same `CHARSAVE.GFF`, byte for byte.
- The sound's levels against DOSBox 0.74: the same sounds of both games within 0.02 dB, the volume
  bar's sixteen steps to the sample, the CD's music within 0.06 dB and the FM music within 0.2 dB
  ([DESIGN.md](DESIGN.md#how-loud-dosboxs-levels)).
- The mod's builds: each helper version's entry lists are saved under `entries/`, so a build with the
  mod finds every routine on its first start ([DESIGN.md](DESIGN.md), "The mod").

## Open

- **MT-32 and Gravis UltraSound music**: built, and checked to find their drivers and send them the
  game's MIDI (with the player's ROMs or patches), but not yet heard through a real device.
- **A volume for the CD's music**: its tracks play at the level they were recorded at, as in GOG's
  DOSBox 0.74, which gives a CD no volume control either (the card's mixer never touches it there).
- **Further into either game**: past the stretches above, each area not tried yet may reach routines the
  build lacks. The program then offers to build the game again (**Just launch** plays on with the
  build you have), and `misses.txt` names what to add.
- **Freezes**: a wide map pass that runs away is stopped and named in `dsun.log`. With the mod's
  Loader, a freeze report is written from the program's status record ([DESIGN.md](DESIGN.md)).
