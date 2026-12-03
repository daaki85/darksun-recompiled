# Keeping Ravager’s world pixels between flips

The experiment keeps a 640×360 indexed image in world coordinates. Each flip shifts it by the measured camera displacement. The native 320×200 centre comes from the game. Each missing edge selects the 320×200 source pages intersecting it. World and object passes use 2E71C and 29CAE in the research lift (2701C and 225AE in the 00A0h layout). Capture reads the current logical page-one segment. A reset starts with four pages.

The comparisons below use the after-ambush Tyr save, alternating clicks at (130,20) and (130,170) every five seconds starting at 27 s. Each independent reference page starts in a child inheriting the same guest RAM, VGA and CPU. Capture restores seekable descriptor positions after the child exits. Reference rendering runs separately from timing.

## Replay

At a moving Tyr checkpoint two processes resumed the same guest. One ran the temporal renderer and one skipped it. A deterministic guest clock started at the same value in each. At the next two CRTC start-address writes the concatenated snapshots compared byte for byte, including conventional and extended memory, CPU, four VGA planes, latches, sequencer, graphics controller, selected indexes, DAC and rendered RGBA frame.

| Following flip | SHA-256 in both processes |
|---|---|
| 1 | `824b63c6d74f9fc091905aff00f82bb39c3562685157f34b1a64a72371f8a392` |
| 2 | `f789db79d0a4aa1b66dc7f1705ec215e750e7dba7daee97cdd220d24cd0cc880` |

## Does reuse meet the budget?

**Keep Ravager’s native picture in a wide frame as the default.** None of the measured wide policies reached a 33.3 ms p95 during movement. The best moving-flip p95 in the five-policy comparison was 67.5 ms. Moving-record refresh averaged a page per moving flip and still left old pixels where figures had been. At 16.7 ms the gap is larger. The narrower 480×270 crop is a visual alternative with an unmeasured cost.

### Sixty seconds on the Tyr walk

Native Linux, Xeon Platinum 8573C, GCC with the stock lift at -O1. Each policy has its own launch. The timer runs from one finished presentation to the next and includes the intervening game update, native interface drawing, cache work, fork/wait, conversion, SDL texture upload and a 1920×1080 SDL software present. The SDL dummy video driver supplies the window. The real game draws the interface inside its native centre, enlarged with the map for this prototype. The shipping 5× interface compositor, GPU, physical display and vertical sync need a separate measurement. Concurrent research processes shared the cloud machine. The table describes this prototype on this host.

| Policy | Intervals in 60 s | Pages/flip | Median / p95 / worst interval (ms) | Moving intervals | Pages/moving flip | Moving median / p95 / worst (ms) |
|---|---:|---:|---|---:|---:|---|
| Fresh four | 156 | 4.00 | 173.5 / 944.8 / 5051.8 | 34 | 4.00 | 229.6 / 366.3 / 471.0 |
| Fill exposed strips immediately | 366 | 0.10 | 31.8 / 197.0 / 5005.1 | 48 | 0.35 | 58.4 / 184.7 / 233.9 |
| At most one exposed page per flip | 316 | 0.11 | 24.3 / 178.7 / 5001.1 | 48 | 0.50 | 53.0 / 118.3 / 240.5 |
| One page, rotate when eight flips old | 283 | 0.61 | 51.4 / 154.5 / 5187.4 | 79 | 0.70 | 68.0 / 143.6 / 3558.6 |
| One page, refresh moved records | 387 | 0.97 | 55.9 / 85.1 / 5032.1 | 47 | 1.00 | 44.6 / 67.5 / 69.3 |

A moving interval ends with different leader coordinates from the previous flip. The input route includes stationary periods when the next click arrives five seconds later. Long intervals describe time between **new guest pictures**, including those waits. A host can present the same picture repeatedly in between. The first cold presentation and intervals ending after 60 seconds are excluded. The measured p95 inside the renderer and software present alone was 218.0, 41.1, 60.5, 77.5 and 61.7 ms respectively. These are nearest-rank percentiles. The 50.6 ms baseline in #66 measured the warm world layer and excluded process creation, normal gameplay and presentation.

A repeat pinned both game and host threads to CPU 4. During movement the one-page policy took 35.0 / 71.2 / 107.5 ms. A zero-extra-page control on that CPU took 21.4 / 57.1 / 65.1 ms. The control kept the instrumentation, conversion and software present and drew the native centre at 5×. Native width avoids the speculative cost. A 30 Hz host presentation clock and a 30 Hz guest producing distinct walking frames are separate acceptance tests.

### Accuracy at identical guest states

An independent capture recorded four fresh pages individually from each of 713 flips, including 32 moving checkpoints at least 330 ms and eight leader pixels apart. The comparisons replayed the page-selection policies on those exact inputs. Each pixel comparison uses palette indexes in the 166,400 pixels outside the live centre. The four pages start 320 pixels apart horizontally and 160 vertically. The lower pages own their 40-row overlap. The origin is clamped as in #66. Each cold start draws all four. The frame-time runs used the same policies live, without the reference capture.

| Policy | Pages/flip, reference route | Differing rim pixels at 32 moving checkpoints, median / p95 / max | All 713 flips, median / p95 / max | Longest mismatch at the same world pixel |
|---|---:|---|---|---:|
| Fresh four | 4.000 | 0 / 0 / 0 | 0 / 0 / 0 | 0 flips |
| Immediate strips | 0.108 | 6 / 707 / 760 | 10 / 699 / 1945 | 133 flips |
| One exposed page | 0.105 | 333 / 2658 / 3477 | 34 / 1804 / 14086 | 132 flips |
| Eight-flip rotation | 0.551 | 18 / 2325 / 3477 | 0 / 1010 / 13759 | 9 flips |
| Moved records | 0.986 | 13 / 2325 / 3477 | 0 / 647 / 13680 | 93 flips |

The one-page policy gives the page with most exposed pixels priority. Until filled, a newly exposed pixel retains its previous screen value. This can give a conspicuous strip after a diagonal movement. Rotation next chooses the oldest eligible page. Movement-based refresh compares old and new x/y in the 37-byte position records at DS:67C5h/67C7h, with a conservative box around each changed foot position. It scans 520 slots, including inactive slots, to estimate a simple watch. It misses in-place animation, object-state changes without movement and foot points outside that box. Row-by-row comparisons follow each pixel in world coordinates and end a mismatch streak when it leaves the rim, matches again or the scene resets.

### Combat, windows and map changes

The opening Draxan ambush reached fight state 2 at 3CB0:0019h. Across 102 combat flips, immediate strips matched every fresh rim pixel. Each capped policy had one flip with up to 2,359 differing pixels and a longest mismatch of one flip. At the ten moving checkpoints all methods matched. This tests the terrain/object product the game exposes to speculative calls. A spell drawn only by a separate overlay could be absent from both the cache and that reference.

A second fight run logged the acting combatant at DS:426Dh and the stock spell-cast entry E6760h (file offset 80585h). Across 135 independently referenced combat flips there were nine changes of actor. The one-page policy disagreed with the fresh rim by up to **2,273 pixels at a handoff**. Forcing four fresh pages on every new actor made all nine handoffs exact and raised mean demand from 0.319 to 0.570 pages/flip. Between handoffs that policy still reached 33,813 differing pixels. During the cast logged at flip 95, the following 12 flips exhibited up to 30,226 differences with ordinary deferral. The overlapping world area of the *fresh* rim showed zero changed indexes across this cast window. It provides no positive control for a spell effect actually landing in the outer band. Use native presentation for combat until the effect overlay has a separately verified wide path.

The opening narration presented native frames in map state 0. The map appeared in state 1, dialogue in state 2, and the return to state 1 rebuilt the cache. On the 713-flip walk, all four pages were rebuilt at flips 1, 215, 431 and 446. Region changes and transitions into and out of combat also discard the old image. A change of logical VGA page alone is routine and does not identify a new world. Cache validity also requires a load or scene generation, because loading the same save can preserve region and camera coordinates.

A separate F2 test loaded the same Tyr slot after a walk. Inventory at 33 s and the overhead map at 42 s both entered state 2 and resumed state 1 on Escape. At 52 s the load window entered state 2. The file-open hook observed SAVE01.SAV again before the map returned at 65.8 s. Conservative invalidation also watched for at least 96 DAC components changing in one direction between flips. The reload produced 686 decreases at flip 254 and 686 increases at flip 256. Both discarded the cache. Palette cycling with mixed directions is a separate case. The two region-62 travel captures used the stock party-travel entry DA670h and rebuilt the world after the switch from Tyr.

### Review media

The shared review folder `ravager-frame-reuse` holds `walking-2x.gif` (100 live presentations of the one-page policy with measured inter-frame delays, 3.54 seconds at 1280×720), `480x270.png` (a centred crop of a fresh reference at 4×), `native-frame.png` (the same native centre fitted 4:3 at 1920×1080) and `timing.csv` (individual flip measurements). RGB conversion uses the captured game palette. These mock-ups illustrate field of view and layout. Neither image supplies a benchmark for a 480×270 renderer.

### Phase 3 estimate

Budget 1–2 engineering days for the native-width fallback using phase 2’s compositor and input mapping, followed by 1–2 days of display, replay and combat QA. For another 640×360 trial, allow 3–5 days for dirty rectangles keyed to actual sprite frame, bounds, visibility and draw order, and another 2–3 days for combat effects, fades and measurement on a physical display. Share phase 2’s transaction and compositor when they are ready. The observed 67.5 ms moving p95 does not justify a delivery estimate at 33.3 ms. A 480×270 render still needs page coverage beyond both native axes. Cropping the 640×360 result alone saves no object passes.
