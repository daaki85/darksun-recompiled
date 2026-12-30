# Translating the games

Dark Sun Recompiled builds each game from the player's own `DSUN.EXE` (see
[PLAYING.md](PLAYING.md#the-first-start-building-the-game)), so a translation can change what that
build takes in. Two things it adds over the original game, in both Shattered Lands and Wake of
the Ravager:

- **Longer text in the program, for nearly every string.** `DSUN_STRINGS.TXT` beside `DSUN.EXE`
  lists the game's strings with their translations. A translation can be longer than the English: the
  build makes room for it. A few strings can't be moved and have to fit the original's length
  ([strings.log](#the-programs-text-dsun_stringstxt) says which, and why).
- **Every letter of the font in the scripts.** The scripts (`GPLDATA.GFF`) store their text seven
  bits a character, which reaches no letter past 127. Here a script string of kind 2 is a byte a
  character, so a translation can use every letter the font has.

The font is the game's own: `RESOURCE.GFF`'s fonts have the Western European letters of code
page 437 at 128 to 168 (Shattered Lands' FONT 100), so for
another alphabet you put its letters in the font and use their codes in the translation. Some words are pictures in
`RESOURCE.GFF`, not text (in Shattered Lands the title menu, buttons such as SAVE, LOAD, EXIT,
ADD, DROP and DONE, the class, discipline and sphere names, and "YOUR PARTY HAS BEEN DEFEATED"):
those are translated by redrawing the pictures.

None of this works in the original game under DOSBox: it has no room for longer strings, and its
script reader turns a kind-2 string's bytes into something else (below).

## The program's text: DSUN_STRINGS.TXT

A plain text file, beside the game's `DSUN.EXE`, one string a line.

### Try one line first

This changes one question of the game and needs no other font.

1. Make the file `DSUN_STRINGS.TXT` beside `DSUN.EXE`. Put this line in it, with a **tab** between the two halves, not spaces:

   ```
   EXIT: SAVE GAME?	QUIT: SAVE GAME?
   ```

2. Start the game with Dark Sun Recompiled. It asks to build the game again: click **Build it**.
3. Open `strings.log` in the game's build folder (`build/ds1` for Shattered Lands). It says that the string was written *in place*. In
   the game, press **F3** on the map: the question now says QUIT: SAVE GAME?. Choose CANCEL to play on.
4. To undo it, delete `DSUN_STRINGS.TXT` and start the game again. It asks to build once more.

### Another alphabet

Here the font has Cyrillic letters at the codes of code page 866, and the file is saved in that code page:

```
# Lines starting with # are notes.
DISPEL EVIL	РАССЕЯТЬ ЗЛО
EXIT GAME?	ВЫЙТИ ИЗ ИГРЫ?
@2E6A	a translation of the string at that offset of the game's data
```

### The rules of the file

- Write the English, then a **tab**, then the translation. Every string of the game that is
  exactly the same as the English is replaced. It has to be the whole string, not part of one. Each string is replaced
  only once, even if its translation is the same as another line's English.
- When the same English stands for two things that need different words, name one of them by `@`
  and the string's offset instead of the English (`@2E6A` above): the offset is hexadecimal, in the
  game's data segment, and `strings.log` gives them.
- The file is **raw bytes**, not Unicode: each byte is the font's code for the letter drawn. Save
  it in the code page the translation's font uses (above: a font with Cyrillic at the codes of
  code page 866, saved as 866). `\t`, `\n`, `\r`, `\\` and `\xHH` (two hex digits) write what a
  line can't hold. A UTF-8 mark at the file's start, which Notepad may write, is passed over.
- The build reads it: the first start builds the game with it, and the program asks to build
  the game again whenever you change, add or delete the file. A translation of the
  sequel's text goes beside the sequel's `DSUN.EXE`.

What became of each line is in `strings.log` in the game's build folder (`build\ds1`, `build\ds2`):

- **in place**: no longer than the English, written where it was;
- **moved**: longer, written to new room after the game's data, with every reference to it
  changed;
- left as it was, and why: the string isn't in the game, or nothing was found that points at it
  (a few of the game's own error messages sit in tables of fixed size), or a reference is
  uncertain. A moved string's old place keeps the English, so a place the build missed shows
  English rather than something broken.

The room for longer strings comes out of the game's free memory, byte for byte: a translation
that makes every one of Shattered Lands' ~700 strings half again as long costs about 5 KB. In December 2026 the game with the mod had
about 200 KB free at the arena's gate ([DESIGN.md](DESIGN.md#the-pipeline)).

## The scripts' text: kind-2 strings

A script string is a kind byte followed by its text: 1 is a name the game fills in, 5 is seven
bits a character packed end to end (all of both games' text), and 2 is a byte a character. The
original game passes kind 2's bytes through a routine that shifts each two bits left; no script
of either game uses the kind. Dark Sun Recompiled takes the shift out, which makes kind 2 plain
8-bit text:

```
02  the text, a byte a character (any value but 03h)  03
```

ending with 03h, at most 299 bytes, like kind 5. A translation tool writes its strings as kind 2
in `GPLDATA.GFF`, and the dialogue shows the letters past 127 and breaks its lines at the right
places.
A `GPLDATA.GFF` with kind-2 strings shows them as garbage in the original game, so it goes with
Dark Sun Recompiled only. (The Obsidian Edition's script tools read kind 2 the same way.)

## For a translation's tool

- The English of the program's strings is in `DSUN.EXE` as it is (`strings DSUN.EXE` lists them).
  `python3 tools/game_strings.py build/ds1 --check`, in a build of the source, gives the room
  there is and lists the strings that couldn't grow.
- A string the program fills in (`%s`, `%d`) keeps its `%` codes in the translation, in the same
  order.
- In the dialogue, 0Dh and 0Ah break a line; every other code is a letter of the font.

## The wide view's own text

The wide view (on by default since the 0.2.0 alpha) draws some words of its own: the item
parchment's row names (Value, Weapon, Hands, Material, Hit, Small / Large, Damage), the character sheet's
labels, the creation parchment's headings, and with the mod the creation board's SPELLS, PSIONICS
and WEAPONS buttons and its "LEARNING SPELL 1 OF 4" and "LEARNING POWER 1 OF 4" plates.
They are in the program's code, in English, and
`DSUN_STRINGS.TXT` does not reach them. The item parchment also finds its rows by the English
words of the game's item box (" handed", "Hit ", the materials), so a translated box can lose
rows there. `DS_WIDE=0` shows the game's own screens, which the file does translate.
