# Phase 0 addendum — where the far heap is tight

## Save survey

All 34 saves loaded in the plain and OE builds of their own game and in DOSBox 0.74-3 + OE. The 24 SL saves cover the pens (29h) and sewers (28h). All ten Ravager saves are in 32h, including rooms and encounters with different working sets. The minimum settled largest piece was **64,016 bytes for SL + OE** and **82,992 for Ravager + OE**. No settled largest piece fell after the first inventory trip. In Ravager the first checkpoint on `ravager-oberhan-done` included a separate 592-byte heap piece in all three builds. Other areas and longer campaigns can have different minima. [All 34 rows with both checkpoints and piece counts](HEAP-SAVES.md)

Each ranked value is the lower of the two map-open readings, in bytes. Ties are ordered by save name. The sequel names in this ranking omit the common `ravager-` prefix.

| Build | Lowest | Second | Third | Fourth | Fifth | Further ties at fifth |
| --- | --- | --- | --- | --- | --- | ---: |
| ds1 | daughter-freed (85,728) | doorway-blocked-user (85,728) | mikquetzl-dead (85,728) | sewers-entry (85,728) | sewers-worshipper (85,728) | 5 |
| ds1o | daughter-freed (64,016) | mikquetzl-dead (64,016) | sewers-entry (64,016) | sewers-worshipper (64,016) | skull-temple-attack (64,016) | 4 |
| ds2 | after-ambush (114,400) | arslan (115,424) | aurumvorax (115,424) | fayina (115,424) | fayina-key (115,424) | 2 |
| ds2o | after-ambush (82,992) | arslan (84,016) | fayina-key (84,016) | aurumvorax (85,040) | fayina (85,040) | 5 |
| DOSBox SL + OE | legcrusher-fountain-user (93,888) | daughter-freed (95,936) | doorway-blocked-user (95,936) | mikquetzl-dead (95,936) | sewers-entry (95,936) | 6 |
| DOSBox Ravager + OE | after-ambush (69,312) | arslan (70,336) | aurumvorax (70,336) | fayina (70,336) | fayina-key (70,336) | 1 |

The playtest save directory at mod revision `34082fdd` has identical fixture contents to the CI helper revision `7bb5f968`. [Fixture inventory](https://github.com/daaki85/darksun-obsidian-edition/tree/34082fdd5c470ce0598256d18608b99309cd87ac/playtest/saves) Each case used a fresh process and its own copies of the saved slot and companion GFFs. The native run used the [heap soak](HEAP-PROFILE.md#reproducing-the-measurements) with two verified inventory trips. The pre-close probe before the second trip measures the map after the first. In DOSBox, the Loader's heap sampler read the Borland ring and the PSP MCB chain with the map flag set, and the inventory trip had to clear and restore that flag. Ravager uses load:135Bh for the heap words. Its Oberhan save uses slot four. The fountain and skull-temple saves needed their scripted dialogue dismissed before inventory was available. The gross headroom is measured while the pool is live. Closing the view returns its storage, so a small difference between that headroom and 60,000 does not by itself predict an open failure.

## Why Shattered Lands has 31,920 fewer bytes at the pens

The three changes below reconcile the largest piece with the map open on `pens-after-arena`. A second reading after the first inventory trip gave the same numbers. Each run had one free conventional block.

| Change from DOSBox 0.74-3 + OE to Recompiled + OE | Bytes | Largest piece |
| --- | ---: | ---: |
| DOSBox, GOG's shipped MT-32 configuration | | 96,960 |
| Use the same Sound Blaster Pro FM configuration as the measured Recompiled build | −9,216 | 87,744 |
| Lower the PSP from 0192h to 0090h | +4,128 | |
| Place overlays 3, 22 and 51 below A000h (014Ch + 017Fh + 03C2h paragraphs) | −26,832 | 65,040 |

The sound row is a controlled DOSBox rerun with just `SOUND.CFG` changed. The game owned 34,496 paragraphs with MT-32 and 35,072 with FM. An independent walk of the live Borland blocks in the original comparison found two FM blocks of 16,384 and 3,600 bytes against one 10,736-byte block on the MT-32 run. That is 9,248 bytes before the 32-byte difference in unused space at the end of the owned MCB. With the drivers matched, the remaining layout difference is exactly 22,704 bytes.

The low overlays make room for DSCLOG in upper memory. The music reserve (02EFh paragraphs) was at ED11h in DOSBox and F960h in Recompiled. The see-through figure tables (0375h) were at E99Bh and FC4Fh respectively. Both used the HMA at FFFFh for the helper's far buffers. DOSBox also gave VROOMM an 080Eh-paragraph upper overlay buffer at DC03h. Recompiled uses its preplaced overlays. The builder's 0680h upper-memory allowance drives the placement of the low modules. Charging it again would double-count the layout cost.

## What the games allocate and how they fail

| | Shattered Lands | Wake of the Ravager |
| --- | --- | --- |
| Open routine | Resident image 1E013h | Overlay 31, offset 0386h |
| Pool request at every lifted direct caller | 60,000 bytes (EA60h), three callers | 37,600 bytes (92E0h), four callers |
| Pool pointer and map flag in game DS | 1F76h and 1F82h | 2652h and 265Ch |
| Failure diagnostic string in game DS | 1F86h | 2670h |

The caller passes a 32-bit constant. The open routine requests that many zeroed bytes, requests a separate 4,608-byte block, and initializes three graphics handles. It seeds the free extent from the actual size argument. Neither game consults the area, the largest free piece or a sizing table to choose it. A null return from either allocation or a −1 handle branches to the close routine and the diagnostic path. SL goes through overlay 13:0778h and Ravager through overlay 11:0867h to print the error and exit with status 1. The initial open has no retry. The message identifies this group of operations, so a trace must identify which one failed.

Inside an *already open* view the picture allocator can evict and compact, then search again. Ravager also has a no-fit path that closes and reopens the graph with the **same** 37,600-byte request and returns a null pointer for that picture. Both allocators separately reject individual requests larger than their nominal pool. A smaller retry would need to propagate the chosen capacity to the per-picture checks, preserve cleanup of partial opens, and distinguish the primary allocation from a failing companion or graphics handle.

### How much must fit

The indexes below cover the local GOG installs, Ravager CD data, and the prepared OE overrides at the helper revision used by CI. Counts of files scanned were 41 SL and 51 Ravager base/CD files, and 17 and 10 override files respectively. The table gives whole chunk lengths in bytes. Each picture loaded by the map cache must fit in one extent. Assets served on other paths and multiple simultaneously needed pictures make index maxima insufficient to certify a safe cache size.

| Game and index | Largest WALL | Largest BMP | Largest CBMP |
| --- | ---: | --- | --- |
| SL base | 1,033, GPLDATA #3409 (tied) | 55,443, CINE #3. Largest outside CINE is 35,242, SEGOBJEX #2426 | None |
| SL OE overrides | 1,033 | 35,242, SEGOBJEX #2426 | None |
| Ravager base + CD | None | 107,601, RESOURCE #11016. Largest within the allocator limit is **37,573**, OBJEX #2554 | 51,850, CD RESOURCE #11002. Largest within limit is 32,137 |
| Ravager OE overrides | None | 122,030, RESOURC2 #11016. Largest within limit is 36,651 | 32,196, OBJEX2 #2405 |

SL's slot loader (file 25FA6h) looks up WALL or BMP, reads the indexed length, requests one extent and reads the chunk into it. Ravager uses BMP or CBMP. Its whole-picture allocator enforces 37,600 in both mode branches. Consequently the oversized Ravager resources cannot establish a minimum for this allocator. The OE rows describe override files, and untouched base resources remain relevant. A conservative SL experiment using 55,443 as the single-picture floor has at most **4,557 bytes** of gross movement before alignment and co-residency requirements. An unskipped SL intro opened CINE.GFF and at 15.8 s loaded its 55,443-byte BMP #3 through the GFF reader's own guarded allocation (55,444 bytes, map closed). The only direct references to the CINE filename are in overlay 4's cinematic dispatcher. The other two BMPs larger than 35,242 are in CINE as well (#12 and #13). Their use was outside this intro trace. A 35,242-byte experimental floor would gain up to 24,758 bytes gross if all map uses and simultaneous live pictures fit. Ravager's vanilla OBJEX entry leaves **27 bytes** below 37,600. In OBJEX2 the same #2554 is 30,741 bytes, but the largest admissible override still leaves only 949 bytes below the current request. No smaller, useful two-game floor has been demonstrated.

A live slot walk illustrates the co-residency question. After one round trip at the pens, DOSBox + OE and Recompiled + OE both had 26 resident pictures totaling 56,536 bytes. The largest was only 11,757 bytes (#1781). In DOSBox + OE after the Ravager ambush, seven resident pictures used 31,737 bytes before the trip. Afterwards 24 used 36,744 bytes, with a largest picture of 9,518 (#2408). These are observed cache contents. Eviction eligibility determines how much must stay resident together.

Compaction uses the live extent sizes, slot lengths and pool base. The mod's slot walkers follow the slot table and frame offsets. DSCLOG's `CACHE_STORE` bounds its separate backing store. The Loader's `playtest/picstore.py` and `Dresser._slots` use each slot's own length, backing position and guest address. Its SL heap warning does embed a 60,000-byte request plus 4 KiB of margin. A mod-side experiment needs per-game live capacity for that warning and must exercise evictions, pinned pictures, outfits, shadows and see-through figures under both runtimes.

## Why patching three normalizers is insufficient

The proposed selector would keep a stable segment and a 16-bit offset. In both games the Borland helpers at load:0586h and 060Eh adjust huge pointers and load:0431h normalizes both sides of a comparison. Slot relocation also calls load:05CAh. Across both games the corresponding segment shifts occur at load:0436h/043Eh, 05B5h, 05F9h and 0630h/0661h. A second, near comparison at load:07F0h normalizes both operands as well. Intercepting the proposed entries leaves the following independent consumers.

| Consumer | What the code does |
| --- | --- |
| SL compactor, file 262C3h, and Ravager resident image 256ECh | For two pointer differences each routine flattens four operands as `((seg << 4) + off) & 0xFFFFF`. The four segment shifts are SL image 20F40h, 20F5Eh, 20F84h, 20FA3h and Ravager image 25760h, 2577Eh, 257A4h, 257C3h. |
| Common large move called by both compactors | Relative image segments 1559h (SL) and 189Bh (Ravager), offsets 01DCh, 02AEh, 02BDh and 02DBh. It flattens addresses to decide overlap, then divides by 16 and retains the low nibble to rebuild segment:offset for forward and backward copies. |
| DSCLOG picture reads | `shadow_of` and `ghost_draw` each flatten a live slot pointer, add the frame displacement, keep four offset bits and shift the result into ES or DS. The final shifts are at dsclog.asm lines 511 and 24809 in the pinned helper (lifted helper IPs 052Bh and D84Ch). |
| DSCLOG2 picture reads | The same operation occurs in `fig_of`, `ghost_draw` and `fig_record`, at dsclog2.asm lines 501, 653 and 23248 (lifted helper IPs 03ABh, 0564h and BA6Fh). |
| External Loader | `picstore.slots` and `Dresser._slots` form `seg * 16 + off` for guest reads, including matching live bytes to XMS and refreshing outfits. A host-backed pool would need to stay readable and writable through that interface, or publish a resolver that the Loader uses for every affected read and write. |

The audit covered the lifted slot creation, allocation, eviction, slot move and compaction routines, the large move they call, and the mod helpers' frame readers. Outside that path a broader scan also finds two general far-pointer normalizers (SL image 303CCh and 312BAh, Ravager 34DE2h and 35CD4h), an inline DS:SI rebase (SL 34D90h, Ravager 39760h), a relocation-table reader (SL 3695Fh, Ravager 3B27Ch), and a Ravager overlay 27 record walker that rebuilds a far pointer at 00F6h. Their reachability from live pool slots is unproven. The directly observed compactor, helper and Loader operations already rule out the three-hook proposal. A normalized segment can cease to identify its host block before the next hook sees it.

## A 61½-minute route in Shattered Lands + OE

One process ran for 3,690 seconds, delivered all 442 scheduled actions and verified 127 inventory returns from guest close/open transitions. The route started at the slave-pens grate, descended into the sewers, answered the Tari toll, then used the game's load menu to visit the merchant, fire ring, temple gate, warren gate, worshipper and fountain fight. These are different encounters in regions 28h and 29h. Loading fixtures can release memory that an uninterrupted playthrough would keep.

| Map-open checkpoint | Verified inventory returns | Largest piece, first → last (bytes) |
| --- | ---: | ---: |
| Sewers after the toll | 15 | 62,992 → 64,016 |
| Kalzith’s shop, back on the map | 15 | 66,064 |
| After resting at the fire ring | 16 | 65,040 |
| Temple gate | 20 | 64,016 |
| Warren gate | 19 | 64,016 |
| Sewers worshipper | 19 | 64,016 |
| Fountain, on a combat turn | 17 | 65,040 → 66,064 |
| Back on the map after reloading slot eight | 6 | 64,016 → 65,040 |

The merchant's trace matched all 240 selected shop allocation/free events in the earlier screen-verified visit, in the same order and sizes. The rest handler ran once per party member, matching the four-member reference. The game wrote slot eight at 57:46 and recreated the active game data on load at 58:29. The reloaded bytes matched only slot eight of the eight saves on disk.

Across all actions the probe counted 24,577 allocations and 24,530 frees, zero failed nonzero requests and zero invalid heap samples. The largest piece reached a low of 62,992 bytes, and the free memory occupied up to 6 pieces including transitions. The final map was open with 65,040 bytes in its largest piece. The reported 97-minute failure remains unreproduced.

## Decision for Daaki

| Option | Expected benefit | Effort and risk |
| --- | --- | --- |
| Capture a real failing session and fix the allocation that stays live, if found | Can address the reported failure in both runtimes and distinguish a retained allocation from an oversized working set or a failed graphics handle | 1–2 days to identify the owner once a reproducer arrives. Fix and verification depend on the owner. Lowest compatibility risk. |
| Revisit #54's low-overlay placement | The identified layout cost is 22,704 bytes against DOSBox with matched drivers at the pens. Moving all three overlays out of conventional memory would recover up to 26,832 gross bytes there if a suitable upper range exists | 1–3 days to test placement options and both games' UMB needs. Risk to the helper, graphics and music buffers if ranges overlap. Recompiled only. |
| Trial a smaller pool on primary-allocation failure in the mod | Could reopen a view with a slightly smaller working set in either runtime. The SL single-picture bound limits an initial conservative trial and Ravager has almost no margin | 2–4 days to instrument per-picture demand and simultaneous live slots in both games, then a separate patch and gameplay validation if the measured floors permit it. Medium to high risk of missing art or repeated evictions. |
| Host-back this pool using the proposed three hooks | Reject this mechanism. Guest moves, comparisons, helper frame readers and the external Loader can all bypass it | A different design would need comprehensive translation plus a Loader interface and cross-game validation. At least 1–2 weeks for a feasibility study, high compatibility risk. |

My first choice is a real failing trace if one is available. For more Recompiled headroom independent of that failure, the measured low-overlay cost gives a specific target to investigate. A game-side change belongs in the mod and requires both games. Daaki chooses the next step. The request for a failing report is on [PR #56](https://github.com/daaki85/darksun-recompiled/pull/56#issuecomment-7329880185).
