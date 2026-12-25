# Dungeon o'Clock — tile sheet prompt: the trees

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock, **the mature trees of the surface
zones and the gardens**: sixteen different trees that replace the small 130-160 px trees of
`prompt_shared.md` and `prompt_garden.md`. It is a 1-bit tileset: every tile is drawn in pure black
ink on pure white paper and cut out on a transparent background. Read every rule below before
drawing; the sheet is consumed by a program that splits it on an exact 4 x 4 grid and plants each
tree on the 2:1 isometric grid of a room, so a tree that is off the grid, off the scale or too small
breaks the forest.

## 1. Output file and grid

- Exactly ONE PNG, **2048 x 2048 pixels**, RGBA.
- Inside it an exact **4 columns x 4 rows grid of equal 512 x 512 px slots**. Slot column 1
  is x 0..511, column 4 is x 1536..2047; row 1 is y 0..511, row 4 is y 1536..2047. The
  top-left corner of a slot is `((col - 1) * 512, (row - 1) * 512)`.
- One tree per slot, the 16 trees listed in section 5, in that exact order (left to right, top to
  bottom). Do not add, remove, merge, swap or duplicate trees.
- Every tree stays completely inside its own slot with at least 8 px of transparent margin on all
  four sides. Nothing may cross a slot border, and nothing from the slot above may bleed into the
  slot below.
- Return only the PNG: no title, no labels, no numbers, no frame, no grid lines, no watermark, no
  legend, no background.

## 2. Colour and line

- Two colours only: **pure black ink #000000** and **opaque white paper #FFFFFF**; every
  other pixel is **fully transparent** (alpha 0).
- No grey, no gradients, no grey hatching, no semi-transparent pixels, no anti-aliasing, no
  soft shadows, no blur, no dithering, no colour.
- White is the lit face of the foliage and the bark and the paper inside a sprite; black is the
  outline, the shadow side and the dark openings; transparent is everything outside the tree.
- Style: medieval woodcut / pen-and-ink engraving, bold clean outlines 3-5 px wide, visible
  construction (bark ridges, forked boughs, clustered leaf masses drawn as small scalloped clumps,
  needles drawn as short solid strokes), cross-hatching drawn only as solid black strokes, no grey
  washes, no cartoon outlines, no pixel art, no photorealism.
- **Foliage of the oak, beech, chestnut, lime, elm, willow, birch, fruit and blossom trees is mostly
  white paper with a black scalloped outline and a black hatched lower-right side**; the **fir, yew
  and cypress are darker** (heavier black hatching and solid shadow) but still show white lit faces
  on their upper-left side. Never draw a featureless black silhouette and never a flat white blob
  without interior leaf clumps.
- Keep the same line weight, hatching and leaf scale on every tree.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera. No perspective, no vanishing point, no tilt, no rotation, no frontal or side
  elevation, no flat face looking at the viewer.
- Every trunk and every upright bough stays **exactly vertical**; no tree leans.
- A round form in the ground plane is a **2:1 ellipse, twice as wide as deep**: the root flare at
  the foot of the trunk, the ground footprint of the crown, the lowest skirt of a conifer and the
  rim of every foliage clump follow the 2:1 axes — never a circle and never an upright oval.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (north-east direction) or **1 px down for every 2 px to the left** (north-west
  direction). This applies to the root toes on the ground and to the tier skirts of the pines and
  firs.
- The camera looks down on the tree: the viewer sees the **top of the crown** (the upper surfaces
  of the foliage clumps, lit and white) and its lower-left (south-west) and lower-right
  (south-east) sides, the last one in shadow. Never draw the tree as a side elevation with the
  crown seen edge-on; the top of the crown must show above the front of the crown.
- A broadleaf crown is a cluster of overlapping rounded masses, **wider than it is tall** (roughly
  a 2:1 footprint); a conifer is a stack of tiers whose bottom rims are 2:1 ellipses; a cypress
  and a poplar are tall narrow columns of foliage with a 2:1 elliptical base. Build the crown from
  the top down: the upper-left lit clump in front, the lower-right shaded clump behind it.
- Branches are seen in the same oblique view: they fork upward and outward under the foliage
  clumps, not horizontally left and right like a front view. The trunk is visible below the crown,
  between the root flare and the first bough fork.
- Trees carry no direction suffix: every tree is a free-standing prop planted upright and seen from
  the same fixed camera; never mirror or rotate one into another.

## 4. Slot geometry (pixels inside each 512 x 512 slot)

- Cell pivot (the ground point that belongs to the tree): **(256, 384)** — the centre of the slot
  width and three quarters of its height.
- The cell's floor diamond is **128 x 64 px**, the same game cell as every other sheet, centred on
  the pivot: top corner (256, 352), right corner (320, 384), bottom corner (256, 416), left corner
  (192, 384). **Do not draw the floor diamond**: it is only the ruler. The 512 x 512 slot is larger
  than the other sheets only to give the tall trees room; the 128 x 64 cell, the pixel scale and
  the line weight are unchanged.
- Scale ruler: the game's knight is **88 px tall** from his feet to his helmet (about 1.8 m). A
  realistic mature tree is **2.5 to 4.3 times his height**: 220 to 380 px tall, with a crown 130 to
  380 px wide. The old 130-160 px trees read as saplings; do not draw anything that small.
- Each tree is planted on the pivot: the trunk's root flare is centred on x = 256 and its **lowest
  drawn pixel is at y = 396** (on and slightly in front of the pivot, inside the lower half of the
  diamond, y 384..410). The tree rises straight up from there.
- W x H in section 5 is the tree's bounding box inside its slot: horizontal centre x = 256 (left
  edge x = 256 - W/2, right edge x = 256 + W/2), bottom edge y = 396 (top edge y = 396 - H). The
  ink must reach all four sides of that box; no tree may be smaller than its listed W x H and none
  may exceed it.
- The root flare and the trunk occupy the one cell; **the crown is allowed — expected — to overhang
  the diamond and the neighbouring cells above the ground**. Draw only the tree: no floor tile, no
  grass tuft, no planter, no base slab and no cast shadow on the ground.
- Nothing is drawn inside the slot above the listed box, and the transparent background of the slot
  stays empty.

## 5. The 16 trees, with their exact size

Each entry is `name WxH (what it is)`. W x H is the sprite's bounding box inside its 512 x 512
slot. Rows are listed top to bottom, slots left to right.

  Row 1: tree_oak 340x330 (mature oak: massive forked trunk, broad lobed crown); tree_oak_old 380x340 (ancient oak: gnarled wide trunk, heavy low boughs, wide crown); tree_beech 320x340 (tall beech: smooth straight trunk, broad rounded crown); tree_chestnut 340x330 (sweet chestnut: thick trunk, spreading crown)
  Row 2: tree_pine 230x370 (Scots pine: tall bare trunk, crown of needles at the top); tree_fir 250x360 (fir or spruce: dense conical evergreen, tiered skirt); tree_cypress 130x380 (tall narrow cypress: dark column of foliage); tree_poplar 160x370 (Lombardy poplar: tall slender column of foliage)
  Row 3: tree_birch 190x320 (slender birch: white bark, light sparse crown); tree_lime 300x330 (lime or linden: full round crown of dense foliage); tree_willow 340x300 (weeping willow: low trunk, long drooping boughs); tree_elm 280x350 (tall elm: vase-shaped crown)
  Row 4: tree_fruit 230x230 (apple tree: short gnarled trunk, round crown with a few apples); tree_blossom 240x240 (cherry in blossom: spreading crown dotted with white blossom); tree_yew 240x260 (dense dark yew: short trunk, dark rounded crown); tree_dead 320x330 (dead tree: bare twisted trunk and branches, no leaves)

## 6. What this sheet looks like

A medieval woodland at the same ground line and the same scale: sixteen mature trees seen from the
room's fixed 2:1 isometric camera, every trunk vertical, every crown built from scalloped leaf
clumps with its white top lit from the upper left and its lower-right side in black hatching. The
first row is the broadleaf giants: a mature oak, an ancient gnarled oak, a tall smooth beech and a
spreading sweet chestnut. The second row is the tall and narrow wood: a Scots pine with its crown
at the top, a tiered fir, a dark column of cypress and a slender poplar. The third row holds the
lighter trees: a white-barked birch, a full round lime, a weeping willow with drooping boughs and
a tall vase-crowned elm. The last row is the small and the bare: an apple tree with a few fruits, a
cherry in white blossom, a dense dark yew and a dead tree with twisted bare branches.

Every tree is planted on the centre of its cell, with the root flare at y 396 and the crown rising
to its listed height: the oak is nearly four times the height of the knight, the cypress is the
tallest and narrowest, the fruit and blossom trees are the smallest but still almost three times
his height. Reading the sheet from the first slot to the last, the eye must find one wood and not a
catalogue: the same bark, the same leaf clump, the same hatching, the same ground line.

## 7. Hard no list

- No text, letters, numbers, runes, captions, arrows, grid lines, borders or slot frames.
- No characters, creatures, people, animals, birds or monsters in this sheet (they have their own
  sheets).
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows or cast
  shadows on the background.
- No front elevation, no flat tree, no tree seen from the side, no circular crown, no upright oval
  root flare, no tilted or rotated tree, no two-point perspective.
- No floor diamond, no grass patch, no ground slab, no planter and no cast shadow under a tree.
- No tree smaller than its listed size: no 130-160 px saplings, no bush-sized trees, no tree cut off
  by the slot border.
- No tree taller than 380 px or wider than 380 px, no crown crossing a slot border, no remnant of
  the row above bleeding into a slot, no stray dots or fragments.
- No extra trees, no duplicate trees, no empty slot where a tree is listed.
- No gold, no fruit scattered on the ground, no falling leaves, no busy ornament.

Return only the PNG.
