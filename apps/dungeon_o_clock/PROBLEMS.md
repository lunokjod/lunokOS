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

- **Tile packs:** the game reads thirteen 2-bit `RLE2` packs (with `LZ4A` atlases) and **every one of them is on
  the card and none in the app**, in `/sd/data/dungeon_o_clock/`: the shared `creatures.tpk` (708 sprites,
  550,979 bytes: the knight, the townsfolk, the zone monsters, the hearts, the `npc_talk` sign and the
  `minimap_frame` medallion) and twelve zone packs of 268 sprites each (264 tile names — the 177 generated
  categories plus the 87 furnishing props that are their own art — and the four shared sprites): `forest.tpk`
  196,816 bytes, `castle.tpk` 198,258, `abbey.tpk` 189,918, `catacombs.tpk` 189,350, `throne.tpk` 198,956,
  `feast.tpk` 191,753, `kitchen.tpk` 169,935, `barracks.tpk` 190,543, `stable.tpk` 185,849, `alchemy.tpk`
  194,496, `dorm.tpk` 186,756 and `courtyard.tpk` 196,617 — **2,840,226 bytes (2.8 MB) of packs** against a
  12.4 MB littlefs that already holds 5.9 MB of apps: that is why the app carries none, and a board with no card
  in its slot has no tiles at all (`tile_anchors.has` says so for every zone). Only `creatures.tpk` (550,979
  bytes) is over the 512 KiB preload budget a board without extra memory keeps; `pack_preload` in
  `lib/kernel/src/ui.cpp` gives a board with PSRAM a 1 MiB ceiling (`kPackPreloadPsramBytes`), and the largest
  zone pack is `throne.tpk` (198,956 bytes). **A board with no extra memory keeps the 512 KiB one and reads
  `creatures.tpk` from flash**, one sprite at a time.
- **Main Lua file:** `dungeon_o_clock.lua` is 97,100 bytes against the 98,304-byte `kSourceCap`, a
  **1,202-byte margin** (`size + 1 >= kSourceCap` is refused, so the real ceiling is 98,302); the probe log
  lives in `probe.lua` (7,378 bytes), the entity registry, silhouette wrapper and clip helper in `sprites.lua`
  (2,106 bytes), the mission generator in `missions.lua` (13,056 bytes), and the path search, the room
  connectivity check and the camera of a cell in `grid.lua` (10,098 bytes) to keep that margin. Any further
  growth of the entry file must move code out to a module before it is added.
  `room_gen.lua` is 63,022 bytes against the 65,536-byte `require` module cap (`kModuleCap`), a 2,514-byte
  margin — the biggest module; `tile_anchors.lua` 57,891 (the twelve zones: one list of the 264 names, one list
  of boxes and a row of indices per zone), `script.lua` 53,597, `layouts_extra.lua` 33,048, `minimap.lua`
  33,227, `dungeon_gen.lua` 24,935, `settings.lua` 20,986, `enemy.lua` 20,084, `roles.lua` 16,298,
  `dialogue.lua` 11,610, `items.lua` 17,836, `missions.lua` 13,056, `grid.lua` 10,098, `battle.lua` 7,474,
  `probe.lua` 7,378, `sprites.lua` 2,106, `difficulty.lua` 1,890, `page.lua` 1,423.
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
- **View cache:** up to 12 cached ground views at 22,060 bytes each (a 16-byte header plus 22,044 B of pixels), around 264,720 bytes of session memory (about 265 KB). The blocks are below `kBankFromBytes` (32,768) and live in PSRAM, but this should be kept in mind if the view size or cache limit changes.

---

## Quick priority order

1. Watch the size margins and the per-frame/per-prop costs (problem 13).
