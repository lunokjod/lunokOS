# Dungeon o'clock — Analysis

Static review of the game as it is in the repository on 20/12/2026, updated 21/12/2026, plus the
memory journal and the emulator's session folder. No test and no build were run for this report.

## 1. What the game is and how it is built

An endless isometric dungeon made of single-room levels: a 5 x 5 base plan of 25 rooms plus 6 corridor
levels (31 room levels per dungeon) in four zones (forest, castle, abbey, catacombs), with a separate
three-floor underground labyrinth under the deepest catacombs. The fourteen tile packs live on the
card, in `/sd/data/dungeon_o_clock/`. The current game is saved in `/data/dungeon_o_clock/game.txt` (format
`dungeon_o_clock 15`) and `levels.txt` (format `dungeon_o_clock_levels 12`); the page shape is the
`state` session `v14` with `page=game|map|settings`.

| File | Role |
|---|---|
| `dungeon_o_clock.lua` | Entry file: room builder, camera, view cache, save/load, drawing, touch, combat loop |
| `dungeon_gen.lua` | Dungeon plan generator (`make_world`, with the fixed tavern beside the start) and catacombs generator (`make_catacombs`), both scaled by difficulty |
| `room_gen.lua` | Per-theme room layouts and decoration (`decorate`), with shape carve scaled by difficulty and the HUD counter text including `Missions done/possible` |
| `layouts_extra.lua` | Abbey cloister, library, village, farm, river, mountain, shrine, ruins, traps, alchemist, workshop, tavern, study, tower, forge and castle treasury |
| `roles.lua` | Theme palettes and wall variants |
| `grid.lua` | Dirt path painting, the knight's shortest path, the room connectivity check and the camera of a cell |
| `script.lua` | Who lives in the room, schedules of the eight hours, relations, tasks, enemy counts scaled by difficulty, floor item and mission chest placement, mission talker/chest hooks and the social/shop dialogue (`script.social` is used from here) |
| `enemy.lua` | Line of sight, step towards a target, character records, speech bubbles |
| `page.lua` | Cover of the hole left by a closed overlay: paper and repaint of the widgets under the box, in `du` |
| `minimap.lua` | Circular war map, hour sign, full-page map |
| `tile_anchors.lua` | Generated tile names, per-zone anchor boxes and pack paths |
| `probe.lua` | Probe log of a level including the active mission line, loaded with `require('probe')` |
| `settings.lua` | Settings page, silhouette slider, difficulty picker, game-page item slots with their Use/Drop menu and the Drawer trade page |
| `difficulty.lua` | Difficulty profiles, current/plan value and generator helpers |
| `items.lua` | Coins, typed four-slot drawer with use and drop effects, dynamic quest items, floor pickups, saved item, purse, mission and dropped lines, change hook, sprites and two-sided shop trades |
| `missions.lua` | Deterministic surface mission generator, story table with needs and item rewards, giver key option, chest placement and opening, mission state and save line |
| `dialogue.lua` | Parser of `res/dialogues.txt`, speaker entries by hour/theme/story place, branching replies and the room story places |
| `res/dialogues.txt` | The plain text dialogues, talk hours, story branches and story place definitions (21,416 B) |

## 2. Size and memory budget

| File | Size | Limit | Margin |
|---|---:|---:|---:|
| `dungeon_o_clock.lua` | 97,883 B | 98,302 B (`kSourceCap` 98,304, refused at `size + 1 >= cap`) | **419 B** |
| `room_gen.lua` | 64,663 B | 65,536 B (`kModuleCap`) | **873 B** |
| `tile_anchors.lua` | 61,998 B | 65,536 B | 3,538 B |
| `script.lua` | 54,796 B | 65,536 B | 10,740 B |
| `layouts_extra.lua` | 43,118 B | 65,536 B | 22,418 B |
| `minimap.lua` | 33,227 B | 65,536 B | 32,309 B |
| `dungeon_gen.lua` | 24,935 B | 65,536 B | 40,601 B |
| `settings.lua` | 21,155 B | 65,536 B | 44,381 B |
| `enemy.lua` | 20,084 B | 65,536 B | 45,452 B |
| `roles.lua` | 16,692 B | 65,536 B | 48,844 B |
| `dialogue.lua` | 11,756 B | 65,536 B | 53,780 B |
| `items.lua` | 21,869 B | 65,536 B | 43,667 B |
| `missions.lua` | 21,911 B | 65,536 B | 43,625 B |
| `grid.lua` | 10,979 B | 65,536 B | 54,557 B |
| `battle.lua` | 7,474 B | 65,536 B | 58,062 B |
| `probe.lua` | 7,378 B | 65,536 B | 58,158 B |
| `sprites.lua` | 2,116 B | 65,536 B | 63,420 B |
| `difficulty.lua` | 1,890 B | 65,536 B | 63,646 B |
| `page.lua` | 1,423 B | 65,536 B | 64,113 B |

- The entry file has **419 bytes** of margin on 23/12/2026 after the camera of a cell moved to `grid.lua`
  (`cam_for`), the social panel cover moved to `page.lua`, and the mission generator, dialogue option and chest
  state live in `missions.lua`, so the speech bubbles and the panel are repainted by their own box without
  growing past the cap: the room
  connectivity flood, the surface placement and the camera live in `grid.lua` and `room_gen.lua`, and the dead
  `social.lua` was removed. Any growth must still move code to a module first. `room_gen.lua` has an 873-byte
  margin after the cabinet plain-wall and neighbour rule, the fireplace plain-wall rule, the front-wall prop
  exclusion, the tabletop candelabra, the aligned Great Hall table runs, and the cloister, forge and treasure
  layouts moved to `layouts_extra.lua`, and the mission counter uses `missions.counts`.
- The fourteen packs sum **2,934,698 B** (the shared `creatures.tpk` 598,478 B, the shared `items.tpk`
  23,258 B and twelve zone packs of 165,444 to 255,716 B). The pack preload ceiling is 1 MiB on PSRAM boards
  (`kPackPreloadPsramBytes`); only `creatures.tpk` exceeds the 512 KiB budget without PSRAM.
- The app's payload on littlefs, without `res/source/`, is **1,033,195 B**. `tools/make_disk.py` only leaves
  out the folders named `shots`, `shoots`, `source`, `sources` and `decks`, so the rest of these files
  travels in the image. Of the 1,033,195 B, **292,665 B are not runtime**:
  - `README.md` 148,988 B,
  - `res/icon-source.png` 105,770 B (it is not inside `res/source/`, so it travels),
  - `ANALYSIS.md` 18,844 B (this file),
  - `Tileset_prompt.md` 13,876 B, `PROBLEMS.md` 5,187 B.

## 3. The memory journal

**Historical excerpt**: it predates the atlas rebuild, so the pack it names (`throne.tpk`, 895,198 B) and
the `/sd/dungeon_o_clock/` path are the old ones; the current packs total 2,934,698 B in
`/sd/data/dungeon_o_clock/`.

### 3.1 The numbers

| Block | Bytes | What it is |
|---|---:|---|
| `cache` | 2,048 | Cache index session (`cache_prepare` / `cache_write_index`) |
| `t11`, `t4` | 22,060 | Cached ground of room 11 / room 4: `16` header + `66 B/row x 334 rows` = `16 + 66 x 334` |
| `state` | 1,024 | Page shape (`v14`, `page=game`) |
| ask | 895,198 | `throne.tpk`, exactly the size of the pack in `pack_preload` |
| threshold | 1,091,806 | `895,198 + 192 KB (kImageCacheReserve)`: the free bytes the preload check requires |

### 3.2 What the two excerpts show

First excerpt:

1. The game starts or returns and restores `cache` (2,048 B) and `t11` (22,060 B) from disk.
2. A sprite draw calls `pack_preload` for `throne.tpk`. The free-bytes check passes
   (`free >= 895,198 + 196,608`), but the allocation does not find a contiguous block of 895,198 B.
3. The allocator runs `relieve`: first other apps' blocks (none), then the app in front's own blocks.
   Both are parked first (`does not park` means the disk already has the same bytes, so there is no
   write) and given back: `22,060 + 2,048 = 24,108 B`.
4. The retry fails again: `the memory is short: 0 other apps, 2 of the app in front (24,108 B) given
   back for an ask of 895,198 B`.
5. The pack is **not preloaded**.

Second excerpt:

1. The game is launched from `home_eink`; the splash is drawn (`gl16` 803 ms).
2. The same failure happens again: `relieve` gives back `home_eink`'s four blocks (`state` 1,024,
   `hidden` 512, `usage` 1,024, `apps` 131,072 = **133,632 B**) and the game's own three blocks
   (`t4` 22,060, `state` 1,024, `cache` 2,048 = **25,132 B**): **158,764 B** freed for the 895,198 B
   ask, and the allocation still fails.
3. Here `cache` **is** parked (2,048 B in 9 ms): its content had changed.
4. After a paint, the next touch restores `cache` and `t4` from disk and the next sprite draw evicts
   both again: the same cycle repeats.
5. The same excerpt prints `the list of stops: 256 of 256 slots, 8192 B`: the touch hit-test block
   is at its 256-slot floor, another 8 KB of PSRAM while a page is walked.

So the failure is **fragmentation**, not total exhaustion: the total free bytes pass the pre-check,
but no contiguous block of 895 KB fits. On a board with 4 MB of mapped PSRAM (the Paper, or an
emulator modelling it) the Lua heap, the session blocks and the transient buffers leave the PSRAM cut
into pieces. The excerpt does not name the board; if it came from the T5S3 (8 MB mapped) the same
figure would mean an even fuller PSRAM. The journal alone does not say how big the largest free block
is; `mem` at that moment (with the largest block figure) would tell.

### 3.3 Consequence

- `pack_read_sprite` falls back to the file: **every** `canvas:image` opens
  `/sd/dungeon_o_clock/throne.tpk`, seeks the frame and reads it again. Sprites under `/sd/` are not
  in the decoded-image cache (only `/apps/` paths are cached, `image_cache_path` in `ui.cpp`), so
  every tile of every paint is a card read.
- Every sprite also retries `pack_preload`: a `stat` on the card, the free-bytes check and, when it
  passes, another failed 895 KB allocation.
- The app loses its own cached view and index from RAM; both are on disk, so nothing is lost, but
  they are restored and evicted again on the next cycle.

## 4. Findings

### 4.1 (Fixed 20/12/2026) The view cache leaves zero-filled session files and the index stays empty

**Fixed**: `cache_drop()` destroys `t1`..`t31` when the signature changes or the game is forgotten; a
view block that the index does not list has its old session file destroyed before it is asked; a
restored hit is registered; and the block is asked again after `draw_base` when a relief took it
mid-capture, so the captured ground is kept. The entry file went from 98,167 to 98,264 B (38 B of
margin under the cap). The rest of this section is the description of the problem as it was found.

Evidence in `emulator/sd/session/dungeon_o_clock/`:

- Ten view files `t1 t2 t4 t5 t6 t11 t12 t26 t27 t30`, each **22,060 B**, and **all of them are all
  zeros** (220,600 B of dead files).
- The index file `cache` only contains
  `dungeon_o_clock tiles 20 seed=3364722721 view=524x420\n` followed by zeros: **no keys**.

Mechanism:

1. `ensure_base()` (dungeon_o_clock.lua:1348) asks `sys.session('tN', full)` without checking
   `cache.seen[key]`.
2. While `draw_base()` runs, the first sprite calls `pack_preload`, which fails and calls `relieve`;
   the block just asked for is released and its bytes are all zeros, either written to disk then or
   already there from an earlier cycle (`does not park` avoids the repeated write).
3. At the end of `ensure_base()`, `block:alive()` is false, so neither `capture` nor
   `cache_register(key)` runs. The zero file stays on disk under a key the index does not list.
4. `cache.view_cached()` (dungeon_o_clock.lua:1321) requires `cache.seen[key]`; with an empty index it
   always returns `false`, so the `Loading...` panel shows on every room change. `cache_register()`
   only runs after a successful capture; a restored hit never registers the key, so the index never
   fills again by itself.
5. `cache_prepare`, `cache_reset` and `cache.forget` only destroy keys listed in the index (or in
   `cache.keys`), so orphan files are never removed. A 31-room dungeon can leave up to ~684 KB of
   zeros.
6. `base_head()` (dungeon_o_clock.lua:1300) only carries `magic + cam_x + cam_y`. Because
   `ensure_base()` ignores `cache.seen`, an orphan `tN` from an earlier dungeon with a valid header
   and the same camera would be a hit and would blit another dungeon's ground.

The fix applied on 20/12/2026 covers the four points above: the stale session file of an unseen
key is destroyed before the block is asked, a restored hit is registered, the block is asked again
and captured when it was freed mid-way, and `cache_drop()` destroys all `t1`..`t31` keys when the
signature changes or the game is forgotten. A seed/room header is still not there, but with the
index clean and the unseen file destroyed before asking, a ground of another dungeon is not
restored.

### 4.2 (Fixed 21/12/2026) An enemy that leaves the map window stays in its walk pose

`combat.turn_move` set `e.action = 'walk'` and `e.anim_frame` and returned when the union box was
outside the map window, without adding the enemy to `moves`; no `combat.anim_finish` ran, so an
enemy brought back into view was painted frozen in a walk frame until its next move. **Fixed**: the
off-window branch resets `e.action, e.anim_frame = 'idle', 0` before returning.

### 4.3 (Fixed 21/12/2026) `recover_save()` result is ignored at boot

`boot()` called `recover_save()` without checking the return value. If the `save.commit` marker was
present and a rename could not finish, the game loaded old data and a later `save_game()` ran
`recover_save()` again, which could replace the files with the stale `.next` staged copies.
**Fixed**: when `recover_save()` returns false, boot logs it and removes the marker and the staged
`.next` files, so the previous save is kept and a later save cannot replay the discarded commit.

### 4.4 (Fixed 21/12/2026) `PROBLEMS.md` entry 13 is out of date

`PROBLEMS.md` said the view block was ">= 32 KB and live in the banked memory on the Paper" and
counted "~200 KB" for six views. With the current page the view block is **26,548 B**, below
`kBankFromBytes` (32,768), so it lives in **PSRAM**, and the twelve views of the LRU are **318,576 B** (about 318 KB). The pack list
there and here also described the pre-atlas twelve packs of 688 sprites and 8.6 MB; the current set
is fourteen packs (the shared `creatures.tpk` and `items.tpk` plus twelve zone packs, 268 sprites each and
345 in `abbey.tpk`) in
`/sd/data/dungeon_o_clock/`, 2,934,698 B in total. Both documents now say this.

### 4.5 (Fixed 21/12/2026) `tile_anchors` grows with every zone visited

`tile_anchors.lua` kept, per zone, a `paths` table (335 strings) and a `boxes` table (4-number
tables) and never freed them (a rough estimate of ~50 KB per zone, about 640 KB with all twelve
visited, all in PSRAM), on top of the static `kName`, `kBox` and `geom` tables loaded once with the
module (~70 KB). **Fixed**: only the current zone's paths and boxes are kept; when `M.zone` changes
the two tables are dropped and rebuilt from the module's own tables on demand. The generator
`tools/dungeon_new_tiles.py` writes the same code.

### 4.6 (Storage) Non-runtime bytes in the littlefs image

See section 2: 292,665 B of the 1,033,195 B payload, led by `README.md` (148,988 B) and
`res/icon-source.png` (105,770 B). `luac.out` (132,202 B) was an untracked artifact of the checkout
where this note was written and is not in the tree now. Removing them is free space on a 11.9 MB
disk that holds the system and apps.

## 5. The hour of the office and how the NPCs are told

The observation "the NPCs are told 8 times per game day, every ~22 minutes" is the design of the
clock in `minimap.lua`:

- `M.hours = { 'Matins', 'Lauds', 'Prime', 'Terce', 'Sext', 'None', 'Vespers', 'Compline' }`.
- `kCycleMs = 3 hours of wall clock`; each hour lasts `10,800,000 / 8 = 1,350,000 ms` = **22 min
  30 s**. A game day is one 3-hour wall-clock cycle, so there are **8 bells per game day**.
- `minimap.now_ms()` reads `time.now_ms()` (the board clock) when it is valid, otherwise
  `sys.time_ms()`. The hour index and `day()` count from the saved `mini.day_at` (the first Matins
  of the run, stored as `day_at` in `game.txt`) when it is set, so both keep turning while the game
  is closed; a save without it keeps the old wall-clock absolute hour. A new game writes the
  sentinel `-1`, which `minimap` resolves to one hour before now so the run opens at Lauds, the
  first daylight hour.
- `minimap.hour_page()` calls `hour_tick` once while building the page, and the run loop
  (`dungeon_o_clock.lua:2707`) calls `minimap.hour_tick(kMini)` every 20 ms. On the first call
  (`mini.hour == 0`) it sets the index and returns no bell; afterwards, when the index changes it
  invalidates the hour sign and returns `'The bell rings <name>.'`. The loop then puts that in the
  hint line and calls `combat.hour_change()`.

**There is no event sent to each NPC**: the hour is pushed into the room's character list.

- `combat.hour_change()` calls `script.hour(npc_ctx(), kMini.hour)` and invalidates the map canvas.
- `script.hour(ctx, hour)` walks `ctx.enemies` — every character of the **current room** — and:
  - decides visibility with `M.visible_at` (bat only at Matins, wolf only at Vespers); a character
    in `respect_until` stays visible;
  - recomputes the task with `M.task(ctx, e, M.act(variant, hour, theme, e))`, which sets `e.act`,
    `e.goal` and `e.wander` (sleep, stand, field, home, patrol, wander, or the monk's per-theme
    hour);
  - calls `show(...)` to put it in `at` / out of `at` and update `blocked`, and hides it when the
    task is `sleep`;
  - sets `e.want_talk = (act ~= 'sleep') and (M.talks_at(variant, hour) or M.trades_at(variant, hour))`
    unless it is respecting a corpse, so an awake shopkeeper is available at every hour; an idle one draws
    the `$` trade bubble, a talker the `!` of the sprite, a signpost `i` and respect `:-(`.
- Other rooms are not updated while the player is away. `script.hour` is also called at the end of
  `build_room()` (line 650) and when the page is rebuilt (`build_page`, line 1588), so a room
  applies the current hour when it is entered or the page is built again; the `levels.txt` record
  keeps the previous `visible` and `want_talk` flags until then.

A consequence worth knowing: a run's clock is counted from its first Matins and keeps turning with the
game closed; an old save without `day_at` still follows the wall clock.

## 6. Suggested order of work

1. ~~Fix the view cache bookkeeping (4.1)~~ — done on 20/12/2026: unseen view file destroyed before
   asking, restored hit registered, re-ask and capture after a relief, `t1`..`t31` cleaned on signature
   change (a seed/room header is still optional).
2. ~~Fix the off-window walk pose (4.2)~~, ~~the ignored `recover_save()` return (4.3)~~,
   ~~`PROBLEMS.md` (4.4)~~ and ~~the `tile_anchors` cache (4.5)~~ — done on 21/12/2026.
3. Measure PSRAM with `mem` during the warning to confirm that the largest pack (`creatures.tpk`,
   598,478 B) fits once the cache is clean, or whether the Lua heap / pack size has to shrink.
4. Remove non-runtime files from the littlefs payload (4.6).
