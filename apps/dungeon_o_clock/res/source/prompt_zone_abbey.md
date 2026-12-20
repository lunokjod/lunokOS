# Dungeon o'Clock — tile sheet prompt: zone "abbey church and cloister"

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock, zone "abbey". It is a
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

  Row 1: grass_a 128x64 (grass with tufts); grass_b 128x64 (grass, second variant); grass_c 128x64 (grass, third variant); wildflower_a 128x64 (grass with small wild flowers); wildflower_b 128x64 (grass with a cluster of flowers); cobblestone_a 128x64 (cobbled paving); cobblestone_b 128x64 (cobbled paving, second variant); slab_a 128x64 (dressed stone slabs)
  Row 2: slab_b 128x64 (stone slabs, second variant); plowed_ne_sw 128x64 (ploughed field furrows along NE-SW); plowed_nw_se 128x64 (ploughed furrows along NW-SE); crops_ne_sw 128x64 (crop rows along NE-SW); crops_nw_se 128x64 (crop rows along NW-SE); dirt 128x64 (packed dirt); gravel 128x64 (loose gravel); straw_rug 100x52 (straw mat)
  Row 3: fresco_ne 72x132 (wall panel with a painted saint in an arched niche, north-east); fresco_nw 72x132 (wall panel with a painted saint in an arched niche, north-west); gothic_ne 72x132 (wall panel with a gothic traceried window, north-east); gothic_nw 72x132 (wall panel with a gothic traceried window, north-west); royal_ne 72x132 (wall panel with a fleur-de-lis, north-east); royal_nw 72x132 (wall panel with a fleur-de-lis, north-west); wainscot_ne 72x84 (low wooden wainscot wall, north-east); wainscot_nw 72x84 (low wooden wainscot wall, north-west)
  Row 4: carved_ne 72x132 (wall panel with a carved blind arcade, north-east); carved_nw 72x132 (wall panel with a carved blind arcade, north-west); wall_corner 128x132 (corner joining a NE and a NW wall); arch_ne 72x132 (open stone arch, north-east); door_open 72x132 (stone archway with an open plank door); column_round 56x124 (round stone column); column_fluted 56x124 (fluted stone column); tapestry 44x78 (hanging tapestry with a lion)
  Row 5: sconce 30x46 (wall candle sconce); lantern 34x54 (hanging iron lantern on a bracket); torch 26x54 (wall torch on a bracket); banner 44x72 (heraldic banner with a fleur-de-lis); painting 44x78 (framed painting of a castle); stairs_up 128x160 (stone stairs going up); stairs_down 128x160 (stone stairs going down); platform 128x128 (raised stone platform)
  Row 6: railing_ne 72x84 (wooden railing, north-east); railing_sw 72x84 (wooden railing, south-west); well_open 112x144 (open stone well); well_roofed 130x172 (stone well with a shingle roof); saint_se 70x136 (stone saint statue facing south-east); saint_sw 70x136 (stone saint statue facing south-west); saint_ne 70x136 (stone saint statue facing north-east); saint_nw 70x136 (stone saint statue facing north-west)
  Row 7: oak 130x160 (oak tree); fruit_tree 120x130 (fruit tree); herb_a 74x48 (clump of herbs); herb_b 74x48 (clump of herbs, second variant); bench_a 90x70 (long wooden bench); bench_b 64x54 (short wooden bench); handcart 84x54 (two-wheel hand cart); trough 84x66 (wooden water trough)
  Row 8: stone_pot 44x60 (stone pot); fruit_basket 36x28 (basket of fruit); sack 32x26 (tied sack); barrel 40x54 (wooden barrel); crate 60x68 (wooden crate); low_wall 72x84 (low stone wall); ruined_wall 72x132 (ruined broken wall); cracked_wall 72x132 (cracked wall)

## 6. What this zone looks like

Abbey church and cloister. Grass with wildflowers, cobbles, dressed slabs, ploughed
strips, crop rows, dirt, gravel and a straw mat for the ground. Wall panels with a painted saint
in an arched niche (fresco), gothic traceried windows, a fleur-de-lis panel, wooden wainscot and a
carved blind arcade, all in NE and NW versions, with the L corner, an open stone arch and an open
plank door. Two columns and a hanging tapestry, a wall sconce, hanging lantern, wall torch, banner
and framed icon, stairs up and down, a stone platform, stone balustrade in two directions, an open
well and a roofed well, four stone saint statues facing the four grid directions. An oak, a fruit
tree, herb clumps, two benches, a hand cart, a trough, a stone pot, a fruit basket, a sack, a
barrel, a crate, a low wall, a ruined wall and a cracked wall.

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
