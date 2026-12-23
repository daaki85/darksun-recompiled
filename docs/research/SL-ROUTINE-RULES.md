# Shattered Lands routines proven by a matching compile

*Recorded 21 December 2026 from ElWardoLoco's Preserver Decomp, and brought up to date on 23 December with his package of
22 December.*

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

On 22 December his table held 512 matched routines: 456 of Shattered Lands' from C, 42 from assembly, and Wake's
14 (on 21 December, 182 in all). The rules below are the ones that bear on what this program has to get right,
and the ones that say most about how the game plays. They are the original game's rules: the Obsidian Edition changes some.

A creature's **status** is a number: 1 is Okay, 2 Stunned, 3 Out Cold, 4 Dying, 5 Dead and 8 Gone.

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

## Timed events

| Routine | Place | How | Rule |
|---|---|---|---|
| Queue an event | 3267:020D, 27C7Dh, 13Bh | C | Two lists, kept in order of time; an event goes in behind those due at the same moment. **A full list drops the new event and tells nobody**: the limits in the file are 100 events in the first list and 50 in the second. |
| Run what is due | 3267:0382, 27DF2h, DFh | C | Takes the first event off a list and runs it, for as long as the first one's time has come. It waits for nothing. |
| What an event does | 3267:0461, 27ED1h, 60h | C | Kind 3 takes an area's pictures off the map, 5 looks at a creature's areas again, 6 ends a creature's effects of one kind, 7 ends one effect by its number. Other kinds do nothing. |
| An area's pictures taken away | 3267:051C, 27F8Ch, 234h | C | At most 10 a call, unless all are asked for; if some may be left it queues itself again. It rolls no dice. |

## A blow

| Routine | Place | How | Rule |
|---|---|---|---|
| The dice | ovl_0538 e21, 648C1h, 4Ch; ovl_04e0 e15, 58C52h, 3Dh | C | Each die is rand × sides ÷ 32768 + 1, added up. With fewer than one die nothing is drawn. The second routine also adds a bonus. |
| The attack | ovl_04e0 e16, 5883Ah, 418h | C | Attacks come in halves: doubled by haste, halved by slow, then the odd half goes by the game clock's minute. Each blow draws a d20: 20 hits, 1 misses, otherwise it hits when the number needed less the bonus is at most the roll. **A miss draws one number, a hit one plus its damage dice**; damage is at least 1. The loop ends at the first blow that does damage. A missile is used up whether it hits or not. |
| Damage taken | ovl_04e0 e13, 5859Ah, 1D5h | C | Damage of the hit points + 10 or more gives status 5 (8 from 10,000 damage); damage of the hit points or more gives status 3; both leave 0 hit points. Anyone not at status 1 after it loses the turn; above status 2 nobody aims at them any more. |
| A metal check on a hit | ovl_04e0 e38, 59B58h, 121h | C | For a weapon that is neither metal nor magic: one number is always drawn (1 in 8), and a second only after it (1 in 20), so 1 in 160. |
| Armour class | ovl_04e0 e19, 58DD3h, 1ECh; ovl_05b8 e42, 7C557h, 17Bh | C | The base from the sheet or the worn armour, then the other pieces, the gladiator's 1 for each 5 levels, DEX unless struck from behind, and the effects. |
| A step in a fight | ovl_04e0 e23, 59106h, CEh | C | Takes the direction's cost off the movement left. Below 10, what is left becomes 0 and the turn's moving ends. |
| Experience for a fight | ovl_04e0 e26, 592B2h, 67h; ovl_0568 e12, 6B817h, E9h | C | A fallen enemy's experience is divided by how many party slots are filled, whatever their state; only members of status 2 or less get their share, which is divided again by their number of classes. The total stops at 2,000,000,000. |

## Spells, powers and effects

| Routine | Place | How | Rule |
|---|---|---|---|
| The caster's level | ovl_0500 e11, 5E25Ch, 17Bh | C | The best level among the caster's classes that can cast the spell. For a human with a second class, that class counts only while its level is below the first's. |
| A spell's dice | ovl_0598 e16, 76DA2h, 126h | C | The level counts up to 10 here. |
| A spell's length | ovl_0598 e17, 76CB3h, EFh | C | The level is at least 1 and has no upper limit; the result stops at 32,767. |
| A saving throw | ovl_05b8 e03, 79A71h, 154h | C | None at all when the spell allows none, or for a target of status 3. A 1 fails and a 20 saves; otherwise the roll and its bonuses are held in one unsigned byte against the number needed. |
| Landing on a target | ovl_05b8 e01, 78C19h, 3E1h | C | In order: may it be refused, does something on the target catch it, is the target immune; then the save, the effect, the damage. A save halves the damage or, for some spells, stops all of it, and no effect is given. |
| An effect added | ovl_0598 e05, 763E1h, 61h; ovl_0598 e06, 76442h, 166h | C | At most 192 effects in all: beyond that a new one is dropped. A timed effect gets a kind 7 event; one without a time gets a count of uses. |
| An effect used up | ovl_0598 e11, 76803h, FFh; ovl_05a8 e09, 7897Bh, 59h | C | Each use takes one off the count. **2d4 is rolled every time, for every kind**, and used only for the acid's burn. |
| The turn's start | ovl_05a8 e03, 78223h, 14Bh | C | In order: regeneration of 3, the poison's count, the acid, the aura that protects those near, then the slow healing. |
| Slow healing and bleeding | ovl_05a8 +0x02EE, 783AEh, 71h | C | Only on every 11th of these passes. Hit points above the most fall by one; otherwise a CON of 20 or more brings one back now and then, more often the higher it is. |
| A power kept up | ovl_04f8 e09, 5CD77h, 146h | C | Party members only. Each round the power is cast again and its cost taken; when it can't be paid the power ends. |
| Extra effects of a blow or spell | ovl_05b8 e50, 790D2h, 4Ch; ovl_05b8 e51, 7911Eh, 68h; ovl_05b8 e08, 7AD8Ah, 16h; ovl_05b8 e02, 78FFAh, D8h | C | Kept in a list of six and run from the last to the first once the blow or spell is over. See the slips below for a seventh. |
| Whom an area takes | ovl_0618 e08, 846D0h, 2DAh; ovl_04e0 e37, 59A8Ch, CCh; ovl_04e0 e35, 59759h, 210h; ovl_04e0 e34, 59642h, 117h | C | By the spell's shape: a circle, a strip or a cone, everyone of the sides asked for who is in sight from its middle. Nobody asks whether they are down. A spell with no area takes one at most. |
| The aim | ovl_0618 e07, 84C54h, 26Fh | C | For one target: its side, then the range, then the sight. For a place on the map: the sight, then the range. A Shift key held lets a target of any side be chosen. |
| A direction | ovl_0518 e09, 60898h, 162h | C | 256 steps, 0 up and 64 right, always rounded to the step at or past the true one, never the nearest. |
| Resting | ovl_05e8 e00, 8066Dh, 335h | C | Refused in a fight. A priest of 5th level brings three free cures, one of 7th a fourth. Members of status 1 get all hit points and points back. |

## Walking

| Routine | Place | How | Rule |
|---|---|---|---|
| The straight line | 18BB:0000, 0DFB0h, B9h | C | Steps toward the goal, the direction asked anew at each tile. |
| Round a wall | 18BB:02D2, 0E282h, 2EFh; 18BB:01D5, 0E185h, FDh | C | Two walkers set out from each blocked place, one keeping the wall on each side, a step each in turn; the first to reach a later place on the line wins. It gives up after 500 rounds at one place. |
| The whole plan | 18BB:07F3, 0E7A3h, F8h | C | The straight line, cut back to its last free tile, then the ways round. At most 80 steps and 30 turning places. |
| One figure's walk | 2A0A:0B0F, 1FFAFh, 6CCh | C | Holds 16 steps at most and plans again when they are used. If there is no way it tries once more from where it stands, then stops. |
| The acting figure's step | 2587:1346, 1BFB6h, 40Eh | C | If the tile ahead is taken it plans again, but stands still for that pass even when the new way is free. |
| All other figures | 2A0A:121D, 206BDh, 67Ah | C | Goes on from figure to figure while fewer than 4 ticks have passed, and takes up there at the next pass. So how many figures move in a pass depends on the machine's speed. |
| Is the tile free | 2A0A:11DB, 2067Bh, 42h | C | Asks every tile the figure covers. |

## Things that go off on the map

| Routine | Place | How | Rule |
|---|---|---|---|
| Tiles and boxes | 139D:01D1, 08FA1h, 4Eh | C | The tiles are asked first, and the boxes only when no tile's script ran: one script at most for a landing. |
| A tile | 139D:04E9, 092B9h, D5h | C | The first record with exactly that place. |
| A box | 139D:0630, 09400h, 120h | C | The first box with the place in it, edges included. Nothing marks a box as used. |

## Levels

| Routine | Place | How | Rule |
|---|---|---|---|
| Who goes up | ovl_0628 e14, 87AF6h, 1E9h | C | Slots 0 to 3, status 2 or less. Each class is taken up as long as the experience is enough and its level is below 9. |
| Hit points for a level | ovl_0628 e00, 87250h, 145h | C | Rolled only once the classes' levels add up to more than the hit dice already had; past the class's last rolled level a flat number. A half-giant's are doubled. Divided among the classes, and never lowered. |
| Saves | ovl_0628 e09, 877EBh, 159h | C | The lowest (best) number of each kind among the classes. |
| The number to hit | ovl_0628 e06, 87666h, 5Dh | C | 20 less the best class's progress. |
| Random encounter | ovl_05e8 e07, 80BE4h, 1E2h; ovl_05e8 e08, 80DC6h, 86h | C | Three draws from the region's ten monsters; the one nearest the party's strength stays. The strength is each member's highest level plus one for each further class. |

## Items and the inventory

| Routine | Place | How | Rule |
|---|---|---|---|
| An item moved | 2A0A:20EC, 2158Ch, 2DDh | C | At most 79 things in a list. Like items are never merged here; a taken place refuses the move or, in the lists that allow it, chains the old one behind the new. |
| Two stacks put together | ovl_0578 e21, 6E2B2h, 828h | C | Only by a press with one in hand on another of the same number: the counts are added, and no limit is asked. |
| An item given to a member | ovl_0588 e15, 73C40h, 27Dh | C | With no room for it, the other members are tried in order, then the ground. Whether the member is down isn't asked. |
| May it go there | ovl_0578 e02, 6EF52h, 4F9h | C | Refused in this order: no such character, a thing that can't be carried, a hand kept busy by an effect, the wrong place, a container in a container, the weight, a full list; then the two hands' rules. |
| A worn item's power | ovl_0578 e06, 6F7F7h, C2h; ovl_0578 e07, 6F8B9h, 3Ah | C | Putting it on casts a power of the kind that works by wearing (or a cursed item's) at 6th level. Taking it off ends **every** effect of that power on the wearer, wherever it came from. |
| The leader changed | 2587:2FE0, 1DC50h, 129h | C | Not to a member above status 2. The orders that named the old leader name the new one. |

## Slips the match shows

Faults in the original's own code that this program carries over as they are. The first three were also read in both games'
`DSUN.EXE` and **made to happen in both games** in DOSBox, each set up by editing the game's memory. The Obsidian Edition mends
those three in both games ([its pull request #1419](https://github.com/daaki85/darksun-obsidian-edition/pull/1419), 2026-12-23), so a build with
the mod hasn't them.

| Slip | Place | What happens | Wake of the Ravager |
|---|---|---|---|
| The USE button asks the wrong item | ovl_0640 e01, 8AEE0h | For a power that is neither for wearing nor marked otherwise, the button is meant to be grey on a cursed item. It reads the plus of the item whose **number is this item's type**, not of the item itself. So the button can be wrong either way: grey for a sound item, or live for a cursed one. No item in either game's records has a plus below 0. | Same slip in the Wake code (at 9943Fh). |
| A seventh extra effect never returns | ovl_05b8 e50, 790D2h; ovl_05b8 e08, 7AD8Ah | With six waiting, adding one calls a routine that adds one, for ever, until the stack runs out. It takes seven in one blow or spell, for example an area spell that catches seven wearers of Cloak of Fear. That froze Shattered Lands and closed Wake's DOSBox. | The same in Wake (65591h, which calls itself). |
| A timed effect that never ends | 3267:020D, 27C7Dh | Past 100 timed events the one that would end the effect is dropped, while there is room for 192 effects. | Wake's insert tests the same limits, 100 and 50. |
| One left unasked in an area | ovl_0618 e13, 849AAh | When a creature is taken out of an area's list, the next one slides into its place and is not asked. The landing asks again, so nothing shows. | Not looked at. |
| The place in hand emptied | ovl_0588 e15, 73C40h | When an item has to go on the ground and no object can be made for it (1,250 on the map), the hand is emptied all the same and the item is lost. | Not looked at. |
| The scroll buttons after Home and End | ovl_05c8 e06, 7CC50h | In the text window the lower button is set by the view before the jump. | Not looked at. |

The match also proves faults that the Obsidian Edition already fixes, among them: Bless and Aid measuring from the wrong
square (ovl_05b8 e82), a figure walking to another measuring to the wrong square (2A0A:121D), Extra Hit Points renewing from
another's record (ovl_05a8 e08), the random encounter's count using the next monster's strength (ovl_05e8 e07), an armour
class limit never set (ovl_05b8 e42), and a rest that killed the poisoned after curing them (ovl_05e8 e00).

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
