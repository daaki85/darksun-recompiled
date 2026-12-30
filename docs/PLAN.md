# Plan of action

The order: make Shattered Lands fully playable, prove it plays exactly like the
original, sound, something players can install, the Obsidian Edition, Wake of
the Ravager, both games in one program. Each phase ends with a test it must
pass. STATUS.md says where the work stands.

Where each phase stands (30 December 2026; the detail is in [STATUS.md](STATUS.md), the changes in [CHANGELOG.md](../CHANGELOG.md)):

| Phase | Where it stands |
|---|---|
| 0 Prototype | Done |
| 1 Shattered Lands playable | In progress: the arena, the pens' fights, saves, and with the mod the sewers' first stretch from a save. The walk out of the pens is not scripted yet |
| 2 Prove it is faithful | In progress: the difference tester and the dice against DOSBox are done. No playthrough of a whole game yet |
| 3 Sound | Built (FM, digital, MT-32, Gravis UltraSound). MT-32 and Gravis wait for a listen on real devices |
| 4 Something players can install | Released as alphas: a Windows zip, a Linux tarball and a Linux AppImage. Each game is built on the player's machine ([RELEASE.md](RELEASE.md)) |
| 5 The Obsidian Edition | Route A built (`ds1o`), and the mod is in the download from 0.3.0 |
| 6 Wake of the Ravager | Built and in play in Tyr, with the mod as far as Kalaobuta's fight (`ds2o`) |
| 7 One client | One program built, the transfer utility translated. A party with the mod crosses with the mod's Loader instead |
| 8 Shattered Lands figures in Wake | Done by the mod's Loader, for DOSBox and this program alike (its rewritten picture files) |
| 9 Optional improvements | Begun with the wide view ([WIDE-SCREENS.md](WIDE-SCREENS.md)) |
| 10 Wake of the Ravager's colors | Shipped in 0.3.4 and 0.3.5, and grown to both games ([what shipped](#what-shipped)) |

## Phase 0: Prototype (done)

Overlays loaded at build time, function finder, translator driver, emulated PC
(DOS, BIOS, VGA, timer, mouse, XMS); the Miles sound drivers translated too;
the intro plays (SSI logo, AD&D screen).

## Phase 1: Shattered Lands playable

- Past the intro to the title menu, character creation, loading a save, the
  slave pens and arena in Draj.
- Close the gaps in the found code: misses are logged; only real entry points
  among them are kept.
- Routines that need special treatment, as they turn up.
- Keyboard, the mouse cursor, palette fades, saving.
- Scripted runs (keys and clicks on a timeline) for each step, kept as
  regression tests (`tests/`).
- **Done when:** a scripted run creates a party, walks out of the pens, fights
  the first arena battle, saves and reloads.

## Phase 2: Prove it is faithful

- pcrecomp's difference tester over the translated instructions (every flag and
  register against a CPU emulator), with attention to the 32-bit forms.
- A whole playthrough with the stack audit (`--spcheck`) reporting nothing.
- The same scripted inputs on the original in DOSBox and here; screens and game
  memory compared at checkpoints. The Obsidian Edition's dice log is the
  strongest check: the random-roll sequences must be identical.
- Every region in a checklist.
- **Done when:** a whole-game playthrough matches DOSBox and nothing unexplained
  is logged.

## Phase 3: Sound

- FM music: the register writes the translated music driver already makes go to
  an OPL3 emulator (Nuked OPL3; Exhume's MIT audio layer is the model), timed
  by the game's 120 Hz sound timer.
- Digital sound: the Sound Blaster DSP, DMA and IRQ 5, so the translated
  digital driver runs for real.
- Optional: MT-32 (the player's own ROMs, Munt) and General MIDI.
- **Done when:** music and effects play in sync, and the intro is timed by real
  playback.

## Phase 4: Something players can install

- Windows build (MinGW cross-compile) and Linux build.
- 4:3 integer scaling, fullscreen, optional CRT filter, a settings file, save
  folder handling.
- Distribution per the owner's decision (29 November 2026: a builder that translates the
  player's own GOG files; no translated code is shipped), plus CI.
- **Done when:** a player with the GOG game is running it on Windows in a few
  clicks.

## Phase 5: The Obsidian Edition

- Route A (fastest, the mod unchanged): apply its patches to DSUN.EXE before
  the build. They are byte replacements at file offsets (`Patch(name, offset,
  original, replacement)` in `gamepatch.py`, applied by `patched()`), so
  `build_image.py` takes the patched file as it is, overlays included; the
  `INT nn` instructions they plant go through the runtime's vector table to
  whatever handles them. DSCLOG.EXE (the helper, a DOS program) is translated
  as a second image, loaded above the game as DOS would, and its install code
  run first, so its hooks are in the vector table when the game starts. The
  memory pressure that shaped the helper goes away, since the overlays no
  longer use conventional memory.
- The Loader: replace DOSBox memory scanning (`process.py`, `guestmem.py`)
  with direct access to the runtime's memory; the window stays.
- Route B (later): each patch becomes a C hook.
- **Done when:** the mod's test suite passes and its dice log matches a DOSBox
  run of the mod.

## Phase 6: Wake of the Ravager

- `build_image.py` and the finder take its DSUN.EXE as they are; the native
  stand-ins for its overlay manager use OpenDS's addresses.
- The CD: the files in `game.gog` through an emulated MSCDEX; the 40 CD audio
  tracks from GOG's OGG files.
- Voice and effects through the Phase 3 Sound Blaster.
- Functions matched between the two games to carry names and fixes across.
- **Done when:** Phase 1 and 2's tests pass for Wake of the Ravager.

## Phase 7: One client

- One program and launcher with both games, one runtime.
- Party transfer (`CHARTRAN.EXE`, translated or reimplemented), including the
  mod's additions. (Translated: built in as `ct`, started with
  `--transfer`; the mod's additions are not covered.)
- The mod's rules shared, an address table per game.

## Phase 8: Shattered Lands figures in Wake of the Ravager

Examined in [FIGURES.md](research/FIGURES.md). A resource-override layer between the game and its GFF files, a table mapping
each sequel figure to its Shattered Lands equivalent, and handling of the size
difference (the sequel's figures are larger).

## Phase 9: Optional improvements

Higher frame rates where the engine allows, upscaled art, quality-of-life
features through the C hooks. The first is the wide view (December 2026): the map at 16:9 around the
original view, with a zoom, and wide layouts for the game's screens
([WIDE-SCREENS.md](WIDE-SCREENS.md)).

## Phase 10: Wake of the Ravager's colors

### What shipped

The wide view with the mod draws in more than 256 colors, in both games (the owner's choice, 2026-12-28):

- night, dusk, rooms and flame light in full color ([how](SHATTERED-LANDS-WIDE.md#helper-lighting-and-image-identification));
- Shattered Lands' colors for the party on the sequel's map, and the sequel's lighter look
  ([how](RAVAGER-WIDE-MAP.md#native-sprite-drawing));
- Shattered Lands' colors in the sequel's windows ([how](WIDE-SCREENS.md#shattered-lands-own-colors-in-the-sequels-windows-2026-12-29));
- soft shade, dust and see-through figures ([how](SHATTERED-LANDS-WIDE.md#soft-shade-dust-and-see-through-figures));
- the magic items' shine ([how](WIDE-SCREENS.md#the-magic-items-shine-2026-12-29));
- richer map colors ([how](SHATTERED-LANDS-WIDE.md#richer-map-colors));
- shadows that follow the clock ([how](SHATTERED-LANDS-WIDE.md#moving-shadows));
- talk portraits and inventory paintings ([how](WIDE-SCREENS.md#painted-pictures-2026-12-30)).

The releases' [notes](releases) say which came when.

### What remains

No further step is decided. The wide view did these jobs in another way than the proposal below, whose table between the DAC and the screen
was not built.

### The proposal of November 2026

Kept as it was written, before the work began.

The owner's choice (2026-11-27): Wake of the Ravager keeps its own colours in
the DOSBox mod, and matching them to Shattered Lands is a job for this program.
Measured against Shattered Lands, the sequel is darker and has more contrast:
its shadows go to near black, and its shared colours are pure hues stepped down
to black. Shattered Lands is lighter, warmer and dustier. The two games number
their 256 colours differently, so Shattered Lands' palettes can't simply be
used in the sequel. No palette slot is free in every area either (a count over
every picture, the redrawn figures included), so there is no room in the 256
for Shattered Lands' interface greys.

- **A tone grade, applied where the picture goes to the screen.** A table
  between the DAC and the screen in `vga_render` (`runtime/vga.c`) lifts the
  shadows and warms the coloured entries. The "medium" grade from the mod's
  research maps lightness 0, 15, 47, 85, 100 to 8, 28, 60, 89, 100 and adds up
  to +6 b (Lab) to coloured entries, which brings the sequel to Shattered
  Lands' lightness. Every picture keeps its relative colours: the sequel's art,
  the redrawn figures and the portraits move together. It is a setting the
  player can turn off, with the stock palette written unchanged to the DAC.
- **Exact Shattered Lands interface colours.** A layer beside the 8-bit screen
  records which palette each pixel was drawn in. Hooks on the lifted picture
  routines set it: Shattered Lands' palette (its PAL 1000) for the Shattered
  Lands interface art, the area's palette for the rest. `vga_render` then looks
  each pixel up in its own palette, so the interface shows Shattered Lands'
  exact colours with no rounding to the sequel's. Fades, colour cycling, and
  the mod's dust and shadow tables (which rewrite pixels by index) must carry
  the layer along.
- **Depends on:** Wake of the Ravager playing in this program well past the
  start of Tyr (Phase 6), and the mod carried over (Phase 5). The tone grade
  can come first; the palette layer is weeks of work. The mod's sequel is now
  a build of its own (`ds2o`, 2026-11-28), so the grade goes in for that build
  (`g_game` tells `vga_render` which game it draws) without touching the plain
  sequel's or Shattered Lands' colours.
- **Not covered:** the look of the sequel's map art itself (its clean whites
  and crisp reds). No palette change reaches that.

## Risks

- Subtle translation bugs across ~180,000 instructions (Phase 2).
- Timing-dependent code (waits on the music, loops that count port reads).
- DSCLOG relies on exact real-mode behaviour (the stack frames it rewrites
  around the overlay manager); some of it becomes unnecessary and needs
  adjusting.
- Distribution law: the owner's decision.
