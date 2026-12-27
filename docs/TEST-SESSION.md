# A test session on Windows

What to try, in an order that finds the most with the least time, and what
to send back when something is off.

## Setting up

1. Unzip `darksun-recompiled-windows-x64.zip` into the mod's folder (the
   one with *Start Obsidian Edition.bat*) or next to it. The zip holds
   `dsun.exe`, `SDL2.dll`, a `builder` folder and, from 0.3.0, the mod in
   `obsidian-edition`; keep them together. It
   carries none of the games: the first start of each one builds it from
   your own copy (click **Build it**; a few minutes, once), into a `build`
   folder beside `dsun.exe`.
2. Start the mod once with *Start Obsidian Edition.bat*. The Loader's window
   should say the game runs as Dark Sun Recompiled, not DOSBox. If it says
   DOSBox, check two things before anything else: **What runs the game**, first on
   the Options tab (a DOSBox chosen there wins over the program), and whether the
   Loader was once told `--dosbox` (it then looks for no program). In a command
   prompt in the mod's folder, `py -3-64 -m dsloader launch --recompiled <path to dsun.exe>`
   names the program and undoes `--dosbox`.
3. For the plain game, double-click `dsun.exe`: its picker always has four
   buttons, the two games with the Obsidian Edition (marked OBSIDIAN EDITION,
   which start them through the mod's Loader) and the same two games as GOG
   ships them, and, when both games are found, the party transfer under
   *Transfer a party* (*Obsidian Loader* and *SSI transfer* with the mod). A
   game it hasn't found says *Not found yet*.

## The mouse, first

- Move the pointer to each corner of the game window. The game's own
  pointer should reach each corner, at the mouse, and only one arrow should show. Over the title
  bar and any black bars the Windows pointer shows instead, and nothing in the game stays lit.
- Resize the window (drag a corner outside the picture), then try the corners again. Drag the title bar, then, without the mod, try Alt and a drag in the middle (with it a click with Alt held is the game's). Press F11
  for full screen, try again, F11 back.
- Click the main menu's START GAME; right-click a figure on the map (the
  look pointer appears).

If the pointer is off: say whether it is offset, limited to part of the
window, or jumping, at which window size, and whether F11 changes it. A
run with `set DS_TRACE_MOUSE=1` before starting `dsun.exe` puts a line per
mouse event in `dsun.log` (beside `dsun.exe`); that log settles it.

## Then, in this order

1. **Intro and menu.** Escape through the intro. The menu's music plays.
2. **Create a character.** Press the roster's NEW: the mod's creation screen opens, with SUM. Roll
   the die a few times, note the scores and press STORE; roll again, then RECALL: the stored scores
   come back. The dice log shows each roll. Click the class off and another on, and open KITS. In
   the wide view, press each of the board's SPELLS, PSIONICS and WEAPONS that is shown, before DONE:
   each opens the game's own pick window. Then press DONE and pick what is left (weapon specialties,
   if WEAPONS was not used).
3. **Start the game.** After the announcer's box (click it away) the
   scripted bout plays, then the party stands at the gate, all four,
   dressed, with shadows.
4. **Walk south** into the arena. The first real fight starts after the
   Monster Trainer's lines. In the fight: Tab chooses an enemy (red ring),
   Enter attacks it; right-click a monster for the Look box; L opens the
   combat log. Watch the Loader's dice log fill.
5. **Screens.** V, I, U, E and M (the overhead map: the mod's key for it, as it drops O), and Escape out of each; the inventory's
   THAC0 per weapon; the Effects screen's kit lines.
6. **Save and load.** F3, SAVE, a row, a name, SAVE: the game saves
   and exits (that is the game's EXIT menu). Start again, LOAD SAVED GAME,
   PgDn and PgUp between the pages, load the save.
7. **After the fight**, into the pens: talk to people, the Trustee, a shop. Celgor, if he won the
   opening show, is in a pen of his own in the middle column; after his death in the show, or in a
   game started before Obsidian Edition 2.21.5, that pen is empty.
8. **The wide view.** The mouse wheel zooms the map in and out; a left click on the map outside
   the original view walks the party there; a talk's replies light under the pointer; an item
   opened in the inventory shows on its parchment; each member's classes and kits show under the
   inventory's message bar, and the inventory shows Born, the birthday, with the year under it.
9. **The calendar** (Obsidian Edition 2.21.6 or later). Click the date in the combat log: the game pauses and the Merchants' Calendar
   opens at today's month. Left and Right turn the months, Home goes back to today, and Escape
   (or Done) closes it and play goes on.
10. **The mod's game menu and its pages** (Obsidian Edition 3.0.0). Press Escape on the map: the menu opens with a name beside each
    button. Open Journal (the mouse wheel moves through the list), World map, Keys and Calendar in turn. A button lights up under the
    pointer and sinks while the mouse is held on it, and Escape closes each page. On the world map click a place the party has been
    to, then TRAVEL: the party arrives there with the hours gone by on the calendar.

## When something goes wrong

- **A crash or "Stack overflow!"**: the screen stops with a text message
  until a key is pressed. Send `dsun.log` and, when the Loader ran the
  game, the newest zip in the mod's `crash-logs` folder. Say what you
  clicked last.
- **A freeze**: wait ten seconds (a slow scene is not a freeze), then
  send the log and a screenshot, and the newest `freeze-...zip` in the mod's `crash-logs` folder
  when the Loader wrote one.
- **Wrong picture or sound**: a screenshot and the log.
- **The game says a file is missing**: the log's first lines name the
  folders it used.

The log is overwritten on every start (the one before is kept as `dsun-previous.log`), so copy
it before starting twice.
