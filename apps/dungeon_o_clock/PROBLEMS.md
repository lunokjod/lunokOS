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

- **Tile packs:** the game reads fifteen 2-bit `RLE2` packs (with `LZ4A` atlases) and **every one of them is on
  the card and none in the app**, in `/sd/data/dungeon_o_clock/`: the shared `creatures.tpk` (768 sprites,
  604,622 bytes: the knight, the townsfolk, the zone monsters, the hearts, the `npc_talk` sign and the
  `minimap_frame` medallion), the shared `items.tpk` (128 sprites, 24,282 bytes: the 128 `item_*` objects of the
  two item sheets), the shared `trees.tpk` (16 sprites, 102,168 bytes: the sixteen mature trees of
  `prompt_trees.png`) and twelve zone packs (275 sprites in the eleven, 276 in `forest` and 343 in `abbey`,
  `feast` and `courtyard`: 271 tile names and the four shared sprites in the eleven, 272 in `forest` and 339 in
  `abbey`, `feast` and `courtyard`): `forest.tpk`
  199,103 bytes, `castle.tpk` 203,875, `abbey.tpk` 257,688, `catacombs.tpk` 195,378, `throne.tpk` 204,937,
  `feast.tpk` 275,707, `kitchen.tpk` 172,923, `barracks.tpk` 194,864, `stable.tpk` 190,271, `alchemy.tpk`
  200,770, `dorm.tpk` 187,500 and `courtyard.tpk` 267,875 — **3,281,963 bytes (3.28 MB) of packs** against a
  12.4 MB littlefs that already holds 5.9 MB of apps: that is why the app carries none, and a board with no card
  in its slot has no tiles at all (`tile_anchors.has` says so for every zone). Only `creatures.tpk` (604,622
  bytes) is over the 512 KiB preload budget a board without extra memory keeps; `pack_preload` in
  `lib/kernel/src/ui.cpp` gives a board with PSRAM a 1.25 MiB ceiling in eight slots (`kPackPreloadPsramBytes`
  and `kPackCacheSlots`), and the largest zone pack is `courtyard.tpk` (239,170 bytes) — the eight packs a room
  may draw from fit at once. **A board with no extra memory keeps the 512 KiB one and reads `creatures.tpk`
  from flash**, one sprite at a time (and the decoded sprite is cached, validated by the pack's size and time).
- **Main Lua file:** `dungeon_o_clock.lua` is 96,440 bytes against the 98,304-byte `kSourceCap`, a
  **1,863-byte margin** (`size + 1 >= kSourceCap` is refused, so the real ceiling is 98,302); it crossed the
  ceiling at 98,591 bytes and the app did not start at all (`too big to run: /apps/dungeon_o_clock/...`), which is
  why the file of the rooms the dungeon has found is `levels.lua` (3,180 bytes) and the head of the page —the
  counters with the marks of `res/marks.ttf` and the purse over the bag— is `hud.lua` (5,218 bytes) now: the probe log
  lives in `probe.lua` (12,198 bytes), the entity registry, silhouette wrapper and clip helper in `sprites.lua`
  (2,116 bytes), the mission generator and stories in `missions.lua` (23,582 bytes), and the path search, the room
  connectivity check and the camera of a cell in `grid.lua` (13,929 bytes) to keep that margin. Any further
  growth of the entry file must move code out to a module before it is added.
  A module has the same ceiling since 1.2.11 (`kModuleCap` = `kSourceCap` = 98,304 B; it was 65,536 B and
  `tile_anchors.lua`, 65,641 bytes, went over it and the game died at its first line). Since 1.2.12 the boxes of
  every sprite are in the directory entries of the packs (`TPK2` version 2) and `tile_anchors.lua` is 3,412 bytes:
  `room_gen.lua` 65,034, `layouts_extra.lua` 60,490,
  `script.lua` 58,133, `minimap.lua`
  33,227, `dungeon_gen.lua` 697, `settings.lua` 21,155, `enemy.lua` 20,084, `roles.lua` 16,938,
  `dialogue.lua` 11,756, `items.lua` 21,869, `missions.lua` 23,582, `grid.lua` 13,929, `battle.lua` 7,474,
  `probe.lua` 12,198, `sprites.lua` 2,116, `difficulty.lua` 1,675, `page.lua` 1,423, `levels.lua` 3,180,
  `hud.lua` 5,218.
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
