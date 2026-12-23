# Dungeon o'Clock — tile sheet prompt: Cistercian abbey and cloister additions

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock, **additional Cistercian abbey
and cloister tiles** that complement `prompt_zone_abbey.png`. It is a 1-bit tileset: every tile is
drawn in pure black ink on pure white paper and cut out on a transparent background. Read every
rule below before drawing; the sheet is consumed by a program that splits it on an exact 8 x 8 grid
and places the tiles on a 2:1 isometric grid, so a tile that is off the grid or off the scale breaks
the room.

## 1. Output file and grid

- Exactly ONE PNG, **2048 x 2048 pixels**, RGBA.
- Inside it an exact **8 columns x 8 rows grid of equal 256 x 256 px slots**. Slot column 1
  is x 0..255, column 8 is x 1792..2047; row 1 is y 0..255, row 8 is y 1792..2047. The
  top-left corner of a slot is `((col - 1) * 256, (row - 1) * 256)`.
- One tile per slot, the 64 tiles listed in section 5, in that exact order (left to right,
  top to bottom). Do not add, remove, merge, swap or duplicate tiles.
- Every sprite stays completely inside its own slot with at least 8 px of transparent margin
  on all four sides. Nothing may cross a slot border, and nothing from the slot above may
  bleed into the slot below.
- Return only the PNG: no title, no labels, no numbers, no frame, no grid lines, no
  watermark, no legend, no background.

## 2. Colour and line

- Two colours only: **pure black ink #000000** and **opaque white paper #FFFFFF**; every
  other pixel is **fully transparent** (alpha 0).
- No grey, no gradients, no grey hatching, no semi-transparent pixels, no anti-aliasing, no
  soft shadows, no blur, no dithering, no colour.
- White is the lit face of the object and the paper inside a sprite; black is the outline,
  the shadow side and the dark openings; transparent is everything outside the object.
- Style: medieval woodcut / pen-and-ink engraving, bold clean outlines 3-5 px wide, visible
  construction (stone blocks, wood planks, brick coursing), cross-hatching drawn only as
  solid black strokes, no grey washes, no cartoon outlines, no pixel art, no photorealism.
- **Cistercian restraint:** these walls and arcades are plain and unornamented. No painted
  saints, no fleur-de-lis, no heraldry, no Gothic tracery, no foliage in the capitals, no
  carved figures and no gold. Stone joints, plain mouldings and simple geometry only.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera. No perspective, no vanishing point, no tilt, no rotation, no frontal or side
  elevation, no flat face looking at the viewer.
- Vertical edges (wall corners, jambs, posts, table legs, tree trunks) stay **exactly
  vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (north-east direction) or **1 px down for every 2 px to the left** (north-west
  direction). This applies to floor edges, wall bases, wall tops, arch lintels, door
  thresholds, path borders, carpet borders and the sides of every box-shaped prop.
- The visible faces of a box are its top face, its lower-left (south-west) face and its
  lower-right (south-east) face. Never draw the north-facing faces.
- A wall is a vertical extrusion of a cell edge: its jambs are vertical, its base and its top
  run along the 2:1 edge, its left and right ends are vertical.
- Openings (arches, doors, windows) lie **in the plane of the wall**: the opening is cut
  between two vertical jambs, with its lintel parallel to the 2:1 wall top. Never draw a
  doorway, gate, door leaf or arch facing the viewer.
- Direction convention for the panel names: a `_ne` panel stands on the upper-right edge of a
  cell and its base **descends to the right** (upper-left to lower-right); a `_nw` panel
  stands on the upper-left edge and its base **descends to the left** (upper-right to
  lower-left); a `_sw` panel is the same drawing as `_ne` and a `_se` panel the same as
  `_nw`, used on the lower edges of a room. An `_ne` wall and an `_nw` wall are mirror
  images of each other, never rotations.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Cell pivot (the ground point that belongs to the tile): **(128, 192)**.
- Floor diamond of one cell: **128 x 64 px**, centred on the pivot: top corner (128, 160),
  right corner (192, 192), bottom corner (128, 224), left corner (64, 192). Every floor
  tile is exactly this diamond and nothing else; it must reach all four corners with a clean
  edge on the 2:1 lines.
- Wall / arch / door / full-height arcade panel: **72 x 132 px**, standing on a cell edge. The north-east (NE)
  panel occupies x 120..192 and y 64..196: its base runs along the NE edge of the diamond
  from (128, 160) down to (192, 192) and 8 px further up-left to (120, 156); its top is a
  parallel 2:1 line about 96 px above the base; the 8 px overlap past the top corner lets
  neighbouring panels join. The north-west (NW) panel is its mirror image: x 64..136,
  y 64..196, base along the NW edge from (128, 160) down to (64, 192).
- Corner (a NE and a NW wall or arcade bay meeting at the cell's top corner): **128 x 132 px**, box
  x 64..192, y 64..196; its base is the V of the two upper edges (from (64, 192) up to
  (128, 160) and down to (192, 192)) and both faces use the same wall style as the panels.
- Full-height open arcade bay (`arcade_ne`, `arcade_plain_ne`, `arcade_parapet_ne` and their
  `_nw` mirrors): **72 x 132 px**, same box and base line as a wall panel: x 120..192,
  y 64..196 for NE and x 64..136, y 64..196 for NW. The bay has two slender plain stone
  supports at the sides and a thin plain top band, with one **wide open round arch** between
  them. The clear transparent opening is at least **48 px wide** at its widest and at least
  **86 px high** from the base line to its apex, so a walking character (88 px tall) passes
  through; never draw tiny toy arches or a solid wall with narrow slots. The bay must repeat
  seamlessly: no vertical end cap, corner post or rectangular frame line at the ends; the thin
  cornice and base plinth run straight off both ends so adjacent bays overlap into one
  continuous arcade with paired slender columns at each pier. `arcade_corner` is
  **128 x 132 px**, bbox x 64..192, y 64..196, with an open arch on both the NE and NW faces
  and a corner pier. `arcade_parapet_ne/nw` has the same full height, with a solid low stone
  parapet about 22 px high along the base and an open arch above it.
- Low wall / lavatorium trough panel: **72 x 84 px**, standing on a cell edge with the same
  NE or NW base line as a wall panel, but only 84 px high: x 120..192, y 112..196 for NE and
  x 64..136, y 112..196 for NW.
- Low hedge edge pieces: `hedge_low_ne` and `hedge_low_nw` are **72 x 48 px** and stand on
  the NE or NW cell edge with the same base line as a low panel: NE occupies x 120..192,
  y 148..196; NW occupies x 64..136, y 148..196. `hedge_corner` is **72 x 48 px** and turns
  from the NE edge to the NW edge in bbox x 92..164, y 148..196. These are edge pieces, not
  free-standing props.
- Props (furniture, lavatorium, cross, planter, tree, pier...): the footprint is the **2:1
  diamond as wide as the sprite**, centred on pivot (128, 192); its lowest drawn pixel is the
  bottom corner of that diamond, at **y = 192 + floor(w/4)**, and its horizontal centre is
  x = 128. The box is therefore w x h with top-left `x = 128 - floor(w/2)`,
  `y = 192 + floor(w/4) - h`. Examples: a 72-wide bench has its lowest pixel near y 210, a
  96-wide lavatorium near y 216, a 100-wide yew near y 217, and an 84-wide altar or table
  near y 213. The object rises straight up, and its size is the one given in section 5. Keep
  all props at the **same pixel scale**: a bench is small, a lavatorium is tall, a tree is
  big; never enlarge a prop to fill its slot.
- Nothing is drawn inside the slot above the listed box, and the transparent background of
  the slot stays empty.

## 5. The 64 tiles, with their exact size

Each entry is `name WxH (what it is)`. W x H is the sprite's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: arcade_ne 72x132 (full-height open cloister arcade bay, one wide round arch on slender plain stone supports at the sides, thin plain top band, clear opening at least 48 px wide and 86 px high, transparent arch, north-east); arcade_nw 72x132 (the mirror image, north-west); arcade_plain_ne 72x132 (full-height bay with one plain round arch, clear opening at least 50 px wide and 86 px high, open, north-east); arcade_plain_nw 72x132 (the mirror image, north-west); arcade_corner 128x132 (full-height open arcade L corner joining a NE and a NW bay, corner pier and open arches on both faces); cloister_pier 40x96 (free-standing square stone pier with plain plinth and simple capital); arcade_parapet_ne 72x132 (full-height open bay with a solid low stone parapet about 22 px high and one wide round arch above it, north-east); arcade_parapet_nw 72x132 (the mirror image, north-west)
  Row 2: wall_plain_a_ne 72x132 (plain coursed ashlar wall with no niche or image, north-east); wall_plain_a_nw 72x132 (the mirror image, north-west); wall_plain_b_ne 72x132 (plain pale limewashed wall with faint stone joints and a worn base, north-east); wall_plain_b_nw 72x132 (the mirror image, north-west); wall_plain_c_ne 72x132 (plain irregular rubble-stone wall, north-east); wall_plain_c_nw 72x132 (the mirror image, north-west); wall_plain_corner 128x132 (corner joining two plain Cistercian walls, no image and no niche); wall_bench_corner 128x132 (corner joining two plain walls with a built-in stone bench along both faces)
  Row 3: wall_bench_ne 72x132 (plain ashlar wall with a built-in stone bench or sedile along its base, north-east); wall_bench_nw 72x132 (the mirror image, north-west); wall_bench_b_ne 72x132 (plain wall with a deeper two-step stone bench and a shallow blind recess above it, north-east); wall_bench_b_nw 72x132 (the mirror image, north-west); wall_blind_arcade_ne 72x132 (plain wall with a blind arcade of three round arches on slender shafts and plain capitals, north-east); wall_blind_arcade_nw 72x132 (the mirror image, north-west); wall_armarium_ne 72x132 (plain wall with a recessed book cupboard, wooden shelves and a few plain codices, north-east); wall_armarium_nw 72x132 (the mirror image, north-west)
  Row 4: wall_lancet_ne 72x132 (plain wall with a single narrow round-headed lancet window, deep splayed reveal, no tracery, north-east); wall_lancet_nw 72x132 (the mirror image, north-west); wall_oculus_ne 72x132 (plain wall with a small round oculus window high in the wall, simple stone ring, no tracery, north-east); wall_oculus_nw 72x132 (the mirror image, north-west); wall_aumbry_ne 72x132 (plain wall with a small recessed aumbry cupboard and one shelf, north-east); wall_aumbry_nw 72x132 (the mirror image, north-west); door_round_ne 72x132 (closed round-arched oak plank door with iron strap hinges and a plain ring handle, stone arch surround, north-east); door_round_nw 72x132 (the mirror image, north-west)
  Row 5: lavatorium_wall_ne 72x84 (low stone trough basin with three plain spouts against the wall and a small towel recess, north-east); lavatorium_wall_nw 72x84 (the mirror image, north-west); wall_lavatorium_ne 72x132 (plain wall with a tall arched lavatorium niche, stone basin, spouts and towel aumbry, north-east); wall_lavatorium_nw 72x132 (the mirror image, north-west); arch_round_ne 72x132 (open plain round stone arch with voussoirs and no door leaf, transparent opening, north-east); arch_round_nw 72x132 (the mirror image, north-west); arch_double_ne 72x132 (double round-arched opening with a central slender colonnette and two transparent lights, north-east); arch_double_nw 72x132 (the mirror image, north-west)
  Row 6: floor_slab_c 128x64 (third dressed stone slab variant, large slabs with worn joints); floor_slab_worn 128x64 (worn and lightly chipped flagstones); floor_slab_tomb_a 128x64 (ledger slab with an incised cross); floor_slab_tomb_b 128x64 (ledger slab with an incised sword and worn inscription lines); floor_cloister_tile 128x64 (simple medieval cloister tile pattern of lozenges and small quatrefoils); floor_cobble_b 128x64 (irregular rounded cobbles, second variant); floor_grass_b 128x64 (short lawn with a few tufts, second variant); floor_flower_b 128x64 (meadow with small clusters of wild flowers and herbs, second variant)
  Row 7: lavatorium 96x132 (free-standing octagonal stone basin with stepped base, central pillar with spouts and a small plain shingle roof); garth_cross 44x96 (plain stone cross on a stepped plinth, no figure); bench_stone 72x52 (plain stone bench on two block supports); hedge_low_ne 72x48 (low clipped box hedge segment along a cell edge, north-east); hedge_low_nw 72x48 (the mirror image, north-west); hedge_corner 72x48 (low clipped hedge corner turning from the NE to the NW edge); planter_herb 72x48 (low stone planter with culinary herbs); tree_yew 100x140 (dense dark yew tree with a short trunk)
  Row 8: floor_mosaic_abbey 128x64 (plain geometric Cistercian mosaic floor of lozenges and bands); floor_inlay_abbey 128x64 (dressed stone paving with contrasting inlaid bands); floor_checker_abbey 128x64 (plain stone checker paving of two tones); altar_plain_nw_se 84x106 (simple stone altar with a white cloth, a plain cross and two candles, long axis NW-SE); choir_stall_ne_sw 76x100 (plain wooden choir stall with high back, armrest and footboard, long axis NE-SW); choir_stall_nw_se 76x100 (plain wooden choir stall facing the other way, long axis NW-SE); scriptorium_desk_nw_se 84x72 (sloped wooden writing desk with a sheet of parchment, inkwell and quill, long axis NW-SE); abbey_table_nw_se 84x84 (plain heavy trestle table of oak planks, long axis NW-SE)

## 6. What this sheet is

The Cistercian additions for the abbey church, the abbey rooms and especially the cloister. The
cloister has four covered walks with a **full-height open arcade** of slender stone supports
and wide round arches (72 x 132 px bays, open enough for a monk to pass) on the garden side,
with a clear open bay at the middle of each side where the cross path enters the garth, a
**plain outer wall** with stone benches, blind arcades, aumbries and book cupboards, and the
doors of the rooms opening onto the walk. The garth has cross paths, beds, a roofed octagonal lavatorium,
clipped hedges along the garth border in front of the arcades and a yew. The church and the
other abbey rooms use the plain walls, lancets, oculus, round doors, geometric floors, plain
altar, choir stalls, writing desk and trestle table. All the pieces are plain Cistercian
masonry and wood, without painted saints, heraldry or Gothic tracery.

## 7. Hard no list

- No text, letters, numbers, runes, captions, arrows, grid lines, borders or slot frames.
- No characters, creatures, people or monsters in this sheet (they have their own sheets).
- No painted saints, frescoes, fleur-de-lis, heraldic shields, Gothic traceried windows, carved
  figures, foliage capitals or gold in any tile.
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows
  on the background.
- No frontal door, no frontal arch, no face-on wall, no tilted or rotated tile, no two-point
  perspective.
- No floor diamond larger or smaller than 128 x 64, no wall panel wider than 72 px, no prop
  blown up to fill its slot, no tile crossing a slot border.
- No remnant of the row above bleeding into a slot, no stray dots or fragments.
- No extra tiles, no duplicate tiles, no empty slot where a tile is listed.

Return only the PNG.
