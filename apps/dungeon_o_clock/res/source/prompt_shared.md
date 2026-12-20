# Dungeon o'Clock — tile sheet prompt: the shared props

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock, **the props every zone sheet would
otherwise draw again**: the doors and arches, the stairs and platforms, the railings and fences, the columns
and pillars, the lights and fires, the trees and rock, the wells and water, and the odds of every room. It is
a 1-bit tileset: every tile is drawn in pure black ink on pure white paper and cut out on a transparent
background. Read every rule below before drawing; the sheet is consumed by a program that splits it on an
exact 8 x 8 grid and places the tiles on a 2:1 isometric grid, so a tile that is off the grid or off the scale
breaks the room.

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
- Openings (arches, doors, barred doors, portcullises, gates, windows) lie **in the plane of
  the wall**: the opening is cut between two vertical jambs, with its lintel parallel to the
  2:1 wall top. Never draw a doorway, gate, door leaf or arch facing the viewer.
- Direction convention for the panel names: a `_ne` panel stands on the upper-right edge of a
  cell and its base **descends to the right** (upper-left to lower-right); a `_nw` panel
  stands on the upper-left edge and its base **descends to the left** (upper-right to
  lower-left); a `_sw` panel is the same drawing as `_ne` and a `_se` panel the same as
  `_nw`, used on the lower edges of a room. An `_ne` wall and an `_nw` wall are mirror
  images of each other, never rotations.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Cell pivot (the ground point that belongs to the tile): **(128, 192)**.
- Floor diamond of one cell: **128 x 64 px**, centred on the pivot: top corner (128, 160),
  right corner (192, 192), bottom corner (128, 224), left corner (64, 192). Every floor,
  ground, path, river, ploughed and crop tile is exactly this diamond and nothing else; it
  must reach all four corners with a clean edge on the 2:1 lines.
- Rugs: a **100 x 52 px** 2:1 diamond centred on the pivot.
- Wall / arch / door / barred door / portcullis panel: **72 x 132 px**, standing on a cell
  edge. The north-east (NE) panel occupies x 120..192 and y 64..196: its base runs along the
  NE edge of the diamond from (128, 160) down to (192, 192) and 8 px further up-left to
  (120, 156); its top is a parallel 2:1 line about 96 px above the base; the 8 px overlap
  past the top corner lets neighbouring panels join. The north-west (NW) panel is its mirror
  image: x 64..136, y 64..196, base along the NW edge from (128, 160) down to (64, 192).
- Corner (a NE and a NW wall meeting at the cell's top corner): **128 x 132 px**, box
  x 64..192, y 64..196; its base is the V of the two upper edges (from (64, 192) up to
  (128, 160) and down to (192, 192)) and both faces use the same wall style as the panels.
- Low wall / wainscot / railing: **72 x 84 px**; stone fence: **72 x 70 px**; wooden gate:
  **90 x 76 px**; bridge: **128 x 120 px**; platform / plateau: **128 x 128 px**; stairs and
  rock steps: **128 x 160 px**; cliff: **128 x 96 px**. All of them use the same 2:1 base
  lines and the same vertical edges.
- Props (furniture, trees, barrels, columns, statues, wells...): the footprint is centred on
  the pivot, the object's base sits on and slightly in front of the pivot (its lowest drawn
  pixel near y 200-205), it rises straight up, and its size is the one given in section 5.
  Keep all props at the **same pixel scale**: a barrel is small, a column is tall, a tree is
  big; never enlarge a prop to fill its slot.
- Nothing is drawn inside the slot above the listed box, and the transparent background of
  the slot stays empty.

## 5. The 64 tiles, with their exact size

Each entry is `name WxH (what it is)`. W x H is the sprite's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: arch_ne 72x132 (open stone arch, north-east); door_open 72x132 (stone archway with an open plank door); door_barred 72x132 (arched wooden door with iron bars); portcullis 72x132 (iron portcullis in a stone arch); door_studded 72x132 (oak door with iron studs and ring handles); door_curtain 72x132 (stone doorway hung with a curtain); wood_gate 90x76 (wooden garden gate with two leaves); garden_arch 128x130 (stone arch covered in flowers)
  Row 2: stairs_up 128x160 (stone stairs going up); stairs_down 128x160 (stone stairs going down); platform 128x128 (raised stone platform); steps 128x120 (broad stone steps); cliff_steps 128x160 (rock steps cut into a cliff); bridge 128x120 (stone footbridge); hatch 72x84 (serving hatch in a wall); trapdoor 128x64 (iron-bound trapdoor in the floor)
  Row 3: railing_ne 72x84 (wooden railing, north-east); railing_sw 72x84 (wooden railing, south-west); balustrade_ne 72x84 (stone balustrade, north-east); balustrade_sw 72x84 (stone balustrade, south-west); fence_ne 72x70 (stone fence, north-east); fence_nw 72x70 (stone fence, north-west); fence_se 72x70 (stone fence, south-east); fence_sw 72x70 (stone fence, south-west)
  Row 4: column_round 56x124 (round stone column); column_fluted 56x124 (fluted stone column); column_cracked 56x124 (broken column, half height); column_royal 56x140 (fat column with a crown capital); pillar_stone 56x124 (square stone pillar); pillar_wood 56x124 (timber post with an iron band); gate_pillar 72x132 (stone gate pillar with a ball); pedestal 56x96 (stone pedestal for a statue or an urn)
  Row 5: sconce 30x46 (wall candle sconce); lantern 34x54 (hanging iron lantern on a bracket); torch 26x54 (wall torch on a bracket); candelabra 48x94 (floor candelabra with candles); brazier 44x62 (fire brazier on a tripod); brazier_great 56x72 (great fire brazier on a stone bowl); chandelier 60x70 (hanging iron wheel chandelier); candle_stand 40x84 (tall iron candle stand)
  Row 6: oak 130x160 (oak tree); pine 110x150 (pine tree); birch 110x150 (birch tree); tree_dead 110x150 (dead bare tree); tree_yew 100x140 (yew tree); stump 44x36 (cut tree stump); bush 74x48 (leafy bush); boulder 64x36 (boulder)
  Row 7: well_open 130x160 (open stone well with a bucket); well_roofed 130x172 (stone well with a shingle roof); fountain 128x128 (round stone fountain with a central spout); fountain_small 84x96 (small wall fountain with a spout); trough 96x48 (stone water trough); statue 56x128 (standing stone statue on a plinth); sundial 48x64 (sundial on a stone pillar); planter 72x48 (raised stone planter)
  Row 8: barrel 40x54 (wooden barrel); crate 60x68 (wooden crate); chest 92x88 (iron-banded chest); sack 40x40 (sack); basket 36x28 (woven basket); bucket 32x38 (wooden bucket); urn 40x66 (stone urn with a lid); rubble 54x22 (heap of loose stones)

## 6. What this sheet is

The pieces that appear in every zone — the castle, the abbey, the catacombs and the eight new zone
sheets — drawn once here and copied into every pack: the doorway family (open stone arch, open
plank door, barred door, portcullis, studded door, curtained doorway, wooden garden gate and the
flowered garden arch), the stairs and platforms (up, down, the raised platform, broad steps, rock
steps, the stone footbridge, a serving hatch and a trapdoor), railings and fences in NE, SW and SE
with the stone fence in its four directions, stone and fluted columns with the broken one and the
fat royal column, a square pillar, a timber post, a gate pillar and a pedestal, the wall sconce,
the hanging lantern, the wall torch, the floor candelabra, the brazier and the great brazier, a
wheel chandelier and a tall candle stand. The trees are the oak, the pine, the birch, the dead
tree and the yew with a stump, a leafy bush and a boulder. The water family is the open well, the
roofed well, the round fountain with its spout, a small wall fountain, a stone trough, a standing
statue on its plinth, a sundial and a raised planter. The last row is the odds every room repeats:
barrel, crate, iron-banded chest, sack, basket, bucket, stone urn and a heap of rubble.

## 7. Hard no list

- No text, letters, numbers, runes, captions, arrows, grid lines, borders or slot frames.
- No characters, creatures, people or monsters in this sheet (they have their own sheets).
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows
  on the background.
- No frontal door, no frontal arch, no face-on wall, no tilted or rotated tile, no two-point
  perspective.
- No floor diamond larger or smaller than 128 x 64, no wall panel wider than 72 px, no prop
  blown up to fill its slot, no tile crossing a slot border.
- No remnant of the row above bleeding into a slot, no stray dots or fragments.
- No extra tiles, no duplicate tiles, no empty slot where a tile is listed.

Return only the PNG.
