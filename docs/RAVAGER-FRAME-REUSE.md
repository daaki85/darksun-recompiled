# Keeping Ravager’s world pixels between flips

The experiment keeps a 640×360 indexed image in world coordinates. Each flip shifts it by the measured camera displacement. The native 320×200 centre comes from the game. Each missing edge selects the 320×200 source pages intersecting it. World and object passes use 2E71C and 29CAE in the research lift (2701C and 225AE in the 00A0h layout). Capture reads the current logical page-one segment. A reset starts with four pages.

The comparisons below use the after-ambush Tyr save, alternating clicks at (130,20) and (130,170) every five seconds starting at 27 s. Each independent reference page starts in a child inheriting the same guest RAM, VGA and CPU. Capture restores seekable descriptor positions after the child exits. Reference rendering runs separately from timing.

## Replay

At a moving Tyr checkpoint two processes resumed the same guest. One ran the temporal renderer and one skipped it. A deterministic guest clock started at the same value in each. At the next two CRTC start-address writes the concatenated snapshots compared byte for byte, including conventional and extended memory, CPU, four VGA planes, latches, sequencer, graphics controller, selected indexes, DAC and rendered RGBA frame.

| Following flip | SHA-256 in both processes |
|---|---|
| 1 | `824b63c6d74f9fc091905aff00f82bb39c3562685157f34b1a64a72371f8a392` |
| 2 | `f789db79d0a4aa1b66dc7f1705ec215e750e7dba7daee97cdd220d24cd0cc880` |
