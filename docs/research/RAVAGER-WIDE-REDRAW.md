# Wake of the Ravager widescreen redraw

**Phase 3 research, 2 December 2026.** The stock sequel can draw a clean 960×600 Tyr street from nine independent 320×200 views. Call the terrain and object routines, stop before the interface, and read the segment that logical page 1 occupies **on this flip**. A hard-coded A000h produced a completely stale page after loading a save. The nine-pass prototype restored the original simulation and played on. Rendering cost is the remaining implementation constraint.

## Which entry to call

These are generated function suffixes (`ds2_fn_`). The brief's build loads the EXE at 0810h. The native test build loads at 00A0h and has DGROUP 4880h. Both lifts have the same resident instruction offsets. Overlay positions in these two layouts are identical.

| Purpose | Brief's lift | Tested lift | Guest address in brief's lift |
|---|---|---|---|
| Centre camera | 248E3 | 1D1E3 | 246F:01F3 |
| Whole view | 24829 | 1D129 | 246F:0139 |
| Terrain | 2E71C | 2701C | 2E3C:035C |
| Objects and figures | 29CAE | 225AE | 29CA:000E |
| Invalidate scroll state | 2EA79 | 27379 | 2E3C:06B9 |
| Incremental scroll | 2EA84 | 27384 | 2E3C:06C4 |
| Interface passes | 24DFE, 24DBB | 1D6FE, 1D6BB | 246F:070E, 246F:06CB |
| Look up drawing surface | 1832B | 10C2B | 1403:42FB |
| Flip / update page table | 19844 | 12144 | 1403:5814 |

The call sequence in 24829 is terrain `(1, x, y)`, objects `(x, y, 1, 3)`, invalidate, interface `(1)`, interface `(1, 0)`, then clear DS:143Fh. The incremental scroll is a **separate entry** used by movement callers 2129F, 22C6B and 24241. The prototype executed the first two calls with the guest's far-call frames and stack cleanup, after setting DS:1408h/140Ah to the temporary upper-left corner. Each camera started from the same checkpoint.

The drawing surface lookup for handle 1 reads the segment at graphics CS:0006h (1403:0006 in the brief, 0C93:0006 here). The flip can exchange the words at 0004h and 0006h between A000h and A400h. In the tested Mode X layout the colour index at pixel (x,y) is in plane `x & 3`, offset `16*(segment-A000h) + 80*y + (x >> 2)`. Use the active DAC for presentation. The opening Tyr map was drawn while the palette was still black during the fade.

## What the scroll remembers

- DS:29EBh is the previous direction selector. The game's invalidator writes the word 8 there. Signed bytes at DS:29F7h+direction and DS:2A00h+direction give the horizontal and vertical directions. DS:265Ch must equal 1 for this scroll path.
- The setter 2F2A5 (tested 27BA5) takes four words and stores them at DS:9BF2h, 9BF0h, 9BF6h and 9BF4h, respectively. The scroll uses them as horizontal/vertical increments and strip dimensions. A street scroll used 4, 4, 16, 16. DS:9BFAh, 9BFCh and 9BF8h select scratch surfaces for the horizontal, vertical and corner regions.
- DS:9BFEh/9C00h, 9C02h/9C04h and 9C06h/9C08h are three pairs of offsets into the retained work. The entry compares the saved direction and two unsigned expressions, `[9C02]+[9BF6]-[9BF2]` and `[9C08]+[9BF4]-[9BF0]`, with 64. A change of direction or either expression above 64 takes the rebuild branch. That branch clears the three pairs, prepares exposed strips for the direction, and uses the saved surfaces in subsequent copies. DS:9BECh/9BEEh also receive extent/increment bookkeeping. Absolute old-camera coordinates are absent from that validity test.
- The invalidator rebuilds the scroll's working regions. It does not promise that a 320-pixel camera jump replaces every pixel. At a real direction-7 call from (1064,1248), with the saved selector already 8, shifting X by 320 and repeating with two different initial fills left 154 pixels dependent on the fill. Explicitly writing 8 gave the same result. On the same checkpoint the two-call world redraw left zero fill-dependent pixels.

There are two independent ways to get seams even with valid scroll state. A capture can read the other VGA page, and a whole-view pass can stamp screen-fixed interface pixels at each new origin. In the after-ambush street, taking the whole view added 448 pixels per page relative to the two-call world pass. A single overlap spanning four whole-view pages differed at 896 pixels. In combat this overlap differed at 7,003 pixels.

## Time per pass

Native Linux, SDL headless, generated units compiled with GCC -O1, stock game. Timings below are inclusive monotonic wall times around the actual calls. The nine shifted after-ambush pages used identical starting state. Direct VGA reads, per-store tracing and accounting for nested calls added overhead. Guest back-edge and function-entry IRQ polls were held during speculative drawing. The table excludes copying, restoration, stitching and display.

| Function in brief's lift | Work | Min / median / max ms | Sum across nine, ms |
|---|---|---:|---:|
| 2E71C | 16×16 terrain blits | 1.00 / 1.18 / 3.63 | 13.19 |
| 29CAE | Object scan, preparation and drawing | 5.83 / 15.79 / 27.11 | 138.35 |
| ↳ 2D18F | Per-object draw path | 5.36 / 11.29 / 15.56 | 94.58 |
| ↳ 2ADFF | Instantiate an unresolved object record | 0 / 3.84 / 13.32 | 36.74 |
| ↳ 2D288 | Additional per-object preparation | 0 / 0.40 / 1.64 | 5.51 |

The object routine took 91% of the 151.53 ms measured across the nine pages. At (760,968) it called the per-object draw 51 times, object instantiation 20 times and additional preparation 12 times. Its candidate search extends beyond the page and it materializes map records as it draws. Restoring the identical baseline also discards work that adjacent views could reuse.

The movement and whole-view paths have different timing behavior. At the direction-7 checkpoint the shifted scroll took 68–94 ms across four traced runs and polled VGA status port 3DAh 0.69–1.02 million times. Its path includes the flip. The two direct world calls took 22–26 ms there, with no retrace or PIT port reads. Graphics data port 3CFh accounted for all 546 input reads. A separate whole-view run on the opening street also recorded zero VGA status reads. Attributing all the sequel's redraw time to a retrace wait would miss the dominant cost of the direct path.

## Restore and replay

The exact observed write addresses for street and combat, for both world-only and whole-view calls, are in [the write inventory](RAVAGER-REDRAW-WRITES.md). At (760,968) the world-only pass made 789,239 guest byte-store hook calls, including repeat writes. It touched 39,947 distinct conventional RAM bytes and 16,448 aperture offsets, with 16,448 distinct bytes written on each of the four planes. The 64,000-pixel output occupies only 16,000 bytes per plane. Restoring just the output rectangle would miss scratch writes.

For the street world-only sample the VGA outputs were 3C4h/3C5h (sequencer selector and register 2, map mask) and 3CEh/3CFh (graphics selector and register 5, mode). The whole-view sample also wrote graphics register 4, read-map select. Reads through the aperture load **all four latches**. Neither sample issued DAC, CRTC or attribute-controller writes. The speculative camera assignment adds the four bytes DS:1408h–140Bh. Other scenes and resource residency can change the write set.

The in-process prototype saved the CPU structure, 1 MiB + 64 KiB guest memory, the 16 MiB XMS pool, four 64 KiB planes, four latches, sequencer and graphics register banks and their indexes, and the tick budget. It suppressed both loop-triggered and function-entry polling during the extra renders. In each of nine passes it restored the checkpoint before letting the next camera or the real game run. This full copy was a correctness experiment.

For the replay check, two Linux child processes inherited the same live instruction and input state. The treatment ran and restored all nine shifted passes in-process. The control continued directly. Both then used the same advancing guest-visible host clock and emitted their state at the next two CRTC start-address updates. At **both** updates, byte comparisons matched for the 320×200 RGBA frame, CPU structure, all guest RAM and XMS, all planes, latches, sequencer and graphics data registers, and DAC. The frame SHA-256 was `3615a395f42bc80c896fb04192048eace3ef2cc6c7e2776a33594a9a83c7556f` at both flips. The two consecutive state files differed from each other and each matched its own control. The live parent then ran and restored the same nine passes, accepted two movement clicks and continued to the 52-second timeout. Identical next flips establish this result for the tested street checkpoint. Replay equivalence on other saves and after arbitrary guest I/O remains open.

## Scene and map edges

| Case | Observation |
|---|---|
| Exploration | Loaded slot 1 from the after-ambush save. Camera (1080,1280), limits (0,0)–(2048,1568), stitch origin (760,968). All four independent 320×200 redraws across page junctions matched all 64,000 indexed pixels of the corresponding stitch crops. The result contained 168 colour indexes. |
| Combat | In the opening Draxan ambush the fight word at 3CB0:0019h was 2, camera (1016,1368). Page 1 was A400h. The same four junctions had zero mismatches with world-only drawing. The whole-view suffix stamped 3,487–3,546 interface pixels per page. Preserve the real turn camera and composite the original interface once. Combat pixel coverage passed. A next-flip combat replay was attempted but yielded no completed comparison. |
| Cinematic | The stock START GAME narrated sequence had DS:0DABh = 0 in the per-second samples from 20 through 67 s. The first whole-map redraw occurred at 68.14 s, on the transition to Tyr. The map state then reached 1 and the conversation reached 2. The cinematic has its own presentation path. Keep presenting its original frame and resume map capture on the world path. This run covers the opening movie. |
| Edge | The camera centrer subtracts (160,100), rounds down to multiples of eight and clamps against DS:14D7h/14D9h and DS:14DBh−320 / 14DDh−200. Tyr's final legal camera was (1728,1368). Two different starting fills gave identical world pages there in street and combat. Clamp the **stitch origin** before placing pages, or compute their destinations from the actual clamped cameras. |
| Off-screen placement | Overlay D9C8:0AA8 (DA728 in both lifts) searches valid tiles, using pixel centres (16·tile+8). With its fifth argument byte equal to 1 it rejects candidates inside the **inclusive** rectangle [camX−64, camX+320+64] × [camY−64, camY+200+64]. A candidate must lie strictly beyond at least one side. Caller DA86D forwards the option and can create an object after success. EC405 also calls the search with the option clear. The margin is conditional, and the wider view can expose a legal placement. The evidence here is the placement code. |

## Four pages on a warm walking route

**Four fresh pages missed even a 30 fps budget on the tested machine.** A 640×360 world layer took 50.59 ms median and 79.50 ms p95 on the Tyr street resource-cache run. The object pass alone took 38.68 ms median. No sampled checkpoint met 33.33 ms for the world layer, before the normal game update, interface, scaling or presentation. At 60 fps the entire frame has 16.67 ms.

| Paired experiment | Four-page batch, median | p95 | Median time saved per checkpoint | Pixel comparison |
|---|---:|---:|---:|---|
| Object-resource run, independent pages | 50.59 ms | 79.50 ms | Reference | Reference |
| Cache object-resource bytes across pages | 50.14 ms | 76.98 ms | 0.04 ms | Exact at 32/32 checkpoints |
| State-reuse run, independent pages | 63.01 ms | 78.71 ms | Reference | Reference |
| Retain speculative RAM, reset VGA between pages | 60.92 ms | 77.08 ms | 3.75 ms | Mismatch at 14/32 checkpoints |
| Retain speculative RAM **and** VGA between pages | 60.85 ms | 73.78 ms | 4.74 ms | Exact at 32/32 checkpoints |

**What the cache bought.** The resource cache intercepted the object loader's successful copy from its backing store (tested 259F7 → 065A4). It keyed the bytes by source handle, offset and length, and copied them into the requested destination on a later page. Each four-page batch started with an empty cache. A median batch reused 32 resource reads and stored about 75 KiB. The 0.04 ms paired median saving is too small to budget. Keeping the entire speculative working state through all four pages saved 4.74 ms in its own paired run, of which only 0.25 ms was saved in the object routine. That version also avoids three intermediate RAM and VGA restores. Keeping RAM alone corrupted up to 8,666 stitched pixels.

**How much draw work is reusable?** In a separate instrumented repetition of the resource run, a median 70 of 165 per-object draw calls visited map records already drawn on an earlier page of the same batch. Those repeat calls took 11.82 ms median. Even assigning them *zero* cost at each checkpoint left 38.12 ms median, 48.95 ms p95 and a best case of 33.66 ms. This is an optimistic bound for caching repeated instances on this route. A real raster cache still has to handle clipping, transparency, draw order and copying. Reuse across *different* records that share artwork and reuse *across frames* were outside the measurement.

**Method.** Native Linux, Intel Xeon Platinum 8573C, GCC 14.2, generated code at -O1. Load the after-ambush save as described below. Starting at 27 s, alternate clicks on (130,20) and (130,170) every five seconds. Sample a guest page-flip entry after the leader has moved at least eight map pixels in Manhattan distance since the last sample, at least 330 ms apart, with the map active. Each run collected 32 moving checkpoints. The resource run visited ten distinct camera origins, the state-reuse run eleven. Scheduling and the path differed between runs, so each cache has its own baseline.

At each checkpoint a child inherited the live game state. It drew four 320×200 world pages in reading order with origins separated by 320 pixels horizontally and 160 vertically, stitching the 40-row overlap into a 640×360 indexed buffer. Each timed batch includes one snapshot, camera setup, terrain and object draws, logical-page lookup, pixel extraction, stitching and the final restore. Independent pages restore the checkpoint between cameras. Speculative calls suppress IRQ polling. Fork, reference comparison and result logging are outside the timer. One warm-up per method preceded three timed batches in rotating order, followed by a separately profiled repetition. The table uses the median of the three timings per checkpoint and nearest-rank p95 across checkpoints. Savings are paired differences, which can differ from the difference of the two medians. Both all four raw pages and the stitched result were compared byte for byte. The previous two-flip replay check covers independent passes. The experimental cache variants were checked for pixel equality on this walk.

## Phase 3 estimate

Keep **5–8 engineering days as the estimate for a prototype and its validation** if phase 2 supplies the compositor, coordinate mapping and host interface. The walking results do not support a frame-budget delivery date in that estimate. Allow 1–2 days for the renderer transaction and page selection, use the next 2–3 to test reusing already-rendered world regions **across frames**, and allow 2–3 for replay, combat, transitions and spawn visibility. Gate integration on the agreed whole-frame p95, measured while walking, including the live game, interface and presentation. At 30 fps the tested fresh-page path would need to shed at least 46 ms at p95 on the resource run before budgeting those other costs.

## Reproducing the checks

Use a local stock lift and its matching image and a disposable copy of the game directory. The old and new load layouts cannot share an image. For the opening run use the repository's `wotr-start` input. For the stable street use the after-ambush slot, hold Shift at 6 s, click Load at (159,110), select (127,46), then Load at (252,47). Take the checkpoint on entry to the page flip after the map is visible. For combat choose answer 3 in the opening talk and advance it with Return. Check the fight word before sampling.

Start every capture from that same checkpoint. Poison the destination independently with 55h and AAh, use the segment from the logical page table and compare **colour indexes** before applying a common palette. Independently redraw at offsets (160,96), (480,96), (160,296) and (480,296) to test both seam directions. Record writes, including same-value writes, before restoring. Forking was a research convenience for same-start comparisons. Process separation alone does not guarantee isolation of open file positions or a deterministic clock. Prototype sources and game-derived output were kept local.
