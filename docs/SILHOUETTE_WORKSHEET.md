# Entity silhouette — work sheet

This is the working document for the entity-silhouette redesign of `dungeon_o_clock` and its kernel primitive.
It records the mandatory survey, the redesign decisions and the validation gates. It is not a plan to skip the
system review: the review is the first deliverable.

**Survey status: complete.** The findings below were recorded before any implementation change. The gate is closed:
implementation may start only after the redesign decisions are settled from these findings.

**Progress:** the silhouette memory model is implemented (row-window streaming, cache opacity, no-relief small
scratch, cached direct fallback). GIF and ICO now emit opacity masks (ICO forwards the mask to its PNG entry), and
`sprites.lua` now holds the hand-written entity registry, the silhouette-aware draw wrapper and the visual-box
padding helpers; `tile_anchors.lua` and its generator no longer carry the entity table. The expanded `test_img`
suite passed **31/31** (transparent shapes, PNG fresh/cached, atlas crop/erase, GIF/ICO masks, four clipping
edges, overlap/order with night inversion and the no-scratch memory fallback) and the targeted `test_apps` cases
(for settings slider persistence, old image signatures, sprite clip padding and dungeon launch) passed under our
own Xvfb; the firmware build has not been run (owner handles it). The worksheet is synchronized; only the default
firmware build remains as the owner's validation.

## Mandatory gate: inspect the system before implementing anything

**No implementation starts until every point in this survey is inspected and recorded in the evidence log below.**
The reason is the project rule about changes to a system call exposed to Lua: a change in the image primitive or in
the kernel decoders can affect every app that draws a picture, every board build and the image cache.

For each point, record the files/functions read, the finding and the impact. A checked box without a finding is not a
completed survey.

### 1. Kernel image pipeline

- [x] `lib/kernel/include/kernel/ui.h`: `canvas_image`, `image_on_canvas`, `image` and `image_info` contracts.
- [x] `lib/kernel/src/ui.cpp`:
  - [x] `ImagePlace`, `image_row`, `image_mask_row`.
  - [x] `image_cache_draw`, `image_cache_draw_compact`, `image_silhouette_from_compact`,
        `image_cache_fill_row`, `image_cache_mask_row`.
  - [x] `CachedImage` allocation, lookup, LRU eviction and release.
  - [x] `clip_to_redraw`, `damage_add`, canvas damage snapping and merging.
  - [x] `canvas_image` cached branch and fresh branch, including every return path and every free.
  - [x] `image`, `image_on_canvas` and the `set_ui_ops` initializer.
- [x] Opacity representations used by the silhouette:
  - [x] decoder alpha nibble (fresh decode and cache fill);
  - [x] one-bit mask of a non-compact cached image;
  - [x] `RLE2` compact codes (transparent, ink, paper);
  - [x] `RLE4` and the other formats (`PNG`, `GIF`, `BMP`, `ICO`, `ICS1`, netpbm).
- [x] Image scaling and clipping: source-to-target mapping, odd widths, negative origin, partial redraw clip.

### 2. Decoders and mask callbacks

- [x] `lib/img/include/img/img.h`: `RowSink`, `decode`, `decode_rle2_crop`, `scratch_bytes`.
- [x] `lib/img/src/img.cpp`: dispatch of the mask sink for every format.
- [x] `lib/img/src/png.cpp`, `gif`, `bmp`, `ico`, netpbm, `ics`, `rle2.cpp`, `rle4.cpp`: whether every decoder writes a
      mask row when the mask sink is requested even when the app's `mask` argument is false.
- [x] `decode_rle2_crop`: crop rectangle, repeated rows and `erase` rectangles must clear both colour and mask.
- [x] Scratch-memory and stack budgets of the decoders (`tools/check_stack.py` rules, `docs/75`).

### 3. Memory and cache budgets

- [x] `lib/kernel/include/kernel/meter.h` and `pal::extra_memory()` implementations on host and ESP32.
- [x] Image-cache limits: entries, total bytes, per-picture bytes, free-memory reserve.
- [x] `TPK2` pack-preload budget and eviction interaction.
- [x] Silhouette scratch: allocation size formula, lifetime on every path, behaviour when memory is short or the block
      exceeds the visual limit.
- [x] Interaction with session memory and with the rule that app pages must not fail because a decorative outline
      could not be allocated.
- [x] `docs/75-memory-budget.md`: the decoded-image cache, pack cache and the new silhouette memory must agree.

### 4. Redraw and damage contract

- [x] `Canvas` damage regions, `clip_to_redraw`, `damage_add`, and how a widget canvas is composed into its parent.
- [x] Whether the kernel can enlarge a damaged region or can only clip to what the app already invalidated.
- [x] App-side partial redraw:
  - [x] `combat.box`, `combat.enemy_box`, `current_box`, `combat.anim_box`, `turn_move`.
  - [x] `paint_partial`, `cache.blit`, base-map blit and `map_canvas:invalidate`.
  - [x] `combat.draw` static culling (`static_xy`) and the three draw passes.
  - [x] characters, enemies, speech bubbles, static objects, heart pickups and the minimap.
- [x] Ring spill on every edge: left, right, top and bottom of the damage box and of the map.
- [x] Overlapping sprites: order of the outline with respect to later sprites, walls and the night inversion.

### 5. Lua bridge and exposed API

- [x] `lib/luabind/include/luabind/luabind.h`: `UIOps::image` and every function-pointer user.
- [x] `lib/luabind/src/luabind.cpp`: `l_ui_image`, `l_canvas_image`, argument indexes, defaults, range checks and
      error codes.
- [x] Compatibility of the old signatures:
      `ui.image(x, y, path, [w], [h], [mode], [mask])` and
      `canvas:image(x, y, path, [w], [h], [mode], [mask])`.
- [x] Decide whether the silhouette remains as trailing optional arguments or becomes its own primitive/options
      argument. Record the compatibility consequence of the decision.
- [x] `docs/30-lua-api.md` and any other API reference.

### 6. Apps that call the image API

Review every app before touching the primitive. Record the call site and the number of arguments it passes.

- [x] `apps/cameras/cameras.lua`
- [x] `apps/images/images.lua`
- [x] `apps/tamagotchi/tamagotchi.lua`
- [x] `apps/moonlight/moonlight.lua`
- [x] `apps/tz/tz.lua`
- [x] `apps/weather/weather.lua`
- [x] `apps/appinfo/appinfo.lua`
- [x] `apps/card_kingdom/card_kingdom.lua`
- [x] `apps/files/files.lua`
- [x] `apps/home_eink/home_eink.lua`
- [x] `apps/jellyfin/jellyfin.lua`
- [x] `apps/paint/paint.lua`
- [x] `apps/reader/cells.lua`
- [x] `apps/dungeon_o_clock/dungeon_o_clock.lua`
- [x] `apps/dungeon_o_clock/minimap.lua`

For each app confirm: old positional arguments keep their meaning, `mask` is still in its old position, default
silhouette is disabled, and no call passes an unintended eighth/ninth argument.

### 7. Boards, build and generated disks

- [x] Confirm whether every display board compiles the same `ui.cpp` and whether any board has a separate image
      implementation or stub.
- [x] Confirm the extra-memory implementation on each supported board (host, ESP32 boards).
- [x] Check the default build environment (`lilygo-t5s3-idf`) and any board-specific source paths touched by the
      change.
- [x] Check `tools/make_disk.py` and generated `build/disk/<env>/apps/dungeon_o_clock/` directories: new app modules
      and docs must be present or linked; a missing module caused a `require` failure before.
- [x] Check `test/test_apps/test_main.cpp` install/remove lists for every module of the app.

### 8. Dungeon o'clock app

- [x] `apps/dungeon_o_clock/dungeon_o_clock.lua`:
  - [x] `kFile` state layout and save format;
  - [x] `sprite()` and every `sprite()` call site;
  - [x] `draw_tile`, `draw_char`, `draw_static`, pickup drawing;
  - [x] `combat.box`, `combat.enemy_box`, `current_box`, `paint_partial`;
  - [x] night inversion and view rebuild after closing settings;
  - [x] source-size margin under `kSourceCap` (109 bytes; any new code must move to a module first).
- [x] `apps/dungeon_o_clock/settings.lua`: slider range, label, persistence in `/cfg/dungeon_o_clock.txt`, default
      value, behaviour when saving fails and page rebuild after a change.
- [x] `apps/dungeon_o_clock/minimap.lua` and `enemy.lua`: image/sprite calls that must remain without silhouette.
- [x] `apps/dungeon_o_clock/tile_anchors.lua`: generated file, module cap, and whether the entity classifier belongs
      in a hand-written module instead of the generator output.
- [x] `tools/dungeon_new_tiles.py`: generator output for `tile_anchors.lua`; avoid duplicating a gameplay table in a
      generated file.
- [x] App documentation and manifest: `README.md`, `PROBLEMS.md`, `ANALYSIS.md`, `manifest.json`.

### 9. Tests to inspect and extend

- [x] `test/test_img/test_main.cpp`: helper `draw`, pack fixtures, cache tests, atlas/crop tests, new silhouette test.
- [x] `test/test_apps/test_main.cpp`: `canvas:image` icon tests and all `dungeon_o_clock` tests (settings, new game,
      state, rooms, walking, combat, partial repaint, night inversion).
- [x] `test/test_luabind` / `test/test_ui`: do they exercise the image call or `UIOps`?
- [x] Required silhouette test matrix:
  - [x] thickness 0 and omitted arguments produce exactly the old pixels;
  - [x] `mask = true` and `mask = false` with a transparent picture;
  - [x] PNG fresh decode and a second draw from the cached image;
  - [x] `RLE2` compact cache, atlas crop with `erase`, and scaled drawing;
  - [x] opaque holes inside a sprite, so the ring follows the silhouette and not the bounding box;
  - [x] partial redraw at all four edges and a static object near the clip edge;
  - [x] overlapping characters and the night inversion;
  - [x] memory exhaustion / over-budget scratch behaviour;
  - [x] invalid thickness/level returns `E_INVAL`;
  - [x] compatibility calls with the old `ui.image`/`canvas:image` signatures.

### 10. Documentation to inspect

- [x] `docs/30-lua-api.md`: image call signatures, mask, silhouette and error codes.
- [x] `docs/75-memory-budget.md`: image cache, pack cache, silhouette scratch and stack budget.
- [x] `apps/dungeon_o_clock/README.md`: settings view, entity list, silhouette behaviour and module list.
- [x] `apps/dungeon_o_clock/PROBLEMS.md` and `ANALYSIS.md`: file sizes, margins and known risks.
- [x] `apps/dungeon_o_clock/manifest.json`: description must not promise unsupported behaviour.

## Redesign items to decide after the survey

1. **Silhouette memory model. [chosen: row-window streaming + cache opacity + no-relief + cached direct fallback]**
   - The old design allocated one full mask + dilated rows + output row block per draw and silently skipped the ring on
     allocation failure or over the limit.
   - Chosen redesign: stream opacity rows through a ring of `2 * radius + 1` rows; read cached opacity directly from
     `CachedImage` (compact `RLE2` codes or the one-bit mask); take the small scratch with the no-relief allocation
     door; when a cached picture cannot get the scratch, fall back to the direct ring scan without a buffer.
     The scratch is independent of the image height and does not trigger cache/session relief.

2. **Single opacity accessor. [deferred: decoder mask contract covered; three cached representations still read directly]**
   - The decoder alpha nibble, cached one-bit mask and compact `RLE2` codes are now all fed into the same streaming
     rows, and GIF/ICO emit masks. A single low-level opacity accessor is still a possible cleanup, not a blocker.

3. **Damage and visual-box contract. [chosen: visual padding centralised in `sprites.lua`]**
   - `combat.box` is visual-only; gameplay uses cells. `sprites.pad_box` pads character boxes and `paint_partial`,
     and `sprites.damage_pad` owns the extra 2x partial-repaint margin.
   - Covered: four partial-redraw edges, overlap/order, night inversion and the static clip helper
     (`sprites.clip_touches`, padded by the silhouette thickness).

4. **Exposed API shape. [chosen: keep trailing optional arguments]**
   - `ui.image` and `canvas:image` keep their old signatures; new trailing arguments default to 0 and 15.
   - Range validation is explicit and documented. Old-signature Lua regression tests are covered in `test_apps`.

5. **Entity registry. [chosen and implemented: `sprites.lua`]**
   - The hand-written `sprites.lua` is the single source of truth for `sprites.entity`.
   - `tile_anchors.lua` and `tools/dungeon_new_tiles.py` no longer carry the gameplay table.

6. **Module split and source cap. [done for this pass]**
   - The sprite draw wrapper, entity registry and padding helpers moved to `sprites.lua`; the entry file has a
     486-byte margin again. The module was added to test app install/remove lists and generated disk links/copies.

7. **Outline shape and rendering order. [chosen: square box, ring after sprite]**
   - The kernel dilates by a box radius and paints the ring after the sprite, skipping its opaque pixels;
     `docs/30` agrees. Overlap/order and night inversion are covered by `test_img`; the app wall/fight-disc repaint
     cases remain as before.

## Implementation checklist (only after the survey is complete)

- [x] Kernel silhouette primitive using the chosen memory design (streaming row window + cache opacity + no-relief scratch + direct cached fallback).
- [x] Cache paths implemented for non-compact, compact `RLE2`, scaled and fresh decode; crop/erase silhouette covered by tests.
- [x] Clip/damage extent and app visual-box helper (`sprites.pad_box` and `sprites.damage_pad`).
- [x] Lua bridge compatibility tests for the old signatures (parsing and range validation already exist).
- [x] Hand-written entity registry (`sprites.lua`) and generator cleanup.
- [x] Dungeon render/silhouette module (`sprites.lua`) and module-size margin (486 B in the entry file).
- [x] Settings slider and configuration persistence verification.
- [x] Documentation updates for the silhouette memory policy, order, scratch size and `sprites.lua` (sizes swept).
- [x] Tests from the matrix above (native/cached/scaled RLE2, transparent shape, mask, PNG, atlas crop/erase, GIF/ICO, clipping edges, old signatures, overlap/order, night inversion, static clip padding and memory fallback).

## Validation gate

- [ ] No test or build is run without explicit owner permission beforehand; justify each command in one line.
- [ ] Minimal commands only: targeted `test_img` for the primitive, default `lilygo-t5s3-idf` build for the kernel
      change, and the targeted dungeon case in `test_apps` only if the app flow is touched. No full suite by default.
- [ ] Any PC/emulator run uses our own Xvfb; serial ports are never opened.
- [ ] Acceptance criteria:
  - [ ] old image calls produce byte-identical results when silhouette is omitted or zero;
  - [ ] silhouette output is deterministic even when memory is short;
  - [ ] no partial-redraw remnants at any edge;
  - [ ] no app loses its icon/image;
  - [ ] source-size margin is safe;
  - [ ] all targeted tests and the default build pass;
  - [ ] docs and sizes are synchronized.

## Evidence log

| Area | Files/functions inspected | Finding | Decision / action |
|---|---|---|---|
| Kernel image pipeline | `ui.h`, `ui.cpp`: `ImagePlace`, `image_row`, `image_mask_row`, `image_cache_draw`, `image_cache_draw_compact`, `image_silhouette_from_compact`, `image_cache_fill_row`, `image_cache_mask_row`, `canvas_image` cached/fresh branches, `silhouette_alloc/free/paint`, `clip_to_redraw`, `damage_add` | The three opacity sources are real: decoder nibble alpha, one-bit mask in non-compact `CachedImage`, and `RLE2` compact codes. The ring is currently painted after the sprite, skipping its opaque pixels; `docs/30` says "before the sprite is drawn" and must be corrected or the order changed. `silhouette_alloc` is called before the inner `clip_to_redraw` in the cached branch, so a clipped sprite still allocates. Direct ring writes are clipped to `place.clip` and damage is added once. | Decide ring order and fix the API text; move allocation after the clip test; keep `canvas_image` return paths/free balanced (verified). |
| Decoders and masks | `lib/img/include/img/img.h`, `img_private.h`, `img.cpp`, `png.cpp`, `gif.cpp`, `ico.cpp`, `bmp.cpp`, `pnm.cpp`, `ics.cpp`, `jpeg.cpp`, `rle2.cpp`, `rle4.cpp` | `img::decode` forwards the mask sink only to PNG, RLE2, RLE4 and LZ4A. GIF, ICO (including PNG-inside-ICO), BMP, PNM, ICS and JPEG never call the mask sink: with a silhouette they leave `place.alpha == nullptr`, so the whole rectangle is treated as opaque. GIF and ICO do carry transparency (their decoders currently flatten it to paper). `decode_rle2_crop` erases both colour and mask; RLE2/RLE4 write mask rows (`15`/`0`) even when the app did not request `mask`. | Redesign the mask contract: either make every transparency-capable decoder emit the mask (GIF, ICO, PNG inside ICO, 32-bit ICO/BMP where applicable) or explicitly limit/reject silhouette on formats without an opacity mask; add tests per format. |
| Memory and cache | `ui.cpp` constants and `silhouette_alloc/paint`; `pal.h`, `pal_host.cpp`, `pal_esp32.cpp`; `docs/75-memory-budget.md` | Image cache: 64 entries, 1 MB total, 64 KB per picture, 192 KB reserve, no-relief cache allocation. Packs: 4 slots, 512 KiB/1 MiB, no-relief preload. Silhouette scratch: mask + horizontally dilated rows + output row, limit 64 KB; `extra_memory().allocate(total, true)` uses the relief door (can give back caches/session memory before failing), and on failure the ring is silently skipped. For 240×180 with radius 5 the scratch is about 11.2 KB; a 512×512 image exceeds 64 KB. | Preferred redesign: bounded streaming row-window dilation or a mask derived from the cached image, no per-sprite relief allocation, deterministic output when memory is short. Update `docs/75` with exact silhouette budget and failure policy. |
| Redraw and damage | `ui.h` `Canvas`/`Damage`; `ui.cpp` `damage_add`, `clip_to_redraw`, `compose_self`; `dungeon_o_clock.lua` `combat.box`, `current_box`, `paint_partial`, `draw_map`, `static_xy`, `combat.draw` | `clip_to_redraw` only intersects with the canvas/control clip and the already invalidated `redraw_*` box; the kernel cannot enlarge an app's invalidation. `damage_add` snaps nibbles, merges nearby pieces, and is capped at `kMaxDamage = 8`. The app manually pads `combat.box` by `1 * thickness` and `paint_partial` by `2 * thickness`; `static_xy` culls against `clip`; ring spill is 1×thickness outside the sprite. Night inversion is applied to the whole map after `combat.draw`. | Separate visual damage box from gameplay box; centralise the padded invalidation in one helper used by player, enemies and static objects; test all four edges, static objects and overlap/order. |
| Lua bridge / API | `luabind.h` `UIOps::image`; `luabind.cpp` `l_ui_image`, `l_canvas_image`, `set_ui_ops` initializer in `ui.cpp`; `docs/30-lua-api.md` | One `UIOps` aggregate initializer only (`ui.cpp` `set_ui_ops`). `ui.image` args 8/9 and `canvas:image` args 9/10 are optional with defaults 0 and 15; range checks return `E_INVAL` even when silhouette is 0 but level is invalid. `docs/30` has the order wording mismatch noted above. | Keep old signatures compatible; add regression tests for 7-argument calls; decide whether to retain trailing args or move to a dedicated call; fix API docs wording. |
| App callers | All 21 Lua call sites in `apps/` (see survey section 6) | Maximum arguments: 7 for `ui.image`/`canvas:image` old calls, except `dungeon_o_clock.lua:1128` with 9 args for the new silhouette. All other callers pass at most mask in position 7; no caller passes an unintended eighth argument. `dungeon_o_clock.lua:1558` (hearts) and `minimap.lua:819` use the old 7-arg call and stay without silhouette; `enemy.lua:104` uses the `sprite` callback without the entity flag. | No app compatibility edits needed now; keep the old calls covered by tests and document that only `dungeon_o_clock` uses the new arguments. |
| Boards and build disk | `lib/board_*/include/board/identity.h`, `lib/kernel/src/no_glass.cpp`, `ui.cpp` `#if LUNOK_GLASS`, `platformio.ini`, `pal_host.cpp`, `pal_esp32.cpp`, `tools/make_disk.py`, `test/test_apps` install/remove lists | Glass boards compile `ui.cpp` inside `#if LUNOK_GLASS`; non-glass boards use `no_glass.cpp`, which has no image implementation (no image call). `t5s3` and `paper` set `LUNOK_GLASS 1`, emulator defaults to 1 and can be forced to 0. Host/ESP32 extra memory both have relief and non-relief doors. `make_disk.py` rebuilds `apps/` each run: emulator links files/folders, test copies them (`custom_apps_copied = yes`). Test app files are installed/removed by hand in two test setup/cleanup blocks; a missing module produced a real `require` failure before. | Any new module must be added to `make_disk` output naturally, to both test-app install lists and both cleanup lists, and to the generated disk check; do not rely on stale `build/disk` copies. |
| Dungeon app | `dungeon_o_clock.lua` (`kFile`, `sprite`, draw/combat/damage/map), `settings.lua`, `tile_anchors.lua`, `minimap.lua`, `enemy.lua`, `tools/dungeon_new_tiles.py`, `README.md`, `PROBLEMS.md`, `ANALYSIS.md`, `manifest.json` | Entry file is 98,253 B against the 98,302 B hard ceiling: **49 B margin**. `settings.lua` stores `silhouette=N` in `/cfg/dungeon_o_clock.txt`, range 0..5, default 0; labels are `Entity silhouette`. `tile_anchors.lua` is 58,144 B of a 65,536 B module cap and contains the generated `tile_anchors.entity` table, duplicated in `tools/dungeon_new_tiles.py`; regenerating can drift or overwrite it. `dungeon_o_clock.lua` uses a `sprite(..., entity)` wrapper and draws with `sil()`; `settings` view rebuilds the page on close. | Split render/silhouette helpers and the entity registry into hand-written modules to recover source margin and remove generator coupling; update app docs, generator, disk and test install lists. |
| Tests | `test_img/test_main.cpp` helper/new test; `test_apps/test_main.cpp` image cell test and all `test_the_dungeon_o_clock_*` cases; checked `test_luabind`/`test_ui` for image calls | `test_img` helper was updated to 9 C++ args; new test covers only a 2×2 opaque RLE2 pack, cached compact second draw, invalid radius 6 and radius 0. It does not cover transparency holes, PNG, GIF/ICO, scaled draw, atlas crop/erase, mask=false with silhouette, partial clip edges, overlap/order, memory failure or old Lua signatures. `test_apps` has `test_a_canvas_inside_a_cell_of_a_grid_survives_the_page` and dungeon tests including partial repaint (`keeps_the_wall_whole...`), settings/new game, sleep/wake and second board; install/remove of `settings.lua` is manual in two places. `test_luabind` and `test_ui` have no image-call tests. | Extend the test matrix from the worksheet; add old-signature Lua regression; run only targeted suites with explicit permission once implementation is ready. |
| Documentation | `docs/30-lua-api.md`, `docs/75-memory-budget.md`, app README/PROBLEMS/ANALYSIS/manifest | `docs/30` documents silhouette arguments but says the ring is painted "before the sprite" (code paints after) and says mask only comes from decoder/compact cache without noting the GIF/ICO gap. `docs/75` describes decoded-image cache and pack cache but not the silhouette scratch or its 64 KB/relief behavior. App README still says `tile_anchors.lua` is 57,626 B (actual 58,144 B); ANALYSIS/PROBLEMS match the current entry size but other module sizes there are stale. | Synchronise all four docs after the redesign, including exact sizes, memory policy, mask-supported formats and ring order. |
