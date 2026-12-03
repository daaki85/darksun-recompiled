# Ravager at 640×360

The target is a 640×360 world crop at 3× on a 1920×1080 canvas, with the
native interface at 5×. Acceptance is a Windows p95 of 33.3 ms or better
in each of town walking, combat and scrolling. Each route also needs the
median, p99 and a same-state native-centre comparison. Daaki’s decision
supersedes the decorative-frame recommendation in the earlier reuse study.

## Starting measurements

| Linux research workload | Measurement |
|---|---:|
| Four fresh pages while walking, median | 50.6 ms |
| Object passes in that batch, median | 38.7 ms |
| Nine-page terrain, total | 13.19 ms |
| Nine-page objects, total | 138.35 ms |
| Within those objects, per-object draw | 94.58 ms |
| Within those objects, unresolved record setup | 36.74 ms |
| Previous one-page reuse, moving p95 | 44.8 ms |

The direct terrain and object passes issue zero scroll calls or retrace
polls. Driving the native incremental scroll at a displaced camera leaves
old pixels. Four independent fresh pages are the comparison image. Their
logical page-one segment is read on each flip. The nine-page and walking
samples use different checkpoints. [Profile and addresses](RAVAGER-WIDE-REDRAW.md)

### Profile before changing the renderer

A local Linux probe timed four independent page draws at 12 moving
after-ambush Tyr checkpoints. Each checkpoint had a warm-up. Times below
are component medians in ms per four-page batch.

| Component | ms |
|---|---:|
| Total through indexed stitch and final restore | 42.04 |
| Terrain | 2.96 |
| Object scan, preparation and drawing | 31.80 |
| Guest memory save and restore, including 16 MiB XMS | 6.84 |
| VGA plane save and restore | 0.09 |
| Read the indexed pages from the VGA planes | 0.32 |
| Composite pages into the indexed world crop | 0.03 |
| Incremental scroll | 0.00 |

The snapshot also restores CPU state, index registers and latches. Those
operations and call overhead are in the total. Medians need not sum. This
primitive benchmark stops before RGBA conversion, interface composition
and presentation. Those costs belong in the end-to-end route measurement.
The object path is the first target. A plane-copy optimization alone could
save at most a tenth of a millisecond here.

## Native sprite drawing

The resident PLNR entry at 14A87h and packed PLAN entry at 15952h are hot
inside the object pass. The speculative renderer decodes their palette
indices into host RAM. A cache hit validates the compressed bytes, including
the dictionary, since the game reuses resource addresses. A map change
clears the cache. The ordinary centre still runs the guest entries.

The first PLNR-only experiment reduced median Tyr flip intervals from
71.78 to 44.89 ms and p95 from 96.47 to 66.17 ms on Linux. That version
handled fully visible sprites. The next version includes partial clipping
and packed PLAN. An independent 58-second Tyr run compared all 64,000
indices of each accelerated page with a second guest draw from the same
state. All 1,184 pages matched across 37,200 native draws. These parity
runs include the VGA planes selected on each flip and exclude timing.

The expanded native decoder alone measured 33.14/58.79 ms median/p95
in town and 43.91/110.35 ms in the opening fight on Linux. A separate
world-block experiment keyed 320×200 blocks by tile IDs plus the nearby
eight-byte draw-list entries and 37-byte object records from the pass's
search rectangle. Against a fresh four-page crop, 138 of 277 Tyr frames
differed, up to 102 pixels per frame. Even at the identical block origin
a cache hit could differ from a fresh draw. The runtime omits that cache.

For the reduced-rate trial, set `DS_WIDE=1 DS_RAV_RIM_HZ=20` or use
`15`. The compositor shifts the previous rim in world coordinates and
refreshes one quadrant per eligible flip, with a full fill after entry or a
large camera jump. These settings cap the refresh rate. The effective rate
also depends on guest flips. The stock centre is sampled at every present.
The packaged benchmark measures intervals between game flips and intervals
between completed 1920×1080 SDL software presentations separately.

With a 20 Hz target for the complete rim, one Linux software-display walk
measured 7.79/29.64/36.33 ms between town presentations and
8.07/30.43/35.40 ms while scrolling (median/p95/p99). Those presentations
can repeat a guest picture. The corresponding new-picture intervals were
40.70/503.66/510.43 ms in town and 50.67/228.47/400.32 ms on camera
changes. The fixed-time click route includes the game's waits for input.
The benchmark releases its synthetic click without sleeping the display
thread during measurement.
