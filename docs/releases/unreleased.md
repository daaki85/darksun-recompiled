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

## Linux x86-64 download

Extract `darksun-recompiled-linux-x64.tar.gz` in a writable folder and run `./dsun`.
Each game builds on first start from your own supported installation.

### Known issues

The Linux download needs SDL2, Python and a C compiler. Use GCC for full speed.
The Obsidian Edition needs NASM and a Python with Tkinter for its Loader window.
Steam libraries on another drive and custom Heroic locations may need an explicit
`--game` path. See [Installing on Linux](https://github.com/daaki85/darksun-recompiled/blob/main/docs/PLAYING.md#installing-on-linux)
for Ubuntu, Fedora and rootless Steam Deck setup.

Steam Deck Desktop Mode has not yet been play-tested on Steam Deck hardware.
