# Dungeon o'Clock — tile sheet prompt: the royal garden

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock, **additional royal-garden tiles**
that complement `prompt_zone_courtyard.png` (the garden pack of the walled garden east of the forest
clearing). It is a 1-bit tileset: every tile is drawn in pure black ink on pure white paper and cut out on
a transparent background. Read every rule below before drawing; the sheet is consumed by a program that
splits it on an exact 8 x 8 grid and places the tiles on a 2:1 isometric grid, so a tile that is off the
grid or off the scale breaks the room.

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
  construction (ashlar blocks, moulded stone, wood planks, leaded stone rims, clipped leaves
  drawn as solid small scallops), cross-hatching drawn only as solid black strokes, no grey
  washes, no cartoon outlines, no pixel art, no photorealism.
- **Royal garden taste:** formal and calm — symmetrical stonework, moulded plinths, carved
  rims, balanced proportions. One small fleur-de-lis or shield on the obelisk, the gate pillar
  and the great fountain is welcome; no figures, no saints, no scenes, no busy ornament.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera. No perspective, no vanishing point, no tilt, no rotation, no frontal or side
  elevation, no flat face looking at the viewer.
- Vertical edges (wall corners, jambs, posts, columns, plinths, tree trunks) stay **exactly
  vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (north-east direction) or **1 px down for every 2 px to the left** (north-west
  direction). This applies to floor edges, wall bases, wall tops, arch lintels, gate
  thresholds, path borders, basin rims, the sides of every box-shaped prop and the top and
  bottom contours of every basin, pool and fountain.
- The visible faces of a box are its top face, its lower-left (south-west) face and its
  lower-right (south-east) face. Never draw the north-facing faces.
- A wall or a hedge is a vertical extrusion of a cell edge: its jambs are vertical, its base
  and its top run along the 2:1 edge, its left and right ends are vertical.
- Openings (arches, gates) lie **in the plane of the wall**: the opening is cut between two
  vertical jambs, with its lintel parallel to the 2:1 wall top. Never draw a gateway, a gate
  leaf or an arch facing the viewer.
- A round object (fountain, basin, urn, column, topiary, statue plinth) is a **circle in the
  ground plane**: its footprint is a 2:1 ellipse, twice as wide as it is deep on the screen,
  and a ring drawn on it is a 2:1 ellipse, never a circle and never an upright oval.
- Direction convention for the panel names: a `_ne` panel stands on the upper-right edge of a
  cell and its base **descends to the right** (upper-left to lower-right); a `_nw` panel
  stands on the upper-left edge and its base **descends to the left** (upper-right to
  lower-left); a `_sw` panel is the same drawing as `_ne` and a `_se` panel the same as
  `_nw`, used on the lower edges of a room. An `_ne` panel and an `_nw` panel are mirror
  images of each other, never rotations.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Cell pivot (the ground point that belongs to the tile): **(128, 192)**.
- Floor diamond of one cell: **128 x 64 px**, centred on the pivot: top corner (128, 160),
  right corner (192, 192), bottom corner (128, 224), left corner (64, 192). Every floor,
  gravel, water, channel and bed tile is exactly this diamond and nothing else; it must reach
  all four corners with a clean edge on the 2:1 lines.
- Wall / hedge / arch / gate / balustrade panel: **72 x 132 px**, standing on a cell edge.
  The north-east (NE) panel occupies x 120..192 and y 64..196: its base runs along the NE
  edge of the diamond from (128, 160) down to (192, 192) and 8 px further up-left to
  (120, 156); its top is a parallel 2:1 line about 96 px above the base; the 8 px overlap
  past the top corner lets neighbouring panels join. The north-west (NW) panel is its mirror
  image: x 64..136, y 64..196, base along the NW edge from (128, 160) down to (64, 192).
  A low panel (low wall, balustrade, railing) is **72 x 84 px** on the same base line.
- Corner (a NE and a NW panel meeting at the cell's top corner): **128 x 132 px**, box
  x 64..192, y 64..196; its base is the V of the two upper edges (from (64, 192) up to
  (128, 160) and down to (192, 192)).
- A garden arch that spans a whole cell on its own (the flowered arch, the footbridge):
  **128 x 130 px** and **128 x 120 px**, centred on the pivot, the two feet of the arch
  standing on the left and right corners of the floor diamond and the crown rising over the
  middle.
- Props (fountain, well, statue, urn, column, topiary, bench, pot, planter, tree, bush):
  the footprint is centred on the pivot, the object's base sits on and slightly in front of
  the pivot (its lowest drawn pixel near y 200-205), it rises straight up, and its size is
  the one given in section 5. Keep all props at the **same pixel scale**: a pot is small, a
  column is tall, a tree is big; never enlarge a prop to fill its slot.
- Nothing is drawn inside the slot above the listed box, and the transparent background of
  the slot stays empty.

## 5. The 64 tiles, with their exact size

Each entry is `name WxH (what it is)`. W x H is the sprite's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: lawn 128x64 (mown lawn); lawn_daisy 128x64 (lawn with daisies); gravel_fine 128x64 (raked gravel with fine rake lines); gravel_coarse 128x64 (coarse gravel); cobble_round 128x64 (round cobbles); flagstone 128x64 (big stone slabs); marble_checker 128x64 (pale marble checker paving); kerb 128x64 (stone kerb edge)
  Row 2: path_straight 128x64 (gravel path straight across the cell); path_corner 128x64 (gravel path turning a corner); path_t 128x64 (gravel path T junction); path_cross 128x64 (gravel path crossroads); parterre_box 128x64 (clipped box parterre); parterre_flower 128x64 (flower parterre); flower_border 128x64 (mixed flower border); herb_bed 128x64 (kitchen herb bed)
  Row 3: water_still 128x64 (still water); water_ripple 128x64 (rippling water); water_lily 128x64 (water with lily pads); basin_rim 128x64 (moulded stone rim of a pool); rill_straight 128x64 (narrow stone water channel across the cell); rill_corner 128x64 (the channel turning a corner); mosaic_floor 128x64 (mosaic paving); gravel_ring 128x64 (gravel ring of a round path)
  Row 4: hedge_ne 72x132 (clipped hedge wall, north-east); hedge_nw 72x132 (clipped hedge wall, north-west); wall_stone_ne 72x132 (ashlar garden wall, north-east); wall_stone_nw 72x132 (ashlar garden wall, north-west); wall_corner 128x132 (corner joining a NE and a NW wall); low_wall_ne 72x84 (low moulded garden wall, north-east); balustrade_ne 72x84 (stone balustrade, north-east); balustrade_sw 72x84 (stone balustrade, south-west)
  Row 5: arch_round_ne 72x132 (round stone arch, north-east); arch_round_nw 72x132 (round stone arch, north-west); arch_double_ne 72x132 (twin stone arch with a mullion, north-east); arch_double_nw 72x132 (twin stone arch with a mullion, north-west); arch_flowered 128x130 (pergola arch covered in roses, spanning the cell); trellis 72x120 (rose trellis panel); gate_iron_ne 72x132 (open iron gate in a stone arch, north-east); gate_pillar 72x132 (stone gate pillar with an urn on top)
  Row 6: fountain 128x128 (the great fountain: tiered round basin, spout and water); fountain_small 84x96 (wall fountain spouting into a basin); basin_low 76x44 (low stone basin of water); sundial 48x64 (sundial on a stone pillar); statue 56x128 (classical garden statue on a plinth); obelisk 56x132 (stone obelisk on a base); urn 40x66 (stone urn with a plant); column_round 56x124 (moulded stone garden column)
  Row 7: bench_stone 64x54 (stone garden bench); bench_wood 64x54 (wooden garden bench); topiary_ball 60x96 (clipped topiary ball on a stem); topiary_cone 60x112 (clipped topiary cone); pot_flowers 36x44 (terracotta pot of flowers); planter_stone 72x48 (raised stone planter); birdbath 44x84 (stone birdbath on a stem); hedge_low 64x44 (low clipped hedge block)
  Row 8: tree_cypress 88x180 (tall narrow cypress); tree_lime 130x160 (lime tree); tree_yew 100x140 (yew tree); tree_blossom 120x150 (fruit tree in blossom); bush_rose 74x48 (rose bush); bush_lilac 74x48 (flowering shrub); pool_steps 128x130 (three stone steps down to a pool); wheelbarrow 64x46 (gardener's wheelbarrow)

## 6. What this sheet looks like

A royal garden in the formal manner: an ordered paradise of mown lawn, raked gravel, cobbles, big
flagstones and pale marble checker, with a gravel path in four pieces (straight, corner, T and
cross), a clipped box parterre, a flower parterre, a mixed flower border and a herb bed. Water runs
through it: still water, rippling water, water with lily pads, a moulded stone pool rim, a narrow
stone channel straight and turning a corner, a mosaic floor and the gravel ring of a round path.
The garden is enclosed and overlooked in equal measure: clipped hedge walls NE and NW, ashlar garden
walls NE and NW, the wall corner, a low moulded wall, stone balustrades NE and SW. It is entered
under stone: a round arch NE and NW, a twin arch with a mullion NE and NW, a rose-covered pergola
arch spanning a cell, a rose trellis panel, an open iron gate in a stone arch and a gate pillar
carrying an urn.

The middle of the sheet is water and stone: the great fountain — a tiered round basin with its spout
and water — a wall fountain spouting into a basin, a low stone basin, a sundial on a pillar, a
classical statue on a plinth, an obelisk on its base, a stone urn with a plant and a moulded column.
Around it stand a stone bench and a wooden bench, a topiary ball on its stem, a clipped topiary
cone, a terracotta pot of flowers, a raised stone planter, a stone birdbath and a low clipped hedge
block. The last row is green: a tall cypress, a lime, a yew, a fruit tree in blossom, a rose bush, a
flowering shrub, a short flight of stone steps down to a pool, and the gardener's wheelbarrow.

Reading the sheet from the first slot to the last, the eye must find one garden and not a catalogue:
the same stone, the same mouldings, the same clipped leaf, and every object standing on the same
ground line.

## 7. Hard no list

- No text, letters, numbers, runes, captions, arrows, grid lines, borders or slot frames.
- No characters, creatures, people, animals or monsters in this sheet (they have their own sheets).
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows
  on the background.
- No frontal gate, no frontal arch, no face-on wall, no tilted or rotated tile, no two-point
  perspective.
- No round basin, pool, urn or column drawn as a circle or as an upright oval: a round foot is a
  2:1 ellipse on the ground.
- No floor diamond larger or smaller than 128 x 64, no panel wider than 72 px, no prop blown up to
  fill its slot, no tile crossing a slot border.
- No remnant of the row above bleeding into a slot, no stray dots or fragments.
- No extra tiles, no duplicate tiles, no empty slot where a tile is listed.
- No gold, no painted scenes, no saints, no heraldic beasts, no busy baroque scrollwork.

Return only the PNG.
