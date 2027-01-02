# Changelog

What changed, newest first. The dates are the commits'.

## Unreleased

**Your saves come back after an area test that was cut short in another version** (with the Obsidian Edition, both games). While you test an area from the area
editor, that version of the mod keeps your saves in its folder. If the test was cut short in a version you had been asked about before, the new version
started without a word, and the game still had the test's saves. Now a message tells you, and **Old version** starts that version, which puts your
saves back. It comes before anything else is asked. No save was lost before. **Dev**: `older_mods`, `ask_to_finish` and `settle_older_mod` in `runtime/main.c`;
`tests/unit/test_mod_beside.py`.

## 0.3.9 alpha (2 January 2027; for Obsidian Edition 3.0.9)

**Not now is no longer a crash** (with the Obsidian Edition, both games). Answering **Not now** before a game's first build closed the program as if it had
failed, and the mod's Loader wrote a crash report. A build that fails is still reported (the mod's issue 2121). **Dev**: `g_build_not_now` in
`runtime/build.c`; exit code 0, but still 1 with `--build-only`; `test_not_now_ends_well` in `tests/unit/test_build_choice.py`.

**A spell scroll's box says what it is** (Shattered Lands with the Obsidian Edition, the wide screen). It had the words of a letter or a map, because the
story's scrolls have the same name. Each now has its words, side by side in one pack too (issue 579). **Dev**: `TXT1` in the Loader's item file, `blurb_of_box`
in `runtime/wide_screens.c`; `tests/wide_item_rows.c`.

**A fight no longer stands still on an arrow** (Shattered Lands with the Obsidian Edition, the wide screen). With the combat log open, an arrow, a thrown
weapon or a spell shot at someone far off could hang in the air, and the fight with it, for as long as the pointer rested at the edge of the window or the map
was held with the wheel. It lands now. In Wake of the Ravager it only lost its way for a step. **Dev**: `scroll_centre` in `runtime/wide.c`;
`tests/wide_rim_aim.c`. Played in both games at 1920x1080.

**You can play a new version without copying anything from an old one** (with the Obsidian Edition, both games). The screen after an update has a new button,
**Start fresh**. It plays the new version with nothing copied, leaves your old versions as they are and doesn't ask about them again. You can still [copy your
files later](docs/PLAYING.md#starting-fresh). The list of old versions says more clearly what it asks. **Dev**: `which_older_mod`, `settle_older_mod` and
`carry_older_mod` in `runtime/main.c`, `picker_ask_of` and `picker_list` in `runtime/picker.c`, `--fresh` in `tools/carry_mod.py`;
`tests/unit/test_mod_beside.py`.

**Bags open faster** (both games, with and without the Obsidian Edition). A bag in the inventory stands shut for a moment before it opens. The games mean that
to take 0.2 seconds, but it took about 0.65 on a player's computer. It is 0.2 seconds again, and so is the moment a bag takes to close. Other short waits of the same
kind in the games, such as the ones in fades, are kept to their length by the same change. **Dev**: the games count retraces on port 3DAh, and those that passed while the
program worked between two reads were lost; `vga_was_away` in `runtime/vga.c` shows them at the next reads. `tests/vga_retrace.c`.
Played at 1920x1080 in both games.

**The walk arrow comes back after a rest or a wait at a fire ring** (with the Obsidian Edition, both games), so the game no longer stays paused on
the eye. The mod's new helpers have their entry lists. **Dev**: `entries/ds1o-61dc9620`, `entries/ds2o-89e1f972`. Played at 1920x1080 in both games.

**The mod's new helpers have their entry lists** (with the Obsidian Edition, both games): a thief of several classes counts the CON bonus on the tenth hit die,
a Scholar's Acid Arrow is 1 worse to hit in Wake of the Ravager too, and NO KIT no longer locks the other kits. **Dev**: `entries/ds1o-9913bff8`,
`entries/ds2o-54fd1427`.

**The HD-2D view, an option** (both games with the Obsidian Edition). Walls, trees and tents stand up in 3D, and you see the map from an angle, with shadows
that follow the sun. **F7** goes from one angle to the next, and one of them is the normal view. It is off at first: turn it on with **HD-2D view** on the Options
tab of the mod's Loader. The first start with it takes up to two minutes longer, because the program makes the 3D maps from your game files. It needs a
graphics card with OpenGL 3.3. The view is by ElWardoLoco, Preserver Engine project. **Dev**: `runtime/wide_hd2d.c`, and `tools/hd2d/`, which cuts the areas;
`DS_HD2D`; the builders carry NumPy 1.26.4 (`tools/fetch_numpy.sh`).

**Every item box has the item's whole name for its title and the item's text, in both games** (with the Obsidian Edition, wide view). Meteor Metal's box said
"Hands Meteor" and "Material Metal" under an empty title, and a bow from the Rainbow spell was titled "2 HANDED +2 RAINBOW" (issues 562 and 563).
**Dev**: `item_board` in `wide_screens.c`, `tests/wide_item_rows.c`. Played at 1920x1080 in both games.

**Stereo sound and an underground echo**, in both games. Attacks, screams and spells are heard from their side of the picture, and those farther away are
quieter. Sounds echo a little in caves, mines, tunnels and sewers. `stereo=0` and `echo=0` in `dsun.ini` turn them off, or the mod's Options tab. Each game is
built again once. ElWardoLoco's decompile gave the list of the places that play a sound. **Dev**: `runtime/sound_place.c`, `PORT_SOUND_FROM` (`SOUND_FROM` in
`tools/lift.py`), `DS_BUILD_CODE` 6, `DS_SOUND_STATS=1`; test `sound_place`. ([How it works](docs/DESIGN.md#where-a-sound-comes-from).)

**Neither game stops at its start with "DSP Detect Fail" any more** on a busy computer (exit code 26). Each plays four bytes to look for its sound
card. The sound device's thread could take one of them before their count was set, and then the card never answered. **Dev**: `start_play` in `runtime/sb.c` lets
the device's thread in last; `tests/sb_dsp.c`. The gap was always there, and the stereo sound made it wider: checks of 0.3.9 fell into it in both games.

**Docs: which key stops the animations.** F6, with the mod in both games and in Wake of the Ravager without it. Shattered Lands without the mod has them on A,
since its F6 only draws the view again, as in the original (issue 549). The villagers at work never stop, in the original too.

**A psionicist's Flesh Armor goes by the roll of its power check** (with the Obsidian Edition, both games): AC 9 to 2, as everyone else's. The mod's new helpers have their
entry lists. **Dev**: `entries/ds1o-f6abf123`, `entries/ds2o-f9ac5e81`. Played at 1920x1080 in both games.

**Psionic picks skipped at a level up come back at the next load** (with the Obsidian Edition, both games). The mod's new helpers have their entry lists.
**Dev**: `entries/ds1o-bfd9d0ad`, `entries/ds2o-b5c8b252`. Played at 1920x1080 in both games.

**A Mind Warrior picks 1 psionic power at each new level and has its full PSP** (with the Obsidian Edition, both games). On the wide creation board a new one
picks 9 in Shattered Lands and 13 in Wake of the Ravager, and the PSIONICS button is marked done after the last. **Dev**: `entries/ds1o-d43acb0a`, `entries/ds2o-6c8d4f8d`;
`wide_creation.c`'s powers due; the cases `sl-mod-board-mind-warrior` and `wotr-mod-board-mind-warrior`. Played at 1920x1080 in both games.

**Thieves learn Juggling and Close-quarter Fighting, and five thief kits change** (with the Obsidian Edition, both games). The mod's new helpers have their entry lists.
**Dev**: `entries/ds1o-8eaa920c`, `entries/ds2o-142297ed`. Fights played at 1920x1080 in both games.

**The lotulis and the double spear are two different weapons** (with the Obsidian Edition), in both games: the double spear's extra attack and twirl, and
the lotulis' parry. The mod's new helpers have their entry lists. **Dev**: `entries/ds1o-9511554e` and `ds2o-c74ec3f8`. Played at 1920x1080.

**Wake of the Ravager's last battle no longer closes the program when the Tarrasque dies** (with the Obsidian Edition, issue 547). Any blow or spell that
killed it in 0.3.8 ended the game with "Stack overflow!", and everything since the last save was lost. Your game is built again once after the update.
**Dev**: `masked_arms` in `tools/find_funcs.py` reads a switch whose index is masked, not compared (Obsidian Edition 3.0.8's `tarr_facing`);
`--every-switch` makes the build scripts, and so the checks, fail on any switch that is not read. `DS_BUILD_CODE` is 5. Played at 1920x1080.

**The Tarrasque's dying roar shakes the screen** (Wake of the Ravager), as in the original. Most of the shaking didn't show. With the Obsidian Edition the
scene's pictures also stay long enough to be seen. **Dev**: `runtime/vga.c` follows the card's panning by single dots (`pel_pan`) for the game's own screen,
not for the wide map; `tests/vga_inks.c`. Played at 1920x1080.

**The Tarrasque's death and the breaking of the Elder Brain's tank play on the wide map** (Wake of the Ravager, the wide screen; Daaki, 2027-01-02). The window
jumped from the wide map to the game's small screen for them, and the first half a second of each scene was hidden. Now the map stays where it was, the scene is
drawn over it and its shaking moves the whole window. When the Tarrasque bursts at you, that fills the window, with no black at its sides. The HD-2D view shows both scenes too.
**Dev**: `map_scenes` in `tools/lift.py` marks the two routines, `map_scene` in `runtime/wide.c`, `wide_vga_steady` and `wide_vga_shaken`; `tests/wide_rest.c`,
`tests/vga_inks.c`. Played at 1920x1080.

**Thieves learn from spellbooks in Wake of the Ravager** (with the Obsidian Edition). The mod's new helper has its entry list. **Dev**: `entries/ds2o-a15e9d0c`.
Played at 1920x1080.

**Fifteen of Wake of the Ravager's items shine as the others do** (with the Obsidian Edition): the Belt of Might, the Lyre of the Winds, Promere's Armor, the Sling +1 and
some bracelets and potions. Their packed pictures end with a run that goes past the picture, so the program left them to the game, without the new shine. That run is
now cut short. **Dev**: `runtime/picture_unpack.h`, `tests/picture_unpack.c`. Played at 1920x1080.

**The first build's message no longer says "only this once".** An update can make the game again. It says: "It takes a few minutes. You may have to do it
again after an update." (Codex's writing review, the mod's issue 2075). **Dev**: `tests/wide_item_fit.c` has the cahulaks' text in its new spelling.

## 0.3.8 alpha (1 January 2027; for Obsidian Edition 3.0.8)

**What is new in Obsidian Edition 3.0.8 works here too** (with the mod). Proficiencies for gladiators, rangers, thieves, fighters and psionicists; kits and
weapon specs for the people you fight; a half-giant Brute with a great axe or a great sword in each hand; a check of Strong Draw for every arrow; the
Grey Isles' harder creatures; and **I** and **U**, which close their screen again even if you pressed them while a map was loading. [The mod's
notes](https://github.com/daaki85/darksun-obsidian-edition/releases/tag/v3.0.8) tell about each. **Dev**: an entry list for each of the mod's new helpers:
`entries/ds1o-7d3f414a`, `ds1o-79b9c751`, `ds1o-5ce47e83`, `ds1o-76da2b1c`, `ds1o-39689f12`, `ds1o-0cf70485`, `ds1o-8f4b37ce` and `ds1o-2e2c189c`, and for the sequel
`ds2o-78513924`, `ds2o-8ebb0700`, `ds2o-4fbce964`, `ds2o-312868ca`, `ds2o-0c79a9db`, `ds2o-e7cf71a3` and `ds2o-b4ec1cc1`. Strong Draw,
the kits, the Brute and the creatures were played at 1920x1080.

**A game started twice is told as that** (the mod's issue 2068). With a game of the same mod folder open, a second start could say that the mod's Loader had
stopped with an error, or blame its Python. It says "A game is already running" now. **Dev**: `loader_said_busy` in `runtime/loader_start.c`, `LoaderBusy` in
`tests/unit/test_mod_contract.py`.

**Docs, after Codex's review of the guides** (the mod's issue 2058). START-HERE.txt and the guide say to copy the data folder too, if you use RecompLauncher
or `--data`, because the saves are in it. START-HERE.txt sends you to the mod's SAVES.md for the files to copy by hand, and no longer asks for both games
from GOG. The release notes' link to the upgrade checklist works again. The guide tells more clearly
how files from an older version of the mod are brought over, and the pictures of its first build show a game with the mod.

**Lanterns, torches and fires take less work at night** (both games with the Obsidian Edition, the wide screen). With **Lifelike light** on, working out the
light round a carried lantern takes much less time at each step. The picture is the same, dot for dot. **Dev**: `runtime/wide_shed.c` lays a light a row
at a time, `feet_of_walls` in `runtime/wide.c`, `no_wall` and `doorway` in `runtime/wide_walls.c`; `[wide-light]` and `[wide-colors]` in `DS_WIDE_STATS=1`;
`tests/wide_shed.c`, `tests/wide_rays.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#lifelike-light).

**The program shows its version, and asks for a missing game with GOG's installer too.** The version is at the foot of the picker and in the first lines of
the log. With the Obsidian Edition, a click on a game opens a box when the other game isn't found: **Pick folder** or **Pick installer**. Before, the
Loader asked, and took a folder alone. When the mod's folder is missing or its Loader doesn't start, the message says to unzip the release again, whole, into a new
folder. `START-HERE.txt`, the first steps on one page, is in every download. **Dev**: `release_version` in `runtime/build.c`, `ask_other_game` and
`loader_finds_other` in `runtime/main.c`, `tools/find_other_game.py`, `tests/unit/test_find_other_game.py`.

**The guides and the picker in plainer words.** PLAYING.md says each thing once. One table has the wide view's switches, with how to set each, another the
settings in `dsun.ini`, and the keys and messages it lacked are in. START-HERE.txt has its steps in the order you meet them. The picker says that the
Obsidian Loader keeps "mod items, kits and chosen weapons" (it said "specialties"), and the guides name weapon specs and weapon expertise as the mod's manual
does. The pictures that show the changed lines are new, and so are the README's two night pictures. **Dev**: `tests/wide_item_fit.c` has the cahulaks' new text.

**A creature's shadow fits it from the first** (Shattered Lands with the Obsidian Edition, the wide screen). For the first seconds after a long creature came
into view, it could have the shadow of another of its pictures, seen from the front while it stood sideways, and a piece of an old shadow could stay on the
ground. Now the borrowed shadow is the one that fits best, and an old one goes whole. **Dev**: `like_shadow` in `runtime/wide_shadows.h`, `FIGURE_DOWN` in
`runtime/wide.c`; `tests/wide_shadows.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md).

**Keys for the pages, and W, A, S and D to walk** (both games with the Obsidian Edition). On the map J opens the Journal, C the calendar, O the world map
and K the page of the keys. The same key closes the page, on any keyboard layout. W, A, S and D walk as the arrow keys do, but not in a fight. So outside a
fight **F6** stops the animations, no longer A. On a controller, RT and right on the D-pad open the Journal. **A held arrow key walks on** outside a fight, with
the mod or without it. Before, it took a single step. **Dev**: `own_key` in `runtime/calendar.c`, `walks_on` in `runtime/host.c`, `runtime/pad.c`; `entries/ds1o-946f5aea`, `entries/ds2o-3ed7dce0`; `tests/calendar.c`, `tests/pad.c`. Played in both games at
1920x1080.

**Light falls between the arena's bones** (Shattered Lands with the Obsidian Edition, the wide screen). The bone fence and the rocks threw the shadow of a
solid wall, and the shade that the game's artists drew beside them stayed where it was. Now each bone throws its shadow, by the hour, and the drawn shade is
gone. An open gate no longer throws the shut one's shadow. The same goes for the bone fences, rocks, crystals and cacti of the other maps outdoors.
**Dev**: `sun_shade`, `sun_unshade` and `pales` in `runtime/wide_sun.c`; `tests/wide_sun.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#moving-shadows).

**Menus follow the mouse again** (both games, the wide screen). In a window opened over another one, such as **Saves** in the game menu, the lit row
could stay behind for a second or more while the pointer had moved on. It depended on the moment the window opened, so it came and went. **Dev**:
`window_lifting` took each move of the lit row for a closing window when the picture was ahead of the game's window list; `keep_lead` in
`runtime/wide_windows.c`; `tests/wide_windows.c`.

**Long messages in the inventory keep their last letters** (both games, the wide screen). "CANNOT USE TWO HEAVY WEAPONS" and "CAN'T CHANGE LEADER IN COMBAT" lost
their ends, because the wide view's message bar is a little shorter than the game's. Such a message now has less space between its words. **Dev**:
`runtime/message_bar.h`; `tests/message_bar.c`.

**A night's rest goes fully dark in Tyr** (*Wake of the Ravager*, the wide screen). The glints of **Lifelike light** on the wet street did not fade with the
picture, so gray specks stayed on the street and in the windows for the last quarter second. **Dev**: `own_fade_left` in `runtime/own_colors.h`, `light_left` in
`runtime/wide.c`; `tests/wide_relief.c`.

**A game that you only downloaded from GOG can be played without installing it.** Click a game that isn't found yet, then **Pick installer**. The
program takes the game's files out of GOG's installer, which it never runs, into a folder you choose. So a computer that asks for an administrator
before it runs an installer can play too. **Pick folder** in the same box is what the click did before. **Dev**: `tools/unpack_installer.py`,
`ask_for_game` in `runtime/main.c`; the releases carry innoextract 1.9 (`tools/fetch_innoextract.sh`); `tests/unit/test_unpack_installer.py`.

**At night the street stays dark round a lit house** (both games with the Obsidian Edition, the wide screen). With the party in a house, the street outside
was as bright as the room; from the street, the rooms were as dark as the night. Each now keeps its light, wherever the party stands, and through a
window you see the light of what lies behind it. **Dev**: `light_places` in `runtime/wide.c`; `tests/wide_walls.c`, `tests/wide_light.c`.
[How it works](docs/SHATTERED-LANDS-WIDE.md#helper-lighting-and-image-identification).

## 0.3.7 alpha (31 December 2026; for Obsidian Edition 3.0.7)

**Shattered Lands builds over an older version's folder again** (with the Obsidian Edition). Putting 0.3.5 or 0.3.6 over a folder where 0.3.1 to 0.3.4
had built Shattered Lands made the build stop at "unresolved reference to 'cpu_lar'". The builder now leaves out the old build's list where the game's
parts have moved. **Dev**: `mod_lists` in `tools/build_game.py`; `tests/unit/test_build_game.py`.

## 0.3.6 alpha (30 December 2026; for Obsidian Edition 3.0.6)

**Every picture can have more colors** (both games with the Obsidian Edition, the wide screen). The games draw with 256 colors at a time. Figures,
monsters, things, spells, icons, windows, the pointer and the story scenes can now be shown in as many as an artist likes. Nothing is painted yet, so
the games look as before. **Dev**: `COLORS.DAT` in `runtime/paints.c`; 64-bit marks (`DotMark`) in `runtime/own_colors.h`; `DS_WIDE_PAINT=0`;
`tests/paints.c`, `tests/vga_inks.c`. [How it works](docs/WIDE-SCREENS.md#any-picture-in-more-colors-2026-12-30).

**Lifelike light** (both games with the Obsidian Edition, the wide screen). Walls and shut doors stop the light of torches, fires and carried
lights, and people, trees, tents and pillars throw shadows in their real shape away from it, starting right at the feet and softer further out. A window you can see through lets light out. Ripples in the sand,
cobbles and mud catch the sun and the fires on the side that faces them, wet ground and water glint, and lava glows. At night, whoever stands
behind a wall counts as standing in the dark: harder to hit, and safe from shots between midnight and 3:00. That goes for your party and for
enemies. **Lifelike light** on the Loader's Options tab switches all of it off. **Dev**: `runtime/wide_relief.c`, `runtime/wide_walls.c`, `runtime/wide_cut.c`;
`DS_WIDE_RELIEF=0`, `DS_WIDE_WALLS=0`; `tests/wide_relief.c`, `tests/wide_walls.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#lifelike-light).

**Moving shadows** (both games with the Obsidian Edition, the wide screen). Outdoors, shadows follow the clock: long and to the left in the
morning, short at noon, long and to the right by evening. One moon casts soft shadows until midnight and another from 3:00 until dawn. Shadows
drawn as part of a picture, such as a wagon's, stay as they are. **Moving shadows** on the Loader's Options tab switches it off. **Dev**:
`runtime/wide_sun.c`; `DS_WIDE_SUN=0`; `tests/wide_sun.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#moving-shadows).

**Every miss and every hit shows over its figure** (both games with the Obsidian Edition). The texts rise and
fade, in letters that stay large when the view is zoomed out. Before, three misses at one figure read as one, and the damage was gone with the
game's red burst. **Dev**: `keep_moving` and `place_moving` in `runtime/fight_text.c`, by a mark the Loader puts in a text's slot;
`tests/fight_text.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#the-texts-over-figures).

**The combat log and the names over things in full color** (both games with the Obsidian Edition). They took the nearest of the area's 256
colors, so in Wake of the Ravager the log's grey stone was purple in some areas and its lines had other colors than in Shattered Lands. Now
both games show the same. **Dev**: `runtime/panel_colors.h`, `panel_colors_start` in `runtime/panel.c`, `standing_full` in
`runtime/fight_text.c`; `DS_LOG_COLORS=0`; `tests/panel_colors.c`, `tests/fight_text.c`.

**The picture fades as a whole after a lost fight** (*Shattered Lands*, the wide screen). The ripples in the sand and lines of the combat log stayed bright till
the last moment, and colored dots of the figures stood on the empty violet screen for two seconds. The game fades only the colors of its own small screen. The
wide view's other colors now fade with them. **Dev**: `fade_to` in `runtime/wide_fade.h`, `stays_faded` in `runtime/wide.c`; `tests/wide_fade.c`.

## 0.3.5 alpha (30 December 2026; for Obsidian Edition 3.0.5)

**No KITS through a closing WEAPONS window** (both games, the wide screen). As the window of the creation board closed with EXIT, a slow computer showed KITS and
pieces of the board in it for a moment. The game puts the board back piece by piece, and such a piece passed for the window. **Dev**: `show_window`
in `runtime/wide_creation.c`; `tests/wide_pick_window.c`.

**The guides put your saves first** (issue 510). The player's guide opens with a backup and three warnings: copy `cloud_saves` too, don't save over a
slot that looks empty or old, and know that the mod converts Wake of the Ravager's saves. A table shows where your saves are for each way of
starting a game, another where the logs are. The steps for installing, updating and Linux stand by themselves, the controller tables name one button in
a row, and the README lists the guides by what you want to do. An old download now keeps showing the pictures of its own version. **Dev**: `DOCS_TAG` in
`tools/stage_release_docs.sh`, set by the release run; `tests/unit/test_doc_links.py`, `tests/unit/test_pad_words.py`.

**A click in a shop buys what it shows** (Wake of the Ravager with the Obsidian Edition). Before, after you sold a magical item, the shop could take the price of one
thing and give you another. The fix is the mod's, in Shattered Lands too; this program needed the entry list for its new helper. **Dev**: `entries/ds2o-4f56de5e`. Played
in both games.

**I closes the inventory it opened, whatever you pressed in between** (both games with the Obsidian Edition; the mod's issue 1975). Escape on an
item's description, or a number key, used to stop it. The fix is the mod's; this program needed the entry lists for its new helpers. **Dev**:
`entries/ds1o-38d36b71`, `entries/ds2o-dc8c0fe1`.

**Building from the source works with GCC 14 and later on Linux.** The compiler stopped at a function nobody had declared (`vga_burst`, `runtime/bios.c`).
The downloads carry their compiler and weren't affected. **Dev**: `CMakeLists.txt` makes the kinds of fault that GCC 14 refuses stop a build with older compilers too.

**No violet line over a trader's goods** (both games, the wide screen). From the second row down, each good had a broken violet line on top and stray dots at its
sides: the shadow of the price above it in the game's six-item panel. Only the good's box is copied now. **Dev**: `wide_shop_draw` in `runtime/wide.c`.

**A press on the combat log never walks the party** (Wake of the Ravager with the Obsidian Edition; issue 497). On a slow computer it could, or
spend movement in a fight. The fix is the mod's; this program needed the entry list for its new helper. **Dev**: `entries/ds2o-ac657c8a`.

**Look shows the magic resistance that spells meet** (both games with the Obsidian Edition, the wide screen; the mod's issue 1961). For a creature
with no special defences, the box showed the number without an Amulet of Magic Resistance or Lower Resistance. **Dev**: `read_look` in
`runtime/wide_screens.c` takes it from the Loader's short reply, as it did the AC; `tests/wide_look.c`.

**No dark squares on walls as the light of the day changes** (both games, the wide screen). For up to a second after each change of the light,
rectangles of a wall or the ground could keep the light of a moment before. **Dev**: `runtime/wide_hours.h`, used by `take_overlay` in `runtime/wide.c`;
`tests/wide_hours.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md).

**Only magic items shine in the inventory** (both games with the Obsidian Edition, the wide screen). A glint could run over an empty slot, a plain
cloak or a large part of the backpack, left by an item that had been there before, or had been carried over it. **Dev**: a shine is
wiped by the next write to its dot (`put_pixel` in `runtime/vga.c`), and a kept picture has its own (`own_keep` in `runtime/own_colors.c`);
`tests/wide_soft.c`, `tests/own_colors.c`. [How it works](docs/WIDE-SCREENS.md#the-magic-items-shine-2026-12-29).

**An item's box opened right after switching characters** (both games, the wide screen) stood over the last character's items, in Wake of
the Ravager even their portrait, until it closed. **Dev**: `choose_back` in `runtime/wide_screens.c` takes a waiting picture when the
kept one is another character's; `tests/wide_item_rows.c`.

**Letters of one size in a talk, and a second page** (both games, the wide screen). A long speech was written in smaller letters to fit its box, so
the words changed size from one line of a talk to the next, and the replies were always smaller than the words. All of them are now the size of a
short speech, and a long speech goes on on a second page, with MORE and the arrows of the games' own box. Click an arrow, or press Page Down and Page
Up. With no replies up, a click anywhere, Space or Enter turns the page first. The replies also stay in the same letters after one is picked.
**Dev**: `speech_pages`, `wide_talk_press`, `wide_talk_key` and `replies_window` in `runtime/wide_screens.c`; `conversation_lines` and
`conversation_arrow` in `runtime/conversation_art.c`; `tests/wide_speech.c`.

**A trader's words after the shop stand alone** (both games, the wide screen). What was said before the shop opened stayed in the wide talk box, and the
words after it went on its end: "I've got a fine supply of weapons.What else might you require?". The game's own box is wiped by the shop, and now the
wide one starts afresh too. **Dev**: `shop_wipes_speech` in `runtime/wide_screens.c`; `tests/wide_speech.c`.

**A chest or a rack no longer opens with an item on the pointer** (both games). The games open the window when the mouse button goes down and take
an item when it comes up. With an item under the pointer in the new window, one click did both: the window opened and the item was already in hand,
or its coins in the purse. The click that opens a window now takes nothing from it; the next one does. **Dev**: `event_taken` and `mouse_told` in
`runtime/wide.c` (events 19 and 20 of `tools/lift.py`); `DS_BUILD_CODE` 3, so each game is built again once; `tests/window_release.c`.

**Zoomed all the way out is quicker** (both games, the wide screen, by day and by night). The further out, the more of the map the window looked
through dot by dot for each picture it showed. It now passes over every strip in which nothing changed, which takes less than half the time by day
and under a third by night. The usual zoom gains too. Nothing looks different. **Dev**: spans in `runtime/wide_shown.h`, `shown_line` and
`world_line` in `runtime/wide.c`; `tests/wide_shown.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#the-colors-kept-between-pictures).

**The night is as quick as the day** (both games, the wide screen). Since 0.3.4 the frame rate fell by night to about half of the day's, standing still
or with the inventory open too: the window worked out every dot's light, color and glow again for each picture it showed. It now keeps each dot's
color until something about that dot changes. Nothing looks different. **Dev**: `runtime/wide_shown.h`; `DS_WIDE_SHOWN=0` is the old way,
`DS_WIDE_CHECK_SHOWN=1` compares the two; `glow_fall` in `runtime/wide_glow.h`, `light_use` in `runtime/wide_light.h`; `tests/wide_shown.c`.
[How it works](docs/SHATTERED-LANDS-WIDE.md#the-colors-kept-between-pictures).

**No shade left where something stood** (both games, the wide screen in full color). The map's shade beside a tent, a chest or anything else that
stands on the ground stayed, and the ground it had covered was dark, once it was gone: seen as the jann's tents leave in Wake of the Ravager. The
shade now goes with the thing. **Dev**: `RichDot`'s `shade`, `dx`, `dy` and `gone` in `runtime/wide_rich.h`; `tests/wide_rich.c`. Played at 1920x1080.

**Look shows no more hit points than the maximum beside them** (both games, the wide screen). Dhukkar in Tyr had 21/10 HP: the game gives some
people more hit points than their record's maximum. The window now shows the greater of the two, 21/21, as the combat log does. **Dev**: `read_look`;
`tests/wide_look.c`.

**F5 makes its quick save on a slow computer too** (both games with the Obsidian Edition). It could switch the sound effects instead. The fix is the mod's;
this program needed the entry lists for its new helpers. **Dev**: `entries/ds1o-14f44956`, `entries/ds2o-c20d4208`. Played in both games at 1920x1080.

**Nine psionic powers by *The Complete Psionics Handbook*** (both games with the Obsidian Edition). The rules are the mod's; this program needed the entry
lists for its helpers. **Dev**: `entries/ds1o-53e2d513`, `entries/ds2o-ac657c8a`, for the powers and F5 together.

**Flesh Armor for characters without psionicist levels** (both games with the Obsidian Edition). Their power check picks the armor by the book's
table, AC 9 to 3, where the power gave them AC 10. The rule is the mod's; this program needed the entry lists for its new helpers. **Dev**:
`entries/ds1o-3dc3ee4a`, `entries/ds2o-09fbc30f`. Played in both games at 1920x1080.

**A blow's red burst is whole by night** (both games with the Obsidian Edition, the wide screen; Daaki). By night the burst had holes in its red, its
gold rim and the damage in it, with the fighter it lies over showing through. Such a dot had the number that stood there already, or one that passed
for its shade or its night light, and was taken for the map's. The program knows the burst's own dots now, by night and by day. **Dev**:
`PORT_DAMAGE_BURST` (`burst_sites` in `tools/lift.py`), `vga_burst` in `runtime/vga.c`, `take_overlay` in `runtime/wide.c`; tests `burst_by_night`
in `tests/wide_rest.c` and `tests/wide_pointer.c`. `DS_BUILD_CODE` 4, so each game is built again once.

**The wide view never moves by itself** (both games; Daaki). It swung over whenever the party came near its edge or somebody acted out of sight. Now
it moves only when you scroll or drag the map, press H, pick Center in the game menu or click on the area map. The party can walk out of it: H
brings them back. A new area and a loaded game still open with the party in view. **Dev**: `place_picture`, `placed_elsewhere`,
`wide_file_made` in `runtime/wide.c`; `tests/wide_still.c`, `tests/wide_rim_aim.c`.
[How it works](docs/SHATTERED-LANDS-WIDE.md#the-picture-stands-still).

**Every talk face and inventory painting in richer colors** (with the Obsidian Edition, the wide screen). After the nine pictures below, all the
other talk faces and inventory paintings of both games. **Dev**: `runtime/paints.c` gives a dot the nearest color there is once all 48,640 places
are taken; `tests/paints.c`.

**Nine pictures in richer colors** (with the Obsidian Edition, the wide screen). Four talk faces in *Shattered Lands* and the inventory paintings
of the human Cleric, Druid, Fighter and Preserver and of the thri-kreen in both games are painted in 390 to 2,260 colors each. Every dot stays
where it was drawn. **Dev**: `runtime/paints.c` reads the Loader's `PAINTS.DAT` or `PAINTS2.DAT`; `DS_WIDE_PAINT=0`; `tests/paints.c`.
[How it works](docs/WIDE-SCREENS.md#painted-pictures-2026-12-30).

**No more flashes when you pick spells, powers and weapons** (character creation in both games with the Obsidian Edition, the wide screen). SPELLS,
PSIONICS and WEAPONS flickered: a window came up small, then empty, or with pieces of the board in it. Each window now opens, changes and closes in
one step, and so does what follows DONE. **Dev**: `show_window` in `runtime/wide_creation.c`; `tests/wide_pick_window.c`.
[How it works](docs/WIDE-SCREENS.md#character-creation).

**A new notice while your picks are learned** (as above). After DONE, "LEARNING SPELL 1 OF 4" is carved in stone in the row of the SPELLS, PSIONICS
and WEAPONS buttons, where it covers nothing. It was a strip of parchment across the die and the psionic disciplines. **Dev**: `draw_learning`.

**The inventory is wide from the main menu too** (both games). Opened from **CREATE CHARACTERS**, before a game starts, it was still the 4:3 one.
It now has the same wide layout as in play, item boxes included. In Wake of the Ravager a few stray dots at its lower left, there while the fourth
place in the party is empty, are gone. **Dev**: `wide_screen_word`, `inventory_leaving`, `party_line_dot`; `tests/cases/*-mod-menu-inventory.toml`.

**Plainer words in the program's windows and guides.** The picker, the build window, the messages and the player's guide say things in short,
plain sentences.

**Taking everything from a chest closes it cleanly** (both games, the wide screen; issues 500 and 501). After T, the map could shrink into a gray
frame for a moment, and a piece of the item's parchment could hang over the empty chest. Now the window stays up as it was until the map is ready,
and the map's menu button no longer lights up a moment before the window goes. **Dev**: `window_lifting` in `runtime/wide_windows.c`, `bare_page` in
`runtime/wide.c`, `MAP_WINDOW` in `runtime/wide_screens.c`; `tests/wide_windows.c`, `tests/wide_window_closing.c`, `tests/wide_level_up.c`.

**Answering a trader's offer no longer flashes** (both games, the wide screen; issues 502 and 503). After TAKE IT or LEAVE IT the price box went,
came back and went again, and the trader and the goods could jump into a narrow strip at the right. Now the box closes once and the goods keep
their places. **Dev**: `wide_screen_lifting` in `runtime/wide_screens.c`, `shop_redrawing` in `runtime/wide.c`.

**The map stays whole when you quit** (both games, the wide screen; issue 506). After F3 and QUIT, pieces of the map were repeated all over the window
while the picture faded, and at the very end the map stood there in gray or white for a moment. Now the last picture fades out as it was. **Dev**:
`area_loaded` in `runtime/wide.c` (the word the games' floor routine looks at first: `DS:2F44h`, Wake of the Ravager's byte `DS:29EAh`), and
`wide_background` leaves text mode alone; `tests/wide_rest.c`, `tests/wide_window_closing.c`.

**Talks go from one box to the next without a flash** (both games, the wide screen; issues 512 and 513). The bright map no longer shows for a moment
between a reply and its answer, or before "Each party member receives" some experience points. An answer now comes up together with its replies: its
words stood over the last ones for a moment, and sometimes the replies then went for a second. **Dev**: `talk_going_on` in `runtime/wide.c` (by the
passes of the map's main loop, counted in `scroll_pass`), `wide_screen_answering` and `wide_screens_read` in `runtime/wide_screens.c`;
`tests/wide_window_closing.c`, `tests/wide_speech.c`.

## 0.3.4 alpha (29 December 2026; for Obsidian Edition 3.0.4)

**Night, dusk and lantern light in full color** (both games with the Obsidian Edition, the wide screen). The games' 256 colors leave about 37 of
Shattered Lands' colors at midnight. The wide map now works out each dot's light by itself, so a red wall stays red and a green cloak green in the
dark, and the light of a torch, a brazier or a lantern fades out softly. **Full color light** on the Loader's Options tab switches it off. **Dev**:
`runtime/wide_light.h`, `DS_WIDE_LIGHT=0`; `tests/wide_light.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#helper-lighting-and-image-identification).

**Lights reach as far as the *Player's Handbook* says, and color the ground around them** (both games with the Obsidian Edition, the wide screen). At night, at
dusk and indoors a torch reaches 15 feet (3 squares), a hooded lantern 30, a campfire 35, a bonfire 50 and continual light 60 (p. 118); before, 9, 14, 14, 14
and 19. The ground and the people near a light take its color, and a flame has a faint halo. The night's rules follow what you see: a target in the wider
light is hit without the penalty for the dark. **Dev**: `runtime/wide_glow.h`; the program tells the Loader with `BOOK` at FFFE4h; `DS_WIDE_GLOW=0` is the
old light and the old rules; `tests/wide_glow.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#the-lights-reach-and-glow).

**The party has Shattered Lands' colors in Wake of the Ravager** (with the Obsidian Edition, the wide screen; *Shattered Lands* has them already).
The mod's figures and a druid's wyvern, mastyrial and jaguar were drawn for the first game's 256 colors, and the sequel's own 256 have only near ones.
The wide map now shows them as they were drawn. **Dev**: `runtime/own_colors.c` reads the Loader's `OWNCOLOR.DAT` and knows a frame by its CRC-32; each
dot's mark goes beside the map's numbers, and tells people and creatures from the ground too. Mirrored frames are now drawn by the host.
`DS_WIDE_OWN=0`; `tests/own_colors.c`.

**A dark violet hood** (both games with the Obsidian Edition, the wide screen). An elf or half-elf who is both preserver and thief, such
as Ar'Anda, has a dark violet hood whose folds are shaded in five violets neither game has. **Dev**: a figure can have such colors in *Shattered Lands* too, from
the Loader's `OWNHOME.DAT`; `own_news`, `mark_blit`; `tests/own_colors.c`.

**A lighter map in Wake of the Ravager** (with the Obsidian Edition, the wide screen). The sequel's ground, walls and objects are darker than
Shattered Lands', and its people are not. The wide map now shows them lighter and a little warmer, and leaves people and creatures as they were.
**Lighter map in Wake of the Ravager** on the Loader's Options tab switches it off. **Dev**: `runtime/wide_lift.h`, `DS_WIDE_LIFT=0`;
`tests/wide_lift.c`.

**Richer map colors** (both games, the wide screen). The maps were drawn in 256 colors, and the wide map now has many more shades. Lava
glows and is hottest in the middle, water gets deeper away from its shore, fires light what is round them, cliffs are lit at the rim and darker at the foot, sand
and dirt shift slowly in color, and each brick and paving stone differs a little. Every dot stays where it was drawn, and people and creatures keep their colors.
**Richer map colors** on the Loader's Options tab switches it off. **Dev**: `runtime/wide_rich.c` reads the area's map from the player's files as the game
opens it; `DS_WIDE_RICH=0`; `tests/wide_rich.c`. [How it works](docs/SHATTERED-LANDS-WIDE.md#richer-map-colors).

**Shattered Lands' colors for Wake of the Ravager's windows** (with the Obsidian Edition, the wide screen). The windows and portraits taken from the first
game show the colors they were drawn in, no longer the sequel's nearest. **Dev**: `own_ink` and `own_art_ink` in `runtime/own_colors.c` read the Loader's
`OWNSCRN.DAT`. [How it works](docs/WIDE-SCREENS.md).

**Soft shadows, dust and hidden figures** (both games with the Obsidian Edition, the wide screen). A shadow is a darker shade of the ground it falls on, with a soft edge, dust is
a cloud, and a hidden figure is half seen in all its colors. It goes with **Full color light**. **Dev**: `runtime/wide_soft.h`, `DS_WIDE_SOFT=0`;
`tests/wide_soft.c`.

**Magic items shine in new ways** (both games with the Obsidian Edition, the wide screen). The games step a few dots of a magic item through a
handful of colors, about twice a second. In the wide view a glint now runs along magic weapons, armor, shields, staves and wands. In the
items with a name of their own the color moves in its own way: fire flickers, blue ripples, violet swells and fades, green wakes in sparks. Rings,
amulets, gems and potions shine as before. Each item keeps its color, in the windows and on the figures. **Dev**: `runtime/shines.c`
reads the Loader's `SHINES.DAT` or `SHINES2.DAT`; Shattered Lands' sprite routine is watched too (`tools/lift.py`). `DS_WIDE_SHINE=0`;
`tests/shines.c`. [How it works](docs/WIDE-SCREENS.md#the-magic-items-shine-2026-12-29).

**A ranger's species enemy** (both games). The mod's window for it shows on the wide map, at a level gained and
on the creation board as the weapon window does. **Dev**: window 3090 in `runtime/wide_creation.c` and `runtime/wide_screens.c`; it and the weapon window
are shown whole, for a black pixel at their edge was taken for a cut corner over black letters; `tests/wide_creation.c`, `tests/wide_level_up.c`.

**A spell's cloud keeps its colors over a breathing figure** (the wide screen; seen in Wake of the Ravager, with the mod's Storm of Vengeance). The
smoothing of a breathing figure took in the spell drawn over it, so a bolt of lightning turned gray halfway down. A lasting spell's area changes at
once now. **Dev**: `publish_areas` in `runtime/wide.c`, `tests/wide_rest.c`; `tools/build_mod.sh` leaves out a mod build's old entries in overlays
that moved, which stopped the link.

**The spells picked on the wide creation board are learned on a computer that stalls** (both games). DONE clicks each pick into the game's own
window. One click lost while the computer stood still, and all the picks were left to make again by hand. The click is now asked again, three
times at most. **Dev**: `pick_autoclick` in `runtime/wide_creation.c`; `tests/wide_done_search.c`.

**Nobody leaves a piece of themselves behind** (both games with the Obsidian Edition, the wide screen). When one of the party walked away from somebody
standing, a leg or part of a body could stay on the ground there and fade for up to half a second. **Dev**: `way_of` in `runtime/wide.c`,
`ease_dot`; `tests/wide_ease.c`.

**The look page keeps a long name together in the wide view.** The last letter of a name as long as Queen Cheee-smak-tunk! was drawn at the far
edge of the picture. **Dev**: `runtime/wide_screens.c`; `tests/wide_look.c`.

**A loading picture stays full size on a slow computer** (both games). When a new area took more than four seconds to come up, the picture shrank to half
size in the middle of the window until the map was drawn. **Dev**: `whole_page_stays` in `runtime/wide.c`.

**No letters stand beside the spell window of the wide creation screen.** Opening it right after another choice left scraps of the screen before it
at its sides. **Dev**: `board_keep` in `runtime/wide_creation.c`.

**The mod is Obsidian Edition 3.0.4**, fixes for both games ([its notes](https://github.com/daaki85/darksun-obsidian-edition/blob/v3.0.4/release-notes/v3.0.4.md)). **Dev**: the
entry lists of its two helpers.

## 0.3.3 alpha (29 December 2026; for Obsidian Edition 3.0.3)

**Picking up a two-handed weapon no longer closes the game** (*Shattered Lands* with Obsidian Edition 3.0.2, new in 0.3.2). With a one-handed weapon in
the main hand, a click on a great sword or a staff in the inventory ended the program. **Dev**: the test for two-handed weapons comes back from the
mod's helper by `retf 2`, to an address the entry lists had as an entry point, so the rest of the function ran twice. A return into the function the
running INT is in, with the stack back where it was, now always goes back to it (`helper_site_enter`, `returns_to_site` in `runtime/dispatch.c`); `tests/helper_return.c`, with every
list in `entries/`.

**The mod is Obsidian Edition 3.0.3.** In *Shattered Lands* Balkazar no longer takes one of the party away with his vrocks.

## 0.3.2 alpha (28 December 2026; for Obsidian Edition 3.0.2)

**The inventory and a talk's boxes open whole** (both games, the wide screen). The games put a window in their list before they have drawn it, so for
a moment, longer on a slow computer, pieces of the map stood in it: half the inventory, or the portrait's place in a talk. The last picture now stays
until the window is there. **Dev**: `window_filling` in `runtime/wide_windows.c`, `wide_screen_filling`; `tests/wide_windows.c`.

**A fight in the map's corner no longer goes on behind the combat log** (both games). In the lower right corner of a map the picture can go no
farther, and all that happened there lay under the log: the first fight at the Underdark's way in, for one. The log now goes to the left side
while whoever acts, or the party's leader, stands under it there, and comes back once the map can scroll again. **Dev**: `log_aside`, `in_panel` in
`runtime/wide.c`; `tests/wide_rim_panel.c`.

**The party no longer walks out of the picture** (both games). With the pointer resting on one row of the map, a walk by the arrow keys left the picture
where it was, and the party went off its top. **Dev**: `go_there` in `runtime/wide.c`.

**No scraps of the map beside a window** (both games). A tree in the wind, a torch or somebody standing could take their next step in the very picture
a window opened in, and a bright piece of them stood beside the game menu's frame, away from the real one. **Dev**: `window_steps` in
`runtime/wide_windows.c` keeps the last six colours of each pixel of the map; `tests/wide_windows.c`.

**The speech box keeps its last words** when a line in the script has none, as the game does. Hadro's digging dwarf (*Wake of the Ravager*) had the game's
own box instead, drawn wide and torn at its right end. **Dev**: `wide_screen_text` in `runtime/wide_screens.c`.

**A ranger's weapon choice stays when its sphere is picked after it** (creating a character, both games, the wide screen). The mark in WEAPONS went
away though the choice was kept. **Dev**: `creation_limits` in `runtime/wide_creation.c`; `tests/wide_creation.c`.

**The game no longer stops at Balkazar's summoning** (*Shattered Lands* with Obsidian Edition 3.0.0 or 3.0.1). A party that had joined him saw the
scene stand still for good. The mend is in the mod: its routine for figures that move while they stand went round one without a script for ever.
DOSBox went on there. **Dev**: a new lift of both games.

**The number keys in a talk with the mod's next version** (both games). The mod looks its keys up in a way the build tool didn't follow, and an answer
by a number key ended the game. No released version had it. **Dev**: `jump_table` in `tools/find_funcs.py`; `tests/unit/test_find_funcs_switch.py`.

## 0.3.1 alpha (27 December 2026; for Obsidian Edition 3.0.1)

**The build question comes at once** (both games, with the Obsidian Edition 3.0.1). At a first start, or the first after an update, the
mod's Loader made all its copies of the game's files before this program came up and asked to build. Now the question comes first, and
the build runs while the Loader makes the rest: the question after two seconds in place of 18 on our computer for *Shattered Lands*, five in place of
13 for *Wake of the Ravager*. The game starts when both are done. The Loader changes your saves for the mod only once you go on to the
game: after Not now they are as they were. **Dev**: `runtime/loader_files.c`, `DS_LOADER_START`;
`tests/unit/test_build_choice.py`.

**Words before a new speaker's face stay in the wide talk box** (both games). A script often prints a line and puts up the next speaker's face at once,
"You give her the coins, and" before the seller says the rest. The wide box dropped the first words, which the game keeps in its own. 39 places in
the two games' talks do it. **Dev**: `wide_screen_text` in `runtime/wide_screens.c`; `tests/wide_speech.c`.

**The wide picture stands still in play** (both games; Daaki). The games centre their small 320x200 view on whoever acts, walks, is hit or is shot at,
and the wide picture went along each time, though it shows several times as much. Now the picture has a place of its own and the game's view roams
within it: turns, walks, blows, arrows, spells and a click on somebody far off leave it where it is. It moves when you scroll or drag the map, press H,
pick Center in the game menu or click on the area map, and in a new area. When the party or whoever acts is out of the picture, close to its edge, or
under the combat log, it glides there in a third of a second. A look, talk or shot at somebody beyond the game's own view starts in under a second,
where the map first scrolled there for up to four. **Dev**: `runtime/wide_still.h`; `place_picture`, `spot_seen`, `place_for`, `leader_asked` in
`runtime/wide.c`; event 18 of `PORT_WIDE_TEXT`; `DS_WIDE_STILL=0` has the picture follow the game's view as before; `tests/wide_still.c`,
`tests/wide_rim_aim.c`.

**A click beside a talk box no longer sends the map to its corner** (both games). When the click closed the box, the game still had the pointer
where the box had put it, on the right edge of its small screen, and scrolled there until the mouse moved. **Dev**: `wide_scroll_stop` in
`runtime/wide.c`; `hand_again` on a window's close in `runtime/host.c`; `tests/wide_rim_aim.c`.

**A new area opens with the party well in the picture** (*Wake of the Ravager* above all). The game draws a new area from another place first and centers
on the party a moment later; the picture kept the first place, and in the mosaic museum the party stood under the top edge. **The pointer at the
window's edge scrolls the map after H** or a new area with the party near the map's edge; it moved nothing there. **Dev**: `ARRIVING_US` in
`place_picture`, `still_within` in `runtime/wide.c`; `tests/wide_rim_aim.c`.

**No strips of other ground after H** (both games). On its way to the party the picture could stop between the games' own scroll steps of four dots,
where they draw a view wrongly, and thin upright strips stayed for a second or two. **Dev**: `STILL_STEP` in `runtime/wide_still.h`; `tests/wide_still.c`.

**The armor class of *Wake of the Ravager* without the mod is right.** Every new character had -4057, where DOSBox shows 8. The game holds the
armor class to a number that it sets only for a creature under one kind of effect, and reads whatever lies in memory for anyone else. The Obsidian Edition had
mended it in both games; the games without the mod have the same now, *Shattered Lands* too. Each game is built once more. **Dev**: `ac_limit` in
`tools/build_image.py`, `DS_BUILD_CODE` 2; `tests/unit/test_ac_limit.py`.

**The line about a newer version** (Obsidian Edition #1863). The start screen takes no notice of a release number that isn't written properly, such as one
with a fourth part, extra text after it or leading zeroes. Such an answer no longer hides the line in the mod's Loader either.

**The Journal, the calendar, the world map and the Keys page** (both games): they show the game's own pointer, where a plain white arrow of the
computer's stood, and follow a click in the game menu at once. The menu stays until the page is there; the map came back between them, for a
few seconds on a slow computer. **Dev**: `calendar_awaited`, `point` in `runtime/calendar.c`, `wide_page_pointer`, `wide_page_clicked` in
`runtime/wide.c`; `[page] up N ms after the click` in dsun.log; `tests/calendar.c`.

**Tests**. The standalone BIOS test builds again and checks the wide map's scroll stop and distant pointer lookup.

**Scrolling stops at the map's edge** (both games). Zoomed out, the picture stood still at the map's edge while the game scrolled on unseen, so
scrolling back did nothing for up to a second and a half. Now the map stops there and turns back at once, with the mouse at the window's edge, the right stick
and the wheel's drag. The middle of the picture's top or foot also scrolls straight up or down near the map's sides. **Dev**: `wide_scroll_stop`,
`scroll_pass`, `scroll_centre` and `drag_moved` in `runtime/wide.c`, events 16 and 17 of `PORT_WIDE_TEXT`.

**A click far off in the wide view sends the party there** (both games). The party first walked to the edge of the game's own small screen, and
where that was a wall the game said NO PATH FROM HERE for clear floor in plain sight, above the middle of the picture most of all. Now the game is given
the clicked spot itself, up to 80 steps away. With the mod, Alt's rings and names reach over the whole wide picture, and a click on a far name goes to its
thing: with the look pointer the thing is looked at, used or talked to. The game's own limits stay: it looks 20 squares
far, and not through walls. The pointer no longer shows "no way" over clear floor out there. The look and attack pointers
tell the truth out there too: the red ring comes off over somebody the party can reach, and stays with a wall between or past 20 squares. **Dev**: `walk_beyond`, `pointer_beyond`, `wide_far_thing`, `named_at` in `runtime/wide.c`, events 14 and 15 of `PORT_WIDE_TEXT` (`tools/lift.py`), `point_hand` in
`runtime/wide_view.h`; `tests/wide_rim_aim.c`.

**The picker says when a newer version is out** (Daaki), with a button to its page and one that ends such lines (`newversion=0` in `dsun.ini`). It asks
GitHub for the number alone, in a program of its own that no start waits for; nothing is downloaded, and nothing is sent about the player. The mod's Loader
has the same line, and is told when this one was seen. **Dev**: `runtime/new_release.c`, `tools/release_check.py` (the mod has the same file),
`packaging/version.txt`; `tests/unit/test_new_release.py`.

**R shows the squares in reach again** (both games, with the mod). In a fight **R** marks each square the member whose turn it is can walk to, as in
DOSBox; here it did nothing. The mod's Loader looks for the key in the PC's own keyboard buffer, which this program left empty. **Dev**: `bda_key` in
`runtime/bios.c`; `tests/bios_text.c`.

**The ending film of *Wake of the Ravager* no longer stays black.** It did when the map's second page was on show as the film began, about every other time, and the
game's other films in mid-game could too. **Dev**: `vga_set_mode` in `runtime/vga.c` shows a new mode from the start of video memory, as the BIOS does;
`tests/wide_pointer.c`.

**The spell windows of a preserver made in mid-game stand clean over the map** (both games). The scroll lost its middle after the first spell, and later stood in a
bright square of the small map. **Dev**: `keep_board` in `runtime/wide_screens.c`; `tests/wide_board.c`.

**A new area comes up whole in the wide view** (both games). Its picture stood small in the middle of the screen for a moment before the wide map was
there, in *Wake of the Ravager* often of the wrong place, and as the party left an area there the old one jumped in size. The last picture now stays until the
wide map is ready. **Dev**: `between_maps` in `runtime/wide.c`.

**No green shadows as the party enters an area** (*Wake of the Ravager* with the mod). The shadows under the figures were bright green for the first second.
**Dev**: `shade_new_area` in `runtime/wide.c` has the mod's helper make its shade table again when the area's colors come in.

**The view stays on the party after a way out at the window's edge** (both games). The pointer still lay at the edge from the last click and scrolled the
new place away, so nobody was in sight. The edge now scrolls again once the pointer has been away from it. **Dev**: `rest_edge` in `runtime/wide.c`.

**A click can take a way out in the map's first row or column** (both games). The games never show those squares, and five ways out lie on them alone, such as
the one from the tunnel under the Cloud Tops. A click walked the party up to them and no further. Click the last squares you can see and the party goes on out. **Dev**:
`look_for_way_out`, `wide_way_out` in `runtime/wide.c`.

**The menu button gives way to a doorway** (both games). Where the view can go no further, as in the first room of the Upper Mines, the button lay over the
doorway, and a click on it opened the inventory. There the button moves to the window's corner. **Dev**: `place_button` in `runtime/wide.c`.

**A right-click on another portrait leaves the character sheet as it is** (both games, with the mod). With the small menu open, the wide inventory kept the
sheet of the member shown but gave it the other's birthday, class, kit and damage. **Dev**: `sheet_member` and each member's own `attacks` in `runtime/wide_screens.c`.

**The frames a second on a controller** (both games). **RT** held and the left stick pressed shows them in the corner or hides them, as **F12** does,
and is remembered the same way. It zoomed the map out before, as the stick does without RT. **Dev**: `meaning` in `runtime/pad.c`; `tests/pad.c`.

**The mod's mended numbers** (both games): entry lists for its new helpers (`ds1o-06bd7269`, `ds2o-165dfbd6`). **Dev**: the lifter keeps a function of its
own where an older helper's list has an entry at the same address (`add_entries` in `tools/lift.py`); the link failed with the name defined twice.

**No MORE arrow when every word is in view** (both games). The wide talk box holds more words a line than the game's own. An arrow for the last
line of the game's box stood beside a text that was all there, and brought the same words again. Such a text has no arrows now, and a click anywhere goes
on. Words too long for the box at the usual size, as in a long look at a creature, go in smaller letters, whole; the game's stretched box with
scraps at its corner stood there. **Dev**: `speech_whole`, `paint_dialogue` in `runtime/wide_screens.c`.

**A window's shadow in the wide view is a shade** (both games), where END MOVE and other small windows threw a hard black block. A scrap of a
fighter that had moved no longer stands in it. **Dev**: `window_shade`, `drop_scraps` in `runtime/wide_windows.c`; `tests/wide_windows.c`.

**The pointer keeps its colours while the picture fades** (both games). As an area or a save loaded, the hourglass was a few loose dots in
*Shattered Lands*, and in *Wake of the Ravager* the pointer was a white block. **Dev**: `wide_pointer_colours` in `runtime/wide_pointer.c`;
`tests/wide_pointer.c`.

**A window that opens as the party arrives has the game's picture round it** (both games). It stood on black until it was closed, if it came before the
wide map's first picture, as the loot below Teaquetzl's well did. **Dev**: `wide_background` in `runtime/wide.c`.

**A rest in *Wake of the Ravager* goes dark and light as a whole.** The game fades only the colors of its own small screen, so awnings and walls at the
sides of the wide view stood bright in the dark; and a rest that ended at another hour showed the old hour's light for a moment. **Dev**:
`runtime/wide_fade.h`, `fade_map` in `runtime/wide.c`; `tests/wide_fade.c`.

**The wide creation screen, from the playtests** (both games). The picks a player gave up with EXIT no longer come back at DONE, a name typed
on the screen stands on the pick windows, the windows count the spells and powers they learn (*Learning spell 3 of 10*), and a character made in the middle of a
game gets the wide screen each time, with nothing of the bright small map round its windows or VIEW CHARACTER after them. **Dev**: `wide_creation_tick` in
`runtime/wide_creation.c`, `still_drawn` in `runtime/wide_screens.c`, `other` in `wide_background`; `tests/wide_done_search.c`.

**The powers and spells picked on the wide creation screen are the character's** (both games, with the mod). In *Shattered Lands* the powers
picked were given up at DONE and had to be picked again, and clicks made while DONE worked took other spells than the ones picked.
**Dev**: `clicked_kind`, `wide_creation_press` in `runtime/wide_creation.c`.

**The spells window opens at the level to pick from, and a higher level's spell is refused** (both games, with the mod). Such a spell "IS LEARNED!",
the window said, and it was then forgotten. A slip over the window now names the level to pick from first: *PICK 1ST LEVEL SPELLS FIRST*. LEVEL still turns to
the others, to read what they do. The highest level no longer shows for a moment after each pick. **Dev**: `shown_page`, `hold_window`, `draw_refused`.

**The chance to hit is the foe's under the pointer** (both games, with the mod). In the wide view of a fight, a pointer on somebody beyond the
game's own small screen could show the chance to hit another one, who stood at its edge. No chance is shown there now until the view has come nearer.
**Dev**: `rim_figures` in `runtime/wide.c`; `tests/wide_rim_aim.c`.

**A list of answers with no words above it is as wide as the others** (both games), with its numbers: after "You add the rudder to the
boat" at Wake's Silt Sea, for one. **Dev**: `bare_replies` in `runtime/wide_screens.c`.

**Nothing of the bright map stands round a window in the wide view** (both games). It did when the window opened while the view moved, and beside
the loot window of *Wake of the Ravager* the body showed a second time, larger. **Dev**: `before_view` in `runtime/wide.c`, `window_margin` and `window_paint` in
`runtime/wide_windows.c`; `tests/wide_windows.c`.

**A click with Alt held is the game's** (both games, with the mod). While Alt shows what can be used, a click on a name acts on that thing, also behind
somebody. In a window the program took such a click for the start of a drag and moved the window. With the mod the title bar alone moves it now; without the mod
Alt and a drag still does. On a controller: LT held, then A on the name. **Dev**: `alt_plays` in `runtime/titlebar.h`, `game_hit` in `runtime/picker.c`; `tests/titlebar.c`;
entry lists for the mod's new helpers (`ds1o-0c161e3c`, `ds2o-f45a1c08`).

**The words over figures in a fight are whole** (both games, with the mod; Daaki). "Miss", a spell's name, the chance to hit and
the count of attacks of opportunity are drawn over the whole map now, as the combat log is. They were cut where the game's own
small screen has its boxes, went away while the map moved, stayed hidden with a figure behind the log, and left letters behind
that the next one lay on. Now each stays with its figure as the map scrolls and zooms, and in a fight it moves beside the log, a portrait or
another word that is in its way. How long they stay is the same. **Dev**: `runtime/fight_text.c`, `draw_texts` in `runtime/wide.c`,
`host_labels` in `tools/build_image.py`, the guard in `tools/lift.py`; `DS_FIGHT_TEXT=0`; `tests/fight_text.c`.

**A blow's red burst shows at full color for all of its time**: the smoothing of figures that move while they stand (0.3.0)
took in the burst with its damage drawn over them, so it faded in and out, and of its 0.4 seconds only about half were
fully red. In the wide view of both games. A missile over a standing figure is sharp again for the same reason.

**Entry lists for the mod's helpers of 3.0.1** (both games). **Dev**: `entries/ds1o-1f1b02bb` and `entries/ds2o-a6b35e70`.

**The king's scroll of a new game stands alone** (*Shattered Lands*, with the mod). After RESTART and a character made on the wide creation
screen, START GAME could show the scroll with that screen still round it. **Dev**: `shows_board` in `runtime/wide_creation.c`.

**F12 goes over the Loader's Show FPS box** (both games, with the mod). The frame rate stays as F12 left it, from one start to the next, until that
box is clicked again. **Dev**: `loaders_fps` and `fps_at_start` in `runtime/main.c`; `fpsover=` in dsun.ini.

**An older Obsidian Edition whose folder is written in other letters is the same folder** (Windows). It was taken for another copy. **Dev**: `same_path`
in `runtime/main.c`.

**Building with Clang works** (`CC=clang`): options only GCC knows are left out.

**A save that can't be loaded no longer takes a good one's place** (both games, with the mod and without; ElWardoLoco's find and idea, Preserver Engine).
After a save that failed, the games left their working file open, and a later save could say it worked and be impossible to load. The program now reads
each save's list of pieces back first. If it doesn't, a message offers **Keep older** (also Return and Escape) or **Save anyway**. After *Keep older*, saving once more
gives a good save. With Obsidian Edition 3.0.1 the game itself is mended as well. **Dev**: `reads_back` in `runtime/own_saves.h`, `refused_box` in
`runtime/host.c`, `picker_keep` in `runtime/picker.c`; `read_back` in `tests/own_saves.c`.

**The music plays on under the Journal, the calendar, the Keys page and the world map** (*Shattered Lands*, with the mod).
It stopped as one of them opened and came back as it closed: the page holds the whole game still, its music's driver too. The driver is
now called on the game's behalf while the page is up, and a sound that had begun plays to its end. Nothing else moves: the game's
clock and its fights stand still, as before. *Wake of the Ravager* plays its music from the CD, which
already went on. **Dev**: `page_hold` in `runtime/bios.c`, `ail_serve_music` in `runtime/aildrv.c`,
`calendar_hold` in `runtime/calendar.c`; [WIDE-SCREENS](docs/WIDE-SCREENS.md#the-loaders-pages).

**A tip when a ROG Ally's buttons are in Desktop mode** (both games). The Ally can turn its buttons into a mouse and keys of its own, and then they
don't do what [With a controller](docs/PLAYING.md#with-a-controller) says. The game now notices and says to set Control Mode to Gamepad, for 15 seconds or until the
controller is used. It stays away while any other mouse is connected. `dsun.log` also names each controller button the first time it is used, and what it did.
**Dev**: `pad_tip` and `tell_sent` in `runtime/pad.c`, `ally_mouse_only` in `runtime/main.c`, `tip_draw` in `runtime/picker.c`; `DS_ALLY=1`; `tests/pad.c`.

**Bringing your things into a new version: what the messages leave out** (both games). If the new version was opened before the old folder was put beside
it, the question says that your old options are kept beside its own. If you went back to the old version for a while, it says that the Journal
entries of that time won't show. If the old version has a map that wasn't saved as its area editor was cut off, it says that too. If the last version's drive is off and you play another old one, you are asked about the first again once it is back, as the
message promised. On Windows the question no longer offers a folder that isn't there. And if the whole games folder was moved, the message names the folder in its new place. **Also**: a list of folders
says "no saves or options in it" where it said "never played"; options that one copy kept beside go on to the next version; dsun.ini remembers
31 folders, not 8; and if it can't be written, the next start asks again and no other version starts in place of the one you chose.
**Dev**: `told_of_missing`, `declined`, `remember_last` in `runtime/main.c`; `SETTINGS` in `tools/carry_mod.py`; `tests/unit/test_mod_beside.py`.

**The question which Obsidian Edition to play comes in three more cases** (both games). If the program's own `obsidian-edition` folder was moved
away, a message says so before an older version beside the program starts (#447). A newer version is found under any name, not only its zip's (#448).
And on Linux a `named saves` or `journal` folder in other letters counts as the player's (#449). **Dev**: `last_mod`, `find_mod_root` and `has_things` in
`runtime/main.c`; `tests/unit/test_mod_beside.py`.

**Saves that are links to one another stay apart** (both games, Linux). Somebody who keeps saves on another drive can make a slot a link to a file
there. If a second save in that folder was itself a link to the same file, saving changed both, and the second one's game was lost (#446).
The same could happen with three links in a row in one folder. Each such save now gets a file of its own before the game writes. And a slot that leads to
a drive that is off no longer stops the game from starting, loading or saving in the other slots. **Dev**: `way_apart`, `links_split` and `real_place`
in `runtime/own_saves.h`; `one_by_one` in `tests/own_saves.c`. A slot of the game's own folder, played from
where the saves folder has none, could be such a link too, to a save in the saves folder: saving, deleting or renaming that one took it along
(#454). The saves folder gets a copy of it first now, and the game's folder is left as it is. **Dev**: `read_apart`.

**The wide character sheet's columns stay in line** (both games, with the mod). DEF, REAC, PSI, AGE and the birthday each stood
right after the field before them, so a longer or shorter number moved the rest of the row sideways from one party member to the
next. Each now has a place of its own, with room for the widest value. **Dev**: `DEF_X` and the rest in `runtime/wide_screens.c`;
`tests/wide_sheet.py`.

**The frames a second in the corner** (both games). **F12** shows how many pictures the window draws a second, and how many new ones
the game itself finished in that second. It is off at first and remembered (`fps=1` in `dsun.ini`, `DS_FPS=1`); the Obsidian Edition's
Loader has a switch for it from 3.0.1. **Dev**: `runtime/frame_rate.h`, `corner_note` in `runtime/picker.c`; `tests/frame_rate.c`.

**The map is drawn a little faster on Windows** (both games). Each byte of the picture the game read or wrote went by way of a call into
the system there, because MinGW's compiler has no other way to a variable of the thread's own. With that call imitated on Linux,
a redraw of the wide map in the middle of a walk took 7.0 ms in *Wake of the Ravager* and takes 6.4 without it (5.1 and 4.7 in
*Shattered Lands*). **Dev**: `planes` in `runtime/vga.c`.
**The controller's buttons in the game** (both games, with the Obsidian Edition after 3.0.0). While a controller is connected, the game
menu's Keys page lists what its buttons do, on two pages before the keyboard's. This program tells the Loader that one is
connected; the Loader draws the page. **Dev**: `ready` in `runtime/calendar.c` (the mailbox's third letter), `pad_connected`.
`tests/unit/test_pad_words.py` holds the manual's tables and the mod's page to what `runtime/pad.c` sends (`tests/pad_table.c` prints
it), so a button can't change without both.
**The mouse pointer is back over a level-up's windows, and they are smaller** (both games, wide view). CHOOSE A SPELL, the psionic powers and
the dual-class choice were drawn at up to 8 times the game's size over the map. The pointer is drawn at 5 times at most, so it was missing there:
a spell lit up with nothing to show why. They now have the size and place they have in character creation, at any zoom of the map, and the pointer
with them. **Dev**: `window_zoom` is gone from `runtime/wide_windows.c`; `tests/wide_level_up.c`; [WIDE-SCREENS](docs/WIDE-SCREENS.md#the-learn-train-and-dual-class-windows).

**A test of the link with the mod**: the checks fail when this program and the Obsidian Edition no longer agree on where the
helper's header has its fields, what the Loader's private files hold, or which switches it sets (`tests/unit/test_mod_contract.py`,
no game needed). Such a mismatch showed only in play, as names over figures or the night's colours gone.

**The build tool in three files**: `tools/build_game.py` keeps the steps of a build; the compiler's part is
`tools/build_compiler.py`, and what a build says as it goes `tools/build_progress.py`. Moved, not changed: the C it makes
of both games is the same to the byte.

**A game's first build takes half the time, and much less on a computer with little memory free** (both games). On four cores here,
*Shattered Lands* with the mod went from 3:08 to 1:36 and *Wake of the Ravager* with it from 2:39 to 1:38 (on GitHub's Windows machines, no two quite
alike, from 6:57 to 3:31 and from 4:16 to 1:56). On a ROG Ally it had taken 14 minutes,
because the builder compiled one file at a time from start to end. It had counted how many of the biggest files would fit in the free memory, once, and with
less than about 6 GB free the answer was one. Now it asks again as each file ends, and each file takes about half the memory it did, so 1.5 GB holds six at a time. The files are smaller too, and
the compiler no longer spends minutes on empty data that old lists had named as routines. A game already built is not built again.
**Dev**: `compile_gcc` and `FASTER` in `tools/build_compiler.py` (peak memory a file under 0.2 GB, not up to 7); `in_files` in `tools/lift.py` (200 KB of C a
file) and its lookup for `inside.txt`, 35 s down to 4; `EMPTY` in `tools/find_funcs.py` and `tools/lift_drivers.py`; `tests/unit/test_empty_data.py`.

**The checks wait for no 25-minute test**: the copy of the player's files (`tests/unit/test_carry_mod.py`) is tested on a machine of its
own, four tests at a time (`tests/unit_tests.py`), and once a run, not twice.

## 0.3.0 alpha (26 December 2026; for Obsidian Edition 3.0.0)

**The Linux downloads start on an ordinary desktop.** They carry SDL2, but the copy they had was Ubuntu's, and that one doesn't load unless a
dozen and a half other libraries are installed. A fresh Ubuntu 22.04, 25.10 or 26.04 lacks one of them (`libdecor-0.so.0` or `libXss.so.1`), and there
`dsun` ended at once with "cannot open shared object file". The downloads now carry an SDL2 built from its own source, which looks for those
libraries as it starts and does without any that is missing. **Dev**: `sdl2/` in `tools/setup_builder_tools_linux.sh`; `tools/package_linux.sh`
refuses a package that needs any library but the C library's to start; the smoke job no longer installs the ones a desktop may lack.

**Far figures on the wide map keep their shadows** (both games, with the mod). A figure casts its shadow from its picture, and the game keeps only the
pictures it needs near the party. So people farther off stood without one, or theirs came, went and changed from moment to moment while they
stood still: a guard's in the slave pens 41 times in 8 seconds. In *Wake of the Ravager* a walker's shadow was missing for about a seventh of a second
at a time (#412). The map now remembers the shadows itself. **Dev**: `runtime/wide_shadows.h`, `render_world_page` in
`runtime/wide.c`; `tests/wide_shadows.c`, `far_shadows` in `tests/wide_rest.c`; [how it works](docs/SHATTERED-LANDS-WIDE.md#figures-in-the-outer-map).

**The wide item box lists what an item does** (both games, with the mod). Saving throws, ability scores, AC from rings and cloaks of
protection, a spell cast on a hit or kept while worn, a robe's extra spells or Shapeshift, movement and light: each has a row under the game's
own lines. The words come from the Loader (Obsidian Edition 3.0.0). **Dev**: `read_item_powers`, `read_box_item` and `powers_of_box` in
`runtime/wide_screens.c`; `powers` in `tests/wide_item_rows.c`; [WIDE-SCREENS](docs/WIDE-SCREENS.md).
A weapon's own text, such as the cahulaks' TANGLE, keeps its last line under them (#444): the rows stand closer where the room is short.
**Dev**: `board_words`; `tests/wide_item_fit.c` reads every word in the games' own letters.

**Entry lists for the mod's helpers with the Wyrm Silk Robe** (both games). The robe is worn on the chest and grants no wizard spells, and both
helpers now know it from the Veiled Robe. **Dev**: `entries/ds1o-c8e6c285` and `entries/ds2o-c03bbd0f`, for the helpers that Obsidian Edition
3.0.0 ships (they keep F5 and F9 during a save, too); `tools/converge_mod.sh` was clean in round 1 for each.

**The game's clock keeps its time in a crowd** (both games). While the wide map draws moving figures the game stands still for a moment, and the
clock lost what went past a 50th of a second: with the mod's figures moving in the slave pens *Shattered Lands* ran at 95 of its 96 ticks a second, and
at 78 on a busy computer. It now makes up as much as a tenth of a second each time: 96, and 92 on the busy one; *Wake of the Ravager* there went
from 83 to 96 (#413). **Dev**: `PIT_CATCH_UP` in `runtime/bios.c`, `ticks` in `tests/bios_text.c`; `DS_TRACE_IRQ` tells the ticks lost.

**The edges of the wide map keep up with the game** (both games). With the camera still, the map is drawn anew a part at a time, and at some
steady speeds the same few parts got every turn: what changed near the picture's edges could stay as it was until the camera moved (#411).
Now each part has its turn, whatever the speed. For the first moments after a load or a closed window, shadows and other pictures could be
missing there too, and a strip of wall beside a figure could flicker (#412). **Dev**: `draw_world` and `draw_close_views` in `runtime/wide.c`;
`page_turns`, `settles` and `close_view_edge` in `tests/wide_rest.c`; [the measurements](docs/SHATTERED-LANDS-WIDE.md#figures-in-the-outer-map).

**Dev: the checks run on several machines at once.** One Linux machine built the program and then ran every test in a row, 30 to 40 minutes.
Now one builds it and hands it, encrypted, to six that share the tests, and the `linux` job fails unless every case of the suite ran in exactly one of
them ([RELEASE](docs/RELEASE.md#the-checks)). `tools/ci_bundle.sh`, `--part`, `--counts` and `--total` in `tests/run.py`, `tests/unit/test_ci_bundle.py`.

**The status box keeps its own words in a fight** (both games). A blow's red splash, its number or a "Miss" that fell where the game's small
view has its status box showed a second time, much bigger, on the wide view's box, and was cut off on the map (#382). They now stay off the box
and show whole over the one who is hit. **Dev**: `take_status`, `box_mark` and `box_changed` in `runtime/wide.c`, `status_box` in `tests/wide_rest.c`.

**Beasts and people move while they stand** (both games, with the mod). A wyvern keeps its wings going where it stands and most people
breathe; **A** stops it. In the wide view each of their drawings slides into the next, so a chest or a head no longer jumps by a dot; whoever walks
or fights stays as sharp as before. With the camera still, the wide map now draws only the parts around what changed: a crowd of 15 such figures took
half of the game's time before, and slowed its clock. Figures half cut off at the wide view's edges move too. **Dev**: `draw_close_views` and
`ease_figures` in `runtime/wide.c`, `runtime/wide_ease.h`; `runtime/wide_view.h` tells the game how much of the map is seen (mod #1718); the mod's figures are for this program alone, so
`tools/build_mod.sh` and the build check tell its Loader so (`launch.RECOMPILED_NOW`).

**The Obsidian Edition needs both games.** The mod now takes pictures from the files of both, so it starts only with *Shattered Lands* and
*Wake of the Ravager* both on the computer, whichever one you play. The picker says which one is missing; a click asks for its folder, and a
GOG, Steam or original disc copy will do. Nothing is started or changed until it is found, saves included. The games without the mod still need only
themselves. **Dev**: `other_game`, `ask_other_game` and `DS_OTHER_GAME` in `runtime/main.c`
([DESIGN](docs/DESIGN.md#both-games-for-the-mod)); the mod's two tiles in `recomplauncher.json` take both folders; `tests/unit/test_start_mod.py`.

**Wake's opening no longer stops while the narrator speaks**. On a slow computer, or in a build made without optimization, the opening
of Wake of the Ravager could stay on the dragon's picture for ever: START GAME never reached Tyr. The narrator's voice is played in pieces, and the
sound card's call for the next piece was looked for only at moments when the game had such calls switched off. A call that finds them
off now comes through as soon as they are on again (#388). **Dev**: `g_irq_held` in `runtime/bios.c`, `recomp_enter` in `runtime/dispatch.c`,
`driver_loop` in `tests/bios_text.c`.

**Play with a game controller** (both games, with the mod or without). The left stick moves the pointer, A and X are the mouse's buttons, the
D-pad walks, the shoulder buttons change the leader or, in a fight, pick the enemy, and Start opens the menu; holding the right trigger gives the
rest. Nothing to switch on, and a handheld's built-in controller works too: [With a controller](docs/PLAYING.md#with-a-controller). **Dev**:
`runtime/pad.c` turns the controller into SDL's own mouse and key events for every window; `pad_look` in `runtime/host.c`, `controller_settings`
in `runtime/main.c`, `tests/pad.c`; `DS_PAD_PLAY` plays a scripted one in a test.

**The wide map stays through a fight's blows and kills** (both games). Now and then, at a killing blow or as a spell hit, the wide view gave
way to the small picture with plain borders for three seconds, and a talk box that opened then stood on black. To show a new picture the game
moves its others about in memory, and a drawing of the wide map begun halfway through that never ended. None begins there now. Should a
drawing give up for some other reason, the game goes on drawing the map, and the last whole one stays dimmed behind a window.
**Dev**: `store_ways` in `tools/lift.py`, `wide_store_scope`, `tick_may_draw`, `flip_gave_up` and `keep_map` in `runtime/wide.c`, `tests/wide_rest.c` (#386).

**Travel by the world map** (both games). In the mod's world map a click on a place the party has been to shows how far it is, and TRAVEL
takes it there, area by area, with the hours on the calendar; foes who see it on the way stop the trip. The map lights up the place under
the pointer. **Dev**: the entry lists of the mod's new helpers (`entries/`); no code of this program but the pages' buttons below (#378).

**The wide map stays on a busy computer** (both games). When other programs held the computer for a moment, one drawing of the map could take
over half a second, and the wide view gave way to the small picture with plain borders. On a still map, such as a fight waiting for your move, it stayed
so until something moved. Time that other programs take no longer counts, and a map that did give way comes back by itself after three seconds (#377).
**Dev**: `wide_pass_tick` and `map_when_rested` in `runtime/wide.c`, `runtime/host_thread.c`, `tests/wide_rest.c` (#379).

**No jump to the small 4:3 picture as a window opens or closes, and clean corners on the talk boxes** (both games, the wide view). When a
message closed and the game still had work to do before it was back on the map (a crowd throwing down its coins), the game's bare 4:3 page showed
for a quarter of a second; NO PATH FROM HERE could do it too. The last picture now stays until the map or the window is there. And the cut corners
of a talk's two stone boxes show the dimmed map behind them, not a few of its bright pixels. **Dev**: `BARE_PAGE_US` in `wide_background`
(`runtime/wide.c`), `TALK_CORNER` in `wide_screen_draw` (`runtime/wide_screens.c`), `CONVERSATION_CORNER` in `runtime/conversation_art.c`,
`tests/wide_window_closing.c` (#376).

**The buttons of the mod's pages light up** (both games). In the Journal, the world map, the Keys page and the calendar a button lights up
under the pointer, as the games' own do, and sinks while the mouse is held on it. **Dev**: each button's two looks follow the pages in `PAG1`
([WIDE-SCREENS](docs/WIDE-SCREENS.md#the-loaders-pages)); `draw_page` in `runtime/calendar.c`, `tests/calendar.c` (#375).

**Arrows, thrown weapons and spell bolts are seen in flight** (both games). A bow was drawn and the foe was hit, with nothing seen between:
the games' flight has no timer, so here it was over between two pictures, and the wide view, which draws the map itself, left it out as well.
Each step now takes 2 ms, DOSBox's pace (a shot across the street about a twentieth of a second), and the wide view shows it.
**Dev**: `flight_steps` in `tools/lift.py` (Shattered Lands 82314h, Wake of the Ravager 8F0BEh in DSUN.EXE), `flight_step` in `runtime/bios.c`,
`wide_flight_step` in `runtime/wide.c` (#374).

**The mouse wheel moves through the mod's Journal** (both games). In the Loader's pages over the paused game the wheel does what
Up and Down do, so it picks the quest or talk above or below, and the list follows. The mod's game menu opens with Escape now, in place
of the question EXIT: SAVE GAME?; no entry lists change with it. **Dev**: `display` in `runtime/calendar.c`, `tests/calendar.c`; the test plays that open the menu
press Escape (#373).

**The mod's bigger game menu works here** (both games). A click on one of the game's own buttons in it ended the program with
"Stack overflow!", and in the wide view the menu was cut off round the options window and a corner of the map's menu button showed
beside its frame. **Dev**: `jump_table` in `tools/find_funcs.py` reads the mod's own search in the menu's click routine;
`over_hud` in `runtime/wide_windows.c`, `menu_box` in `runtime/wide_screens.c` and `before_map` in `runtime/wide.c`; the test case `mod-game-menu`. The entry
lists for the mod's helpers are as they were (#372).

**Pages from the Loader, not the calendar alone** (both games, with the mod's world map and new game menu). The window
that shows the Merchants' Calendar over the paused game now shows any pages the Loader sends, with their own buttons and
keys, and a button can ask the Loader for the next page. A Loader from before this still opens its calendar. **Dev**: the `PAG1`
packet in `runtime/calendar.c` ([WIDE-SCREENS](docs/WIDE-SCREENS.md#the-loaders-pages)), `tests/calendar.c` (#369).

**The ADD list with a card of the chosen character** (both games, with the mod). The mod's new list of saved characters works here as it does in
DOSBox. **Dev**: `entries/ds1o-675060cf` and `entries/ds2o-3bda9151`, for the mod's helpers with the card; `tools/converge_mod.sh` opens the list (#370).

**A newer mod no longer stops Wake of the Ravager as it starts** (both games' lists). For a mod newer than the program, the program carries the
lists of older ones over. The addresses in the game's overlays were moved all alike, but a helper of another size has each overlay in another place,
and one wrong address stopped Wake at its start. They now go with their own overlay. **Dev**: `@mod<N>+Xh` in `carry.txt` (`tools/entries_carry.py`, #371).

**The spells window of the wide creation board no longer stays at too high a level when the game is slow to take clicks** (both games). The window opens at
its highest level, and the program clicks `LEVEL` down to the level you pick from. It gave up after nine clicks, also when the game had
taken none of them. It now counts only the clicks the game took, and gives up after 30 seconds: `LEVEL` is then yours to click. **Dev**: `pick_autoclick`
in `runtime/wide_creation.c`, `own_page` in `tests/wide_done_search.c` (#367, issue #366).

**Entry lists for the mod's last helpers, two entries more** (Shattered Lands, #368). Both are in the helper's pages of the save window, met
while the Grey Isles' rebuilt talks were played here. **Dev**: `entries/ds1o-d1ce379f`.

**The spells window of the wide creation board keeps up on a slow computer** (both games, #365). On a very busy computer the window could turn
past the page with the spells you can pick, or open at a level you can't pick from yet, and after `DONE` the program could stop after
one of your spells and leave the rest for you to pick again. It now waits for the window to be drawn and for each of its own clicks to be taken.
**Dev**: `pick_autoclick` in `runtime/wide_creation.c`. A script's `click=` and `rclick=` go through the same queue as a player's: a
press set only for 120 ms was lost when the game didn't read its mouse in that time, which failed `sl-mod-board-spells` on GitHub. The new step
`wait=` stops a script's clock until the creation board is ready, and both games' spells tests use it.

**Magic gear that gives light, in the wide view** (both games, #364). The mod's weapons of fire, the Fire Ruby, the Light of Dawn and the
Crystal Sword light the whole wide map here as they do in DOSBox. The last two shine blue-white, smaller than the Eternal Light
Coin: the mod's two new kinds of light, 7 and 8. **Dev**: `light_world` in `runtime/wide.c`, for helpers with the mark `COOL`;
`entries/ds1o-d1ce379f` and `entries/ds2o-634df47f`, for the mod's helpers with these lights. A list carried from an older
helper no longer brings a table's own label along as code (`tools/entries_carry.py`): one of Wake's took the compiler over 20 minutes.

**Keys, and clicks beside them, no longer break the pick windows of the wide creation board** (both games, #363). With the window that `SPELLS`, `PSIONICS` or
`WEAPONS` opens on the board, Escape threw the new character away, and E could turn the window into the EFFECTS page, which then
didn't close. The game now gets no key presses while such a window is up; its own EXIT closes it, as before.
A click beside the window reached the board under it (where `WEAPONS` stands is the game's DONE, so the character was made with the window
still open); it does nothing now, also with the windows that open after DONE. The 4:3 board and DOSBox don't
have these buttons. **Dev**: `wide_creation_window` and `wide_creation_press` in `runtime/wide_creation.c`, `runtime/host.c`.

**The list of entries a play adds to keeps all its lines** (both games, #362). When a play found a new place in the middle of a
routine, the program wrote `inside.txt` again with only its first 64 lines, so the next build could miss entries it had before.
Only a program built again after such a play was touched. **Dev**: `runtime/inside_list.h`, `tests/inside_list.c`.

**Entry lists for the mod's helpers with travel time and waiting** (both games, #362). A trip between regions moves the clock, and a
fire ring asks whether to rest or to wait, on this program as in DOSBox. The lists also cover the mod's view after a fight and
its walk arrow in the computer's turns. **Dev**: `entries/ds1o-e9554c16` and `entries/ds2o-1833b3b3`, for the mod's pull requests
#1553 and #1559. `tools/converge_mod.sh` was clean in round 1 for each.

**A translation's longer words no longer change numbers in the game's code** (both games, #361). A longer text for `PSIONIC BLAST` in
Shattered Lands changed the sound timer's sums and one for `LAWFUL GOOD` in Wake of the Ravager broke a table, because each text sits
in memory at a number that the code also uses for something else. Only a game built with a `DSUN_STRINGS.TXT` was touched.
Found with ElWardoLoco's Preserver Decomp's table of every place in Shattered Lands that points at a text. **Dev**:
`tools/game_strings.py` takes a number for a pointer only where it is used as one, and knows the overlays' stubs are code;
`tests/unit/test_game_strings.py`.

**The docs read in full before 0.3.0** (#359). Every page was checked against the program and the scripts. The README and the guide to
playing now start with the download that carries the mod, on Linux too, and say which copy of the mod is used when a player has
one of their own. `docs/BUILDING.md`, `docs/DESIGN.md`, `docs/RELEASE.md` and `docs/WIDE-SCREENS.md` had small facts mended, and
two wide-view pictures (the arena at night, Tyr by day and night) were retaken. From issue #442: updating with an older mod still there, naming a
game's folder on Linux with no folder window, a first start step by step in `docs/START-HERE.txt`, the key that stops the figures' movements, and a
new picture of a game that isn't found.

**Entry lists for the mod's helpers with clean names in the weapon window** (both games, #360). **Dev**: `entries/ds1o-8b128806` and
`entries/ds2o-e4a2c004`, for the mod's pull request #1539. `tools/converge_mod.sh` was clean in round 1 for each.

**Entry lists for the mod's helpers with the opening blow against a Cloak of Displacement** (both games, #357). **Dev**: `entries/ds1o-28d2d97b` and
`entries/ds2o-59153104`, for the mod's issues #1510 and #1511. `tools/converge_mod.sh` was clean in round 1 for each.

**Six routines of each game that no call names are translated too** (both games, #358). Found by ElWardoLoco's Preserver Decomp in
Shattered Lands; Wake of the Ravager has the same six. Four are the text printer's ways to set a line ("%P" in a text's format: no
text of either game or the mod has it), two are called by a sample driver this program never chooses. So nothing a player met was
missing. **Dev**: `tools/find_funcs.py` follows a near table indexed by DI under a mask, and a routine handed on as
`mov ax, imm / push cs / push ax`; `tests/unit/test_find_funcs_pointers.py`.

**Entry lists for the mod's helpers that keep a fire weapon's kill** (both games, #356). **Dev**: `entries/ds1o-cf821fba` and
`entries/ds2o-774ce64c`, for the mod's pull request #1504. `tools/converge_mod.sh` was clean in round 1 for each. In both games the
last foe of a fight, killed by a weapon that casts Produce Fire, counts for its quest, without a missing function.

**A bug hunt before 0.3.0** (both games; #355, branch `claude/bug-hunt-0-3-0`). **Fixed**: the game's window always opens whole on the screen, its title bar
within reach: with a window of 1920x1080, a size the mod's Loader offers, on a screen of that size, most of the bar was above the top. A full disk
no longer empties `dsun.ini`. The check of the saves folder never touches a file that was there (#354). A newer mod unzipped beside the program is used,
and one from a second download, in a folder ending in " (1)", is found. Windows: the mod's Loader finds its Python after 0.3.0 is unzipped over 0.2.7, and a game folder
written with a backslash at its end starts with the mod. **Dev**: `window_in` (`runtime/picker.c`), `tests/titlebar.c`, `tests/ini_file.c`,
`tests/unit/test_mod_beside.py`, `tests/unit/test_downloads.py`, `tests/unit/test_prepare.py`, `tests/release_mod_search.py`.

**Entry lists for the mod's helper with Spiritual Hammer's level mended** (Wake of the Ravager, #353). **Dev**: `entries/ds2o-ae394392`,
for the mod's pull request #1481. `tools/converge_mod.sh` was clean in round 1. A whole fight with Tyr's Draxans, the hammer's
hits in it, ran without a missing function. Shattered Lands' helper is the one before it, `ds1o-45dcab7b`.

**Saves, folders and the mod's copy with a data folder** (both games, as RecompLauncher starts them; #352; issues #339 to #351).
**Fixed**: SSI's party transfer
didn't see the saves in the data folder (#342); a game started, and lost every save, when the saves folder couldn't be written:
the program now says so first (#340). A save's delete or rename through DOS leaves the game folder's own copy (#343; neither
game's save window has such a button, so it is a safeguard). Two game folders given the wrong way round are named (#339), a game that isn't found is
said in a window (#348), and a folder given as `../Dark Sun` is found again from anywhere (#350). A damaged game module is built
again (#347). An empty CD folder no longer stands for the CD (#341), and a CD that can't be unpacked says which folder (#349). The
mod's copy in the data folder gets back files that are missing or cut short (#344), leaves the player's own files alone (#345) and
is used even without its `SOURCE.txt` (#351). On Windows the program works in a folder with letters such as é in its name (#346),
and so do the wide windows' texts and the calendar for a user name with one. **Dev**: `runtime/host_names.c`, `--game-ds1=`,
`--game-ds2=`, `FILES.txt`; tests in `tests/dos_files.c`, `tests/iso_unpack.c`, `tests/unit/test_prepare.py`,
`tests/unit/test_start_mod.py` and, for #346, `tests/release_mod_search.py` on the Windows runner.

**Entry lists for the mod's redrawn wall shade** (Wake of the Ravager, #338). **Dev**: `entries/ds2o-bea6208a`, for the mod's pull request
#1444 (the walls' shade of Tyr, the forest ruins and the ruined keep drawn from a table). `tools/converge_mod.sh` was clean in
round 1. The shade is on the same pixels as the mod's own picture of each map, in the 4:3 picture and across the whole wide view.
A whole fight with Tyr's thieves and a rest at the volcano's fire ring ran without a missing function. Shattered Lands' helper is
the one before it, `ds1o-45dcab7b`.

**Entry lists for the mod's caught thief fix** (Shattered Lands, #337). **Dev**: `entries/ds1o-45dcab7b`, for the mod's pull
request #1437 (a caught thief's victim with no friends near fights too). Wake of the Ravager's helper is unchanged (`ds2o-85690daf`).

**Entry lists for the mod's helpers with the City of Draj** (both games, #334). **Dev**: `entries/ds1o-2be18bf9` and
`entries/ds2o-85690daf`, for the mod's pull request #1429, which opens Draj (Moonlight's glow) and takes in #1426 (Prismatic
Spray). `tools/converge_mod.sh` was clean in round 1 for each. In Shattered Lands a fight in Draj's pyramid and a rest in the
pens ran without a missing function. In Wake of the Ravager a whole fight with Tyr's miners did on the helper before #1426, and
the opening of the same fight on this one.

**Entry lists for the mod's Prismatic Spray** (Wake of the Ravager, #335). **Dev**: `entries/ds2o-8c142030`, for the mod's pull request
#1426 (the spell's seven rays, and a creature turned to stone that holds still). `tools/converge_mod.sh` was clean in round 1.
The last battle, with the Lord Warrior casting the spell, and a rest ran without a missing function. Shattered Lands' helper is
the one before it, `ds1o-caeabbb8`.

**Entry lists for the mod's caught thief** (both games, #333). **Dev**: `entries/ds1o-caeabbb8` and `entries/ds2o-043936f6`, for the mod's
pull requests #1424 (a failed pick starts a fight) and #1422 (lamps light the night again). `tools/converge_mod.sh` was clean in round 1 for each. Played in Shattered
Lands: a giant caught the thief and his camp joined the fight, with no missing function.

**Docs: three slips of the original seen in play** (#332, `docs/research/SL-ROUTINE-RULES.md`): the first three were made to happen in both
games, and the Obsidian Edition mends them (its pull request #1419). No new entry lists: its helpers are unchanged.

**The mod's creature spells play in a fight** (both games, #329). **Fixed**: the places where the mod gives a map's creatures spells of
their own (its pull request #1409) carry a byte after the site's number, which the build counted as code: in Wake of the Ravager
the first foe's turn of any fight ended in "Stack overflow!". **Dev**: `tools/build_image.py`; `tests/unit/test_site_args.py`.

**Entry lists for the mod's helpers of 2026-12-23** (both games, #329). **Dev**: `entries/ds1o-49faeb11` and `entries/ds2o-0d8823cc`, for
the mod's pull requests #1408 (fights that stopped), #1407 (map numbers up to 98) and #1409 (creature spells). `tools/converge_mod.sh`
was clean in round 1 for each; a fight in both games and a rest in Shattered Lands ran without a missing function.

**Continual darkness in the wide view** (both games, #327). **New**: the wide map draws the mod's new light kind 6, magical
darkness, over every other light; where it meets continual light both go out, as the helper's own pass does it.

**Entry lists for the mod's next helpers** (both games, #328). **Dev**: `entries/ds1o-93ae7226` and `entries/ds2o-546a2a37`, for the
mod's pull request #1372 (six new magic items, and with it the lanterns, the code audit and the item icons: #1394, #1390).
`tools/converge_mod.sh` was clean in round 1 for each, Shattered Lands' slave pens included.

**A failing Linux test stops a release** (#326). **Dev**: the build workflow's `publish` job waits for the `linux` job (the unit
tests and the whole regression suite) as it does for the Windows and the Linux start-up jobs. Before, a release could go out
with that job red or still running.

**The playing guide says when a game is built again** (#324, both games). **Docs**: after an update that needs newer game code, and
when an unmodded game's `DSUN.EXE` changes; a build that fails leaves the game made before as it was.

**A detailed code audit: safer builds, plain messages, and clicks that got lost** (#324, both games)
- A game made by an older Dark Sun Recompiled is made again once after this update. Before, an old one was
  kept, and Shattered Lands' menu showed a second pointer that stood still. A game without the mod is made
  again when its DSUN.EXE changes too.
- A build that fails or is stopped no longer costs you the game you had. When it stops, the box says why:
  another start still making it, a full disk, or a folder that can't be written to.
- The program says so when a game stops on an error, when it is started from a read-only place, and when
  `--game` names a folder that isn't a game's. Before, it just closed.
- On Windows, a line in another alphabet in a translation's DSUN_STRINGS.TXT no longer stops the build.
- Wide map: the ground at the original place of the icons and status box can be clicked, and changing the
  pointer with a right click cancels a walk to the outer map (its spot could be attacked on arrival).
- Wide shop: a click on an item made while its page is turning is no longer lost.
- Character creation: a double click on SPELLS, PSIONICS or WEAPONS no longer throws away the picks made.
- Character creation: on a busy or slow computer the spells, psionics or weapons window could stay unseen for as
  long as it was open, with only the darkened board on the screen.
- `dsun.ini` keeps your own `#` lines, and all its lines however many.
- Entry lists for the mod's new Wake of the Ravager helper (`ds2o-130766c8`): the runs found no routine missing.
- For developers: the release check knows every file of both games, and CI runs the build window's tests,
  which were always skipped.

**The guides tested as a new player, and put right** (#319)
- Where to unzip the program for the Obsidian Edition (inside the mod's folder), what the Linux download
  of 0.2.7 needs and what comes with 0.3.0, saving in Wake of the Ravager, its `cloud_saves`, the starting
  files of a game unpacked with `innoextract`, what Rebuild does (it asks first), and the size of a build.

**The Obsidian Edition comes with the program** (#318)
- Each release has the mod in its `obsidian-edition` folder, and a Python with Tk that runs its Loader, so
  the picker's OBSIDIAN EDITION buttons work with nothing else to install. A mod the player put beside
  the program is still used first. Linux releases carry NASM too, which the mod's builds need.
- RecompLauncher installs both at once: each game has a tile with the mod and one without
  (`dsun --obsidian --game=<folder>`). There the mod runs from a copy in the data folder that an update
  refreshes, with the player's settings kept (`tools/start_mod.py`), and its saves are in
  `saves/shatteredlands-obsidian` and `saves/wakeofravager-obsidian`.
- `tools/check_release.py` refuses a release without the mod, or with a helper it has no entry lists for.
- **Fixed**: the mod's release unzipped beside the program (or in its folder) is found under the zip's own
  name, `Dark-Sun-Shattered-Lands-Obsidian-Edition-<version>`, and in the second folder of that name that
  Windows' Extract All makes. With several there, the newest is used.

**Wake of the Ravager's CD found when RecompLauncher starts it** (#317)
- With a data folder (`--data` or `RECOMPLAUNCHER_DATA`) the program looked for the CD's files only in
  that folder's `cache/ds2`. A copy whose `cd` folder was unpacked before, with no `game.gog` beside it,
  played with no music, speech or CD scenes. The game folder's own `cd` is now read first.

**RecompLauncher support: Easy Setup, saves and settings under its data folder** (#316, Justin Watt)
- A `recomplauncher.json` at the top of both release archives (and of the AppImage): a folder input
  for each game, a tile that starts straight into that game, a setup step, the saves and log
  folders and a Saves action. `dsun` takes `--game=<folder>` as one argument, and
  `--prepare --game=<folder>` builds the game's module without a window, printing the builder's
  progress as `progress 0.NN <text>` lines for RecompLauncher and `progress 1 Already built` when
  `built-from.txt` shows the module is current (the builder removes it before it starts and writes
  it only when done).
- `--data <folder>`, or the `RECOMPLAUNCHER_DATA` environment variable, moves everything the
  program writes under that folder instead of beside the program: `dsun.ini`, `build/<game>`,
  `cache/<game>` (Wake of the Ravager's unpacked CD) and `dsun.log` (on Linux too, the start before
  kept as `dsun-previous.log`), with the saves
  and rosters in `saves/shatteredlands` or `saves/wakeofravager`. A save only in the game folder is
  still read and is copied into the saves folder before it is written; creates, deletes, renames
  and searches use the saves folder with the game folder's older copies hidden. Without it,
  everything stays beside the program and in the game folder as before.

**A mod release unzipped beside the program is found under its zip's name** (#323)
- The program looked for the mod only in a folder named `obsidian-edition`. It now also finds the newest
  `Dark-Sun-Shattered-Lands-Obsidian-Edition-<version>` folder beside the program or in its folder.

**A memory pass: sound blocks and the wide view's item box** (both games) (#320)
- A sound could stop dead: when the Sound Blaster told the game that one block had ended, and the game started the
  next at once, the end of the first block could cancel the second. The block is now closed before the game is told.
  The game's writes to the card also wait for the sound device's own turn, so an address or a block's start is never
  read half made (`tests/sb_dsp.c`).
- The wide view's item box kept 18 rows for an item whose lines can make more, so an item with very many properties
  wrote past them. It now has room for every row, and stops at the last (`tests/wide_item_rows.c`).

**A Linux release that needs nothing installed, as a tarball and an AppImage** (#309, Justin Watt)
- `darksun-recompiled-linux-x64.tar.gz` now carries what the builder and the program need, as the
  Windows zip does: SDL2 and the C++ and GCC runtime libraries beside `dsun` (found through an
  `$ORIGIN` run path), and `builder/` with a trimmed Python 3 (python-build-standalone) that runs
  `tools/build_game.py`, a cut-down Ubuntu 22.04 GCC and a native TinyCC as its fallback. Stock
  Linux, Steam Deck Desktop Mode and RecompLauncher's Flatpak no longer need system SDL2, Python or
  GCC to play the base games (the Obsidian Edition's NASM and Tk came with it later, in this release).
- Each Linux release also has `darksun-recompiled-linux-x64.AppImage`: the same folder with
  `AppRun`, a desktop entry and an icon, what RecompLauncher installs, with a repository
  `recomplauncher.json` at its root when there is one. Nothing is downloaded at first start.

**The window kept when you leave by EXIT TO DOS, and `dsun.ini` lines kept whole** (#311, both games)
- The window's size and full screen were written to `dsun.ini` only when the window was closed. Leaving by
  the game's own menu forgot them, so the next start had the old window. They are now kept either way, and
  so is a turn of the wheel's zoom made in the last second (`tests/quit_window.py`).
- A line added to the end of `dsun.ini` by hand with no Enter after it (`mt32roms=`, `guspatches=`) was
  joined to the next line the program wrote: `mt32roms=C:\MT32window=960x540`. The MT-32 or UltraSound
  music and the window's size were then both lost. Each line now stays on its own.

**In the wide view's fights, a click on the outer map lands where it points** (#313, both games)
- With the wide view, a spell, a shot or a look aimed outside the original game's own 320×200 view went to
  that view's edge instead: a Conjure Fire Elemental came there, not where the player clicked. A member's walk
  there could also be finished by the next member. In a fight, and with any pointer but the walk's, the map now
  scrolls until the spot is in the game's view, and the spot is clicked once
  (`docs/SHATTERED-LANDS-WIDE.md`, `tests/wide_rim_aim.c`).

**A fight's END MOVE menu no longer shrinks the wide map** (#313, Shattered Lands)
- The game puts that menu to the left of the member whose turn it is, and it can start a few pixels past the
  left edge of its screen. The wide view did not take such a window for one, and showed the original small
  picture in a coloured border while the menu was up. It now shows the part that is on the screen. A strip of
  the box with the member's name also no longer stays above or beside the menu that covers the rest of it.
  (Wake of the Ravager moves its map before it opens the menu, so the menu never starts past the edge there.)

**The pointer is no longer cut in half near the edge of the game's own view** (#313, both games)
- The game cuts its pointer at the edge of its 320×200 screen. In the wide view, a pointer that changed there
  (a right-click, or the edge of a foe) was drawn as the half the game had left. The program now keeps each
  pointer picture it has seen whole and fills in what was cut. A picture never seen whole since the start is
  still cut until the pointer comes away from the edge (`runtime/wide_pointer.c`, `tests/wide_pointer.c`).

**Wake of the Ravager's timer no longer runs slow** (#311)
- That game runs its timer at 1000 Hz. When two of its periods passed between two of the program's checks,
  it got one interrupt for both: about 0.5% of them were lost on a free computer and 4% on a busy one, and
  what the game times by them ran that much slow. Each period now has its own, up to 20 milliseconds' worth
  after a stall. Shattered Lands' timer runs at 120 Hz and lost none.

**The wide shop's shelf names the good under the mouse** (#305, both games)
- The merchant's wide shelf is drawn by the program, so the game never saw the mouse over it and its name
  strip stayed blank. A good on the game's own page now gets the game's point, and the game prints its name
  as for any item. A good on another shelf page gets it after a quarter of a second's rest, the game's page
  turned to it first. The strip keeps the last name when the mouse leaves, as the game's own shop does.

**No hover light left on when the mouse leaves the game's picture** (#301, both games)
- The game kept its last point when the mouse was over the wide view's own art beside a screen (the
  creation board's information panel, the inventory's side), the black bars, the title bar or the window's
  edge. The option, portrait, backpack square or name line under that point stayed lit. The game is now
  given a point with nothing to light there. Over the bars and the title bar the system pointer shows and
  the map doesn't scroll. A window
  drag, or a button held from the game, keeps the point.
- After a resize with the mouse still, a click acted where the mouse had been before the resize. The
  mouse's place is now taken again. A screen that centres the game's point as it opens (the inventory)
  no longer moves it away from the arrow at the mouse.

**The combat log drawn beneath the pointer in the wide view** (#295, both games, with the mod)
- The window draws the combat log just before the pointer, and after showing the frame it puts the map's
  pixels under both back. A frame repeated while the map scrolls so can't leave a copy of the log's border
  on the map (`tests/wide_panel_layer.c`).

**The pointer on a layer of its own in the wide view** (#293, both games)
- The game's own pointer routine now draws into a separate layer, kept off both of the game's display
  pages. The window draws it last at the mouse on every refresh, even between the game's frames: at 5×
  on the map at every zoom, at the screen's or window's size elsewhere. The searches that hunted for stray
  copies of the arrow in the picture are gone. Wake of the Ravager's SSI film, drawn with chained VGA
  writes, takes the same path. Outside the picture (the title bar, its grips, the black bars) only the
  system pointer shows. The 4:3 view (`DS_WIDE=0`) keeps the game's own drawing.
- The pointer tests (#291, #300; [docs/POINTER-TESTS.md](docs/POINTER-TESTS.md)): a trace of every mouse
  event and picture, window steps and shots, a checker that finds each arrow in a shot, the suite of cases
  in both games, and a self-test for Windows' display scaling. Off unless their settings are given.

**Entry lists for new helper releases** (#298, #299, #304, #306, #314, #315, the mod's helpers)
- DSCLOG `60d70fae` (daaki85/darksun-obsidian-edition#1184, the pens' defiler gone at the load):
  `entries/ds1o-60d70fae`.
- DSCLOG `c769a066` and DSCLOG2 `66bf5d56` (daaki85/darksun-obsidian-edition#1192, the combat log panel
  off while the map edge-scrolls): `entries/ds1o-c769a066`, `entries/ds2o-66bf5d56`.
- DSCLOG `d1f2965d` and DSCLOG2 `bc55f902` (daaki85/darksun-obsidian-edition#1187, Body Weaponry as a
  broadsword, the spells as the books have them): `entries/ds1o-d1f2965d`, `entries/ds2o-bc55f902`.
- DSCLOG `5c6cf0f8` and DSCLOG2 `688864f0` (daaki85/darksun-obsidian-edition#1211, the helpers' segment
  room): `entries/ds1o-5c6cf0f8`, `entries/ds2o-688864f0`.
- DSCLOG `ad4eded8` and DSCLOG2 `6c886aae` (#314; daaki85/darksun-obsidian-edition#1266, the greater
  doppelgangers' mirror images, and #1270, Wake of the Ravager answering after an attack and shadows that no
  longer flash): `entries/ds1o-ad4eded8`, `entries/ds2o-6c886aae`.
- DSCLOG2 `62c5c3f1` (#315; daaki85/darksun-obsidian-edition#1310, Wake of the Ravager's shade in the new area's
  colours at once): `entries/ds2o-62c5c3f1`. DSCLOG2 `130766c8` (#324; daaki85/darksun-obsidian-edition#1370, Reverse Winds, the helms and Turn Undead).
  DSCLOG `aecb87f6` and DSCLOG2 `99ba9639` (#327; the mod's #1374, the two lanterns):
  `entries/ds1o-aecb87f6`, `entries/ds2o-99ba9639`. DSCLOG `93ae7226` and DSCLOG2 `546a2a37` (#328;
  the mod's #1372, magic for the vendors): `entries/ds1o-93ae7226`, `entries/ds2o-546a2a37`. DSCLOG `49faeb11` and DSCLOG2
  `0d8823cc` (#329; the mod's #1407, #1408 and #1409): `entries/ds1o-49faeb11`, `entries/ds2o-0d8823cc`. DSCLOG `caeabbb8` and
  DSCLOG2 `043936f6` (#333; the mod's #1422 and #1424): `entries/ds1o-caeabbb8`, `entries/ds2o-043936f6`. DSCLOG `2be18bf9`
  and DSCLOG2 `85690daf` (#334, #335; the mod's #1426 and #1429): `entries/ds1o-2be18bf9`, `entries/ds2o-85690daf`. DSCLOG
  `45dcab7b` (#337; the mod's #1437), DSCLOG2 `bea6208a` (#338; the mod's #1444, the walls' shade):
  `entries/ds2o-bea6208a`. DSCLOG2 `ae394392` (#353; the mod's #1481): `entries/ds2o-ae394392`. DSCLOG `cf821fba` and DSCLOG2 `774ce64c`
  (#356; the mod's #1504, a fire weapon's last kill): `entries/ds1o-cf821fba`, `entries/ds2o-774ce64c`. DSCLOG `28d2d97b` and
  DSCLOG2 `59153104` (#357; the mod's #1524, a Cloak of Displacement's opening blow): `entries/ds1o-28d2d97b`, `entries/ds2o-59153104`.
  DSCLOG `8b128806` and DSCLOG2 `e4a2c004` (#360; the mod's #1539, the weapon window and Wake's kits): `entries/ds1o-8b128806`,
  `entries/ds2o-e4a2c004`. DSCLOG `e9554c16` and DSCLOG2 `1833b3b3` (#362; the mod's #1553 and #1559, the view after a fight and travel
  time): `entries/ds1o-e9554c16`, `entries/ds2o-1833b3b3`. DSCLOG `d1ce379f` and DSCLOG2 `634df47f` (#364; the mod's #1579,
  magic gear that gives light and creation's pick windows): `entries/ds1o-d1ce379f`, `entries/ds2o-634df47f`. DSCLOG `675060cf` and
  DSCLOG2 `3bda9151` (#370; the mod's #1601, the ADD list's card): `entries/ds1o-675060cf`, `entries/ds2o-3bda9151`. DSCLOG `e3e96303` and
  DSCLOG2 `184a9cd1` (#378; the mod's #1642, travel by the world map): `entries/ds1o-e3e96303`, `entries/ds2o-184a9cd1`.
  Obsidian Edition 3.0.0 ships later ones, DSCLOG `c8e6c285` and DSCLOG2 `c03bbd0f` (above, with the Wyrm Silk Robe).
  Each converged clean with `tools/converge_mod.sh`.

**Docs** (#302, #307, #308)
- CLAUDE.md points to the mod's writing style guide for any game text, and asks for the guide read in full and
  every checklist item run (#307); the docs review of 21 December (#308).
- The docs review of 25 December: the guide and the test session tell the mod's own pages (the menu, the Journal, the world map, the keys), and
  every page how much of the games past their opening areas has been tried on this program. The README warns of the alpha first, then
  begins with [Start here](README.md#start-here), five steps for a new player, and lists the features after them, shorter.

**The picker drawn whole on Linux again** (#297, issue #296)
- The picker, build question and Building window are cut to the stone's shape on Windows only. On Linux (SDL 2.32,
  KDE Plasma, Wayland and X11 drivers) the shaped window painted white with a garbled strip; it is now a plain
  borderless window there, with the black around the stone, as before 0.2.7.

**The wide creation board's pick buttons packed to the right** (#290, Daaki, 2026-12-19)
- SPELLS, PSIONICS and WEAPONS sit side by side against the parchment's right edge, only those due: one not
  due leaves no gap (PSIONICS alone, or SPELLS for a preserver with no discipline, used to sit where it would
  with the others beside it). The `*-mod-board-spells` and `*-mod-board-psionics` cases click the new places.

**A Dark Sun title bar for the game** (#285, Codex's)
- Drag the stone bar or Alt-drag the picture to move the game. Drag an outer edge or corner to
  resize it. The minimise and close buttons disappear with the bar in full screen.
- The picker, questions, messages and Building window keep their stone outlines without a bar.
  The picker has an Exit button and keeps the sun black while the desktop shows through above its fire.

**Files from somebody else can do less harm** (both games). The program ran a game's compiled code from a `build` folder in the folder it was started
from, and took an Obsidian Edition from there too, before its own: started in a downloaded or shared folder, it could run a stranger's program. Now it looks
only beside itself and in its data folder. A damaged or tampered CD image (`game.gog`) can't write files outside the game's `cd` folder any more: it is
refused, and the message says to reinstall the game. The mod's list of files can't name one outside the mod's folder. And a game's call that reads or
writes past the end of its memory moves only the bytes that fit. Nothing needs building again. **Dev**: `module_root` and `checkout_root` in `runtime/build.c`, `mod_place` in
`runtime/main.c`, `plain_name` in `runtime/iso.c`, `guest_room` and `dos_canonical` in `runtime/dos.c` (a name's last dots and spaces are dropped, as DOS does;
Windows' device names are no files: `runtime/safe_names.h`), `inside` in `tools/start_mod.py`, each with its tests.

**Wake of the Ravager on Linux: no more empty files with a nonsense name.** At each change of area the game makes a file from a name it never set. DOS and
Windows refuse such a name; on Linux an empty file was left in the game's folder and stayed open, so some 45 areas into one sitting no save or area could have been
opened any more. It is refused now, as in DOS (`controls` in `runtime/dos.c`). A file of that kind already there (`\203X\024`, 0 bytes) can be deleted.

**A save is always a whole one** (both games, with the mod or without). The games write over the old save as they go, so a full disk or a crash in the
middle left neither. What a game writes now goes to a new file, which takes the save's place in one step when it is all on the disk; until then
the old one stays. A drive that failed once could have an older save from the game's folder put over a newer one, a rename write over a save, a deleted
save come back, or every slot look empty: such an error is told to the game now, never taken for "there is none". A save that another
program put in the slot meanwhile is kept beside it, as `SAVE01.SAV.other`, also when it is just as long and has the old one's date (#445), and a backup made of links stays as it was; so does a save that a program which looks for equal files made one with the running game or with another save, by a second name or by a link. With the same game started twice by
mistake, or a disk that filled up as you changed area, the next save could be made of parts of two games: now each saves its own, whole. If the disk is full, the save is read-only or
another program holds the file, a message asks whether to try again, also as you close the game's window, which then waits until the save is made, and nothing of the save is lost while it waits: the games themselves said "GAME SAVED"
to some such errors, and closed at others. The game is told the disk's real free space, and doesn't start with a saves folder that has no room for a save. **Dev**: `runtime/own_saves.h`, `runtime/new_file.h`, `tests/own_saves.c`
([DESIGN](docs/DESIGN.md)); the `.deleted` note holds a checksum too.

**An older Obsidian Edition beside the program no longer starts in the new one's place** (both games). Unzipped beside the folder of the 2.21.7 you had,
0.3.0 would have started 2.21.7 and not said so. The first OBSIDIAN EDITION button now asks which to play. The new one first copies your settings, Journal,
named saves, the items made for a party taken to Wake of the Ravager, the numbers of the items on maps of your own, saves kept from a map's test, and your own areas from the old folder, which stays as it is. It asks until every file
is found in the new folder, the same byte for byte: nothing else is remembered between two starts, so a copy that was cut off, or files lost or changed on the way,
are made good by the next one (#395, #410, #414, #417, #425, #426, #428 to #431, #433). Nothing in the new folder is written over, moved or removed (#399, #409, #415, #423),
and nothing is copied while the old version plays or writes a file (#416, #427, #435). A new file
has no name another program could use until it is whole (#438, #440). Saves on a drive that isn't connected are not taken for none: a message says so, and
Start anyway plays without them for now (#424), nor are ones whose drive goes off during the copy (#434). Folders from Windows with names in another case count too (#432). After a map's test that was cut short, the old one
starts first, to put your own saves back (#396). With a data folder, an update no longer takes saves that wait to be put back for the mod's own files (#422),
nor an area of yours that has the name of a new one (#436, #437). With several older ones there, a list asks
which one is yours: only that one is copied, or starts with Old version, and the others stay as they are. A drive that fails as the program looks
for them is said, where one of them started by itself or was passed over, and Start anyway leaves out a folder your account can't read. A start with `--obsidian` asks too. Keep the old one, and the picker shows its version. **Dev**: `mod_place`, `find_mod_root`, `last_mod`, `older_than_ours` (by `__version__`) and `settle_older_mod` in `runtime/main.c`, `tools/carry_mod.py`, `tools/new_file.py`;
`tests/unit/test_mod_beside.py`, `test_carry_mod.py`. An older one is asked about wherever it is, also under
another name, or where the program is unzipped into it, or where `mod=` names it (#442), or where the mod of an earlier release of this program lies. If the folder that was yours isn't there, as on a drive that is off, a
message says so. A newer mod of your own beside the program gets your files the same way; one of the same version doesn't take over from the one you play. The
picker and `--obsidian` start the same mod. The version you played last starts again, and another never does without a question: `dsun.ini` remembers
which one it was (`mod=`), and which newer one you turned down for it (`oldmod=`). Enter held down on the picker answers no question after it.

## 0.2.7 alpha (19 December 2026; for Obsidian Edition 2.21.7)

**The calendar opens from the combat log's date on Windows** (#288, Daaki, 2026-12-19)
- A click on the date did nothing in Recompiled on Windows: the Loader handed the calendar over, but the
  program kept the mailbox's name in SDL_getenv's one Windows buffer, which the next setting read
  overwrote, so it never looked in the right file. It now keeps a copy of its own (`runtime/calendar.c`;
  `tests/calendar.c` overwrites the name after the start, as Windows did). Linux and DOSBox were fine.

**No Windows title bar on the program's windows** (#286, Daaki, 2026-12-19)
- The picker, the build question, the Building window and the game's window are borderless. The first
  three move by dragging their stone frame (anywhere but a button). The game's window moves with Alt
  held and a drag, and resizes with Alt held and a drag near an edge or a corner; without Alt every
  click is the game's. Alt+F4 closes it. Full screen (F11, Alt+Enter) is as before.

**The wide creation board's pick windows: a class change after a pick, Friends, one size, the buttons' light** (#287)
- A class changed on the board after SPELLS, PSIONICS or WEAPONS left the scores blank and no class to pick (and
  could end in "Failed to open window"): the game's windows left the board's creature being made and window on
  show their own (SL DS:11A0h/11A4h, the sequel's DS:142Dh/1431h). Both are put back after each window, with the
  sheet on show as before (`sl-mod-board-class-change`, `wotr-mod-board-class-change`).
- Friends picked on CHOOSE A SPELL closed the window, as if EXIT, when the slot's sheet had no kit (KIT_OPEN,
  FFh): its bit is in that byte. The window now sees "no kit", 0, which the helpers read the same.
- The spell, power and weapon windows (and the EXIT question over them) are all drawn at 5x where the game puts
  them; each zoomed to its own box, the spell and power windows came at 8x and the weapon window at 5x.
- SPELLS, PSIONICS and WEAPONS light up with the mouse over them, each alone, and no longer with STORE: they are
  carved from STORE's unlit look, and the lit one when the mouse is over them.

## 0.2.6 alpha (18 December 2026; for Obsidian Edition 2.21.6)

**Entry lists for free look in the enemies' turns** (#279, both of the mod's helpers)
- Entry lists for the mod's DSCLOG `e803e61c` and DSCLOG2 `c237afa3` (daaki85/darksun-obsidian-edition#1058, free look
  in the foes' turns, and #1065, its fight test, level with #1022/#1053/#1063): `entries/ds1o-e803e61c`, with
  `entries/ds2o-c237afa3` joined to #282's list (and the stepping-stone lists `ds1o-746e3cf0`, `ds2o-414db2e8`).
- The wide creation board opens a pick window (PSIONICS, WEAPONS, SPELLS) only from the game's own code with
  interrupts on, never inside a helper's hook: one opened there was deaf to the mouse (`runtime/bios.c`,
  `runtime/wide_creation.c`; the `sl-mod-board-*` cases).

**A wider monster Look box with Obsidian Edition's monster details enabled** (#278, Codex's)
- In widescreen, both games show combat stats beside the original Look rows and expand the box vertically for longer descriptions. Without the mod or with monster details switched off, the original 92-pixel box stays unchanged.

**Entry lists for new helper releases** (#282, both of the mod's helpers)
- Entry lists for the mod's DSCLOG `dcf658f4` and DSCLOG2 `c237afa3` (daaki85/darksun-obsidian-edition#1022, #1053
  and #1063: the high-level spells, Dragon Kings' slots past 20th, thieves' illusions):
  `entries/ds1o-dcf658f4`, `entries/ds2o-c237afa3`. `tools/converge_mod.sh` was clean in round 1 for each; the
  regression suite's 23 cases pass with the mod.

**Docs: installing on Windows, shorter and with pictures** (#280)
- README and PLAYING's Quick start give the Windows install as four or five plain steps (download, Extract All to `C:\Games`, double-click `dsun`, More info and Run anyway at SmartScreen's box, click a game and Build it), each with a picture from a Windows runner, and the same for the Obsidian Edition (the zip extracted into the mod's folder). The picker's details moved to "Starting a game".
- `tests/windows_install_pictures.py` and the `windows-install-pictures` workflow take those pictures again, as a player installs the release, when the steps or their windows change.

**Entry lists for new helper releases** (#281, both of the mod's helpers)
- Entry lists for the mod's DSCLOG `e04ea710` and DSCLOG2 `10e20c0f` (daaki85/darksun-obsidian-edition#1041: the
  area editor, whose COPY rows cover every region, and DSCLOG2 opening the regions' copies):
  `entries/ds1o-e04ea710`, `entries/ds2o-10e20c0f`. `tools/converge_mod.sh` was clean in round 1 for each; the regression suite's 23 cases pass with the mod.

**Docs: the order `creation_subjects` tries** (#277, Codex's #276)
- `runtime/wide_creation.h` now gives the order: the kit's entry, then a two- or three-class combination's own entry, then one entry for each class the index has. It also says how many each case returns. Before, the comment said a multiclass character always got one record for each class.

**Docs: clearer first start, saving and switching engines** (#275, editorial review)
- README says what to bring (your GOG copy) and what is emulated; PLAYING's picker step starts with the choice of game, the first build names who does what, saving in Shattered Lands says up front that it closes the game, and the switching table leads with an empty-looking slot. START-HERE lists Launch, Build and Rebuild; BUILDING, DESIGN (PSP spelled out), TRANSLATING, RELEASE, STATUS (play and test coverage apart) and TEST-SESSION (what a pass looks like) read more plainly.

**Docs: save folders when switching engines, and party transfers** (#274, Codex's second documentation review)
- PLAYING warns before a first start over saves made in DOSBox, adds a table on switching engines or the mod, says `--transfer` is SSI's transfer, and that the Loader starts the game with your saved options; README's save promise, START-HERE and TEST-SESSION (Celgor or an empty pen, a Born check, the calendar) brought up to date.

**The guides acted on Codex's documentation review** (#261, branch `claude/codex-docs-review`)
- README, PLAYING, BUILDING and TEST-SESSION describe the picker as `runtime/main.c` draws it; one start-up
  procedure; which settings have `dsun.ini` lines; `dsun.log` on Windows (beside the program, else `%TEMP%`) and
  standard error on Linux; an unsigned-publisher notice told apart from an antivirus detection (never override a
  detection: report it); the transfer section; the wide map's rim clicks. Links to other pages work from the
  unzipped folder.

**Merchants' Calendar** (Codex's #264; both games with the Obsidian Edition Loader, with its #977; named after the book by #283)
- Click the combat log date to pause the game. The calendar runs in the game window, with the festivals
  beside the month in wide view. Done or Escape resumes play.

**Entry lists for new helper releases** (both of the mod's helpers)
- Entry lists for the mod's DSCLOG `4d90d285` (daaki85/darksun-obsidian-edition#971: the festivals' shop discount)
  and DSCLOG2 `176a5ab5` (#971's festival day and #981: PROT_SCAN, CON_SHARE and WS_BUILD moved to the helper's
  tail for room): `entries/ds1o-4d90d285`, `entries/ds2o-176a5ab5`, `tools/converge_mod.sh` clean in round 1 for
  each; the regression suite's 23 cases pass with the mod.

**The picker, build window and dialogs carved in stone** (Codex's #267, #268 and #270; both games)
- #267: the build window's stone rails, cut corner ornaments and an inset amber meter; progress parsing and process
  handling unchanged. #268: larger mixed-case lettering in the picker (Dark Sun once, in the title), rows and controls
  in the same places. #270: Rebuild, the build questions' and the messages' buttons as raised stone slabs with
  serif capitals: hover brightens the face apart from the gold Return marker, a press reverses the bevel, and a
  release must land on the same control (R still rebuilds). All original procedural art in `runtime/desert.h`
  (MIT). Played on Linux under Xvfb; Windows not yet run.

**A live build window, and the picker grouped** (Codex's #265 and #266; both games)
- A foreground build pipes the builder's whole lines into an SDL meter (steps, file counts, timing; Escape hides it
  while the build goes on); a failure opens the wrapped log dialog with the builder's own error and Show the log.
  Headless builds and `progress.json` are as before. Tests in `tests/unit/test_build_meter.py`.
- The picker groups its choices under Obsidian Edition / Without the mod / Transfer a party (empty groups left out),
  and marks Return's choice with an arrow and outline apart from pointer hover. The picker, meter and dialogs share an
  original frame drawn in code (`runtime/desert.h`: stone border, jewel, burning horizon, fire lettering; MIT).
  Played on Linux; the meter's window on Windows not yet seen (CI's Windows builds are headless).

**The picker's party transfer keeps the Obsidian Edition's items** (Daaki: "a pretty big issue"; with the mod's
`dsloader transfer`)
- With the mod's folder found, the picker's **Obsidian Loader** button (under *Transfer a party*) hands the transfer to the mod's
  Loader (`dsloader transfer --game-dir SL --ravager WOTR`, `loader_transfer` in `runtime/loader_start.c`): its
  **Take the party to Wake of the Ravager...**, which keeps the mod's own items, kits, weapon specs, ages and
  ceramic pieces. SSI's utility (CHARTRAN), which knew only the original game's items and made the mod's money
  bags, is the **SSI transfer** button beside it, its line warning that the mod's items are lost; without the mod it is the only one, as before, and
  `--transfer` still starts it. The picker comes back once the Loader's report is closed, Wake of the Ravager
  with the mod lit. Played: the mod's arrows, ring and short sword on the party in the sequel, where SSI's
  utility gave money bags.

**A save is listed once, with the size of the file the game loads** (Codex's issue #259; both games, Linux)
- With `save01.sav` and `SAVE01.SAV` both in a Linux game folder, a DOS search (AH=4Eh/4Fh, the save window's)
  found the slot twice, each time as `SAVE01.SAV` but with each file's own size, while an open reads the one in
  capitals (#255). The search now lists only the entry an open reads, once. Test in `tests/dos_files.c`.

**Tyrian birthdays on the wide inventory and creation board** (Daaki; both games; with Obsidian Edition 2.21.6)
- The wide inventory shows each character's birthday on the Merchants' Calendar and the year they were born, from the
  Loader's sheet file (a new tail after the natural attacks; an older Loader's file shows no Born line). The rows
  are laid out again as Daaki chose: `AC DEF REAC PSI`, then `THAC0 AGE Born 16 Fortuary` with the year under the
  day; Saving Throws, Skills and Weapons 8 pixels lower, weapon rows 36 apart (four rows start 10 higher).
- `tests/wide_sheet.py` follows the new rows. (The creation board wrote `BORN: 16 FORTUARY` under the alignment
  too, but that is the class's row once a class is chosen, and the two were drawn over each other: taken off again
  before the release, Daaki's call; the birthday is on the wide inventory.)

**A save the Loader puts in a slot is the one the game loads** (Codex's issue #255; both games, Linux)
- With two files for one slot that differ only in case (`SAVE01.SAV` and `save01.sav`) in a Linux game folder, the
  game read whichever the folder listed first, for its save window and for the load alike, while the Loader's "Put
  a save in a slot" restores the one in capitals: after a restore said it was done, the old save could still load.
  Where names differ only in case, the spelling in capitals now wins, whatever the folder's order; a lone file of
  any spelling opens as before. Test in `tests/dos_files.c`.

**The wide inventory's THAC0 line sits as close to AC as AC to INT** (Daaki; both games)
- The THAC0, REAC and AGE row was drawn 45 pixels below the AC row, the other attribute rows 38 apart: it moves up
  to 320. With the mod's DSCLOG fix (Shattered Lands' DEF a pixel low), the AC, DEF and PSI line is level as well.
- A ranger's or a Wilderness Avenger's two skills (SLNT, HIDE), which the helper writes in the thief's fourth and
  fifth places, were drawn two empty rows below the SKILLS heading; the rows written are now closed up under it.

**A failed final link leaves no linker running** (Codex's issue #252; the builder on Linux and macOS)
- If GCC's driver died during the final link (the out-of-memory killer, say), its `collect2` and `ld` ran on after
  the builder had given up: the link's cleanup ended the compiler's process group only while the driver itself
  still ran. A step that ends with an error now has its whole group ended too, as a compile's does since #240.
  Test in `tests/unit/test_build_stop.py`.

**Ground on the view's bottom rows never presses the combat log** (Codex's issue #250; both games)
- A click on visible ground on the bottom two rows of the game's view, left of the drawn log, could press the
  helper's hidden log instead (docked or expanded, every zoom): the point was moved up to row 196, so as not to
  scroll the map at the game's screen edge, after the log's rectangle had been checked, and row 196 is inside it.
  The moved point is checked again, and such a click is a walk towards the spot, as beside the expanded log
  (#246). Test in `tests/wide_panel_rows.c`.

**Ground beside the expanded combat log can be clicked** (Codex's issue #246; both games)
- With the combat log expanded, visible ground just left of its panel ignored left clicks at every zoom. The wide
  view draws the panel at the canvas's corner, but in the game's own screen the panel's rectangle (an expanded log
  spans the view's middle) still covers that ground, so the click could only reach the game's hidden panel and was
  refused. It is now taken as a walk towards the spot, as a click on the map around the view is: the party is sent
  to the open point of the view nearest it, and the spot is clicked once it is open. The docked log and the
  panel's own buttons are as they were. Test in `tests/wide_panel_ground.c`.

**A press on the combat log while the map is drawn never walks the party** (Codex's issue #245; both games)
- With the combat log expanded, a press of its minus button while the game's thread drew the map could walk the
  party right instead: the view's hit test gave up on the map, the map came free a moment later, and the click
  was taken as one on the ground beside the panel (#242's new rule for that ground). A click is now kept whole
  as soon as any step of it misses the map (the shop's shelf, the view and its windows, the map around), and
  tried again from the first step: it reaches the panel's button and never starts a walk. The left button's
  shelf press is the click's own first step, so it is kept too. Test in `tests/wide_panel_busy.c`.

**Entry lists for a new helper release** (the mod's DSCLOG2)
- Entry lists for the mod's DSCLOG2 `2c28ef6a` (daaki85/darksun-obsidian-edition#912, Codex's #908: no
  clicks on the sequel's combat log while a saved game loads): `entries/ds2o-2c28ef6a`, `tools/converge_mod.sh
  ravager` clean in round 1.

**Wake of the Ravager's DONE learns the last spell on a busy computer; the SPELLS cases count no windows** (Codex's
issues #233, #234; both games' cases)
- After DONE, the runtime clicks the board's picks into the game's CHOOSE A SPELL and turns its LEVEL pages to
  find each one. A LEVEL click made while the window still said the last spell was learned did nothing, but it
  counted as one of the nine pages looked at. On a busy computer nine such clicks went by, and the last spell was
  left to the player with the window open (#234). Now a click that leaves the picture as it was is waited for
  (a second and a half) and asked again without counting, with 30 seconds for one spell at most. The search
  starts afresh with each board: a second character's first power is not given up at once by the time
  kept from the first's (`tests/wide_done_search.c`).
- `sl-mod-board-spells` and `wotr-mod-board-spells` asked for the last pick in one numbered board window. A pick
  above the turn's level, which the game takes back, adds a window, and how many there are depends on timing
  (under load it was window 16; #233). The cases now look for the pick itself, and for the powers window opening
  after DONE.

**Clicks on the wide map no longer lost: beside the combat log, and while a zoomed-out map is drawn** (Codex's
issues #237, #238; both games)
- A left click on the outer map beside the combat log's panel did nothing when the panel was expanded: the party
  is sent to the view's edge on the line from the view's middle towards the spot, and the expanded panel covers
  the middle and most of the view's right and lower part, so every point of the line was under it (#237). Now
  the open point nearest the line's end is taken. Tested at every zoom, docked and expanded.
- A left click made while the game's thread was drawing the map (a pass at 2x took up to 274 ms in Wake of the
  Ravager; the window waits 40 ms for the map) was dropped, and the walk to an earlier click went on, the other
  way perhaps (#238). Now it is kept (`wide_left_click`) and tried again at each turn of the window's loop for a
  second and a half; the earlier walk stops at once, a newer click replaces it, and an area change or a window
  drops it. Tests in `tests/wide_rim_panel.c` and `tests/wide_busy_click.c` (`tests/wide_units.sh`).

**A long DOS name and a failed compiler: Codex's follow-up checks** (issues #239, #240; both games)
- A DOS name past the 255 characters the runtime reads (create, open, delete, attributes, rename, search) is "path
  not found": it was cut short, and the shorter name could be another file's, so a create of a long
  `...\SUB\SAVE1.SAV` emptied `...\SUB\SAVE1` (#239; Codex's interrupt-level test, never seen in a play).
- A GCC driver that dies on its own during a build (the out-of-memory killer, say) no longer leaves its cc1
  compiling after the builder stops: a failed compile's process group is ended as a stopped one's is (#240).
- Tests in `tests/dos_files.c` and `tests/unit/test_build_stop.py`.

**The builder and the build scripts: Codex's review** (issues #224-#226, #229-#231; both games)
- A build stopped with Ctrl+C or with kill's own signal (SIGTERM, or SIGHUP when its terminal closes) on Linux
  ends every compiler it started, children and all: each compiler and tool runs in a process group of its own
  and the whole group is ended (gcc killed alone left cc1 running; #224). SIGTERM and SIGHUP now go through the
  same cleanup as Ctrl+C, and `progress.json` says "failed" (Python died at once, leaving gcc and cc1 running and
  the file saying "running"; #225). Windows was already covered by its job object.
- `--cc` and `CC` take a compiler whose path has a space in it ("Program Files") as one program; anything else is
  still a program and its options (#226).
- `built-from.txt`'s `strings=` is the translation the build read, stamped before the lifter, not the file as it
  was after the compile: a translation saved during a build is built at the next start (#229).
- `tools/build_mod.sh` hands the mod's folder to Python as an argument (a folder named "Player's Mod" stopped both
  mod builds with a syntax error; #230), and `tools/rebuild.sh` takes the sound drivers from the game the build is
  of: game/ds2 for build/ds2, ds2o and ct (it took Shattered Lands' unless GAME said otherwise; #231).
- Tests in `tests/unit/test_build_stop.py` (the real GCC: a compile held on a FIFO header, then the builder
  stopped), `test_build_mod.py` and `test_rebuild.py`.

**DOS, XMS, the Sound Blaster, the drivers and the clock as DOS and the hardware have them: Codex's runtime review**
(issues #215-#223, #227, #228, #232; both games, all in the runtime they share; each found with an interrupt-level
test of Codex's, none seen in a play)
- INT 21h: a create with no file handle left (3Ch, 5Bh) is "too many open files" before the disk is touched (an old
  save was emptied, or a new file made, first; #215). A host path longer than the runtime's room for one is "path not
  found" (cut short it named another file, and a create emptied that one; #216). A read-only file is not deleted
  (41h: "access denied", as DOS and Windows refuse; #217), a handle opened to read cannot cut its file (40h with
  CX=0; #218), and a search's DTA has the read-only bit 43h gives (#219). A block asked to grow past what there is
  (4Ah) grows as far as it can, AX=8 and that size in BX, as DOS and DOSBox grow it (#227).
- XMS: function 08h's largest block is one 09h can give (after a free it said all that was free, in pieces, and an
  empty block, 09h with DX=0, no longer takes room from 09h and 0Fh; #220),
  0Eh counts the handles left (it said 32 always; #221), and a move that reaches into video memory from below
  A0000h puts those bytes through the VGA (they went into the memory under the planes; #228).
- The Sound Blaster's DSP keeps all 45 bytes of E3h's copyright reply (an 8-byte ring lost them; #223); a sound
  driver loaded where another was runs its own routines (#232); and the host's clock no longer goes back to 0 after
  5 hours 7 minutes on Linux (#222). Tests in `tests/dos_files.c`, `tests/bios_text.c`, `tests/sb_dsp.c`,
  `tests/ail_reload.c` and `tests/host_clock.c` (`tests/sound_units.sh` runs the last two).

## 0.2.5 alpha (15 December 2026; for Obsidian Edition 2.21.5)

**Entry lists for the mod's dwarves' and halflings' saves** (mod PR daaki85/darksun-obsidian-edition#868: Dark Sun's
racial bonus by CON against rods, staves and wands, wizard spells and poison, both games): `entries/ds1o-b978b564`
(DSCLOG) and `entries/ds2o-1bf5917f` (DSCLOG2), both converged clean in round 1; a fountain fight played on the
program (saves against poison and Hold Person, no "no function").

**The mod's build twice as fast: the few giant routines compiled at -Og** (15 December; the last two files of
Daaki's SL+mod build took over 9 minutes)
- The mod's helper and game have a handful of translated routines of 150 to 830 KB of C each (DSCLOG's `C00B0`,
  `C01C0`, `C01E0` about 600 KB each, the game's `0A5BE` 830 KB with the mod's entry lists). GCC's time and memory on
  one function grow much faster than its size: at -O1 `recomp_033.c` (4.1 MB) took 257 s and 3.9 GB, and
  `recomp_006.c` (2.5 MB) 293 s and 7.9 GB, each alone at the end of the build. A routine past `GIANT_FUNCTION`
  (150,000 characters) is now compiled with `__attribute__((optimize("Og")))` in a copy of its file in `obj/` (the
  generated C stays as the lifter wrote it); the rest of the file stays at -O1. Those two files take 64 s / 2.2 GB
  and 46 s / 1.9 GB. A ds1o build here (Linux, 4 cores) went from 5:19 to 2:38; 13 routines are marked in ds1o,
  one in plain Shattered Lands (`1092A`, 160 KB), none in the sound drivers (left alone).
- The game runs as fast: the mod's title screen at 91,000 polls a second either way (two runs each), and the
  suite's six SL+mod cases (`mod-done`, `mod-recall`, `mod-spread`, the three creation boards) pass on the
  module built so. Tests in `tests/unit/test_build_giants.py`.

**The builder shows how far it has got, every second** (15 December; Daaki's build sat at "56 of 65 compiled"
for 552 s with nothing new on screen, and the Loader said it couldn't find DOSBox the whole time)
- A line at the foot of the build window, redrawn every second: a spinner, how far in all (each step by its share
  of a build's time; the compile by the time spent against the time still to come: the longest file still to
  finish, or all that is left spread over the compilers, each file's time by its size squared at the
  rate of the files done, and one past that taken to be half way), the step, the files done and compiling, the time so far and a rough time left. The window's title
  says the same (Windows' taskbar shows it). Each step's line says when it began, and the ten-second lines of the
  entry below's "still working" lines say how far in all and the time left too.
- `progress.json` in the build folder (written every two seconds: the game, state, percent, step, what it is
  doing, time so far and left, the builder's pid), which the Obsidian Edition's Loader reads for its status line
  (mod PR: "Building ... for Dark Sun Recompiled (first start only): 62%, step 7 of 8 (compiling) ...").
- A finished build keeps its steps' times in `build/step-times.json`, so the next build on that PC estimates from
  that PC's own times. The tools and the compiler run polled, so the line moves while each works. Tests in
  `tests/unit/test_build_progress.py`. `DS_BUILD_PLAIN=1` leaves out the live line (a console that can't redraw).

**The builder no longer stalls compiling on a PC short of memory, and leaves no compiler running** (15 December;
Daaki's build of ds1o stuck at "56 of 65 compiled" with GCC 16 at a time and the memory at 90%)
- GCC ran as many files at once as the PC has cores, up to 16, whatever the memory: one run takes up to 0.7 GB
  for the biggest game files and 1.7 GB for the -O1 sound driver drv_11.c (measured), so 16 at once filled 16 GB and
  Windows swapped until the build seemed to hang. The files at once are now as many as fit in 80% of the memory free
  when the compile starts (each file's need by its size), and a new one starts only while the memory holds it.
  `DS_BUILD_JOBS=N` sets the number by hand.
- A file whose compile fails beside others, or runs past 30 minutes with others still compiling, is compiled again
  on its own (out of memory beside the others) before the build is called failed; a file that fails on its own stops
  it as before, and one compiling alone is never stopped for its time (on Daaki's PC one file took over 9 minutes).
- Progress a player can see (Daaki's ask): ten seconds with no new line say how far the compile is (files and per
  cent, the time spent), which files are still compiling and for how long, and the memory free; every other step
  that runs longer than ten seconds (the lifter, the link) says it is still working, with the time.
- A build that stopped (a compiler's error, Ctrl+C, the window closed) left the other compilers running, holding
  the build folder so it could not be deleted until a restart. They are ended now, and on Windows the builder is
  in a job object that ends them whenever it ends. Tests in `tests/unit/test_build_compile.py`.

**Entry lists for the mod's one-charge helpers** (mod PR daaki85/darksun-obsidian-edition#848: one charge of Stoneskin,
Ironskin or Armor for a blow and the power it carries, both games): `entries/ds1o-fb591760` (DSCLOG) and
`entries/ds2o-3024346c` (DSCLOG2), both converged clean in round 1.

**The sound cards' clock with no sound device, `--wav` with one, and a CD track that cannot be read** (14 December;
open leads of the 13 December audit)
- With no sound device (SDL found none, or `DS_NO_AUDIO`), the program's loop renders the sound itself, and those
  frames are the cards' clock: the Sound Blaster's DMA, which the games wait on for their sounds, and the CD's
  place in a track. Every stall of the loop over about 140 ms (a window dragged, a slow disk, a busy machine) lost
  most of the stall from that clock: the "skip ahead" meant for a device that cannot keep up. All of a stall is
  rendered now when the loop comes back, up to 5 seconds (past that, the machine asleep, the rest is left behind).
- `--wav FILE` with a sound device open wrote only a header: the frames went to the file only from the loop, which
  renders only with no device. The file now gets what the device plays.
- One `TrackNN.ogg` that could not be opened ended the CD's table of contents there: that track and every one
  after it gone from Wake of the Ravager's music. It keeps its number with two seconds that play nothing, and the
  tracks after it are the CD's as before. Tests in `tests/audio_clock.c` (`tests/sound_units.sh`) and
  `tests/cd_play.c` (`tests/cd_units.sh`).

**DOS and the mouse driver answer as DOS's do** (14 December; open leads of the 13 December audit; neither game is
known to meet the file cases)
- A folder that is not there is "path not found" (3) for every INT 21h call that names one: find-first answered
  "no more files" (18), and an open, create, delete or rename in a missing folder "file not found" (2) or nothing
  until the host refused it. A file that is not there in a folder that is stays "file not found".
- AH=43h (a file's attributes) read AL as nothing: a call to set them (AL=1) answered as a read, CX written over.
  AL=0 reads them (read-only as the host has it), AL=1 sets read-only and refuses to make a file a folder, any
  other AL is "invalid function".
- AH=67h (set the handle count, DOS 3.3) was unhandled and answered "invalid function": taken now.
- The mouse driver's reset (INT 33h function 00h, and 21h, its software part) put the pointer's limits back to the
  whole screen as a driver does (DOSBox's too): they stayed as the last program set them, and the press and
  release counts too. Each game resets the driver at each of its programs' starts (the intro, the cinematics,
  the game) and sets its limits again where it reads the pointer, as seen in a run of both. Function 09h (the
  pointer's shape) is taken without a word: the games draw their own pointer. Tests in `tests/dos_files.c` and
  `tests/bios_text.c` (`tests/dos_units.sh`).

**The release's Python: 3.12.10, and its download checked** (14 December; an open lead of the 13 December audit)
- `tools/setup_builder_tools.sh` fetched Python's embeddable zip for the Windows release with no checksum, the last
  unchecked download. It is checked against a SHA-256 now, and a zip that does not match is not unpacked. The
  version moves from 3.12.8 to 3.12.10: python.org revoked the certificate 3.12.8's Windows programs were signed
  with (28 August 2025), so Windows may warn about or refuse the builder's `python.exe`. The SHA-256 is of the zip
  whose MD5 matches the one python.org's release page gives. Three tests in `tests/unit/test_downloads.py`.
- A `build/builder-tools/python` left by an earlier run was kept because it had a `python.exe`, so an incremental
  package could still carry 3.12.8 (Codex's review of #200). `python.stamp` beside the folder says which version
  and zip it came from (a `PYTHON_ZIP` by its own SHA-256, so one replaced in place counts as new), and a folder
  with another stamp, or none, is made again. Two more tests.

**Weapon specs picked from the wide creation board** (14 December, both games with the mod's helpers from
mod PR daaki85/darksun-obsidian-edition#821; Daaki's ask)
- **WEAPONS beside PSIONICS** opens the game's own weapon window for a new warrior (or a Battle Mage,
  Crusader, Mind Warrior or Swashbuckler) before DONE, through the helper's `BOARD_WEAPONS` (the header's
  +174), which keeps the picks and puts them in at DONE itself: no weapon window then. The ♦ marks them
  all picked, a second press starts over. The pick buttons keep their places whichever are shown, the
  row kept on the board. Entry lists `entries/ds1o-2f712d19` and `entries/ds2o-5b612505` for the
  helpers. Tests `sl-mod-board-weapons`, `wotr-mod-board-weapons`; the runner's `log_lacks`.
- **The board's weapon picks are forgotten with the character** (#207, Codex's review of #206): another race,
  class, kit or sphere started the board's count over but left the helper's `BOARD_WHO` and kinds, so DONE put in
  the old character's picks (a gladiator's two for a fighter); the board clears the helper too, except while a game
  pick window is up. The pick windows' two-second pointer move reset on any one unchanged picture, so a highlight
  that changed every other picture never reached it; it resets only once the window has been still for 300 ms.

**Psionic powers picked from the wide creation board** (14 December, both games with the mod's helpers from
mod PR daaki85/darksun-obsidian-edition#819; Daaki's ask)
- **PSIONICS beside SPELLS** opens the game's own PICK A PSIONIC POWER for a new character before DONE, one
  power a window, from the discipline picked on the panel or, for a psionicist, all three. The ♦ marks
  them all picked, a second press starts over, and at DONE the game's pop-up learns the same powers by
  itself (its discipline button pressed for a psionicist). Entry lists `entries/ds1o-ae411f74` and
  `entries/ds2o-79e7fc3e` for the helpers, both clean in round 1. New tests `sl-mod-board-psionics` and
  `wotr-mod-board-psionics`.
- **SPELLS, PSIONICS and WEAPONS carved as STORE and RECALL are** (Daaki: they looked a little
  different): the words a texel a pixel in the board's capitals, spaced as STORE's, in STORE's own
  letter colours (light, middle tone and shadow read from the board in each game); widths from the
  words, the row centred under the parchment.

**Spells picked from the wide creation board** (13 December, both games with the mod; Daaki's ask)
- **SPELLS under the creation board's parchment** opens the game's own CHOOSE A SPELL for a new
  preserver before DONE, once for each spell due, turned to the page of the level whose turn it is.
  The board comes back whole after it, a diamond over SPELLS once all are picked, a second press
  starts over. At DONE the game's window learns the same spells by itself, a 7th-level Scholar's
  seventeen in the sequel too. The sequel's spell pictures packed 2 to 4 bits a pixel are read now
  (only 1 bit was). New tests
  `sl-mod-board-spells` and `wotr-mod-board-spells`; the test runner writes the creation board's
  text for a case with `creation_index = true`.

**Entry lists for the mod's weapon grid helpers** (mod PR daaki85/darksun-obsidian-edition#797, Codex's): `entries/ds1o-5d0a3237`
(DSCLOG) and `entries/ds2o-cfdb39cf` (DSCLOG2), both converged clean in round 1; `mod-done`'s weapon window picture is the new
art, with only the specialties the fighter can take. #797 is merged, so CI plays obsidian-edition again.

**The build tools: a failed run is no clean convergence round** (13 December; Codex's review of #194)
- `tools/converge.sh` threw away the exit status of the run it starts, and a program that could not start, or fell
  over where no entry was missing, has no miss in its log either: "round 1: 0 misses; no new address", exit status
  0, as a converged list. A round with no new address is now clean only when its run ended with exit code 0, or
  with `EXIT` for a program that ends with a code of its own (the transfer utility: `EXIT=211`, as
  `docs/BUILDING.md` now has it); any other end stops the script with 1 and says which. Rounds that each found a
  new address, the last one too, ended it with 0 as well: now 2 ("not converged yet, run it again"), and `ROUNDS`
  sets how many. Whether a run added to the list was told by `md5sum ... | cut`, which has cut's exit status: with
  no `md5sum` on the machine, or a list it could not read, the first round was the last whatever it found (Codex's
  review of #197). The list is read with POSIX's `cksum`, and one that cannot be read stops the script. Four tests
  that failed first, two controls, and the real transfer utility run through the script.

**Wake of the Ravager's RECALL with the mod** (13 December)
- **Wake of the Ravager's RECALL no longer ends the program** with "Stack overflow!" (with the mod, 4:3 and
  wide): the helper's jump into the middle of the die routine had no entry for this release of DSCLOG2
  (`entries/ds2o-b8916e91`). New test `wotr-mod-recall`, which failed first.

**The sound is as loud as in DOSBox** (13 December, both games; Daaki's ask: "have recompiled match the dosbox
levels"). Speech, effects and music now play at the levels of GOG's DOSBox 0.74, read from its source and then
measured there and here on the same sounds (the mod's `playtest/logs/2026-12-13-recompiled-sound-levels.md`;
[DESIGN.md](docs/DESIGN.md#how-loud-dosboxs-levels) has the rules).
- **The Sound Blaster's mixer acts.** The games' sound driver turns the card's mixer down for every sound it
  starts, by the game menu's SOUND EFFECT VOLUME and the sound's own volume. The program kept the mixer's
  registers and played every sample at one fixed level, so the bar did nothing, a sound the game plays quietly
  (Shattered Lands' arena crowd) was as loud as a sword stroke, and nothing was as loud as in DOSBox: at the
  games' own setting (the bar at half) speech and effects were 8.8 dB louder, and with the bar full (where the
  mod's Loader starts Wake of the Ravager) 12 dB quieter. The voice, FM and master volumes now act as DOSBox's
  do. Heard: Shattered Lands' effects are quieter than they were here, the crowd much quieter (24 dB); Wake of
  the Ravager with the mod has its speech and effects as loud as they were recorded, level with its music.
- **A sound's samples are joined by straight lines**, as DOSBox's mixer joins them. Each was held until the
  next, which made a hissing sound up to 2.7 dB louder than DOSBox's with the same loudest sample.
- **The FM music is 6 dB louder** (the chip's samples count twice, DOSBox's scale), and **the CD's music 1.4 dB
  louder** (a track at the level it was recorded at; the card's mixer doesn't touch a CD in DOSBox, and
  doesn't here).
- **Measured against DOSBox 0.74-3**: eight of Shattered Lands' sounds and thirty of Wake of the Ravager's (at
  the game's own volume and at full) within 0.02 dB RMS; a full-scale test tone at each of the volume's
  sixteen steps, two master volumes and after a mixer reset, to the sample; the sequel's CD music at its title
  menu within 0.06 dB; Shattered Lands' FM music, the same driver chosen in DOSBox, within 0.2 dB over 88
  seconds.
- Tests: `tests/sb_mixer.c` (new: the real mixer ports, DSP and output, the numbers DOSBox played),
  `tests/audio_gains.c` (new: one thread writes the mixer while another renders, and every frame has the volumes
  of one write: they cross from the game's thread to the sound device's as one number, after Codex's review) and
  the DMA stream's line in `tests/sb_dsp.c`, all run by `tests/sound_units.sh`. Not changed: the MT-32 and the
  UltraSound, which are not behind the card's mixer.

**The audit's open leads, second round** (13 December, both games; every fix has a test that failed first)
- **A failed unpacking of Wake of the Ravager's CD stops the start and says why.** The game started without its
  CD: no music, the CD's speech and scenes missing, and no word of it. A window, "The CD couldn't be unpacked",
  now says whether `game.gog` is damaged or the game's folder could not be written (headless: the same text on
  a `[say]` line, exit status 1), and the next start unpacks again. A disk found full only as a file is closed
  went unnoticed, and the folder could pass for the whole CD. The unpacking's log lines begin `[cd]`.
- **A cut-short CD track ends.** A `TrackNN.ogg` that holds less sound than its last page says (pages lost from
  its middle, or one the decoder cannot read) left the drive "playing" for good, and the game, which waits for
  the drive, got no more music. A track ends where its sound ends. The 40 real tracks end as before.
- **The music's clock** (`runtime/audio.c`, both games): it could pass the PC's clock, and from then on every
  note was placed at a buffer's start, 20 ms apart: from the program's start with a sound device that takes two
  buffers at a time. It is held at the PC's clock at each buffer's end. It also lost the part of each buffer's
  length under a microsecond, 48 millionths of the time: the FM music fell 60 ms behind every 21 minutes, then
  skipped ahead. Proved with a stand-in for the sound device (`tests/audio_clock.c`) and counted in the real
  program on SDL's dummy device; not heard on a real sound card.
- **The Sound Blaster's DSP** ran the data byte of four commands (E0h, E2h, 38h, 24h) as a command of its own.
  Neither game's driver sends them.
- **INT 21h's file calls** (`runtime/dos.c`; neither game is known to meet these). A path with `..` reached the
  host's folders above the game's: `.` and `..` are taken out of a path first, as DOS does, and a path that
  climbs above its drive's root is "path not found". Find-first with a drive and no backslash (`D:*.*`)
  searched the game's folder: the folder is now the one an open of the same path reads. One search was kept for
  the whole program: a search is its DTA's now (DOS 5's layout in the DTA's first bytes), so searches under way
  side by side, and a DTA moved or copied, each go on with their own; names are matched in 8.3 form, so a host
  file DOS could not name is not listed. A read into video memory (AH=3Fh) and a write from it (AH=40h) went to
  the memory array under the VGA's planes. A file from outside DOS's calendar (before 1980, after 2107) got a
  date made of the bits that did not fit. Delete (AH=41h) removed an empty folder on Linux.
- **INT 21h's memory calls**: allocate, resize and free walked the chain of memory control blocks unchecked, so
  a destroyed header could make them run for ever or hand out memory inside a live block. A broken chain is
  error 7, "memory control blocks destroyed", with one log line; free still frees a block whose own header is
  whole.
- **The XMS driver's move** took a length near 4 GB at a video memory address for a move inside video memory.
  **The mouse driver's limits** (INT 33h functions 07h, 08h) given the larger first mirrored the pointer, and a
  minimum one above the maximum made function 04h divide by zero.
- **farrealloc of an upper-memory block that must grow** answered no memory whenever upper memory had no free
  piece of the new size, though the game's own heap had room (always for a size above 65,516 bytes, and always
  inside a wide pass). That one call is left to the game's own farrealloc now. Inside a pass, an upper block
  that stays where it is is answered seg:0004, as outside one. Latent: neither game calls farrealloc.
- **The build tools**: `build_mod.sh`, `converge.sh`, `converge_mod.sh` and `rebuild.sh` went on after a failed
  step, as `build_all.sh` did before the first round (each step's output was piped into `head`, `tail`, `cut` or
  `grep`): they share `tools/step.sh` now, and a failed step or compile stops them. `converge_mod.sh` also
  called a round clean when the program could not be run, its set-up failed or a run ended badly with no miss.
  `stage_release_builder.sh` staged a builder with no tools and no entry lists when `git ls-files` failed.
  `build_all.sh`, given a mod folder that is not the mod's, built without the mod and said nothing.
  `bench_title.sh` threw away the exit status of the run it timed.
- **The player's builder** (`tools/build_game.py`): with a name twice in a folder in different case (`DSUN.EXE`
  and `dsun.exe`, on Linux) it took whichever the folder listed first. The name as the game ships it wins; two
  translations (`DSUN_STRINGS.TXT`) or two `RESOURCE.GFF` stop the build and are named, and
  `tools/game_strings.sh` does the same.
- **The regression suite** (`tests/run.py`): `changes` passed when its pattern matched no file, and `writes` was
  met by a save left over from before the run. Both compare now.
- **Downloads are checked**: innoextract's zip (CI's Windows jobs run it on the installers) and SDL2's MinGW
  package (its SDL2.dll goes into the release) against a SHA-256 each; `tests/unit/test_downloads.py` demands a
  check after every download. One is left and listed there: Python's embeddable zip for the Windows release.
- New CI step `tests/sound_units.sh` (the DSP's commands, the sound clock); `tests/cd_units.sh` also plays tracks
  to their end; the unit tests went from 51 to 105.

**A bug hunt over the runtime's core, its CD and builder code and the build tools, with a cleanup** (13 December, both games)
- **DOS calls answered as DOS answers them** (`runtime/dos.c`). "Create a new file" (INT 21h AH=5Bh) emptied a
  file that was already there and gave a handle to it: it fails with "file exists" and the file stays. A
  rename onto a name that was taken replaced that file on Linux (Windows refused already): refused on every
  system, both files kept. A folder's name opened as a file on Linux: refused. Closing a handle that was not
  open reported success, and a seek with a method above 2 moved the file's place: both fail as in DOS.
  Direct console input (AH=06h, DL=FFh) never gave a key that was waiting.
- **The text screen**: INT 10h's text services read and wrote outside the 80x25 cells when the cursor was
  parked off the screen (AH=02h takes any row: row 25 hides it), past the runtime's own buffer under the
  mod's helper. They touch no cell there now.
- **Wide passes**: a farfree or farrealloc of an upper-memory block inside a pass was answered without taking
  the caller's return address off the stack (#186's answer), so the pass went on with SP four bytes low.
- **Wake of the Ravager's CD** (`runtime/iso.c`): an unpacking of `game.gog` that stopped part-way (a full
  disk, a short image, the program closed during its minute) left a `cd` folder that this start and every
  later one took for the whole CD. A mark beside the folder (`cd.unpacking`) now stands until the last file
  is written, and a marked folder is unpacked again. A damaged image whose directory size is 0xFFFFF800 or
  more made the unpacker read past a small block: such a directory is refused.
- **Windows, the first-start build**: a game, build or mod folder that ends in a backslash
  (`dsun.exe --game D:\Games\DarkSun\`, a drive's root) ended its quotes with `\"`, which Windows reads as a
  quote inside the name, so the folder took the arguments after it and the build failed. The backslashes that
  end a folder are doubled inside its quotes (`runtime/win_quote.h`).
- **The build tools**: `build_all.sh` went on after a failed step (each step's output went through `tail` or
  `head`, the compile's through `grep`) and ended in "built" with an earlier build's program; a failed step
  stops it now, with what it printed. `entries.sh` named a mod build's lists `ds1o-` when the helper was not
  where `MOD` says. `converge.sh` ended before its first round, with no message, when the seconds were left
  out. `release_smoke.sh` passed when it started no game at all, or only some of the games it was asked for
  by name (`ds2 ds1o` with no `MOD` started the sequel alone; with a tab or a new line between two tags it
  started only the ones that stood between spaces; both from Codex's review). `ci_mod.sh` took an
  existing clone as it was (an old commit of the mod): it fetches first. `ci_games.sh` and `cd_extract.py` left the joined
  installers and the CD's ISO behind after a failed step.
- **Cleanup, nothing changed for a player**: `DS_CODE_LO`, `DS_CODE_N` and `DS_CODE_TOP` are written once, in
  `runtime/code_names.h`, and the tools read them from it (`tools/code_names.py`); the wide view asks the
  environment through one `wide_env`, which keeps each name's value in a copy of its own (Windows' one
  buffer, 0.2.1's fix, for all eight names); the draw list's head, a thing's address and its pose are pure
  reads in a new `runtime/wide_things.c`.
- **Tests**: `tests/dos_units.sh` (INT 21h's file calls, the far heap in a pass, the text screen's cells) and
  `tests/cd_units.sh` (the CD image, under the address sanitizer) are new steps of the build workflow;
  `tests/win_quote.c` runs with the wide unit tests; seven new or longer files under `tests/unit` for the tools.

## 0.2.4 alpha (13 December 2026; for Obsidian Edition 2.21.4)

**Lists for Obsidian Edition 2.21.4's Shattered Lands helper** (13 December, Shattered Lands with the mod)
- The mod's #758 (the Journal and quests in a new game) changed DSCLOG (md5 `d48374a9`, the same size):
  its entry lists are in `entries/ds1o-d48374a9`, converged clean in one round (recall, arena, done,
  spread, pens). The sequel's helper (DSCLOG2 `b8916e91`) is unchanged.

**Edge cases found the way Codex reviews** (13 December; issues #190, #191)
- A translation's `DSUN_STRINGS.TXT` saved with a UTF-8 mark at its start (Notepad's) is read as
  without it: a first line of notes no longer stops the game's build, and a first line of text is no
  longer missed. `\xHH` takes exactly two hex digits: `\x4 A` was the byte 04 and `A`, the space eaten.
- The release check (`tools/check_release.py`) reads every file of the zip for lifted code, whatever
  its suffix: an object file, a library or a debug file (`.o`, `.a`, `.lib`, `.pdb`) names the routines
  compiled into it, and lifted C under another suffix (`.cpp`) passed unread.

**The code and documentation audit of 12 December** (12 December, both games; the report is in the mod's
`reports/audit-2026-12-12.md`)
- The wide shop's shelf finds the game's shop routines again. Since #172 a module's code segment is its
  name (F0xxh), and the shelf looked its routines up at that name times 16, where nothing is: it now asks
  `code_key` for the address dispatch knows them by, as the rest of the runtime does. Played in both games with the mod
  (Kalzith, Notaku): before, the game's six-item panel with MORE; after, the wide MERCHANT shelf with every good.
- A wide pass that runs the game's farmalloc, farfree or farrealloc no longer changes the real game's
  upper-memory blocks (a pass's memory is a copy, thrown away after): its own blocks come from Borland's
  heap in the copy, and a block the real game owns stays owned.
- The labels over figures read no thing past the sequel's table (the last one was one too far).
- The Windows play check fails when it should: a missing second picker, and a missing function, fatal
  error or stack overflow in the game's log, fail the run; the desktop step writes its summary first.
- The Windows play check also fails when the game exits with a code other than 0, even after it read
  the Loader's party file (Codex's #187, PR #188), with a unit test.
- `DS_WIDE_MEMDUMP` writes the first megabyte, upper memory and its blocks with it; the driver check
  uses `guest_data` instead of a copy of it.

**The wide inventory opens again** (12 December, both games; found by the Windows play test, recompiled PR #160)
- On 0.2.3 the inventory came up as the old 320x200 screen with bars at its sides, though the map
  stayed wide, on Windows and Linux alike. Since #172 the game's blocks of 2 KB or more live in upper
  memory (C000h to F000h), its windows among them (the inventory's at EEEA:0004 in Shattered Lands,
  E5F6:0004 in the sequel), and the wide view still read the game's window list, the party's sheets,
  the creation sheet and the shops' lists only below the video memory (A0000h): it found no window
  and drew the 4:3 screen. Those reads now take upper memory too (`runtime/guest_data.h`), with a unit
  test in `tests/wide_units.sh`.

**A Windows play check before a release** (12 December, for contributors)
- The windows-loader-play workflow runs on demand (Actions, Run workflow) for any build run and mod
  commit: it plays each game through the Loader on a Windows runner, with the scenarios in
  `tests/windows_play/`, and fails when the program never reads the Loader's party file. docs/RELEASE.md
  lists it before tagging.

## 0.2.3 alpha (10 December 2026; for Obsidian Edition 2.21.3)

**The build and test tools fail when they should** (10 December, for contributors; Codex's review,
issues #179-#183)
- `tests/run.py` plays every case in its own copy of the game folders, one at a time as well as side
  by side: a replay no longer deletes the saves in `game/ds1` or the rosters it rewrites, even when it
  fails. A case fails when the program exits with a code other than 0 (a case's `exit` names another),
  and a case name that is no case's is an error instead of a run of nothing.
- `tools/apply_patches.sh` exits 1 when the pcrecomp submodule is not checked out, and names the patch when one neither applies nor is already in
  place, and `tools/build_all.sh` and `tools/package_release.sh` stop on it.
- `tools/ci_mod.sh` plays the mod's newest commit when its helpers have saved lists (a commit that
  changed only the Loader), not the last commit that changed a helper.
- docs/BUILDING.md says what the regression suite needs: Python 3.11 or later and Pillow.

**VIEW CHARACTER whole after a new character's last pick** (9 December, Shattered Lands with the mod;
Daaki, from the trailer recording)
- After a spellcaster's last pick window closed (a fighter/preserver's weapon specs), VIEW CHARACTER
  came up inside a black box on the widened creation board, the board's edges and the race's parchment
  around it and its message bar torn. The game opens it over the creation board, which stays in its
  window list under it, and the wide view took the board for still up. A screen of its own over the
  board now gives the whole picture at 5x, as for a fighter alone. Wake of the Ravager keeps that
  window where the wide view's list walk stops, and already showed it whole.

**A new character's spells window stays whole on the wide creation board** (9 December, both games
with the mod; Daaki, from the trailer recording)
- After the first spell learned, CHOOSE A SPELL was drawn small in the middle with the large one torn
  over it: big icons over small ones, a torn caption, a stray LEVEL 2 bar, the board showing through.
  The game takes the window out of its list for a moment after each pick; the wide view took it for
  closed and kept a picture of the board with the window in it as the board behind. The powers and
  weapon specs windows go the same way and are fixed with it, and so are the specks of colour beside
  the window's left roller.

**Whole labels over figures in the wide view's fights** (9 December, both games, with the mod; Daaki)
- The mod's labels over figures (the chance to hit, "Miss", a spell's name, the attacks of opportunity)
  no longer flicker in the wide view: the program draws them itself from the helper's slots, placed as
  the helper places them. The view had taken them from the game's screen at its own moments, often just
  after a blinking, swinging or wounded figure was drawn over half a label, and showed that half
  ("Behin' 4·" for "Behind 4+ (85%)"): in a Shattered Lands fight 54 of 180 frames were cut before, none
  now; Wake of the Ravager's labels stay whole through a swing and its damage burst.

**Room past the 640 KB** (9 December, both games, with and without the mod; Daaki)
- The overlays' code (about 250 KB) runs from above the first megabyte under segment names of its
  own, and the upper memory it held goes to the game: the mod's helper takes its blocks there, and
  every block of 2 KB or more the game asks for (the picture pool, the sound buffers and drivers,
  scene pictures) comes from what is left. The modules that sat below the video memory give the
  game that room back too.
- Free memory at the arena gate with the mod (the mod-spread replay): Shattered Lands 59,472 B before,
  203,488 B now (DOSBox 96,960 B with a map open); Wake of the Ravager at Tyr (wotr-mod-start)
  68,288 B before, 306,640 B now (DOSBox 69,312 B). The Curse replay has 144,048 B to spare after its
  reserve (2,096 B before). Speed unchanged (title bench, the game linked in and a TinyCC module).
- The entry lists and the layout's format stay as they were: the lifted functions keep their
  addresses as keys. A sound driver loaded where a module's code was is the driver's.

**The wide talk box keeps the game's line breaks** (9 December, both games; Daaki)
- Sentences of a speech no longer run together in the wide view's talk box ("Citizens of Draj!Before you
  is...", Notaku's "your mind.In the meantime"): the game gives its line breaks as pieces of their own, which
  the box dropped. It now starts a new line at each, with a blank line between paragraphs as the 4:3 box
  has them (shrinking to a plain break, then a space, when a long speech would not fit).

**The README's night rule brought up to date** (9 December, docs)
- The Day and night line said races without infravision shoot at -2 in the dark; since the mod's #687 an
  attacker without infravision hits an unlit foe 1 worse by moonlight and 3 worse by starlight, and there is no shot at one by
  starlight.

**Entry lists for the mod's Guard fix with the night rules** (9 December, both games, with the mod; Daaki)
- Lists for the mod's helpers once GUARD strikes again beside attacks of opportunity (mod pull request #686,
  merged on top of #687): ds1o-60ca757d, ds2o-b8916e91, both converged in one round; the earlier lists for #686
  alone were dropped. Shattered Lands' helper is 32 B bigger: Curse finds 2,064 B after the reserve (2,048
  needed).

**128 B more for Shattered Lands' game with the mod** (9 December, Shattered Lands with the mod; Daaki)
- The upper memory asked for DSCLOG (`UMB_WANT_SL`) is 664h paragraphs, from 66Ch: its music pool
  (2EFh) and see-through tables (375h) take exactly that, so the 8 spare paragraphs came off the
  game. The modules below the video memory still fit with none to spare, and Curse in the fountain
  ambush now finds 2,208 B after the reserve (2,080 before). Room for the mod's next helper rules
  (the night's Combat & Tactics to-hit, Guard's attacks of opportunity).

**Entry lists for the mod's night rules** (9 December, both games, with the mod; Daaki)
- Lists for the mod's helpers with Combat & Tactics' moonlight and starlight to hit, and no shot at an
  unlit target by starlight (mod pull request #687): ds1o-cf3f7cb2, ds2o-42cf9c04, both converged in one
  round. Shattered Lands' helper is 112 B bigger: Curse finds 2,096 B after the reserve (2,048 needed),
  with this pull request's 128 B.

**A Decomp Buddy badge for each game** (9 December, #170)
- The README has two badges, Shattered Lands' and Wake of the Ravager's, each linking its own page on Decomp
  Buddy, in place of the one for the listing.

**Entry lists for the mod's Effects screen in the wide view** (9 December, both games, with the mod; Daaki)
- Lists for the mod's helpers that leave a thief's READ LANG. off the Effects screen when the Loader starts the
  game wide, as the wide inventory's Skills already give READ (mod pull request #684): ds1o-9d49ad69,
  ds2o-ddd07c76. Shattered Lands' helper has 8 B more code, absorbed by its segment's padding (`kept_end`
  unchanged): Curse still finds 2,080 B after the reserve (2,048 needed).

## 0.2.2 alpha (8 December 2026; for Obsidian Edition 2.21.2)

**Entry lists for the mod's lit-target rule** (8 December, both games, with the mod; Daaki)
- Lists for the mod's helpers with the night's -2 to shoot lifted at a target standing in light
  (mod pull request #678): ds1o-7e494790, ds2o-09585bd0, both converged in one round. Shattered
  Lands' helper is 32 B bigger: Curse still finds 2,080 B after the reserve (2,048 needed).

**The map's lights over the whole wide view, and the helpers' sizes** (8 December, both games, with the mod; Daaki)
- The wide view draws the braziers, wall torches, candles, coals, fires and the light bearers the mod's
  helpers light, over the whole wider map: until now they shone only in its middle, where the helper
  draws, and the rim beyond was dark.
- The pools take their sizes and brightness from the helper itself (the mod's wider, brighter lights,
  mod pull request #677). A party member's torch or coin past the middle had the other's size before.
- Entry lists for the mod's new helpers (ds1o-cdbcffb4, ds2o-b9ff8799), both converged in one round.

**No pointer left behind on the wide map** (8 December, both games)
- After a right click changed the pointer's shape and the mouse went past the game's own screen,
  the game's pointer, left there without its mark, was taken for part of the map: a no-walk sign at
  the map's size stayed where the pointer had been while ours went on at the mouse (Ravager, a
  Windows test run). Most of a copy of the pointer's shape, or of one it had, at a place the game
  drew it lately is now kept out of the map's picture (`wide_pointer_left_copies`).

**Letters under a resting pointer** (8 December, Shattered Lands, #164)
- A screen opened by a key with the mouse still (Effects from Tab's menu) is drawn under the game's
  arrow without moving it, and the letters the arrow rested on came out smeared ("GYT?KA" for
  GYTHKA, Windows). What lies under it is now read from the game's other picture page, which holds
  the same screen without the arrow (when the two agree round it).

**Listed on Decomp Buddy** (8 December, #161)
- The README has the listing's badge, a line on how complete the games are and one on the use of
  AI; `.decompbuddy.json` is the listing's text, and a release tells the site at once.

**The wide inventory's class and kit lines** (7 and 8 December, both games, with the mod; #151, #153, #157, #158)
- On Windows the class and kit lines, READ and a thri-kreen's claw and bite THAC0 were missing from
  the sheet: asking for the item file's name overwrote the party file's (SDL answers every
  variable in one shared buffer on Windows). The name is now copied first. A failed or short read
  of the party file keeps the last good copy for 3 seconds, and `[wide-sheet]` lines log each
  change of state.
- A priest's class is written in its sphere's colour, as the game's VIEW CHARACTER screen writes it,
  instead of "(water)" after it. A kit list too long for its row takes a second row, broken between
  kits, clear of the purse's frame; only what still can't fit is drawn smaller.

**Wake of the Ravager found in GOG Galaxy's folder** (8 December, Daaki's ask, #132)
- Wake of the Ravager is also found in GOG Galaxy's own folder for it, `GOG Galaxy\Games\Dark Sun 2`
  (and under the other names the mod's Loader knows), as Shattered Lands is in `GOG Galaxy\Games\Dark Sun`.

**Launch or Build in the picker** (8 December, both games, with the mod and without; Daaki)
- Each game's button starts with what a click does: **Launch** when it is built and current (it
  starts at once), **Build** when it is made first. A built game has a small **Rebuild** button at
  its right (R with it lit), which marks it to be built again at its next start, through the mod's
  Loader too (`build/<tag>.rebuild`, read and taken away by `build_module`).
- The question that follows a Rebuild, or a build missing routines a run reached, has **Just
  launch** in place of Not now: the game plays as it is.
- **Build both** is no longer offered when the other game is built already.

**Every message in the picker's look** (8 December, both games, Windows and Linux)
- The 20 messages the program shows the player (the Loader that didn't start, no Python for it, a
  game or the mod's folder not found, a build that stopped, a copy made without a game's mod, the
  game's window that couldn't open) are drawn like the build question: the game's name and its
  Obsidian Edition mark, a short gold title, a few plain lines, OK. Windows' plain box was a long
  line of paths and codes; those now go to the log, and a message with a log to read has a
  **Show the log** button that opens it.
- On Linux the Loader's words go to `loader.log` beside `dsun`, and a Loader that stops as it
  starts is said, as on Windows (before, the picker closed and nothing came).
- Starting a game while one from the same mod folder is still running says "A game is already
  running" and starts nothing: the Loader stops with its game-busy line, which was said as the
  Loader's Python failing (code 1), and the game then started without the Loader.
- `DS_DIALOG_SHOT=<file.bmp>` saves a message's picture and closes it (tests, the docs' pictures).

**One pointer again** (8 December, both games)
- A second arrow could follow ours at a fixed distance on the inventory board and below it
  (Daaki's Windows video, Wake of the Ravager). The game had been caught with its arrow drawn
  twice in one picture, and the pair was taken for the pointer's shape. Only the copy where the
  game says it drew its pointer is taken now; the log's `[wide] the game's pointer was in ...
  twice` line says when it happened.

**Code audit of 8 December, the second** (mod report `reports/audit-2026-12-08-morning.md`)
- The picker's **Launch** asks what the start asks: a mod game whose patched game has changed, or
  a game whose translation's text has, shows **Build**, as the start would build it. One test
  (`slot_matches`) is the start's second slot's and the picker's, where there were two.
- The Obsidian Edition handed to its Loader is `runtime/loader_start.c` of its own, out of `main.c`
  (it had grown to 1,092 lines with the picker's messages; 916 now), and the Loader that didn't start
  is one message, not three copies. `say`, left with no caller, is gone: every message is `tell_player`.

**Code audit of 8 December** (no change in play; mod report `reports/audit-2026-12-08.md`)
- The real-time clock is `runtime/rtc.c` of its own, out of `bios.c` (back under 1,000 lines).
- Build both's second build and the picker's restart, and `say`, are `runtime/build.c`'s, beside the
  build question, out of `main.c` (back to 1,000 lines).
- The wide map's window edge (where the game is shown its own screen's edge, to scroll) is one rule
  (`at_window_edge`, `edge_point`) for the rim's point and the map's mouse, not two copies.

## 0.2.1 alpha (8 December 2026; for Obsidian Edition 2.21.1)

**The real-time clock, and where a divide error is** (7 December, both games, #146)
- Ports 70h/71h answer with the host's clock (registers 0-9, A-D and 32h, in BCD, 24-hour, no
  update in progress). The mod's helpers time their waits for the Loader by its seconds; with no
  clock every read gave FFh, so such a wait ran to its tick limit and the log filled with
  "nothing there" for 70h/71h.
- A divide error's line gives CS:IP, the image offset, the function and the registers
  (`DS_DIV0_TRACE=1` adds the call chain).

**Wake of the Ravager's wide passes keep their pictures** (7 December, #144)
- Each pass starts from a fresh copy of the game's memory, so a picture only the outer map shows
  was unpacked again on every page, most of an object page's time. The host now keeps the
  unpacked picture and its blits between pages.
- A frame wholly above a page drew one row of whatever memory followed it: a stray dashed line in
  the middle of the wide view. It now draws nothing.

**The wide sheet's class lines for a drifted Loader copy** (7 December, both games, #145)
- A member's row from the Loader's file is also taken when its race, classes and kit are the
  sheet's, not only when at most 8 bytes differ; the `[wide-sheet]` log line says why when the
  lines can't show.

**Items, spells and effects no longer vanish from their squares** (7 December, both games)
- Since 0.2.0's fix for the second pointer on the shop board, an item or spell once carried on
  the pointer was hidden wherever its picture was whole: armour and swords in the backpack, the
  spell icons in the Use list, Bless in the Effects, each showing only under the pointer's
  highlight (Daaki's videos). Only a copy of the pointer the game draws now, where it was a moment
  ago or where the mouse is, is hidden now.

## 0.2.0 alpha (7 December 2026; for Obsidian Edition 2.21.0)

**The build question and the picker** (Daaki, 7 December)
- The button under the mouse shows it: a brighter fill, a double gold edge, gold text and the hand
  pointer, apart from the one Return takes.
- **Build both** beside Build it and Not now, when the other game is installed: it builds this game
  and the other one. Then the picker comes up again to choose what to play. With the Obsidian
  Edition the program ends with code 75 after the first build, and the Loader (one that offers it with
  `DS_LOADER_BUILD_BOTH`) makes the other game's files and starts its build with `--build-only
  --build-yes`; then the Loader's window is there, with its Play buttons.

**The wide map glides evenly as it scrolls** (7 December, both games, #140)
- The games move the view four pixels at a time at uneven moments, so on a 60 Hz screen the map
  scrolled in jerks (still one frame, six pixels the next). The wide view now spreads each step
  over the time to the next, so the map moves a few pixels every frame; the picture trails the
  game by at most one step (about 30-40 ms). `DS_WIDE_GLIDE=0` switches it off (so
  does the Obsidian Edition Loader's Options tab after the mod's 2.20.4).

**The wide map is one picture** (7 December, both games, #139)
- The middle of the view was the game's own screen and the map around it was drawn apart, so the
  two could show different moments: a seam or jump along the middle's edges, a figure split
  there, the middle trailing on a drag. The middle is now drawn the same way as the rest, and what
  the game draws only on its own screen (the outline of the member whose turn it is, the mod's hit
  chance, a blow's burst, the hourglass) is laid over it. `DS_WIDE_LIVE_CENTRE=1` brings the old
  middle back.

**The wide item box's message bar and class lines** (7 December, both games, #134)
- With an item open, the end of a longer name seen before (the "OR" of LEG ARMOR) stayed in the
  message bar under the box after the game wrote a shorter one or cleared it. The bar under the
  box now shows what the game wrote.
- The class and kit lines under the name bar no longer vanish while an item is open.

**Fixes from the code audit of 6 December** (both games)
- "Not now" to a rebuild for missed routines, after a Loader change (the Steady pace switched, say)
  whose second saved build matched, played the first build, made for the other setting; it now
  plays the second.
- A wide redraw's pages, and a shop's shelf pages, share one limit of a second and a half under
  the lock the window waits on (each page still has its own half second): nine slow pages could
  hold the window for several seconds, the freeze the time limit was made for.
- The mouse's place on the wide map is worked out under that lock, so a zoom changing in the
  game's thread cannot send the game a point outside the screen.
- The wide inventory's click regions have room for 32 and never write past it.
- A translation's `image.bin` and `layout.json` are written whole, so a stopped run cannot leave a
  translated image that a rerun translates again.
- The full build steps have a page of their own, docs/BUILDING.md (the README keeps a short version).

**The mod's S sell box, both games** (6 December; mod #618)
- Entry lists for the mod's new helpers (DSCLOG f07ab104, DSCLOG2 0ca6a409; with the save-name L key of mod #621): S in a shop shows the game's sell
  box with the total for the plain gear and keeps the shop open. Both converged clean in round one; played in
  Kalzith's shop on the classic and the wide view.
- Shattered Lands' upper memory for DSCLOG (`UMB_WANT_SL`) is 66Ch paragraphs, from 680h: what DSCLOG asks there
  (its music pool and see-through tables, 664h, with no block headers here) and 8 spare. The 14h paragraphs given
  back pay for the bigger helper, so the game keeps its conventional memory: the Curse check has 2,112 B after the
  reserve (2,064 before).

**A status record for the Loader's freeze report** (6 December, both games, Daaki's ask)
- After every frame the window's thread writes 128 bytes at F000:FF40, below the program's name
  (`bios_status`): its clock, the functions the game has entered, the timer strikes, the wide
  map's passes and runaways, how long the window has gone without the map and who held it, and
  the last 16 functions entered. The helper's notes of where the timer struck hold only the last
  call's place here, so the mod's freeze report reads this instead, and its Loader writes a
  report by itself when the window or the game's code stops.

**The item parchment's text, from Daaki's play** (6 December, both games)
- Every line is in the rows' font and size: a long blurb (Shadowseeker's) no longer drops to a
  smaller one; when a weapon's trait needs the room, the blurb gives way instead.
- A weapon trait's text can be 224 letters, its whole effect (DSI4 rows from the Loader; DSI2
  and DSI3 still read).
- A gem's box was empty: the ink was guessed from under its picture, where a gem's box has only
  paper speckles, so the lines were drawn in the paper's colour. The ink is now read from the
  box's printed lines against its bare paper.
- An armour piece's short picture no longer carries the top of the box's first line under it.
- The bare paper is read from the whole box away from its lines, picture, power square and INFO,
  for the ink and for the power square: a shovel's value was drawn in a paper colour, and the
  staff sling's long line under the square's corner showed as a stray "s the" there.
- A stack's count before its name ("24 Arrows"), or a name the box cuts short, finds its Loader
  row (the arrows' blurb).

**The bottom icons light with an item open** (6 December, both games)
- With the item parchment up, the icons under the pointer (VIEW CHARACTER, the bag, USE, the
  memorize slab and the rest) stayed dark: the wide view showed a kept picture of the whole
  inventory. Now only the spot under the game's small box comes from that picture; the rest is
  live, so the icons light as they do without an item open and as the original game does.

**Adrenalin Control no longer sends the game astray** (6 December, Wake of the Ravager with the mod, #113)
- Using the psionic power Adrenalin Control could make the game run away or crash (Daaki's crash
  reports). The mod's patch in front of the abilities routine hid that routine's switch from the
  builder, so its cases ran as calls and the stack went wrong. The builder now finds the switch.
  A build of the sequel with the mod made before this needs `--rebuild` once (an update from the
  0.1.3 alpha builds every game again anyway).
- **Not now** on the question to build a game again (after a run reached a routine the build
  lacks) now plays the build you have; it asks again next time. It closed the program before, and
  the Loader wrote a crash report for it.

**The wide inventory's loose ends from Daaki's play** (6 December, both games)
- Opening a second item while one was open left a strip of the old small box between the
  equipment and the pack, and after the parchment closed that strip stayed over the ATTRIBUTES
  rows. A picture still showing the last box is no longer kept as the clean inventory.
- The parchment's rows, sentence and trait heading are in the game's own item-box ink (read from
  the box) and the plain font; only the name is carved.
- A name the game cuts short is given in full (Ring of Protection +1), with the Obsidian
  Edition's item rows (DSI3; DSI2 still read). A plus in the carved name stands as tall as the
  capitals, as a carved cross, with a space before it.
- The mod's thief gear lines are rows a skill, named in full ("Move silently +10", "Pick pockets
  +5", "Open locks +5", "Hide in shadows", "Climb walls"), not part of the item's name.
- The sheet finds its Loader row by the closest sheet, not by the slot's number alone, and takes
  one a few bytes behind (hit points between two passes), so claws and bite keep their THAC0.
- The sequel's merchant showed SELL inside a large face box and a cut "E" under it (Daaki's
  Windows run): the wide screens had read the stock RESOURCE.GFF's shop window, not the mod's
  RESOURC2.GFF, where SELL and MORE are moved (replayed here by reading the stock file first).
  Why that run missed RESOURC2.GFF is not known yet; dsun.log now names the file read
  ("interface art from") or the one that could not be read, and the art files are read with
  fopen, as the game's own file calls read them, not SDL_LoadFile (which takes a Windows path
  as UTF-8).

**The arena prisoner's ring line shows in the wide talk box** (6 December, Shattered Lands)
- Searching the arena's Tied-up Prisoner's body showed the game's "There is nothing on the body."
  in the wide view, while the ring and its XP were still given. The mod's helper puts its own line
  ("you find a ring sewn into his loincloth...") in the game's place as the dialogue routine starts,
  and the wide talk box read the line just before that. It now reads it after the helper (the mod's
  build only; Wake of the Ravager's helper swaps no lines). The 4:3 view always showed it.

**No second pointer on the shop board** (7 December, both games)
- After selling in a shop and moving over the bottom icons, a second arrow could trail ours at a
  fixed distance, with the Return to game button left half lit (Daaki's video, Windows). Any other
  whole copy of the game's arrow in the picture is now hidden along with the one where the game
  says it drew it, and the log notes when that happens.

**A lone Continue lights under the pointer too** (7 December, both games)
- A talk box with a single reply (Continue, after a pickpocket and the like) never lit under the
  pointer on the wide view: the lit reply was told by an ink the others don't share, and one
  reply has no others. A lone reply now lights when the game draws it in its red.
- In Wake of the Ravager talks such as Notaku's, a few warm-coloured pixels of stone at the foot
  of the reply box were taken for one more line, so the reply under the pointer did not light and
  a click could choose the one beside it. Such flecks no longer count as a line.

**Shattered Lands replies light under the pointer in every talk, and MORE whole** (6 December, both games)
- In Shattered Lands the reply under the pointer lit only in some talks: where a letter hangs
  below its line (the y of "you"), two replies ran together, so the one above lit, and a click
  chose it, or nothing lit. Its replies are now found at the places the game prints them.
- MORE's down arrow in a talk box is whole: the box's border no longer covers its right side.

**Replies light under the pointer in Shattered Lands too** (6 December, both games)
- In a talk, the reply under the pointer now lights up in Shattered Lands as it did in Wake of
  the Ravager, and a click chooses the reply the pointer is on. Shattered Lands lists its replies
  higher and closer than the wide box shows them, so the pointer lit, and chose, the wrong line or
  none; the wide box now finds the game's own lines and hands the game the line pointed at.

**The wide view can no longer freeze the window** (6 December, both games)
- The map around the view is drawn by running the game's own drawing code on a copy of its
  memory. That copy has no timer, no interrupts and no Loader, so code there that waits on one of
  them never stops waiting, and the only limit was a count of about two billion loop turns:
  seconds to tens of seconds, all with the map locked. The window stopped answering, Windows said
  "not responding" and closed the game (Daaki's freeze after the arena guard fight, exit code
  3489660927, 5 December). A pass now gives up after half a second, the map shows the plain
  picture for three seconds, and dsun.log says where the copy's code was ("a map pass ran
  away"). The window's thread never waits more than a moment for the map: busy, it shows the
  last picture again, and after two seconds of that dsun.log names what holds it.

**The wide inventory as agreed: the item parchment, windows on top, the shop's clicks** (6 December, both games)
- An open item now shows on a parchment where the character sheet is, as on the boards approved
  on 4 December: its picture, its name carved, then Value, Hands, Material, Small / Large, Hit,
  Charges and the box's other lines as rows, read from what the game and the mod print in the
  box. Its spell square and INFO stay where they work; after INFO, USABLE BY and the party who
  can use it stay docked under the item until another item opens. It was the game's small box
  blown up.
- With the Obsidian Edition's Loader, a weapon's parchment also has the rows the boards have and
  the box has no room for: Weapon (its kind, when its name doesn't say it: Kreenfang a Gythka),
  Hands for the character shown ("1 for Gerakis", a half-giant's two-handed weapon; "1, HEAVY"),
  a magic item's plus as its Hit row, and its trait: the gythka's piercing strike, the cahulaks'
  tangle, the staff sling's stinkpots, the polearm's reach, the lotulis' and double spear's second
  foe, the trikal's trip; one sentence, and its numbers once INFO is pressed. Carved Q, X and Z
  for names (QUARTERSTAFF).
- With the Loader, every item's parchment has a short line on what it is (each weapon and
  armour kind, shields, bracers, robes, rings, wands, scrolls, fruit, the lights and the rest).
- A second copy of the item box no longer shows over the equipment on the left, nor the leftovers
  of a closed box behind the next window.
- A window over the inventory (a spell's text from a scroll or a power square, the portrait's
  EDIT NAME / DROP / CANCEL menu, a shop's question) opens over the wide board, by what it
  belongs to, with a soft shadow: the whole screen no longer drops back to 4:3, and the black
  shadow block is gone.
- In a shop, a right-click on an item on the shelf opens its item box every time: the press
  sometimes went on to the box's spell square, which opened where the shelf is, and showed the
  spell's text instead. A click on the parchment closes the box, as a click on the box does.

**Figures in the wide map's outer part keep up in a fight** (6 December, both games)
- A figure outside the middle of the wide view no longer stays in its attack after its turn: a
  blow, a spell or the end of a turn changes a figure's pose without moving it, and in a fight the
  game can go seconds without a new picture, so the outer map went on showing the old pose. It
  now redraws a figure whose pose changed, as it did one that moved.
- A thief who comes out of hiding (or an invisible creature seen) in the outer part of the view
  turns solid there at once, instead of staying see-through until the next move.

**The pointer clean over options, buttons and replies** (6 December, both games)
- Moving the pointer over a lit option, a button, a reply or an icon and then away no longer drags
  a piece of it along with the pointer (letters on the creation screen, a reply's colour in a talk,
  the game menu icon on the sheet).
- The reply under the pointer lights up in a talk, as in the original.
- MORE's arrow in a talk box is whole again, not cut by the box's edge.

**Scrolling the wide map at its edges** (5 December, both games)
- Scrolling with the pointer at the map's edge moved the middle of the view smoothly while the
  map around it jumped a tile at a time, so the picture tore along the middle's edges: the whole
  view now moves together, four pixels at a time.
- The map now scrolls with the pointer at the edge of the window, not only at the edge of the
  game's own, smaller view inside it, and at the right and bottom edges as well as the left and
  top. Elsewhere in the outer map the pointer shows whole, in the mode it is in.
- Dragging the map with the wheel held stopped as soon as the pointer left the game's own view in
  the middle of the window, and the map then jumped about (worst zoomed right out, where that view
  is small). The drag now follows the hand anywhere on the map, at every zoom, and can start
  anywhere on it.
- The map no longer scrolls by itself with the pointer resting inside the window: the game scrolls
  whenever its pointer reaches the outer edge of its own small view, and that edge lies in the
  middle of the wide window. The pointer is now kept off it there, so only the window's own edges
  scroll the map.

**The Look box whole beside the creature looked at** (5 December, both games)
- A Look box (and any other window over the wide map) that opened where the pointer had just
  stood, as it does beside a person on the left of the view, no longer has a bite cut out of its
  edge with the map showing through: the spot under the eye is now told apart from the window.
  Nor does a thin strip of the creature looked at (drawn dark while the eye is on it) show beside
  the box any more.

**The wide map's start and the wheel over the combat log** (5 December, both games)
- A new game, a load or a new area no longer shows the map large first and then jumps out to the
  wide view: while the map fades in it is already at the zoom you play at.
- The wheel over the combat log only scrolls the log; it no longer zooms the map at the same time.
- A zoom on a map where nobody moves no longer drops for a moment to the plain picture in Wake of
  the Ravager: its map drawing reads the palette, which the wide view's redraw refused.

**Scrolling the wide map with the wheel pressed** (5 December, both games)
- Dragging the map with the wheel held down no longer shows a second arrow, or a white tick
  beside the pointer, after each step, and the middle of the view no longer shows the game's
  picture half drawn for the new spot (tiles out of line with the outer map, walls a moment paler
  or brighter): it keeps the last whole picture until the game has drawn the new one.
- On a quick machine the middle of the view trailed the outer map by a step or two while it
  scrolled, so the view tore along the middle's edges: the middle now comes from the same drawing
  as the outer map until the game has shown the new picture.

**The Loader's Game window size** (5 December, both games)
- Started from the Obsidian Edition's Loader, the game's window takes the size chosen in the
  Loader's **Game window** list (now 16:9 sizes for the wide view, from 960x540 to 2560x1440), or
  full screen, instead of the last size in `dsun.ini`. Started on its own, nothing changes.

**The first-start question in the mod's colours** (5 December, both games)
- The box that asks to build a game from your own copy (at its first start, and after a Loader
  update or a new translation) is now a window of its own in the picker's look: the program's
  name, the game's title in gold with its Obsidian Edition mark, the points one a line, and
  **Build it** and **Not now** buttons (Return builds, Escape doesn't). Windows' plain grey box,
  which ran the whole text along one line, is gone; it is still used if no window can be made.
- Started from the Obsidian Edition's Loader, the question and then the builder's progress window
  opened behind the Loader's window. Both now come to the front: the question stays above every
  window until it is answered.

**Smoother figures at the edges of the wide map** (5 December, both games)
- People walking in the outer map no longer freeze, lag behind, leave a copy behind or split in
  half where they cross into the middle of the screen: the pages they stand in are drawn again
  as they move, also while the game is not turning its pages. The zoom's redraw at rest now runs
  with the Obsidian Edition too.

**The Loader works in the wide view again** (5 December, both games)
- With the wide view on, the Obsidian Edition's Loader could take the wide map's scratch copy of
  the game's memory for the game's own: the map never darkened at night (the day and night
  colours went into the copy), and the dice log, the clock it reads and its other writes stood
  still or were lost. The copy no longer carries the marks the Loader finds the game by.

**The mouse wheel zooms the wide map** (5 December, both games)
- Forward zooms in, back zooms out, in five steps: 2x, 2.5x, 3x (as before), 4x and 5x (the
  original view's size). The interface and the combat log keep their size, clicks still go where
  the pointer is, and the zoom is remembered in `dsun.ini` (`zoom=3`). Zoomed out, Wake of the
  Ravager redraws only what changed in the outer map, about as fast as at 3x.
- A left click on the map around the original view now walks the party there (it was ignored):
  the party heads for that edge of the view, and when the view has followed far enough the spot
  itself is clicked.

**No more 4:3 screens in the wide view** (4 December, both games)
- Every window that opens over the map and has no wide layout of its own (the game menu, options,
  save and load, the exit and other questions, USE, the overhead map, and any other window
  without a layout of its own) now shows at the interface's size in its own place over the
  darkened wide map, as the conversation and inventory do, instead of the whole picture at 4:3
  with dark bars. Cut corners show the map behind them; drop shadows and the game's own status
  box stay. Clicks go where they did.
- The title, the main menu, character creation and the cut scenes show at the same square 5x on
  their own background colour instead of stretched to 4:3.
- Character creation with the Obsidian Edition: the board widened to fill the screen with the
  game's own stone, a burned parchment beside it with the manual's words for the class or kit
  being made (what it is, who may take it, what it gains and costs), from the text the Loader now
  publishes (`DS_WIDE_CREATION`), the race's while no class is chosen, and a short line for the
  sphere or psionic discipline just picked (a sphere's weapons for those it binds); STORE and
  RECALL a little lower; each game uses its own stone and parchment. A new character's first spells, psionic powers and weapon
  specs come up large and centred over the darkened board.

**The wide view: a 16:9 map in both games** (4 December, both games, #57, #71, #73, #77)
- The map fills a 16:9 window: the game's map at 3x on a 1920x1080 picture, with the original
  view in the middle and the interface centred at 5x over it. The extra map around the original
  view is drawn by running the game's own drawing code; the middle is the game's live picture.
  With the mod, the combat log sits at bottom right.
- Conversations, the inventory and shops have wide layouts of their own: the character sheet
  beside the inventory shows each weapon's damage and each natural attack with its own rate, and
  a shop has the game's merchant frame and buttons with the customer's details.
- The game's own pointer is drawn at the mouse over everything the game has no place for (the
  stone around a window, the creation parchment, the outer map).
- A new window opens at 960x540. `DS_WIDE=0` gives the original 4:3 picture throughout.
- How it works: docs/WIDE-SCREENS.md, docs/SHATTERED-LANDS-WIDE.md, docs/RAVAGER-WIDE-MAP.md.

**Keypad keys, and Kalzith's shop with the mod** (4 December, #78)
- The numeric keypad's keys (its digits, Enter, / * - + and the point) and Num Lock and Caps Lock
  reach the game as a PC keyboard sends them, and keypad digits pick a numbered reply in a talk,
  as the top row's digits do.
- Shattered Lands with the mod: choosing "Show us what you have" at Kalzith ended the program with
  "Stack overflow!". The builder misread the byte after the mod's shop price patch, and the
  helper came back in the middle of an instruction. Details: [docs/playtest/kalzith-shop.md](docs/playtest/kalzith-shop.md).

**The creation parchment's last entries** (5 December, #91, #94)
- The Sphere of water and the three psionic disciplines showed the class's text: the panel kept
  only the first 96 of the Loader's 100 entries. It keeps them all now.
- The Justifier's heading has a carved J (it was a cut-off letter of the small font).

**Entry lists for the mod's newer helpers** (2 to 7 December)
- Saved lists for 12 new Shattered Lands helpers and 14 new Wake of the Ravager helpers from the
  mod's work after 2.20.3 (day and night, psionic defence modes, the lantern's square, the
  Poisoner's dose, fire priests in the sun, the thief's sounds, the creation screen opening with nothing chosen, the dust
  behind a fast walk, the purse's sound after a sale and others), so each builds on its
  first start with nothing missing.

**The combat log's panel drawn by the program** (1 December; widescreen phase 1, both games)
- The mod's combat log panel is now drawn by the program on top of the picture, not copied into
  the game's video memory by the helper: no more copies of the panel left on the map when the view
  scrolls, and no flicker when the game flips its screens. The game's pointer stays over the panel.
  The helper still decides when the panel shows and takes its clicks; a helper too old to say where
  its panel is draws it itself, as before. `DS_HOST_PANEL=0` gives the old way back.
- The game modules' interface goes to 2 (the game's description has the panel's places): a module
  built by an older program is built again.

**Faster first-start builds** (2 December, #63)
- The builder skips data buffers in both mod helpers that it previously compiled as routines.
  GCC starts large files first and spends less time compiling unused sound drivers. On GitHub's
  Windows machines, Shattered Lands with the mod built in 207–334 seconds and Wake of the
  Ravager with the mod in 158–275 seconds. See the [times for all five builds](docs/releases/v0.2.0-alpha.md).

**A Linux x86-64 download** (2 December, #64)
- `darksun-recompiled-linux-x64.tar.gz`: the program, the builder's sources and the notices. Each
  game builds on first start with the system's Python and GCC. Setup for Ubuntu, Fedora and Steam
  Deck Desktop Mode: docs/PLAYING.md, "Installing on Linux".

**Faster checks** (2 December, #70; tooling)
- `tests/run.py -j N` runs cases side by side, each in its own copy of the game folders: the suite
  takes about 6 minutes, not 24. Pull requests get a smaller set of checks, the full set runs
  nightly and on a release (docs/RELEASE.md, "The checks").

**Loader patch switches in both games** (2 December, #62)
- Shattered Lands and Wake of the Ravager use the Loader's selected patches.
  Each game keeps two builds. Switching Steady pace back reuses its matching
  build. A new selection prompts with the measured rebuild times.
- A settings change during compilation can no longer stamp the previous selection
  as current. Starting from another folder prefers the build beside the program.

## 0.1.3 alpha (2 December 2026; for Obsidian Edition 2.20.3)

**Entry lists for Obsidian Edition 2.20.3** (2 December, #59)
- The mod's #546 (a shop's stack offered and paid at its total, both games) changed DSCLOG and DSCLOG2: lists for
  DSCLOG 523ca5f2 and DSCLOG2 d68cd5a3. Both games converged clean in round 1; on the program a fight and a rest in
  each game, with no "no function" in dsun.log.

**Translations: the program's text from a file, any length, and 8-bit script text** (2 December)
- `DSUN_STRINGS.TXT` beside a game's `DSUN.EXE` replaces the program's own strings (English, a tab,
  the translation, as raw 8-bit bytes). A longer translation moves to room made after the game's
  data, with every reference to it changed (`tools/game_strings.py`; `strings.log` in the build
  folder says what became of each line). The program builds the game again when the file changes.
- Script strings of kind 2 (`GPLDATA.GFF`) are a byte a character: the reader's shift is taken out.
- Letters past 127 draw, and wrap, everywhere: the font's routines and the game's text windows
  read the character unsigned (it was sign-extended: such letters vanished, and in the dialogue
  each broke its line).
- Both games: checked on Shattered Lands' character screen and arena dialogue, and Wake of the
  Ravager's first conversation and exit box. How-to for translators: docs/TRANSLATING.md.

## 0.1.2 alpha (2 December 2026; for Obsidian Edition 2.20.2)

**Entry lists for Obsidian Edition 2.20.2** (2 December, #58)
- The mod's #536, #537, #539, #540 (pointer and log-panel traces, the purse pointer, helper memory) and #538 (O no
  longer opens the map) changed DSCLOG and DSCLOG2: lists for DSCLOG bb8d6a99 and DSCLOG2 498800a9 (obsidian-edition
  7165f0d), saved on top of the load-segment move. Both games converged clean in round 1; on the program a fight and
  a rest in each game, with no "no function" in dsun.log.

**The game loaded low: 34 KB more free memory in Shattered Lands, 37 KB in the sequel** (1 December)
- The game's PSP is at 0090h (load segment 00A0h), as DOS places a program (DOSBox: 0192h), not 0800h, and the
  overlay modules that don't fit above the video memory are the ones closest to the room missing (build_image.py
  `low_modules`: 68Dh and 62Bh paragraphs, where the two biggest took 101h and 1A2h more). Free memory with the map
  open: Shattered Lands 30,464 -> 65,040 bytes at the slave pens, in one piece, the same after 24 trips to the
  inventory and the USE screen, a fight and a rest (DOSBox 96,960: under DOS the overlays share one 33 KB buffer,
  here every module is in place); Wake of the Ravager 45,840 -> 82,992 after the ambush (DOSBox 69,312).
  "Out of memory in OEOpenGraph" (the map's 60,000 bytes in one piece) is that much further off.
- The mod's saved entry lists moved with the modules (`tools/entries_remap.py`), converged clean in one round.
- The Loader's "upper memory had no room for the game's overlay buffer" was a false alarm here: the program answers
  the overlay manager's start itself, so the game never makes the buffer (its heap is DOSBox's, block for block).
- Every saved entry list moved down with it (`tools/entries_rebase.py`: the addresses from the old load segment to
  the low overlay modules, less 7700h; 8 to 16 addresses below the game, junk a wild jump once noted, dropped);
  the tables that named game addresses (lift.py's NATIVE and SP_OK, find_funcs.py's NEAR_TABLES) are now from the
  load segment; runtime/dos.c makes the memory chain from the game's PSP.
- Found on the way: the mod's "ghost" site (INT 80h, a NOP, then the far call's segment the helper returns past)
  was lifted right only because the old segment's two bytes decoded as one instruction ending there. Every patch
  over a far call's first 3 bytes now has its segment stepped over (build_image.py FAR_CUT_SKIP); with the game
  loaded low, a save's load hung there. Borland's near start-up routines (type 0) are seeded in the start-up's
  segment, not at their offset alone.
- Checked: all five builds lift as before (the same functions but a few false entries the finder's heuristics
  found in data, in either layout); the regression suite; on the program with the Loader's dice log, Shattered
  Lands' fountain ambush fought out, a rest at the ring and the inventory opened and closed, and the sequel's
  thieves fought; no "no function" in dsun.log.

**The picker closing as it opens** (1 December, issue #49)
- The cause: on some Windows PCs SDL's wait for an event comes back at once with no event and no
  error, and the picker took that for its window being closed, so the program ended with nothing
  said (Daaki's PC with the 0.1.1 alpha, and the issue's reporter). It now waits with a timeout and
  waits again; only the window's close or Escape end it. The picker writes to the log what ended it.
- The mod's first start (the build, then the game) ended at once with code 1 when started through
  its Loader: the Loader, already waiting through the build, found the helper's header in the memory
  image and attached before the helper had started, and the helper's start broke ("DSCLOG loaded."
  garbled). The header's signature is now hidden until the helper stays resident, as under DOS
  (both helpers, DSCLOG and DSCLOG2). A second start had always worked.
- The picker's OBSIDIAN EDITION buttons now open the Loader's window beside the game (its `launch`, with
  `--recompiled`: the dice log, the Options tab with its engine choices greyed for this program), not the
  windowless `play`, which left the Loader unseen (Daaki's choice).
- Shattered Lands is also found in GOG Galaxy's own folder for it, `GOG Galaxy\Games\Dark Sun`, as
  the mod's Loader finds it.

**Logs for a start that ends at once** (1 December, issue #49)
- On Windows `dsun.log` is now always beside `dsun.exe` (it went to the folder the program was started
  from) and is written line by line: Windows' C library buffers whole blocks for a "line buffered" file,
  so a program that died at once left an empty log. The run before is kept as `dsun-previous.log`.
- A crash Windows reports to no signal handler (another thread, a stack overflow) writes its exception
  code and module to the log.
- The picker's Obsidian Edition: the Loader's Python's own output goes to `loader.log` beside `dsun.exe`
  (pythonw has no console, so it was lost), and the picker's log to `dsun-picker.log`. A Python that ends
  with an error within six seconds (the py launcher with no 64-bit Python 3, a Python the Loader can't
  run in) is followed by the next one; when none starts, a message tells the player and where to look. Before,
  the picker closed and nothing came.
- No window, or no renderer: said in a message box, and a computer with no accelerated renderer (a
  virtual machine, a remote desktop) gets SDL's software one. The log names the renderer.
- `log=full` in `dsun.ini` (or `DS_LOG=full`) keeps every log line (each place otherwise writes 300).

**Entry lists for the mod's #535** (1 December)
- The mod's #535 (the party follows its leader through doors again: the formation marks skip objects such as
  a door's leaves, both helpers) changed DSCLOG and DSCLOG2: lists for DSCLOG 56c42fad and DSCLOG2 8ed805d4
  (obsidian-edition branch `claude/party-door-follow`). Both games converged clean in round 1. On the program with
  the Loader's dice log: the slave pens' fire-room door walked through both ways (the members followed out; one
  sometimes lingers going in, as in DOSBox: the game's own walk), and Shattered Lands' ambush fought out
  (`fountain-user`, 11 passes); no "no function" in dsun.log.

**Branch cleanup** (1 December)
- A workflow deletes stale branches every day and after every push to `main`: a merged pull request's
  branch, a closed one's after two days, one already in `main` after three; never `main`, release
  branches or a branch with an open pull request. Run by hand it is a dry run unless told otherwise.

**Entry lists for the mod's #507 and #528** (1 December)
- The mod's #507 (DSCLOG2's attacks of opportunity: one shared pair test) and #528 (the sequel's Chitinward arm
  piece counted as armour) changed DSCLOG2: lists for DSCLOG2 a862c382 (obsidian-edition branch
  `claude/aoo-pair-helper`, d0489627). DSCLOG is unchanged (b53a9d20). The sequel converged clean in round 1.
  On the program with the Loader's dice log: the sequel's thieves fought out (4 rounds, 4 kills) and a rest at the
  Roost (the druid's cures, then the night); no "no function" in dsun.log.

**Entry lists for Obsidian Edition 2.20.1** (1 December)
- The mod's #492 (attacks of opportunity: a seventeenth striker no longer refused, both helpers) changed DSCLOG
  and DSCLOG2: lists for DSCLOG b53a9d20 and DSCLOG2 58231cb9 (obsidian-edition 0d5c964e with #500 on top,
  the 2.20.1 release branch). Both games converged clean in round 1. The saved miss and interior entry addresses stayed the same.
  Carrying older lists forward selected different caller histories for four Shattered Lands entries and two Ravager entries. On the program with the Loader's dice log:
  Shattered Lands' ambush fought out (`fountain-user`, 12 passes) and a rest at the fire room's ring; the
  sequel's thieves fought out (4 rounds, 4 kills) and a rest at the Roost's ring (the druid's cures, then the
  night); no "no function" in dsun.log.

## 0.1.1 alpha (30 November 2026; the 0.1 alpha rebuilt, for Obsidian Edition 2.20.0)

**Windows Defender and the release** (30 November)
- Windows Defender removed the 0.1 alpha's zip as a "Trojan" on a player's PC; the release was taken
  down. Scanned file by file with Defender's signatures (CI's windows job, now on every run) every
  program in it was clean, so the verdict was Defender's cloud and reputation check on a new,
  unsigned download.
- `dsun.exe` no longer writes a batch file to the temp folder and runs it through `cmd.exe` to hand
  the Obsidian Edition to its Loader: it starts the Loader's Python itself (the Python launcher's
  64-bit 3, `pythonw` on PATH, or python.org's per-user install, as the mod's `find-python.bat`
  looks), with no console. That is the pattern a virus scanner reads as a dropper. The builder's
  check for a developer's Python launcher looks `py.exe` up instead of running it through `cmd.exe`.
- Each of those Pythons first passes `find-python.bat`'s own check (3.8 or later, 64-bit, with
  tkinter), run with no window, so an old, 32-bit or tkinter-less Python on PATH is passed over
  instead of started to fail with nothing on screen.

## 0.1 alpha (30 November 2026; for Obsidian Edition 2.20.0)

**Every game's first start from the release zip, checked on Windows** (30 November)
- CI's windows job built and started only Shattered Lands from the zip. `tools/release_smoke.sh` now
  builds Wake of the Ravager and both games with the Obsidian Edition from the same zip (the mod's
  folder prepared by its own Loader, as on a player's machine), runs each 30 seconds and fails on the
  faults the suite looks for.

**Gravis UltraSound music** (30 November; issue #1)
- Shattered Lands' GUS music: `runtime/gus.c` stands in for Gravis's UltraMID (the text at FFE1:0103,
  vector 78h, the seven calls the GUS music driver, ADV 17, makes) and plays the driver's MIDI with a
  small wavetable synthesizer from the player's own GUS patches. `guspatches=` in dsun.ini (or
  DS_GUS_PATCHES) names Gravis's patch folder, read by the game's UltraMID map (UM206A/UM206/UM200.INI),
  or a TiMidity configuration (eawpats, freepats); with patches the SOUND.CFG stand-in chooses ADV 17.
  Nothing of Gravis's is shipped. New test: `gus-port`.
- `mt32roms=` in dsun.ini was read after the sound had started, so only DS_MT32_ROMS took effect; the
  sound settings are now read first.

**The mod's missile rates, the gythka's thrust and the 2.20.0 tip** (30 November)
- Entry lists for the helpers with the mod's missile rules (DSCLOG ddb53a78, DSCLOG2 066ad5cb; mod obsidian-edition
  07c2e29d: #472, every missile at least once a turn and the sequel's darts 2 a round; #476, the rates of fire by
  Combat & Tactics and Thri-Kreen of Athas), then again at the mod's tip with the gythka's piercing first attack
  (DSCLOG f860ad9e, DSCLOG2 83bd3765; obsidian-edition dd8451d3, #475). Each time both games converged clean in one
  round. On the program, with the Loader's dice log: Shattered Lands' ambush fought out and a rest at the fire
  room's ring; the sequel's thieves fought out and a rest at the Roost's ring (the druid's cures, then the night);
  no "no function" in dsun.log. Then once more at the tip the 2.20.0 release is made from (obsidian-edition
  30d0e537: #480 to #485, thieves' read languages, the glows, the five weapons by class; DSCLOG f26095d5, DSCLOG2
  e435b624): both clean in one round, a fight and a rest played in each game, no missed code.

**A ranger's cures at a rest, and the helper's calls into the game** (30 November)
- Entry lists for the mod's helpers with a ranger's cures at a rest (DSCLOG 32c3721f, DSCLOG2 22c15c3d), the
  mod at obsidian-edition cc477317 (#447 to #459): both games converged clean in one round.
- The way back of every GAME_FAR site in DSCLOG (`push cs / call far_game / dw SEG, OFF`, `th_far`'s too) is now
  found from the helper's source: FAR_GAME returns through the game's routine, past the two words, so no
  convergence run reaches the code there unless it calls that site. 26 of the 42 were in no list; the first rest
  in Shattered Lands crashed the program on two of them (RP_PASS's, B8A85 and B8A91: "Stack overflow!").
- The same lists re-saved after the mod's #469 and #470 (the helpers unchanged; the game's patches for the
  halfling's sling): both games converged clean in one round, and DSCLOG's list now carries its 26 GAME_FAR ways back.

**The mod's attacks of opportunity** (30 November)
- Entry lists for the helpers with attacks of opportunity (DSCLOG 581705f4, DSCLOG2 61f3e097).
- Two kinds of helper routine the convergence runs never reach are now found from the helper's source: the
  way back from DSCLOG's `call tail_go / dw ROUTINE` stubs (an inline argument of two bytes, as `kit_is_b`'s
  one), and routines stored for a later call (`mov word [cs:we_visit], .item`). Loading the `fountain-user`
  save stopped at PAGE_SETUP's way back, and the first fight missed AOO_BARE's visit.

**A release can't carry the games' code** (29 November)
- `tools/check_release.py` reads the packed zip as a player gets it and refuses it if anything in it is
  made from a game: the builder's or a build's files (image.bin, game.dll, recomp_*.c, drv_*.c, the
  lift's lists), the games' own files, a text file defining a lifted routine, a program or library
  holding a lifted routine's symbol, or a `dsun.exe` built with games in it. The program now says which
  games it has linked in (CMake's games.c: `DSUN_BUILTIN_GAMES=`, `dsun --built-in`), and a release's must
  say none. `package_release.sh` runs it on the zip, and CI's release job runs its self-test (each kind
  of game code planted in a zip, refused) and the check before the zip is uploaded.

**Docs caught up (the mod's seventh docs review)** (29 November; the mod's report:
`reports/docs-review-2026-11-29-round-seven.md` in darksun-obsidian-edition)
- The changelog had no entry for #19, #20, #22, #26, #27, #29, #30 and #31; they are added, with STATUS's
  sections on the picture check, the sewers, the sequel's windows and the cahulaks' tangle.
- One wording for the first start, the program's own: the built program is never published; a release
  carries the project's code and a compiler and builds each game from the player's own copy at its first
  start, which takes a few minutes, once.
- PLAYING no longer says MT-32 is not supported above its own MT-32 section, nor that a missed routine
  needs a newer release; TEST-SESSION describes the zip and the picker as they are. PLAYING and DESIGN
  give TinyCC's speed as the workflow measures it: about a third of GCC's (they said about half).
- No code changed.

**The games in CI, and the speed measured on Windows and Linux** (29 November, #29)
- The workflow gets the games from the owner's private repository of GOG installers, read with the
  secret `INSTALL_FILES_TOKEN` (a fine-grained token that can only read that repository's contents) and
  unpacked by `tools/ci_games.sh`; the secret `GAME_ARCHIVE_URL`, a no-login URL to an archive of the
  games, is no longer wanted. Nothing unpacked or built from a game goes into an artifact, and the
  windows job deletes the games and its builds at its end. Without the secret every job still passes
  and builds nothing from a game.
- `tools/bench_title.sh` measures the same thing on both systems: the time the module's build takes,
  then how often a second the title screen's waiting loop gets round to the runtime's tick, over
  seconds 18 to 24 of a 28-second run with no window. The windows job measures the release zip as a
  player gets it, with GCC and with TinyCC; the linux job the linked developer build and both modules.
  Each line goes to the run's summary page.
- Measured on GitHub's machines that day, in three runs (the machines differ from run to run). Windows,
  GCC: the build 2 to 3.7 minutes, then 95,100 to 121,900 polls a second; TinyCC: 8 to 13 seconds,
  then 28,000 to 41,000. Linux, GCC: 103,500 to 138,700 polls a second; TinyCC: 36,700 to 50,700 (the
  linked developer build 85,000 in the run of the 138,700). A tick is 2,000 of the loop's backward jumps,
  so against the 35,000 cycles the mod's Loader gives DOSBox (35 million instructions a second) that is
  at least 5.4 to 7 times as much work done with GCC on Windows, and 1.6 to 2.3 times with TinyCC. It is
  the title screen with no window, not a game played.
- The suite's mod cases run in CI against the public mod at its newest commit whose two helpers both
  have saved entry lists (`tools/ci_mod.sh`, which warns when the mod's newest helpers have none).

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
- A picker at start, a window of its own (`runtime/picker.c`; it was SDL's message box, whose
  buttons Windows cut short): each game with the Obsidian Edition (marked) or as GOG ships it, and
  the party transfer; a game not found asks for its folder when clicked, and the last
  choice is lit at the next start. The games are found where GOG put them; `dsun.ini` remembers
  the folders, the mod's folder, the window's size and full screen (`window=`, `fullscreen=`,
  `scale=`). Message boxes on Linux break long lines at a space (SDL's own don't wrap).
- The picker's Obsidian Edition buttons hand the start to the mod's Loader (`dsloader play
  --recompiled <this program>`): started alone the mod has only its files, with the kits, the
  rules, the shadows, the dust, the outfits on the map and the middle button's scrolling off, all
  the Loader's to switch on (`DS_NO_LOADER=1` keeps the old way). The window's title names the
  game, with "(Obsidian Edition)" for the mod's (#20).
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
  click closing it at once. The sequel's LOAD SAVED GAME window with 374's page buttons crashed the
  program at first (no function at 48396 from its page_buttons, then a stack overflow: a popped way
  back that no convergence run reached); the mod's pull request 377 returns with plain RETs, and
  `converge_mod.sh`'s Ravager runs now open the window, turn its pages and close it
  (`entries/ds2o-7c659eb7`, #26).
- Lifted against the mod's helpers of 29 November, both games, each converged again (#19:
  `entries/ds1o-1d0ee614`, `entries/ds2o-2c2446d1`; #22, after the mod's pull request 368:
  `entries/ds1o-5bed4834`, `entries/ds2o-f81f7893`).
- Shattered Lands with the mod from the slave pens' grate into the sewers, as far as the Tari
  warren, side by side with DOSBox (the mod's play test): the helper routines reached only with the
  Loader attached are added to `entries/ds1o-5bed4834` (#27).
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
  The same in Shattered Lands with the mod: DSCLOG moves a third segment (3A8h, the spells' ground
  pictures) that the image builder did not know, so 109 overlay words kept the old copy's place;
  every `SEL_` name in the helper's source is now read, and Whirlwind hits, sweeps and draws its
  funnel (#19).
- The creation screen's small figure never took the class's outfit: the mod's Loader writes it
  into the game's paged memory, an XMS block it finds by looking through the guest's memory past
  1 MB, and each block here was an allocation of its own, out of its sight. The guest's memory and
  a 16 MB pool are now one allocation, and the XMS driver cuts its blocks from the pool (#20).
- Going down the slave pens' grate into the sewers hung on PLEASE WAIT, with the mod or without:
  leaving a region, the game plays a party figure's animation to its last frame, and with the
  animation's pointer null it walks the interrupt table for a frame whose third byte (a vector's
  segment's low byte) has bit 1 set. Under DOS one soon has; the program's unused vectors all named
  F000, so the walk never ended. Vectors 20h and up now name their stubs as F002:FDE0+V, the same
  bytes; the first 32 keep F000, which the Loader looks for to find the guest's memory (#27).
- Many colours were one shade below DOSBox's (64 for its 65, 165 for its 166): the DAC's 6-bit
  values went to 8 bits as `v * 255 / 63`. Now `v << 2 | v >> 4`, DOSBox's own conversion, and a
  picture of the same scene matches DOSBox's pixel for pixel but for what moves (#30).
- Shattered Lands with the mod quit with "Stack overflow!" at the cahulaks' tangle in a fight: the
  helper's REC_FRAME pops its caller's return address and comes back by `jmp dx`, which was lifted as
  a dispatch to an address no function starts at, CS:IP left as the last callee had them, so the
  caller took it for a return elsewhere. A helper's jump through a register now sets CS:IP to its
  target first, as a `ret` would leave them (`tools/lift.py`; the lists of the helper it was found
  on: `entries/ds1o-c195dd63`) (#31).
- Windows: files opened in binary mode, a temp file where tmpfile() fails, the mouse not scaled
  twice.

**Tooling**
- `tools/build_all.sh`, `tools/entries.sh` (the converged entry lists kept per build and per
  helper release), `tools/converge_mod.sh`, `tools/package_windows.sh`, a regression suite
  (`tests/run.py`, fifteen cases, the mod's included) and a GitHub workflow for it.
