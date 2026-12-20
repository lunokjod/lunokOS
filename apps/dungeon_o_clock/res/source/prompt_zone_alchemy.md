# Dungeon o'Clock — tile sheet prompt: zone "alchemist laboratory"

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock, zone "alchemy". It is a
1-bit tileset: every tile is drawn in pure black ink on pure white paper and cut out on a
transparent background. Read every rule below before drawing; the sheet is consumed by a
program that splits it on an exact 8 x 8 grid and places the tiles on a 2:1 isometric grid,
so a tile that is off the grid or off the scale breaks the room.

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

  Row 1: brick_a 128x64 (dark brick paving); tile_a 128x64 (worn flagstones); tile_b 128x64 (cracked flags); slab 128x64 (stone slabs); mosaic_circle 128x64 (round mosaic with a circle and star); inlay_circle 128x64 (inlaid circle with a star); wood 128x64 (dark wooden boards); dirt 128x64 (packed dirt)
  Row 2: rug_checker 100x52 (checkerboard rug); rug_bordered 100x52 (bordered rug); rug_carpet 100x52 (worn carpet); rug_round 100x52 (round rug with a star); rug_striped 100x52 (striped rug); rug_runner 100x52 (narrow runner); carpet_straight 100x52 (carpet strip along NE-SW); carpet_corner 100x52 (carpet corner)
  Row 3: wall_ne 72x132 (soot-dark ashlar wall, north-east); wall_nw 72x132 (soot-dark ashlar wall, north-west); wall_carved_ne 72x132 (carved stone wall with a star, north-east); wall_carved_nw 72x132 (carved stone wall with a star, north-west); wainscot_ne 72x84 (low wooden wainscot, north-east); wainscot_nw 72x84 (low wooden wainscot, north-west); wall_corner 128x132 (corner joining a NE and a NW wall); arch_ne 72x132 (open stone arch, north-east)
  Row 4: door_open 72x132 (stone archway with an open plank door); door_barred 72x132 (iron-studded laboratory door); portcullis 72x132 (iron portcullis in a stone arch); column_round 56x124 (stone column with a carved band); shelf_jars 44x78 (hanging shelf of jars and flasks); skull_horned 44x78 (horned skull on the wall); herbs 44x78 (bundles of dried herbs hanging); star_chart 44x78 (hanging star chart)
  Row 5: sconce 30x46 (wall candle sconce); lantern 34x54 (hanging iron lantern on a bracket); torch 26x54 (wall torch on a bracket); fireplace 54x82 (small stone hearth with a fire); alembic 56x72 (glass alembic on an iron stand); brazier 44x62 (fire brazier on a tripod); retort 44x60 (retort and flask on a tripod); candelabra 48x94 (floor candelabra with candles)
  Row 6: alchemy_bench 108x84 (heavy bench with alembics, bottles and a mortar); worktable 96x84 (cluttered work table); still 64x96 (copper still with a coiled pipe); bottle_rack 72x96 (rack of glass bottles); cupboard_jars 84x120 (cupboard of jars and flasks); stool 40x48 (three-legged stool); chair 60x84 (high-backed chair); urn 40x66 (great stone urn with a lid)
  Row 7: cauldron 52x46 (iron cauldron on a stand); mortar_big 40x36 (stone mortar and pestle); sack 40x40 (sack of ingredients); crate 60x68 (wooden crate); barrel 40x54 (wooden barrel); crystal_rack 44x62 (rack of crystal vials); scales 40x46 (balance scales on a stand); books_stack 44x46 (stack of tomes on the floor)
  Row 8: stairs_up 128x160 (stone stairs going up); stairs_down 128x160 (stone stairs going down); platform 128x128 (raised stone platform); railing_ne 72x84 (wooden railing, north-east); railing_sw 72x84 (wooden railing, south-west); oak 130x160 (oak tree); well_open 130x160 (open stone well); garden_arch 128x130 (garden arch covered in flowers)

## 6. What this zone looks like

Alchemist laboratory. Dark brick, worn and cracked flagstones, stone slabs, a round mosaic and an
inlaid circle with a star, dark boards and packed dirt, with the rug family and a round star rug.
Soot-dark ashlar walls, carved stone walls with a star, low wainscot, the L corner and an open stone
arch; an open plank door, an iron-studded laboratory door and a portcullis. A carved stone column, a
hanging shelf of jars, a horned skull, dried herbs and a star chart. A sconce, a hanging lantern, a
wall torch, a small hearth, a glass alembic on a stand, a fire brazier, a retort on a tripod and a
floor candelabra. A heavy bench with alembics and bottles, a cluttered work table, a copper still
with a coil, a rack of glass bottles, a cupboard of jars, a stool, a high-backed chair, a great
stone urn, an iron cauldron, a mortar and pestle, a sack of ingredients, a crate, a barrel, a rack
of crystal vials, balance scales and a stack of tomes. Stairs, a stone platform, wooden railings, an
oak, an open well and a garden arch.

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
