# Dungeon o'Clock — Problems and Risks

Static review of the game as it is in the repository. No test or build was run for this report; every finding comes from reading the Lua sources, the tile pack and the existing tests.

Severity is about the effect on a player or on data integrity, not about how difficult the fix is.

Fixed entries have been removed. The numbers of the remaining entries are kept for reference.

| # | Severity | Area | Short description |
|---|---|---|---|
| 13 | — | Performance / size | Tight size margins and per-frame/per-prop costs to watch |

---

## 13. Performance and size risks

These are not logic bugs, but they are tight constraints worth tracking:

- **Tile packs:** the game reads fourteen 2-bit `RLE2` packs (with `LZ4A` atlases) and **every one of them is on
  the card and none in the app**, in `/sd/data/dungeon_o_clock/`: the shared `creatures.tpk` (768 sprites,
  598,478 bytes: the knight, the townsfolk, the zone monsters, the hearts, the `npc_talk` sign and the
  `minimap_frame` medallion), the shared `items.tpk` (128 sprites, 23,258 bytes: the 128 `item_*` objects of the
  two item sheets) and twelve zone packs (268 sprites in each of the eleven, 345 in `abbey`: 264 tile names —
  the 177 generated categories plus the 87 furnishing props — and the four shared sprites, plus 77 Cistercian
  additions in `abbey`): `forest.tpk`
  191,400 bytes, `castle.tpk` 194,924, `abbey.tpk` 254,017, `catacombs.tpk` 185,561, `throne.tpk` 194,800,
  `feast.tpk` 191,340, `kitchen.tpk` 165,444, `barracks.tpk` 186,904, `stable.tpk` 181,775, `alchemy.tpk`
  190,930, `dorm.tpk` 182,652 and `courtyard.tpk` 191,516 — **2,932,999 bytes (2.93 MB) of packs** against a
  12.4 MB littlefs that already holds 5.9 MB of apps: that is why the app carries none, and a board with no card
  in its slot has no tiles at all (`tile_anchors.has` says so for every zone). Only `creatures.tpk` (598,478
  bytes) is over the 512 KiB preload budget a board without extra memory keeps; `pack_preload` in
  `lib/kernel/src/ui.cpp` gives a board with PSRAM a 1 MiB ceiling (`kPackPreloadPsramBytes`), and the largest
  zone pack is `abbey.tpk` (254,017 bytes). **A board with no extra memory keeps the 512 KiB one and reads
  `creatures.tpk` from flash**, one sprite at a time.
- **Main Lua file:** `dungeon_o_clock.lua` is 97,739 bytes against the 98,304-byte `kSourceCap`, a
  **563-byte margin** (`size + 1 >= kSourceCap` is refused, so the real ceiling is 98,302); the probe log
  lives in `probe.lua` (7,378 bytes), the entity registry, silhouette wrapper and clip helper in `sprites.lua`
  (2,116 bytes), the mission generator and stories in `missions.lua` (21,911 bytes), and the path search, the room
  connectivity check and the camera of a cell in `grid.lua` (10,098 bytes) to keep that margin. Any further
  growth of the entry file must move code out to a module before it is added.
  `room_gen.lua` is 64,641 bytes against the 65,536-byte `require` module cap (`kModuleCap`), an 895-byte
  margin — the biggest module; `tile_anchors.lua` 62,038 (the twelve zones: one list of the 341 names, one list
  of boxes and a row of indices per zone, plus the 128 item names and their boxes), `script.lua` 54,796, `layouts_extra.lua` 42,117, `minimap.lua`
  33,227, `dungeon_gen.lua` 24,935, `settings.lua` 21,155, `enemy.lua` 20,084, `roles.lua` 16,692,
  `dialogue.lua` 11,756, `items.lua` 21,869, `missions.lua` 21,911, `grid.lua` 10,098, `battle.lua` 7,474,
  `probe.lua` 7,378, `sprites.lua` 2,116, `difficulty.lua` 1,890, `page.lua` 1,423.
- **Paints of the page:** what costs time on this glass is the number of paints and the area of each one, not the Lua
  (a `du` paint is a wire transfer plus 120 ms of ink for the rectangle it covers, docs/95). One step of the knight
  in a room with people is now **two paints of the step and two of the enemy turn** — the whole turn walking as one
  group, a paint at the middle of its step and one on the arrival, and no paint at all for a character whose box is
  out of the window of the map —, plus the corner war map, which goes up in that same present. Before that it was
  two paints per character of the turn plus the map on every step: nine paints in a room of three people and twelve
  in a room of four, which is what made the game unplayable. The group heuristic (a union box of at most one and a
  half times the area of the boxes) is gone with it: the turn is one box, and `du` pays the whole box anyway.
  What is left to watch: a `gc16` that appears in play (it is ten times the ink of a `du`), the cost of a camera
  move, which composes the room's ground again (a `draw_tile` per floor cell, no image cache for the packs on the
  card), and the `present` of the hour page.
- **View cache:** up to 12 cached ground views at 26,548 bytes each (a 16-byte header plus 26,532 B of pixels), around 318,576 bytes of session memory (about 318 KB). The blocks are below `kBankFromBytes` (32,768) and live in PSRAM, but this should be kept in mind if the view size or cache limit changes.

---

## Quick priority order

1. Watch the size margins and the per-frame/per-prop costs (problem 13).
