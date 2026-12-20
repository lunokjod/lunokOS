# Dungeon o'Clock — tile sheet prompt: zone "castle kitchen and bakehouse"

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock, zone "kitchen". It is a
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

  Row 1: brick_a 128x64 (brick paving); brick_b 128x64 (worn brick paving); flagstone 128x64 (dressed flagstones); slab 128x64 (stone flags); cobble 128x64 (cobbled paving); dirt 128x64 (packed dirt); checker 128x64 (black and white checkerboard floor); grate 128x64 (iron drain grate in the floor)
  Row 2: straw_mat 100x52 (straw mat); rug_runner 100x52 (kitchen runner); rug_checker 100x52 (checkerboard rug); rug_striped 100x52 (striped rug); rug_bordered 100x52 (bordered rug); carpet_straight 100x52 (carpet strip along NE-SW); carpet_corner 100x52 (carpet corner); rug_carpet 100x52 (worn carpet)
  Row 3: wall_ne 72x132 (soot-stained ashlar wall, north-east); wall_nw 72x132 (soot-stained ashlar wall, north-west); plaster_ne 72x132 (limewashed plaster wall, north-east); plaster_nw 72x132 (limewashed plaster wall, north-west); wainscot_ne 72x84 (low wooden wainscot, north-east); wainscot_nw 72x84 (low wooden wainscot, north-west); wall_corner 128x132 (corner joining a NE and a NW wall); arch_ne 72x132 (wide kitchen arch, north-east)
  Row 4: door_open 72x132 (stone archway with an open plank door); door_barred 72x132 (arched pantry door with iron bars); hatch 72x84 (serving hatch in the wall); column_round 56x124 (round stone column); column_fluted 56x124 (fluted stone column); pots_rack 44x78 (rack of hanging copper pans); herbs 44x78 (bundle of dried herbs hanging); shelf_wall 44x78 (wall shelf with jars and crocks)
  Row 5: sconce 30x46 (wall candle sconce); lantern 34x54 (hanging iron lantern on a bracket); torch 26x54 (wall torch on a bracket); hearth 96x100 (great cooking hearth with a cauldron and a fire); oven 84x96 (domed bread oven with a fire hole); spit 96x80 (roasting spit on iron andirons); sink 72x64 (stone sink with an iron pump); fireplace 54x82 (stone fireplace with a fire)
  Row 6: worktable 96x84 (heavy chopping work table); table 84x84 (long wooden table); stool 40x48 (three-legged stool); bench 64x54 (wooden bench); barrel 40x54 (wooden barrel); crate 60x68 (wooden crate); sack 40x40 (grain sack); basket 36x28 (basket of vegetables)
  Row 7: tub 56x44 (wooden washing tub); churn 34x54 (butter churn); mortar 34x34 (stone mortar and pestle); pot 34x40 (great iron pot); cheese_rack 48x60 (rack of cheese wheels); hooks 44x62 (iron meat hooks with a hanging joint); firewood 62x42 (stack of firewood); bucket 32x38 (wooden bucket)
  Row 8: stairs_up 128x160 (stone stairs going up); stairs_down 128x160 (stone stairs going down); platform 128x128 (raised stone platform); railing_ne 72x84 (wooden railing, north-east); railing_sw 72x84 (wooden railing, south-west); well_open 130x160 (open stone well); well_roofed 130x172 (stone well with a shingle roof); garden_arch 128x130 (garden arch covered in flowers)

## 6. What this zone looks like

Castle kitchen and bakehouse. Brick paving, worn brick, flagstones, stone flags, cobbles, packed
dirt, a checkerboard and an iron floor grate, with a straw mat and the rug family. Soot-stained
ashlar and limewashed plaster walls, low wainscot, the L corner and a wide kitchen arch; an open
plank door, a barred pantry door and a serving hatch. Two stone columns, a rack of hanging copper
pans, a bundle of dried herbs and a wall shelf of jars and crocks. A sconce, a hanging lantern, a
wall torch, the great cooking hearth with a cauldron, a domed bread oven, a roasting spit on
andirons, a stone sink with a pump and a small fireplace. A chopping work table, a long table, a
stool, a bench, a barrel, a crate, a grain sack, a basket of vegetables, a washing tub, a butter
churn, a mortar and pestle, a great iron pot, a cheese rack, meat hooks, firewood and a bucket.
Stairs, a stone platform, wooden railings, an open well, a roofed well and a garden arch.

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
