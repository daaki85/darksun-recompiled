# Plan of action

The order: make Shattered Lands fully playable, prove it plays exactly like the
original, sound, something players can install, the Obsidian Edition, Wake of
the Ravager, both games in one program. Each phase ends with a test it must
pass. STATUS.md says where the work stands.

Where each phase stands (29 November 2026; the detail in STATUS.md): 0 done; 1 in progress (the arena,
the pens' fights, saves, and with the mod the sewers' first stretch from a save; the walk out of the pens not yet scripted); 2 in progress (the difference tester
and the dice against DOSBox done, no whole-game playthrough); 3 built (FM, digital, MT-32), awaiting
listening on real devices; 4 in progress (the Windows zip; no release yet, see RELEASE.md); 5 route A
built (`ds1o`); 6 built and in play to Fayina, with the mod (`ds2o`); 7 one program built, the transfer
utility translated (a mod party crosses with the mod's Loader instead); 8 done by the mod's Loader for
DOSBox and this program alike (its rewritten picture files); 9 and 10 not started.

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
- Distribution per the owner's decision (prebuilt programs containing translated
  code, or a builder that translates the player's own GOG files), plus CI.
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

Examined in [FIGURES.md](FIGURES.md). A resource-override layer between the game and its GFF files, a table mapping
each sequel figure to its Shattered Lands equivalent, and handling of the size
difference (the sequel's figures are larger).

## Phase 9: Optional improvements

Higher frame rates where the engine allows, upscaled art, quality-of-life
features through the C hooks.

## Phase 10: Wake of the Ravager's colours (long term)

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

### Implementation notes for the interface layer (after visual review and Phase 6)

- Trace the lifted BMP/ICON decoders and their opaque and transparent blitters
  from inventory, portrait and dialogue draws. Start with the preloaded
  picture draw at 5F0h:0098h, the figure draw at 1D40h:3BECh (FIG_KEEP),
  and the helper’s panel_blit. Verify coverage on each screen. Identify
  imports from the mod’s ravui resource mapping and retain their original
  SL indices before its nearest-colour conversion. Mark only pixels the blitter actually
  writes. Tile, figure, text and fill routines must set the destination tag too.
- Keep tags beside the indices on work surfaces and all four VGA planes.
  Carry them through clipped blits, save/restore, scrolling and VGA latch
  copies. Page flips select the matching tag page. Transparent pixels keep
  the destination tag.
- Load SL PAL 1000 from the player's installation. Keep area and interface
  display tables separate. Trace the fade and cycle routines so fades apply
  to both tables from their own base colours and cycles update the owning
  palette. Select the table at scanout; apply the tone grade to area pixels.
- For dust and shadows, read the destination tag before remapping its index.
  Build each effect's remap in its own palette and keep the source pixel's
  tag with the new index. Check panel save/restore over a cycling or shadowed
  background, a page flip and a full fade in both directions.

## Risks

- Subtle translation bugs across ~180,000 instructions (Phase 2).
- Timing-dependent code (waits on the music, loops that count port reads).
- DSCLOG relies on exact real-mode behaviour (the stack frames it rewrites
  around the overlay manager); some of it becomes unnecessary and needs
  adjusting.
- Distribution law: the owner's decision.
