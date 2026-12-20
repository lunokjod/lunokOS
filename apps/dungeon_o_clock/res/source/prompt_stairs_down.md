# Dungeon o'Clock — tile sheet prompt: the three down stairwells

Draw the three staircases that go **down** in the game: one for the castle, one for the abbey and one
for the catacombs. In the zone sheets these three cells were drawn as a block standing on the floor,
like the stairs that go up, and in the game a well that goes down has to read as **a hole in the
floor**: the rim lies in the floor and the steps disappear into the ground. Read every rule below
before drawing; a program splits the sheet into three equal slots and hangs each drawing on one cell
of a 2:1 isometric room, so a drawing that is off the grid or off the scale breaks the room.

## 1. Output file and grid

- Exactly ONE PNG, RGBA. Three equal square slots **in one row**: slot 1 on the left is the castle
  stairwell, slot 2 in the middle is the abbey stairwell, slot 3 on the right is the catacombs
  stairwell. 768 x 256 pixels (three 256 x 256 slots) if the canvas allows it; if the canvas is
  square, keep the same left-to-right order on the middle row and leave the rest empty.
- One stairwell per slot, the three in that exact order. Do not add, remove, merge, swap or duplicate
  slots.
- Every drawing stays completely inside its own slot with at least 8 px of transparent margin on all
  four sides, and nothing from one slot bleeds into the next.
- Return only the PNG: no title, no labels, no numbers, no frame, no grid lines, no watermark, no
  legend, no background.

## 2. Colour and line

- Two colours only: **pure black ink #000000** and **opaque white paper #FFFFFF**; every other pixel is
  **fully transparent** (alpha 0).
- No grey, no gradients, no grey hatching, no semi-transparent pixels, no anti-aliasing, no soft
  shadows, no blur, no dithering, no colour.
- White is the lit face of the stone and the paper inside the drawing; black is the outline, the deep
  shadow of the well and the dark openings; transparent is everything outside the drawing.
- Style: medieval woodcut / pen-and-ink engraving, bold clean outlines 3-4 px wide, visible
  construction (ashlar joints, brick courses, cracks), cross-hatching drawn only as solid black
  strokes, no grey washes, no cartoon outlines, no pixel art, no photorealism.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond" camera of the
  room tiles. No perspective, no vanishing point, no tilt, no rotation, no frontal elevation, no flat
  face looking at the viewer.
- Vertical edges (the inner walls of the well) stay **exactly vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the right**
  (the north-west to south-east axis) or its mirror, **1 px down for every 2 px to the left** (the
  north-east to south-west axis).
- The opening is one cell: a 2:1 **diamond 128 px wide and 64 px tall**.

## 4. What the drawing is (the whole point of this sheet)

- The 2:1 diamond is the **rim of the well at floor level**: the near (bottom) corner of the diamond is
  at the bottom of the drawing, and the rim runs along the two lower edges of the diamond.
- Inside the diamond the **steps descend away from the viewer**, going up the picture towards the far
  (top) corner: each tread is a 2:1 band parallel to the rim, and every step is a little higher on the
  screen than the one in front of it. Five to seven steps.
- The well is **32 px deep on screen**: the highest step reaches 32 px above the top corner of the
  diamond, so the whole drawing measures **128 px wide and 96 px tall** (a 4:3 proportion). Never
  taller.
- The **deepest step is a solid black band** at the top of the drawing: that is the dark opening going
  down. The nearer steps are white treads with a 2 px black edge and a hatched riser.
- The two inner side walls of the well (the north-west and the south-east wall) are short vertical
  brick faces between the rim and the steps, 4-8 px wide on the screen.
- The rim itself is a 3-4 px black outline that closes the diamond; the floor around the rim is
  **transparent** — no floor tile, no patch of ground, no shadow outside the diamond.
- **No block above the floor**: no brick tower, no plinth, no raised landing, no parapet, no side wall
  standing up, no tall silhouette. The tallest pixel of the drawing is the top of the deepest step.
- The three slots are the same drawing with the stone of each zone:
  - **Slot 1, castle:** clean cut ashlar, straight joints, a tidy rim, worn treads.
  - **Slot 2, abbey:** worn flagstones, cracked edges, one broken step, moss-free but aged.
  - **Slot 3, catacombs:** rough brick, rubble on the rim, damp stains, a rough-and-tumble edge.

## 5. Hard no list

- No staircase standing on a block, on a plinth or on a raised platform; no brick frame rising above
  the rim; no tall silhouette; no landing, balustrade, railing, arch or door around the well.
- No stairs that go up: the steps must get **darker and higher on the screen** as they go away from
  the viewer, never brighter or nearer.
- No text, letters, words, runes, numbers or symbols anywhere.
- No floor, no wall panel, no room, no backdrop, no cast shadow outside the well.
- No characters, creatures or people in this sheet.
- No grey, no colour, no gradient, no transparency inside a solid object.
- No remnant of the neighbouring slot bleeding in, no stray dots or fragments.
- No extra stairwells, no duplicate stairwells, no empty slot.

Return only the PNG.
