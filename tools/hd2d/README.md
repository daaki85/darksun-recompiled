# The area cutter for the HD-2D view

By ElWardoLoco, Preserver Engine project, under the MIT license (`LICENSE`), with the drawing code of the view (`runtime/wide_hd2d.c`, `wide_hd2d.h` and
`wide_hd2d_shaders.h`). This is its tenth version, of 2 January 2027, with the changes named below.

It reads the original files of Shattered Lands or Wake of the Ravager and makes one file for each area (`hd2d/ds1_41.hda`, `ds2_1.hda`), which the tilted
view draws. It needs nothing else: no converted data and no code of the Preserver Engine.

    python3 make_areas.py --game FOLDER [--mod-dos FOLDER] --out FOLDER [--jobs N] [--check]

`dsun.exe` runs it before a game starts with the view turned on, after the mod's Loader has done its work. It cuts an area when there is no file of it, when the
cutter has changed, or when the pictures or maps it was cut from have. It needs Python 3 with numpy (the release's builder carries 1.26.4:
`tools/fetch_numpy.sh`).

**What may be shared:** everything in this folder. It holds rules and tables of numbers (picture numbers, rows, columns, color numbers), no game art and no game
text. **What may not:** the `.hda` files it makes. They hold the games' art and belong on the player's computer and nowhere else.
`tools/check_release.py` stops a release that has one.

## Changed here

- No scipy: `pictures.py` has the functions in numpy, and the files it makes are the same byte for byte.
- `make_areas.py` in place of `cut_areas.py`, and the files are packed (52 MB for 66 areas, not 700).
- `sides.py`: the wall beside the gate the trainer comes through in the slave pens (41) was cut 8 dots short, and the open gate stood apart from it.
- `hd2d_areas.json`: the lines for the Obsidian Edition's maps.

## Maps of your own

What no rule can tell about an area stands in tables in the program. For maps that a mod adds or changes, add a line to `hd2d_areas.json` in this folder. A line there takes the place of the program's own line for that area. Most maps need none.

    {"ds1": {"raise": {"19": [80, 94, 76, 0]}, "walls": {"46": [8, 16]}, "cliffs": [12]},
     "ds2": {"slab": {"70": [40, 1, 0]}, "cave": [70]}}

| Game | Name | A line holds | For |
|---|---|---|---|
| ds1 | `raise` | first colour, last colour, height, size | rock painted in the ground, known by its colours. Ground that it closes in, up to this size in dots, is raised with it (0: none) |
| ds1 | `slope` | ground tiles | mesas with slanted sides, and the tiles of their slopes |
| ds1 | `ridge` | height | ridges that stand free as thin sheets |
| ds1 | `whole` | left, top, right, bottom | one thing painted in the ground of a ridge area that stands as one piece |
| ds1 | `cliffs` | a list of areas | high ground over low silt |
| ds1 | `walls` | foot, top | how far the wall's foot and its top lie inside its blocked squares at the sides, in dots: 8, 16 in most areas |
| ds1 | `height` | dots | walls that are not 32 high |
| ds2 | `slab` | grey, core, cap | walls whose pieces are raised as one block: how grey a small rim piece may be (0: none belongs to it), 1 if black is the core, 1 if the top is painted in the ground |
| ds2 | `cave` | a list of areas | cave rock painted in the ground |
| both | `flat` | picture numbers | painted slopes, stairs and other drawings of the ground that must lie flat. Shattered Lands: laid one over the other in the order of the list |

In the program these are `RAISE`, `SLOPE`, `RIDGE`, `WHOLE`, `CLIFFS`, `PAD`, `HH`, `SOLID`, `CAVE` and `LIE`. A mistake in the file stops the run and says what is wrong.

## The files

| File | What it does |
|---|---|
| `make_areas.py` | the command (ours): which areas have to be cut, and the progress window's lines |
| `pictures.py` | the few functions of scipy's that the cutter uses, in numpy alone (ours; `test_pictures.py` tries them) |
| `lists.py` | reads `hd2d_areas.json` |
| `game_files.py` | reads the original files; its heading describes each format. Checked against Recompiled's `picture_unpack.h` (MIT) |
| `source.py` | how the other files name a picture, a layer or an object |
| `cut.py` | cuts an area: `sl()` for Shattered Lands, `wake()` for Wake of the Ravager. Tables at the top of each part |
| `kit.py`, `walls3.py`, `sides.py`, `solid.py`, `heights.py`, `fixes.json` | Shattered Lands' walls: where they are, their height, their caps, faces and sides |
| `kitw.py` | the same for Wake of the Ravager's wall pictures |
| `cliff.py`, `raise_.py`, `terrain.py` | cliffs, rocks, mesas and ridges |
| `groups.py`, `shape.py`, `folds.txt` | which pictures are one object, and which of its rows stand up or lie flat |
| `unshadow.py`, `shadowtest.py` | takes the painted wall shadows out of Shattered Lands' floors |
| `anim.py` | which objects move or walk; the game draws those itself |
| `pack.py` | writes the `.hda` file, with its lights |

## Mended in the second version

| Areas | What |
|---|---|
| Shattered Lands 2 to 5 | the rims of the cliffs over the silt; a slit in the statue in 2 |
| 7, 8 | the red mesas: thin dark slivers, ragged feet, corners and slanted sides, faces that leave the map |
| 9, 10, 18, 20 | dark rock cut off at the map's edge |
| 15, 31 | the pink ridges stand as free sheets with their pale tips; the great skull in 15 stands as one piece; wall ends in 31 |
| Wake 65, 66 | cliff edges; house walls are no longer taken for cliffs; the black rooms stay flat and black |
| Wake 1, 51, 52, 54 to 59, 61, 62, 67, 69 | pieces of one object share one ground height |

## Since the second version

- People are no longer cut into an area's file: the game says where they stand. Before, some were drawn twice once the game had moved them.

Files cut before this should be cut again.

## Mended in the third version

44's floor, walls that sink straight, cliffs in 2, 7, 8 and 65, wall ends, the carpet in 45, the water channel in 40, Wake 51, 54, 57, 59, 63 and 66.

## Mended in the fourth version

The pale squares in 44, the side door in 41, house corners in Wake 50, the terraces in 52, strips of floor in 54 and 56, the rubble in 69. Walls sink only as far before the party as they can hide somebody (in `wide_hd2d.c`).

## Mended in the fifth version

The rubble in Wake 69, the order of wall pieces that lie in one plane, sand along walls in 3 and 11.

## Mended in the sixth version

The red mesas, Shattered Lands 7 and 8, found by the person in a speed test. Only those two areas change (with the Obsidian Edition also 36, by a few dots at the map's lower edge). The program stays as it is: only the cutter is new, and these areas are cut again.

- Where a rim hides the foot of a cliff, the cliff's lower part wore the sand before the rim. Each column of painted rock is now read from above to below: a rim leads one step up, a tall face one step down, and the face goes on behind the rim in rock.
- The small mesas are only as high as their faces are painted. They had the height of the large ones, which tore a hole in their tops (a dark patch with straight edges) and sank the plants on them.
- Cliffs and slanted sides that leave the map, and the ragged ends of cliffs: no slabs, slivers or slits.

## Mended in the seventh version

Cliffs: Shattered Lands 2, 3, 4, 5 and Wake 65, 66 change.

- Shattered Lands 4 and 5 (and 2 at its lower edge): mesas that stand one step above the high ground sat in a trench with silt round them. They are built as raised ground now, and what hangs on their faces hangs in front of them.
- Shattered Lands 2 to 5: the low ground ended 64 rows short of the map's upper edge, so bushes hung in the air there. Stones painted over the foot of a cliff are ground again (they were pale squares beside the cliff's end). The rock at the upper edge of 2 stands on the ground.
- Wake 65 and 66: slits and loose pieces along the cliffs' edges, upright threads, and bright sand in the silt that stood up as a cliff.

## Mended in the eighth and ninth versions

Shattered Lands 2, 3, 4, 5, 7, 8 and Wake 50, 65, 66 change.

- Shattered Lands 2 to 5, a dark corner at cliffs' left ends: the bit of high ground between the rim's last stones and the face was taken for rock. The thin light spikes along slanted cliff edges are gone with it.
- Shattered Lands 2, the gaps near 80, 68: fifteen pictures there paint an opening in the cliff with shaded sand in it, and they stood up as cards. The cliff has a real opening now, with the low ground going on behind it and a shadow of its own (table `OPEN` in `cut.py`; changed here: picture 83, the foot of the statue above, is not one of them).
- Shattered Lands 4, the seam near 82, 46 and the dark patch near 66, 92: the narrow end of a mesa's top was left down, and a face whose foot is hidden was too low.
- Shattered Lands 7, two plants half hidden at 38, 40 and 46, 86: what is painted over the cliff beside it is brought before the cliff, and keeps its place in the original view.
- Wake 66, light slits along the cloud: short bits of rock beside the high ground stood alone at the bottom. They hang at the top now, as painted.
- Wake 50, near 119, 87: an inner wall came out through the wall before it. A wall that runs up the map now ends at the foot of a wall that is painted over it.

## Mended in the tenth version

23 areas of Shattered Lands change (2, 3, 4, 5, 7, 8, 11, 13, 14, 15, 26, 27, 28, 30, 31, 33, 35, 39, 40, 42, 43, 44, 45); with the mod 27 (not 33 and 35, and
1, 12, 22, 24, 46 and 48 too). None of Wake's.

- About 270 things in 14 maps hung far too high above the map, out of sight (most in 11, 14, 26 and 45). In ten maps that also made walls sink all the way down the map, not only near the party.
- 7: the plant near 122, 86 is whole. Cactuses and other tall plants (about 250, in ten maps) throw a whole shadow, with no gap in it.
- 7 and 8: about 35 thin spikes at the rims and the notch near 124, 41.
- 14: the tunnel of ribs, pale strips beside walls, holes in walls. Changed here: a short wall beside a door, where another wall runs on past it, keeps its last row (`ends` in `sides.py`; near 9, 62 and 13, 62 only the door's posts were left).
- 42: the fence's sides stand straight, and the shadow painted in the sand is gone.

## What is left

- Wake 65, near 46, 15: a cliff's corner ends in a straight edge, with two thin lines below it.
- Wake 61, near 57, 39: a pale frame one dot wide round a rock. Wake 54: thin upright orange lines at side walls.
- Shattered Lands 14, near 48, 52: a small pale patch beside a wall. 8, near 59, 12: short thin lines beside a cliff's corner.
- Tyr: sacks at a wall's foot are cut off when the wall hides them.
- Without the mod, outdoors: the painted shadow is still there beside the new one in some maps.

By ElWardoLoco, Preserver Engine project, for Dark Sun Recompiled, under the MIT license (`LICENSE`): this cutter and the drawing code.
