# Prototypes: Shattered Lands' wall tops and shadows in Tyr

Scripts from the 2026-11-20 trials (docs/research/FIGURES.md, "Wall tops and shadows"), kept as they ran.
They read the owner's installs at fixed paths (`/tmp/playtest/inst`, `/tmp/playtest/rav`, the
test copy `/tmp/playtest/ravsl`) and take `tools/` on their path for `sl_figures`. Not yet folded
into `sl_figures.py`.

- `tops.py`: refills a wall picture's top with SL tiles (ashlar: the arena district's tiles 5
  and 43), aligned on 16; thin pieces (24 wide or less) are all top; roofed walls are left alone.
- `build_tops.py SRC_DIR OUT_DIR [nosquash]`: applies it to every structure Tyr places, after
  `sl_figures.py squash` (SRC_DIR is the squash's output), or at full height with `nosquash`.
- `bakeshadow2.py OBJEX_IN RGN_IN OBJEX_OUT RGN_OUT`: bakes each structure's cast shadow into its own
  picture (its outline offset 10 right, 6 down, near-black) in **one global checkerboard**: a
  shadow pixel only where its screen x + y is even. A picture placed at both pixel parities gets a
  copy with the other phase (BMP 5001 on) and its odd placements a copy of their object (OJFF 32100
  on), set in the region's ETAB. Use after `build_tops.py`, with the squash's region file.
- `bakeshadow.py`: the first version (each picture its own phase): overlapping shadows came out
  solid. Superseded by `bakeshadow2.py`.
- `gffr.py`: rewrites a GFF whose index is ranged (OBJEX.GFF): chunks re-pointed or added (new ids
  after the last of their type, as a new run; the type's offset table in its GFFI chunk rewritten).
  Checked: an unchanged rewrite reads back the same; adding changes only the two offset tables.
- `gffw.py`: rewrites a GFF with chunks added (a new index after the data); checked to read back
  unchanged with no changes.
- `shadows.py`: **don't use**: it read the map 112 wide (it is 128 wide, 98 rows: docs/research/FIGURES.md)
  and wrote shadow tiles into `GMAP`, which turned out to be per-cell
  flags (0, 64, 192), not the drawn tile map. The ground is `MAP `: docs/research/FIGURES.md, "How WR draws its ground".
- `frame.py`: `exact_frame` rebuilds the 320x200 frame, as palette numbers, from a DOSBox grab.
- `groundshadow.py OBJEX RGN OUT_RGN [DX DY]`: **the shadows SL's way**, drawn into the region's
  ground map: each structure's outline cast 12 right and 8 down, what any object covers left out, each
  shadowed cell given a darkened copy of its tile (SL's shadowed floor: lightness x 0.73, a + 11,
  b x 0.82) in 8-pixel blocks. The 255-tile limit decides: the most common (tile, shadow) pairs get
  tiles, others take the nearest shape of the same tile or stay unshadowed. Use with `build_tops.py`'s
  OBJEX (no baked shadows) and the squash's region file. Supersedes `bakeshadow2.py` for Tyr.
- `region.py`: `draw(game, region, box)` draws any region of either game, ground and objects.
- `metrics.py`: the per-region measurements of the second comparison (docs/research/FIGURES.md);
  it reads `tools/` from a fixed path of the session it ran in.
- `thickwalls.py RGN_IN RGN_OUT [sl | wr:PIC:X:Y]`: **thick walls, SL's way**: every wall cell (`GMAP` 192: two cells
  wide, though WR draws its walls as thin strips) gets an SL ashlar top tile (the arena district's 5
  and 43), with a darker edge line where the wall meets open ground; 31 new tiles for Tyr. Use on the
  regrade's region file with `build_tops.py ... nosquash`'s OBJEX (heights as WR's). `wr:PIC:X:Y` takes
  the tops from WR's own art instead: a 16x16 square of picture PIC (Tyr: `wr:343:0:17`, a wall piece's
  top with no ornament).
- `cellshadow.py RGN_IN RGN_OUT [DX DY]`: **shadows along the wall cells**: each wall cell's square
  cast 12 right and 8 down onto the open cells beside it, darkened as SL's shadowed floor. A cell's
  shadow depends only on its west, north and north-west neighbours, so the edges are straight. Tyr:
  1,540 cells, 131 tiles (to 255); 12 cells go without for want of tile numbers.

# Prototypes: Wake of the Ravager's figures in Shattered Lands' style

Scripts from the figure work (docs/research/RAVAGER-FIGURES.md), kept as they ran; they read the
same fixed paths. Each says more in its own docstring.

- `people_dress.py`: Shattered Lands people dressed as their Ravager counterparts, palette number for
  palette number, as the mod makes its half-elves; its data is `people-dress.json` (the bodies' parts
  and each person's dress); `dress/A.json` to `F.json` are six batches of bodies and dress from the
  work, which no script reads.
- `halfelf_dress.py`: Ravager's people on the mod's half-elf bodies, with each person's colours.
- `flayer.py`: a mind flayer's face tentacles drawn on a dressed figure.
- `weapons_draw.py`: a weapon (the miners' pick) drawn into a dressed figure's hands with the
  Loader's gear drawing.
- `receptionist.py`: picture 2424's single 27-pose bank from the dressed 2408.
- `draw_people.py`: nine Ravager people drawn new in Shattered Lands' style on the mod's party bodies.
- `build_review_figures.py BASE OUTPUT`: builds the 18 reviewed Ravager figures on an OBJEX.
- `import_catalogue.py CATALOGUE BASE_DIR OUT_DIR [STOCK_DIR]`: puts the approved redraws of the
  mod's figure catalogue into a copy of the game's files and checks them.
- `figure_catalogue.py OURS_OBJEX PARTY_OBJEX OUT_DIR`: every changed figure as shipped, its SL match
  and ours, from every side.
- `figure_table.py ...`: the before-and-after table's pictures (into the git-ignored
  `docs/img/ravager-figures/`); `people-proposals.json`, `people-restyle.json` and
  `creatures-batch1.json` are among its inputs.
- `compare_versions.py OUT.png "Label=OBJEX" ... -- WR_PICTURE ...`: versions of figures side by
  side, with a party figure for scale.
- `own/`: a figure drawn from scratch (the jann): `rig.py` (skeleton and body), `poses.py`,
  `paint.py` (the body made into a frame), `lines.py` (clean pixel-art edges), `sheet.py` (the
  sheets beside WR's and SL's figures), and `look.py`, `measure.py`, `variants.py` for the eye.
- `restyle/`: Ravager's own art restyled into SL's style (`restyle.py`), with its walks and stands
  (`walk6.py`, `golem4.py`, `loosen.py`, `moves.py`, `figure_walks.py`, `knight_melee.py`) and
  `compare.py`; its `SUMMARY.md` says what was tried. `common.py` and `_rs.py` are the helpers they
  import, `party_target.json` and `wr_steady.json` their inputs, and `earlier/` the superseded versions and
  the session's own scripts ([its README](restyle/earlier/README.md)).
