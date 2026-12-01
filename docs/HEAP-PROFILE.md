# The far heap during play

## What the inventory loop shows

At the slave pens, closing the inventory and reopening the map did not consume any lasting conventional memory in either Shattered Lands build. The same held in Wake of the Ravager after the opening ambush. Its Obsidian Edition build **gained 1,024 bytes** on the first round trip. These paths did not reproduce the out-of-memory report from a 97-minute DOSBox session.

The two proposed first blocks in SL are actually **one allocation**. OEOpenGraph puts its first result into the picture-pool pointer at DS:1F76h. On the pens save its request is 60,000 bytes. The next allocation is 4,608 bytes. In the sequel the equivalent pointer is DS:2652h, and the first request on the after-ambush save is **37,600 bytes**. Both requests go through farcalloc, which can call farmalloc directly. The recorded farmalloc sizes include the guard byte. Moving only calls through the ordinary malloc wrapper would miss this path.

## Measurements on the low-load layout

Linux, fixed DOS clock, private copies of the GOG installations, map visible, before opening inventory. The two fixtures are `pens-after-arena` and `ravager-after-ambush` from the mod playtest kit. The DOSBox and pre-#54 figures below come from #54. The measured column uses its final placement of low overlays (`aecc6c2` with the probes). Helpers are from mod commit `7bb5f968`. These are gross free bytes, including allocator metadata. At these initial checkpoints all spare bytes the profiler counted were in a single DOS block.

| Game | Before #54 | #54, first placement | #54, final placement measured here | DOSBox reference |
| --- | ---: | ---: | ---: | ---: |
| SL | — | — | 86,752 | — |
| SL + OE | 30,464 | 61,952 | 65,040 | 96,960 |
| Ravager | — | — | 114,400 | — |
| Ravager + OE | 45,840 | 76,304 | 82,992 | 69,312 |

[Load the game low, PR #54](https://github.com/daaki85/darksun-recompiled/pull/54)

Each of the first four runs scheduled 500 inventory trips, with 0.65 s between key events. The probe counted completed guest transitions. Elapsed times from process start were about 12 minutes for SL and 11½ minutes for Ravager. In two concurrent runs the host delivered some keys while the game was still switching screens.

| Game | Successful reopenings | farmalloc / farfree | Largest before trip 1 | Trip 2 | Trip 100 | Last | Smallest at any allocator or map probe, including inventory |
| --- | ---: | ---: | ---: | ---: | ---: | ---: | ---: |
| SL | 500 | 83,714 / 83,667 | 86,752 | 86,752 | 86,752 | 86,752 | 86,752 |
| SL + OE | 498 | 83,108 / 83,061 | 65,040 | 65,040 | 65,040 | 65,040 | 65,040 |
| Ravager | 495 | 85,676 / 85,620 | 114,400 | 114,400 | 114,400 | 114,400 | 114,400 |
| Ravager + OE | 500 | 87,207 / 87,149 | 82,992 | 84,016 | 84,016 | 84,016 | 70,704 |

Every intermediate pre-inventory sample matched the plateau after trip 1. The map was open at the end of all four traces. There were no failed nonzero requests, invalid samples, or farrealloc calls. The allocation/free differences include blocks still live while the game was running. None of those differences alone establishes a leak.

Fragmentation was real *between* checkpoints. The free ring reached three pieces in each build. In SL as many as 68,752 spare bytes lay outside the largest piece across the ring and DOS. In the sequel that number reached 42,240. At every settled inventory checkpoint the ring was empty again. Recording only total free memory, only DOS resizes, or only a screenshot at the end would lose this distinction.

## Region changes and encounters

In one continuous plain SL process, the party ripped open the slave-pens grate, descended into the sewers (region 29h to 28h) and answered the Tari toll. A measured inventory loop there completed **184 round trips** with 85,728 bytes at every pre-close checkpoint. From inside the game, F2 loaded the fountain save back in the pens. Dismissing Pehtucl's speech started the fight. Two more measured loops on a party turn completed **252 and 120 round trips**, each at 87,776 bytes. In those three windows farmalloc and farfree counts balanced exactly (24,020, 39,149 and 19,800 calls of each kind). The new region and encounter changed the working set. The observed workload did not accumulate a new hole with each trip.

Ravager's cabinet portal provides a different test. It moves the party from the east wing to Kalaobuta's meeting room and triggers dialogue and combat, all within region 32h. In the mod build, the first pre-close sample in the fight was 84,016 bytes. Subsequent combat samples settled at 90,160. A short replay of each itinerary checked both the region and the game's combat word at the inventory checkpoint. These measurements include loading, dialogue, area transitions, and an active player turn. Repeated inventory visits on one turn do not measure the cost of playing hundreds of combat rounds.

## What a selector trial would have to change

The three Borland entry points in SL are resident offsets 1231h (malloc), 1127h (free) and 138Eh (realloc). Their sequel equivalents are 15A5h, 149Bh and 1702h. SL's 34FA4h guarded allocation and 34F3Ch free are **EXE file offsets**. Subtract the 5400h MZ header for resident offsets 2FBA4h and 2FB3Ch. The equivalents in the sequel are 345BAh and 34552h in its resident image. The wrappers read the heap header at pointer minus four and place or check 77h at the end of the paragraph-rounded block.

The SL picture allocator at file offset 265FDh calls load:0586h. Compaction at 262C3h calls load:060Eh and moves slot pointers through 26224h. The pointer code incorporates the offset's upper bits into the segment, retaining only its low nibble. The comparison routine at load:0431h normalizes both operands. A table mapping only the originally returned segment would therefore fail as soon as a client walks far enough into a picture. Reserving one selector for every normalized paragraph of a 60,000-byte pool would cost about 3,750 conventional paragraphs. That would consume the space the change is meant to recover.

The Loader also follows live picture pointers, including during outfit changes. The driver's DMA buffers, VGA window and XMS picture store have separate consumers. No change to the renderer or the widescreen work is needed for these measurements.

| Option for Daaki | Likely effect | Estimated work and risk |
| --- | --- | --- |
| Capture the failing campaign with these probes, then repair a retained allocation if found | Can identify the owner and lifetime. A game-side repair could also benefit DOSBox | A reproducible route or a trace from a failing session is needed. Allow 1–2 days of investigation once available. Lowest compatibility risk |
| Prototype host backing for this specific pool | Up to roughly 60 KB of conventional headroom in the measured SL scene and 38 KB in the sequel, before selector reservation and metadata | Several days for a prototype, then cross-game and Loader validation. High risk in pointer normalization, overlapping copies, guest file/XMS transfers and Loader reads |
| Generalize host backing by size | Higher theoretical capacity. A size does not identify DMA, normalized pointer use or Loader visibility | At least another week of caller audits and testing after the narrow prototype. Highest compatibility risk |

**Recommendation for the decision:** pursue the failing campaign trace and authorize a narrowly scoped picture-pool prototype if the objective is more headroom independent of that failure. Use the pool owner and lifetime to select it. First prove normalized arithmetic, guard/header access, compaction and Loader reads on both games. Then measure the recovered headroom and title-screen speed before selecting any other caller. A size-only allocator replacement has no supporting evidence from this workload.

## Reproducing the measurements

Use a fresh local developer build with the entry lists for its layout. After the ordinary build, relift the game variants to profile, rerun CMake so it sees the probe translation unit, and compile. A normal lift removes it. The character transfer utility has no probes. Use Linux with symbols exported (the repository's default) and disable sibling-call optimization for fuller caller chains. The two `--route` fixtures exercise additional gameplay.

```sh
for tag in ds1 ds1o ds2 ds2o; do
    python3 tools/lift.py "build/$tag" --heap-profile || exit 1
done
cmake -S . -B build/cmake -DCMAKE_C_FLAGS_RELEASE="-O1 -DNDEBUG -fno-optimize-sibling-calls"
cmake --build build/cmake

saves="$DS_MOD/../playtest/saves"
python3 tools/heap_soak.py ds1o "$saves/pens-after-arena" build/heap-pens
python3 tools/heap_soak.py ds2 "$saves/ravager-after-ambush" build/heap-ambush
python3 tools/heap_soak.py ds1 "$saves/grate-user" build/heap-sewers --route tools/heap_routes/sewers.toml
python3 tools/heap_soak.py ds2o "$saves/ravager-oberhan-done" build/heap-cabinet --route tools/heap_routes/cabinet.toml
```

On a busy machine increase `--delay`, or allow additional attempts with `--extra-attempts`. Each phase must complete its share of the requested reopenings, return from the final Escape, and show a steady largest piece after the first trip. The runner uses copies of the game and save. The output directory must be new.

For a specific encounter, set `DS_HEAP_LOG` to a new local CSV path before starting a profiled executable with the usual game, build and mod arguments. Normal play needs no profiler. Catch the interval around a failure, including the in-game action, the failing allocation's size and the caller chain. Keep generated files and game data local.

Time is host microseconds. Pointers in the CSV are hexadecimal segment:offset packed into 32 bits. The size is the request size in bytes, and `old_block_bytes` is the freed or resized block's size including its Borland header. `callers` contains lifted guest function entries, nearest first. Sample the Borland ring using the first/last/rover words at load:0FE7h or load:135Bh and the actual PSP MCB chain. `largest` in the curve is the greater of the largest ring piece and largest free conventional DOS block, the same gross measure the Loader reports. The allocator may need its header, alignment and DOS growth rounding. The trace records free and realloc nested inside another allocator call as separate operations if executed. The `before_close` event captures the current view before teardown. An `open` or `close` event requires the game's map flag to change across the original routine.
