# Dungeon o'Clock — tile sheet prompt: room furniture

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock: the furniture of the rooms
that the tileset cannot build yet — bookcases and shelves, cupboards, wardrobes, beds, the altar
and the lectern of the chapel, the sarcophagus, the statues on their plinths, the anvil, the
forge and the workbench of the smithy, and the floor urns, bottles and scales of the store
rooms. It is a 1-bit tileset: every piece is drawn in pure black ink on pure white paper and cut
out on a transparent background. Read every rule below before drawing; the sheet is consumed by
a program that splits it on an exact 8 x 8 grid and stands each piece on the 2:1 isometric grid
of a room, so a piece that is off the grid or off the scale breaks the room.

## 1. Output file and grid

- Exactly ONE PNG, **2048 x 2048 pixels**, RGBA.
- Inside it an exact **8 columns x 8 rows grid of equal 256 x 256 px slots**. Slot column 1
  is x 0..255, column 8 is x 1792..2047; row 1 is y 0..255, row 8 is y 1792..2047. The
  top-left corner of a slot is `((col - 1) * 256, (row - 1) * 256)`.
- One piece per slot, the 64 pieces listed in section 5, in that exact order (left to right,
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
  construction (oak planks, panel joints, hinges, iron bands, stone courses, folds of cloth,
  rows of book spines), cross-hatching drawn only as solid black strokes, no grey washes, no
  cartoon outlines, no pixel art, no photorealism.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera of the room tiles. No perspective, no vanishing point, no tilt, no rotation, no
  frontal or side elevation, no flat face looking at the viewer.
- Vertical edges (a wardrobe's sides, the posts of a bed, the plinth of a statue, a table
  leg) stay **exactly vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (the north-west to south-east axis) or **1 px down for every 2 px to the left**
  (the north-east to south-west axis). This applies to the tops and bases of every piece, to
  the feet of a bed, the lid of a chest, the steps of a plinth.
- The visible faces of a box are its top face, its lower-left (south-west) face and its
  lower-right (south-east) face. Never draw the north-facing faces, never draw the back.
- Facing suffix of the names:
  - `_facing_sw` — the piece stands against a wall on its upper-right side, and its front
    (doors, drawers, opening, the face of the statue) looks toward the lower left.
  - `_facing_se` — the same piece standing against a wall on its upper-left side, its front
    looking toward the lower right.
  - `_facing_ne`, `_facing_nw` — the piece stands against the lower wall of the room: its
    front looks away from the viewer, toward the upper right or the upper left, so what is
    drawn is its back and its dark opening is only a hole on the far side.
  - `_nw_se` — the piece's long axis runs from the upper left down to the lower right.
  - `_ne_sw` — the piece's long axis runs from the upper right down to the lower left.
  - A `_facing_sw` and a `_facing_se` piece are **mirror images** of each other in shape,
    each with its own front drawn; never rotate one into the other.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Each piece is drawn **upright, centred in its own slot**, with exactly the width and height
  given in section 5, its base centred on the slot's ground line: the lowest drawn pixel sits
  near y 200..212 of the slot. Only the drawn pixels are cut out, so the empty paper around a
  piece does not matter — but the piece may never be bigger than the size in section 5 and
  may never touch a slot border.
- A piece's footprint is the ground it covers: a bookcase is a rectangle the depth of its
  slot, a bed is a long box along its diagonal, a statue stands on the 2:1 diamond of its
  plinth, a stool is round.
- Keep all pieces at the **same pixel scale as the room tiles**: a bookcase is two metres
  tall in the room, a wardrobe taller than a man, an altar waist high, a stool knee high.
  Never enlarge a piece to fill its slot.
- Nothing is drawn inside the slot outside the piece, and the transparent background of the
  slot stays empty.

## 5. The 64 pieces, with their exact size

Each entry is `name WxH (what it is)`. W x H is the sprite's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: bookcase_filled_nw_se 60x100 (tall bookcase full of books, one diagonal); bookcase_filled_ne_sw 60x100 (tall bookcase full of books, other diagonal); castle_bookcase_carved_facing_sw 96x122 (carved bookcase with books, facing south-west); castle_bookcase_carved_facing_se 96x122 (carved bookcase, facing south-east); castle_bookcase_carved_facing_ne 96x122 (carved bookcase, facing north-east); castle_bookcase_carved_facing_nw 96x122 (carved bookcase, facing north-west); shelf_stocked_nw_se 60x100 (open wall shelf with jars and crockery); shelf_empty_nw_se 60x100 (empty wooden shelf unit)
  Row 2: castle_display_cabinet_facing_sw 96x120 (glazed display cabinet on a stand, facing south-west); castle_display_cabinet_facing_se 96x120 (glazed display cabinet, facing south-east); cabinet_nw_se 60x100 (plain wooden two-door cabinet); cabinet_ne_sw 60x100 (plain two-door cabinet, other diagonal); castle_sideboard_facing_sw 120x102 (long sideboard with covered dishes, facing south-west); castle_sideboard_facing_se 120x102 (long sideboard, facing south-east); castle_armoire_facing_sw 100x124 (tall armoire with double doors, facing south-west); castle_armoire_facing_se 100x124 (tall armoire, facing south-east)
  Row 3: castle_wardrobe_facing_sw 96x122 (tall wardrobe with panelled doors, facing south-west); castle_wardrobe_facing_se 96x122 (tall wardrobe, facing south-east); castle_gothic_wardrobe_facing_sw 100x124 (gothic wardrobe with pointed panels, facing south-west); castle_gothic_wardrobe_facing_se 100x124 (gothic wardrobe, facing south-east); castle_chest_of_drawers_facing_sw 92x88 (chest of drawers, facing south-west); castle_chest_of_drawers_facing_se 92x88 (chest of drawers, facing south-east); castle_linen_cupboard_facing_sw 88x108 (linen cupboard with a folded cloth, facing south-west); castle_linen_cupboard_facing_se 88x108 (linen cupboard, facing south-east)
  Row 4: castle_bed_four_poster_facing_sw 132x140 (four-poster bed with curtains, facing south-west); castle_bed_four_poster_facing_se 132x140 (four-poster bed, facing south-east); castle_bed_four_poster_facing_ne 132x140 (four-poster bed, facing north-east); castle_bed_four_poster_facing_nw 132x140 (four-poster bed, facing north-west); bed_wood_ne_sw 156x124 (plain wooden bed with a straw mattress, one diagonal); bed_wood_nw_se 156x138 (plain wooden bed, other diagonal); stool_wood 40x42 (three-legged wooden stool); coffin_closed_ne_sw 130x92 (closed wooden coffin)
  Row 5: altar_candles_nw_se 84x106 (stone altar with two candles); lectern_open_book_sw 56x80 (lectern with an open book); lectern_open_book_se 56x80 (lectern with an open book, other facing); kneeler_chapel_sw 40x70 (low prayer kneeler); kneeler_chapel_se 40x70 (prayer kneeler, other facing); sarcophagus_effigy_ne_sw 160x108 (stone sarcophagus with an effigy on the lid); castle_statue_saint_facing_sw 88x126 (statue of a saint on a plinth, facing south-west); castle_statue_saint_facing_se 88x126 (statue of a saint, facing south-east)
  Row 6: castle_statue_knight_facing_sw 88x118 (statue of a knight with a sword, facing south-west); castle_statue_knight_facing_se 88x118 (statue of a knight, facing south-east); castle_statue_king_facing_se 88x132 (statue of a crowned king, facing south-east); castle_statue_queen_facing_sw 88x130 (statue of a queen, facing south-west); castle_statue_lion_facing_sw 88x92 (statue of a seated lion, facing south-west); castle_statue_lion_facing_se 88x102 (statue of a seated lion, facing south-east); castle_statue_bust_facing_sw 88x96 (stone bust on a plinth, facing south-west); castle_statue_bust_facing_se 88x96 (stone bust on a plinth, facing south-east)
  Row 7: anvil_ne_sw 54x52 (blacksmith's anvil on a block); bellows_ne_sw 52x58 (leather forge bellows); forge_stone_sw 84x122 (stone forge with a fire and a hood); workbench_nw_se 92x88 (carpenter's workbench with tools); grindstone_ne_sw 52x74 (grindstone on a wooden frame); training_dummy_sw 64x100 (straw training dummy on a post); training_dummy_se 64x100 (training dummy, other facing); target_archery_sw 44x82 (archery target on a tripod)
  Row 8: potion_flat 28x22 (squat round potion bottle); potion_round 22x24 (tall potion flask with a cork); bottle_rack_nw_se 40x32 (rack of small bottles); pot_stone 36x42 (stone cooking pot); urn_ornate 36x42 (ornate storage urn); castle_floor_urn 36x54 (tall floor urn); balance_scale_nw_se 36x30 (bronze balance scale); mortar_pestle_ne_sw 28x28 (stone mortar and pestle)

## 6. What this sheet is

Row 1: the library — a tall bookcase full of books in both diagonals, a carved bookcase facing
each of the four sides of the room, an open shelf loaded with jars and crockery, and an empty
shelf unit. Row 2: the cupboards — a glazed display cabinet on a stand in two facings, a plain
two-door cabinet in both diagonals, a long sideboard with covered dishes in two facings, and a
tall armoire with double doors in two facings. Row 3: a tall panelled wardrobe, a gothic
wardrobe with pointed panels, a chest of drawers and a linen cupboard with folded cloth, each
in its south-west and south-east facing. Row 4: the beds — a four-poster bed with curtains in
all four facings, a plain wooden bed on a straw mattress in both diagonals, a three-legged
stool and a closed wooden coffin. Row 5: the chapel — a stone altar with two candles, a lectern
with an open book in two facings, a low prayer kneeler in two facings, a stone sarcophagus with
an effigy on the lid and the statues of a saint in two facings. Row 6: the statues — a knight
with a sword, a crowned king, a queen, a seated lion and a stone bust, each on its plinth, in
its south-west and south-east facing. Row 7: the smithy and the guardroom — an anvil on a
block, forge bellows, a stone forge with a fire and a hood, a carpenter's workbench with
tools, a grindstone in its frame, a straw training dummy in two facings and an archery target
on a tripod. Row 8: the store room — a squat potion bottle, a tall corked flask, a rack of
small bottles, a stone cooking pot, an ornate urn, a tall floor urn, a bronze balance scale
and a stone mortar with its pestle.

## 7. Hard no list

- No text, letters, words, runes, numbers, captions or grid lines anywhere: the spines of the
  books are plain colourful bands of ink lines, the pages carry ruled lines and never letters,
  the heraldry has no lettering.
- No faces with eyes and a mouth that read as a portrait: a statue is a carved figure in the
  same woodcut style, its face a simple block of ink. No people, no creatures, no characters
  in this sheet (they have their own sheets).
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows on
  the background, no cast shadow on the floor.
- No frontal elevation, no flat side view, no face-on furniture, no tilted or rotated piece,
  no two-point perspective.
- No piece larger than the size of section 5, no piece blown up to fill its slot, no piece
  crossing a slot border.
- No walls, no floor tiles, no rugs, no room corner, no backdrop: only the piece itself on
  transparent ground.
- No remnant of the neighbouring slot bleeding in, no stray dots or fragments.
- No extra pieces, no duplicate pieces, no empty slot where a piece is listed.

Return only the PNG.
