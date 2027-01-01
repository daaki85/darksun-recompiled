# Making a release

What a release of Dark Sun Recompiled is, and the steps that turn a build into something others can
run and report on. First the maintainer works through [Before tagging](#before-tagging); then, once
the release is [tagged](#tagging), the workflow builds the packages, checks them and publishes the
release.

## What is shipped

- `darksun-recompiled-windows-x64.zip` (`tools/package_release.sh`; the GitHub workflow builds it
  on each pull request and each push to `main`, except a change to documents alone: [The checks](#the-checks)): `dsun.exe` with no game linked in, `SDL2.dll`, `builder/` (the player-side
  builder, `tools/build_game.py` and the tools it runs, the entry-point lists in `entries/`, and
  GCC (the workflow's gcc-pack job, `tools/pack_gcc.sh`), TinyCC, NASM, innoextract and a Python 3,
  with their licenses and where their source is), `obsidian-edition/` (the mod, a separate program under
  another license, `tools/fetch_mod.sh`), the licenses of what is linked in
  (SDL2, Nuked OPL3, stb_vorbis, Spleen, mt32emu), `README.md`, `PLAYING.md`,
  `recomplauncher.json`.
- `darksun-recompiled-linux-x64.tar.gz` and `darksun-recompiled-linux-x64.AppImage`
  (`tools/package_linux.sh`; the same folder packed both ways, the AppImage for RecompLauncher):
  `dsun` with no game linked in, the libraries it needs beside it (SDL2, libstdc++, libgcc_s, found
  through an `$ORIGIN` run path; SDL2 is built from its source, so that it starts without the X11, Wayland
  and sound libraries a desktop may lack), `builder/` (the player-side builder, `tools/build_game.py` and the
  tools it runs, the entry-point lists in `entries/`, and GCC (the workflow's `gcc-pack-linux` job,
  `tools/pack_gcc_linux.sh`), TinyCC, NASM, innoextract and a Python 3 (`tools/setup_builder_tools_linux.sh`), with
  their licenses and where their source is), `obsidian-edition/`, the licenses of what is linked in, `README.md`,
  `PLAYING.md`, `recomplauncher.json`, and the AppImage's `AppRun`, desktop entry and icon.
  The linux-release job targets Ubuntu 22.04, checks the tarball
  and unpacks the AppImage to verify it matches the tarball's folder. The smoke job checks the
  AppImage is type 2, starts both downloads with no system SDL2, GCC or TinyCC (on Ubuntu and in a
  minimal Fedora container) and, with the installers' secret, builds Shattered Lands from both
  downloads in minimal Ubuntu 24.04 and Fedora containers (no system SDL2, Python or GCC either),
  then compares its title screen against the regression reference.
- The tagged source.

Nothing made from a game is shipped (the owner's decision, 29 November 2026): the translated code
and the memory images are SSI's program in another form, so each player's program builds them from
the player's GOG copy the first time it starts each game (docs/DESIGN.md, "Built on the player's
machine"). `package_release.sh` refuses to pack an image, a module, generated C or a game file, and
`tools/check_release.py` then reads the finished zip and refuses it if it holds any of those, lifted code under
any name, or a `dsun.exe` built with games in it (its `DSUN_BUILTIN_GAMES=` marker must say none; CI runs
the check, and its self-test, before the zip is uploaded).
`tools/package_windows.sh`, which builds the games in, is for private test builds only. It is also the only package with `docs/START-HERE.txt`.

## Before tagging

1. `python3 tests/run.py` passes alone (not beside a compile: the cases are timed; `-j 4` runs four
   at a time, as CI does, on a machine with four cores or more). Every case plays in its own copy of
   the game folders, so your own saves and rosters in `game/` stay as they were (needs Python 3.11
   or later and Pillow: [BUILDING.md](BUILDING.md)).
2. The entry-point lists for every mod release the zip is meant for are in `entries/`
   (`tools/build_mod.sh`, `tools/converge_mod.sh`, `tools/entries.sh save build/ds1o`, the lists
   committed, with the `carry.txt` that `save` writes; CI's `entries_carry.py check` fails without
   it): the player's builder takes them from there, and carries every release's lists onto a
   helper it has none for.
   Set `commit=` in `packaging/obsidian-edition.txt` to the mod's released commit (its tag's): the
   release carries the mod at that commit, and the package fails when its helpers have no lists.
   The mod there must have its new number (`__version__` in its `dsloader/__init__.py`). The program compares it with
   a player's own copy: with the last release's number, it would start the old copy and not ask.
   `packaging/version.txt` has this release's number (a unit test compares it with the newest page in `docs/releases`, and
   `publish` with the tag). The program and the mod's Loader hold it against GitHub's latest release to tell players that a
   newer version is out: with an old number in it, a new release tells its players to get itself.
3. The release zip rebuilt after the last change (`tools/package_release.sh`, or the workflow's
   artifact), unzipped into an empty folder and run once under Wine or Windows: each game built
   from a GOG folder on its first start (the window, the pointer at three sizes, a game started).
   CI's windows jobs do the building and starting for all four games from the zip itself
   (`tools/bench_title.sh` for Shattered Lands, `tools/release_smoke.sh` for the sequel and both
   games with the mod); the window and the pointer still want a person.
   Then run the **windows-loader-play** workflow (Actions, Run workflow) on that build run and the
   mod commit the release is for: it plays each game through the Loader on a Windows runner and fails
   when the wide inventory never read the Loader's party file (it caught exactly that in 0.2.3). Its
   pictures are encrypted to `tests/windows_play/shots-key.pem`; the owner's project holds the key.
   Other scenarios (`tests/windows_play/*.env`: pointer, fights, combat log, relaunch) can be named in
   its `scenarios` input.
4. A player who unzips the new release over the old one keeps the games built before. If the translated
   code changed since the last tag in a way this program needs (`git diff <last tag> --
   tools/lift.py tools/build_image.py tools/find_funcs.py tools/lift_drivers.py patches runtime/module_fast.h`),
   `DS_BUILD_CODE` in `runtime/build.c` and `CODE` in `tools/build_game.py` go up by one, and each
   game is built again once. The same for a fault put right in the lifter.
5. docs/STATUS.md names this release, and says what was played through and what was not.
6. CHANGELOG.md has the release's section, with an entry for every user-visible pull request merged
   since the last tag (`git log --first-parent <last tag>..main`), none of them left under an older
   release's heading.
7. README.md's "What's new" section names this release.
8. The release's notes, `docs/releases/v<number>-alpha.md`, are merged, and link to the guides at the release's tag, not at
   `main`.

## Tagging

```sh
git tag -a vX.Y.Z-alpha -m "Dark Sun Recompiled X.Y.Z alpha"
git push origin vX.Y.Z-alpha
```

or, where a tag can't be pushed (a cloud session), start the workflow by hand on `main` with the tag
as its `release_tag` (`gh api repos/daaki85/darksun-recompiled/actions/workflows/build.yml/dispatches
-f ref=main -f inputs[release_tag]=vX.Y.Z-alpha`): the release then makes the tag on that commit.

After every job that tests has passed (`linux` with the regression suite, `windows`,
`linux-release-smoke` and `linux-release-mod`), the workflow's `publish` job publishes the Windows zip, the Linux tarball and
the AppImage from the tagged commit, with `docs/releases/<tag>.md` as the release text: merge that file
before tagging, or the job stops. It then tells Decomp Buddy, which lists the project from
`.decompbuddy.json` (keep its description and status in step with the README's).

If one of those jobs fails, nothing is published and no tag is made by the run. Find the cause first. A
case that failed by chance can be run again on its own (the run's page, Re-run failed jobs): `publish`
follows when it passes. A release that is put right needs a new run on the commit with the fix.

The number always has three parts, as in `v0.3.4-alpha`. The check for a new version ([`tools/release_check.py`](../tools/release_check.py))
and `publish` don't take a shorter one. Once the alphas are over the tag is `vX.Y.Z`.

The README.md and PLAYING.md in a release's downloads show the pictures and link the pages of its tag, so a later change on `main` doesn't
reach an old download (`DOCS_TAG`, `tools/stage_release_docs.sh`). Other builds link to `main`.

An alpha uses the tag `vX.Y.Z-alpha` and is published as a full release marked latest so it appears
on the repository page. The title and release text identify it as an alpha. The text names the
mod release it was made for and states its known issues plainly.

## The checks

The `build` workflow (`.github/workflows/build.yml`) runs two sizes of checks:

- **The smaller set**, on each pull request and each push to `main`: the Linux build, the unit
  tests (`tests/unit`, `tests/wide_units.sh`, `tests/dos_units.sh`, `tests/cd_units.sh`,
  `tests/sound_units.sh`, `tests/ravager_wide.sh`), the whole regression suite,
  the fountain ambush replayed to check the free memory at Ester's Curse (`tests/curse_memory.py`), each game left by its own
  menu with its window kept (`tests/quit_window.py`), the timed Shattered Lands walk
  (`tools/bench_wide.py`), the program with no game built in building Shattered Lands' module, the Linux
  release's starts (Ubuntu and Fedora) and builds of Shattered Lands with its bundled tools, both games
  with the Obsidian Edition built from the Linux tarball and played to their first scenes
  (`tools/linux_release_mod.sh`), the
  Windows zip with its Defender scan, and on Windows the
  packaged picker finding the mod (`tests/release_mod_search.py`), the
  first starts of Shattered Lands (GCC) and of both games with the Obsidian Edition, and the mod the
  release carries started as RecompLauncher starts it (`tests/bundled_mod_start.py`).
- **The full set**, every night (03:23 UTC), on a release, on a run started by hand, and on a pull
  request labeled `full checks`: the smaller set, and the Linux and Windows speed measurements,
  Shattered Lands built with TinyCC on Windows, and Wake of the Ravager's and the transfer utility's
  Windows first starts.
- **Wake of the Ravager's wide map measured on Windows** (`tools/bench_ravager_wide.py`, in town
  and in a fight, stock and wide, a lower rim rate with `DS_RAV_RIM_HZ=20`, zoom 2 and 5): only on a
  pull request labeled `ravager wide bench`, or a run started by hand with no release tag.

A change to Markdown files or `docs/` alone starts no run of `build.yml`. It starts `docs.yml`
instead, which checks the documents' links in the checkout and as the release lays them out
(`tools/check_doc_links.py`). A new push to a pull request, or to
`main`, cancels the run it replaces. A release run (`release_tag`, or a pushed tag) first cancels
the workflow's other runs, so it gets the runners to itself, and starts them again when it is done.

The Linux checks run on several machines at once. `linux-build` makes the program with every game built in and hands it
on. Six `linux-tests` machines test it: three share the regression suite, one has the unit tests, one the Curse replay
and the window tests, and one the speed measurements. `linux-module` checks the program with no game in it, which needs
no build. The `linux` job adds them up: it passes only when all of them did, and when every case of the suite ran in exactly one
part (`tests/run.py --part`, `--counts` and `--total`). On Windows the picker and the Defender scan have a machine of their own.

The suite runs four cases side by side (`tests/run.py -j 4`, each in its own copy of the game
folders, as one at a time does too): the cases run in real time, so one after another they take about 48 minutes. `linux-build`
keeps a compiler cache (ccache) between runs, so a run compiles again only what changed. That cache, and the build handed to
the test machines (`tools/ci_bundle.sh`), are made from the games, so GitHub keeps each as one file encrypted with the
installers' secret, which a run without the secret can't open. Of the private repository, a machine downloads the installers' two
folders alone.

## Numbering

`0.Y.Z` while the games are not played through on it; `1.0.0` when both games have been finished
on the program by someone other than its scripts.
