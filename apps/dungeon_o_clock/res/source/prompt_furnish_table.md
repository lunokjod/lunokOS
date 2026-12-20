# Dungeon o'Clock — tile sheet prompt: table-top and small props

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock: the small props that lie on
the tables, desks, benches and floors of every room — food and plates, goblets, candles, vases
and jugs, books and scrolls, dice, maps and keys. It is a 1-bit tileset: every prop is drawn in
pure black ink on pure white paper and cut out on a transparent background. Read every rule
below before drawing; the sheet is consumed by a program that splits it on an exact 8 x 8 grid
and hangs each prop on a table cell or lays it on the floor of a 2:1 isometric room, so a prop
that is off the grid or off the scale breaks the room.

## 1. Output file and grid

- Exactly ONE PNG, **2048 x 2048 pixels**, RGBA.
- Inside it an exact **8 columns x 8 rows grid of equal 256 x 256 px slots**. Slot column 1
  is x 0..255, column 8 is x 1792..2047; row 1 is y 0..255, row 8 is y 1792..2047. The
  top-left corner of a slot is `((col - 1) * 256, (row - 1) * 256)`.
- One prop per slot, the 64 props listed in section 5, in that exact order (left to right,
  top to bottom). Do not add, remove, merge, swap or duplicate props.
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
- Style: medieval woodcut / pen-and-ink engraving, bold clean outlines 2-4 px wide, visible
  construction (planks, ribs, hoops, crust, feathers), cross-hatching drawn only as solid
  black strokes, no grey washes, no cartoon outlines, no pixel art, no photorealism.
- **These props are small.** A goblet is drawn 14 x 22 px: one clean outline, one dark side
  and one white face is all that fits. Never add detail that closes up the shape.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera of the room tiles. No perspective, no vanishing point, no tilt, no rotation, no
  frontal or side elevation, no flat face looking at the viewer.
- Vertical edges (a bottle's neck, a candlestick, a jug's side, the leg of a stand) stay
  **exactly vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (the north-west to south-east axis) or its mirror, **1 px down for every 2 px to
  the left** (the north-east to south-west axis). Flat things — plates, boards, trays,
  books, letters, maps, chessboards — lie on the table in exactly these two directions.
- The visible faces of a box-shaped prop (a stack of books, a jewel box, a chest) are its
  top face, its lower-left (south-west) face and its lower-right (south-east) face. Never
  draw the north-facing faces.
- Direction suffix of the names:
  - `_nw_se` — the prop's long axis runs from the upper left down to the lower right.
  - `_ne_sw` — the prop's long axis runs from the upper right down to the lower left.
  - `_ne`, `_nw`, `_se`, `_sw` on a jug, a pitcher or an ewer — the same vessel turned four
    different ways: the handle and the spout stand on the side that the suffix names, so the
    four slots are four different views of it and not four copies.
  - A pair of names that differ only in the suffix are **mirror images** of each other, never
    the same drawing twice and never rotations.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Each prop is drawn **centred in its own slot** (both directions) with exactly the width and
  height given in section 5, and it stands or lies on the slot's ground line: its lowest
  drawn pixel sits near y 200 of the slot. Only the drawn pixels are cut out, so the empty
  paper around a small prop does not matter — but the prop may never be bigger than the size
  in section 5 and may never touch a slot border.
- A prop's base is its own footprint: a plate or a board is a 2:1 diamond no deeper than its
  height, a goblet stands on a point, a basket is round.
- Keep all props at the **same pixel scale as the room tiles and the furniture**: a goblet is
  tiny beside a table of 84 x 84 px, a candelabra is a hand high, a roast is the size of a
  plate. Never enlarge a prop to fill its slot.
- Nothing is drawn inside the slot outside the props, and the transparent background of the
  slot stays empty.

## 5. The 64 props, with their exact size

Each entry is `name WxH (what it is)`. W x H is the sprite's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: castle_table_roast_nw_se 38x22 (roast fowl on a platter); castle_table_roast_ne_sw 38x22 (roast fowl, other diagonal); castle_table_bread_nw_se 36x22 (loaf of bread on a board); castle_table_bread_ne_sw 36x22 (loaf of bread, other diagonal); castle_table_cheese_nw_se 36x26 (cheese wheel with a cut wedge); castle_table_cheese_ne_sw 36x20 (cheese wheel, other diagonal); castle_table_fish_nw_se 36x20 (whole fish on a dish); castle_table_fish_ne_sw 36x20 (whole fish, other diagonal)
  Row 2: castle_table_silver_plate 26x14 (empty silver plate); castle_table_empty_plate 22x12 (small empty wooden plate); castle_table_silver_cutlery_nw_se 36x20 (silver knife, fork and spoon laid in a row); castle_table_silver_cutlery_ne_sw 36x18 (silver cutlery, other diagonal); castle_table_ornate_cutlery_nw_se 38x20 (ornate gilt-handled cutlery laid in a row); castle_table_ornate_cutlery_ne_sw 38x18 (ornate cutlery, other diagonal); castle_table_fruit_basket 36x32 (wicker basket of fruit); castle_table_fruit 36x24 (two apples and a pear)
  Row 3: castle_table_pastry 36x26 (small pie and pastries on a dish); plate_bread_nw_se 26x18 (plate with a slice of bread); plate_roast_chicken_ne_sw 34x18 (plate with half a roast chicken); castle_table_goblet 14x22 (stemmed goblet); goblet_ornate 14x20 (ornate chased goblet); tankard_wood 24x20 (wooden tankard with an iron hoop); castle_table_candelabra_nw_se 24x46 (two-branch table candelabra with candles); castle_table_candelabra_ne_sw 24x46 (table candelabra, other diagonal)
  Row 4: castle_table_flower_vase_roses 16x40 (vase of roses); castle_table_flower_vase_herbs 16x40 (vase of herbs); castle_table_flower_vase_lilies 16x40 (vase of lilies); castle_table_vase 16x26 (small empty vase); castle_table_urn 16x24 (small lidded urn); castle_table_amphora_nw_se 16x24 (two-handled amphora, one diagonal); castle_table_amphora_ne_sw 16x24 (two-handled amphora, other diagonal); castle_table_jar 20x26 (small lidded jar)
  Row 5: castle_table_pitcher_nw 20x26 (pitcher facing north-west); castle_table_pitcher_ne 18x28 (pitcher facing north-east); castle_table_pitcher_se 20x24 (pitcher facing south-east); castle_table_pitcher_sw 18x24 (pitcher facing south-west); castle_table_ewer_nw 18x28 (narrow-necked ewer facing north-west); castle_table_ewer_ne 18x30 (narrow-necked ewer facing north-east); castle_table_ewer_se 18x28 (narrow-necked ewer facing south-east); castle_table_ewer_sw 18x26 (narrow-necked ewer facing south-west)
  Row 6: castle_table_basin 32x22 (shallow washing basin); castle_table_spice_jar 12x18 (tiny lidded spice jar); castle_table_spice_set_nw_se 28x26 (three spice jars on a small tray); castle_table_spice_set_ne_sw 28x30 (three spice jars on a tray, other diagonal); castle_table_perfume 12x18 (tiny stoppered perfume bottle); castle_table_crown 24x22 (crown set on a small cushion); castle_table_jewel_box_nw_se 36x30 (open jewel box with a lid); castle_table_jewel_box_ne_sw 36x30 (jewel box, other diagonal)
  Row 7: castle_table_book_illuminated_nw_se 44x24 (open illuminated book with a ribbon); castle_table_book_illuminated_ne_sw 44x24 (open illuminated book, other diagonal); castle_table_sealed_letter_nw_se 36x18 (sealed letter with a wax seal); castle_table_sealed_letter_ne_sw 36x18 (sealed letter, other diagonal); book_open_ne_sw 40x22 (open plain book); books_stack 36x30 (stack of three closed books); scroll_rolled 28x18 (rolled parchment scroll tied with a cord); inkwell_quill 20x24 (inkwell with a quill in it)
  Row 8: hourglass_wood 24x30 (wooden hourglass); map_unrolled_nw_se 40x20 (unrolled map with a torn edge); chessboard 48x28 (chessboard with a few pieces); castle_table_chess_set_nw_se 52x30 (small chess set on a board); castle_table_chess_set_ne_sw 52x30 (chess set, other diagonal); dice_pair 12x14 (pair of dice); keys_ring 26x16 (ring of iron keys); castle_floor_basin 52x34 (wide stone basin on the floor)

## 6. What this sheet is

The small life of a room. Row 1 and row 2: the food and the table service — a roast fowl on a
platter, a loaf of bread on a board, a cheese wheel with a cut wedge, a whole fish on a dish,
an empty silver plate, a small wooden plate, silver cutlery and ornate gilt-handled cutlery laid
in a row, a wicker basket of fruit and a pair of loose apples and a pear. Row 3: pastries on a
dish, a plate with a slice of bread, a plate with half a roast chicken, a stemmed goblet, an
ornate chased goblet, a wooden tankard with iron hoops, and a two-branch table candelabra with
lighted candles in both diagonals. Row 4: vases of roses, of herbs and of lilies, a small empty
vase, a small lidded urn, a two-handled amphora in both diagonals and a lidded jar. Row 5:
pitchers and narrow-necked ewers seen from four sides. Row 6: a shallow washing basin, a tiny
lidded spice jar, a tray of three spice jars, a tiny stoppered perfume bottle, a crown on a
cushion, and an open jewel box in both diagonals. Row 7: an open illuminated book with its
ribbon, a sealed letter with a wax seal (both diagonals), an open plain book, a stack of three
closed books, a rolled parchment scroll tied with a cord and an inkwell with a quill. Row 8: a
wooden hourglass, an unrolled map with a torn edge, a chessboard with a few pieces, a small
chess set, a pair of dice, a ring of iron keys and a wide stone basin standing on the floor.

## 7. Hard no list

- No text, letters, words, runes, numbers, symbols, captions or grid lines on the pages, the
  map, the chests or the seals. Books and scrolls show ruled lines and a blot of writing,
  never readable characters or real heraldry with letters.
- No faces, eyes, mouths or limbs on any object; no food with a face.
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows on
  the background, no cast shadows on the table.
- No frontal elevation, no flat side view, no tilted or rotated prop, no two-point perspective.
- No prop larger than the size of section 5, no prop blown up to fill its slot, no prop
  crossing a slot border.
- No table, no shelf, no room wall, no floor, no plate rim ring around the prop and no
  backdrop: only the prop itself on transparent ground.
- No characters, creatures or people in this sheet (they have their own sheets).
- No remnant of the neighbouring slot bleeding in, no stray dots or fragments.
- No extra props, no duplicate props, no empty slot where a prop is listed.

Return only the PNG.
