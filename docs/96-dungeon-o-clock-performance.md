# 96 · Dungeon o'clock performance study

Status: implemented, 16 December 2026. This file is not committed.
Scope: `apps/dungeon_o_clock` and the kernel paths it uses (`canvas:image`, `canvas:capture`,
`canvas:blit`, session blocks, `ui.present`, IT8951/e-paper refresh costs).

This document records where Dungeon o'clock spends its time, which of those costs are structural and
which were bugs in the implementation, and the improvements in priority order. Phases 1 and 2 are
implemented and validated (targeted app test and `lilygo-t5s3-idf` build); Phase 0/3 measurements
on the board remain open. The numbers in the code paths are exact;
timings marked as measured come from `docs/95`, and the performance effect must still be confirmed
on the board.

---

## 1 · Summary

The study found the application was slow for four independent reasons, in decreasing order of impact:

1. **Every sprite was read and decoded from a PNG on every draw.** `canvas:image` had no decoded-image
   cache. The tiles were 8-bit RGBA PNGs with only three colours and are now 2-bit palette PNGs; in
   kernel 1.1.94 a bounded decoded-image LRU caches `/apps/` pictures, so the file read and decode
   happen once per picture per app run instead of on every draw. Before it, a new room view performed
   dozens of file reads and decodes and the character sprites were decoded on every animation frame.
2. **The tile cache stored 157 200 B per view and could keep 12–18 views (~2–3 MB).** The blocks
   live in PSRAM (only one block ≥ 32 KB can use the banked memory), were restored from and written
   to flash, and `canvas:capture`/`canvas:blit` allocated an additional 157 KB temporary buffer on
   every call. It is now 39 600 B per view (1 bit per pixel) with an LRU of 6 views and no full-block
   temporary; the remaining flash traffic is 4× smaller.
3. **Every partial frame re-blitted the whole base and could draw it twice.** `draw_map` used to blit
   the entire 524 × 600 base even when only the knight box changed. After a cache miss the base was
   drawn and then blitted back; if the cache block could not be allocated, the whole base was decoded
   twice on every animation frame. Dirty-rectangle blits and the separated base/cache state remove
   the duplicate passes.
4. **Combat and walking issued too many blocking e-paper refreshes.** One attack plus the enemy
   response could be 10 `du` presents plus 2 `gld16` presents, each with a fixed ink cost and often a
   20 ms polling wait. A view change always paid a `du` "Loading..." pass plus a full `gld16` pass,
   even when the view was already cached. Combat is now non-blocking with fewer frames, one clean per
   turn, and cached views skip the loading pass.

Two smaller problems add to the above:

- `update_walk` saves `/data/dungeon_o_clock/game.txt` with `fs.mkdir` + `fs.write` on every cell.
- The hint reset in `start_walk` pays an extra `gld16` present before walking after a death or a new
  dungeon.

Current state (16 December 2026): both smaller problems and all four main groups have an
implementation. The view cache is now 1 bit per pixel with an LRU of 6 views (about 238 KB instead of
1.9–2.8 MB), `capture`/`blit` use direct PSRAM pointers and dirty rectangles, saves are deferred,
and combat is a non-blocking queue with fewer frames and one clean per turn. Decoded pictures of the
app's read-only room are cached in a 64-entry, 1 MB LRU in the extra memory; RLE2 frames keep two bits
a pixel, app cache hits do not ask flash, and the 400 KB pack is read once when it fits. The
repeated-floor path (the compact RLE2 row draw is four pixels at a time, but the floor is
still stamped per cell) and on-board measurements are still open.

---

## 2 · Performance model used by this study

The game runs on e-paper. A paint is not free and cannot overlap the next paint:

- `du`: 120–128 ms of ink (`hal::ink_ms_of`, `lib/hal/include/hal/hal.h`; also measured on the T5S3 in
  `lib/hal_t5s3/include/t5s3/epd47.h`). On the Paper the wire time is added: a full-page `du`
  transfer is around 250 KB at 4 bits per pixel.
- `gld16`, `gc16`, `gl16`: 414–450 ms of ink in the tables; on the Paper a full-page `gld16` paint was
  measured at about 799 ms (`docs/95`, D-2b).
- On the IT8951 (M5 Paper), `It8951::flush()` waits for the previous paint before loading the next
  image (`lib/hal_esp32/src/it8951.cpp`), and a cleaning mode whose region is at least half the glass
  is expanded to the whole glass.
- `ui.present` returns before the ink finishes; `ui.idle()` is the question "has the ink finished?".
  The application currently waits for it with 20 ms polling sleeps.

For comparison, `docs/93` fixes the visual sizes; the performance work must not change the sprite
sizes or use illegible text to save paints.

---

## 3 · Findings

### 3.1 · Sprites: PNG read and decode on every `canvas:image` (now cached)

**Where:** [`sprite()`](../apps/dungeon_o_clock/dungeon_o_clock.lua) line 950,
[`draw_base()`](../apps/dungeon_o_clock/dungeon_o_clock.lua) line 965, and the kernel
`canvas_image()` in [`lib/kernel/src/ui.cpp`](../lib/kernel/src/ui.cpp) line 3605.

`sprite()` calls `canvas:image(x, y, path, w, h, nil, true)` for every tile, wall, prop, rug, surface
item and character. The kernel call does not cache anything: on every call it performs `vfs::stat`,
allocates a PSRAM buffer for the whole file, calls `vfs::read_file`, reads the header with
`img::read_info`, allocates the decoder scratch, and decodes the PNG. The redraw clipping check
(`clip_to_redraw`) happens **after** the file has been read, so even a sprite outside the dirty
region costs a `stat`, a read and an allocation.

Per view:

- A 7 × 7 room has 49 floor cells, each drawing the same floor sprite; before the sprite cache the
  floor tile was decoded once per cell, 30–49 times for a single room.
- A view draws roughly 50–80 sprites once walls, rugs, props and door thresholds are included.
- During walking and combat, `combat.draw` calls `sprite()` for the knight and for every enemy in the
  current room on every partial frame. The knight is a 240 × 180 sprite.

Asset facts at the time of the study, and current state:

- At the time, all 278 sprites were 8-bit RGBA PNGs with exactly three colours: transparent, black and
  white. They are now 2-bit paletted PNGs (colortype 3, bitdepth 2, `tRNS`), pixel-identical to the
  previous files, and the themed rooms and hearts bring the set to 320 sprites averaging about 401 B. `save_sprite()` in
  [`tools/make_dungeon_o_clock_tiles.py`](../tools/make_dungeon_o_clock_tiles.py) line 157 writes
  the palette form, and all `res/tiles/` assets were regenerated.
- A floor/wall/tile sprite is 128 × 160; its decoded RGBA image is 81 920 bytes.
- A character sprite is 240 × 180; its decoded RGBA image is 172 800 bytes.
- The PNG files are small, and the decoder now runs once per picture: the decoded rows (four bits a
  pixel) and the transparency mask (one bit a pixel) are kept in the bounded LRU described below.

**Improvements and status**

1. **Done: write the sprites as paletted PNGs with transparency (2 bits per pixel + `tRNS`).** The
   PNG decoder already supports palette depth 1, 2, 4 and 8 and applies `tRNS` to the alpha mask
   (`lib/img/src/png.cpp`, `sample_at` and `one_row`). A 128-pixel row now has 32 data bytes + 1
   filter byte instead of 512 + 1; the inflate/unfilter work drops by roughly 16×. `save_sprite()`
   writes palette index 0 as transparent, 1 as black and 2 as white.
2. **Done: cache decoded sprites.** `canvas_image()` keeps a bounded LRU of decoded `/apps/` pictures
   in `pal::extra_memory()`: 64 entries, 1 MB total, 64 KB per picture, with a 192 KB free-memory
   reserve. An RLE2 frame is stored at two bits a pixel (transparent/ink/paper): 128 × 160 is about
   5.2 KB and 240 × 180 about 10.9 KB; other formats keep four bits plus a one-bit mask. A hit of the
   read-only app room draws from the cache without a `vfs::stat`; the `TPK2` pack up to 512 KB is read
   once into extra memory, with the flash path as fallback. `cache` is cleared in `attach_the_view()`
   when the app changes, and `/data` and `/sd` files are never cached.
3. **Done: check clipping before reading the file.** `canvas_image()` now checks
   `clip_to_redraw(canvas, target.x + x, target.y + y, w, h)` before `vfs::stat` and the file read
   when `w` and `h` are given. Enemies outside the dirty box cost no file read during partial
   presents.
4. **Partly done: draw RLE2 cache rows four pixels at a time.** The compact entry has a lookup-table
   fast path for masked and opaque rows; the remaining part is to stop stamping the same floor tile
   once per cell. With decoded sprites cached, drawing the
   floor costs no decoder but still loops over the cells; alternatively, add a way to create a
   repeated floor layer in one pass. This is secondary to the palette PNG and sprite-cache changes.

### 3.2 · View tile cache: from 157 KB per view to 1 bit per pixel

**Where:** `map_row_bytes()` line 1027, `cache_prepare()` line 1048, `ensure_base()` line 1157,
`cache.hit_view()` line 1123 and `cache.blit_base()` line 1201 in
[`apps/dungeon_o_clock/dungeon_o_clock.lua`](../apps/dungeon_o_clock/dungeon_o_clock.lua); the session
implementation in [`lib/kernel/src/session.cpp`](../lib/kernel/src/session.cpp) (`direct()` line 872);
the capture/blit helpers in [`lib/luabind/src/luabind.cpp`](../lib/luabind/src/luabind.cpp)
(`l_canvas_capture` line 11971, `l_canvas_blit` line 12075).

The study measured `map_bytes()` as `(map_w // 2) * map_h`: on the Paper page geometry (540 × 892,
map window 524 × 600) a single cached view was **157 200 bytes**. Six rooms with up to two or three
tram cameras produced roughly 12–18 views, i.e. **1.9–2.8 MB of session blocks** for one dungeon.

That overhead came from a 4-bit block per view, whole-block copies in `capture`/`blit`, and a large
number of persisted views. The implementation now:

- stores the cache at **1 bit per pixel**: `map_row_bytes() = (map_w + 7) // 8` = 66 bytes for 524
  pixels, so `map_bytes() = 66 × 600 = 39 600 B` and a session block is **39 616 B** with the 16-byte
  header (about 4× less than before);
- uses `cache.version = 4` and magic `DNG1B001`; the index also stores at most `cache.limit = 6`
  views, and `cache.touch()`/`cache_register()` maintain an LRU that evicts the oldest key with
  `sys.session_destroy()`. Six views are about **238 KB**, not 1.9–2.8 MB;
- still persists views in `/session/dungeon_o_clock/<key>` and restores a seen key with
  `sys.session(key, full)` or `cache.hit_view()`, so the warm-start behaviour is preserved;
- packs capture rows MSB-first in `l_canvas_capture(..., 1)`: bit 1 is paper (level ≥ 8) and bit 0 is
  ink. The rows are written directly from `UIOps::canvas_pixels` in 512-byte session writes, with no
  full-block temporary;
- reads back a **source rectangle** in `l_canvas_blit(..., 1)` through `SessionOps::direct()` when
  the block is linear PSRAM, calling `canvas_bitmap_1bit`; a banked block reads only the needed
  rectangle rows into a tight temporary buffer;
- removes the stale `sys.session_destroy('map')` from `cache_prepare()`.

Remaining characteristics and open work:

- Session blocks of 32 KB or more still try the single banked-memory region first; only one block
  fits there, so the other views live in PSRAM. `session::flush()` still parks changed blocks to
  flash when the app closes, now with 4× smaller blocks.
- `session::relieve()` can still park a block under PSRAM pressure, but the 157 KB temporary
  allocations that used to trigger relief during every blit are gone.
- `cache_write_index()` still rewrites the 2048-byte index block whenever a new view is registered;
  deferring that write is open.
- The index is 2048 bytes; at roughly 20 bytes per key it holds around 100 keys, far more than the
  6-key LRU, so it is not under pressure. Orphaned session files remain possible only if a run is
  interrupted between allocating a block and writing the index.

**Improvements and status**

1. **Done: store the view cache in 1 bit per pixel.** 524 × 600 bits is 39 600 B in rows of 66 bytes
   (4× less), with `canvas_bitmap_1bit`/`put_bitmap_1bit` in the kernel and the 1-bit capture/blit
   path in `luabind`.
2. **Done: bound the cache.** `cache.limit = 6` evicts the least-recently-used view key and destroys
   its session block; the warm-start behaviour is kept in a compact representation.
3. **Done: remove the full-block temporary copies.** A linear PSRAM block is read directly through
   `SessionOps::direct()`; a banked block reads only the needed rectangle rows. Capture packs rows
   directly from the canvas and writes them to the session block in chunks.
4. **Partly done: remove the stale `map` destroy and defer the index write.** The stale destroy is
   removed; `cache_write_index()` is still called on each registration.

### 3.3 · Every partial frame blits the whole base, and failures redraw it twice

**Where:** `draw_map()` line 1219, `ensure_base()` line 1157, `cache.blit_base()` line 1201,
`paint_partial()` line 1445 and `combat.start_clean()` line 1924 in
[`apps/dungeon_o_clock/dungeon_o_clock.lua`](../apps/dungeon_o_clock/dungeon_o_clock.lua);
`put_bitmap_1bit()` line 1383 and `canvas_bitmap_1bit()` line 4069 in
[`lib/kernel/src/ui.cpp`](../lib/kernel/src/ui.cpp); `l_canvas_blit()` line 12075 in
[`lib/luabind/src/luabind.cpp`](../lib/luabind/src/luabind.cpp).

`draw_map(canvas)` is the canvas `on_draw` callback. At the time of the study, when the base was
valid it executed:

```lua
canvas:blit(map_block, cache.header, 0, 0, map_w, map_h)
```

`l_canvas_blit` copied the full 157 KB into a temporary buffer every time; `put_bitmap` then walked
the affected pixels one by one. A walk frame changes only the union of the knight's old and new
boxes (roughly 112 × 120 pixels), but the full-map copy happened on every such frame (2–3 times per
cell walked).

Two separate waste paths existed around `ensure_base`:

- **Cache miss:** `ensure_base()` called `draw_base(map_canvas)` to produce the base, captured it,
  and marked the base valid. The subsequent `present` called `draw_map()`, saw `base_valid()` true,
  and blitted the same pixels back over the canvas: a redundant full-map copy.
- **No cache block (capture fails or `sys.session` returns `nil`):** `map_captured` stayed false, so
  `base_valid()` was false. `paint_partial()` called `ensure_base()` on every frame, which called
  `draw_base()` again, and then `draw_map()` also took the `else draw_base(canvas)` branch. The
  result was **two full `draw_base()` passes per animation frame**, each reading and decoding every
  sprite in the room.

**Improvements and status**

1. **Done: blit only the dirty rectangle.** `canvas:blit` now accepts `source_stride`, `source_x`,
   `source_y` and `bits` (args 9–12). `cache.blit_base()` clips the pending rectangle to the map,
   aligns the source column down to a multiple of 8 pixels for the 1-bit rows, and calls
   `canvas:blit(map_block, cache.header, x0, y0, w, h, nil, map_row_bytes(), x0, y0, 1)`. The
   kernel copies only the intersecting rectangle (through `put_bitmap_1bit`), with no full-map
   temporary; on a full present the loop still covers all 314 400 pixels, but without the extra
   157 KB copy.
2. **Done: decouple "base is already in the canvas" from "a cache block exists".** `ensure_base()`
   is now called only from `boot()` and `show_map()`, never from `paint_partial()` or the walking
   path. `cache.fresh` records that `draw_base()` just painted the canvas, so the following
   `draw_map()` skips the blit once. With no cache block, the fallback now draws the base once per
   partial present instead of twice; a real restore still needs a valid view block, and the decoded
   sprite cache only makes that fallback decode cheaper.
3. **Done: skip the redundant blit after a draw.** On a capture miss `ensure_base()` draws the base
   and sets `cache.fresh = true`; `draw_map()` consumes that flag without blitting the same pixels
   back. A cache hit sets `cache.fresh = false` and uses the dirty-rectangle blit path.

### 3.4 · Too many blocking refreshes in combat, walking and view changes

**Where:** `wait_for_ink()` line 1388, `show_loading()` line 1395, `show_map()` line 1405,
`paint_partial()` line 1445, `start_walk()` line 1620, `update_walk()` line 1634 and the combat
queue lines 1826–1979 in
[`apps/dungeon_o_clock/dungeon_o_clock.lua`](../apps/dungeon_o_clock/dungeon_o_clock.lua).

Costs at the time of the study:

- **Walking:** every cell took 360 ms (`kStepMs`) and drew 2–3 `du` frames, each blocking on
  `ui.idle()`. At the end a `clean_after_walk()` sent a `gld16` of the union of all boxes visited by
  the whole path. If the union covers at least half the glass on the IT8951, the driver expands it
  to the whole screen, paying a full-page `gld16`.
- **Combat:** one knight attack was 3 attack frames + 2 hit frames (or 3 death frames), each a
  blocking `du` present via `paint_partial(..., true)`, followed by `clean_after_walk()` (a `gld16`).
  Then `enemy_turn()` ran for every awake enemy: an adjacent enemy did 3 attack frames + 2 player
  hit frames; a moving enemy did 2 walk frames. A second `clean_after_walk()` followed. An attack
  plus one counterattack was **about 10 `du` + 2 `gld16` presents**, which is several seconds with
  the e-paper ink times; two enemies made it worse. Each present also paid the 20 ms `wait_for_ink`
  polling granularity.
- **View change:** `show_loading()` set `loading_view`, invalidated the whole map canvas and did a
  full `du` present of the "Loading..." panel; `show_map()` then did a full `gld16` present of the
  new section. That was two full refreshes even when the new view was already in the tile cache.
- **Hint reset:** after a death or a new dungeon, the hint text differs from `kDefaultHint`.
  `start_walk()` cleared it with `ui.present(kCleanMode)` + `wait_for_ink()` before the first step,
  another `gld16` paint.
- **First touch:** `fresh_touch` caused an extra `ui.present(kCleanMode)` + wait before the first tap
  after `build_page()` (usually no damage, but still an unnecessary round trip).

**Improvements and status**

1. **Done: make animation non-blocking.** Combat is now a queue of tasks (`combat.queue`,
   `combat.active`, `combat.queue_run()`, lines 1826–1979) advanced from the main loop by
   `combat.update(now)` before `update_walk(now)`. Each task checks `ui.idle()` and the frame
   interval; `wait_for_ink()` is no longer called from combat frames. The main loop yields with
   `sys.delay(20):await()` instead of polling inside an animation.
2. **Done: reduce the number of animation frames.** Player attack `{0, 2}`, hit `{0}`, death
   `{0, 2}`; enemy attack `{0, 2}`, hit `{0}`, death `{0, 2}`; enemy walk paints one frame at the
   destination. The constants `kAnimFrameMs = 100` and `kWalkFrameMs = 180` are unchanged for now.
3. **Open: batch enemy turns.** One clean per turn is done, but each enemy still gets its own paint
   sequence in `start_enemy_turn()`; computing several enemy moves into one repaint is not
   implemented.
4. **Done: one clean per turn.** The old `clean_after_walk()` on every attack/move is gone.
   `clean_add()` accumulates the boxes of the player action plus the enemy response into
   `walk.clean`, and `combat.start_clean()` (line 1924) issues one `gld16` at the end through
   `combat.clean_task()`. `combat.finish_enemy_turn()` clears `combat.busy` only after that clean.
5. **Done: avoid the loading pass on cache hits.** `cache.hit_view()` (line 1123) checks the live
   block magic or opens a seen key; door, tram and post-death transitions call
   `if not cache.hit_view() then show_loading() end` before `show_map(kCleanMode)`. The
   `Loading...` `du` pass is paid only on a cache miss.
6. **Done: do not present the hint separately.** `start_walk()` updates the hint text without a
   `ui.present()`; the change is folded into the next map paint. `fresh_touch` now presents only if
   `ui.damage() > 0` or the map canvas has damage.
7. **Done: overlap the loading panel with the next room.** `show_loading()` presents the `du`
   panel without waiting; `show_map()` builds and draws the room while that ink moves and waits
   only before the final present. A normal path-end save is deferred up to 1.2 s and the cache
   index is written on pause or close.
8. **Open: reconsider `kStepMs` and frame intervals.** `kStepMs = 360`, `kAnimFrameMs = 100` and
   `kWalkFrameMs = 180` are still the original values; tuning needs Phase 0/3 measurements on the
   board.

### 3.5 · Disk write on every cell

**Where:** `ensure_ground()` line 829, `save_game()` line 836, and its callers in
`apps/dungeon_o_clock/dungeon_o_clock.lua`.

At the time of the study `save_game()` did:

```lua
local ground = fs.data()
if ground ~= nil then pcall(fs.mkdir, ground) end
...
local written, why = fs.write(fs.data(kGameFile), body)
```

Every arrived cell called `fs.mkdir` (even though the folder already exists) and `fs.write` of the
small `game.txt`. On littlefs this was a metadata operation and a file write every ~360 ms during a
walk; it could block the main loop and wore the flash.

**Status: implemented**

- `ensure_ground()` runs once in `boot()`; `save_game()` no longer calls `fs.mkdir`.
- Per-cell saves are gone. `save_game()` is called at the end of a path (`update_walk()` line 1686),
  when going down the stairs (`update_walk()` line 1651), on death (`combat.restart_after_death()`
  line 2024), at the end of a fresh-game boot (line 2135), and in `on_pause()`, `on_save()` and
  `on_close()` (lines 2162–2166). The format is now `dungeon_o_clock 4` with the counters
  `cleared` and `kills`; a `dungeon_o_clock 3` file is still read with zero counters.

### 3.6 · Minor observations

- Done: `cache_write_index()` waits until pause, save or close instead of rewriting the index
  block on every newly registered view.
- Done: `fresh_touch` now presents only when the page or the map canvas has damage.
- Done: `minimap.draw()` caches the visited-room table once per draw instead of rebuilding the
  `seed:room` key in every pass over the rooms.
- Open: the test `test_the_dungeon_o_clock_shows_one_room_and_crosses_doors` still removes
  `/session/dungeon_o_clock/map` (lines 2945 and 3007 of `test/test_apps/test_main.cpp`), which no
  longer exists. The line is harmless and can be removed the next time that test is touched; the
  test still asserts the warm-cache behaviour.
- Done: `apps/dungeon_o_clock/README.md` now describes the palette PNGs, the 1-bit cache with LRU 6,
  dirty-rectangle blits, non-blocking combat, deferred saves and loading only on a cache miss.
  `docs/30-lua-api.md` documents the new `cv:capture`/`cv:blit` arguments.

---

## 4 · Order of work, status and validation

### Phase 0 · Instrument first — open

Not done yet: no on-board timing run has been taken after the changes. The plan is still to add
probe-only timings with `sys.time_ms()` (never `time.now()`, `docs/60`) around:

- `draw_base()` (miss path): total time, number of `sprite()` calls.
- `ensure_base()`: hits, misses, capture failures, block allocation failures.
- `canvas:blit` calls during partial presents: count, bytes, time.
- `save_game()`: time per call.
- `show_loading()`/`show_map()` and `combat.start_clean()`: time each.
- One walk step and one combat turn: number of `ui.present` calls and total elapsed time.

Expose the numbers in the existing `probe` output and print `map_bytes()`, number of cached blocks
and approximate session memory. Measure on the board and in the emulator; remember the emulator does
not model PSRAM pressure or flash speed. Any build or test still needs explicit permission and, for
PC runs, the project Xvfb rule (`docs/85`).

### Phase 1 · Low-risk, app + tools — done

1. All tile sprites are 2-bit palette PNGs with `tRNS` (`save_sprite()` in
   `tools/make_dungeon_o_clock_tiles.py`); `res/tiles/` is regenerated and pixel-identical.
2. `ensure_ground()` runs once at boot; `save_game()` no longer calls `fs.mkdir` and is no longer
   called per cell.
3. The hint is cleared without a separate present; `fresh_touch` presents only if there is damage.
4. Base/cache state is separated (`cache.fresh`), `ensure_base()` is not called from partial frames,
   and a capture miss does not blit the base back over the canvas.
5. `cache.hit_view()` skips `show_loading()` when the destination view is cached (doors, trams and
   post-death restart).
6. Combat is a non-blocking queue, with reduced frames and one `gld16` clean per turn
   (`combat.start_clean()` and `combat.clean_task()`).

### Phase 2 · Kernel blit and cache — done, except the per-cell floor stamp

1. Done: `canvas:capture(..., 1)` and `canvas:blit(..., source_stride, source_x, source_y, 1)`
   support rectangle, stride and 1-bit rows. `SessionOps::direct()` gives a direct pointer for a
   linear PSRAM block; a banked block reads only the needed rows into a tight temporary.
2. Done: the view cache is 1 bit per pixel (`map_bytes() = 39 600 B`, block `39 616 B` with the
   16-byte header) with `DNG1B001` and `canvas_bitmap_1bit()`.
3. Done: `cache.limit = 6` with LRU eviction bounds live and persisted views to about 238 KB.
4. Done: early clipping before reading the file, decoded-image LRU (64 entries, 1 MB, 64 KB per
   picture, 192 KB reserve), 2-bit RLE2 entries, stat-free app hits, the preloaded tile pack and the
   four-pixel lookup-table draw. The pre-rendered floor layer remains open.

### Phase 3 · Tune — open

Re-measure after Phases 1–2 and tune `kStepMs` (still 360), `kAnimFrameMs` (100), `kWalkFrameMs`
(180), animation frame counts, `kCleanMode` usage and dirty-region size from the measured numbers.
Confirm the interaction rules of `du` ghosting and `gld16` cleaning on the board before reducing
cleans further.

### Validation done

- Targeted test `LUNOK_TEST=test_a_canvas_inside_a_cell_of_a_grid_survives_the_page pio test -e test -f test_apps` under the project Xvfb: **PASSED** (5 s; repeated `canvas:image` of the same picture covers cache miss and hit).
- Targeted test `LUNOK_TEST=test_the_dungeon_o_clock_shows_one_room_and_crosses_doors pio test -e test -f test_apps` under the project Xvfb: **PASSED** (47 s; all masked room/character sprites, twelve themed rooms, counters and hearts).
- Build `pio run -e lilygo-t5s3-idf`: **SUCCESS** (7 s incremental; RAM 34.7%, flash 60.4%).
- Versions bumped for the changed components: kernel 1.1.94 (`lib/kernel` 0.14.54), luabind 0.16.19,
  Dungeon o'clock 0.4.3 and About 0.5.402.
- No board timing or touch-performance measurement has been taken yet; the expected effects below
  still need Phase 0/3 confirmation on hardware.

---

## 5 · Effect and implementation status (board measurements pending)

| Change | Status | Effect / note |
|---|---|---|
| 2-bit palette PNGs | Done | 320 files, average 401 B; ~16× less inflate/unfilter data per sprite; faster cold view and character frames (not timed on board) |
| No per-cell save/mkdir | Done | Removes the `fs.mkdir` + `fs.write` pair every ~360 ms during walking |
| Dirty-rect blit + no full 157 KB copy | Done | Partial frames copy only the old/new union through 1-bit rows; no full-map temporary or 314 400-pixel loop per frame |
| No double draw on miss/failure | Done | No redundant blit after capture and no double `draw_base()`; without any cache block the fallback still draws the base once per partial frame |
| Cache hit skips loading | Done | Removes one full `du` "Loading..." pass per cached door, tram or post-death transition |
| Fewer frames + one clean per turn | Done | Combat no longer blocks on `wait_for_ink()` per frame; one `gld16` clean per turn |
| 1-bit cache + LRU 6 | Done | 39 616 B per block (4× smaller); at most 6 views (~238 KB) instead of 12–18 (~1.9–2.8 MB) |
| No temporary 157 KB borrow | Done | Linear PSRAM block via `SessionOps::direct()`; banked block reads only needed rectangle rows |
| Early clipping before file read | Done | `canvas_image()` line 3605 returns before `vfs::stat`/read when the destination is outside the redraw box |
| Decoded-image LRU | Done | 64 entries, 1 MB total, 64 KB per picture; RLE2 frames at 2 bits/pixel, stat-free app hits, 512 KB pack preload with flash fallback; `/data` and `/sd` are never cached |
| Deferred cache-index write | Done | `cache_write_index()` runs on pause, save or close instead of on every new view |

---

## 6 · Reference map

| Area | File / lines |
|---|---|
| App sprite draw and base | `apps/dungeon_o_clock/dungeon_o_clock.lua`: `sprite()` 950, `draw_base()` 965, `map_row_bytes()` 1027, `map_bytes()` 1031 |
| Cache lifecycle | same file: cache table 206, `cache_prepare()` 1048, `cache_reset()` 1077, `cache.touch()` 1089, `cache_register()` 1101, `view_key()` 1119, `cache.hit_view()` 1123, `ensure_base()` 1157, `cache.blit_base()` 1201, `draw_map()` 1219 |
| Present/wait paths | same file: `wait_for_ink()` 1388, `show_loading()` 1395, `show_map()` 1405, `paint_partial()` 1445 |
| Walk/save | same file: `ensure_ground()` 829, `save_game()` 836, `start_walk()` 1620, `update_walk()` 1634, `on_pause`/`on_save`/`on_close` 2162–2166 |
| Combat animations and queue | same file: queue 1826–1979, `combat.anim_start()` 1873, `combat.move_start()` 1902, `combat.start_clean()` 1924, `combat.queue_run()` 1937, `combat.update()` 1977, `combat.start_enemy_turn()` 2038, `combat.attack_enemy()` 2088, `combat.enemy_turn()` 2115 |
| Kernel image decode | `lib/kernel/src/ui.cpp`: `canvas_image()` 3605, `put_bitmap_1bit()` 1383 |
| Decoded-image cache | `lib/kernel/src/ui.cpp`: `CachedImage` 2007, `release_images()` 2041, `image_cache_lookup()` 2094, `image_cache_draw()` 2108, `ImageCacheFill` 2116; cleared in `attach_the_view()` at 3061 |
| Kernel capture/blit | `lib/kernel/src/ui.cpp`: `canvas_capture()` 4027, `canvas_pixels()` 4039, `canvas_bitmap_1bit()` 4069; `lib/luabind/src/luabind.cpp`: `l_canvas_capture()` 11971, `l_canvas_blit()` 12075 |
| Sessions | `lib/kernel/src/session.cpp`: `open_session()` 514, `relieve()` 677, `direct()` 872, `flush()` 904, `park_all()` 926; `lib/kernel/src/kernel.cpp`: `session_direct()` 138, ops wiring 947–954 |
| Display costs | `lib/hal/include/hal/hal.h` (`ink_ms_of`), `lib/hal_t5s3/include/t5s3/epd47.h`, `lib/hal_esp32/src/it8951.cpp` (`flush` 773), `docs/95` |
| Lua API | `docs/30-lua-api.md` (`cv:capture` and `cv:blit` optional arguments) |
| Tile tool | `tools/make_dungeon_o_clock_tiles.py`: `save_sprite()` 157, save loop 261 |
| PNG decoder palette support | `lib/img/src/png.cpp` (`sample_at` 161, palette/tRNS in `one_row` 236) |


---

## 7 · Measurement after the second round (17 December 2026)

Measured on the PC emulator (`m5stack-paper`, delays and ink enabled, seed 7) with a temporary
measurement case that has been removed from the tree. The numbers are relative to the emulator's
hardware model, not a board run:

| metric | before | after (two runs) | difference |
|---|---|---|---|
| cold app boot (`run dungeon_o_clock "probe seed=7"` to first state line) | 4 387 ms | 4 392 ms | unchanged (noise) |
| one adjacent walk step (tap to next state line) | 1 161 ms | 946 / 927 ms | −215 to −234 ms |
| room door transition (tap to new room state line) | 2 902 ms | 2 806 / 2 782 ms | −96 to −120 ms |

The walk step drops mostly because the path-end save no longer blocks the turn; the door transition
drops because the next room is built and drawn while the `Loading...` `du` ink is still moving (and
the cache index is not rewritten during the transition). The cold boot is unchanged because it has
no loading panel to overlap. The targeted dungeon app test passed after the changes; the `lilygo-t5s3-idf` build also succeeded
after the final compact-draw and minimap tweaks. Those last two tweaks were not timed separately.

---

## 8 · Third round (21 December 2026, emulator)

The remaining points of section 4 were implemented on the emulator; the board measurements of
Phase 0/3 are still open (the owner will run them on the board with `probe` mode).

- **Kernel: pack sprites are decoded once per pack slot.** `CachedPack` keeps a generation and
  the pack file's time; a decoded crop of `path#sprite` is stored in the image LRU with that
  generation (`CachedImage.pack_generation`) and a released, evicted or reloaded slot drops its
  crops. A sprite of a pack already in memory no longer pays `vfs::stat` nor the pack read; a
  decoded crop hit is a draw from the cache (`lib/kernel/src/ui.cpp`). A sprite of a pack whose
  slot is gone is still validated by the size and time of the pack file.
- **Probe line (Phase 0).** Probe mode prints a `perf` line (appended to each state line) with
  the counts and milliseconds of `draw_base` (and its `canvas:image` calls), cache hits/misses,
  capture/block failures, blits (calls, bytes, ms), `combat.draw`, the minimap draw, saves,
  loading/map/clean presents, present and wait calls, walk steps (with presents per step) and
  turns (with presents per turn), plus `mapbytes`, cached blocks and approximate session bytes.
- **Damage boxes.** Every character's damage is the real picture box of its sprite in the pack
  (`tile_anchors.box`, anchored at its feet and grown by the silhouette thickness), united with
  the box of the pose it had before: the old and new walk poses of a step, the two fighters' old
  and new poses of a strike (captured before the direction and state change), the walk frames
  and idle pose of an enemy's turn, the 84 × 84 talk bubble, the 45 × 45 box of a collected heart
  and, only when `combat.bites_at` finds a front wall that hides the knight, the 104 px box of
  the wall bite (its disc plus the thickness). The declared `char.boxes` and the extra
  `sprites.damage_pad` padding are gone. The war map keeps its whole-widget invalidation: with
  the 224 × 224 widget (50,176 px) any union with a map box fits the kernel's eight-times rule
  (max 524 × 624 = 326,976 px < 8 × 50,176), while a mark-sized box would make a second region
  and a second fixed `du` ink on the T5S3.
- **War map.** The static ground of the corner minimap (rooms, doors, stairs) is captured once
  in a 1-bit session block (`mini`, 16-byte header with a signature hash that includes the
  player cell, because the plan is centred on the knight's position inside the room) and
  blitted before the moving marks and the medallion frame; it is invalidated whole in the same
  present as the frame that changed it. A mark-sized damage box was evaluated and rejected: the
  kernel refuses to join a union wider than eight times the changed area, so a small corner box
  beside the map's own box would become a second paint (a second fixed `du` ink on the T5S3
  instead of one).
- **View cache key.** The cached block is keyed by room **and camera** (`t<room>_<camx>_<camy>`,
  cache version 24); returning to a seen camera is a hit. `cache.view_cached` looks for any camera
  of the room in the index. With the 22 060 B blocks the LRU was raised from 6 to **12 views**
  (about 265 KB, close to the 238 KB the six 39.6 KB blocks took before).
- **Combat paints.** `battle.lua` holds the combat queue. A player attack plus the enemy's hit or
  death is now one `combat.strike`: one paint with the lunge and the answer, one paint that
  settles both (5 paints → 2). Enemy moves share one three-paint walk group, whatever the
  crowd.
- **Walk pace and poll (point 5).** `kWalk.step_ms` went from 720 to **375** with `kWalk.paints`
  still 3, so a paint leaves every 125 ms, the ink of a `du` (120 ms). The arrival no longer
  waits on `ui.idle()`: the panel serializes its paints (the emulator and the IT8951 wait for
  the running ink before sending the next, the T5S3 blocks for the whole ink), so the last paint
  of a cell and the first of the next leave one after the other; in the T5S3 model (synchronous
  128 ms paints) a cell drops from ≈ 850 ms to ≈ 510 ms, which is the 3 inks plus one 125 ms
  paint interval. The loop sleeps 5 ms while the knight walks or the combat queue has work and
  20 ms when the page is still. The pace is the candidate to try on the board with the `perf`
  lines (`walk=ms/p`); the alternatives are one line: `paints = 2, step_ms = 250` (≈ 380 ms a
  cell in the T5S3 model) or `paints = 1` (one ink a cell, without the walk cycle).
- **Statics inside the 1-bit view block (point 2).** `draw_base` now composes the whole still
  scene — floors, rugs and the statics (walls, wall props, props, doors, thresholds, stairs) in
  depth order — and the block captures it (22 044 B on the 524 × 334 window). Floor pickups are
  painted by `combat.draw` over the scene instead of being captured, so collecting one cannot
  leave a ghost in a cached view. A partial frame is:
  blit of the dirty rectangle, the fight disc and wall bite masks, pickups, characters, and only
  the statics in front of a character that overlap it. The fight disc clears the floor props of
  its circle whole: their boxes get their ground (floor and rugs) back before the paper disc and
  the statics over it are drawn; the disc damage keeps the prop boxes so the erasure and the
  returning props are painted when the disc appears, moves or goes. The wall bite redraws the
  nine floor tiles and the statics of that area except the bitten front walls. The silhouette
  thickness is painted into the block, so it enters the cache signature (`thick=%d`) and a
  change of the setting drops the views. The default map geometry at load time now matches the
  measured one (524 × 334), so the boot signature no longer differs from the view signature.
  The per-cell floor stamp on a base rebuild remains open.
- **Validated in the emulator** (`xvfb-run`, targeted `test_apps` cases): the Lua compile test,
  `turn_costs_one_paint`, `combat_hurts_and_restarts_after_death`,
  `keeps_the_wall_whole_while_the_knight_walks_along_it`,
  `masks_only_a_wall_that_hides_the_knight`, `stops_in_the_idle_pose`, `walks_in_three_poses`,
  `heart_pickup_restores_health`, `shows_a_sign_above_the_person_who_wants_to_talk`,
  `attacked_npc_flees_or_answers`, `taps_the_door_art_to_cross`,
  `skeleton_crosses_protected_cells_only_in_open_rooms`,
  `camera_turns_one_page_at_a_time`, `opens_the_full_map_and_restores_it` and
  `shows_one_room_and_crosses_doors`. The room-crossing and wall-ink cases now pin the clock to
  Terce (as the mask case already did): at Matins the map is inverted and their pixel checks
  failed whenever the host uptime happened to be in that hour of the eight-hour office.
