# What's new since the 0.1.3 alpha

CHANGELOG.md has every change. The main ones:

- **The wide view.** Both games show a 16:9 map: the game's map at 3x around the original view,
  with the interface centred. The mouse wheel zooms it in five steps (2x to 5x). Talks, the
  inventory, shops and character creation have wide layouts; every other window shows over the
  darkened map, and the map glides evenly as it scrolls. `DS_WIDE=0` gives the original 4:3 picture.
- **The item parchment.** An open item shows its rows (Value, Hands, Material, Small / Large, Hit,
  Charges), and with the Obsidian Edition's Loader its kind, its trait and a line on what it is.
- **The Loader's Game window size.** Started from the Obsidian Edition's Loader, the window takes
  the size chosen there, or full screen.
- **Fixes**: Adrenalin Control in Wake of the Ravager with the mod, Kalzith's shop in Shattered
  Lands with the mod, keypad digits in talks, and a wide map that could freeze the window.
- **A Linux download** (below).

# Faster first starts

The first time you choose a game, Dark Sun Recompiled builds its module from your copy.
The builder starts the largest files first. It spends less time compiling unused sound
drivers and reading the Obsidian Edition helpers. In both games the builder now skips the helper’s data buffers.
Compiling those buffers as a routine used to take minutes in modded Wake of the Ravager.

GitHub’s Windows machines measured these ranges with the bundled GCC and Obsidian Edition 2.20.3.

| Build | First build with GCC |
| --- | ---: |
| Shattered Lands | 111–202 s |
| Wake of the Ravager | 120–222 s |
| Shattered Lands with Obsidian Edition | 207–334 s |
| Wake of the Ravager with Obsidian Edition | 158–275 s |
| Character transfer | 37–59 s |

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
