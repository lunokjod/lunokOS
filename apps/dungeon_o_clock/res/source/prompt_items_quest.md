# Dungeon o'Clock — tile sheet prompt: mission and story objects

Create ONE transparent PNG tile sheet for the game Dungeon o'Clock: the objects of the
missions and of the story — keys, seals, signets and tokens, letters, writs, deeds and maps,
abbey and chapel pieces, the supplies the townsfolk ask for, workshop pieces, royal treasure
and market goods. It is a 1-bit tileset: every object is drawn in pure black ink on pure white
paper and cut out on a transparent background. Read every rule below before drawing; the
sheet is consumed by a program that splits it on an exact 8 x 8 grid and draws each object in
a drawer cell and on a 2:1 isometric cell of a room, so an object that is off the grid or off
the scale breaks the room.

## 1. Output file and grid

- Exactly ONE PNG, **2048 x 2048 pixels**, RGBA.
- Inside it an exact **8 columns x 8 rows grid of equal 256 x 256 px slots**. Slot column 1
  is x 0..255, column 8 is x 1792..2047; row 1 is y 0..255, row 8 is y 1792..2047. The
  top-left corner of a slot is `((col - 1) * 256, (row - 1) * 256)`.
- One object per slot, the 64 objects listed in section 5, in that exact order (left to
  right, top to bottom). Do not add, remove, merge, swap or duplicate objects.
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
  construction (keys with a bow and a bit, wax seals, board joints, iron bands, stone
  plinths, cloth folds), cross-hatching drawn only as solid black strokes, no grey washes,
  no cartoon outlines, no pixel art, no photorealism.
- **These objects are small.** A key is drawn 26 x 16 px and a pouch 20 x 20 px: one clean
  outline, one dark side and one white face is all that fits. Never add detail that closes
  up the shape.

## 3. Projection (mandatory, no exceptions)

- **Orthographic 2:1 isometric projection** seen from above, the classic 2:1 "diamond"
  camera of the room tiles. No perspective, no vanishing point, no tilt, no rotation, no
  frontal or side elevation, no flat face looking at the viewer.
- Vertical edges (a key hanging from a hook, the shaft of a staff or a scepter, the sides of
  a casket, a lamp post or a bell handle) stay **exactly vertical**.
- Every edge that runs along a cell axis is a 2:1 line: **1 px down for every 2 px to the
  right** (the north-west to south-east axis) or its mirror, **1 px down for every 2 px to
  the left** (the north-east to south-west axis). Flat things — letters, writs, deeds, maps,
  leaf parchment, cloths — lie on the ground plane in exactly these two directions.
- The visible faces of a box-shaped object (a strongbox, a coffer, a reliquary, a church
  casket, a stack of wax) are its top face, its lower-left (south-west) face and its
  lower-right (south-east) face. Never draw the north-facing faces.
- A key, bell, lantern, flask, jar, chalice, ring, box, idol or other standing object is
  drawn upright, its base centred on the slot's ground line; a chain, cord, ribbon or handle
  hangs vertically.
- Flat pieces lie along the NW-SE diagonal unless the description of the entry says
  otherwise; a flat piece's base is a 2:1 rectangle or diamond no deeper than its height.
- Write `_ne_sw` at the end of a name only when its long axis runs from the upper right down
  to the lower left; every other name runs from the upper left down to the lower right when
  it lies flat.

## 4. Slot geometry (pixels inside each 256 x 256 slot)

- Each object is drawn **centred in its own slot** (both directions) with exactly the width
  and height given in section 5, and it rests on the slot's ground line: its lowest drawn
  pixel sits near y 200 of the slot. Only the drawn pixels are cut out, so the empty paper
  around a small object does not matter — but the object may never be bigger than the size
  in section 5 and may never touch a slot border.
- An object's base is its own footprint: a flask stands on a point, a letter or a map lies
  on a 2:1 rectangle, a sack or a pouch is round.
- Keep all objects at the **same pixel scale as the room tiles and the furniture**: a key is
  finger-long, a scepter is an arm long, a sack is knee high, a strongbox fits under the arm,
  a crown is a hand's span, a tomb casket is small enough to carry. Never enlarge an object
  to fill its slot.
- Nothing is drawn inside the slot outside the object, and the transparent background of the
  slot stays empty.

## 5. The 64 objects, with their exact size

Each entry is `name WxH (what it is)`. W x H is the object's bounding box inside its
256 x 256 slot. Rows are listed top to bottom, slots left to right.

  Row 1: item_key_iron 26x16 (single iron key with a simple bow and bit); item_key_chest 26x18 (ornate chest key with a ring bow); item_key_gate 28x18 (large heavy gate key with a square bow); item_key_rusty 24x16 (rusty notched key with pitted edges); item_key_gold 26x18 (gilded key with a crest bow); item_skeleton_key 28x16 (long skeleton key with a simple bit); item_key_room 24x16 (small plain room key); item_key_broken 22x16 (snapped key half with a broken shaft)
  Row 2: item_seal_wax 18x18 (brass seal matrix with a turned wooden handle); item_wax_stick 20x12 (short stick of sealing wax); item_signet_ring 18x18 (signet ring with a simple crest); item_seal_impression 18x18 (round wax seal impression with a ribbon); item_token_guard 18x18 (guard's iron token with a plain rim); item_token_merchant 18x18 (merchant's lead token with a plain rim); item_token_abbey 18x18 (abbey token with a plain rim); item_medallion 20x22 (round medallion on a ribbon)
  Row 3: item_letter_open 26x18 (open letter with ruled lines); item_letter_folded 24x16 (folded letter without a seal); item_writ 26x18 (written order closed with a wax seal); item_map_fragment 28x20 (torn map fragment with a ragged edge); item_map_rolled 30x16 (rolled map tied with a ribbon); item_ledger 22x26 (bound ledger with a strap); item_charter 30x20 (royal charter with a hanging seal); item_contract 26x18 (folded contract with two seals)
  Row 4: item_book_chronicle 20x28 (abbey chronicle with a ribbon marker); item_holy_water 16x24 (stoppered vial with a plain band); item_prayer_beads 20x22 (loop of prayer beads with a small tassel); item_censer 20x22 (hanging censer with a chain); item_reliquary 20x24 (small gilded reliquary casket); item_relic_bone 20x18 (small bone relic laid on a folded cloth); item_saint_medal 18x18 (saint's medallion on a ribbon); item_chalice 14x24 (small chalice)
  Row 5: item_lamp_oil 20x28 (lamp-oil flask with a small spout and a cork); item_salt_pouch 20x18 (small sack of salt); item_herb_bundle 26x24 (tied bundle of herbs and sprigs); item_seed_pouch 20x20 (small seed pouch tied at the neck); item_rope_coil 26x18 (coiled hemp rope); item_bell_hand 18x22 (small hand bell with a wooden handle); item_wheat_sheaf 24x26 (tied sheaf of wheat); item_bucket 20x22 (small wooden bucket with a hoop)
  Row 6: item_sword 26x28 (short sword with a cross guard and a worn grip); item_bellows_patch 20x16 (stitched leather patch); item_oak_plank 30x14 (short oak plank); item_hammer 22x18 (smith's hammer); item_chisel 10x22 (carpenter's chisel); item_saw 28x14 (hand saw); item_leather_roll 22x18 (rolled hide); item_timber_beam 30x16 (short squared timber beam)
  Row 7: item_scepter 14x40 (royal scepter with a plain head); item_orb_royal 18x20 (royal orb with a plain band); item_idol 18x26 (small gold idol on a plinth); item_strongbox 26x22 (iron-bound strongbox with a lock); item_coffer 26x22 (small latched coffer); item_seal_royal 18x18 (royal seal stamp with a crown mark); item_ring_royal 16x16 (royal ring with a stone); item_bottle_perfume 14x20 (glass perfume bottle with a stopper)
  Row 8: item_barley_sack 22x20 (small sack of barley); item_flour_sack 22x20 (small sack of flour); item_onion_bunch 20x22 (bunch of onions tied with twine); item_bone 22x14 (single large soup bone); item_stew_bowl 22x16 (bowl of stew with a spoon); item_apple 14x16 (single apple); item_candle_tallow 12x22 (tallow candle); item_coin_stack 22x16 (short stack of coins)

## 6. What this sheet is

The objects of the missions and the story. Row 1: the keys — iron, chest, gate, rusty,
gold, skeleton, room and a broken half. Row 2: the seals, signets and tokens — the brass
seal matrix, a stick of sealing wax, a signet ring, a wax seal impression, the iron, lead
and abbey tokens and a medallion. Row 3: the papers — an open and a folded letter, a sealed
writ, a torn map fragment, a rolled map, a ledger, a royal charter and a contract. Row 4:
the abbey and the chapel — the chronicle, a vial of holy water, prayer beads, a censer, a
reliquary, a bone relic, a saint's medallion and a chalice. Row 5: the supplies the
townsfolk ask for — lamp oil, salt, herbs, seed, rope, a hand bell, a sheaf of wheat and a
bucket. Row 6: the village and the workshop — a short sword, a stitched leather patch, an
oak plank, a hammer, a chisel, a saw, a rolled hide and a timber beam. Row 7: the castle
and the royal treasure — a scepter, an orb, an idol, a strongbox, a coffer, a royal seal,
a ring and a perfume bottle. Row 8: the market goods — sacks of barley and flour, onions,
a soup bone, a bowl of stew, an apple, a tallow candle and a stack of coins.

## 7. Hard no list

- No text, letters, words, numbers, runes, captions or grid lines on the letters, writs,
  deeds, maps, ledger, charter, contract, seals, tokens or covers. Writing is ruled lines
  and a blot of ink only. A seal, a token, a ring, a cover or a medallion may carry a simple
  pictorial mark (crest, crown, cross, star, shield, spiral) and never a letter, word or
  rune.
- No faces, eyes, mouths, hands or limbs on any object; no creature, person or idol with a
  readable face.
- No grey, no colour, no gradient, no transparency inside a solid object, no drop shadows
  on the background, no cast shadow.
- No frontal elevation, no flat side view, no tilted or rotated object, no two-point
  perspective.
- No object larger than the size of section 5, no object blown up to fill its slot, no
  object crossing a slot border.
- No table, no shelf, no room wall, no floor, no plate rim ring around an object and no
  backdrop: only the object on transparent ground.
- No characters, creatures or people in this sheet (they have their own sheets).
- No remnant of the neighbouring slot bleeding in, no stray dots or fragments.
- No extra objects, no duplicate objects, no empty slot where an object is listed.

Return only the PNG.
