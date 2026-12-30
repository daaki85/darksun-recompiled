# The pointer tests

Tools for finding faults in the mouse pointer: the game point a window pixel gives, the arrow we draw in the
wide view, and what each leaves behind. Each tool is off unless its environment setting is given, and none of
them changes what the game is told or shown (`runtime/pointer_test.h`).

## A run from start to report

On Linux, with the program built from source ([BUILDING.md](BUILDING.md)) and Shattered Lands in `game/ds1`. The scripts need Pillow and
NumPy, and Xvfb if no display is up (`sudo apt install python3-pil python3-numpy xvfb`).

**`--out` names a folder that the runner first deletes, with everything in it.** Always give it a new folder of its own, as below. Never name
a game's folder, a folder with saves or an older run you want to keep.

```sh
work=$(mktemp -d) || exit 1
python3 tests/pointer_run.py --game ds1 --menu --grid 3,3 --out "$work/run"
python3 tests/pointer_check.py "$work/run" --case sl-menu --game ds1 --csv "$work/rows.csv"
python3 tests/pointer_table.py "$work/rows.csv"
```

The first command plays the game to its title menu and moves the pointer over nine points of the window. The second checks each shot and
prints how many fail. With `--csv` it also writes a row for each shot, at the end of the file if there is one, so use a new
file for each report. The third prints the failing rows as a table.

`tests/pointer_suite.py --out FOLDER` plays all the cases. It deletes each case's folder in FOLDER as it runs it, so the same warning holds.

## In the program

- `DS_POINTER_TRACE=FILE`: a CSV line for each mouse event the window takes (its window pixel before
  game_event, the logical point and the logical size then, which conversion answered,
  the game point handed over, the driver's ranged point, a move dropped) and for each picture shown (where the
  game says it drew its arrow and the mouse point it drew it for, the mode word, our arrow's tip and scale on
  the canvas and in the window, the zoom, the kind of view, how often the busy map was missed).
  Each line ends with the game's own mouse cells (`game_events`: whether its handler queues events;
  `game_item_x`, `game_item_y`, `game_pointer_mode`: an item drawn with the pointer and its mode, 0 the plain
  arrow, 2 an item, 3 a drag; Shattered Lands DS:3CF3h, A167h, A169h, A185h, Wake DS:33D9h, A13Dh, A13Fh, A15Bh).
- `--window` and `winresize` use the outer size. The runner subtracts the 28-pixel title bar,
  two 5-pixel side grips and the 5-pixel bottom grip for `DS_WINDOW`. Window steps still use
  raw pixels. The JSON and trace record the rectangle passed to SDL, including letterboxing.
  Right and bottom are exclusive. Full screen has no frame. Outside the picture expect
  `system_cursor=1` and `ours_drawn=0` in wide mode.
- The window steps of `--input`, in window pixels (`-1` is the far edge): `winmove=X,Y` warps the system pointer
  (`SDL_WarpMouseInWindow`, so the motion comes back through the window system and SDL as a hand's),
  `winclick`, `winrclick`, `winmclick`, `windouble`, `winpress=X,Y,B` and `winrelease=X,Y,B` post the
  buttons as SDL events at window pixels, `winmdrag=X1,Y1,X2,Y2` holds the middle button across,
  `winsweep=X1,Y1,X2,Y2` moves fast with no button, `winwheel=N`, `winresize=W,H`, `winfull=0|1`, and
  `winshot=LABEL` asks for a shot alone.
- `DS_WINDOW_SHOTS=DIR`: after each window step (`DS_SHOT_SETTLE` seconds later, default 0.3), the window read
  back as the player sees it (bars too), the composed picture (the 1920x1080 canvas, or the 4:3 picture), and a
  JSON record of what the program knew then, with the arrow's shape and the shapes the game drew marked.
- `DS_POINTER_SELFTEST=1`: the program escapes the intro and moves the system pointer itself through a 5 x 5
  grid of its window at each window size that fits the screen and then full screen, with the trace and the
  shots on (`DS_POINTER_SELFTEST_DIR`, default `pointer-selftest`). The grid starts
  `DS_POINTER_SELFTEST_AT` seconds after the program's start (default 40). `tests/pointer_selftest.bat` runs it on
  Windows and zips the result, for each display scaling.

## The scripts

- `tests/pointer_run.py --out FOLDER`: one run in a real window (an X display; Xvfb is started when none is up), in its own
  copy of the game's folder, optionally with a save of the mod's `playtest/saves` loaded, the creation board, or
  the title menu, then the window steps (`--steps`, `--grid NX,NY`).
- `tests/pointer_check.py RUN`: finds every copy of the arrow shapes in each shot (by their pattern, at each
  scale an arrow is drawn at there), and checks the arrow's tip against the hand, the number of arrows, the game
  point against the pixel under the hand for the conversion that answered, a point moved with no move of the
  hand, an event scaled for another picture, and what a sweep left behind (a "before" and a "return" shot at the
  same resting point, less what changed by itself between two settled shots with the hand still, such as the
  glowing item icons). With `--csv FILE`, one row per shot, added to the end of FILE.
- `tests/pointer_suite.py`: the cases (the creation board, the wide inventory, the map at each zoom and the map
  around the view, in both games at several window sizes; quick sweeps; the first click after a screen change),
  run side by side, checked.
- `tests/pointer_table.py ROWS`: the failing rows grouped by area, conversion and cause, as Markdown.

The games come only from the owner's own copies (`game/ds1`, `game/ds2`); the shots are the game's pictures and
stay on the machine that made them.

### Ravager on the Windows desktop

Run `windows-loader-play` with `scenarios` set to `rav-pointer-jump` and
`build_run` set to the PR's Windows build. After the Loader playback, the
desktop check starts the game three times with the same save. It moves the
hand across the map, sends the right click directly to the game, waits at
least 15 seconds after the shape changes, then moves back. Each of the five
named pictures must show one pointer at the hand. A missed mode change fails
the check. Only the results go to the job summary. The separate `pointer`
scenario checks Shattered Lands at the window sizes that fit the desktop.
