# Dungeon o'Clock — tile sheet prompt: Cistercian cloister arcade bays

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock: **eight seamless full-height open
arcade bays** for the garden edge of the Cistercian abbey cloister. They replace the low `arcade_*`
bays of `prompt_zone_abbey_cloister.png`. It is a 1-bit tileset: every tile is drawn in pure black ink
on pure white paper and cut out on a transparent background. Read every rule below before drawing; the
sheet is consumed by a program that splits it on an exact 4 x 2 grid and repeats each bay side by side
on the 2:1 isometric grid, so a bay with a visible panel edge or a toy-sized arch breaks the cloister.

## 1. Output file and grid

- Exactly ONE PNG, **1024 x 512 pixels**, RGBA.
- Inside it an exact **4 columns x 2 rows grid of equal 256 x 256 px slots**. Slot column 1
  is x 0..255, column 4 is x 768..1023; row 1 is y 0..255, row 2 is y 256..511. The top-left
  corner of a slot is `((col - 1) * 256, (row - 1) * 256)`.
- One tile per slot, the 8 tiles listed in section 5, in that exact order (left to right,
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
- White is the lit face of the stone and black is the outline, shadow side and mortar joints;
  transparent is everything outside the stonework and inside the open arch.
- Style: medieval woodcut / pen-and-ink engraving, bold clean outlines 3-5 px wide, visible
  construction (courses of plain ashlar, voussoirs of the arch, simple plinths and capitals),
  cross-hatching drawn only as solid black strokes, no grey washes, no cartoon outlines, no
  pixel art, no photorealism.
- **Cistercian restraint:** plain unstriated stone, plain round arch, plain columns and a plain
  thin cornice. No carving, no painted panels, no heraldry, no Gothic tracery, no gold, no
  ornament, no moulded finials.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera. No perspective, no vanishing point, no tilt, no rotation, no frontal or side
  elevation, no flat face looking at the viewer.
- Vertical edges (columns, jambs, cornice ends) stay **exactly vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (north-east direction) or **1 px down for every 2 px to the left** (north-west
  direction). This applies to the base line, the top cornice, the arch springing and every
  stone course of the bay.
- Direction convention for the names: a `_ne` bay stands on the upper-right edge of a cell and
  its base **descends to the right** (upper-left to lower-right); a `_nw` bay stands on the
  upper-left edge and its base **descends to the left** (upper-right to lower-left). An `_ne`
  bay and an `_nw` bay are mirror images of each other, never rotations.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Cell pivot: **(128, 192)**.
- **Full-height arcade bay (`arcade_ne`, `arcade_plain_ne`, `arcade_parapet_ne`; and their `_nw`
  mirrors): 72 x 132 px**, the same box and base line as a wall panel. The NE bay occupies
  x 120..192 and y 64..196: its base runs along the NE edge from (128, 160) down to (192, 192)
  and 8 px further up-left to (120, 156); its top cornice is a parallel 2:1 line about 96 px
  above the base. The NW bay is its mirror image: x 64..136, y 64..196, base from (128, 160)
  down to (64, 192) and 8 px further up-right to (136, 156).
- **Making the bay seamless is as important as its size:**
  - The bay is one **repeating module of a continuous arcade**, not a framed wall panel. Draw
    **no vertical end face, no corner post, no return, no frame line and no closing border** at
    the left or right end of the box.
  - The **thin top cornice** (about 8-10 px deep) and the **base plinth line** run straight off
    both ends of the 72 px box along the same 2:1 line, with no end cap or vertical closure.
    When two bays are placed side by side with the standard 8 px overlap, these lines must
    meet as one continuous arcade with no visible seam.
  - Put one **slender plain stone column** near each side end (about 6-8 px thick, with a simple
    square base and a plain capital at the springing). In a row, the column at the right end of
    one bay and the column at the left end of the next bay read as a pair of slender twin
    columns on the shared pier; no thick solid wall jamb between arches.
  - Outside the columns, arch ring, minimal spandrel and thin cornice the slot stays
    **transparent**: no solid rectangular wall slab behind the arch, no floor and no backdrop.
- **The arch opening:** one **wide round open arch** between the two slender columns. Its clear
  transparent opening is at least **48 px wide at its widest** and at least **86 px high from the
  base line to its apex**, so a walking character 88 px tall passes through; never draw tiny
  arches, twin toy arches or a wall with a narrow slot. The arch ring (voussoirs) is 6-8 px
  thick, plain and unornamented.
- `arcade_plain_ne`/`arcade_plain_nw`: the same seamless full-height bay with one plain wider
  round arch, its clear opening at least **50 px wide** and **84 px high**.
- `arcade_parapet_ne`/`arcade_parapet_nw`: the same seamless full-height bay with a solid plain
  stone parapet about **22 px high** along the base, running continuously off both ends with no
  end cap; above it one wide round open arch (clear opening at least 48 px wide and 60 px high
  from the parapet top to the apex), with the same slim supports and continuous cornice.
- **Corner bay (`arcade_corner`, `arcade_plain_corner`): 128 x 132 px**, box x 64..192,
  y 64..196. It joins a NE bay and a NW bay at the cell's top corner: the cornice and base run
  continuously across both faces around a plain corner pier (the V base from (64, 192) up to
  (128, 160) and down to (192, 192)), with one open round arch on each face (same minimum
  clear sizes as the straight bays). No outer end cap at the far end of either arm.
- Nothing is drawn inside the slot above the listed box, and the transparent background of
  the slot stays empty.

## 5. The 8 tiles, with their exact size

Each entry is `name WxH (what it is)`. W x H is the sprite's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: arcade_ne 72x132 (full-height seamless open bay, one wide round arch on two slender columns at the ends, thin continuous top cornice, clear opening at least 48 px wide and 86 px high, no end caps or frame lines, north-east); arcade_nw 72x132 (the mirror image, north-west); arcade_plain_ne 72x132 (seamless full-height bay with one wider plain round arch, clear opening at least 50 px wide and 84 px high, north-east); arcade_plain_nw 72x132 (the mirror image, north-west)
  Row 2: arcade_corner 128x132 (seamless full-height L corner joining a NE and a NW bay, plain corner pier, continuous cornice and base, open round arch on both faces); arcade_plain_corner 128x132 (the same seamless corner with the wider plain round arch on both faces); arcade_parapet_ne 72x132 (seamless full-height bay with a continuous solid low stone parapet about 22 px high and one wide round arch above it, north-east); arcade_parapet_nw 72x132 (the mirror image, north-west)

## 6. What this sheet is

The replacement full-height open arcade of the Cistercian abbey cloister: the covered walk's
garden side. The old low bays were only 72 x 84 px and their openings were toy-sized; these
bays are full wall height, seamless when repeated, and their round arches are large enough for
a monk to walk through. The corner tile turns the arcade at the garth corner, and the parapet
bay is the low-walled variant of the same module. Every bay is plain Cistercian masonry with
no figure, no door leaf and no ornament.

## 7. Hard no list

- No tiny arches, no twin toy arches, no narrow slot in a wall, no solid rectangular wall slab
  behind the arch, and no thick wall jambs that close the opening.
- No vertical end cap, no corner post, no rectangular frame, no outer border line and no
  visible panel edge at the left or right end of a bay: the arcade must tile without seams.
- No monk, no person, no creature, no face, no hands, no body in any slot.
- No text, letters, numbers, runes, captions, arrows, grid lines, borders or slot frames.
- No door leaf, no gate, no iron grille, no portcullis, no carved finial, no Gothic tracery,
  no heraldry, no painted panel, no gold, no ornament.
- No grey, no colour, no gradient, no transparency inside a solid stone, no drop shadows on
  the background, no cast shadow on the floor.
- No frontal elevation, no flat side view, no tilted or rotated piece, no two-point
  perspective, no wrong direction or wrong mirror image.
- No piece larger than the size in section 5, no piece crossing a slot border, no extra
  pieces, no duplicate pieces, no empty slot where a piece is listed.

Return only the PNG.
