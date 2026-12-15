-- dungeon_o_clock: an endless isometric castle, one room section at a time (0.3.0).
-- The v3 atlas frames are cut into 128 x 160 sprites at the normal scale; the page draws the current room section
-- and the door cells around it, and the view moves by trams when the room is wider than the paper.

if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

local kStateBytes = 1024
local kLayout = 'v1'
local kSaveFormat = 'dungeon_o_clock 3'
local kGameFile = 'game.txt'

local kStepX, kStepY = 64, 32
local kSpriteW, kSpriteH = 128, 160
local kAnchorX, kAnchorY = 64, 128
local kSurfaceLift = 44
local kAltarLift = 46
local kBoxLeft = -kAnchorX
local kBoxTop = -kAnchorY
local kBoxRight = kSpriteW - kAnchorX
local kBoxBottom = kSpriteH - kAnchorY
local kPaper, kInk = 15, 0
local kMargin = 16
local kMapMarginX = 8
local kKey = 84
local kBackX, kBackY = 16, 12
local kHeaderBottom = 104
local kMaxMapH = 600
local kTiles = '/res/tiles/'
-- The tiles are only ink 0 and paper 15: gld16 lands on both levels without flashing, du is the cheap walk pass.
local kCleanMode = 'gld16'
local kFastMode = 'du'
local kDefaultHint = 'Tap a tile to walk there.'
local kStepMs = 360
local kAnimFrameMs = 100
local kWalkFrameMs = 180

local kColsMin, kColsMax = 16, 19
local kRowsMin, kRowsMax = 11, 14
local kRoomGridCols, kRoomGridRows = 3, 2
local kMinLeaf = 5

local kRole = {}
kRole.gate = {
  floor = 'floor_slabs_01',
  props = { 'column_round', 'armor_stand_se', 'armor_stand_sw', 'training_dummy_se', 'training_dummy_sw',
            'polearm_rack_nw_se', 'shield_rack_nw_se', 'crate_stack', 'barrel_stack', 'barrel_single',
            'crate_single', 'chest_closed_ne_sw', 'chest_open_ne_sw' },
  rugs = { 'rug_striped_nw_se_10', 'rug_striped_ne_sw_10' },
  wall_ne = { 'banner_heraldic_nw_se', 'shield_heraldic_nw_se', 'swords_crossed_nw_se',
              'torch_wall_sw', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se' },
  wall_nw = { 'banner_heraldic_ne_sw', 'shield_heraldic_ne_sw', 'swords_crossed_ne_sw',
              'torch_wall_se', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw' },
  feature = { prop = 'table_wood_large_nw_se', lift = kSurfaceLift, surface = { 'scroll_rolled', 'keys_ring' } },
}
kRole.hall = {
  floor = 'floor_slabs_03',
  props = { 'column_fluted', 'brazier_round', 'brazier_tripod', 'chest_closed_ne_sw',
            'chair_upholstered_sw', 'chair_wood_se', 'throne_gothic_sw', 'urn_ornate' },
  rugs = { 'rug_bordered_nw_se_10', 'rug_striped_nw_se_10' },
  wall_ne = { 'fireplace_stone_nw_se', 'banner_heraldic_nw_se', 'banner_light_nw_se',
              'tapestry_lion_nw_se', 'sconce_triple_candle_nw_se' },
  wall_nw = { 'fireplace_stone_ne_sw', 'banner_heraldic_ne_sw', 'banner_light_ne_sw',
              'tapestry_lion_ne_sw', 'sconce_triple_candle_ne_sw' },
  feature = { prop = 'table_wood_large_nw_se', lift = kSurfaceLift,
              surface = { 'plate_roast_chicken_ne_sw', 'goblet_ornate', 'candlestick_hand', 'tankard_wood' } },
}
kRole.chapel = {
  floor = 'floor_mosaic',
  props = { 'column_round', 'brazier_round', 'kneeler_chapel_sw', 'kneeler_chapel_se',
            'lectern_open_book_sw', 'sarcophagus_effigy_ne_sw', 'coffin_closed_ne_sw' },
  rugs = { 'rug_checker_ne_sw_10', 'rug_striped_nw_se_10' },
  wall_ne = { 'tapestry_lion_nw_se', 'banner_light_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se' },
  wall_nw = { 'tapestry_lion_ne_sw', 'banner_light_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw' },
  feature = { prop = 'altar_candles_nw_se', lift = kAltarLift, surface = { 'book_open_ne_sw', 'goblet_ornate' } },
}
kRole.library = {
  floor = 'floor_wood',
  props = { 'bookcase_filled_nw_se', 'bookcase_filled_ne_sw', 'shelf_stocked_nw_se', 'cabinet_ne_sw',
            'chair_upholstered_sw', 'lectern_open_book_se', 'chest_closed_ne_sw' },
  rugs = { 'rug_bordered_nw_se_10', 'rug_checker_ne_sw_10' },
  wall_ne = { 'banner_heraldic_nw_se', 'tapestry_lion_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se' },
  wall_nw = { 'banner_heraldic_ne_sw', 'tapestry_lion_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw' },
  feature = { prop = 'table_wood_large_nw_se', lift = kSurfaceLift,
              surface = { 'book_open_ne_sw', 'inkwell_quill', 'hourglass_wood', 'books_stack' } },
}
kRole.armory = {
  floor = 'floor_rough_02',
  props = { 'armor_stand_se', 'armor_stand_sw', 'training_dummy_se', 'training_dummy_sw',
            'polearm_rack_nw_se', 'shield_rack_nw_se', 'spear_rack_nw_se', 'target_archery_sw',
            'bed_wood_ne_sw', 'bench_wood_ne_sw', 'crate_stack', 'barrel_stack', 'chest_closed_ne_sw', 'boxes_stack' },
  rugs = { 'rug_striped_ne_sw_10' },
  wall_ne = { 'shield_heraldic_nw_se', 'swords_crossed_nw_se', 'banner_heraldic_nw_se',
              'torch_wall_sw', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se' },
  wall_nw = { 'shield_heraldic_ne_sw', 'swords_crossed_ne_sw', 'banner_heraldic_ne_sw',
              'torch_wall_se', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw' },
  feature = { prop = 'table_wood_large_nw_se', lift = kSurfaceLift,
              surface = { 'plate_bread_nw_se', 'tankard_wood', 'basket_fruit' } },
}
kRole.forge = {
  floor = 'floor_brick_01',
  props = { 'forge_stone_sw', 'anvil_ne_sw', 'bellows_ne_sw', 'grindstone_ne_sw', 'handcart_ne_sw',
            'trough_wood_ne_sw', 'spinning_wheel_ne_sw', 'barrel_single', 'barrel_stack', 'crate_single',
            'crate_stack', 'boxes_stack', 'pot_stone', 'chest_closed_ne_sw' },
  rugs = { 'rug_striped_ne_sw_10' },
  wall_ne = { 'swords_crossed_nw_se', 'sconce_triple_candle_nw_se', 'lantern_wall_nw_se', 'torch_wall_sw' },
  wall_nw = { 'swords_crossed_ne_sw', 'sconce_triple_candle_ne_sw', 'lantern_wall_ne_sw', 'torch_wall_se' },
  feature = { prop = 'workbench_nw_se', lift = kSurfaceLift,
              surface = { 'ingots_stack', 'balance_scale_nw_se', 'mortar_pestle_ne_sw' } },
}

local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
local kProbe = asked:find('probe', 1, true) ~= nil
local seed_arg = tonumber(asked:match('seed=(%d+)'))
local quiet_return = (app.args ~= nil) and (app.args.restore == true) and (app.args.quiet == true)

local cols, rows = 0, 0
local floor_at, blocked, room_at, protected_cells = {}, {}, {}, {}
local door_ne, door_nw, extra_for = {}, {}, {}
local cell_rug, cell_wall_ne, cell_wall_nw, cell_wallprop, cell_obj, cell_surf = {}, {}, {}, {}, {}, {}
local floor_cells, floor_count = {}, 0
local room_list = {}
local entrance_r, entrance_c, entrance_idx, entrance_edge = nil, nil, nil, nil
local exit_r, exit_c, exit_idx, exit_foot_r, exit_foot_c, exit_foot_idx = nil, nil, nil, nil, nil, nil
local rng_state = 1

local player_r, player_c = 1, 1
local player_dir = 'se'
local depth, steps, game_seed = 1, 0, 1
local walk = {
  frame = 0, draw_x = 0, draw_y = 0, moving = false, path = nil, index = 0,
  from_x = 0, from_y = 0, to_x = 0, to_y = 0, step_start = 0, last_frame = 0,
  shown_box = nil, clean = nil, action = 'idle', pending_attack = nil,
}
local view_room = 0
local cam_x, cam_y = 0, 0
local map_serial, map_base_serial = 0, -1
local map_block, map_block_bytes = nil, 0
local cache = {
  version = 3, key_bytes = 2048, header = 16, magic = 'DNGTIL02',
  blocks = {}, keys = {}, seen = {}, index = nil, sig = '', hits = 0, misses = 0,
}
local char = {
  w = 240, h = 180, x = 120, y = 128,
  boxes = {
    idle = { -56, -104, 112, 120 }, walk = { -56, -104, 112, 120 },
    attack = { -88, -128, 176, 156 }, hit = { -80, -120, 160, 136 },
    death = { -120, -106, 240, 158 },
  },
}
local combat = {
  enemies = {}, at = {}, hp = 6, max_hp = 6, busy = false,
  types = {
    skeleton_unarmed = { hp = 2, damage = 1 },
    skeleton_sword = { hp = 3, damage = 1 },
    skeleton_axe = { hp = 4, damage = 2 },
  },
}
local map_captured = false
local map_base_cam_x, map_base_cam_y = 0, 0
local map_base_w, map_base_h, map_base_room = 0, 0, 0
local last_visible = 0
local map_connected = false
local W, H = 540, 892
local l4 = 44
local map_x, map_y, map_w, map_h = 0, 0, 524, 420
local cache_reset
local loading_view = false
local hint = kDefaultHint
local want_back = false
local fresh_touch = false
local state_block = nil
local widgets = {}
local map_canvas = nil
local title_label, status_label, hint_label = nil, nil, nil
local failed = {}

local function next_seed(value)
  return (value * 1664525 + 1013904223) % 4294967296
end

local function rnd(n)
  rng_state = next_seed(rng_state)
  return rng_state % n
end

local function pick(list)
  return list[rnd(#list) + 1]
end

-- ------------------------------------------------------------------ the state session

local function the_state()
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function save_shape()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, kLayout .. '\n')
  return true
end

local function load_shape()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first = body:match('^([^\n]*)')
  if first ~= kLayout then return nil end
  return { layout = kLayout }
end

-- ------------------------------------------------------------------ the map generator

local function index_of(row, col)
  return (row - 1) * cols + col
end

local function is_floor(row, col)
  return row >= 1 and row <= rows and col >= 1 and col <= cols
end

local function split_total(total, parts, min_len)
  local lens = {}
  for i = 1, parts do lens[i] = min_len end
  local left = total - parts * min_len
  local at = 1
  while left > 0 do
    lens[at] = lens[at] + 1
    left = left - 1
    at = (at % parts) + 1
  end
  for i = parts, 2, -1 do
    local j = rnd(i) + 1
    lens[i], lens[j] = lens[j], lens[i]
  end
  return lens
end

local function can_cross(from_idx, to_idx, dr, dc)
  if room_at[from_idx] == room_at[to_idx] then return true end
  if dc == 1 then return door_nw[to_idx] == true end
  if dc == -1 then return door_nw[from_idx] == true end
  if dr == 1 then return door_ne[to_idx] == true end
  return door_ne[from_idx] == true
end

local function path_exists()
  local seen = {}
  local queue = { entrance_idx }
  seen[entrance_idx] = true
  local head = 1
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    if at == exit_idx then return true end
    local r = (at - 1) // cols + 1
    local c = (at - 1) % cols + 1
    for i = 1, 4 do
      local dr, dc = dirs[i][1], dirs[i][2]
      local nr, nc = r + dr, c + dc
      if is_floor(nr, nc) then
        local n = index_of(nr, nc)
        if not seen[n] and not blocked[n] and combat.at[n] == nil then
          local ok
          if n == exit_idx then
            ok = (at == exit_foot_idx)
          elseif at == exit_idx then
            ok = false
          else
            ok = can_cross(at, n, dr, dc)
          end
          if ok then
            seen[n] = true
            queue[#queue + 1] = n
          end
        end
      end
    end
  end
  return false
end

local function wall_variant(edge, row, col)
  local h = (row * 11 + col * 7 + (edge == 'ne' and 0 or 3)) % 11
  if h == 0 then return 'wall_cracked_edge_' .. edge end
  if h == 1 then return 'wall_reinforced_edge_' .. edge end
  return 'wall_straight_edge_' .. edge
end

local function door_variant(edge, row, col)
  if (row * 7 + col * 13) % 2 == 0 then return 'wall_arch_open_edge_' .. edge end
  return 'wall_door_open_edge_' .. edge
end

local function choose_entrance(room)
  local list = {}
  for r = room.y, room.y + room.h - 1 do
    for c = room.x, room.x + room.w - 1 do
      local left_same = c > 1 and room_at[index_of(r, c - 1)] == room.id
      local up_same = r > 1 and room_at[index_of(r - 1, c)] == room.id
      if r == 1 and left_same then list[#list + 1] = { r = r, c = c, edge = 'ne' } end
      if c == 1 and up_same then list[#list + 1] = { r = r, c = c, edge = 'nw' } end
    end
  end
  if #list > 0 then return list[rnd(#list) + 1] end
  if room.y == 1 then return { r = 1, c = room.x + 1, edge = 'ne' } end
  if room.x == 1 then return { r = room.y + 1, c = 1, edge = 'nw' } end
  return { r = room.cy, c = room.cx, edge = 'ne' }
end

local function choose_exit(room)
  local list = {}
  local r = room.y
  for c = room.x + 1, room.x + room.w - 1 do
    local idx = index_of(r, c)
    if not door_ne[idx] and room_at[index_of(r + 1, c)] == room.id then
      list[#list + 1] = { r = r, c = c }
    end
  end
  if #list > 0 then return list[rnd(#list) + 1] end
  return { r = room.cy, c = room.cx }
end

local function free_room_cells(room)
  local list = {}
  for r = room.y, room.y + room.h - 1 do
    for c = room.x, room.x + room.w - 1 do
      local idx = index_of(r, c)
      if not protected_cells[idx] and not blocked[idx] and cell_obj[idx] == nil then
        list[#list + 1] = { r = r, c = c, idx = idx }
      end
    end
  end
  return list
end

local function place_obj(idx, name)
  cell_obj[idx] = name
  blocked[idx] = true
  if path_exists() then return true end
  cell_obj[idx] = nil
  blocked[idx] = false
  return false
end

local function surface_items(surface_list, lift)
  local out = {}
  local n = #surface_list
  for i = 1, n do
    local t = 0
    if n > 1 then t = (i - 1) / (n - 1) - 0.5 end
    local du = t * 0.55
    out[i] = { name = surface_list[i], ox = math.floor(du * kStepX + 0.5),
               oy = math.floor(du * kStepY + 0.5), lift = lift }
  end
  return out
end

local function place_feature(room, feature)
  local free = free_room_cells(room)
  table.sort(free, function(a, b)
    local da = math.abs(a.r - room.cy) + math.abs(a.c - room.cx)
    local db = math.abs(b.r - room.cy) + math.abs(b.c - room.cx)
    if da == db then return a.idx < b.idx end
    return da < db
  end)
  for i = 1, #free do
    local cell = free[i]
    if place_obj(cell.idx, feature.prop) then
      if feature.surface ~= nil and #feature.surface > 0 then
        cell_surf[cell.idx] = surface_items(feature.surface, feature.lift or kSurfaceLift)
      end
      return true
    end
  end
  return false
end

local function wall_spot_available(idx, edge)
  local name = (edge == 'ne') and cell_wall_ne[idx] or cell_wall_nw[idx]
  return name == 'wall_straight_edge_' .. edge or name == 'wall_cracked_edge_' .. edge or
         name == 'wall_reinforced_edge_' .. edge
end

local function decorate_room(room)
  local role_cfg = kRole[room.role]
  place_feature(room, role_cfg.feature)
  local extras = 2 + rnd(3)
  local placed = 0
  for _ = 1, extras * 4 do
    if placed >= extras then break end
    local free = free_room_cells(room)
    if #free == 0 then break end
    local cell = free[rnd(#free) + 1]
    if place_obj(cell.idx, pick(role_cfg.props)) then placed = placed + 1 end
  end
  if rnd(3) ~= 0 and role_cfg.rugs ~= nil and #role_cfg.rugs > 0 then
    local cells = {}
    for r = room.y, room.y + room.h - 1 do
      for c = room.x, room.x + room.w - 1 do
        local idx = index_of(r, c)
        if not protected_cells[idx] then cells[#cells + 1] = idx end
      end
    end
    if #cells > 0 then cell_rug[cells[rnd(#cells) + 1]] = pick(role_cfg.rugs) end
  end
  local spots_ne, spots_nw = {}, {}
  for r = room.y, room.y + room.h - 1 do
    for c = room.x, room.x + room.w - 1 do
      local idx = index_of(r, c)
      if wall_spot_available(idx, 'ne') then spots_ne[#spots_ne + 1] = idx end
      if wall_spot_available(idx, 'nw') then spots_nw[#spots_nw + 1] = idx end
    end
  end
  local want = 1 + rnd(2)
  local done = 0
  while done < want and (#spots_ne > 0 or #spots_nw > 0) do
    local use_ne
    if #spots_ne == 0 then use_ne = false
    elseif #spots_nw == 0 then use_ne = true
    else use_ne = (rnd(2) == 0) end
    local list = use_ne and spots_ne or spots_nw
    local idx = table.remove(list, rnd(#list) + 1)
    if cell_wallprop[idx] == nil then
      cell_wallprop[idx] = pick(use_ne and role_cfg.wall_ne or role_cfg.wall_nw)
      done = done + 1
    end
  end
end

local function generate(the_seed)
  rng_state = next_seed(the_seed)
  combat.enemies, combat.at = {}, {}
  cols = kColsMin + rnd(kColsMax - kColsMin + 1)
  rows = kRowsMin + rnd(kRowsMax - kRowsMin + 1)
  local count = cols * rows
  floor_at, blocked, room_at, protected_cells = {}, {}, {}, {}
  door_ne, door_nw, extra_for = {}, {}, {}
  cell_rug, cell_wall_ne, cell_wall_nw, cell_wallprop, cell_obj, cell_surf = {}, {}, {}, {}, {}, {}
  for i = 1, count do blocked[i] = false end

  local x_lens = split_total(cols, kRoomGridCols, kMinLeaf)
  local y_lens = split_total(rows, kRoomGridRows, kMinLeaf)
  local room_grid = { {}, {} }
  room_list = {}
  local x0 = 1
  for gc = 1, kRoomGridCols do
    local y0 = 1
    for gr = 1, kRoomGridRows do
      local room = { x = x0, y = y0, w = x_lens[gc], h = y_lens[gr], grid_col = gc, grid_row = gr }
      room.cx = room.x + (room.w - 1) // 2
      room.cy = room.y + (room.h - 1) // 2
      room.id = #room_list + 1
      room_list[room.id] = room
      room_grid[gr][gc] = room
      for r = room.y, room.y + room.h - 1 do
        for c = room.x, room.x + room.w - 1 do
          room_at[index_of(r, c)] = room.id
        end
      end
      y0 = y0 + y_lens[gr]
    end
    x0 = x0 + x_lens[gc]
  end

  local outer = {}
  for i = 1, #room_list do
    local room = room_list[i]
    if room.grid_row == 1 or room.grid_col == 1 then outer[#outer + 1] = i end
  end
  local entrance_room = outer[rnd(#outer) + 1]
  local role_names = { 'gate', 'hall', 'chapel', 'library', 'armory', 'forge' }
  for i = #role_names, 2, -1 do
    local j = rnd(i) + 1
    role_names[i], role_names[j] = role_names[j], role_names[i]
  end
  local gate_pos = 1
  for i = 1, #role_names do if role_names[i] == 'gate' then gate_pos = i end end
  role_names[gate_pos], role_names[entrance_room] = role_names[entrance_room], role_names[gate_pos]
  for i = 1, #room_list do room_list[i].role = role_names[i] end

  local exit_room = entrance_room
  local far = -1
  for i = 1, #room_list do
    if i ~= entrance_room then
      local d = math.abs(room_list[i].cx - room_list[entrance_room].cx) +
                math.abs(room_list[i].cy - room_list[entrance_room].cy)
      if d > far then far = d; exit_room = i end
    end
  end

  local function add_hdoor(left, right)
    local row = left.y + 1 + rnd(left.h - 2)
    local idx_r = index_of(row, right.x)
    local idx_l = index_of(row, right.x - 1)
    door_nw[idx_r] = true
    extra_for[idx_r] = left.id
    extra_for[idx_l] = right.id
    protected_cells[idx_r], protected_cells[idx_l] = true, true
  end
  local function add_vdoor(top, bottom)
    local col = top.x + 1 + rnd(top.w - 2)
    local idx_b = index_of(bottom.y, col)
    local idx_t = index_of(bottom.y - 1, col)
    door_ne[idx_b] = true
    extra_for[idx_b] = top.id
    extra_for[idx_t] = bottom.id
    protected_cells[idx_b], protected_cells[idx_t] = true, true
  end
  for gr = 1, kRoomGridRows do
    for gc = 1, kRoomGridCols - 1 do
      add_hdoor(room_grid[gr][gc], room_grid[gr][gc + 1])
    end
  end
  local v1 = rnd(kRoomGridCols) + 1
  add_vdoor(room_grid[1][v1], room_grid[2][v1])
  if rnd(2) == 0 then
    local others = {}
    for c = 1, kRoomGridCols do if c ~= v1 then others[#others + 1] = c end end
    local v2 = others[rnd(#others) + 1]
    add_vdoor(room_grid[1][v2], room_grid[2][v2])
  end

  for r = 1, rows do
    for c = 1, cols do
      local idx = index_of(r, c)
      floor_at[idx] = kRole[room_list[room_at[idx]].role].floor
    end
  end
  for i = 1, #room_list do
    local room = room_list[i]
    if room.role == 'hall' then floor_at[index_of(room.cy, room.cx)] = 'floor_inlay' end
  end

  local start_room = room_list[entrance_room]
  local chosen = choose_entrance(start_room)
  entrance_r, entrance_c, entrance_edge = chosen.r, chosen.c, chosen.edge
  entrance_idx = index_of(entrance_r, entrance_c)
  protected_cells[entrance_idx] = true

  local end_room = room_list[exit_room]
  local out = choose_exit(end_room)
  exit_r, exit_c = out.r, out.c
  exit_idx = index_of(exit_r, exit_c)
  exit_foot_r, exit_foot_c = exit_r + 1, exit_c
  exit_foot_idx = index_of(exit_foot_r, exit_foot_c)
  protected_cells[exit_idx], protected_cells[exit_foot_idx] = true, true

  for r = 1, rows do
    for c = 1, cols do
      local idx = index_of(r, c)
      local rid = room_at[idx]
      local miss_ne = (r == 1) or room_at[index_of(r - 1, c)] ~= rid
      local miss_nw = (c == 1) or room_at[index_of(r, c - 1)] ~= rid
      local w_ne, w_nw = nil, nil
      if door_ne[idx] then w_ne = door_variant('ne', r, c)
      elseif miss_ne then w_ne = wall_variant('ne', r, c) end
      if door_nw[idx] then w_nw = door_variant('nw', r, c)
      elseif miss_nw then w_nw = wall_variant('nw', r, c) end
      if miss_ne and miss_nw and not door_ne[idx] and not door_nw[idx] then
        w_ne, w_nw = 'wall_corner_edges_ne_nw', nil
      end
      cell_wall_ne[idx], cell_wall_nw[idx] = w_ne, w_nw
    end
  end
  if entrance_edge == 'ne' then
    cell_wall_ne[entrance_idx] = 'wall_arch_open_edge_ne'
  else
    cell_wall_nw[entrance_idx] = 'wall_arch_open_edge_nw'
  end
  cell_wall_ne[exit_idx] = 'wall_arch_open_edge_ne'
  cell_obj[exit_idx] = 'stairs_up_ne_rise_48'

  for i = 1, #room_list do decorate_room(room_list[i]) end
  map_connected = path_exists()
  if not map_connected then
    -- The rooms and doors alone always connect A to B: drop the furniture if it ever closed the way.
    for i = 1, count do
      if blocked[i] then
        blocked[i] = false
        cell_obj[i] = nil
        cell_surf[i] = nil
      end
    end
    map_connected = path_exists()
  end

  local variants = { 'skeleton_unarmed', 'skeleton_sword', 'skeleton_axe' }
  for i = 1, #room_list do
    local room = room_list[i]
    if room.role ~= 'gate' then
      local cells = {}
      for r = room.y, room.y + room.h - 1 do
        for c = room.x, room.x + room.w - 1 do
          local idx = index_of(r, c)
          if not protected_cells[idx] and not blocked[idx] and combat.at[idx] == nil then
            cells[#cells + 1] = { r = r, c = c, idx = idx }
          end
        end
      end
      local want = 1 + rnd(2)
      local made = 0
      for _ = 1, want * 5 do
        if made >= want or #cells == 0 then break end
        local cell = table.remove(cells, rnd(#cells) + 1)
        local variant = variants[rnd(3) + 1]
        local info = combat.types[variant]
        local enemy = {
          variant = variant, r = cell.r, c = cell.c, room = room.id,
          hp = info.hp, max_hp = info.hp, dir = 'se', action = 'idle', anim_frame = 0,
          draw_x = (cell.c - cell.r) * kStepX, draw_y = (cell.c + cell.r - 2) * kStepY,
          alive = true, skip_turn = false,
        }
        combat.at[cell.idx] = enemy
        combat.enemies[#combat.enemies + 1] = enemy
        if path_exists() then
          made = made + 1
        else
          combat.at[cell.idx] = nil
          combat.enemies[#combat.enemies] = nil
        end
      end
    end
  end

  floor_cells = {}
  floor_count = count
  for i = 1, count do floor_cells[i] = i end
end

-- ------------------------------------------------------------------ the section view

local function room_of_player()
  return room_at[index_of(player_r, player_c)] or 1
end

local function tram_positions(lo, hi, step)
  local list = { lo }
  local at = lo + step
  while at < hi - 1 do
    list[#list + 1] = at
    at = at + step
  end
  if hi > list[#list] then list[#list + 1] = hi end
  return list
end

-- The view is centred when the section fits; otherwise the camera jumps between whole trams of the section, with
-- a two-cell overlap, and only the tram that keeps the knight inside its margins is chosen.
local function choose_axis(min_bound, max_bound, view_size, margin_lo, margin_hi, player_world)
  if max_bound - min_bound <= view_size then
    return math.floor((min_bound + max_bound) / 2 - view_size / 2)
  end
  local lo = min_bound
  local hi = max_bound - view_size
  local step = view_size - margin_lo - margin_hi
  if step < 1 then step = 1 end
  local target = player_world - view_size / 2
  local valid_lo = player_world - (view_size - margin_hi)
  local valid_hi = player_world - margin_lo
  local best, best_dist = nil, nil
  local candidates = tram_positions(lo, hi, step)
  for i = 1, #candidates do
    local candidate = candidates[i]
    if candidate >= valid_lo and candidate <= valid_hi then
      local distance = math.abs(candidate - target)
      if best == nil or distance < best_dist then
        best, best_dist = candidate, distance
      end
    end
  end
  if best == nil then
    best = math.floor(math.max(lo, math.min(hi, target)))
  end
  return best
end

local function update_camera()
  local min_x, max_x, min_y, max_y = nil, nil, nil, nil
  for r = 1, rows do
    for c = 1, cols do
      local idx = index_of(r, c)
      if room_at[idx] == view_room or extra_for[idx] == view_room then
        local wx = (c - r) * kStepX
        local wy = (c + r - 2) * kStepY
        if min_x == nil or wx < min_x then min_x = wx end
        if max_x == nil or wx > max_x then max_x = wx end
        if min_y == nil or wy < min_y then min_y = wy end
        if max_y == nil or wy > max_y then max_y = wy end
      end
    end
  end
  if min_x == nil then cam_x, cam_y = 0, 0; return end
  local left, right = min_x + kBoxLeft, max_x + kBoxRight
  local top, bottom = min_y + kBoxTop, max_y + kBoxBottom
  local px = (player_c - player_r) * kStepX
  local py = (player_c + player_r - 2) * kStepY
  cam_x = choose_axis(left, right, map_w, kBoxRight, kBoxRight, px)
  cam_y = choose_axis(top, bottom, map_h, -kBoxTop, kBoxBottom, py)
end

local function sync_view()
  view_room = room_of_player()
  update_camera()
end

-- ------------------------------------------------------------------ the game data

local function save_game()
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
  local body = table.concat({
    kSaveFormat,
    'depth=' .. tostring(depth),
    'steps=' .. tostring(steps),
    'seed=' .. tostring(game_seed),
    'player=' .. tostring(player_r) .. ',' .. tostring(player_c),
    'size=' .. tostring(cols) .. 'x' .. tostring(rows),
  }, '\n') .. '\n'
  local written, why = fs.write(fs.data(kGameFile), body)
  if written == nil then
    local said = (type(why) == 'table') and (why.code or why.message) or why
    console.print('[dungeon_o_clock] the game was not saved: ' .. tostring(said))
    return false
  end
  return true
end

local function cell_world(row, col)
  return (col - row) * kStepX, (col + row - 2) * kStepY
end

local function sync_draw_to_player()
  walk.draw_x, walk.draw_y = cell_world(player_r, player_c)
  walk.shown_box = nil
  walk.clean = nil
end

local function clear_walk()
  walk.moving = false
  walk.path = nil
  walk.index = 0
  walk.frame = 0
  walk.action = 'idle'
  walk.pending_attack = nil
  walk.shown_box = nil
  walk.clean = nil
end

local function load_game()
  local text = fs.read(fs.data(kGameFile))
  if type(text) ~= 'string' then return false end
  local lines = {}
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do lines[#lines + 1] = line end
  if lines[1] ~= kSaveFormat then return false end
  local v = {}
  for i = 2, #lines do
    local key, value = lines[i]:match('^([%a_]+)=(.*)$')
    if key ~= nil then v[key] = value end
  end
  local d, st, sd = tonumber(v.depth), tonumber(v.steps), tonumber(v.seed)
  if d == nil or d < 1 or st == nil or st < 0 or sd == nil or sd < 0 then return false end
  local pr, pc = tostring(v.player or ''):match('^(%d+),(%d+)$')
  pr, pc = tonumber(pr), tonumber(pc)
  if pr == nil or pc == nil or pr < 1 or pc < 1 then return false end
  local sc, sr = tostring(v.size or ''):match('^(%d+)x(%d+)$')
  sc, sr = tonumber(sc), tonumber(sr)
  depth, steps, game_seed = d, st, (sd == 0) and 1 or sd
  generate(game_seed)
  if sc ~= nil and (sc ~= cols or sr ~= rows) then return false end
  if pr > rows or pc > cols then return false end
  local pidx = index_of(pr, pc)
  if blocked[pidx] then return false end
  player_r, player_c = pr, pc
  player_dir = 'se'
  combat.hp = combat.max_hp
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  return true
end

local function fresh_game(start_seed)
  depth, steps = 1, 0
  game_seed = start_seed
  if game_seed == nil then
    game_seed = (sys.time_ms() * 2654435761 + 40503) % 4294967296
  end
  if game_seed < 0 then game_seed = -game_seed end
  if game_seed == 0 then game_seed = 1 end
  generate(game_seed)
  player_r, player_c = entrance_r, entrance_c
  player_dir = 'se'
  combat.hp = combat.max_hp
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  hint = kDefaultHint
end

local function next_dungeon()
  depth = depth + 1
  steps = 0
  game_seed = next_seed(game_seed)
  if game_seed == 0 then game_seed = 1 end
  generate(game_seed)
  cache_reset()
  player_r, player_c = entrance_r, entrance_c
  player_dir = 'se'
  combat.hp = combat.max_hp
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  update_camera()
  map_serial = map_serial + 1
  hint = 'A new dungeon opens.'
end

-- ------------------------------------------------------------------ the drawing

local function sprite(canvas, x, y, name, w, h)
  local path = kTiles .. name .. '.png'
  local ok, why = canvas:image(x, y, path, w or kSpriteW, h or kSpriteH, nil, true)
  if ok == nil and not failed[path] then
    failed[path] = true
    local said = (type(why) == 'table') and (why.message or why.code) or why
    console.print('[dungeon_o_clock] the picture ' .. name .. ' was not drawn: ' .. tostring(said))
  end
end

local function cell_in_view(cx, cy)
  return cx + kBoxRight > 0 and cx + kBoxLeft < map_w and
         cy + kBoxBottom > 0 and cy + kBoxTop < map_h
end

local function draw_base(canvas)
  canvas:clear(kPaper)
  local visible = 0
  for i = 1, floor_count do
    local idx = floor_cells[i]
    local in_room = room_at[idx] == view_room
    local extra = (not in_room) and extra_for[idx] == view_room
    if in_room or extra then
      local r = (idx - 1) // cols + 1
      local c = (idx - 1) % cols + 1
      local cx = (c - r) * kStepX - cam_x
      local cy = (c + r - 2) * kStepY - cam_y
      if cell_in_view(cx, cy) then
        sprite(canvas, cx - kAnchorX, cy - kAnchorY, floor_at[idx])
        if in_room then visible = visible + 1 end
      end
    end
  end
  for sum = 2, cols + rows do
    local cmin = math.max(1, sum - rows)
    local cmax = math.min(cols, sum - 1)
    for c = cmin, cmax do
      local r = sum - c
      local idx = index_of(r, c)
      local in_room = room_at[idx] == view_room
      local extra = (not in_room) and extra_for[idx] == view_room
      if in_room or extra then
        local cx = (c - r) * kStepX - cam_x
        local cy = (c + r - 2) * kStepY - cam_y
        if cell_in_view(cx, cy) then
          local x, y = cx - kAnchorX, cy - kAnchorY
          if in_room then
            local name = cell_rug[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
            name = cell_wall_ne[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
            name = cell_wall_nw[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
            name = cell_wallprop[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
            name = cell_obj[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
            local surface = cell_surf[idx]
            if surface ~= nil then
              for j = 1, #surface do
                local item = surface[j]
                sprite(canvas, x + item.ox, y - item.lift + item.oy, item.name)
              end
            end
          else
            local name = cell_wall_ne[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
            name = cell_wall_nw[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
          end
        end
      end
    end
  end
  last_visible = visible
end

local function map_bytes()
  return (map_w // 2) * map_h
end

local function cache_signature()
  return string.format('dungeon_o_clock tiles %d seed=%d size=%dx%d view=%dx%d',
    cache.version, game_seed, cols, rows, map_w, map_h)
end

local function cache_write_index()
  if cache.index == nil or not cache.index:alive() then return end
  cache.index:clear()
  local body = cache.sig .. '\n'
  if #cache.keys > 0 then body = body .. table.concat(cache.keys, '\n') .. '\n' end
  cache.index:write(0, body)
end

local function cache_prepare()
  sys.session_destroy('map')
  cache.index = sys.session('cache', cache.key_bytes)
  cache.keys, cache.seen = {}, {}
  cache.sig = cache_signature()
  if cache.index == nil then return end
  local body = cache.index:read(0, cache.key_bytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local lines = {}
  for line in (body .. '\n'):gmatch('([^\n]*)\n') do lines[#lines + 1] = line end
  local old_sig = lines[1] or ''
  local want = cache.sig
  if old_sig == want then
    for i = 2, #lines do
      local key = lines[i]
      if key ~= '' then
        cache.keys[#cache.keys + 1] = key
        cache.seen[key] = true
      end
    end
  else
    for i = 2, #lines do
      if lines[i] ~= '' then sys.session_destroy(lines[i]) end
    end
    cache.sig = want
    cache_write_index()
  end
end

cache_reset = function()
  for i = 1, #cache.keys do sys.session_destroy(cache.keys[i]) end
  cache.keys, cache.seen = {}, {}
  cache.blocks = {}
  map_block, map_block_bytes, map_captured = nil, 0, false
  if cache.index == nil or not cache.index:alive() then
    cache.index = sys.session('cache', cache.key_bytes)
  end
  cache.sig = cache_signature()
  cache_write_index()
end

local function cache_register(key)
  if cache.index == nil or not cache.index:alive() or cache.seen[key] then return end
  cache.keys[#cache.keys + 1] = key
  cache.seen[key] = true
  cache_write_index()
end

local function view_key()
  return string.format('t%d_%d_%d', view_room, cam_x + 100000, cam_y + 100000)
end

local function base_valid()
  return map_captured and map_block ~= nil and map_block:alive() and
         map_block_bytes >= cache.header + map_bytes() and
         map_base_serial == map_serial and map_base_cam_x == cam_x and map_base_cam_y == cam_y and
         map_base_w == map_w and map_base_h == map_h and map_base_room == view_room
end

local function mark_base(block)
  map_block = block
  map_block_bytes = block ~= nil and block:size() or 0
  map_captured = block ~= nil
  map_base_serial = map_serial
  map_base_cam_x, map_base_cam_y = cam_x, cam_y
  map_base_w, map_base_h = map_w, map_h
  map_base_room = view_room
end

local function ensure_base()
  if map_canvas == nil then return true end
  if base_valid() then return false end
  local need = map_bytes()
  local key = view_key()
  local block = nil
  if cache.index ~= nil and cache.index:alive() and map_w > 0 and map_h > 0 then
    block = cache.blocks[key]
    if block ~= nil and not block:alive() then
      cache.blocks[key] = nil
      block = nil
    end
    local full = cache.header + need
    if block == nil or block:size() < full then
      block = sys.session(key, full)
      cache.blocks[key] = block
    end
  end
  if block ~= nil and block:alive() and block:size() >= cache.header + need then
    local head = block:read(0, #cache.magic) or ''
    if head == cache.magic then
      cache.hits = cache.hits + 1
      mark_base(block)
      return true
    end
  end
  cache.misses = cache.misses + 1
  draw_base(map_canvas)
  map_block = block
  map_block_bytes = block ~= nil and block:size() or 0
  map_captured = false
  if block ~= nil and block:alive() and block:size() >= cache.header + need then
    if map_canvas:capture(block, cache.header) ~= nil and (block:write(0, cache.magic) or 0) > 0 then
      mark_base(block)
      cache_register(key)
    end
  end
  return true
end

local function draw_map(canvas)
  if loading_view then
    canvas:clear(kPaper)
    local scale = 4
    local words = 'Loading...'
    local tw = ui.text_width(words, scale) or 0
    local lh = ui.line_height(scale) or 28
    local x = math.floor((map_w - tw) / 2)
    local y = math.floor((map_h - lh) / 2)
    if x < 0 then x = 0 end
    if y < 0 then y = 0 end
    canvas:text(x, y, words, scale, kInk)
    return
  end
  if base_valid() then
    canvas:blit(map_block, cache.header, 0, 0, map_w, map_h)
  else
    draw_base(canvas)
  end
  combat.draw(canvas)
end

-- ------------------------------------------------------------------ the page

local function keep(widget)
  if widget ~= nil then widgets[#widgets + 1] = widget end
  return widget
end

local function release_page()
  for _, widget in ipairs(widgets) do widget:release() end
  widgets = {}
  map_canvas, title_label, status_label, hint_label = nil, nil, nil, nil
  map_captured = false
end

local function status_text()
  return string.format('Dungeon %d  HP %d/%d', depth, combat.hp, combat.max_hp)
end

local function update_texts()
  if status_label ~= nil then
    local text = status_text()
    if status_label.text ~= text then
      status_label.text = text
      status_label:invalidate()
    end
  end
  if hint_label ~= nil then
    if hint_label.text ~= hint then
      hint_label.text = hint
      hint_label:invalidate()
    end
  end
end

local function measure(width, height)
  W, H = width, height
  local line = ui.line_height(4)
  if line == nil or line <= 0 then line = 44 end
  l4 = line
  local top = kHeaderBottom + l4 + 16
  local bottom = H - kMargin - l4 - 16
  local avail_w = W - 2 * kMapMarginX
  local avail_h = bottom - top
  if avail_w < 200 then avail_w = W end
  if avail_h < 200 then avail_h = 200 end
  map_w = avail_w - (avail_w % 2)
  map_h = math.min(avail_h, kMaxMapH)
  map_h = map_h - (map_h % 2)
  map_x = math.floor((W - map_w) / 2)
  map_y = top + math.floor((avail_h - map_h) / 2)
end

local function build_page()
  release_page()
  local caps = ui.caps()
  if caps ~= nil then measure(caps.width, caps.height) else measure(W, H) end
  ui.clear(kPaper)

  local back = ui.button(kKey, kKey)
  if back ~= nil then
    back.icon = 'back'
    back.on_click = function() want_back = true end
    back:place(kBackX, kBackY)
    keep(back)
  end

  title_label = keep(ui.label(W - (kBackX + kKey + 12) - kMargin, kKey))
  if title_label ~= nil then
    title_label.text = "Dungeon o'clock"
    title_label.scale = 4
    title_label.align, title_label.valign = 'left', 'middle'
    title_label.color, title_label.background = kInk, kPaper
    title_label:place(kBackX + kKey + 12, kBackY)
  end

  status_label = keep(ui.label(W - 2 * kMargin, l4))
  if status_label ~= nil then
    status_label.scale = 4
    status_label.align, status_label.valign = 'left', 'middle'
    status_label.color, status_label.background = kInk, kPaper
    status_label:place(kMargin, kHeaderBottom)
  end

  hint_label = keep(ui.label(W - 2 * kMargin, l4))
  if hint_label ~= nil then
    hint_label.scale = 4
    hint_label.align, hint_label.valign = 'left', 'middle'
    hint_label.color, hint_label.background = kInk, kPaper
    hint_label:place(kMargin, H - kMargin - l4)
  end

  map_canvas = ui.canvas(map_w, map_h)
  if map_canvas ~= nil then
    map_canvas:place(map_x, map_y)
    map_canvas.on_draw = function(canvas) draw_map(canvas) end
    keep(map_canvas)
  else
    console.print('[dungeon_o_clock] the map canvas was not made')
  end
  fresh_touch = true
  update_texts()
end

local function wait_for_ink()
  for _ = 1, 200 do
    if ui.idle() then return end
    sys.delay(20):await()
  end
end

local function show_loading()
  if map_canvas == nil then return end
  loading_view = true
  map_canvas:invalidate()
  ui.present(kFastMode)
  wait_for_ink()
  if kProbe then console.print('[dungeon_o_clock] loading') end
end

local function show_map(mode)
  loading_view = false
  ensure_base()
  if map_canvas ~= nil then map_canvas:invalidate() end
  ui.present(mode or kCleanMode)
  wait_for_ink()
end

local function current_box()
  return combat.box(walk.draw_x, walk.draw_y, walk.action)
end

local function box_union(a, b)
  if a == nil then return b end
  if b == nil then return a end
  local x0 = math.min(a[1], b[1])
  local y0 = math.min(a[2], b[2])
  local x1 = math.max(a[1] + a[3], b[1] + b[3])
  local y1 = math.max(a[2] + a[4], b[2] + b[4])
  return { x0, y0, x1 - x0, y1 - y0 }
end

local function clean_add(box)
  if box == nil then return end
  local x0 = math.max(0, box[1])
  local y0 = math.max(0, box[2])
  local x1 = math.min(map_w, box[1] + box[3])
  local y1 = math.min(map_h, box[2] + box[4])
  if x1 <= x0 or y1 <= y0 then return end
  if walk.clean == nil then
    walk.clean = { x0, y0, x1, y1 }
  else
    if x0 < walk.clean[1] then walk.clean[1] = x0 end
    if y0 < walk.clean[2] then walk.clean[2] = y0 end
    if x1 > walk.clean[3] then walk.clean[3] = x1 end
    if y1 > walk.clean[4] then walk.clean[4] = y1 end
  end
end

local function paint_partial(old_box, new_box, mode, wait)
  local u = box_union(old_box, new_box)
  clean_add(old_box)
  clean_add(new_box)
  local base_changed = ensure_base()
  if map_canvas ~= nil then
    if base_changed then
      map_canvas:invalidate()
      walk.clean = { 0, 0, map_w, map_h }
    elseif u ~= nil then
      local x0 = math.max(0, u[1])
      local y0 = math.max(0, u[2])
      local x1 = math.min(map_w, u[1] + u[3])
      local y1 = math.min(map_h, u[2] + u[4])
      if x1 > x0 and y1 > y0 then map_canvas:invalidate(x0, y0, x1 - x0, y1 - y0) end
    end
  end
  ui.present(mode)
  if wait then wait_for_ink() end
end

local function clean_after_walk()
  if map_canvas == nil then
    walk.clean = nil
    return
  end
  local base_changed = ensure_base()
  if base_changed or walk.clean == nil then
    map_canvas:invalidate()
  else
    local c = walk.clean
    map_canvas:invalidate(c[1], c[2], c[3] - c[1], c[4] - c[2])
  end
  walk.clean = nil
  ui.present(kCleanMode)
  wait_for_ink()
end

-- ------------------------------------------------------------------ the finger

local function inside(x, y, bx, by, bw, bh)
  return x >= bx and x < bx + bw and y >= by and y < by + bh
end

local function cell_at(x, y)
  local mx, my = x - map_x, y - map_y
  if mx < 0 or my < 0 or mx >= map_w or my >= map_h then return nil end
  local wx, wy = mx + cam_x, my + cam_y
  local a = wx / kStepX
  local b = wy / kStepY
  local col = math.floor((a + b + 2) / 2 + 0.5)
  local row = math.floor((b - a + 2) / 2 + 0.5)
  if row < 1 or row > rows or col < 1 or col > cols then return nil end
  return row, col
end

local function set_hint(text)
  if hint == text then return false end
  hint = text
  if hint_label ~= nil then
    hint_label.text = hint
    hint_label:invalidate()
  end
  return true
end

local function count_visible_room()
  local visible = 0
  for r = 1, rows do
    for c = 1, cols do
      if room_at[index_of(r, c)] == view_room then
        local cx = (c - r) * kStepX - cam_x
        local cy = (c + r - 2) * kStepY - cam_y
        if cell_in_view(cx, cy) then visible = visible + 1 end
      end
    end
  end
  last_visible = visible
end

local function say_state()
  if not kProbe then return end
  console.print(string.format('[dungeon_o_clock] state depth=%d steps=%d player=%d,%d seed=%d cam=%d,%d hp=%d',
    depth, steps, player_r, player_c, game_seed, cam_x, cam_y, combat.hp))
end

local function say_layout()
  if not kProbe then return end
  count_visible_room()
  console.print(string.format('[dungeon_o_clock] view x=%d y=%d w=%d h=%d cam=%d,%d step=%d,%d anchor=%d,%d',
    map_x, map_y, map_w, map_h, cam_x, cam_y, kStepX, kStepY, kAnchorX, kAnchorY))
  console.print(string.format('[dungeon_o_clock] map cols=%d rows=%d entrance=%d,%d foot=%d,%d exit=%d,%d floor=%d visible=%d connected=%d',
    cols, rows, entrance_r, entrance_c, exit_foot_r, exit_foot_c, exit_r, exit_c, floor_count, last_visible, map_connected and 1 or 0))
  local chars, rooms = {}, {}
  for r = 1, rows do
    for c = 1, cols do
      local idx = index_of(r, c)
      local ch
      if idx == entrance_idx then ch = 'E'
      elseif idx == exit_idx then ch = 'X'
      elseif idx == exit_foot_idx then ch = 'F'
      elseif blocked[idx] then ch = 'o'
      else ch = '.' end
      chars[#chars + 1] = ch
      rooms[#rooms + 1] = tostring(room_at[idx])
    end
  end
  console.print('[dungeon_o_clock] grid ' .. table.concat(chars))
  console.print(string.format('[dungeon_o_clock] cache hit=%d miss=%d', cache.hits, cache.misses))
  console.print('[dungeon_o_clock] rooms ' .. table.concat(rooms))
  for r = 1, rows do
    for c = 1, cols do
      local idx = index_of(r, c)
      if door_ne[idx] then console.print(string.format('[dungeon_o_clock] door_ne %d,%d', r, c)) end
      if door_nw[idx] then console.print(string.format('[dungeon_o_clock] door_nw %d,%d', r, c)) end
    end
  end
  combat.say()
  console.print(string.format('[dungeon_o_clock] back x=%d y=%d w=%d h=%d', kBackX, kBackY, kKey, kKey))
  say_state()
end

local function find_path(target_r, target_c)
  local start = index_of(player_r, player_c)
  local target = index_of(target_r, target_c)
  if target == start or blocked[target] or combat.at[target] ~= nil then return nil end
  local parent = {}
  local seen = { [start] = true }
  local queue = { start }
  local head = 1
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    if at == target then break end
    if at ~= exit_idx then
      local r = (at - 1) // cols + 1
      local c = (at - 1) % cols + 1
      for i = 1, 4 do
        local dr, dc = dirs[i][1], dirs[i][2]
        local nr, nc = r + dr, c + dc
        if is_floor(nr, nc) then
          local n = index_of(nr, nc)
          if not seen[n] and not blocked[n] and combat.at[n] == nil then
            local ok
            if n == exit_idx then
              ok = (at == exit_foot_idx)
            else
              ok = can_cross(at, n, dr, dc)
            end
            if ok then
              seen[n] = true
              parent[n] = at
              queue[#queue + 1] = n
            end
          end
        end
      end
    end
  end
  if not seen[target] then return nil end
  local reverse = {}
  local at = target
  while at ~= start do
    reverse[#reverse + 1] = at
    at = parent[at]
  end
  local path = {}
  for i = #reverse, 1, -1 do
    local idx = reverse[i]
    path[#path + 1] = { r = (idx - 1) // cols + 1, c = (idx - 1) % cols + 1 }
  end
  return path
end

local function setup_step()
  local from_r, from_c = player_r, player_c
  local to = walk.path[walk.index]
  local dr, dc = to.r - from_r, to.c - from_c
  if dc == 1 then player_dir = 'se'
  elseif dc == -1 then player_dir = 'nw'
  elseif dr == 1 then player_dir = 'sw'
  else player_dir = 'ne' end
  walk.from_x, walk.from_y = cell_world(from_r, from_c)
  walk.to_x, walk.to_y = cell_world(to.r, to.c)
  walk.step_start = sys.time_ms()
  walk.last_frame = walk.step_start
  walk.frame = 1
  walk.action = 'walk'
end

local function start_walk(path)
  walk.path = path
  walk.index = 1
  walk.moving = true
  walk.clean = nil
  if hint ~= kDefaultHint then
    hint = kDefaultHint
    update_texts()
    ui.present(kCleanMode)
    wait_for_ink()
  end
  walk.shown_box = current_box()
  clean_add(walk.shown_box)
  setup_step()
end

local function update_walk(now)
  if not walk.moving then return end
  local elapsed = now - walk.step_start
  local progress = elapsed / kStepMs
  if progress >= 1 then
    if not ui.idle() then return end
    local to = walk.path[walk.index]
    walk.draw_x, walk.draw_y = walk.to_x, walk.to_y
    player_r, player_c = to.r, to.c
    steps = steps + 1
    local old_cam_x, old_cam_y = cam_x, cam_y
    local arrived_idx = index_of(player_r, player_c)
    if arrived_idx == exit_idx then
      show_loading()
      clear_walk()
      next_dungeon()
      save_game()
      update_texts()
      show_map(kCleanMode)
      say_state()
      return
    end
    local new_room = room_at[arrived_idx]
    local section_changed = new_room ~= view_room
    if section_changed then view_room = new_room end
    update_camera()
    local camera_changed = cam_x ~= old_cam_x or cam_y ~= old_cam_y
    local full = section_changed or camera_changed
    walk.index = walk.index + 1
    if walk.index <= #walk.path then
      if full then
        walk.frame = 1
        map_serial = map_serial + 1
        walk.clean = nil
        save_game()
        update_texts()
        show_loading()
        show_map(kCleanMode)
        walk.shown_box = current_box()
        clean_add(walk.shown_box)
        setup_step()
      else
        clean_add(current_box())
        save_game()
        setup_step()
      end
      return
    end
    walk.moving = false
    walk.path = nil
    walk.index = 0
    walk.frame = 0
    walk.action = 'idle'
    save_game()
    update_texts()
    if full then
      map_serial = map_serial + 1
      walk.clean = nil
      show_loading()
      show_map(kCleanMode)
    else
      clean_add(current_box())
      clean_after_walk()
    end
    say_state()
    local pending = walk.pending_attack
    walk.pending_attack = nil
    if pending ~= nil and pending.alive and combat.hp > 0 then
      local dr, dc = pending.r - player_r, pending.c - player_c
      if math.abs(dr) + math.abs(dc) == 1 and
         can_cross(index_of(player_r, player_c), index_of(pending.r, pending.c), dr, dc) then
        combat.attack_enemy(pending)
        return
      end
    end
    if combat.hp > 0 then combat.enemy_turn() end
    return
  end
  if now - walk.last_frame < kAnimFrameMs then return end
  if not ui.idle() then return end
  local nx = walk.from_x + (walk.to_x - walk.from_x) * progress
  local ny = walk.from_y + (walk.to_y - walk.from_y) * progress
  walk.draw_x, walk.draw_y = math.floor(nx + 0.5), math.floor(ny + 0.5)
  walk.frame = (math.floor(elapsed / kWalkFrameMs) % 2) + 1
  local new_box = current_box()
  local old_box = walk.shown_box
  walk.shown_box = new_box
  walk.last_frame = now
  paint_partial(old_box, new_box, kFastMode, false)
end

local function tap_map(x, y)
  if walk.moving or combat.busy then return end
  local r, c = cell_at(x, y)
  if r == nil then return end
  local idx = index_of(r, c)
  local enemy = combat.at[idx]
  if enemy ~= nil and enemy.alive then
    local here = index_of(player_r, player_c)
    local dr, dc = r - player_r, c - player_c
    if math.abs(dr) + math.abs(dc) == 1 and can_cross(here, idx, dr, dc) then
      combat.attack_enemy(enemy)
      return
    end
    local best = nil
    local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
    for i = 1, 4 do
      local nr, nc = r + dirs[i][1], c + dirs[i][2]
      if is_floor(nr, nc) then
        local nidx = index_of(nr, nc)
        if combat.at[nidx] == nil and not blocked[nidx] then
          local p = find_path(nr, nc)
          if p ~= nil and #p > 0 and (best == nil or #p < #best) then best = p end
        end
      end
    end
    if best ~= nil then
      walk.pending_attack = enemy
      start_walk(best)
    end
    return
  end
  local path = find_path(r, c)
  if path == nil or #path == 0 then return end
  walk.pending_attack = nil
  start_walk(path)
end

-- ------------------------------------------------------------------ the combat

combat.box = function(wx, wy, action)
  local b = char.boxes[action] or char.boxes.idle
  local cx, cy = wx - cam_x, wy - cam_y
  return { cx + b[1], cy + b[2], b[3], b[4] }
end

combat.enemy_box = function(e)
  return combat.box(e.draw_x, e.draw_y, e.action)
end

combat.player_sprite = function()
  if walk.action == 'attack' then return 'knight_attack_' .. player_dir .. '_' .. tostring(walk.frame) end
  if walk.action == 'hit' then return 'knight_hit_' .. player_dir .. '_' .. tostring(walk.frame) end
  if walk.action == 'death' then return 'knight_death_' .. player_dir .. '_' .. tostring(walk.frame) end
  if walk.frame ~= 0 then return 'knight_walk_' .. player_dir .. '_' .. tostring(walk.frame - 1) end
  return 'knight_idle_' .. player_dir
end

combat.enemy_sprite = function(e)
  local base = e.variant .. '_' .. e.action .. '_' .. e.dir .. '_'
  if e.action == 'idle' then return base .. '0' end
  return base .. tostring(e.anim_frame)
end

combat.draw = function(canvas)
  local list = { { wx = walk.draw_x, wy = walk.draw_y, name = combat.player_sprite() } }
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if room_at[index_of(e.r, e.c)] == view_room then
      list[#list + 1] = { wx = e.draw_x, wy = e.draw_y, name = combat.enemy_sprite(e) }
    end
  end
  table.sort(list, function(a, b)
    if a.wy == b.wy then return a.wx < b.wx end
    return a.wy < b.wy
  end)
  for i = 1, #list do
    local cx, cy = list[i].wx - cam_x, list[i].wy - cam_y
    if cx + char.x > 0 and cx - char.x < map_w and cy + (char.h - char.y) > 0 and cy - char.y < map_h then
      sprite(canvas, cx - char.x, cy - char.y, list[i].name, char.w, char.h)
    end
  end
end

combat.say = function()
  if not kProbe then return end
  console.print(string.format('[dungeon_o_clock] combat hp=%d enemies=%d', combat.hp, #combat.enemies))
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    console.print(string.format('[dungeon_o_clock] enemy %s %d,%d hp=%d alive=%d',
      e.variant, e.r, e.c, e.hp, e.alive and 1 or 0))
  end
end

combat.animate_player = function(action, frames, hold)
  walk.action = action
  local prev = current_box()
  clean_add(prev)
  for i = 0, frames - 1 do
    walk.frame = i
    local b = current_box()
    paint_partial(prev, b, kFastMode, true)
    prev = b
  end
  if not hold then
    walk.action = 'idle'
    walk.frame = 0
  end
  clean_add(prev)
end

combat.animate_enemy = function(e, action, frames, hold)
  e.action = action
  local prev = combat.enemy_box(e)
  clean_add(prev)
  for i = 0, frames - 1 do
    e.anim_frame = i
    local b = combat.enemy_box(e)
    paint_partial(prev, b, kFastMode, true)
    prev = b
  end
  if not hold then
    e.action = 'idle'
    e.anim_frame = 0
  end
  clean_add(prev)
end

combat.enemy_dir = function(e, tr, tc)
  local dr, dc = tr - e.r, tc - e.c
  if dc == 1 then return 'se' elseif dc == -1 then return 'nw' elseif dr == 1 then return 'sw' else return 'ne' end
end

combat.player_dir_to = function(tr, tc)
  local dr, dc = tr - player_r, tc - player_c
  if dc == 1 then return 'se' elseif dc == -1 then return 'nw' elseif dr == 1 then return 'sw' else return 'ne' end
end

combat.move_enemy = function(e, nr, nc)
  local old_idx = index_of(e.r, e.c)
  local from_x, from_y = e.draw_x, e.draw_y
  local to_x, to_y = cell_world(nr, nc)
  e.dir = combat.enemy_dir(e, nr, nc)
  e.action = 'walk'
  local prev = combat.enemy_box(e)
  clean_add(prev)
  for i = 1, 2 do
    local t = i / 2
    e.draw_x = math.floor(from_x + (to_x - from_x) * t + 0.5)
    e.draw_y = math.floor(from_y + (to_y - from_y) * t + 0.5)
    e.anim_frame = i - 1
    local b = combat.enemy_box(e)
    paint_partial(prev, b, kFastMode, true)
    prev = b
  end
  e.r, e.c = nr, nc
  e.draw_x, e.draw_y = to_x, to_y
  e.action = 'idle'
  e.anim_frame = 0
  combat.at[old_idx] = nil
  combat.at[index_of(nr, nc)] = e
  clean_add(combat.enemy_box(e))
end

combat.step_toward = function(e, tr, tc)
  local start, target = index_of(e.r, e.c), index_of(tr, tc)
  local parent, seen, queue = {}, { [start] = true }, { start }
  local head = 1
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  local room = room_at[start]
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    if at == target then break end
    local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
    for i = 1, 4 do
      local nr, nc = r + dirs[i][1], c + dirs[i][2]
      if is_floor(nr, nc) then
        local n = index_of(nr, nc)
        if not seen[n] and not blocked[n] and room_at[n] == room and
           (n == target or (combat.at[n] == nil and not protected_cells[n])) then
          seen[n] = true
          parent[n] = at
          queue[#queue + 1] = n
        end
      end
    end
  end
  if not seen[target] then return nil end
  local at = target
  while parent[at] ~= nil and parent[at] ~= start do at = parent[at] end
  if at == target or parent[at] ~= start then return nil end
  return (at - 1) // cols + 1, (at - 1) % cols + 1
end

combat.restart_after_death = function()
  combat.hp = combat.max_hp
  steps = 0
  generate(game_seed)
  player_r, player_c = entrance_r, entrance_c
  player_dir = 'se'
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  update_camera()
  map_serial = map_serial + 1
  hint = 'You fell. Try again.'
  save_game()
  update_texts()
  show_loading()
  show_map(kCleanMode)
  say_state()
end

combat.attack_enemy = function(e)
  if combat.busy or e == nil or not e.alive then return end
  combat.busy = true
  walk.clean = nil
  player_dir = combat.player_dir_to(e.r, e.c)
  combat.animate_player('attack', 3, false)
  e.dir = combat.enemy_dir(e, player_r, player_c)
  e.hp = e.hp - 1
  if e.hp <= 0 then
    e.alive = false
    e.skip_turn = false
    combat.at[index_of(e.r, e.c)] = nil
    combat.animate_enemy(e, 'death', 3, true)
  else
    e.skip_turn = true
    combat.animate_enemy(e, 'hit', 2, false)
  end
  clean_after_walk()
  combat.busy = false
  if kProbe then console.print(string.format('[dungeon_o_clock] attack %s %d,%d hp=%d',
    e.variant, e.r, e.c, e.hp)) end
  say_state()
  combat.enemy_turn()
end

combat.enemy_turn = function()
  if combat.busy then return end
  combat.busy = true
  walk.clean = nil
  local pidx = index_of(player_r, player_c)
  local proom = room_at[pidx]
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if combat.hp > 0 and e.alive and room_at[index_of(e.r, e.c)] == proom then
      if e.skip_turn then
        e.skip_turn = false
      else
        local eidx = index_of(e.r, e.c)
        local dr, dc = e.r - player_r, e.c - player_c
        if math.abs(dr) + math.abs(dc) == 1 and can_cross(pidx, eidx, dr, dc) then
          e.dir = combat.enemy_dir(e, player_r, player_c)
          combat.animate_enemy(e, 'attack', 3, false)
          local info = combat.types[e.variant]
          combat.hp = combat.hp - ((info ~= nil) and info.damage or 1)
          update_texts()
          player_dir = combat.player_dir_to(e.r, e.c)
          if combat.hp > 0 then
            combat.animate_player('hit', 2, false)
          else
            combat.animate_player('death', 3, true)
            if walk.clean ~= nil then clean_after_walk() end
            combat.busy = false
            combat.restart_after_death()
            return
          end
        else
          local dist = math.abs(dr) + math.abs(dc)
          if dist <= 6 then
            local nr, nc = combat.step_toward(e, player_r, player_c)
            if nr ~= nil then combat.move_enemy(e, nr, nc) end
          end
        end
      end
    end
  end
  if walk.clean ~= nil then clean_after_walk() end
  combat.busy = false
  if kProbe then console.print(string.format('[dungeon_o_clock] combat hp=%d', combat.hp)) end
end

-- ------------------------------------------------------------------ the app

local function boot()
  load_shape()
  local fresh = false
  if not load_game() then
    fresh_game(seed_arg)
    fresh = true
  end
  map_serial = map_serial + 1
  build_page()
  cache_prepare()
  sync_view()
  if fresh then save_game() end
  save_shape()
  ensure_base()
  if quiet_return then
    quiet_return = false
    ui.forget_damage()
    if kProbe then console.print('[dungeon_o_clock] quiet return: the page is composed and not presented') end
  else
    if map_canvas ~= nil then map_canvas:invalidate() end
    ui.present(kCleanMode)
    wait_for_ink()
  end
  say_layout()
end

function on_resize()
  if walk.moving then
    clear_walk()
    sync_draw_to_player()
  end
  build_page()
  cache_reset()
  sync_view()
  show_map(kCleanMode)
  say_layout()
end

function on_pause() save_game(); save_shape() end
function on_save() save_game(); save_shape() end
function on_close()
  save_game()
  save_shape()
end

boot()

while true do
  local gesture = touch.gesture()
  while gesture ~= nil do
    local kind_name = gesture.kind
    local gx, gy = gesture.x or 0, gesture.y or 0
    if kind_name == 'tap' and not walk.moving and not inside(gx, gy, kBackX, kBackY, kKey, kKey) then
      if fresh_touch then
        fresh_touch = false
        ui.present(kCleanMode)
        wait_for_ink()
      end
      tap_map(gx, gy)
    end
    gesture = touch.gesture()
  end

  if want_back then
    want_back = false
    app.exit()
  end

  update_walk(sys.time_ms())

  sys.delay(20):await()
end
