# A test session on Windows

What to try, in an order that finds the most with the least time, and what
to send back when something is off. The main route is *Shattered Lands* with the Obsidian Edition. Two shorter routes follow it:
[*Wake of the Ravager*](#wake-of-the-ravager) and [the games without the mod](#without-the-mod).

## Setting up

1. **Copy both games' whole folders** somewhere safe, with `cloud_saves` if it is there.
2. Unzip `darksun-recompiled-windows-x64.zip` into a new folder, such as `C:\Games`. The mod comes with it. To test another copy of
   the mod, see [Installing the mod yourself](PLAYING.md#installing-the-mod-yourself).
3. Double-click `dsun.exe`. The picker opens: a window with four game buttons, two under **Obsidian Edition** and two under **Without
   the mod**. A game it hasn't found says *Not found yet*: click it, then **Pick folder**, and choose its folder.
4. Click *Shattered Lands* under **Obsidian Edition**, then **Build it**. The build takes a few minutes. The Loader's window stays open
   beside the game, and its dice log fills as you play.

## The mouse, first

- Move the pointer to each corner of the game window. The game's
  pointer should reach each corner, at the mouse, and only one arrow should show. Over the title
  bar and any black bars the Windows pointer shows instead, and nothing in the game stays lit.
- Resize the window (drag a corner outside the picture), then try the corners again. Drag the title bar. Without the mod, also hold Alt and drag in the
  middle of the picture. Press F11 for full screen, try again, and press F11 to go back.
- Click the main menu's START GAME; right-click a figure on the map (the
  look pointer appears).

If the pointer is off: say whether it is offset, limited to part of the
window, or jumping, at which window size, and whether F11 changes it. A
run with `set DS_TRACE_MOUSE=1` before starting `dsun.exe` puts a line per
mouse event in `dsun.log` (beside `dsun.exe`); that log settles it.

When you are done with the mouse, close the game and start it again from the picker. The next part begins at the intro.

## Shattered Lands with the mod, in this order

1. **Intro and menu.** Escape through the intro. The menu's music plays.
2. **Create a character.** Press the roster's NEW: the mod's creation screen opens, with SUM. Roll
   the die a few times, note the scores and press STORE; roll again, then RECALL: the stored scores
   come back. The dice log shows each roll. Click the class off and another on, and open KITS. In
   the wide view, press each of the board's SPELLS, PSIONICS and WEAPONS that is shown, before DONE:
   each opens the game's pick window. Then press DONE and pick what is left (the weapon specs,
   if WEAPONS was not used).
3. **Start the game.** After the announcer's box (click it away) the
   scripted bout plays, then the party stands at the gate, all four,
   dressed, with shadows.
4. **Walk south** into the arena. The first real fight starts after the
   Monster Trainer's lines. In the fight: Tab chooses an enemy (red ring),
   Enter attacks it; right-click a monster for the Look box; L opens the
   combat log. Watch the Loader's dice log fill. Finish the fight: the games don't save during one.
5. **Screens.** After the fight, press V, I, U, E and M (the area map), and Escape out of each. Look at the inventory's
   THAC0 per weapon and the Effects screen's kit lines. Walk with W, A, S and D, and hold an arrow key.
6. **Save and load.** F3, SAVE, a row, a name, SAVE: the game saves
   and exits (that is the game's EXIT menu). Start again, LOAD SAVED GAME,
   PgDn and PgUp between the pages, load the save.
7. **The pens.** Go on into them: talk to people, the Trustee, a shop. Celgor, if he won the
   opening show, is alone in a pen in the middle column; after his death in the show, or in a
   game started before Obsidian Edition 2.21.5, that pen is empty.
8. **The wide view.** The mouse wheel zooms the map in and out; a left click on the map outside
   the original view walks the party there; a talk's replies light under the pointer; an item
   opened in the inventory shows on its parchment; each member's classes and kits show under the
   inventory's message bar, and the inventory shows Born, the birthday, with the year under it.
9. **The calendar.** Click the date in the combat log: the game pauses and the Merchants' Calendar
   opens at today's month. Left and Right turn the months, Home goes back to today, and Escape
   (or Done) closes it and play goes on.
10. **The mod's game menu and its pages.** Press Escape on the map: the menu opens with a name beside each
    button. Open Journal (the mouse wheel moves through the list), World map, Keys and Calendar in turn, and then with their keys on the map: J, O, K and C. A button lights up under the
    pointer and sinks while the mouse is held on it, and Escape closes each page. On the world map click a place the party has been
    to, then TRAVEL: the party arrives there with the hours gone by on the calendar.

## Wake of the Ravager

Do these with the mod, from the picker's second button. Starting it converts the sequel's saves, so [make the
backup](PLAYING.md#before-you-play) first.

1. **The start.** The first start builds the game and unpacks the CD's files. Then the intro plays.
2. **A party.** On the main menu choose CREATE CHARACTERS and make one, or START GAME with the ready-made party.
3. **Tyr.** Click away the first scene. Walk about the street, scroll the map and zoom it with the mouse wheel. Listen for the music and the speech.
4. **A talk.** Talk to somebody and pick a reply. The faces and the letters should look whole.
5. **A fight.** Tab chooses an enemy, Enter attacks it. L opens the combat log. Finish the fight.
6. **Save and load.** Press F1, save, press F2 and load that save.
7. **Night.** Rest until it is dark, or load a save made at night. The street turns blue, and lights shine around the party.

## Without the mod

For each game, from the buttons under **Without the mod**:

1. Do the mouse part above.
2. Make a character on the game's creation screens, or start with the party it gives you.
3. Walk, talk to somebody, fight, and save and load.
4. For *Wake of the Ravager* use your backup of the game's folder if you have started it with the mod. The game without the mod can't read
   converted saves.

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

Copy the log before you start the program again. [Reporting a problem](PLAYING.md#reporting-a-problem) lists what else helps, and [where the
logs are](PLAYING.md#where-the-logs-are) for each way of starting.
