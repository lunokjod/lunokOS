# Dungeon o'Clock — tile sheet prompt: Cistercian abbey beds and chairs

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock: the empty Cistercian abbey
beds and chairs that stand in the dormitory and the refectory. These tiles carry **no person**:
the monk's `sit` and `sleep` poses are separate sprites drawn over them. It is a 1-bit tileset:
every piece is drawn in pure black ink on pure white paper and cut out on a transparent
background. Read every rule below before drawing; the sheet is consumed by a program that
splits it on an exact grid and stands each piece on the 2:1 isometric grid of a room, so a
piece that is off the grid or off the scale breaks the room.

## 1. Output file and grid

- Exactly ONE PNG, **1024 x 512 pixels**, RGBA.
- Inside it an exact **4 columns x 2 rows grid of equal 256 x 256 px slots**. Slot column 1
  is x 0..255, column 4 is x 768..1023; row 1 is y 0..255, row 2 is y 256..511. The top-left
  corner of a slot is `((col - 1) * 256, (row - 1) * 256)`.
- One piece per slot, the 8 pieces listed in section 5, in that exact order (left to right,
  top to bottom). Do not add, remove, merge, swap or duplicate pieces.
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
  construction (oak planks, joints, pegs, hinges, woven rush, folds of cloth), cross-hatching
  drawn only as solid black strokes, no grey washes, no cartoon outlines, no pixel art, no
  photorealism.
- **Cistercian restraint:** plain oak and undyed linen only. No carving, no painted panels,
  no heraldry, no Gothic tracery, no gold, no turned finials and no ornamental ironwork.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera. No perspective, no vanishing point, no tilt, no rotation, no frontal or side
  elevation, no flat face looking at the viewer.
- Vertical edges (bed legs, headboards, chair legs, backrest posts) stay **exactly vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (north-east direction) or **1 px down for every 2 px to the left** (north-west
  direction). This applies to bed rails, mattress edges, chair seats and the tops and bases
  of every box-shaped piece.
- The visible faces of a box are its top face, its lower-left (south-west) face and its
  lower-right (south-east) face. Never draw the north-facing faces.
- Facing suffix of the chair names:
  - `_facing_sw` — the chair faces the lower left, with its back on the upper-right side.
  - `_facing_se` — the chair faces the lower right, with its back on the upper-left side.
  - `_facing_ne`, `_facing_nw` — the chair is seen from behind: its front faces away from
    the viewer toward the upper right (NE) or upper left (NW), so the viewer sees the backrest
    on the near side and the seat beyond it. Do not draw a wall behind it.
  - A `_facing_sw` chair and a `_facing_se` chair are **mirror images** in shape, each with
    its own front drawn; never rotate one into the other.
- Bed names give the head end: `_head_ne` has the pillow and headboard at the upper-right
  (north-east) end and the foot at the lower-left (south-west) end; `_head_sw` is the same bed
  with head and foot reversed; `_head_nw` and `_head_se` do the same on the north-west to
  south-east diagonal.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Every slot has the **cell pivot (128, 192)**. The footprint of a piece is the **2:1 diamond
  as wide as the sprite**, centred on the pivot: its lowest drawn pixel is the bottom corner
  of that diamond, at **y = 192 + floor(w/4)**, and its horizontal centre is x = 128. Its box
  is therefore w x h with top-left `x = 128 - floor(w/2)`, `y = 192 + floor(w/4) - h`.
- Bed (148 x 112): box x 54..202, y 117..229, its lowest pixel near **y 229**. The wooden
  frame stands on the ground; the **top of the straw mattress is 31 px above the lowest
  pixel** (near y 198), the headboard is at the head end, and the whole bed fills the
  148 x 112 box. Its width overhangs the 128 px floor diamond by 10 px on each side, like
  the existing beds. The empty bed is a long box along the stated diagonal.
- Chair footprint: the 2:1 diamond is 48 px wide and 24 px high, centred on the pivot
  (128, 192), so its lowest pixel is **y 204**. A front-facing chair (`_facing_sw`,
  `_facing_se`, back on the far side) fills a 48 x 70 box (x 104..152, y 134..204); the
  back-facing pair (`_facing_ne`, `_facing_nw`, back on the near side) fills a 48 x 46 box
  (x 104..152, y 158..204) because the footprint depth does not extend below the backrest.
  Four straight legs stand on the ground; the **top of the rush seat is about 32 px above
  the floor** and the low plain backrest rises to the top of the box.
- Keep both pieces at the **same pixel scale as the room tiles and the monk sprites**: a bed is
  long enough for an adult lying down, a chair seat is knee high, never enlarged to fill the
  slot.
- Nothing is drawn inside the slot outside the piece, and the transparent background of the
  slot stays empty.

## 5. The 8 pieces, with their exact size

Each entry is `name WxH (what it is)`. W x H is the sprite's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: bed_abbey_head_ne 148x112 (plain Cistercian wooden bed, empty, low plank footboard, slightly taller plain headboard, four short square legs, straw mattress, white linen sheet, white pillow and folded wool blanket at the foot; head and pillow at the upper-right NE end, long axis NE-SW); bed_abbey_head_sw 148x112 (the same empty bed on the same NE-SW axis, head and pillow at the lower-left SW end); bed_abbey_head_nw 148x112 (the same empty bed on the NW-SE axis, head and pillow at the upper-left NW end); bed_abbey_head_se 148x112 (the same empty bed on the NW-SE axis, head and pillow at the lower-right SE end)
  Row 2: chair_abbey_facing_sw 48x70 (plain Cistercian wooden chair, empty, four straight legs, woven rush seat, low solid wooden backrest; front toward the lower-left SW, back on the NE side); chair_abbey_facing_se 48x70 (the mirror-image chair with front toward the lower-right SE and back on the NW side); chair_abbey_facing_ne 48x46 (the same empty chair seen from behind, front facing away toward the upper-right NE, backrest on the near side); chair_abbey_facing_nw 48x46 (the mirror-image chair seen from behind, front facing away toward the upper-left NW, backrest on the near side)

## 6. What this sheet is

Row 1: four empty single Cistercian monastery beds in the two isometric diagonals and in
both head directions, so a sleeping monk pose can be laid over the right one: `head_ne`,
`head_sw`, `head_nw` and `head_se` match the `ne`, `sw`, `nw` and `se` sleep columns of the
monk sheet. Row 2: four empty plain wooden abbey chairs in the four facings, scaled to the
48 px chair footprint used beside the 88 px human sprites, with the seat top about 32 px
above the floor to meet the seated monk's hips. The sheet is drawn without any person, pillow occupant,
blanket occupant or furniture prop other than the listed piece. It belongs with the
Cistercian abbey and cloister tiles and is used for the beds of the abbey dormitory and the
chairs of the abbey refectory.

## 7. Hard no list

- No monk, no person, no creature, no face, no hands, no body and no occupant in any slot.
- No text, letters, numbers, runes, captions, arrows, grid lines, borders or slot frames.
- No four-poster bed, no canopy, no curtains, no carved posts, no heraldry, no painted
  panels, no Gothic tracery, no gold, no ornament.
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows
  on the background, no cast shadow on the floor.
- No frontal elevation, no flat side view, no tilted or rotated piece, no two-point
  perspective, no wrong facing or wrong bed head direction.
- No piece larger than the size in section 5, no piece blown up to fill its slot, no piece
  crossing a slot border.
- No walls, no floor tiles, no rugs, no room corner, no backdrop: only the piece itself on
  transparent ground.
- No remnant of the neighbouring slot bleeding in, no stray dots or fragments.
- No extra pieces, no duplicate pieces, no empty slot where a piece is listed.

Return only the PNG.
