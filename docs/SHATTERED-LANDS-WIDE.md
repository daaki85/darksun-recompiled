# Shattered Lands at 640×360

Phase 2 renders the game's map at 3× on a 1920×1080 canvas. The interface and pointer use 5×. A fresh window opens at 960×540. A remembered window keeps its size. Inventory, the overhead map, dialogue, title and modal screens use the original fitted 4:3 picture and hide the wider map. DS_WIDE=0 selects the phase 1 renderer throughout. Wake of the Ravager always uses that renderer.

## What a flip does

At the game's CRTC start-address write, the runtime reads the logical page table at graphics CS:0006h, and the camera and region at DS:1178h, 117Ah and 117Ch. The world is 2048×1568. A window starts 160 pixels left and 80 above the real camera. Four 320×200 views spaced 320 across and 160 down cover that window. Each source camera is clamped to 0..1728 and 0..1368. Cropping in world coordinates leaves black beyond the map. In a sampled 40-row page overlap, the pens agreed on 25,600 of 25,600 indexed pixels, Gedron on 76,800 of 76,800 and the fight on 102,398 of 102,400. The lower page supplies the overlap. A stationary camera and region reuse all four pages. A creature in the outer band can consequently stay still until the next refresh. The live centre continues to animate.

The whole-view routine is 19BF:00F1h in the 00A0h load layout (linear 19CE1h, the prototype's 213E1h at its higher load address). Its terrain and object calls are 2260Eh and 1E5D2h. Each shifted pass calls those with the arguments of the original routine. At the real camera the runtime runs the two interface calls, 1A34Ah and 1A308h, against tagged VGA planes to identify interface pixels. It captures the game's pointer with 2A04Dh. The compositor applies the palette, the live centre, the centred interface, the helper's panel at bottom right and the pointer. The game continues to own the panel contents and controls.

A pass gets a private CPU, 1,114,112 bytes of conventional/HMA storage and a copy of the VGA planes, latches and graphics/sequencer state. The live RAM copy costs one linear copy per pass. Sprite loads can seek an open DOS file or evict a sprite into XMS. Each pass keeps private file offsets and copies referenced XMS blocks at 4 KiB granularity. A service outside the implemented set abandons the speculative frame and displays the original one. The register and address inventory gives the three measured write sets and the replay method. [Redraw writes](SL-WIDE-REDRAW-WRITES.md)

## Mouse and spawning

The wide rim ignores clicks. The live centre projects to the game's existing 320×200 mouse space. A tagged interface pixel or an open panel takes precedence. In a 960×540 window, a click at (50,245) left the pens party at (1672,344), the camera at (1512,240) and the guest pointer at (253,46). A centre click at (524,241) delivered (189,80) to the game.

The fountain ambush created five new creature entries with feet in the outer band in the wide sample. Their x coordinates were 1128–1144 at camera x=728, 80–96 pixels beyond the real view's right edge. A Gedron walk saw one new non-party creature in the rim and the short pens walk saw none. These are counts for these routes. The sampler compared slot and creature identity in the 520-entry combatant table at (load+3972h):0C36h and feet at DS:669Dh/669Fh, stride 32. A region change resets the comparison. Moving the same existing figure into view does not count. Avoiding the scripted pop-in would require a separate game/mod change to the spawn placement relative to the game camera, including scripts that place their own ambushers.

## Play checks

| Check | Observation |
|---|---|
| Pens, fountain-user fight, Gedron street | Two successive native flips matched in both replay processes for all three checkpoints. |
| Stock SL | Walks in the pens and Gedron. The opening fight entered states 2 and 3 and returned to 0. Saved to slot 2 and loaded it. The overhead map and character inventory displayed at native resolution. |
| SL with Obsidian | Pens and Gedron walks. The fountain fight finished after 38 fightout.sh passes with fight_on 0. A separate pens session wrote SAVQ02.SAV, loaded it from the QUICK page, walked and opened the overhead map. |
| Wake of the Ravager | The stock Draxan ambush reached fight state 2, then 3, then 2 at 3CB0:0019h. The captures remained 320×200. |
| Wide off | The menu regression passed. A stock inventory frame and a load-menu frame also matched the original #57 executable pixel for pixel. The stock and Obsidian generated directories passed their SHA-256 checks. The play logs above contained no “no function” lines. |

Gedron used the game's own region-start command in a disposable image. The Loader playtest used its memory-file interface with a test-only Linux allocator mapping. The review folder contains eight 1920×1080 PNGs. The native comparisons use the nearest-neighbour 1440×1080 fit and side bars of the phase 1 window. Captures and local fixtures stay outside Git.

## Timing

The walk times the scripted opening, including the fight, under a fixed DOS clock. Guest flips and CPU composition are measured independently on the guest and display threads. The measurements exclude display-driver upload and physical scanout. Run tools/bench_wide.py with the player and the SL game directory to repeat the paired test.

| Linux developer build (GCC 14, -O1) | Samples | Median | p95 |
|---|---:|---:|---:|
| Native map flip interval | 413 | 14.19 ms | 31.67 ms |
| Wide map flip interval | 489 | 14.34 ms | 34.04 ms |
| Four new pages and interface | 8 | 30.57 ms | 94.23 ms |
| Cached pages and interface | 484 | 1.04 ms | 1.30 ms |
| 1080p CPU composition | 2,630 | 1.07 ms | 1.86 ms |

The Linux median flip interval increased 1.1%. Camera changes can exceed a 16.67 ms frame, particularly in the opening sequence. The sample counts differ because the route runs in wall time. On a separate warm pens walk, 21 four-page refreshes took 17.68 ms median and 22.40 ms p95.

| GitHub Windows, release GCC module | Samples | Median | p95 |
|---|---:|---:|---:|
| Native map flip interval | 151 | 14.24 ms | 22.68 ms |
| Wide map flip interval | 87 | 14.28 ms | 66.53 ms |
| Four new pages and interface | 11 | 10.45 ms | 12.92 ms |
| Cached pages and interface | 79 | 0.65 ms | 0.72 ms |
| 1080p CPU composition | 2,857 | 1.14 ms | 1.54 ms |

The Windows median game cadence held. The high-percentile interval grew on both systems. These wall-clock routes reached different numbers of flips, so the interval comparison alone cannot attribute every long frame to the renderer. A firm 60 Hz guarantee remains open. [Windows runner](https://github.com/daaki85/darksun-recompiled/actions/runs/47017650363/job/143952844177)

The Linux title test used the same linked stock game objects and four simultaneous pairs of 28-second runs with CPU assignments reversed between pairs. Median throughput was 32,145 polls/s on phase 2 and 24,959 on main (51e1e35). All four pairs cleared the 3% slowdown limit. Absolute samples varied with host load.

## Changes shared with phase 1

The display and mouse routing are in runtime/host.c. The shared VGA file supplies tagged scratch planes, scanline addressing and palette conversion. The panel file exposes the helper's existing picture and hides its old rectangle only in private guest memory. BIOS, DOS and dispatch isolate services reached by the guest draw. CMake includes the new renderer, legacy image tests explicitly select DS_WIDE=0 and the build workflow runs the walk benchmark. Phase 2 changes neither the lift nor the mod.
