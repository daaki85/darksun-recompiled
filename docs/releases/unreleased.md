# Faster first starts

The first time you choose a game, Dark Sun Recompiled builds its module from your copy.
The builder starts the largest files first. It spends less time compiling unused sound
drivers and reading the Obsidian Edition helpers. The biggest saving is in Wake of the
Ravager with the mod, where one routine previously kept the compiler busy for minutes.

GitHub’s Windows machines measured these ranges with the GCC bundled in the release.

| Build | First build with GCC |
| --- | ---: |
| Either game, plain | 147–205 s |
| Either game with the Obsidian Edition | 214–338 s |
| Character transfer | 44–59 s |

Later starts load the saved module. Updating the mod’s helper or patched game can trigger
another build.
