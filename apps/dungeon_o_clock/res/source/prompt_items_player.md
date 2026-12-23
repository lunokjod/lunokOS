# Dungeon o'Clock — tile sheet prompt: the knight's items

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock: the small objects the
knight carries, uses, reads and sells — potions and vials, flasks and alchemy supplies, scrolls
and parchments, spell scrolls, books and spellbooks, enchantment pieces, tools and valuables.
It is a 1-bit tileset: every item is drawn in pure black ink on pure white paper and cut out
on a transparent background. Read every rule below before drawing; the sheet is consumed by a
program that splits it on an exact 8 x 8 grid and draws each item in a drawer cell and on a
2:1 isometric cell of a room, so an item that is off the grid or off the scale breaks the
drawer.

## 1. Output file and grid

- Exactly ONE PNG, **2048 x 2048 pixels**, RGBA.
- Inside it an exact **8 columns x 8 rows grid of equal 256 x 256 px slots**. Slot column 1
  is x 0..255, column 8 is x 1792..2047; row 1 is y 0..255, row 8 is y 1792..2047. The
  top-left corner of a slot is `((col - 1) * 256, (row - 1) * 256)`.
- One item per slot, the 64 items listed in section 5, in that exact order (left to right,
  top to bottom). Do not add, remove, merge, swap or duplicate items.
- Every drawing stays completely inside its own slot with at least 8 px of transparent margin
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
  construction (glass rims, cork, hinges, clasps, paper curls, metal bands), cross-hatching
  drawn only as solid black strokes, no grey washes, no cartoon outlines, no pixel art, no
  photorealism.
- **These items are small.** A goblet is drawn 14 x 22 px: one clean outline, one dark side
  and one white face is all that fits. Never add detail that closes up the shape.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera of the room tiles. No perspective, no vanishing point, no tilt, no rotation, no
  frontal or side elevation, no flat face looking at the viewer.
- Vertical edges (a bottle's neck, the spine of a standing book, a staff, a lantern post)
  stay **exactly vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (the north-west to south-east axis) or its mirror, **1 px down for every 2 px to
  the left** (the north-east to south-west axis). Flat things — scrolls, letters, deeds,
  maps, open books, plates — lie on the ground plane in exactly these two directions.
- The visible faces of a box-shaped item (a book, a strongbox, a coffer, a stack of books)
  are its top face, its lower-left (south-west) face and its lower-right (south-east) face.
  Never draw the north-facing faces.
- A bottle, vial, jar, book, lantern, tool or other standing item is drawn upright, its base
  centred on the slot's ground line; a chain, cord, ribbon or handle hangs vertically.
- Flat pieces lie along the NW-SE diagonal unless the description of the entry says
  otherwise; a flat piece's base is a 2:1 rectangle or diamond no deeper than its height.
- Write `_ne_sw` at the end of a name only when its long axis runs from the upper right down
  to the lower left; every other name runs from the upper left down to the lower right when
  it lies flat.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Each item is drawn **centred in its own slot** (both directions) with exactly the width and
  height given in section 5, and it rests on the slot's ground line: its lowest drawn pixel
  sits near y 200 of the slot. Only the drawn pixels are cut out, so the empty paper around
  a small item does not matter — but the item may never be bigger than the size in section 5
  and may never touch a slot border.
- An item's base is its own footprint: a bottle stands on a point, a book or a scroll lies
  on a 2:1 rectangle, a pouch is round.
- Keep all items at the **same pixel scale as the room tiles and the furniture**: a potion
  is a hand high, a goblet is tiny beside a table of 84 x 84 px, a closed book is a hand's
  span, a wand is an arm long, a key is finger-long. Never enlarge an item to fill its slot.
- Nothing is drawn inside the slot outside the item, and the transparent background of the
  slot stays empty.

## 5. The 64 items, with their exact size

Each entry is `name WxH (what it is)`. W x H is the item's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: item_potion_round 22x24 (round-bellied potion flask with a cork and a plain paper band); item_potion_tall 18x30 (tall narrow potion bottle with a stopper); item_potion_square 20x26 (square-shouldered bottle with a stopper); item_potion_bulb 22x22 (bulbous bottle with a long narrow neck); item_potion_small 14x20 (tiny corked vial); item_elixir 24x30 (ornate elixir bottle with a ribbon round its neck); item_vial_poison 16x24 (small dark poison vial with a plain stopper); item_salve_jar 22x18 (wide lidded salve jar)
  Row 2: item_retort_small 18x26 (small glass retort with a bent neck); item_flask_water 20x26 (round water canteen with a shoulder strap); item_bottle_empty 16x24 (empty corked bottle); item_powder_pouch 20x18 (small folded paper pouch of powder); item_herb_pouch 20x20 (small cloth pouch of dried herbs); item_incense_bundle 20x22 (bundle of incense sticks tied with a cord); item_smelling_salts 16x18 (tiny stoppered bottle with a paper band); item_candle_blessed 12x22 (tall candle with a wax drip)
  Row 3: item_scroll_rolled 28x18 (rolled parchment scroll tied with a cord); item_scroll_open 32x18 (open parchment scroll with ruled lines); item_scroll_sealed 26x20 (rolled scroll closed with a wax seal and ribbon); item_scroll_blank 28x16 (blank rolled parchment scroll); item_parchment_folded 24x18 (folded parchment sheet); item_scroll_case 26x14 (leather scroll case with a strap); item_letter_sealed 26x18 (folded letter closed with a wax seal); item_deed 28x20 (folded deed with a ribbon and wax seal)
  Row 4: item_scroll_spell_fire 28x22 (spell scroll with a small flame emblem); item_scroll_spell_light 28x22 (spell scroll with a radiant star emblem); item_scroll_spell_ward 28x22 (spell scroll with a shield emblem); item_scroll_spell_heal 28x22 (spell scroll with a leaf emblem); item_scroll_spell_way 28x22 (spell scroll with a spiral emblem); item_scroll_spell_time 28x22 (spell scroll with an hourglass emblem); item_scroll_spell_frost 28x22 (spell scroll with a snowflake emblem); item_scroll_spell_storm 28x22 (spell scroll with a lightning bolt emblem)
  Row 5: item_book_closed 20x26 (closed bound book with a clasp); item_book_open 28x20 (open book with ruled pages); item_book_spell 22x28 (spellbook with metal clasps and a star emblem on the cover); item_book_grimoire 22x30 (thick grimoire with corner bosses and a strap); item_book_journal 20x26 (leather journal tied with a strap); item_book_prayer 18x24 (small prayer book with a clasp); item_book_bestiary 20x28 (bestiary with a simple claw mark on the cover); item_books_stack 26x24 (stack of two closed books)
  Row 6: item_wand 10x36 (slender wooden wand with a pale tip); item_staff 14x46 (short staff topped with a crystal); item_orb 20x20 (crystal orb on a small ring stand); item_sigil_stone 18x18 (smooth stone with a carved spiral); item_talisman 18x24 (talisman on a cord); item_amulet 18x22 (round amulet on a chain); item_crystal 16x24 (rough crystal shard); item_charm_bag 18x20 (small drawstring charm bag)
  Row 7: item_compass 20x20 (round brass compass with a needle, no letters); item_tinderbox 20x18 (tinderbox with flint and striker); item_lockpick_set 24x14 (set of iron lockpicks tied with a cord); item_spyglass 28x12 (spyglass with brass bands); item_lantern 18x26 (hand lantern with a ring handle); item_hourglass 24x30 (wooden hourglass with glass bulbs); item_inkwell_quill 18x24 (small inkwell with a quill standing in it); item_shovel 16x38 (short-handled shovel)
  Row 8: item_gem 16x18 (cut gemstone); item_jewel_box 28x22 (small closed jewel box); item_crown 24x22 (crown with points); item_goblet 14x22 (stemmed goblet); item_gold_ring 16x16 (gold ring with a stone); item_silver_ingot 26x16 (silver ingot); item_gold_ingot 24x16 (gold ingot); item_coin_pouch 20x20 (small tied pouch of coins)

## 6. What this sheet is

The knight's own items. Row 1: eight potion shapes — the round, tall, square and bulbous
bottles, a tiny vial, an ornate elixir, a dark poison vial and a wide salve jar. Row 2: the
alchemy supplies — a small retort, a water canteen, an empty bottle, powder and herb pouches,
incense sticks, smelling salts and a blessed candle. Row 3: the parchments — rolled, open,
sealed and blank scrolls, a folded parchment, a scroll case, a sealed letter and a deed.
Row 4: the eight spell scrolls, each with one simple pictorial emblem (flame, star, shield,
leaf, spiral, hourglass, snowflake, lightning). Row 5: the books — a closed book, an open
book, a spellbook, a thick grimoire, a journal, a prayer book, a bestiary and a stack of two.
Row 6: the enchantment pieces — wand, crystal staff, orb on a stand, carved sigil stone,
talisman, amulet, crystal shard and a drawstring charm bag. Row 7: the tools — compass,
tinderbox, lockpicks, spyglass, hand lantern, hourglass, inkwell and quill and a short
shovel. Row 8: the valuables — a cut gem, a closed jewel box, a crown, a goblet, a gold ring,
silver and gold ingots and a small coin pouch.

## 7. Hard no list

- No text, letters, words, numbers, captions or grid lines on the pages, covers, scrolls,
  labels, seals or maps. Writing is ruled lines and a blot of ink only. A book cover, a
  bottle band or a spell scroll may carry a simple pictorial emblem (flame, star, shield,
  leaf, spiral, hourglass, snowflake, lightning bolt, claw mark) and never a letter, word or
  rune.
- No faces, eyes, mouths, hands or limbs on any object; no creature inside a bottle or on a
  page.
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows
  on the background, no cast shadow.
- No frontal elevation, no flat side view, no tilted or rotated item, no two-point
  perspective.
- No item larger than the size of section 5, no item blown up to fill its slot, no item
  crossing a slot border.
- No table, no shelf, no room wall, no floor, no plate rim ring around an item and no
  backdrop: only the item on transparent ground.
- No characters, creatures or people in this sheet (they have their own sheets).
- No remnant of the neighbouring slot bleeding in, no stray dots or fragments.
- No extra items, no duplicate items, no empty slot where an item is listed.

Return only the PNG.
