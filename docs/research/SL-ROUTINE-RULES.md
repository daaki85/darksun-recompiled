# Shattered Lands routines proven by a matching compile

*Recorded 21 December 2026, from ElWardoLoco's Preserver Decomp (the oracle package of that day).*

ElWardoLoco, who makes the Preserver Engine, also runs the Preserver Decomp. It writes C or assembly for
one routine of the game at a time, then builds it with the game's own tools (Borland C++ 3.1, Turbo
Assembler 2.0 to 4.0) and compares the result with `DSUN.EXE`, with the relocated bytes masked. A routine
is **matched** when every other byte is the same. Its rule is then known from the code itself, not from
watching the game. This page gives those rules in our own words, so they can be used to check what the
program does.

His terms, which this page keeps: the matched source stays in the owner's private repository; here go
only each routine's rule in plain words, its match status and its test cases, with credit both ways. Any
mistake in a rule should be reported to him by an issue or a comment, because his tables are the master
copy.

How to read the tables:

- The **place** is the routine's start in Ghidra's segments (the image starting at segment 1000h), then
  its offset in GOG 1.10's `DSUN.EXE` (611,408 bytes) and its length in bytes.
- **C** means the routine was matched from C (`bcc -3 -O1 -Y` for most). **asm** means it was hand-written
  assembly and was matched as an assembly transcription: that proves its bytes and its rule, but it is
  not a decompilation.
- Wake of the Ravager has 14 of these routines unchanged; they are listed at the end.

On 21 December his table held 182 matched routines: 127 of Shattered Lands' from C, 41 from assembly,
and Wake's 14. The rules below are the ones that bear on what this program has to get right: time,
the screen, input, drawing order, scripts and sound.

## Time

| Routine | Place | How | Rule |
|---|---|---|---|
| The timer tick | 2DF3:29E8, 25D18h, 52h | C | Runs on every tick of the 96 Hz timer. It sets the "tick seen" flag (DS:1F7E) and adds one to the 32-bit tick count (DS:11D6). On every 8th count it raises DS:1194. On every 64th count it adds one to the game clock (far 4781:035B), but only when all of these hold: the gate DS:11B8 is 1, the fight word 477E:0019 is 0 and the mode word DS:0BC9 is not 2 (a text panel). It does nothing else. |
| A turn's timed call | 2A0A:32BF, 2275Fh, 30h | C | Once a turn: when 24 or more ticks have passed since the last mark, it makes the call 3BF5:000E and sets the mark to the count *now*. It never catches up: a turn that is 48 ticks late still makes one call, and a late turn pushes every later call later. |
| The counter it drives | 3BF5:000E, 3135Eh, 41h | C | Adds one to a 32-bit counter (DS:9EA2). When the counter ANDed with a mask (DS:3CCA) is 0 and a pointer (DS:A1A9) is set, it calls 3BF9:171B. No loop, no wait. |
| Points back with time | 2A0A:3345, 227E5h, 14Dh | C | When the game clock is more than 300 past its last mark (DS:1654): for each of the four party slots that holds a member, it adds (clock − mark) ÷ 300 to the word at +2 of the member's record, capped at a maximum in the creature's record. A member whose byte +24h is 20 or more also gets it on the word at +0, capped likewise (which points these are is not named in the decomp's rule). The mark then becomes the clock, so the remainder is lost. |
| A 60-step clock advance | ovl_04e0 e07, 57414h, 262h | C | Adds 60 to the game clock unless DS:055A is set; if it is, it clears it and skips that one step. Then it resets party slots of kind 2 with two random draws each. |
| Clock step by n | ovl_05a8 e11, 78AC2h, 1Ah | C | Adds n × 60 to the game clock. The product is a 16-bit int, so it wraps when n is beyond ±546. Test cases: 12 in the decomp's `clock_add60.csv`. |
| Random numbers | 1000:0822, 5C22h, 26h | C | Borland's own `rand`: seed = seed × 015A4E35h + 1, returning bits 16 to 30 of the seed. `srand(n)` sets the seed to n. |

## The screen flip and the retrace

| Routine | Place | How | Rule |
|---|---|---|---|
| Flip | 1980:5814, 14414h, 57h | asm | Asked for the page it already shows, it returns at once: no flip, no wait. Otherwise it toggles the page, sets the CRTC start address (register 0Ch) to 0000h or 4000h and waits for the next retrace. With −1 it always toggles and waits, and also swaps the two segments it draws to (A000h and A400h). |
| Wait for the next retrace | 1980:2A74, 11674h, 18h | asm | Reads the input status port (the BIOS CRTC port + 6). It waits while bit 3 is set, then until it is set, so it returns at the start of the next vertical retrace: at most one frame. |
| Wait for a retrace | 1980:2A61, 11661h, 13h | asm | Waits until bit 3 is set: during a retrace it returns at once. |

None of the redraw routines matched in segment 38D1 waits; the only waits on the walk and fight paths
found so far are the flip's.

## Input and the event queue

The keyboard and the mouse post records into one ring buffer, and the game reads them from it.

| Routine | Place | How | Rule |
|---|---|---|---|
| Keyboard handler (INT 9) | 4015:00AF, 355FFh, ACh | asm | Calls the old INT 9 handler first. If key posting is off (DS:3CEF), it takes nothing. Otherwise, when the shift state has changed, it posts one record for that, then posts one record for each key waiting in the BIOS buffer and removes the key from the buffer. A key the queue refuses (no room) is lost. It reads no clock. |
| Keyboard install | 4015:0012, 35562h, 5Dh | asm | Installs the handler once (flag DS:3CEE) and records the shift state. |
| Mouse handler | 402F:004D, 3573Dh, 4Bh | asm | Called by the mouse driver. If mouse posting is on (DS:3CF3), it posts one record with x, y and the event mask. The buttons word is never stored in it. |
| Mouse install | 402F:0000, 356F0h, 3Ah | asm | Fails with error 804h when there is no mouse driver; otherwise it sets the handler for every event and marks the mouse installed. |
| Post a record | 3FC2:023A, 3525Ah, B4h | asm | With interrupts off, copies a record (its own length in its header) into the ring, in two pieces when it wraps. When the free space is smaller than the record, it writes nothing and fails with 801h. |
| Read a record | 3FC2:038C, 353ACh, 9Dh | asm | Returns 0 on an empty queue and writes nothing. Otherwise it copies the record out and returns its kind. It always copies at least 5 bytes, even from a shorter record, and it never checks that the record fits the caller's buffer. It never waits. |
| Wrap an index | 3FC2:0518, 35538h, 1Eh | asm | a + b, less the capacity once when the sum reaches it. |
| The game's event read | 3531:0965, 2B075h, 259h | C | Reads records in a loop, handling or dropping each, and returns at the first one it hands on; on an empty queue it marks its result kind 3 and returns at once. It never waits. If the queue is not open, it loops forever. |

## Drawing order

| Routine | Place | How | Rule |
|---|---|---|---|
| Sorted insert | 2559:0004, 1A994h, 76h | asm | Inserts an 8-byte key into the draw list at the place a binary search gives, moving the later records up. |
| The search | 2559:00F0, 1AA80h, 64h | asm | Compares word +2, then word +0 (unsigned), then the signed byte +4. When a key equals a record on all of these, it returns the place it is probing at that moment. So among equal keys a new one is not put first or last: its place depends on how many records the list holds, not on when it arrived (with n equal records, it lands at (n − 1) ÷ 2). |

The decomp's report on these gives test cases for the tie.

## Scripts

| Routine | Place | How | Rule |
|---|---|---|---|
| Opcode 7Fh | 143D:249B, 0BC6Bh, 29h | C | Subtracts its second operand from the variable named by its first as a **32-bit** value, whatever the variable's size: a byte or word variable's neighbours are written too. |
| Opcode 7Eh | 143D:2472, 0BC42h, 29h | C | The same, adding. |
| Opcode 16h | 143D:0F83, 0A753h, 12h | C | Evaluates the value before it reads which variable to store it in. |
| Opcode 0Ch | 143D:24C4 | C | Evaluates its argument as a long and passes it on. |
| Reading operands | 143D:3DAA, 0D57Ah, 5Eh | C | Evaluates the operands in order. Each operand's target is the last variable the evaluator read for it, and the first one's is taken before the second is evaluated. |

## Character creation

| Routine | Place | How | Rule |
|---|---|---|---|
| Psionic powers | ovl_0540 e02, 66CF1h, 106h | C | A psionicist's powers come from a table row chosen by their psionicist level; anyone else's from the row of the last discipline box ticked. Only the first psionicist class slot is read. |
| A preserver's spells | ovl_0540 e03, 66DF7h, 21Fh | C | When the preserver level has changed, the preserver's spells are cleared and then granted by level from constants in the code: level 3 gets level 2's and level 1's too. A priest's spells are granted from a per-spell class mask. Nothing else in creation grants spells. |
| Learning a power | ovl_04f8 e06, 5D075h, 98h | C | Only for a power not yet known; it counts the power in a five-bit count that wraps. Slots 4 and above never learn. |

## Sound

| Routine | Place | How | Rule |
|---|---|---|---|
| Play a sample | 4172:04F1, 37011h, 82h | C | Plays nothing in the mode words 2 and 5, or with one driver kind. For one sound card kind, a sample can name another sample to play in its place. |
| The priority gate | 4172:0573, 37093h, 479h | C | While a sample is still playing, a new one with a lower priority than it is not played at all; one of equal or higher priority stops the old one first. |
| Level and pan | 454C:02BB, 3AB7Bh, 18Ah | C | Level 1770h means the sample's own level, and pan 1771h its own pan; any other value is scaled (up to 16, times 8) and clamped. The level is sent to the driver only when it changes. There is no repeat flag: a repeated cheer is the caller playing it again. |

## Spells' pictures and the camera

| Routine | Place | How | Rule |
|---|---|---|---|
| A cast's pictures | ovl_0598 e20, 7511Bh, 58Ch | C | Aims at the target's centre. With a target, the line's ends are set crosswise (x1 and y2 get the x, y1 and x2 the y), a quirk of the game. The cast pictures are drawn only in map mode, and only when the caster stands inside the map's 800h × 620h area. |
| Re-centre | 2587:3866, 1E4D6h, DAh | C | Only in a fight: runs once for each change of the figure in focus or of the game clock, not more often. |
| The camera's move | 2587:371D, 1E38Dh, 149h | C | Aims the view at the figure less (A0h, 64h), rounded down to 8 and kept inside the map, and steps the view there one walk step at a time. |

## Wake of the Ravager's twins

The decomp's tools look for each matched Shattered Lands routine inside Wake's `DSUN.EXE` 1.10 and
compile the same C against it. These 14 matched, so each has the Shattered Lands rule above (Wake's
own data addresses differ):

| Wake | Same as Shattered Lands' |
|---|---|
| 28C9:2522, 28C9:252A | the mode word's get and set |
| 28C9:2535, 28C9:250A, 28C9:24EA | the clock gate's three setters (2587:2927, 28FC, 28DC) |
| ovl_0618 at 1515h | clock step by n |
| 3D72:07D9, 0942, 0D83, 0DE5 | the redraws in 38D1 (no waits) |
| 2D40:3E34 | a turn's timed call |
| 4097:0003 | the counter it drives |
| 39D1:071F | the event dispatch 3531:0707 |
| ovl_0660 e25 | Wake's own: a request is found only for ids below 71h |

## Credit

Every rule on this page is ElWardoLoco's work, from the Preserver Decomp (its tools MIT). Thanks to
him for sharing it.
