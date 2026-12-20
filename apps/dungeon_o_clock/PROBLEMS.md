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

- **Tile packs:** with the 87 furnishing props and the whole generated cast walking (the idle and the two walk
  poses of the four sides of the 16 names) there are twelve packs of 688 sprites each, and **every one of them is on
  the card and none in the app**, in `/sd/dungeon_o_clock/`: `forest.tpk` 734,637 bytes, `castle.tpk` 741,114,
  `abbey.tpk` 715,359, `catacombs.tpk` 713,782, `throne.tpk` 751,377, `feast.tpk` 714,121, `kitchen.tpk` 682,036,
  `barracks.tpk` 710,156, `stable.tpk` 714,122, `alchemy.tpk` 724,441, `dorm.tpk` 720,325 and `courtyard.tpk`
  722,020 (264 tile names — the 177 generated categories plus the 87 furnishing props that are their own art —,
  36 knight frames, 192 NPC frames, the zone monsters, the hearts, the `npc_talk` sign and the `minimap_frame`
  medallion). 8,6 MB of packs against a 12,4 MB littlefs that already holds 5,9 MB of apps: that is why the app
  carries none, and a board with no card in its slot has no tiles at all (`tile_anchors.has` says so for every
  zone). They are over the old 512 KiB preload ceiling and only fit because `pack_preload` in
  `lib/kernel/src/ui.cpp` gives a board with PSRAM a 1 MiB ceiling (`kPackPreloadPsramBytes`); **a board with no
  extra memory keeps the 512 KiB one and reads these packs from flash**, one sprite at a time. The biggest pack is
  `throne.tpk` (751,377 bytes), 297,199 under the 1 MiB ceiling.
- **Main Lua file:** `dungeon_o_clock.lua` is 98,276 bytes against the 98,304-byte `kSourceCap`, a **26-byte
  margin** (`size + 1 >= kSourceCap` is refused, so the real ceiling is 98,302); the probe log lives in
  `probe.lua` (5,571 bytes), the entity registry, silhouette wrapper and clip helper in `sprites.lua` (1,552 bytes), and the
  path search in `grid.lua` (5,016 bytes) to keep that margin. Any further growth of the entry file must move
  code out to a module before it is added. `room_gen.lua` is 63,751 bytes against the 65,536-byte `require` module
  cap (`kModuleCap`), a 1,785-byte margin — the biggest module; `tile_anchors.lua` 57,626 (the twelve zones: one
  list of the 264 names, one list of boxes and a row of indices per zone), `script.lua` 48,524, `minimap.lua`
  29,837, `layouts_extra.lua` 27,560, `dungeon_gen.lua` 23,851, `roles.lua` 16,298, `enemy.lua` 16,548,
  `probe.lua` 5,571, `grid.lua` 5,016, `settings.lua` 9,215, `items.lua` 6,837, `dialogue.lua` 11,610, `sprites.lua` 1,552,
  `difficulty.lua` 1,890, `social.lua` 4,896 (unused copy).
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
- **View cache:** up to 6 cached ground views at roughly 32 KB each plus header, around 200 KB of session memory. The blocks are >= 32 KB and live in the banked memory on the Paper, but this should be kept in mind if the view size or cache limit changes.

---

## Quick priority order

1. Watch the size margins and the per-frame/per-prop costs (problem 13).
