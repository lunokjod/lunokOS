# Dungeon o'Clock — tile sheet prompt: the oaks of the wood through the four seasons

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock: **the oak of the deep wood —
four different oak trees, each one drawn in the four seasons of the year**. It is a 1-bit tileset:
every tree is drawn in pure black ink on pure white paper and cut out on a transparent background.
Read every rule below before drawing; the sheet is consumed by a program that splits it on an exact
4 x 4 grid and plants each tree on the 2:1 isometric grid of a room, so a tree that is off the grid,
off the scale or too small breaks the forest.

**Every tree of this sheet is an oak.** They are not four species: they are four individual oaks of
one wood — a young one, a full-grown one, a great one — seen at four moments of the year. The
species is the same in the sixteen slots; the tree, the season and the moment are what change.

## 1. Output file and grid

- Exactly ONE PNG, **2048 x 2048 pixels**, RGBA — one square sheet. Never return four sheets side
  by side and never a wide strip: the grid below is 4 columns wide and 4 rows tall.
- Inside it an exact **4 columns x 4 rows grid of equal 512 x 512 px slots**. Slot column 1
  is x 0..511, column 4 is x 1536..2047; row 1 is y 0..511, row 4 is y 1536..2047. The
  top-left corner of a slot is `((col - 1) * 512, (row - 1) * 512)`.
- **The columns are the trees and the rows are the seasons**: column 1 to column 4 hold four
  different oaks; row 1 is spring, row 2 is summer, row 3 is autumn, row 4 is winter.
- One oak per slot, the 16 of section 5 in that exact order (left to right, top to bottom). Do
  not add, remove, merge, swap or duplicate them.
- **The four slots of a column are the same tree in the four seasons**: the same trunk, the same
  first fork, the same height and the same foot in every slot of the column — only the foliage,
  the blossom, the fruit and the snow change from one row to the next.
- **No two columns are the same tree**: the four oaks differ in height, in the thickness and the
  fork of the trunk and in the outline of the crown. Never draw the same tree twice, and never
  resize one column into another: a tree twice as tall is not a second tree, it is the same tree
  enlarged.
- Every tree stays completely inside its own slot with at least 8 px of transparent margin on all
  four sides. Nothing may cross a slot border, and nothing from the slot above may bleed into the
  slot below.
- Return only the PNG: no title, no labels, no numbers, no frame, no grid lines, no watermark, no
  legend, no background.

## 2. Colour and line

- Two colours only: **pure black ink #000000** and **opaque white paper #FFFFFF**; every
  other pixel is **fully transparent** (alpha 0).
- No grey, no gradients, no grey hatching, no semi-transparent pixels, no anti-aliasing, no
  soft shadows, no blur, no dithering, no colour. **A season is drawn with ink, not with paint**:
  there is no green, no yellow, no orange and no red anywhere — the autumn leaf is the same black
  and white leaf as the summer one, drawn more ragged and further apart.
- White is the lit face of the foliage and the bark and the paper inside a sprite; black is the
  outline, the shadow side and the dark openings; transparent is everything outside the tree.
- Style: medieval woodcut / pen-and-ink engraving, bold clean outlines 3-5 px wide, visible
  construction (bark ridges, forked boughs, clustered leaf masses drawn as small scalloped clumps),
  cross-hatching drawn only as solid black strokes, no grey washes, no cartoon outlines, no pixel
  art, no photorealism.
- **The foliage is mostly white paper with a black scalloped outline and a black hatched
  lower-right side**; never a featureless black silhouette and never a flat white blob without
  interior leaf clumps.
- Keep the same line weight, hatching and leaf scale on every tree and in every season.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera. No perspective, no vanishing point, no tilt, no rotation, no frontal or side
  elevation, no flat face looking at the viewer.
- Every trunk and every upright bough stays **exactly vertical**; no tree leans.
- A round form in the ground plane is a **2:1 ellipse, twice as wide as deep**: the root flare at
  the foot of the trunk, the ground footprint of the crown and the rim of every foliage clump
  follow the 2:1 axes — never a circle and never an upright oval.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (north-east direction) or **1 px down for every 2 px to the left** (north-west
  direction). This applies to the root toes on the ground.
- The camera looks down on the tree: the viewer sees the **top of the crown** (the upper surfaces
  of the foliage clumps, lit and white) and its lower-left (south-west) and lower-right
  (south-east) sides, the last one in shadow. Never draw the tree as a side elevation with the
  crown seen edge-on; the top of the crown must show above the front of the crown.
- A crown is a cluster of overlapping rounded masses, **wider than it is tall** (roughly a 2:1
  footprint). Build it from the top down: the upper-left lit clump in front, the lower-right
  shaded clump behind it.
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
  realistic mature oak is **2.5 to 4.3 times his height**: 220 to 380 px tall, with a crown 130 to
  380 px wide. Nothing shorter than 220 px: a small oak is a young oak, not a sapling.
- Each tree is planted on the pivot: the trunk's root flare is centred on x = 256 and its **lowest
  drawn pixel is at y = 396** (on and slightly in front of the pivot, inside the lower half of the
  diamond, y 384..410). The tree rises straight up from there.
- W x H in section 5 is the tree's bounding box inside its slot **in summer** (row 2): horizontal
  centre x = 256 (left edge x = 256 - W/2, right edge x = 256 + W/2), bottom edge y = 396 (top edge
  y = 396 - H). The ink must reach all four sides of that box in the summer row; no oak may be
  smaller than its listed W x H and none may exceed it.
- **The other three seasons are drawn on the same pivot, the same trunk and the same fork**: spring
  and autumn are about the same height as summer (a leafy tree lets a little go, about 95 %), and
  winter is the bare boughs, about 85 % of the summer height and about two thirds of its width. The
  foot, the trunk and the first fork must sit on the same pixels in the four rows.
- The root flare and the trunk occupy the one cell; **the crown is allowed — expected — to overhang
  the diamond and the neighbouring cells above the ground**. Draw only the tree: no floor tile, no
  grass tuft, no planter, no base slab and no cast shadow on the ground.
- Nothing is drawn inside the slot above the listed box, and the transparent background of the slot
  stays empty.

## 5. The four oaks and their size in summer

The four columns are the four oaks, left to right, each with the box of its **summer** tree (row 2)
inside the 512 x 512 slot:

  Column 1: oak_young 230x250 · Column 2: oak_mature 300x320 · Column 3: oak_great 350x340 · Column 4: oak_old 380x350

The other three rows are the same tree at the same pixel scale: spring and autumn about 95 % of the
summer height, winter about 85 % of the height and about two thirds of the width, all planted on the
same foot at (256, 396).

The four oaks, column by column:

- **Column 1 — `oak_young` 230x250**: a young oak, slim and straight: a thin trunk with the first
  fork low, a small round crown of four or five leaf clumps, the whole tree barely two and a half
  times the knight. It is the smallest of the four and the lightest.
- **Column 2 — `oak_mature` 300x320**: a full-grown oak: a stout trunk forking at half its height
  into three or four heavy boughs, a broad rounded crown of six or seven leaf clumps, wider than
  the trunk is tall.
- **Column 3 — `oak_great` 350x340**: a great oak: a thick, slightly twisted trunk, the low boughs
  reaching out almost to the width of the crown, a massive crown with lobes to both sides.
- **Column 4 — `oak_old` 380x350**: the oldest oak of the wood: the thickest trunk of the four,
  gnarled and ridged, one heavy dead bough among the living ones, the widest crown of the sheet.
  It is the tallest and it leans nowhere: only its boughs are crooked.

Every one of the four is a **different drawing**: a different height (230, 300, 350 and 380 px), a
different trunk, a different first fork, a different crown outline. They share the species and
nothing else: the same oak leaf, the same bark, the same line weight, the same ground line.

## 6. The four seasons (the four rows)

**Row 1 — spring: the oak waking.** The crown is thin and light: the same boughs as the winter row
show through it, with small fresh leaf clumps just opening at the tips of the twigs — half the leaf
mass of summer, so that the sky shows between the clumps. The leaf clumps are small and scalloped,
white paper with a black rim, and a few catkins hang from the twigs as short solid strokes. The
same fork, the same height as summer, a lighter and more open crown.

**Row 2 — summer: the oak in leaf.** The crown is full and dense: the leaf clumps overlap and close
the gaps, the upper faces white and lit from the upper left, the lower-right side in heavy black
hatching, the boughs hidden under the leaves except at the fork. This is the row whose sizes are the
table of section 5. A few acorns sit in the clumps of `oak_mature`, `oak_great` and `oak_old`.

**Row 3 — autumn: the oak letting go.** The same leaf clumps as summer, but fewer and further
apart — about half of them — with a ragged, curling outline and heavier hatching on the lower side,
the boughs showing between them. A handful of single leaves falls in the air **inside the tree's own
box** (never outside it, never on the ground), and the acorns sit low in the crown. The same fork,
the same trunk, the same height as summer within a few pixels.

**Row 4 — winter: the oak bare.** Only trunk and boughs: the same trunk, the same first fork and the
boughs the other three rows draw under their leaves, seen complete at last, with the twigs at the
ends, standing exactly vertical, the crown about two thirds of the summer width and about 85 % of
its height. A thin cap of **snow lies on the upper face of the boughs and on the top of the root
flare** — a white band with its black under-edge, no mound on the ground. No leaf, no acorn, no
catkin.

## 7. What this sheet looks like

A wood of oaks through the year, at the same ground line and the same scale: sixteen trees seen
from the room's fixed 2:1 isometric camera, every trunk vertical, every crown built from scalloped
leaf clumps with its white top lit from the upper left and its lower-right side in black hatching.
Down the first column, the young oak stands from the light lace of spring to the bare boughs of
winter; down the second, third and fourth, a grown oak, a great oak and an old gnarled oak go
through the same four seasons, each one taller and heavier than the one on its left. Across a row,
the four oaks of the same moment stand side by side: the same season on four different trees.
Reading the sheet in any direction, the eye must find **one wood and four oaks**, never four
different kinds of tree and never the same tree copied sixteen times.

## 8. Hard no list

- No text, letters, numbers, runes, captions, arrows, grid lines, borders or slot frames.
- No characters, creatures, people, animals, birds or monsters in this sheet (they have their own
  sheets).
- **No second species**: no pine, no fir, no cypress, no birch, no beech, no chestnut, no poplar, no
  willow, no elm, no lime, no fruit tree, no blossoming cherry, no yew, no dead leafless tree that
  is not the winter row of an oak. All sixteen slots are oaks.
- **No two columns the same tree**, and no column that is another column enlarged; no slot that
  repeats another slot of the same row.
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows or cast
  shadows on the background. No green, no yellow, no orange, no red: the season is ink, not paint.
- No front elevation, no flat tree, no tree seen from the side, no circular crown, no upright oval
  root flare, no tilted or rotated tree, no two-point perspective.
- No floor diamond, no grass patch, no ground slab, no planter and no cast shadow under a tree; no
  snow mound on the ground, only the cap on the boughs.
- No tree smaller than its listed size: no 130-160 px saplings, no bush-sized trees, no tree cut off
  by the slot border.
- No tree taller than 380 px or wider than 380 px, no crown crossing a slot border, no remnant of
  the row above bleeding into a slot, no stray dots or fragments.
- No falling leaf, acorn, catkin or snowflake drawn outside the tree's own box, and none on the
  ground.
- No tree that changes its trunk, its fork or its height from one row to the next.
- No extra trees, no duplicate trees, no empty slot where a tree is listed.

Return only the PNG.
