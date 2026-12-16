# First-build times

How long a player's first build of each game took, kept as a dated record. The player's guide
([PLAYING.md](../PLAYING.md#the-first-start-building-the-game)) gives only a short expectation,
since the times change with the computer, the release and the mod's helper.

## On GitHub's Windows machines, Obsidian Edition 2.20.3

From starting the builder to finishing the module, with the bundled GCC (moved here from
PLAYING.md on 16 December 2026):

| Build | First build with GCC |
| --- | ---: |
| Shattered Lands | 111–202 s |
| Wake of the Ravager | 120–222 s |
| Shattered Lands with Obsidian Edition | 207–334 s |
| Wake of the Ravager with Obsidian Edition | 158–275 s |
| Character transfer | 37–59 s |

Later mod releases have bigger helpers. Since the 0.2.5 alpha the few giant routines in them are
compiled with lighter optimization, which halved a Shattered Lands build with the mod on a 4-core
Linux PC (5:19 to 2:38).

The 0.2.0 alpha's release notes keep their own dated comparison
([v0.2.0-alpha.md](../releases/v0.2.0-alpha.md)).
