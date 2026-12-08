# Shattered Lands redraw writes

These are inclusive linear guest addresses in the 00A0h load layout. Each sample covers one cache miss, including four shifted terrain/object draws, the interface and the pointer. The recorder marks translated byte stores, including same-value stores, plus DOS allocator headers, DOS read destinations and XMS move destinations. A0000h–AFFFFh entries name aperture addresses. Each can select multiple VGA planes. The runtime gives every pass private plane bytes, latches, tag planes, sequencer and graphics controller registers and indices. It rejects other hardware writes.

| Location | Camera | Conventional addresses outside VGA | VGA aperture addresses | XMS destinations |
|---|---|---:|---:|---|
| Pens | 1496,240 | 61,115 | 16,567 | None observed |
| Gedron | 888,784 | 61,693 | 18,428 | None observed |
| Fight | 760,1352 | 58,810 | 17,593 | handle 1, 2541dh–26014h |

All three samples wrote ports 03C4h/03C5h and 03CEh/03CFh, which select and write sequencer register 2 (map mask) and graphics controller registers 4 (read map) and 5 (mode). The page flip itself is the caller and lies outside the speculative pass. DOS reads can seek on an already open graphics resource. The renderer restores the file position before returning to the game.

For each checkpoint two child processes continued from the same suspended guest. The treatment rendered four pages once. Both children then ran the original guest with the same synthetic clock. At each of the next two flips, byte comparisons matched for the CPU, conventional memory, 16 MiB XMS pool, VGA storage and registers, resource file offsets and the native rendered pixels.

The ranges describe these encounters. The implementation copies the conventional address space and VGA state because a different resource cache can direct stores elsewhere. XMS copies only referenced 4 KiB blocks.

## Phase 2's first review: checks and timings

Moved from [SHATTERED-LANDS-WIDE.md](../SHATTERED-LANDS-WIDE.md): what was checked and measured when the wide map was first reviewed (early December 2026), before the zoom, the glide and the centre drawn from the passes.

### Lighting at midnight

The midnight test combined phase 2 with #556’s helper. A private fixture
used the active DAC and the Loader’s table builder to publish midnight and
a torch on thing 0. The pens, Gedron and the fountain fight showed the
blue table in the outer area. In the pens the fixture held the camera to
let a walking carrier cross the native edge. Its feet moved from (1780,404)
to (1752,376) while its centre stayed 8–20 pixels beyond the native right
edge. The pool followed it across the rim. A separate Gedron walk starting
on indoor floor 195 at tile (67,62) used the warm interior table. In the
fountain fight at camera (728,1368), consecutive captures showed animation
in the right rim. The three two-flip replay comparisons on this revision
matched for both native pixels and guest state, including fight state 2.

### Clicks and creatures in the outer map

In a 960×540 window (before the rim walked the party), a click at (50,245) left the pens party at (1672,344), the camera at (1512,240) and the guest pointer at (253,46). A centre click at (524,241) delivered (189,80) to the game.

The fountain ambush created five new creature entries with feet in the outer band in the wide sample. Their x coordinates were 1128–1144 at camera x=728, 80–96 pixels beyond the real view's right edge. A Gedron walk saw one new non-party creature in the rim and the short pens walk saw none. These are counts for these routes. The sampler compared slot and creature identity in the 520-entry combatant table at (load+3972h):0C36h and feet at DS:669Dh/669Fh, stride 32. A region change resets the comparison. Moving the same existing figure into view does not count. Avoiding the scripted pop-in would require a separate game/mod change to the spawn placement relative to the game camera, including scripts that place their own ambushers.

### Play checks

| Check | Observation |
|---|---|
| Pens, fountain-user fight, Gedron street | Two successive native flips matched in both replay processes for all three checkpoints. |
| Stock SL | Walks in the pens and Gedron. The opening fight entered states 2 and 3 and returned to 0. Saved to slot 2 and loaded it. The overhead map and character inventory displayed at native resolution. |
| SL with Obsidian | Pens and Gedron walks. The fountain fight finished after 38 fightout.sh passes with fight_on 0. A separate pens session wrote SAVQ02.SAV, loaded it from the QUICK page, walked and opened the overhead map. |
| Wake of the Ravager | The stock Draxan ambush reached fight state 2, then 3, then 2 at 3CB0:0019h. The captures remained 320×200. |
| Wide off | The menu regression passed. A stock inventory frame and a load-menu frame also matched the original #57 executable pixel for pixel. The stock and Obsidian generated directories passed their SHA-256 checks. The play logs above contained no “no function” lines. |

Gedron used the game's own region-start command in a disposable image. The Loader playtest used its memory-file interface with a test-only Linux allocator mapping. The review folder contains eight 1920×1080 PNGs. The native comparisons use the nearest-neighbour 1440×1080 fit and side bars of the phase 1 window. Captures and local fixtures stay outside Git.

### Timing before the first review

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

### Walking after the first review

The Linux 150-second opening route measured a native flip interval of
14.21 ms median and 35.02 ms p95 (413 flips). Wide measured 16.50 ms
median and 34.55 ms p95 (493 flips). A one-page refresh including UI cost
7.49 ms median and 11.45 ms p95 across this route. The eight multi-page
fills cost 24.74 ms median and 42.41 ms p95. CPU composition measured
1.07 ms median and 4.63 ms p95. Runs use wall-clock input and may spend
different numbers of flips at a given location. Each reported slow
interval is now paired with its preceding guest redraw in the benchmark log.

On the Windows runner, wide p95 was 22.62 ms over 418 flips and native
p95 was 23.46 ms over 415 flips. Their medians were 14.20 and 14.21 ms.
A one-page refresh cost 2.82/3.52 ms median/p95, a page fill 7.72/13.16 ms
and 1080p composition 0.68/1.07 ms. The 15-second interval followed a
10.28 ms redraw. [Windows walk and per-frame results](https://github.com/daaki85/darksun-recompiled/actions/runs/47033516151/job/144005344927)

### Changes shared with phase 1

The display and mouse routing are in runtime/host.c. The shared VGA file supplies tagged scratch planes, scanline addressing and palette conversion. The panel file exposes the helper's existing picture and hides its old rectangle only in private guest memory. BIOS, DOS and dispatch isolate services reached by the guest draw. CMake includes the new renderer, legacy image tests explicitly select DS_WIDE=0 and the build workflow runs the walk benchmark. Phase 2 changes neither the lift nor the mod.

## Pens

    0A208–0A209 0A20C–0A20D 0A21E–0A21F 0A408–0A409 0A40C–0A40D 0A41E–0A41F 0A608–0A609 0A60C–0A60D
    0A61E–0A61F 0A808–0A809 0A80C–0A80D 0A81E–0A81F 0AA08–0AA09 0AA0C–0AA0D 0AA1E–0AA1F 0AC08–0AC09
    0AC0C–0AC0D 0AC1E–0AC1F 0AE08–0AE09 0AE0C–0AE0D 0AE1E–0AE1F 0B004–0B04B 0B04E–0B04F 0B27A–0B27D
    0B286–0B28F 0B342–0B343 0B346–0B347 0B36C–0B36F 0B38C–0B38D 0B392–0B39D 0B3A6–0B3F1 144E4–144E7
    144EA–144EF 144F2–144F5 1450A–1450F 396D0–396D1 3AFD0–3AFD1 3AFD3–3AFD4 3AFD6–3AFD7 3F00A–3F00D
    3F00F 3F01A–3F01D 3F01F 3F02A–3F02D 3F02F 3F03A–3F03D 3F03F 3F04A–3F04D 3F04F 3F05A–3F05F
    3F06A–3F06F 3F07A–3F07F 3F0BA–3F0BD 3F0BF 3F0CA–3F0CD 3F0CF 3F13A–3F13F 3F16A–3F16F 3F1FA–3F1FF
    3F21A–3F21D 3F21F 3F22A–3F22D 3F22F 3F23A–3F23D 3F23F 3F24A–3F24D 3F24F 3F25A–3F25D 3F25F
    3F26A–3F26D 3F26F 3F27A–3F27D 3F27F 3F28A–3F28D 3F28F 3F2CA–3F2CD 3F2CF 3F2DA–3F2DF 3F31A–3F31F
    3F32A–3F32F 3F35A–3F35D 3F35F 3F39A–3F39D 3F39F 3F3DE–3F3DF 3F41A–3F41D 3F41F 3F4BA–3F4BF
    3F4DA–3F4DF 3F4EA–3F4EF 3F50A–3F50F 3F57A–3F57F 3F58A–3F58F 3F5AA–3F5AF 3F5DA–3F5DF 3F5FA–3F5FF
    3F60A–3F60F 3F61A–3F61F 3F62A–3F62F 450D8–450DB 45240–45241 45ED4–45ED5 47832–47833 48238–48239
    48340–48341 48448–48449 48550–48551 48658–48659 48764–48765 48772–48773 48780–48781 4878E–4878F
    4879C–4879D 487AA–487AB 48B9E–48B9F 48BAA–48BAB 48CD4–48CD5 496A0–496AB 49728–4972B 4C054–4C06A
    4C06C–4C08A 4C08C–4C0AA 4C0AC–4C0B3 4C163–4C164 4C166–4C167 4C1E3–4C1E4 4C1E6–4C1E7 4C283–4C284
    4C286–4C287 4C2A3–4C2A4 4C2A6–4C2A7 4C663–4C664 4C666–4C667 4C6A3–4C6A4 4C6A6–4C6A7 4C6C3–4C6C4
    4C6C6–4C6C7 4CDF4–4CE0B 4D7A8–4D7CD 4D8EC–4D8F7 4DD1C–4DD1F 4DD24–4DD25 4E09B–4E0A2 4E0DF–4E0E0
    4E0EF–4E0F4 53AE4–53AEB 53AF2–53B1F 53B2C–53B5F 53CA2–53DD7 54370–54371 6E1CA–6E1CB 6E1D2–6E1D3
    6E4FA–6E4FB 760B4–76222 772A4–85B57 86F50–86F51 A0000–A3E7F A5786 A57D6–A57D7 A5826–A5827
    A5876–A5877 A58C6–A58C7 A5916–A5918 A5966–A5968 A59B6–A59B8 A5A06–A5A08 A5A56–A5A58 A5AA6–A5AA7
    A5AF6–A5AF7 A5B46 A83B0–A83C7 A8400–A8417 A8450–A8467 A84A0–A84B7 A84F0–A8507 A8540–A8557
    A8590–A85A7 A85E0–A85F7 A8630–A8647 A8680–A8697 A86D0–A86E7 A8720–A8737 A8770–A8787 A87C0–A87D7
    A8810–A8827 A8860–A8877 ABD00–ABD6F AE580–AE5A9

## Gedron

    019E9–019EA 019ED–019EE 0A208–0A209 0A20C–0A20D 0A21C–0A21D 0A408–0A409 0A40C–0A40D 0A41C–0A41D
    0A608–0A609 0A60C–0A60D 0A61C–0A61D 0A808–0A809 0A80C–0A80D 0A81C–0A81D 0AA08–0AA09 0AA0C–0AA0D
    0AA1C–0AA1D 0AC08–0AC09 0AC0C–0AC0D 0AC1C–0AC1D 0AE08–0AE09 0AE0C–0AE0D 0AE1C–0AE1D 0B004–0B04B
    0B04E–0B04F 0B27A–0B27D 0B286–0B28F 0B342–0B343 0B346–0B347 0B36C–0B36F 0B38C–0B38D 0B392–0B39D
    0B3A6–0B3F8 144E4–144E7 144EA–144EF 144F2–144F5 1450A–1450F 381C5 396D0–396D1 3B033–3B034
    3B036–3B037 3B039–3B03A 3B03C–3B03D 3B03F–3B040 3B042–3B043 3B045–3B046 3B048–3B049 3B04B–3B04C
    3B04E–3B04F 3B051–3B052 3B054–3B055 3B057–3B058 3B05A–3B05B 3B05D–3B05E 3B060–3B061 3B063–3B064
    3B066–3B06A 3B06C–3B06D 3B06F–3B070 3B072–3B076 3B078–3B079 3B07B–3B07C 3B36E–3B370 3F0CA–3F0CD
    3F0CF 3F0DA–3F0DD 3F0DF 3F0EA–3F0ED 3F0EF 3F0FA–3F0FF 3F10A–3F10D 3F10F 3F11A–3F11F 3F12A–3F12D
    3F12F 3F13A–3F13D 3F13F 3F14A–3F14D 3F14F 3F15A–3F15D 3F15F 3F16A–3F16D 3F16F 3F17A–3F17F
    3F18E–3F18F 3F19A–3F19D 3F19F 3F34A–3F34F 3F35A–3F35F 3F3AA–3F3AD 3F3AF 3F44A–3F44D 3F44F
    3F4FA–3F4FD 3F4FF 3F56E–3F56F 3F5BA–3F5BF 3F5FA–3F5FF 3F61A–3F61F 3F63A–3F63F 3F64A–3F64F
    3F65A–3F65F 3F66A–3F66D 3F66F 3F67F 3F68F 3F69A–3F69F 3F6AA–3F6AF 3F6CA–3F6CD 3F6CF 3F6DF
    3F6EA–3F6ED 3F6EF 3F6FA–3F6FF 3F70A–3F70D 3F70F 3F71A–3F71F 3F73A–3F73D 3F73F 3F75A–3F75D 3F75F
    3F76A–3F76D 3F76F 3F77A–3F77D 3F77F 3F78A–3F78F 3F79A–3F79D 3F79F 3F7CA–3F7CF 3F7DA–3F7DF
    3F7EA–3F7ED 3F7EF 3F80A–3F80F 3F81A–3F81F 3F82A–3F82F 3F83A–3F83F 3F84A–3F84F 3F85A–3F85F
    3F86A–3F86F 3F89E–3F89F 3F98A–3F98D 3F98F 44002–44005 450D8–450DB 45240–45241 45ED4–45ED5
    47832–47833 48228–4822B 48230–48231 48238–48239 48340–48341 48448–48449 48550–48551 48658–48659
    48764–48765 48772–48773 48780–48781 4878E–4878F 4879C–4879D 487AA–487AB 48B9E–48B9F 48BAA–48BAB
    48CD4–48CD7 496A0–496AB 49728–4972B 4A5A8–4A5B0 4C474–4C48A 4C48C–4C4AA 4C4AC–4C4CA 4C4CC–4C4EA
    4C4EC–4C50A 4C50C–4C52A 4C52C–4C54A 4C54C–4C56A 4C56C–4C58A 4C58C–4C5AA 4C5AC–4C5CA 4C5CC–4C5EA
    4C5EC–4C60A 4C60C–4C62A 4C62C–4C64A 4C64C–4C66A 4C66C–4C68A 4C68C–4C6AA 4C6AC–4C6EA 4C6EC–4C70A
    4C70C–4C72A 4C72C–4C76A 4C76C–4C78A 4C78C–4C793 4CC43–4CC44 4CC46–4CC47 4CC63–4CC64 4CC66–4CC67
    4CCC3–4CCC4 4CCC6–4CCC7 4CDF4–4CE13 4D7A8–4D7ED 4D8F2–4D937 4DD1C–4DD1F 4DD24–4DD25 4E09B–4E0A2
    4E0DF–4E0E0 4E0EF–4E0F4 5366A–536A7 536E6–536E7 53726–53727 53766–53768 537C6–537E6 53A42–53B1F
    53C1E–53D85 54370–54371 68491–684A5 6E892–6E893 6E8C2–6E8C3 6E8F2–6E8F3 6E8FA–6E8FB 6E902–6E903
    6E90A–6E90B 6E97A–6E97B 6E982–6E983 6E98A–6E98B 6EA42–6EA43 6EB7A–6EB7B 6EBB2–6EBB3 6EC0A–6EC0B
    6EC12–6EC13 6EC1A–6EC1B 6EC52–6EC53 6EC7A–6EC7B 6ECA2–6ECA3 6ECAA–6ECAB 6ECB2–6ECB3 6ECE2–6ECE3
    6ECFA–6ECFB 6ED0A–6ED0B 6ED62–6ED63 6ED6A–6ED6B 6EDA2–6EDA3 6EDD2–6EDD3 6EDEA–6EDEB 6EDFA–6EDFB
    6EE0A–6EE0B 6EE42–6EE43 6EE4A–6EE4B 6EE52–6EE53 6EE62–6EE63 6EE6A–6EE6B 6EEEA–6EEEB 6EEFA–6EEFB
    6EF02–6EF03 6EF12–6EF13 760B4–76221 777A5–85CE5 86CD4–86D1B 86F50–86F51 8AB20–8AB9B 8AB9F
    A0000–A3E7F A5796–A5797 A57E6–A57E7 A5836–A5837 A5886–A5887 A58D6–A58D8 A5926–A5928 A5976–A5978
    A59C6–A59C8 A5A16–A5A19 A5A66–A5A69 A5AB6–A5AB7 A5B06–A5B07 A5B56–A5B57 A83BC–A83CF A840C–A841F
    A845C–A846F A84AC–A84BF A84FC–A850F A854C–A855F A859C–A85AF A85EC–A85FF A863C–A864F A868C–A869F
    A86DC–A86EF A872C–A873F A877C–A878F A87CC–A87DF A881C–A882F A886C–A8DA7 A8DD0–A8DF7 A8E20–A8E47
    A8E70–A8E97 A8EC0–A8EE7 A8F10–A8F37 A8F60–A8F87 A8FB0–A8FD7 A9000–A9027 A9050–A9077 A90A0–A90C7
    A90F0–A9117 A9140–A9167 A9190–A91B7 A91E0–A9207 A9230–A9257 ABD00–ABD6F AE550–AE579

## Fight

    0A208–0A209 0A20C–0A20D 0A21E–0A21F 0A408–0A409 0A40C–0A40D 0A41E–0A41F 0A608–0A609 0A60C–0A60D
    0A61E–0A61F 0A808–0A809 0A80C–0A80D 0A81E–0A81F 0AA08–0AA09 0AA0C–0AA0D 0AA1E–0AA1F 0AC08–0AC09
    0AC0C–0AC0D 0AC1E–0AC1F 0AE08–0AE09 0AE0C–0AE0D 0AE1E–0AE1F 0B004–0B04B 0B04E–0B04F 0B252–0B26F
    0B27A–0B27D 0B286–0B28F 0B342–0B343 0B346–0B347 0B36C–0B36F 0B38C–0B38D 0B392–0B39D 0B3A6–0B41D
    144E4–144E7 144EA–144EF 144F2–144F7 144FC–14505 1450A–1450F 14520–14521 396D0–396D1 3AF16–3AF17
    3AF19–3AF1A 3AF1C–3AF1D 3F00F 3F01F 3F02F 3F03F 3F04F 3F05F 3F06E–3F06F 3F09A–3F09F 3F0BA–3F0BF
    3F1FA–3F1FD 3F1FF 3F38A–3F38D 3F38F 3F39A–3F39F 3F3DA–3F3DF 3F4CA–3F4CD 3F4CF 3F53A–3F53D 3F53F
    3F54A–3F54D 3F54F 3F55A–3F55D 3F55F 3F56A–3F56D 3F56F 3F57A–3F57D 3F57F 3F58A–3F58D 3F58F
    3F59A–3F59D 3F59F 3F5AA–3F5AD 3F5AF 3F5BA–3F5BF 3F5CA–3F5CD 3F5CF 3F5EA–3F5EF 3F5FA–3F5FD 3F5FF
    3F60A–3F60D 3F60F 3F61A–3F61F 3F62A–3F62D 3F62F–3F63F 44CC0–44CC1 450D8–450DB 45240–45241
    45ED4–45ED5 45EE4–45EE5 47832–47833 48238–48239 48340–48341 48448–48449 48550–48551 48658–48659
    48764–48765 48772–48773 48780–48781 4878E–4878F 4879C–4879D 487AA–487AB 48B9E–48B9F 48BAA–48BAB
    48CD4–48CD5 496A0–496AB 49728–4972B 4B894–4B8AA 4B8AC–4B8CA 4B8CC–4B8EA 4B8EC–4B8F3 4BD63–4BD64
    4BD66–4BD67 4CDF4–4CE0B 4D7A8–4D7D3 4D8F4–4D903 4DD1C–4DD1F 4DD24–4DD25 4DFC9–4DFCC 4E09B–4E0A2
    4E0DF–4E0E0 4E0EF–4E0F4 53560–53567 5356E–535DB 5371E–53853 54370–54371 6EB42–6EB43 6EB4A–6EB4B
    6EB6A–6EB6B 7393C 73950 73A3A 760B4–76222 772D0–772D1 7B1DE–89181 A0988–A098B A09D8–A09DB
    A0A28–A0A2B A0A78–A0A7B A0AC8–A0ACB A0B18–A0B1A A0B68–A0B6A A0BB8–A0BBA A0C08–A0C0A A0C58–A0C5A
    A0CA8–A0CAB A0CF8–A0CFB A0D48–A0D4B A0D98–A0D9B A0DE8–A0DEB A4000–A7E7F A83C0–A83CF A8410–A841F
    A8460–A846F A84B0–A84BF A8500–A850F A8550–A855F A85A0–A85AF A85F0–A85FF A8640–A864F A8690–A869F
    A86E0–A86EF A8730–A873F A8780–A878F A87D0–A87DF A8820–A882F A8870–A888F A88D0–A88DF A8920–A892F
    A8970–A897F A89C0–A89CF A8A10–A8A1F A8A60–A8A6F A8AB0–A8ABF A8B00–A8B0F A8B50–A8B5F A8BA0–A8BAF
    A8BF0–A8BFF A8C40–A8C4F A8C90–A8C9F A8CE0–A8CEF A8D30–A8D3F ABD00–AC0C1 AE590–AE5CF

## Physical VGA planes

Inclusive offsets in the 64 KiB plane address space. These samples used planar mode. The sequencer map mask at each store determines which planes receive the byte.

### Pens

Plane 0 (16,554 distinct bytes)

    0000–3E7F 57D7 5827 5877 58C7 5917–5918 5967–5968 59B7–59B8 5A07–5A08 5A57–5A58 5AA7 5AF7
    83B0–83C7 8400–8417 8450–8467 84A0–84B7 84F0–8507 8540–8557 8590–85A7 85E0–85F7 8630–8647
    8680–8697 86D0–86E7 8720–8737 8770–8787 87C0–87D7 8810–8827 8860–8877 BD00–BD6F E580–E5A9

Plane 1 (16,551 distinct bytes)

    0000–3E7F 5827 5877 58C7 5917 5967–5968 59B7–59B8 5A07–5A08 5A57–5A58 5AA7 83B0–83C7 8400–8417
    8450–8467 84A0–84B7 84F0–8507 8540–8557 8590–85A7 85E0–85F7 8630–8647 8680–8697 86D0–86E7
    8720–8737 8770–8787 87C0–87D7 8810–8827 8860–8877 BD00–BD6F E580–E5A9

Plane 2 (16,561 distinct bytes)

    0000–3E7F 5786 57D6 5826 5876–5877 58C6–58C7 5916–5917 5966–5967 59B6–59B8 5A06–5A08 5A56–5A58
    5AA6 5AF6 5B46 83B0–83C7 8400–8417 8450–8467 84A0–84B7 84F0–8507 8540–8557 8590–85A7 85E0–85F7
    8630–8647 8680–8697 86D0–86E7 8720–8737 8770–8787 87C0–87D7 8810–8827 8860–8877 BD00–BD6F
    E580–E5A9

Plane 3 (16,545 distinct bytes)

    0000–3E7F 5786 57D6 5826 5876 58C6–58C7 5916–5917 5966–5967 59B6–59B7 5A06–5A08 5A56–5A58 5AA6
    5AF6 5B46 83B0–83C7 8400–8417 8450–8467 84A0–84B7 84F0–8507 8540–8557 8590–85A7 85E0–85F7
    8630–8647 8680–8697 86D0–86E7 8720–8737 8770–8787 87C0–87D7 8810–8827 8860–8877 BD00–BD6F
    E580–E581 E583–E584 E586–E587 E589–E58A E58C–E58D E58F–E590 E592–E593 E595–E596 E598–E599
    E59B–E59C E59E–E59F E5A1–E5A2 E5A4–E5A5 E5A7–E5A8

### Gedron

Plane 0 (18,415 distinct bytes)

    0000–3E7F 5797 57E7 5837 5887 58D7–58D8 5927–5928 5977–5978 59C7–59C8 5A17–5A19 5A67–5A69 5AB7
    5B07 5B57 83BC–83CF 840C–841F 845C–846F 84AC–84BF 84FC–850F 854C–855F 859C–85AF 85EC–85FF
    863C–864F 868C–869F 86DC–86EF 872C–873F 877C–878F 87CC–87DF 881C–882F 886C–8DA7 8DD0–8DF7
    8E20–8E47 8E70–8E97 8EC0–8EE7 8F10–8F37 8F60–8F87 8FB0–8FD7 9000–9027 9050–9077 90A0–90C7
    90F0–9117 9140–9167 9190–91B7 91E0–9207 9230–9257 BD00–BD6F E550–E579

Plane 1 (18,410 distinct bytes)

    0000–3E7F 57E7 5837 5887 58D7 5927–5928 5977–5978 59C7–59C8 5A17–5A18 5A67–5A68 5AB7 5B07
    83BC–83CF 840C–841F 845C–846F 84AC–84BF 84FC–850F 854C–855F 859C–85AF 85EC–85FF 863C–864F
    868C–869F 86DC–86EF 872C–873F 877C–878F 87CC–87DF 881C–882F 886C–8DA7 8DD0–8DF7 8E20–8E47
    8E70–8E97 8EC0–8EE7 8F10–8F37 8F60–8F87 8FB0–8FD7 9000–9027 9050–9077 90A0–90C7 90F0–9117
    9140–9167 9190–91B7 91E0–9207 9230–9257 BD00–BD6F E550–E579

Plane 2 (18,407 distinct bytes)

    0000–3E7F 5837 5887 58D7 5927 5977–5978 59C7–59C8 5A17–5A18 5A67–5A68 5AB7 83BC–83CF 840C–841F
    845C–846F 84AC–84BF 84FC–850F 854C–855F 859C–85AF 85EC–85FF 863C–864F 868C–869F 86DC–86EF
    872C–873F 877C–878F 87CC–87DF 881C–882F 886C–8DA7 8DD0–8DF7 8E20–8E47 8E70–8E97 8EC0–8EE7
    8F10–8F37 8F60–8F87 8FB0–8FD7 9000–9027 9050–9077 90A0–90C7 90F0–9117 9140–9167 9190–91B7
    91E0–9207 9230–9257 BD00–BD6F E550–E579

Plane 3 (18,403 distinct bytes)

    0000–3E7F 5796 57E6 5836 5886–5887 58D6–58D7 5926–5927 5976–5977 59C6–59C8 5A16–5A18 5A66–5A68
    5AB6 5B06 5B56 83BC–83CF 840C–841F 845C–846F 84AC–84BF 84FC–850F 854C–855F 859C–85AF 85EC–85FF
    863C–864F 868C–869F 86DC–86EF 872C–873F 877C–878F 87CC–87DF 881C–882F 886C–8DA7 8DD0–8DF7
    8E20–8E47 8E70–8E97 8EC0–8EE7 8F10–8F37 8F60–8F87 8FB0–8FD7 9000–9027 9050–9077 90A0–90C7
    90F0–9117 9140–9167 9190–91B7 91E0–9207 9230–9257 BD00–BD6F E550–E551 E553–E554 E556–E557
    E559–E55A E55C–E55D E55F–E560 E562–E563 E565–E566 E568–E569 E56B–E56C E56E–E56F E571–E572
    E574–E575 E577–E578

### Fight

Plane 0 (17,587 distinct bytes)

    0988–098B 09D8–09DB 0A28–0A2B 0A78–0A7B 0AC8–0ACB 0B19–0B1A 0B69–0B6A 0BB9–0BBA 0C09–0C0A
    0C59–0C5A 0CA8–0CAB 0CF8–0CFB 0D48–0D4B 0D98–0D9B 0DE8–0DEB 4000–7E7F 83C0–83CF 8410–841F
    8460–846F 84B0–84BF 8500–850F 8550–855F 85A0–85AF 85F0–85FF 8640–864F 8690–869F 86E0–86EF
    8730–873F 8780–878F 87D0–87DF 8820–882F 8870–888F 88D0–88DF 8920–892F 8970–897F 89C0–89CF
    8A10–8A1F 8A60–8A6B 8A6D–8A6F 8AB0–8ABF 8B00–8B0F 8B50–8B5F 8BA0–8BAF 8BF0–8BFF 8C40–8C4F
    8C90–8C9F 8CE0–8CEF 8D30–8D3F BD00–C0C1 E590–E5CF

Plane 1 (17,583 distinct bytes)

    0988–098A 09D8–09DA 0A28–0A2A 0A78–0A7A 0AC8–0ACA 0B18–0B1A 0B68–0B6A 0BB8–0BBA 0C08–0C0A
    0C58–0C5A 0CA8–0CAA 0CF8–0CFA 0D48–0D4A 0D98–0D9A 0DE8–0DEA 4000–7E7F 83C0–83CF 8410–841F
    8460–846F 84B0–84BF 8500–850F 8550–855F 85A0–85AF 85F0–85FF 8640–864F 8690–869F 86E0–86EF
    8730–873F 8780–878F 87D0–87DF 8820–882F 8870–888F 88D0–88DF 8920–892F 8970–897F 89C0–89CF
    8A10–8A1F 8A60–8A6F 8AB0–8ABF 8B00–8B0F 8B50–8B5F 8BA0–8BAF 8BF0–8BFF 8C40–8C4F 8C90–8C9F
    8CE0–8CEF 8D30–8D3F BD00–C0C1 E590–E5CF

Plane 2 (17,567 distinct bytes)

    0988–098A 09D8–09DA 0A28–0A2A 0A78–0A7A 0AC8–0ACA 0B18–0B1A 0B68–0B6A 0BB8–0BBA 0C08–0C0A
    0C58–0C5A 0CA8–0CAA 0CF8–0CFA 0D48–0D4A 0D98–0D9A 0DE8–0DEA 4000–7E7F 83C0–83CF 8410–841F
    8460–846F 84B0–84BF 8500–850F 8550–855F 85A0–85AF 85F0–85FF 8640–864F 8690–869F 86E0–86EF
    8730–873F 8780–878F 87D0–87DF 8820–882F 8870–888F 88D0–88DF 8920–892F 8970–897F 89C0–89CF
    8A10–8A1F 8A60–8A6F 8AB0–8ABF 8B00–8B0F 8B50–8B5F 8BA0–8BAF 8BF0–8BFF 8C40–8C4F 8C90–8C9F
    8CE0–8CEF 8D30–8D3F BD00–C0C1 E590–E592 E594–E596 E598–E59A E59C–E59E E5A0–E5A2 E5A4–E5A6
    E5A8–E5AA E5AC–E5AE E5B0–E5B2 E5B4–E5B6 E5B8–E5BA E5BC–E5BE E5C0–E5C2 E5C4–E5C6 E5C8–E5CA
    E5CC–E5CE

Plane 3 (17,567 distinct bytes)

    0988–098A 09D8–09DA 0A28–0A2A 0A78–0A7A 0AC8–0ACA 0B18–0B1A 0B68–0B6A 0BB8–0BBA 0C08–0C0A
    0C58–0C5A 0CA8–0CAA 0CF8–0CFA 0D48–0D4A 0D98–0D9A 0DE8–0DEA 4000–7E7F 83C0–83CF 8410–841F
    8460–846F 84B0–84BF 8500–850F 8550–855F 85A0–85AF 85F0–85FF 8640–864F 8690–869F 86E0–86EF
    8730–873F 8780–878F 87D0–87DF 8820–882F 8870–888F 88D0–88DF 8920–892F 8970–897F 89C0–89CF
    8A10–8A1F 8A60–8A6F 8AB0–8ABF 8B00–8B0F 8B50–8B5F 8BA0–8BAF 8BF0–8BFF 8C40–8C4F 8C90–8C9F
    8CE0–8CEF 8D30–8D3F BD00–C0C1 E590–E592 E594–E596 E598–E59A E59C–E59E E5A0–E5A2 E5A4–E5A6
    E5A8–E5AA E5AC–E5AE E5B0–E5B2 E5B4–E5B6 E5B8–E5BA E5BC–E5BE E5C0–E5C2 E5C4–E5C6 E5C8–E5CA
    E5CC–E5CE
