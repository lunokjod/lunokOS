# Dungeon o'Clock — tile sheet prompt: zone "catacombs and crypt"

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock, zone "catacombs". It is a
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

  Row 1: cracked_floor 128x64 (cracked stone floor); rough_a 128x64 (rough flagstones); rough_b 128x64 (rough stones, second variant); slab_floor 128x64 (dressed slab floor); brick_floor 128x64 (brick paving); wood_floor 128x64 (wooden plank floor); checker_floor 128x64 (checkerboard floor); grate_floor 128x64 (iron grate in stone)
  Row 2: mosaic_floor 128x64 (mosaic floor); inlay_floor 128x64 (inlaid floor); grass 128x64 (grass with tufts); dirt 128x64 (packed dirt); gravel 128x64 (loose gravel); sand 128x64 (patch of sand); leaf_litter 128x64 (leaf litter); roots 128x64 (roots over stone)
  Row 3: cobblestone 128x64 (cobbled paving); plowed_bed 128x64 (ploughed bed); crop_bed 128x64 (crop bed); path_straight 128x64 (dirt road across the cell along NE-SW); path_corner 128x64 (dirt road turning a corner); river_straight 128x64 (stream straight along NE-SW); river_corner 128x64 (stream turning a corner); striped_rug 100x52 (striped rug)
  Row 4: bordered_rug 100x52 (bordered rug); checker_rug 100x52 (checker rug); wall_ne 72x132 (cut-stone wall panel, north-east); cracked_wall_nw 72x132 (cracked wall, north-west); reinforced_wall_se 72x132 (iron-banded reinforced wall, south-east); ruined_wall_sw 72x132 (ruined broken wall, south-west); wall_corner 128x132 (corner joining a NE and a NW wall); door_barred 72x132 (arched wooden door with iron bars)
  Row 5: door_open 72x132 (stone archway with an open plank door); arch 72x132 (open stone arch, north-east); stone_fence 72x70 (low stone fence with two end posts); wood_fence 72x70 (low wooden fence with two posts); cell_bars 72x132 (barred iron cell front in a stone frame); cage 64x120 (iron gibbet cage); iron_maiden 84x128 (iron maiden); pillory 56x78 (wooden pillory)
  Row 6: torture_rack 148x114 (wooden torture rack); manacles 44x48 (manacles on a board); chains 16x60 (hanging chain); skull 26x38 (human skull); bones 48x28 (crossed bones); rubble 54x24 (pile of rubble); dead_tree 120x160 (bare dead tree); broken_column 56x124 (broken stone column)
  Row 7: stairs_down 128x160 (stone stairs going down); stairs_up 128x160 (stone stairs going up); platform 128x128 (raised stone platform); cliff 128x96 (rock cliff block); cliff_steps 128x160 (rocky cliff with steps); railing 72x84 (stone balustrade); bridge 128x120 (stone bridge); coffin 130x92 (wooden coffin)
  Row 8: sarcophagus 160x108 (carved stone sarcophagus); brazier 44x62 (fire brazier on a tripod); armor_rack 72x124 (rack with armour and spears); chest 92x88 (wooden chest with iron bands); coins 20x14 (pile of coins); forge 84x122 (stone forge with anvil); alchemy_table 84x106 (alchemy table with flasks); desk 56x80 (writing desk with books and a candle)

## 6. What this zone looks like

Crypt and catacombs. Cracked slabs, rough flagstones, dressed slabs, brick paving, wood
planks, checkerboard, iron grate, mosaic and inlay for the ground, plus grass, dirt, gravel, sand,
leaf litter, roots, cobbles, two ploughed beds, a cobbled path and its corner, a stream and its
corner, a striped rug, a bordered rug and a checker rug. The crypt wall family: rough block wall
NE, cracked wall NW, iron-banded reinforced wall SE, ruined wall SW, the L corner and a barred
gate; an open plank door, an open stone arch, a low stone fence, a wooden fence and a barred cell
front. An iron gibbet cage, an iron maiden, a pillory, a torture rack, manacles, a hanging chain,
a skull, crossed bones, rubble, a dead tree and a broken column. Stairs down and up, a stone
platform, a rock cliff, rock steps, a stone balustrade, a stone bridge, a coffin, a sarcophagus, a
fire brazier, an armour rack, a chest, coins, a forge with anvil, an alchemy table and a writing
desk.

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
