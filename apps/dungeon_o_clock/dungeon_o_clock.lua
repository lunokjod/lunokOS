if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end
local log = console.print
local fmt = string.format
local tag = '[dungeon_o_clock] '
local floor, max, min, abs = math.floor, math.max, math.min, math.abs
local kFile = { game = 'game.txt', levels = 'levels.txt', marker = 'save.commit',
                levels_next = 'levels.txt.next', game_next = 'game.txt.next',
                state_bytes = 1024, layout = 'v13', save_format = 'dungeon_o_clock 14' }
local kStepX, kStepY = 64, 32
local kBox = { left = -80, top = -140, right = 80, bottom = 130 }
local kPaper, kInk = 15, 0
local kMargin = 16
local kMini = { size = 224, radius = 64, gap = 8, room_w = 22, room_h = 14, button_w = 84, button_h = 84, mark = string.char(1), dirty = false, dialog = nil, ask_new = false, open_map = false, close_map = false, map_view = false, open_settings = false, close_settings = false, settings_view = false, start_new = false, dialog_closed = false, swallow = false, map_margin_x = 8, max_map_h = 600, hint_lines = 3 }
local kFastMode = 'du'
local kDefaultHint = 'Tap a tile to walk there.'
local kAnimFrameMs = 100
-- A step is one paint per third (kWalk), each at the ink of a du.
local kWalk = { step_ms = 375, paints = 3 }
local kRole = require('roles')
local tile_anchors = require('tile_anchors')
local sprites = require('sprites')
local rooms = require('room_gen')
local kDifficulty = require('difficulty')
local kItems = require('items')
local grid = require('grid')
local enemy_ai = require('enemy')
local script = require('script')
local architect = require('dungeon_gen')
local social = script.social
kMini.settings = require('settings')
local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
local kProbe = asked:find('probe', 1, true) ~= nil
local seed_arg = tonumber(asked:match('seed=(%d+)'))
local quiet_return = (app.args ~= nil) and (app.args.restore == true) and (app.args.quiet == true)
local cols, rows = 0, 0
local floor_at, blocked, room_at, protected_cells = {}, {}, {}, {}
local cell_rug, cell_wall_ne, cell_wall_nw, cell_wall_se, cell_wall_sw, cell_wallprop, cell_obj, cell_surf = {}, {}, {}, {}, {}, {}, {}, {}
local floor_cells, floor_count = {}, 0
local room_list = {}
local room_areas = {}
local entrance_r, entrance_c, entrance_idx, entrance_edge = nil, nil, nil, nil
local world = {}
local current_room = 1
local portals, portal_at = {}, {}
local levels = {}
local last_levels_text = nil
local rng_state = 1
local player_r, player_c = 1, 1
local player_dir = 'se'
local depth, steps, game_seed, cleared, kills = 1, 0, 1, 0, 0
local dungeon_seed, layer, ufloor = 1, 'surface', 0
local cleared_levels = {}
local walk = {
  frame = 0, draw_x = 0, draw_y = 0, moving = false, path = nil, index = 0,
  from_x = 0, from_y = 0, to_x = 0, to_y = 0, step_start = 0, paint = 0,
  shown_box = nil, clean = nil, action = 'idle', pending_attack = nil, pending_talk = nil,
}
local view_room = 0
local cam_x, cam_y = 0, 0
local map_serial, map_base_serial = 0, -1
local map_block, map_block_bytes = nil, 0
local cache = {
  thick = kMini.settings.thickness,
  version = 24, key_bytes = 2048, header = 16, magic = 'DNG1B001', limit = 12,
  blocks = {}, keys = {}, seen = {}, cams = {}, index = nil, sig = '', hits = 0, misses = 0,
  fresh = false, blit = nil, ground = false,
}
local char = {
  w = 240, h = 180, x = 120, y = 128, edge_x = 128, edge_y = 64, back = 1,
  feet = 6,
}
local combat = {
  enemies = {}, at = {}, item_at = {}, pickups = {}, pickup_at = {},
  hp = 6, max_hp = 6, hurt = 0, shown_hp = -1, heart = 36, heart_step = 42, busy = false,
  foe_radius = 88, foe_lift = 30,
}
local map_captured = false
local map_base_cam_x, map_base_cam_y = 0, 0
local map_base_w, map_base_h, map_base_room = 0, 0, 0
local shape_cuts = 0
local map_connected = false
local W, H = 540, 892
local l4 = 44
local map_x, map_y, map_w, map_h = 0, 0, 524, 334
local cache_reset
local loading_view = false
local hint = kDefaultHint
local fresh_touch = false
local state_block = nil
local widgets = {}
local map_canvas, minimap_canvas = nil, nil
local status_label, counters_label, hint_label, hearts_canvas = nil, nil, nil, nil
local failed = {}
-- Probe-only timings (docs/96).
local perf = {
  base_n = 0, base_ms = 0, base_spr = 0, capfail = 0, blockfail = 0,
  blit_n = 0, blit_b = 0, blit_ms = 0, combat_n = 0, combat_ms = 0,
  mini_n = 0, mini_ms = 0, save_n = 0, save_ms = 0, loading_n = 0, loading_ms = 0,
  show_n = 0, show_ms = 0, clean_n = 0, clean_ms = 0, present_n = 0, present_ms = 0,
  wait_n = 0, wait_ms = 0, step_n = 0, step_ms = 0, step_p = 0, turn_n = 0, turn_ms = 0,
  turn_p = 0,
}
perf.call = function(key, fn, ...)
  if not kProbe then return fn(...) end
  local t0 = sys.time_ms()
  local r = fn(...)
  perf[key .. '_n'] = (perf[key .. '_n'] or 0) + 1
  perf[key .. '_ms'] = (perf[key .. '_ms'] or 0) + sys.time_ms() - t0
  return r
end
local function p_add()
  if walk.step_p0 then perf.step_p = perf.step_p + perf.present_n - walk.step_p0; walk.step_p0 = nil end
end
sprites.setup(kMini.settings, failed, log, tag)
local function next_seed(value)
  return (value * 1664525 + 1013904223) % 4294967296
end
local function prev_seed(value)
  local delta = (value - 1013904223) % 4294967296
  local lo = (delta * 22725) % 4294967296
  local hi = ((delta * 65248) % 65536) * 65536
  return (lo + hi) % 4294967296
end
local function rnd(n)
  rng_state = next_seed(rng_state)
  return (rng_state // 65536) % n
end
local function pick(list)
  return list[rnd(#list) + 1]
end
local function the_state()
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kFile.state_bytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end
local function save_shape()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, kFile.layout .. '\npage=' .. (kMini.map_view and 'map' or (kMini.settings_view and 'settings' or 'game')) .. '\n')
  return true
end
local function load_shape()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kFile.state_bytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first = body:match('^([^\n]*)')
  if first ~= kFile.layout then return nil end
  local page = body:match('\npage=([a-z]+)') or 'game'
  if page ~= 'map' and page ~= 'settings' then page = 'game' end
  return { layout = kFile.layout, page = page }
end
local function index_of(row, col)
  return (row - 1) * cols + col
end
local function is_floor(row, col)
  if row < 1 or row > rows or col < 1 or col > cols then return false end
  return floor_at[index_of(row, col)] ~= nil
end
local function can_cross(from_idx, to_idx, dr, dc)
  return room_at[from_idx] == room_at[to_idx]
end
local function npc_ctx()
  local role = room_list[1] and kRole[room_list[1].role]
  return { index_of = index_of, is_floor = is_floor, cols = cols, rows = rows, room_at = room_at,
    floor_at = floor_at, blocked = blocked, protected_cells = protected_cells, portal_at = portal_at,
    protected_pass = role ~= nil and role.open == true, at = combat.at, hour = kMini.hour,
    cell_obj = cell_obj, cell_wallprop = cell_wallprop,
    player_r = player_r, player_c = player_c, enemies = combat.enemies, areas = room_areas,
    theme = room_list[1] and room_list[1].role or nil, combat = combat,
    seed = (room_list[1] ~= nil) and room_list[1].seed or 0, view_room = view_room, map_canvas = map_canvas }
end
local make_world = architect.make_world
local paths = { dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } } }
local connected_ctx = {}
local function path_exists()
  local role = room_list[1] and kRole[room_list[1].role]
  connected_ctx.floor_at, connected_ctx.blocked, connected_ctx.portal_at = floor_at, blocked, portal_at
  connected_ctx.portals, connected_ctx.floor_cells, connected_ctx.protected_cells =
    portals, floor_cells, protected_cells
  connected_ctx.entrance_idx, connected_ctx.cols, connected_ctx.rows = entrance_idx, cols, rows
  connected_ctx.open = role ~= nil and role.open == true
  return grid.connected(connected_ctx)
end
local function wall_variant(edge, row, col)
  return kRole.wall(room_list[1] and room_list[1].role or '', edge, row, col)
end
local function paint_path(from_idx, to_idx)
  grid.paint_path({
    floor_at = floor_at, blocked = blocked, protected_cells = protected_cells,
    is_floor = is_floor, index_of = index_of, cols = cols, rows = rows,
  }, from_idx, to_idx)
end
local function record_matches_plan(rec, pr, seed, room_id)
  return rec ~= nil and rec.seed == seed and rec.room == room_id and
         rec.w == pr.w and rec.h == pr.h and rec.theme == pr.role and
         rec.room_seed == pr.seed
end
local function build_room(room_id)
  combat.build_serial = (combat.build_serial or 0) + 1
  cache.cam_room = nil
  local pr = world.rooms[room_id]
  tile_anchors.zone = script.pack(pr.role, pr.zone, tile_anchors.has)
  if kProbe then log(fmt(tag .. 'pack room=%d theme=%s zone=%s', room_id, pr.role, tile_anchors.zone)) end
  local key = tostring(game_seed) .. ':' .. tostring(room_id)
  local rec = levels[key]
  if not record_matches_plan(rec, pr, game_seed, room_id) then rec = nil end
  if rec == nil then
    rec = { seed = game_seed, room = room_id, theme = pr.role, w = pr.w, h = pr.h,
            room_seed = pr.seed, enemies = nil }
    levels[key] = rec
  end
  current_room = room_id
  local rw, rh = rec.w, rec.h
  local doors = pr.doors or {}
  local ox = (doors.left ~= nil) and 1 or 0
  local oy = (doors.top ~= nil) and 1 or 0
  cols = rw + ox + ((doors.right ~= nil) and 1 or 0)
  rows = rh + oy + ((doors.bottom ~= nil) and 1 or 0)
  local count = cols * rows
  floor_at, blocked, room_at, protected_cells = {}, {}, {}, {}
  cell_rug, cell_wall_ne, cell_wall_nw, cell_wall_se, cell_wall_sw, cell_wallprop, cell_obj, cell_surf = {}, {}, {}, {}, {}, {}, {}, {}
  portals, portal_at = {}, {}
  combat.enemies, combat.at = {}, {}
  combat.pickups, combat.pickup_at = {}, {}
  floor_cells, floor_count = {}, 0
  room_areas = {}
  for i = 1, count do blocked[i] = true end
  local theme = kRole[rec.theme] and rec.theme or 'forest'
  rec.theme = theme
  local role = kRole[theme]
  room_list = {}
  local room = { id = 1, plan_id = room_id, role = theme, x = ox + 1, y = oy + 1, w = rw, h = rh,
                 seed = rec.room_seed }
  room.cx = room.x + (room.w - 1) // 2
  room.cy = room.y + (room.h - 1) // 2
  room_list[1] = room
  local function set_floor(r, c)
    local idx = index_of(r, c)
    if floor_at[idx] == nil then
      blocked[idx] = false
      room_at[idx] = 1
      local name = role.floor
      if role.floors ~= nil then
        name = role.floors[((idx * 2654435761) % #role.floors) + 1]
      end
      floor_at[idx] = name
      floor_cells[#floor_cells + 1] = idx
      floor_count = floor_count + 1
    end
    return idx
  end
  for r = 1, rh do
    for c = 1, rw do set_floor(oy + r, ox + c) end
  end
  if not role.open then
    for r = 1, rh do
      for c = 1, rw do
        local mr, mc = oy + r, ox + c
        local idx = index_of(mr, mc)
        local miss_ne = (r == 1)
        local miss_nw = (c == 1)
        local w_ne, w_nw = nil, nil
        if miss_ne then w_ne = wall_variant('ne', mr, mc) end
        if miss_nw then w_nw = wall_variant('nw', mr, mc) end
        if miss_ne and miss_nw then w_ne, w_nw = 'wall_corner', nil end
        cell_wall_ne[idx], cell_wall_nw[idx] = w_ne, w_nw
      end
    end
  end
  rng_state = next_seed(rec.room_seed)
  for i = 1, #pr.door_list do
    local d = pr.door_list[i]
    local target = world.rooms[d.to_room]
    local target_role = (target ~= nil) and target.role or ''
    local pr_r, pr_c, fr, fc, wr, wc
    if d.side == 'top' then
      pr_r, pr_c = oy, ox + d.c
      fr, fc = oy + 1, ox + d.c
      wr, wc = fr, fc
    elseif d.side == 'left' then
      pr_r, pr_c = oy + d.r, ox
      fr, fc = oy + d.r, ox + 1
      wr, wc = fr, fc
    else
      pr_r, pr_c = oy + d.r, ox + d.c
      fr, fc = oy + d.fr, ox + d.fc
      wr, wc = pr_r, pr_c
    end
    local idx = set_floor(pr_r, pr_c)
    local fidx = index_of(fr, fc)
    local widx = index_of(wr, wc)
    protected_cells[idx], protected_cells[fidx], protected_cells[widx] = true, true, true
    local edge = d.edge
    local name
    if role.open then
      local open_side = (target_role == 'castle' or target_role == 'forest' or
                         target_role == 'garden' or target_role == 'forest_deep')
      name = (open_side and 'wood_gate_' or 'arch_') .. edge
    else
      name = (d.variant == 'arch') and ('arch_' .. edge) or ('door_open_' .. edge)
    end
    if edge == 'ne' then
      cell_wall_ne[widx] = name
      if d.side == 'bottom' then cell_wall_nw[widx] = nil end
    else
      cell_wall_nw[widx] = name
      if d.side == 'right' then cell_wall_ne[widx] = nil end
    end
    local p = { kind = 'door', idx = idx, r = pr_r, c = pr_c, foot_idx = fidx,
                foot_r = fr, foot_c = fc, to_room = d.to_room, side = d.side }
    portals[#portals + 1] = p
    portal_at[p.idx] = p
  end
  local landing = rooms.portal_landing(portals, index_of, cols, rows)
  local function place_stairs(kind, sprite, arch, area)
    local cands = {}
    local function inside(r, c)
      if area == nil then return true end
      return r >= area.r0 and r <= area.r1 and c >= area.c0 and c <= area.c1
    end
    local function add(r, c)
      if not inside(r, c) or not inside(r + 1, c) then return end
      local idx = index_of(r, c)
      local fidx = index_of(r + 1, c)
      if floor_at[idx] ~= nil and floor_at[fidx] ~= nil and not blocked[idx] and not blocked[fidx] and
         not protected_cells[idx] and not protected_cells[fidx] and portal_at[idx] == nil and
         portal_at[fidx] == nil and not landing[idx] and not landing[fidx] then
        cands[#cands + 1] = { idx = idx, r = r, c = c, fidx = fidx, fr = r + 1, fc = c }
      end
    end
    if area ~= nil then
      for c = area.c0 + 1, area.c1 do add(area.r0, c) end
      if #cands == 0 then
        for c = area.c0, area.c1 do add(area.r0, c) end
      end
      if #cands == 0 then
        for r = area.r0, area.r1 - 1 do
          for c = area.c0, area.c1 do add(r, c) end
        end
      end
    else
      for c = 2, rw do add(oy + 1, ox + c) end
      if #cands == 0 then
        for c = 1, rw do add(oy + 1, ox + c) end
      end
      if #cands == 0 then
        for r = oy + 1, oy + rh - 1 do
          for c = ox + 1, ox + rw do add(r, c) end
        end
      end
    end
    if #cands == 0 then
      local dirs = { { 1, 0 }, { 0, 1 }, { 0, -1 }, { -1, 0 } }
      local r0 = (area ~= nil) and area.r0 or (oy + 1)
      local r1 = (area ~= nil) and area.r1 or (oy + rh)
      local c0 = (area ~= nil) and area.c0 or (ox + 1)
      local c1 = (area ~= nil) and area.c1 or (ox + rw)
      for r = r0, r1 do
        for c = c0, c1 do
          local idx = index_of(r, c)
          if floor_at[idx] ~= nil and not blocked[idx] and not protected_cells[idx] and
             portal_at[idx] == nil and not landing[idx] then
            for d = 1, #dirs do
              local fr, fc = r + dirs[d][1], c + dirs[d][2]
              if inside(fr, fc) then
                local fidx = index_of(fr, fc)
                if floor_at[fidx] ~= nil and not blocked[fidx] and not protected_cells[fidx] and
                   portal_at[fidx] == nil and not landing[fidx] then
                  cands[#cands + 1] = { idx = idx, r = r, c = c, fidx = fidx, fr = fr, fc = fc }
                  break
                end
              end
            end
          end
          if #cands > 0 then break end
        end
        if #cands > 0 then break end
      end
    end
    if #cands == 0 then
      local r0 = (area ~= nil) and area.r0 or (oy + 1)
      local c0 = (area ~= nil) and area.c0 or (ox + 1)
      cands[1] = { idx = index_of(r0, c0), r = r0, c = c0,
                   fidx = index_of(r0 + 1, c0), fr = r0 + 1, fc = c0 }
    end
    local s = cands[rnd(#cands) + 1]
    protected_cells[s.idx], protected_cells[s.fidx] = true, true
    if arch and not role.open then cell_wall_ne[s.idx] = 'arch_ne' end
    cell_obj[s.idx] = sprite
    local p = { kind = kind, idx = s.idx, r = s.r, c = s.c, foot_idx = s.fidx,
                foot_r = s.fr, foot_c = s.fc }
    portals[#portals + 1] = p
    portal_at[p.idx] = p
    local stair = { kind = kind, u = (s.c - ox - 0.5) / rw, v = (s.r - oy - 0.5) / rh }
    pr.stair = stair
    rec.stair = stair
    return p
  end
  entrance_r, entrance_c, entrance_idx, entrance_edge = nil, nil, nil, nil
  local inner = { r0 = oy + 2, c0 = ox + 2, r1 = oy + rh - 1, c1 = ox + rw - 1 }
  if rec.theme == 'forest' then
    entrance_r, entrance_c, entrance_edge = oy + 1, ox + 2 + rnd(max(1, rw - 3)), 'ne'
    entrance_idx = index_of(entrance_r, entrance_c)
    protected_cells[entrance_idx] = true
    local road_r, road_c = room.cy, room.cx
    local road_idx = index_of(road_r, road_c)
    protected_cells[road_idx] = true
    room_areas.crossroads = { road_r, road_c }
    paint_path(entrance_idx, road_idx)
    for i = 1, #portals do
      if portals[i].kind == 'door' then paint_path(road_idx, portals[i].foot_idx) end
    end
  end
  if pr.stair_kind == 'up' then
    place_stairs('up', 'stairs_up', false, inner)
  elseif pr.stair_kind == 'down' then
    place_stairs('down', 'stairs_down', false, inner)
  elseif rec.theme == 'castle' then
    place_stairs('up', 'stairs_up', false, inner)
  elseif rec.theme == 'catacombs' then
    place_stairs('down', 'stairs_down', false, inner)
  end
  if role.open and rec.theme ~= 'forest' then
    local feet = {}
    for i = 1, #portals do
      if portals[i].kind == 'door' then feet[#feet + 1] = portals[i].foot_idx end
    end
    if #feet >= 2 then paint_path(feet[1], feet[2]) end
  end
  shape_cuts = 0
  for i = 1, #room_list do
    local room = room_list[i]
    shape_cuts = shape_cuts + (rooms.decorate({
      room = room, rec = rec, role = kRole[room.role], portals = portals,
      floor_at = floor_at, blocked = blocked, protected_cells = protected_cells, room_at = room_at,
      portal_at = portal_at, floor_cells = floor_cells,
      cell_obj = cell_obj, cell_surf = cell_surf, cell_rug = cell_rug,
      cell_wall_ne = cell_wall_ne, cell_wall_nw = cell_wall_nw,
      cell_wall_se = cell_wall_se, cell_wall_sw = cell_wall_sw, cell_wallprop = cell_wallprop,
      rows = rows, cols = cols,
      index_of = index_of, path_exists = path_exists,
      surface_lift = 44, altar_lift = 46, rnd = rnd, pick = pick,
      areas = room_areas, difficulty = kDifficulty.current(),
    }) or 0)
  end
  floor_count = #floor_cells
  local function route_search(ignore_props)
    local start = entrance_idx
    if start == nil or floor_at[start] == nil or blocked[start] or portal_at[start] ~= nil then
      start = nil
      for i = 1, #portals do
        local f = portals[i].foot_idx
        if floor_at[f] ~= nil and not blocked[f] then start = f; break end
      end
      if start == nil then
        for i = 1, #floor_cells do
          local idx = floor_cells[i]
          if floor_at[idx] ~= nil and not blocked[idx] and portal_at[idx] == nil then
            start = idx; break
          end
        end
      end
    end
    if start == nil then return nil end
    local seen, parent, queue, head = { [start] = true }, {}, { start }, 1
    local dirs = paths.dirs
    while head <= #queue do
      local at = queue[head]
      head = head + 1
      local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
      for i = 1, 4 do
        local nr, nc = r + dirs[i][1], c + dirs[i][2]
        if is_floor(nr, nc) then
          local n = index_of(nr, nc)
          if not seen[n] and portal_at[n] == nil then
            local ok = not blocked[n]
            if not ok and ignore_props then
              ok = cell_obj[n] ~= nil and not protected_cells[n]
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
    return start, seen, parent
  end
  local function clear_prop(idx)
    local barred_ne = cell_wall_ne[idx] == 'door_barred_ne'
    local barred_nw = cell_wall_nw[idx] == 'door_barred_nw'
    blocked[idx] = false
    cell_obj[idx] = nil
    cell_surf[idx] = nil
    if barred_ne then cell_wall_ne[idx] = nil end
    if barred_nw then cell_wall_nw[idx] = nil end
    if barred_ne or barred_nw then floor_at[idx] = role.floor end
  end
  local function verify_route()
    local targets = {}
    if entrance_idx ~= nil then targets[#targets + 1] = entrance_idx end
    for i = 1, #portals do targets[#targets + 1] = portals[i].foot_idx end
    local start, seen = route_search(false)
    if start == nil then return false end
    local missing = {}
    for i = 1, #targets do
      if not seen[targets[i]] then missing[#missing + 1] = targets[i] end
    end
    if #missing > 0 then
      local _, loose, lparent = route_search(true)
      for i = 1, #missing do
        local target = missing[i]
        if not loose[target] then return false end
        local at = target
        while at ~= nil and at ~= start do
          if blocked[at] and cell_obj[at] ~= nil and not protected_cells[at] then
            clear_prop(at)
          end
          at = lparent[at]
        end
      end
    end
    return path_exists()
  end
  map_connected = verify_route()
  if not map_connected then
    for i = 1, #floor_cells do
      local idx = floor_cells[i]
      if blocked[idx] and cell_obj[idx] ~= nil and not protected_cells[idx] then
        clear_prop(idx)
      end
    end
    map_connected = path_exists()
  end
  local populate_ctx = {
    rec = rec, theme = rec.theme, seed = rec.room_seed, zone = tile_anchors.zone,
    under = pr.under == true, areas = room_areas,
    oy = oy, ox = ox, rw = rw, rh = rh,
    index_of = index_of, floor_at = floor_at, blocked = blocked, room_at = room_at,
    protected_cells = protected_cells, portal_at = portal_at, cell_obj = cell_obj,
    combat = combat, path_exists = path_exists, rnd = rnd,
    stepx = kStepX, stepy = kStepY, difficulty = kDifficulty.current(),
  }
  script.populate(populate_ctx)
  local function place_heart(r, c)
    local idx = index_of(r, c)
    if floor_at[idx] == nil or blocked[idx] or protected_cells[idx] or portal_at[idx] ~= nil or
       combat.at[idx] ~= nil or combat.pickup_at[idx] ~= nil or cell_obj[idx] ~= nil then return false end
    local p = { r = r, c = c, idx = idx }
    combat.pickups[#combat.pickups + 1] = p
    combat.pickup_at[idx] = p
    return true
  end
  if rec.hearts ~= nil then
    for i = 1, #rec.hearts do
      local r, c = tonumber(rec.hearts[i].r), tonumber(rec.hearts[i].c)
      if r ~= nil and c ~= nil and r >= oy + 1 and r <= oy + rh and c >= ox + 1 and c <= ox + rw then
        place_heart(r, c)
      end
    end
  else
    local want
    if rec.theme == 'castle' or rec.theme == 'catacombs' then
      want = 4 + rnd(2)
    elseif rec.theme == 'corridor' then
      want = 1 + rnd(2)
    else
      want = 2 + rnd(2)
    end
    want = kDifficulty.hearts(want)
    local cells = {}
    for r = oy + 1, oy + rh do
      for c = ox + 1, ox + rw do
        local idx = index_of(r, c)
        if floor_at[idx] ~= nil and not protected_cells[idx] and not blocked[idx] and
           portal_at[idx] == nil and combat.at[idx] == nil and cell_obj[idx] == nil then
          cells[#cells + 1] = { r = r, c = c }
        end
      end
    end
    for _ = 1, want * 6 do
      if want <= 0 or #cells == 0 then break end
      local cell = table.remove(cells, rnd(#cells) + 1)
      if place_heart(cell.r, cell.c) then want = want - 1 end
    end
  end
  rec.hearts = {}
  for i = 1, #combat.pickups do rec.hearts[i] = { r = combat.pickups[i].r, c = combat.pickups[i].c } end
  script.spawn_npcs(populate_ctx)
  script.hour(npc_ctx(), kMini.hour)
  map_connected = path_exists()
end
local function snapshot_current_level()
  if world.rooms == nil or current_room == nil then return end
  local room = room_list[1]
  if room == nil then return end
  local key = tostring(game_seed) .. ':' .. tostring(current_room)
  local rec = levels[key]
  if rec == nil then rec = {}; levels[key] = rec end
  rec.seed = game_seed
  rec.room = current_room
  rec.theme = room.role
  rec.w = room.w
  rec.h = room.h
  rec.room_seed = room.seed
  local es = {}
  for i = 1, #combat.enemies do es[#es + 1] = enemy_ai.record(combat.enemies[i]) end
  rec.enemies = es
  local hs = {}
  for i = 1, #combat.pickups do hs[#hs + 1] = { r = combat.pickups[i].r, c = combat.pickups[i].c } end
  rec.hearts = hs
end
local function room_of_player()
  return room_at[index_of(player_r, player_c)] or 1
end
local function centre_axis(at, view, lo, hi, cam, edge, step, turn)
  if hi - lo < step then return floor((lo + hi) / 2), false end
  if cam == nil or cam < lo or cam > hi then return max(lo, min(hi, floor(at - view / 2))), false end
  if edge * 2 >= view then edge = view // 4 end
  local near, far, screen = edge, view - edge, at - cam
  local band = far - near
  if screen >= near and screen <= far and (not turn or (screen - near > band / 2 and far - screen > band / 2)) then
    return cam, false
  end
  local place = min(edge + char.back * step, view // 2)
  local want = (screen - near <= far - screen) and (at - (view - place)) or (at - place)
  local turned = max(lo, min(hi, floor(want)))
  return turned, turned ~= cam
end
-- Camera of a cell; a step knows if the map moves.
cache.cam_for = function(r, c)
  local min_x, max_x, min_y, max_y = nil, nil, nil, nil
  for rr = 1, rows do
    for cc = 1, cols do
      local idx = index_of(rr, cc)
      if room_at[idx] == view_room then
        local wx, wy = (cc - rr) * kStepX, (cc + rr - 2) * kStepY
        if min_x == nil or wx < min_x then min_x = wx end
        if max_x == nil or wx > max_x then max_x = wx end
        if min_y == nil or wy < min_y then min_y = wy end
        if max_y == nil or wy > max_y then max_y = wy end
      end
    end
  end
  if min_x == nil then return nil, nil end
  local keep = cache.cam_room == view_room
  local lox, hix = min_x + kBox.left, max_x + kBox.right - map_w
  local loy, hiy = min_y + kBox.top, max_y + kBox.bottom - map_h
  local at_x, at_y = (c - r) * kStepX, (c + r - 2) * kStepY + char.h // 2 - char.y
  local camx, camy = keep and cam_x or nil, keep and cam_y or nil
  local cx, tx = centre_axis(at_x, map_w, lox, hix, camx, char.edge_x, kStepX, false)
  local cy, ty = centre_axis(at_y, map_h, loy, hiy, camy, char.edge_y, kStepY, false)
  if keep and tx ~= ty then
    if tx then
      cy = centre_axis(at_y, map_h, loy, hiy, camy, char.edge_y, kStepY, true)
    else
      cx = centre_axis(at_x, map_w, lox, hix, camx, char.edge_x, kStepX, true)
    end
  end
  return cx, cy
end
local function update_camera()
  local cx, cy = cache.cam_for(player_r, player_c)
  if cx == nil then cam_x, cam_y = 0, 0; return end
  if kProbe and cache.cam_room == view_room and (cx ~= cam_x or cy ~= cam_y) then
    log(fmt(tag .. 'camera steps=%d r=%d c=%d cam=%d,%d', steps, player_r, player_c, cx, cy))
  end
  cam_x, cam_y = cx, cy
  cache.cam_room = view_room
end
local function sync_view()
  view_room = room_of_player()
  update_camera()
end
local function recover_save()
  if fs.data() == nil then return true end
  local marker = fs.data(kFile.marker)
  local levels_next, game_next = fs.data(kFile.levels_next), fs.data(kFile.game_next)
  if fs.stat(marker) ~= nil then
    local ok = true
    if fs.stat(levels_next) ~= nil and not fs.rename(levels_next, fs.data(kFile.levels)) then ok = false end
    if fs.stat(game_next) ~= nil and not fs.rename(game_next, fs.data(kFile.game)) then ok = false end
    if not ok then return false end
    fs.remove(marker)
  else
    fs.remove(levels_next)
    fs.remove(game_next)
  end
  fs.remove(fs.data(kFile.levels_next .. '.tmp'))
  fs.remove(fs.data(kFile.game_next .. '.tmp'))
  fs.remove(fs.data(kFile.marker .. '.tmp'))
  return true
end
local function load_levels()
  levels = {}
  last_levels_text = nil
  local text = fs.read(fs.data(kFile.levels))
  if type(text) ~= 'string' then return end
  local first = true
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do
    if line ~= '' then
      if first then
        first = false
        if line ~= 'dungeon_o_clock_levels 11' then return end
      else
        local fields = {}
        for field in (line .. '|'):gmatch('([^|]*)|') do fields[#fields + 1] = field end
        local seed, room = tonumber(fields[1]), tonumber(fields[2])
        local w, h, room_seed = tonumber(fields[4]), tonumber(fields[5]), tonumber(fields[6])
        if seed ~= nil and room ~= nil and fields[3] ~= nil and w ~= nil and h ~= nil and room_seed ~= nil then
          local shape, stair = fields[9], nil
          if type(shape) == 'string' then
            local base_shape, skind, su, sv = shape:match('^(.-);s([a-z]+),([%d%.]+),([%d%.]+)$')
            if base_shape ~= nil then
              shape = base_shape
              stair = { kind = skind, u = tonumber(su) or 0.5, v = tonumber(sv) or 0.5 }
            end
          end
          local rec = { seed = seed, room = room, theme = fields[3], w = w, h = h,
                        room_seed = room_seed, shape = shape, stair = stair, enemies = {}, hearts = {} }
          for item in tostring(fields[7] or ''):gmatch('[^;]+') do
            enemy_ai.unpack(item, rec.enemies)
          end
          for item in tostring(fields[8] or ''):gmatch('[^;]+') do
            local r, c = item:match('^(%d+),(%d+)$')
            if r ~= nil then rec.hearts[#rec.hearts + 1] = { r = tonumber(r), c = tonumber(c) } end
          end
          levels[tostring(seed) .. ':' .. tostring(room)] = rec
        end
      end
    end
  end
  last_levels_text = text
end
local function levels_text()
  snapshot_current_level()
  local list = {}
  for _, rec in pairs(levels) do list[#list + 1] = rec end
  table.sort(list, function(a, b)
    if a.seed == b.seed then return a.room < b.room end
    return a.seed < b.seed
  end)
  local lines = { 'dungeon_o_clock_levels 11' }
  for i = 1, #list do
    local rec = list[i]
    local pack, pack_hearts = {}, {}
    local enemies = rec.enemies or {}
    for j = 1, #enemies do pack[#pack + 1] = enemy_ai.pack(enemies[j]) end
    local hearts = rec.hearts or {}
    for j = 1, #hearts do pack_hearts[#pack_hearts + 1] = fmt('%d,%d', hearts[j].r, hearts[j].c) end
    local shape = rec.shape or ''
    if rec.stair ~= nil then
      shape = fmt('%s;s%s,%.3f,%.3f', shape, rec.stair.kind,
                            rec.stair.u or 0.5, rec.stair.v or 0.5)
    end
    lines[#lines + 1] = fmt('%d|%d|%s|%d|%d|%d|%s|%s|%s', rec.seed, rec.room, rec.theme,
                                      rec.w, rec.h, rec.room_seed, table.concat(pack, ';'),
                                      table.concat(pack_hearts, ';'), shape)
  end
  return table.concat(lines, '\n') .. '\n'
end
local function save_game()
  if not recover_save() then return false end
  local done = {}
  for seed in pairs(cleared_levels) do done[#done + 1] = tostring(seed) end
  table.sort(done, function(a, b) return tonumber(a) < tonumber(b) end)
  local body = table.concat({
    kFile.save_format,
    'depth=' .. tostring(depth),
    'steps=' .. tostring(steps),
    'seed=' .. tostring(dungeon_seed),
    'room=' .. tostring(current_room),
    'player=' .. tostring(player_r) .. ',' .. tostring(player_c),
    'size=' .. tostring(cols) .. 'x' .. tostring(rows),
    'hp=' .. tostring(combat.hp),
    'hurt=' .. tostring(combat.hurt),
    'cleared=' .. tostring(cleared),
    'kills=' .. tostring(kills),
    'day_at=' .. tostring(kMini.day_at or 0),
    'layer=' .. layer,
    'ufloor=' .. tostring(ufloor),
    'cleared_seeds=' .. table.concat(done, ','),
    kDifficulty.save_line(),
    kItems.save_line(),
  }, '\n') .. '\n'
  local next_levels = levels_text()
  local staged_levels = false
  if next_levels ~= last_levels_text then
    local wrote, why = fs.write(fs.data(kFile.levels_next), next_levels)
    if wrote == nil then
      local said = (type(why) == 'table') and (why.code or why.message) or why
      log(tag .. 'the levels were not saved: ' .. tostring(said))
      return false
    end
    staged_levels = true
  end
  local wrote, why = fs.write(fs.data(kFile.game_next), body)
  if wrote == nil then
    if staged_levels then fs.remove(fs.data(kFile.levels_next)) end
    local said = (type(why) == 'table') and (why.code or why.message) or why
    log(tag .. 'the game was not saved: ' .. tostring(said))
    return false
  end
  local marked, mark_why = fs.write(fs.data(kFile.marker), '1\n')
  if marked == nil then
    if staged_levels then fs.remove(fs.data(kFile.levels_next)) end
    fs.remove(fs.data(kFile.game_next))
    local said = (type(mark_why) == 'table') and (mark_why.code or mark_why.message) or mark_why
    log(tag .. 'the save marker was not written: ' .. tostring(said))
    return false
  end
  local ok = true
  if staged_levels and not fs.rename(fs.data(kFile.levels_next), fs.data(kFile.levels)) then ok = false end
  if not fs.rename(fs.data(kFile.game_next), fs.data(kFile.game)) then ok = false end
  if not ok then
    log(tag .. 'the save could not be committed')
    return false
  end
  fs.remove(fs.data(kFile.marker))
  if staged_levels then last_levels_text = next_levels end
  return true
end
local function cell_world(row, col)
  return (col - row) * kStepX, (col + row - 2) * kStepY
end
local function sync_draw_to_player()
  walk.draw_x, walk.draw_y = cell_world(player_r, player_c)
  walk.shown_box = nil
end
local function clear_walk()
  walk.moving = false
  walk.path = nil
  walk.index = 0
  walk.frame = 0
  walk.action = 'idle'
  walk.pending_attack = nil
  walk.pending_talk = nil
  walk.shown_box = nil
end
local function load_game()
  local text = fs.read(fs.data(kFile.game))
  if type(text) ~= 'string' then return false end
  local lines = {}
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do lines[#lines + 1] = line end
  if lines[1] ~= kFile.save_format then return false end
  local v = {}
  for i = 2, #lines do
    local key, value = lines[i]:match('^([%a_]+)=(.*)$')
    if key ~= nil then v[key] = value end
  end
  local d, st, sd = tonumber(v.depth), tonumber(v.steps), tonumber(v.seed)
  local room = tonumber(v.room)
  if d == nil or st == nil or st < 0 or sd == nil or sd < 0 or room == nil then return false end
  local cl, kl = tonumber(v.cleared) or 0, tonumber(v.kills) or 0
  if cl < 0 or kl < 0 then return false end
  local pr, pc = tostring(v.player or ''):match('^(%d+),(%d+)$')
  pr, pc = tonumber(pr), tonumber(pc)
  if pr == nil or pc == nil or pr < 1 or pc < 1 then return false end
  local sc, sr = tostring(v.size or ''):match('^(%d+)x(%d+)$')
  sc, sr = tonumber(sc), tonumber(sr)
  local lay = (v.layer == 'under') and 'under' or 'surface'
  local uf = tonumber(v.ufloor) or 0
  if lay == 'under' then
    if uf < 1 or uf > architect.catacomb_floors then return false end
  else
    uf = 0
  end
  local wseed = (lay == 'under') and architect.under_seed(sd, uf) or sd
  kDifficulty.load_save(v)
  kItems.load_save(v)
  local candidate = (lay == 'under') and architect.make_catacombs(wseed) or make_world(sd)
  if candidate.rooms[room] == nil then return false end
  local pr_room = candidate.rooms[room]
  local rec = levels[tostring(wseed) .. ':' .. tostring(room)]
  if not record_matches_plan(rec, pr_room, wseed, room) then return false end
  local doors = pr_room.doors or {}
  local cols_new = pr_room.w + ((doors.left ~= nil) and 1 or 0) + ((doors.right ~= nil) and 1 or 0)
  local rows_new = pr_room.h + ((doors.top ~= nil) and 1 or 0) + ((doors.bottom ~= nil) and 1 or 0)
  if sc == nil or sr == nil then return false end
  if sc ~= cols_new or sr ~= rows_new then return false end
  if pr > rows_new or pc > cols_new then return false end
  depth, steps, game_seed, cleared, kills = d, st, wseed, cl, kl
  dungeon_seed, layer, ufloor = sd, lay, uf
  kMini.day_at = tonumber(v.day_at) or 0
  cleared_levels = {}
  for seed in tostring(v.cleared_seeds or ''):gmatch('%d+') do cleared_levels[tonumber(seed)] = true end
  world = candidate
  current_room = room
  build_room(current_room)
  local pidx = index_of(pr, pc)
  if floor_at[pidx] == nil or blocked[pidx] or portal_at[pidx] ~= nil or combat.at[pidx] ~= nil then
    return false
  end
  player_r, player_c = pr, pc
  player_dir = 'se'
  local hp = tonumber(v.hp)
  if hp == nil or hp < 1 then hp = combat.max_hp end
  if hp > combat.max_hp then hp = combat.max_hp end
  combat.hp = hp
  local hurt = tonumber(v.hurt) or 0
  if hurt < 0 or hurt >= 2 then hurt = 0 end
  combat.hurt = hurt
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  return true
end
local function fresh_game(start_seed)
  local function drop_game_state()
    world, levels = {}, {}
    room_list, room_areas = {}, {}
    floor_at, blocked, room_at, protected_cells = {}, {}, {}, {}
    cell_rug, cell_wall_ne, cell_wall_nw, cell_wall_se, cell_wall_sw, cell_wallprop, cell_obj, cell_surf =
      {}, {}, {}, {}, {}, {}, {}, {}
    floor_cells, floor_count = {}, 0
    portals, portal_at = {}, {}
    combat.enemies, combat.at = {}, {}
    combat.pickups, combat.pickup_at = {}, {}
    combat.queue, combat.active, combat.busy = {}, nil, false
    combat.static_cache = { build = -1, room = -1, list = {} }
    walk.path = nil
  end
  local room_arg = kProbe and tonumber(asked:match('room=(%d+)')) or nil
  depth, steps, cleared, kills = 1, 0, 0, 0
  kMini.day_at = 0
  cleared_levels = {}
  drop_game_state()
  last_levels_text = nil
  game_seed = start_seed
  if game_seed == nil then
    game_seed = (sys.time_ms() * 2654435761 + 40503) % 4294967296
  end
  if game_seed < 0 then game_seed = -game_seed end
  if game_seed == 0 then game_seed = 1 end
  dungeon_seed, layer, ufloor = game_seed, 'surface', 0
  if sys ~= nil and sys.gc ~= nil then sys.gc('full') end
  kDifficulty.new_run()
  kItems.new_run()
  world = make_world(game_seed)
  current_room = (kProbe and room_arg ~= nil and world.rooms[room_arg] ~= nil) and room_arg or world.start
  build_room(current_room)
  if kProbe and room_arg ~= nil then
    player_r, player_c = room_list[1].cx, room_list[1].cy
    for i = 1, #floor_cells do
      local idx = floor_cells[i]
      if floor_at[idx] ~= nil and not blocked[idx] and portal_at[idx] == nil and
         combat.at[idx] == nil then
        player_r, player_c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
        break
      end
    end
  else
    player_r, player_c = entrance_r or room_list[1].cx, entrance_c or room_list[1].cy
  end
  player_dir = 'se'
  combat.hp = combat.max_hp
  combat.hurt = 0
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  hint = 'Follow the path to the crossroads.'
end
local function show_loading()
  if map_canvas == nil then return end
  local t0 = kProbe and sys.time_ms() or nil
  loading_view = true
  cache.blit = nil
  map_canvas:invalidate()
  perf.call('present', ui.present, kFastMode)
  if kProbe then
    perf.loading_n = perf.loading_n + 1
    perf.loading_ms = perf.loading_ms + sys.time_ms() - t0
    log(tag .. 'loading')
  end
end
local function enter_room(room_id, from_room, message, from_dir)
  snapshot_current_level()
  current_room = room_id
  if not cache.view_cached(room_id) then show_loading() end
  build_room(room_id)
  local arrive_r, arrive_c, arrive_dir = room_list[1].cx, room_list[1].cy, from_dir or 'se'
  for i = 1, #portals do
    local p = portals[i]
    if p.kind == 'door' and p.to_room == from_room then
      arrive_r, arrive_c = p.foot_r, p.foot_c
      break
    end
  end
  cache_reset()
  steps = 0
  player_r, player_c, player_dir = arrive_r, arrive_c, arrive_dir
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  update_camera()
  map_serial = map_serial + 1
  hint = message
end
local function enter_world(w, wseed, room_id, message, stair_kind)
  world, game_seed, steps = w, wseed, 0
  show_loading()
  current_room = room_id
  build_room(current_room)
  cache_reset()
  player_r, player_c, player_dir = entrance_r or room_list[1].cx, entrance_c or room_list[1].cy, 'se'
  for i = 1, #portals do
    local q = portals[i]
    if q.kind == stair_kind then
      player_r, player_c = q.foot_r, q.foot_c
      player_dir = enemy_ai.dir_to(q.r, q.c, q.foot_r, q.foot_c)
      break
    end
  end
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  update_camera()
  map_serial = map_serial + 1
  hint = message
end
local function travel(delta, message)
  snapshot_current_level()
  if delta > 0 and not cleared_levels[dungeon_seed] then
    cleared_levels[dungeon_seed] = true
    cleared = cleared + 1
  end
  depth = depth + delta
  steps = 0
  kills = 0
  dungeon_seed = (delta > 0) and next_seed(dungeon_seed) or prev_seed(dungeon_seed)
  layer, ufloor = 'surface', 0
  game_seed = dungeon_seed
  local w = make_world(game_seed)
  enter_world(w, game_seed, (delta > 0) and w.start or w.exit, message,
              (delta > 0) and 'up' or 'down')
end
local function under_enter(floor, pick, message, kind)
  local wseed = architect.under_seed(dungeon_seed, floor)
  local w = architect.make_catacombs(wseed)
  enter_world(w, wseed, w[pick], message, kind)
end
local function enter_catacombs(message)
  snapshot_current_level()
  layer, ufloor = 'under', 1
  under_enter(1, 'start', message, 'up')
end
local function catacombs_up()
  snapshot_current_level()
  if ufloor > 1 then
    ufloor = ufloor - 1
    under_enter(ufloor, 'exit', 'You climb to the floor above.', 'down')
  else
    layer, ufloor = 'surface', 0
    game_seed = dungeon_seed
    local w = make_world(game_seed)
    enter_world(w, game_seed, w.exit, 'You climb back to the surface.', 'down')
  end
end
local function catacombs_down(message)
  snapshot_current_level()
  if ufloor >= architect.catacomb_floors then
    travel(1, 'A new dungeon opens.')
  else
    ufloor = ufloor + 1
    under_enter(ufloor, 'start', message, 'up')
  end
end
local function tile_box(name)
  local g = tile_anchors.box(name)
  if g == nil and not failed[name] then
    failed[name] = true
    log(tag .. 'the tile ' .. tostring(name) .. ' has no box and is not drawn')
  end
  return g
end
local function tile_place(cx, cy, name, ox, oy)
  local g = tile_box(name)
  if g == nil then return nil end
  local x = cx + (ox or 0) - g[3]
  local y = cy + (oy or 0) - g[4]
  if x + g[1] <= 0 or x >= map_w or y + g[2] <= 0 or y >= map_h then return nil end
  return x, y, g
end
local function draw_tile(canvas, cx, cy, name, ox, oy)
  local x, y = tile_place(cx, cy, name, ox, oy)
  if x == nil then return false end
  sprites.draw(canvas, x, y, name)
  return true
end
local static_items
local function draw_base(canvas)
  local t0, s0
  if kProbe then t0, s0 = sys.time_ms(), sprites.stats.images end
  canvas:clear(kPaper)
  local visible = 0
  for i = 1, floor_count do
    local idx = floor_cells[i]
    if room_at[idx] == view_room then
      local r = (idx - 1) // cols + 1
      local c = (idx - 1) % cols + 1
      local cx = (c - r) * kStepX - cam_x
      local cy = (c + r - 2) * kStepY - cam_y
      if draw_tile(canvas, cx, cy, floor_at[idx]) then
        visible = visible + 1
      end
    end
  end
  for sum = 2, cols + rows do
    local cmin = max(1, sum - rows)
    local cmax = min(cols, sum - 1)
    for c = cmin, cmax do
      local r = sum - c
      local idx = index_of(r, c)
      if room_at[idx] == view_room then
        local cx = (c - r) * kStepX - cam_x
        local cy = (c + r - 2) * kStepY - cam_y
        local name = cell_rug[idx]
        if name ~= nil then draw_tile(canvas, cx, cy, name) end
      end
    end
  end
  -- Still scene; pickups on top.
  local statics = static_items()
  for i = 1, #statics do
    local s = statics[i]
    local g = s.g
    local x, y = s.wx - cam_x + s.sx - g[3], s.wy - cam_y + s.sy - g[4]
    if not s.pickup and x + g[1] > 0 and x < map_w and y + g[2] > 0 and y < map_h then
      sprites.draw(canvas, x, y, s.name, nil, nil, sprites.entity(s.name))
    end
  end
  last_visible = visible
  if kProbe then
    perf.base_n = perf.base_n + 1
    perf.base_ms = perf.base_ms + sys.time_ms() - t0
    perf.base_spr = perf.base_spr + (sprites.stats.images - s0)
  end
end
local function map_row_bytes()
  return (map_w + 7) // 8
end
local function map_bytes()
  return map_row_bytes() * map_h
end
local function cache_signature()
  return fmt('dungeon_o_clock tiles %d seed=%d view=%dx%d thick=%d',
    cache.version, game_seed, map_w, map_h, kMini.settings.thickness)
end
cache.index_of = function()
  if cache.index == nil or not cache.index:alive() then
    cache.index = sys.session('cache', cache.key_bytes)
  end
  return cache.index ~= nil and cache.index:alive()
end
local function cache_write_index()
  if not cache.index_of() then return end
  cache.index:clear()
  local body = cache.sig .. '\n'
  if #cache.keys > 0 then body = body .. table.concat(cache.keys, '\n') .. '\n' end
  cache.index:write(0, body)
end
local function cache_drop(keys, first)
  if keys ~= nil then
    for i = first or 1, #keys do sys.session_destroy(keys[i]) end
  end
  for i = 1, 31 do sys.session_destroy('t' .. i) end
  sys.session_destroy('mini')
end
local function cache_prepare()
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
    cache_drop(lines, 2)
    cache.sig = want
    cache_write_index()
  end
end
local function cache_clear_views()
  cache_drop(cache.keys)
  cache.keys, cache.seen, cache.blocks = {}, {}, {}
  cache.sig = cache_signature()
  cache_write_index()
  map_block, map_block_bytes, map_captured = nil, 0, false
  cache.blit = nil
  cache.fresh = false
end
cache_reset = function()
  cache.index_of()
  if cache.sig ~= cache_signature() then cache_clear_views() end
  map_block, map_block_bytes, map_captured = nil, 0, false
  cache.blit = nil
  cache.fresh = false
end
-- Old dungeon ground before the new world.
cache.forget = function()
  cache_drop(cache.keys)
  cache.keys, cache.seen, cache.blocks = {}, {}, {}
  cache.sig = ''
  map_block, map_block_bytes, map_captured = nil, 0, false
  cache.blit, cache.fresh = nil, false
end
cache.touch = function(key)
  for i = 1, #cache.keys do
    if cache.keys[i] == key then
      if i < #cache.keys then
        table.remove(cache.keys, i)
        cache.keys[#cache.keys + 1] = key
      end
      return
    end
  end
end
local function cache_register(key)
  if not cache.index_of() or cache.seen[key] then return end
  cache.keys[#cache.keys + 1] = key
  cache.seen[key] = true
  while #cache.keys > cache.limit do
    local old = table.remove(cache.keys, 1)
    if old ~= key then
      cache.seen[old] = nil
      cache.blocks[old] = nil
      sys.session_destroy(old)
    else
      cache.keys[#cache.keys + 1] = old
      break
    end
  end
end
-- One cached ground per room and camera.
local function view_key()
  return fmt('t%d_%04x_%04x', current_room, cam_x + 32768, cam_y + 32768)
end
local function cam_bytes(n)
  return string.char(n // 16777216 % 256, n // 65536 % 256, n // 256 % 256, n % 256)
end
local function base_head()
  return cache.magic .. cam_bytes(cam_x) .. cam_bytes(cam_y)
end
cache.hit_view = function()
  local need = map_bytes()
  local key = view_key()
  local head = base_head()
  local block = cache.blocks[key]
  if block ~= nil and block:alive() then
    if block:size() >= cache.header + need and (block:read(0, cache.header) or '') == head then
      return true
    end
    block = nil
  end
  if not cache.seen[key] or not cache.index_of() then return false end
  block = sys.session(key, cache.header + need)
  cache.blocks[key] = block
  return block ~= nil and block:alive() and block:size() >= cache.header + need and
         (block:read(0, cache.header) or '') == head
end
cache.view_cached = function(room_id)
  if not cache.index_of() then return false end
  local prefix = 't' .. tostring(room_id) .. '_'
  local need = cache.header + map_bytes()
  for i = 1, #cache.keys do
    local key = cache.keys[i]
    if key:sub(1, #prefix) == prefix then
      local block = cache.blocks[key]
      if block == nil or not block:alive() then
        block = sys.session(key, need)
        cache.blocks[key] = block
      end
      if block ~= nil and block:alive() and block:size() >= need and
         (block:read(0, #cache.magic) or '') == cache.magic then
        return true
      end
    end
  end
  return false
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
  if cache.thick ~= kMini.settings.thickness then
    cache.thick = kMini.settings.thickness
    cache_clear_views()
  end
  if base_valid() then return false end
  local need = map_bytes()
  local key = view_key()
  local head = base_head()
  local full = cache.header + need
  local block = nil
  if cache.index_of() and map_w > 0 and map_h > 0 then
    block = cache.blocks[key]
    if block ~= nil and not block:alive() then
      cache.blocks[key] = nil
      block = nil
    end
    if block == nil or block:size() < full then
      if not cache.seen[key] then sys.session_destroy(key) end
      block = sys.session(key, full)
      cache.blocks[key] = block
    end
  end
  if block ~= nil and block:alive() and block:size() >= full then
    if (block:read(0, cache.header) or '') == head then
      cache.hits = cache.hits + 1
      cache.fresh = false
      cache.touch(key)
      cache_register(key)
      mark_base(block)
      return true
    end
  end
  cache.misses = cache.misses + 1
  draw_base(map_canvas)
  cache.fresh = true
  if block == nil or not block:alive() or block:size() < full then
    block = sys.session(key, full)
    cache.blocks[key] = block
  end
  local saved = false
  map_block = block
  map_block_bytes = (block ~= nil and block:alive()) and block:size() or 0
  map_captured = false
  if block ~= nil and block:alive() and block:size() >= full then
    local captured = map_canvas:capture(block, cache.header, 1)
    if captured ~= nil and captured >= need and (block:write(0, head) or 0) > 0 then
      mark_base(block)
      cache_register(key)
      saved = true
    end
  end
  if kProbe then
    if map_block == nil or not map_block:alive() or map_block_bytes < full then
      perf.blockfail = perf.blockfail + 1
    end
    if not saved then perf.capfail = perf.capfail + 1 end
  end
  return true
end
cache.blit_base = function(canvas)
  local x0, y0, x1, y1 = 0, 0, map_w, map_h
  if cache.blit ~= nil then
    x0, y0, x1, y1 = cache.blit[1], cache.blit[2], cache.blit[3], cache.blit[4]
    if x0 < 0 then x0 = 0 end
    if y0 < 0 then y0 = 0 end
    if x1 > map_w then x1 = map_w end
    if y1 > map_h then y1 = map_h end
    if x1 <= x0 or y1 <= y0 then return end
  end
  x0 = x0 - (x0 % 8)
  if x1 > map_w then x1 = map_w end
  local w = x1 - x0
  local h = y1 - y0
  if w <= 0 or h <= 0 then return end
  local t0 = kProbe and sys.time_ms() or nil
  local ok = canvas:blit(map_block, cache.header, x0, y0, w, h, nil, map_row_bytes(), x0, y0, 1)
  if kProbe and ok ~= nil then
    perf.blit_n = perf.blit_n + 1
    perf.blit_b = perf.blit_b + w * h // 8
    perf.blit_ms = perf.blit_ms + sys.time_ms() - t0
  end
  if ok == nil then
    cache.blit = nil
    draw_base(canvas)
  end
end
local minimap = require('minimap')
cache.map_state = function()
  return {
    world = world, levels = levels, game_seed = game_seed, current_room = current_room,
    player_r = player_r, player_c = player_c, room = room_list[1], portals = portals,
    enemies = combat.enemies, mini = kMini, ink = kInk, paper = kPaper,
  }
end
cache.draw_minimap = function(canvas)
  perf.call('mini', minimap.draw, canvas, cache.map_state())
end
local function draw_map(canvas)
  if loading_view then
    cache.fresh = false
    cache.blit = nil
    canvas:clear(kPaper)
    local scale = 4
    local words = 'Loading...'
    local tw = ui.text_width(words, scale) or 0
    local lh = ui.line_height(scale) or 28
    local x = floor((map_w - tw) / 2)
    local y = floor((map_h - lh) / 2)
    if x < 0 then x = 0 end
    if y < 0 then y = 0 end
    canvas:text(x, y, words, scale, kInk)
    return
  end
  local clip
  if cache.fresh then
    cache.fresh = false
  elseif base_valid() then
    local want = cache.blit
    cache.blit_base(canvas)
    if cache.blit ~= nil then clip = want end
  else
    draw_base(canvas)
  end
  cache.blit = nil
  perf.call('combat', combat.draw, canvas, clip)
  if kMini.hour == 1 then canvas:invert(0, 0, map_w, map_h) end
  cache.foe_seen = cache.foe_box()
end
local function keep(widget)
  if widget ~= nil then widgets[#widgets + 1] = widget end
  return widget
end
local function release_page()
  if kMini.dialog ~= nil then
    kMini.dialog:release()
    kMini.dialog = nil
  end
  social.close(true)
  for _, widget in ipairs(widgets) do widget:release() end
  widgets = {}
  map_canvas, minimap_canvas, status_label, counters_label, hint_label, hearts_canvas = nil, nil, nil, nil, nil, nil
  kMini.hour_art = nil
  combat.shown_hp = -1
  map_captured = false
  cache.fresh = false
  cache.blit = nil
  kMini.dirty = false
  kMini.dialog = nil
  kMini.ask_new = false
  kMini.start_new = false
  kMini.dialog_closed = false
  kMini.swallow = false
end
cache.set_text = function(widget, text)
  if widget ~= nil and widget.text ~= text then
    widget.text = text
    widget:invalidate()
  end
end
local function update_texts()
  cache.set_text(status_label, fmt('Dungeon %d', depth))
  if hearts_canvas ~= nil and combat.shown_hp ~= combat.hp then
    combat.shown_hp = combat.hp
    hearts_canvas:invalidate()
  end
  cache.set_text(counters_label,
    rooms.counter_text(cleared, kills, world, levels, game_seed, current_room, minimap.day(kMini)))
  cache.set_text(hint_label, hint)
end
cache.page_has_damage = function()
  if ui.damage() > 0 then return true end
  for _, widget in ipairs(widgets) do
    if widget ~= nil and widget.damage ~= nil and widget:damage() > 0 then return true end
  end
  return false
end
local function measure(width, height)
  W, H = width, height
  local line = ui.line_height(4)
  if line == nil or line <= 0 then line = 44 end
  l4 = line
  local top = kMargin + 5 * l4 + 16
  kMini.x = W - kMargin - kMini.size
  kMini.y = H - kMargin - kMini.size
  local hint_top = H - kMargin - kMini.hint_lines * l4
  local bottom = min(kMini.y - l4 - 14, hint_top - 12) - 8
  local avail_w = W - 2 * kMini.map_margin_x
  local avail_h = bottom - top
  if avail_w < 200 then avail_w = W end
  if avail_h < 200 then avail_h = 200 end
  map_w = avail_w - (avail_w % 2)
  map_h = min(avail_h, kMini.max_map_h)
  map_h = map_h - (map_h % 2)
  map_x = floor((W - map_w) / 2)
  map_y = top + floor((avail_h - map_h) / 2)
end
local function build_page()
  release_page()
  local caps = ui.caps()
  if caps ~= nil then measure(caps.width, caps.height) else measure(W, H) end
  ui.clear(kPaper)
  local hearts_w = combat.max_hp * combat.heart_step - (combat.heart_step - combat.heart)
  local status_w = W - 2 * kMargin - hearts_w - 8
  if status_w < 120 then status_w = W - 2 * kMargin end
  status_label = keep(ui.label(status_w, l4))
  if status_label ~= nil then
    status_label.scale = 4
    status_label.align, status_label.valign = 'left', 'middle'
    status_label.color, status_label.background = kInk, kPaper
    status_label:place(kMargin, kMargin)
  end
  counters_label = keep(ui.label(W - 2 * kMargin - kMini.button_w, 4 * l4))
  if counters_label ~= nil then
    counters_label.scale = 4
    counters_label.lines = 4
    counters_label.align, counters_label.valign = 'left', 'top'
    counters_label.color, counters_label.background = kInk, kPaper
    counters_label:place(kMargin, kMargin + l4)
  end
  hearts_canvas = keep(ui.canvas(hearts_w, l4))
  if hearts_canvas ~= nil then
    hearts_canvas:place(W - kMargin - hearts_w, kMargin)
    hearts_canvas.on_draw = function(canvas)
      canvas:clear(kPaper)
      local hs = combat.heart
      if hs > l4 then hs = l4 end
      local hy = (l4 - hs) // 2
      for i = 1, combat.max_hp do
        local name = (i <= combat.hp) and 'heart_full' or 'heart_empty'
        canvas:image((i - 1) * combat.heart_step, hy, tile_anchors.path(name), hs, hs, nil, true)
      end
    end
  end
  local hint_h = kMini.hint_lines * l4
  local hint_w = W - 2 * kMargin - kMini.size - 12
  if hint_w < 120 then hint_w = W - 2 * kMargin end
  hint_label = keep(ui.label(hint_w, hint_h))
  if hint_label ~= nil then
    hint_label.scale = 4
    hint_label.lines = kMini.hint_lines
    hint_label.align, hint_label.valign = 'left', 'bottom'
    hint_label.color, hint_label.background = kInk, kPaper
    hint_label:place(kMargin, H - kMargin - hint_h)
  end
  kMini.settings.main_button(keep, kMini, W, kMargin, kMargin + l4 + kMini.gap,
    function() return not walk.moving and not combat.busy and kMini.dialog == nil and not social.is_open() end)
  map_canvas = ui.canvas(map_w, map_h)
  if map_canvas ~= nil then
    map_canvas:place(map_x, map_y)
    map_canvas.on_draw = function(canvas) draw_map(canvas) end
    keep(map_canvas)
  else
    log(tag .. 'the map canvas was not made')
  end
  minimap_canvas = keep(ui.canvas(kMini.size, kMini.size))
  if minimap_canvas ~= nil then
    minimap_canvas:place(kMini.x, kMini.y)
    minimap_canvas.on_draw = function(canvas) cache.draw_minimap(canvas) end
  else
    log(tag .. 'the minimap canvas was not made')
  end
  minimap.hour_page(keep, kMini, W, kMargin, l4)
  if room_list[1] ~= nil then script.hour(npc_ctx(), kMini.hour) end
  fresh_touch = true
  update_texts()
end
local function wait_for_ink()
  local t0 = kProbe and sys.time_ms() or nil
  for _ = 1, 200 do
    if ui.idle() then break end
    sys.delay(20):await()
  end
  if t0 ~= nil then
    perf.wait_n = perf.wait_n + 1
    perf.wait_ms = perf.wait_ms + sys.time_ms() - t0
  end
end
cache.say_perf = function()
  require('probe').perf({ log = log, fmt = fmt, tag = tag, perf = perf, cache = cache,
    images = sprites.stats.images, map_bytes = map_bytes() })
end
local function say_state()
  if not kProbe then return end
  p_add()
  log(fmt(tag .. 'state depth=%d steps=%d player=%d,%d seed=%d cam=%d,%d hp=%d cleared=%d kills=%d room=%d days=%d layer=%s ufloor=%d dir=%s',
    depth, steps, player_r, player_c, game_seed, cam_x, cam_y, combat.hp, cleared, kills, current_room,
    minimap.day(kMini), layer, ufloor, player_dir))
  cache.say_perf()
end
cache.reset_minimap = function()
  if minimap_canvas ~= nil then
    minimap_canvas:invalidate()
    kMini.dirty = false
  end
end
cache.start_new_game = function()
  release_page()
  cache.forget()
  local old_seed = game_seed
  fresh_game(nil)
  if game_seed == old_seed then
    fresh_game(next_seed((old_seed + 1099511628) % 4294967296))
  end
  kMini.settings_view = false
  combat.busy = false
  combat.queue = {}
  combat.active = nil
  loading_view = false
  cache.blit = nil
  cache.fresh = false
  cache.foe_seen = nil
  cache_reset()
  map_serial = map_serial + 1
  build_page()
  sync_view()
  perf.call('save', save_game)
  save_shape()
  ensure_base()
  if map_canvas ~= nil then map_canvas:invalidate() end
  perf.call('present', ui.present, kFastMode)
  wait_for_ink()
  kMini.swallow = true
  say_state()
end
local function show_map(no_wait)
  local t0 = kProbe and sys.time_ms() or nil
  ensure_base()
  cache.blit = nil
  cache.foe_seen = nil
  if map_canvas ~= nil then map_canvas:invalidate() end
  cache.reset_minimap()
  if loading_view then wait_for_ink() end
  loading_view = false
  perf.call('present', ui.present, kFastMode)
  if not no_wait then wait_for_ink() end
  if kProbe then
    perf.show_n = perf.show_n + 1
    perf.show_ms = perf.show_ms + sys.time_ms() - t0
  end
end
cache.open_view = function(mod, quiet)
  W, H = mod.open(kMini, W, H, kMargin, keep, save_shape, kFastMode, wait_for_ink, release_page, quiet, kProbe, cache.map_state)
  fresh_touch = true
end
cache.close_view = function(mod)
  mod.close(kMini, save_shape, build_page, sync_view, show_map)
end
cache.open_map_view = function(quiet) cache.open_view(minimap, quiet) end
cache.close_map_view = function() cache.close_view(minimap) end
cache.open_settings_view = function(quiet) cache.open_view(kMini.settings, quiet) end
cache.close_settings_view = function() cache.close_view(kMini.settings) end
local function box_union(a, b)
  if a == nil then return b end
  if b == nil then return a end
  local x0 = min(a[1], b[1])
  local y0 = min(a[2], b[2])
  local x1 = max(a[1] + a[3], b[1] + b[3])
  local y1 = max(a[2] + a[4], b[2] + b[4])
  return { x0, y0, x1 - x0, y1 - y0 }
end
local function current_box()
  local grow = kMini.settings.thickness
  local b = sprites.sprite_box(combat.player_sprite(), walk.draw_x, walk.draw_y, cam_x, cam_y)
  if combat.bites_at(walk.draw_x, walk.draw_y) then
    b = box_union(b, { walk.draw_x - cam_x - 52 - grow, walk.draw_y - cam_y - 90 - grow,
                       104 + 2 * grow, 104 + 2 * grow })
  end
  return b
end
cache.minimap_mark = function()
  kMini.dirty = true
end
cache.foe_box = function()
  local r, lift = combat.foe_radius, combat.foe_lift
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if e.alive and not e.neutral and enemy_ai.shown(e) and
       room_at[index_of(e.r, e.c)] == view_room and
       abs(e.r - player_r) + abs(e.c - player_c) == 1 then
      local px, py = cell_world(player_r, player_c)
      local ex, ey = cell_world(e.r, e.c)
      return { (px + ex) // 2 - cam_x - r,
               (py + ey) // 2 - cam_y - lift - r,
               2 * r + 1, 2 * r + 1 }
    end
  end
end
local function paint_partial(old_box, new_box, wait)
  local fbox, seen = cache.foe_box(), cache.foe_seen
  local u = box_union(old_box, new_box)
  if (seen == nil) ~= (fbox == nil) or (seen ~= nil and (seen[1] ~= fbox[1] or seen[2] ~= fbox[2])) then
    u = box_union(u, box_union(seen, fbox))
    u = box_union(u, box_union(cache.foe_prop_box(seen), cache.foe_prop_box(fbox)))
  end
  cache.foe_seen = fbox
  if kMini.dirty and minimap_canvas ~= nil then
    minimap_canvas:invalidate()
    kMini.dirty = false
  end
  if map_canvas ~= nil and u ~= nil then
    local x0 = max(0, u[1])
    local y0 = max(0, u[2])
    local x1 = min(map_w, u[1] + u[3])
    local y1 = min(map_h, u[2] + u[4])
    if x1 > x0 and y1 > y0 then
      x0 = x0 - (x0 % 8)
      cache.blit = { x0, y0, x1, y1 }
      map_canvas:invalidate(x0, y0, x1 - x0, y1 - y0)
    end
  end
  perf.call('present', ui.present, kFastMode)
  if wait then wait_for_ink() end
end
local function say_layout()
  if not kProbe then return end
  require('probe').layout({ log = log, fmt = fmt, tag = tag, mini = kMini, world = world, rooms = rooms,
    architect = architect, floors = floor_cells, floor = floor_at, blocked = blocked, cell_obj = cell_obj,
    cell_wallprop = cell_wallprop,
    portal_at = portal_at, entrance = entrance_idx, portals = portals, cols = cols, rows = rows,
    index_of = index_of, room_at = room_at, view_room = view_room, floor_count = floor_count,
    connected = map_connected, cuts = shape_cuts, depth = depth, seed = game_seed,
    room_id = current_room, room = room_list[1],
    view = { map_x, map_y, map_w, map_h, cam_x, cam_y, kStepX, kStepY, kBox.left, kBox.top },
    box = { kBox.left, kBox.top, kBox.right, kBox.bottom },
    cache = cache, areas = room_areas, say = combat.say, state = say_state, combat = combat })
end
local function find_path(target_r, target_c, tx, ty)
  return grid.find_path({ index_of = index_of, player_r = player_r, player_c = player_c,
    blocked = blocked, portal_at = portal_at, cols = cols, is_floor = is_floor,
    can_cross = can_cross, dirs = paths.dirs, cell_world = cell_world,
    combat_at = combat.at }, target_r, target_c, tx, ty)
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
  walk.step_t0 = kProbe and walk.step_start or nil
  p_add()
  walk.step_p0 = perf.present_n
  walk.paint = 0
  walk.action = 'walk'
  local cx, cy = cache.cam_for(to.r, to.c)
  walk.step_wide = room_at[index_of(to.r, to.c)] ~= view_room or cx == nil or cx ~= cam_x or cy ~= cam_y
end
local function start_walk(path)
  walk.path = path
  walk.index = 1
  walk.moving = true
  if hint ~= kDefaultHint then hint = kDefaultHint end
  walk.shown_box = current_box()
  setup_step()
end
local function paint_walk(t)
  walk.frame = (walk.frame % 3) + 1
  local nx = walk.from_x + (walk.to_x - walk.from_x) * t
  local ny = walk.from_y + (walk.to_y - walk.from_y) * t
  walk.draw_x, walk.draw_y = floor(nx + 0.5), floor(ny + 0.5)
  local box = current_box()
  paint_partial(walk.shown_box, box, false)
  walk.shown_box = box
end
local function update_walk(now)
  if not walk.moving then return end
  local elapsed = now - walk.step_start
  local progress = elapsed / kWalk.step_ms
  if progress >= 1 then
    if walk.step_t0 ~= nil then
      perf.step_n = perf.step_n + 1
      perf.step_ms = perf.step_ms + (now - walk.step_t0)
      walk.step_t0 = nil
    end
    local to = walk.path[walk.index]
    walk.draw_x, walk.draw_y = walk.to_x, walk.to_y
    player_r, player_c = to.r, to.c
    steps = steps + 1
    local old_cam_x, old_cam_y = cam_x, cam_y
    local arrived_idx = index_of(player_r, player_c)
    local heart, hidx = combat.pickup_at[arrived_idx], arrived_idx
    if heart == nil and combat.hp < combat.max_hp then
      local bd = 3
      for i = 1, #combat.pickups do
        local p = combat.pickups[i]
        local d = abs(p.r - player_r) + abs(p.c - player_c)
        if d <= 2 and d < bd then heart, hidx, bd = p, p.idx, d end
      end
    end
    if heart ~= nil and combat.hp < combat.max_hp then
      combat.hp = combat.hp + 1
      combat.hurt = 0
      combat.pickup_at[hidx] = nil
      for i = 1, #combat.pickups do
        if combat.pickups[i] == heart then
          table.remove(combat.pickups, i)
          break
        end
      end
      local hx, hy = cell_world(heart.r, heart.c)
      hint = 'A heart restores one life.'
      walk.shown_box = box_union(walk.shown_box, { hx - cam_x - 22, hy - cam_y - 30, 45, 45 })
    end
    local portal = portal_at[arrived_idx]
    if portal ~= nil then
      clear_walk()
      if portal.kind == 'door' then
        local from_room = current_room
        enter_room(portal.to_room, from_room, 'A new room opens.', player_dir)
      elseif portal.kind == 'up' then
        if layer == 'under' then
          catacombs_up()
        else
          travel(-1, 'You go up a level.')
        end
      else
        if layer == 'under' then
          catacombs_down('You descend deeper into the catacombs.')
        else
          enter_catacombs('You enter the catacombs.')
        end
      end
      perf.call('save', save_game)
      update_texts()
      show_map()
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
        map_serial = map_serial + 1
        if section_changed and not cache.hit_view() then show_loading() end
        update_texts()
        show_map(not section_changed)
        walk.shown_box = current_box()
        setup_step()
      else
        paint_walk(1)
        setup_step()
      end
      return
    end
    walk.moving = false
    walk.path = nil
    walk.index = 0
    walk.frame = 0
    walk.action = 'idle'
    if full then
      map_serial = map_serial + 1
      if section_changed and not cache.hit_view() then show_loading() end
      update_texts()
      show_map()
    else
      local box = current_box()
      paint_partial(walk.shown_box, box, false)
      walk.shown_box = box
    end
    say_state()
    local talker = walk.pending_talk
    walk.pending_talk = nil
    if talker ~= nil then
      local dr, dc = talker.r - player_r, talker.c - player_c
      if abs(dr) + abs(dc) <= 1 then social.open(talker) return end
    end
    local pending = walk.pending_attack
    walk.pending_attack = nil
    if pending ~= nil and pending.alive and combat.hp > 0 then
      local dr, dc = pending.r - player_r, pending.c - player_c
      if abs(dr) + abs(dc) == 1 and
         can_cross(index_of(player_r, player_c), index_of(pending.r, pending.c), dr, dc) then
        combat.attack_enemy(pending)
        return
      end
    end
    if combat.hp > 0 then combat.enemy_turn() end
    return
  end
  if walk.step_wide then return end
  local want = floor(progress * kWalk.paints)
  if want <= walk.paint then return end
  if not ui.idle() then return end
  walk.paint = want
  paint_walk(want / kWalk.paints)
end
local function tap_map(x, y)
  local function cell_at(px, py)
    local wx, wy = px - map_x + cam_x, py - map_y + cam_y
    local a = wx / kStepX
    local b = wy / kStepY
    local col = floor((a + b + 2) / 2 + 0.5)
    local row = floor((b - a + 2) / 2 + 0.5)
    if row < 1 or row > rows or col < 1 or col > cols then return nil end
    return row, col
  end
  local function portal_for_tap(idx)
    local p = portal_at[idx]
    if p ~= nil then return p end
    for i = 1, #portals do
      local q = portals[i]
      if q.foot_idx == idx then return q end
    end
    return nil
  end
  if social.take_tap(x, y) then return end
  if social.is_open() then
    social.close()
    return
  end
  if walk.moving or combat.busy then return end
  -- The war map is the only door of the full map.
  if x >= kMini.x and x < kMini.x + kMini.size and y >= kMini.y and y < kMini.y + kMini.size then
    kMini.open_map = true
    return
  end
  -- The header, hour sign and hint are not the map.
  if y < map_y or (x >= kMini.x and y >= kMini.y - l4 - 14) or
     y >= H - kMargin - kMini.hint_lines * l4 then return end
  local mx, my = x - map_x, y - map_y
  local in_map = mx >= 0 and my >= 0 and mx < map_w and my < map_h
  local tx, ty = mx + cam_x, my + cam_y
  local r, c, idx
  if in_map then
    r, c = cell_at(x, y)
    idx = r and index_of(r, c) or nil
  end
  local talker = in_map and enemy_ai.talk_at(npc_ctx(), cam_x, cam_y, mx, my) or nil
  if talker ~= nil then
    local dr, dc = talker.r - player_r, talker.c - player_c
    if abs(dr) + abs(dc) <= 1 then social.open(talker) return end
    local best, dirs = nil, paths.dirs
    for i = 1, 4 do
      local nr, nc = talker.r + dirs[i][1], talker.c + dirs[i][2]
      if is_floor(nr, nc) then
        local nidx = index_of(nr, nc)
        if combat.at[nidx] == nil and not blocked[nidx] and portal_at[nidx] == nil then
          local p = find_path(nr, nc)
          if p ~= nil and #p > 0 and (best == nil or #p < #best) then best = p end
        end
      end
    end
    if best ~= nil and #best > 0 then
      walk.pending_talk = talker
      start_walk(best)
    else
      social.open(talker)
    end
    return
  end
  -- A tap on the art of a door or staircase is that portal.
  local function portal_art(p)
    local cells = (p.kind == 'door') and { p.idx, p.foot_idx } or { p.idx }
    for i = 1, #cells do
      local at = cells[i]
      local name = (p.kind == 'door') and (cell_wall_ne[at] or cell_wall_nw[at]) or cell_obj[at]
      if name ~= nil then
        local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
        local x, y, g = tile_place((c - r) * kStepX - cam_x, (c + r - 2) * kStepY - cam_y, name)
        if x ~= nil and mx >= x and mx < x + g[1] and my >= y and my < y + g[2] then return true end
      end
    end
    return false
  end
  local portal = (idx ~= nil) and portal_for_tap(idx) or nil
  if portal == nil and in_map then
    for i = 1, #portals do
      if portal_art(portals[i]) then portal = portals[i]; break end
    end
  end
  if portal ~= nil then
    r, c, idx = portal.r, portal.c, portal.idx
  end
  local enemy = (idx ~= nil) and combat.at[idx] or nil
  if script.is_attackable(enemy) then
    local here = index_of(player_r, player_c)
    local dr, dc = r - player_r, c - player_c
    if abs(dr) + abs(dc) == 1 and can_cross(here, idx, dr, dc) then
      combat.attack_enemy(enemy)
      return
    end
    local best = nil
    local dirs = paths.dirs
    for i = 1, 4 do
      local nr, nc = r + dirs[i][1], c + dirs[i][2]
      if is_floor(nr, nc) then
        local nidx = index_of(nr, nc)
        if combat.at[nidx] == nil and not blocked[nidx] and portal_at[nidx] == nil then
          local p = find_path(nr, nc)
          if p ~= nil and #p > 0 and (best == nil or #p < #best) then best = p end
        end
      end
    end
    if best == nil then best = find_path(r, c, tx, ty) end
    if best ~= nil and #best > 0 then
      walk.pending_attack = enemy
      start_walk(best)
    end
    return
  end
  local path = find_path(r, c, tx, ty)
  if path == nil or #path == 0 then return end
  walk.pending_attack = nil
  walk.pending_talk = nil
  start_walk(path)
end
combat.pose_box = function(e, frame, wx, wy)
  local b = sprites.sprite_box(combat.enemy_sprite(e, frame), wx, wy, cam_x, cam_y)
  if b ~= nil and enemy_ai.want_talk(e) then
    local dx, dy = e.draw_x, e.draw_y
    e.draw_x, e.draw_y = wx, wy
    b = box_union(b, enemy_ai.talk_box(e, cam_x, cam_y))
    e.draw_x, e.draw_y = dx, dy
  end
  return b
end
combat.enemy_box = function(e) return combat.pose_box(e, nil, e.draw_x, e.draw_y) end
combat.player_sprite = function()
  if walk.action == 'attack' then return 'knight_attack_' .. player_dir .. '_' .. tostring(walk.frame) end
  if walk.action == 'hit' then return 'knight_hit_' .. player_dir .. '_' .. tostring(walk.frame) end
  if walk.action == 'death' then return 'knight_death_' .. player_dir .. '_' .. tostring(walk.frame) end
  if walk.action == 'walk' or walk.moving then
    local f = (walk.frame > 0) and (walk.frame - 1) or 0
    return 'knight_walk_' .. player_dir .. '_' .. tostring(f)
  end
  return 'knight_idle_' .. player_dir
end
combat.enemy_sprite = function(e, frame)
  local v = script.sprite_base(e.variant)
  if not script.is_monster_npc(e.variant) and e.action ~= 'idle' and e.action ~= 'walk' then
    return v .. '_idle_' .. e.dir .. '_0'
  end
  local base = v .. '_' .. e.action .. '_' .. e.dir .. '_'
  if e.action == 'idle' then return base .. '0' end
  return base .. tostring(frame or e.anim_frame)
end
combat.static_cache = { build = -1, room = -1, list = {} }
local function draw_before(a, b)
  local aw, bw = a.wy + a.dy, b.wy + b.dy
  if aw ~= bw then return aw < bw end
  if a.wx ~= b.wx then return a.wx < b.wx end
  return a.rank < b.rank
end
static_items = function()
  local sc = combat.static_cache
  if sc.build == combat.build_serial and sc.room == view_room then return sc.list end
  local list = {}
  for sum = 2, cols + rows do
    local cmin = max(1, sum - rows)
    local cmax = min(cols, sum - 1)
    for c = cmin, cmax do
      local r = sum - c
      local idx = index_of(r, c)
      if room_at[idx] == view_room and floor_at[idx] ~= nil then
        local wx, wy = (c - r) * kStepX, (c + r - 2) * kStepY
        local portal = portal_at[idx] ~= nil
        local function add(rank, name, ox, oy, dup, pickup)
          if name == nil then return end
          local g = tile_box(name)
          if g == nil then return end
          local open = name:find('door') or name:find('stair') or name:find('^arch_') or name:find('gate')
          local wall = (rank == 10 or rank == 20 or rank == 30 or rank == 110 or rank == 111) and
                       not (portal or open)
          local front = wall and (rank == 110 or rank == 111)
          local dy = (dup ~= nil) and dup or (g[2] - g[4])
          list[#list + 1] = { wy = wy, wx = wx, dy = dy, rank = rank, name = name, sx = ox or 0,
                              sy = oy or 0, g = g, portal = portal, wall = wall, front = front, open = open,
                              pickup = pickup }
          return dy
        end
        add(10, cell_wall_ne[idx], 0, 0, -kStepY // 2)
        add(20, cell_wall_nw[idx], 0, 0, -kStepY // 2)
        add(30, cell_wallprop[idx], 0, 0, -kStepY // 2)
        local obj_dy = add(40, cell_obj[idx], 0, 0, nil, combat.item_at[idx] ~= nil)
        local surface = cell_surf[idx]
        if surface ~= nil then
          for j = 1, #surface do
            local item = surface[j]
            add(50 + j, item.name, item.ox, item.oy - item.lift, (obj_dy or 0) + 1)
          end
        end
        add(110, cell_wall_se[idx], 0, 0, kStepY // 2)
        add(111, cell_wall_sw[idx], 0, 0, kStepY // 2)
      end
    end
  end
  table.sort(list, draw_before)
  sc.build, sc.room = combat.build_serial, view_room
  sc.list = list
  return list
end
-- Whether the knight bites a wall here, for the damage box.
combat.bites_at = function(wx, wy)
  local hx, hy = wx - cam_x, wy - cam_y - 38
  local ay = wy + char.feet
  local list = static_items()
  for i = 1, #list do
    local s = list[i]
    if s.front then
      local g = s.g
      local x, y = s.wx - cam_x + s.sx - g[3], s.wy - cam_y + s.sy - g[4]
      if x + g[1] > hx - 52 and x < hx + 52 and y + g[2] > hy - 52 and y < hy + 52 then
        local front = s.wy + s.dy
        if front > ay or (front == ay and (s.wx > wx or (s.wx == wx and s.rank > 100))) then
          return true
        end
      end
    end
  end
  return false
end
-- The props the disc hides bring their sprite box to the damage.
cache.foe_prop_box = function(box)
  if box == nil then return nil end
  local r = combat.foe_radius
  local fx, fy = box[1] + r + cam_x, box[2] + r + cam_y
  local out = nil
  local list = static_items()
  for i = 1, #list do
    local it = list[i]
    if not it.wall and not it.open then
      local dx, dy = it.wx - fx, it.wy - fy
      if dx * dx + dy * dy <= r * r then
        local g = it.g
        out = box_union(out, { it.wx - cam_x + it.sx - g[3], it.wy - cam_y + it.sy - g[4], g[1], g[2] })
      end
    end
  end
  return out
end
combat.draw = function(canvas, clip)
  local statics = static_items()
  local foe_r = combat.foe_radius
  local grow = kMini.settings.thickness
  local chars = {}
  local first_front, first_wx = nil, nil
  local char_dy = char.feet
  local cbox = nil
  local function add_char(wx, wy, name)
    chars[#chars + 1] = { wx = wx, wy = wy, dy = char_dy, rank = 100, name = name, char = true }
    local g = tile_box(name)
    if g ~= nil then
      local x, y = wx - cam_x - g[3], wy - cam_y - g[4]
      cbox = box_union(cbox, { x - 2 * grow, y - 2 * grow, g[1] + 4 * grow, g[2] + 4 * grow })
    end
    local front = wy + char_dy
    if first_front == nil or front < first_front or (front == first_front and wx < first_wx) then
      first_front, first_wx = front, wx
    end
  end
  local pname = combat.player_sprite()
  add_char(walk.draw_x, walk.draw_y, pname)
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if enemy_ai.shown(e) and room_at[index_of(e.r, e.c)] == view_room then
      add_char(e.draw_x, e.draw_y, combat.enemy_sprite(e))
    end
  end
  local fb = cache.foe_box()
  local fx, fy = nil, nil
  if fb then fx, fy = fb[1] + foe_r + cam_x, fb[2] + foe_r + cam_y end
  table.sort(chars, draw_before)
  local kx, ky = walk.draw_x, walk.draw_y
  local hx, hy = kx - cam_x, ky - cam_y - 38
  local function after(s, ax, ay)
    local front = s.wy + s.dy
    return front > ay or (front == ay and (s.wx > ax or (s.wx == ax and s.rank > 100)))
  end
  local function near(s)
    local g = s.g
    local x, y = s.wx - cam_x + s.sx - g[3], s.wy - cam_y + s.sy - g[4]
    return x + g[1] > hx - 52 and x < hx + 52 and y + g[2] > hy - 52 and y < hy + 52
  end
  -- Walls painted over the knight are bitten; props stay.
  local function bites(s)
    return s.front and near(s) and after(s, kx, ky + char_dy)
  end
  local function in_foe(x, y)
    return fx ~= nil and (x - fx) * (x - fx) + (y - fy) * (y - fy) <= foe_r * foe_r
  end
  local function tile_in_foe(cx, cy)
    if fx == nil then return false end
    local dx, dy = fx - cam_x, fy - cam_y
    local nx, ny = min(max(dx, cx - 64), cx + 64), min(max(dy, cy - 32), cy + 32)
    return (dx - nx) * (dx - nx) + (dy - ny) * (dy - ny) < foe_r * foe_r
  end
  local function static_xy(it)
    if not it.wall and not it.open and in_foe(it.wx, it.wy) then return nil end
    local g = it.g
    local x = it.wx - cam_x + it.sx - g[3]
    local y = it.wy - cam_y + it.sy - g[4]
    if not sprites.clip_touches(x, y, g, clip, grow) then return nil end
    return x, y
  end
  local function overlap(b, it)
    local g = it.g
    local x, y = it.wx - cam_x + it.sx - g[3], it.wy - cam_y + it.sy - g[4]
    return x < b[1] + b[3] and x + g[1] > b[1] and y < b[2] + b[4] and y + g[2] > b[2]
  end
  local function draw_char(it)
    local g = tile_box(it.name)
    if g == nil then return end
    local x, y = it.wx - cam_x - g[3], it.wy - cam_y - g[4]
    if x + g[1] > 0 and x < map_w and y + g[2] > 0 and y < map_h then
      sprites.draw(canvas, x, y, it.name, nil, nil, true)
    end
  end
  -- What a disc or the ground erased, or what stands in front of a character.
  local function redraw_statics(b, skip_bites)
    if b == nil then return end
    for i = 1, #statics do
      local s = statics[i]
      if not (skip_bites and bites(s)) then
        local x, y = static_xy(s)
        if x ~= nil then
          local g = s.g
          if x < b[1] + b[3] and x + g[1] > b[1] and y < b[2] + b[4] and y + g[2] > b[2] then
            sprites.draw(canvas, x, y, s.name, nil, nil, sprites.entity(s.name))
          end
        end
      end
    end
  end
  local function redraw_ground(b)
    local area = b
    for pass = 1, 2 do
      local ref = (pass == 1) and b or area
      for i = 1, floor_count do
        local idx = floor_cells[i]
        if room_at[idx] == view_room then
          local name = (pass == 1) and floor_at[idx] or cell_rug[idx]
          if name ~= nil then
            local r = (idx - 1) // cols + 1
            local c = (idx - 1) % cols + 1
            local cx, cy = (c - r) * kStepX - cam_x, (c + r - 2) * kStepY - cam_y
            local x, y, g = tile_place(cx, cy, name)
            if x ~= nil and x < ref[1] + ref[3] and x + g[1] > ref[1] and
               y < ref[2] + ref[4] and y + g[2] > ref[2] then
              sprites.draw(canvas, x, y, name)
              area = box_union(area, { x, y, g[1], g[2] })
            end
          end
        end
      end
    end
    return area
  end
  local masked = false
  for i = 1, #statics do
    if bites(statics[i]) then masked = true; break end
  end
  local fb_area = nil
  if fb then
    -- The floor props of the circle are cleared whole: give their ground back.
    local pbox = nil
    for i = 1, #statics do
      local s = statics[i]
      if not s.wall and not s.open and in_foe(s.wx, s.wy) then
        local g = s.g
        local x, y = s.wx - cam_x + s.sx - g[3], s.wy - cam_y + s.sy - g[4]
        if sprites.clip_touches(x, y, g, clip, grow) then
          pbox = box_union(pbox, { x, y, g[1], g[2] })
        end
      end
    end
    if pbox ~= nil then fb_area = redraw_ground(pbox) end
    canvas:disc(fx - cam_x, fy - cam_y, foe_r, kPaper)
    redraw_statics(fb_area ~= nil and box_union(fb, fb_area) or fb)
  end
  if masked then
    canvas:disc(hx, hy, 52, kPaper)
    local area = { hx - 52 - grow, hy - 52 - grow, 104 + 2 * grow, 104 + 2 * grow }
    for r = max(1, player_r - 1), min(rows, player_r + 1) do
      for c = max(1, player_c - 1), min(cols, player_c + 1) do
        local idx = index_of(r, c)
        local cx, cy = (c - r) * kStepX - cam_x, (c + r - 2) * kStepY - cam_y
        if floor_at[idx] ~= nil and room_at[idx] == view_room and not tile_in_foe(cx, cy) and
           cx + 64 > hx - 52 and cx - 64 < hx + 52 and cy + 32 > hy - 52 and cy - 32 < hy + 52 then
          draw_tile(canvas, cx, cy, floor_at[idx])
          local x, y, g = tile_place(cx, cy, floor_at[idx])
          if x ~= nil then area = box_union(area, { x, y, g[1], g[2] }) end
          local rug = cell_rug[idx]
          if rug ~= nil then
            draw_tile(canvas, cx, cy, rug)
            local rx, ry, rg = tile_place(cx, cy, rug)
            if rx ~= nil then area = box_union(area, { rx, ry, rg[1], rg[2] }) end
          end
        end
      end
    end
    redraw_statics(area, true)
  end
  combat.mask = masked
  for i = 1, #combat.pickups do
    local p = combat.pickups[i]
    if room_at[p.idx] == view_room then
      local wx, wy = (p.c - p.r) * kStepX, (p.c + p.r - 2) * kStepY
      local px, py = wx - cam_x, wy - cam_y - 8
      if px + 24 > 0 and px - 24 < map_w and py + 18 > 0 and py - 30 < map_h then
        canvas:disc(px, py, 22, kPaper)
        canvas:circle(px, py, 22, kInk)
        sprites.draw(canvas, px - 16, py - 16, 'heart_full', 32, 32)
      end
    end
  end
  local si, ci = 1, 1
  local ns, nc = #statics, #chars
  while si <= ns or ci <= nc do
    local s = statics[si]
    local ch = chars[ci]
    if ch ~= nil and (s == nil or draw_before(ch, s)) then
      draw_char(ch)
      ci = ci + 1
    else
      if not s.portal and not (masked and bites(s)) and
         (s.pickup or (cbox ~= nil and after(s, first_wx, first_front) and overlap(cbox, s))) then
        local x, y = static_xy(s)
        if x ~= nil then sprites.draw(canvas, x, y, s.name, nil, nil, sprites.entity(s.name)) end
      end
      si = si + 1
    end
  end
  enemy_ai.draw_talk(npc_ctx(), cam_x, cam_y, canvas, sprites.draw)
end
combat.say = function() enemy_ai.report(combat, kProbe) end
combat.restart_after_death = function()
  combat.hp = combat.max_hp
  combat.hurt = 0
  steps = 0
  local kept = {}
  for key, rec in pairs(levels) do
    local mine = rec.seed == dungeon_seed
    for f = 1, architect.catacomb_floors do
      if rec.seed == architect.under_seed(dungeon_seed, f) then mine = true end
    end
    if not mine then kept[key] = rec end
  end
  levels = kept
  layer, ufloor = 'surface', 0
  game_seed = dungeon_seed
  world = make_world(game_seed)
  current_room = world.start
  build_room(current_room)
  cache_reset()
  player_r, player_c = entrance_r or room_list[1].cx, entrance_c or room_list[1].cy
  player_dir = 'se'
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  update_camera()
  map_serial = map_serial + 1
  hint = 'You fell. Try again.'
  perf.call('save', save_game)
  if not cache.hit_view() then show_loading() end
  update_texts()
  show_map()
  say_state()
end
combat.hour_change = function()
  if room_list[1] == nil then return end
  script.hour(npc_ctx(), kMini.hour)
  if map_canvas ~= nil then
    map_canvas:invalidate()
    perf.call('present', ui.present, kFastMode)
  end
end
combat.finish_enemy_turn = function()
  combat.clean_task(function()
    combat.busy = false
    if combat.turn_t0 ~= nil then
      perf.turn_n = perf.turn_n + 1
      perf.turn_ms = perf.turn_ms + (sys.time_ms() - combat.turn_t0)
      perf.turn_p = perf.turn_p + (perf.present_n - combat.turn_p0)
      combat.turn_t0 = nil
    end
    if kProbe then combat.say() end
  end)
end
combat.start_enemy_turn = function()
  combat.turn_t0 = kProbe and sys.time_ms() or nil
  combat.turn_p0 = perf.present_n
  local ctx = npc_ctx()
  local moves = {}
  local function act_next(i)
    while i <= #combat.enemies do
      local e = combat.enemies[i]
      local pidx = index_of(player_r, player_c)
      local proom = room_at[pidx]
      if combat.hp > 0 and e.alive and enemy_ai.shown(e) and room_at[index_of(e.r, e.c)] == proom then
        local target = enemy_ai.target(ctx, e, player_r, player_c)
        if target ~= nil then
          e.alerted = true
          local eidx = index_of(e.r, e.c)
          local tidx = index_of(target.r, target.c)
          local dr, dc = e.r - target.r, e.c - target.c
          if abs(dr) + abs(dc) == 1 and (target.player or can_cross(eidx, tidx, dr, dc)) then
            local old = combat.enemy_box(e)
            if target.player then old = box_union(old, current_box())
            else old = box_union(old, combat.enemy_box(target)) end
            e.dir = enemy_ai.dir_to(e.r, e.c, target.r, target.c)
            local atk = e.attack or 1
            if moves[1] ~= nil then combat.walk_moves(moves); moves = {} end
            if target.player then
              combat.hurt = combat.hurt + atk
              while combat.hurt >= 2 and combat.hp > 0 do
                combat.hurt = combat.hurt - 2
                combat.hp = combat.hp - 1
              end
              player_dir = enemy_ai.dir_to(player_r, player_c, e.r, e.c)
              if combat.hp > 0 then
                combat.strike(e, nil, false, function() act_next(i + 1) end, old)
              else
                combat.strike(e, nil, true, function()
                  combat.clean_task(function()
                    combat.busy = false
                    combat.restart_after_death()
                  end)
                end, old)
              end
            else
              target.hp = target.hp - atk
              local dead = target.hp <= 0
              if dead then
                target.hp = 0
                target.alive = false
                target.want_talk, target.bubble_text = false, nil
                combat.at[tidx] = nil
                blocked[tidx] = false
                cache.minimap_mark()
              else
                script.attacked(target, e)
              end
              combat.strike(e, target, dead, function()
                if kProbe then log(fmt(tag .. 'attack %s %d,%d hp=%d',
                  target.variant, target.r, target.c, target.hp)) end
                say_state()
                act_next(i + 1)
              end, old)
            end
            return
          else
            local nr, nc = enemy_ai.step_toward(ctx, e, target.r, target.c)
            if nr ~= nil then combat.turn_move(moves, e, nr, nc) end
          end
        else
          e.alerted = false
          local nr, nc = enemy_ai.npc_step(ctx, e)
          if nr ~= nil then combat.turn_move(moves, e, nr, nc) end
        end
      else
        e.alerted = false
      end
      i = i + 1
    end
    combat.walk_moves(moves)
    combat.finish_enemy_turn()
  end
  act_next(1)
end
combat.attack_enemy = function(e)
  if combat.busy or not script.is_attackable(e) then return end
  local old = box_union(current_box(), combat.enemy_box(e))
  combat.busy = true
  player_dir = enemy_ai.dir_to(player_r, player_c, e.r, e.c)
  e.dir = enemy_ai.dir_to(e.r, e.c, player_r, player_c)
  e.alerted = true
  e.hp = e.hp - 1
  local dead = e.hp <= 0
  if dead then
    e.hp = 0
    e.alive = false
    e.want_talk, e.bubble_text = false, nil
    local idx = index_of(e.r, e.c)
    combat.at[idx] = nil
    blocked[idx] = false
    if not script.is_neutral(e) then kills, e.slain = kills + 1, true end
    cache.minimap_mark()
  else
    script.attacked(e, true)
  end
  combat.strike(nil, e, dead, function()
    if kProbe then log(fmt(tag .. 'attack %s %d,%d hp=%d',
      e.variant, e.r, e.c, e.hp)) end
    say_state()
    combat.start_enemy_turn()
  end, old)
end
combat.enemy_turn = function()
  if combat.busy then return end
  combat.busy = true
  combat.start_enemy_turn()
end
combat.auto_attack = function(now)
  enemy_ai.auto_action(combat, npc_ctx(), now, walk.moving, not kProbe and not social.is_open())
end
function boot()
  local function ensure_ground()
    if cache.ground then return end
    local ground = fs.data()
    if ground ~= nil then pcall(fs.mkdir, ground) end
    cache.ground = true
  end
  ensure_ground()
  if not recover_save() then
    -- A broken save is dropped: it must not replay later.
    log(tag .. 'the interrupted save could not be committed; the previous save is kept')
    fs.remove(fs.data(kFile.marker))
    fs.remove(fs.data(kFile.levels_next))
    fs.remove(fs.data(kFile.game_next))
  end
  local shape = load_shape()
  load_levels()
  local fresh = false
  if not load_game() then
    fresh_game(seed_arg)
    fresh = true
    shape = nil
  end
  map_serial = map_serial + 1
  cache_prepare()
  if shape ~= nil and (shape.page == 'map' or shape.page == 'settings') then
    local caps = ui.caps()
    if caps ~= nil then measure(caps.width, caps.height) else measure(W, H) end
    sync_view()
    cache.open_view((shape.page == 'map') and minimap or kMini.settings, quiet_return)
    quiet_return = false
    say_layout()
    return
  end
  build_page()
  sync_view()
  if fresh then perf.call('save', save_game) end
  save_shape()
  ensure_base()
  if quiet_return then
    quiet_return = false
    ui.forget_damage()
    if kProbe then log(tag .. 'quiet return: the page is composed and not presented') end
  else
    if map_canvas ~= nil then map_canvas:invalidate() end
    perf.call('present', ui.present, kFastMode)
    wait_for_ink()
  end
  say_layout()
end
function on_resize()
  if walk.moving then
    clear_walk()
    sync_draw_to_player()
  end
  if kMini.map_view or kMini.settings_view then
    local caps = ui.caps()
    if caps ~= nil then measure(caps.width, caps.height) else measure(W, H) end
    if kMini.map_view then
      cache_reset()
      cache.open_map_view()
    else
      cache.open_settings_view()
    end
    return
  end
  build_page()
  cache_reset()
  sync_view()
  show_map()
  say_layout()
end
function leave()
  perf.call('save', save_game)
  cache_write_index()
  save_shape()
  if kProbe then cache.say_perf() end
end
on_pause = leave
on_save = leave
on_close = leave
function run()
  while true do
    local gesture = touch.gesture()
    while gesture ~= nil do
      local kind_name = gesture.kind
      local gx, gy = gesture.x or 0, gesture.y or 0
      if kMini.swallow then
        kMini.swallow = false
      elseif not kMini.map_view and not kMini.settings_view and kMini.dialog == nil and kind_name == 'tap' and not walk.moving then
        if fresh_touch then
          fresh_touch = false
          if cache.page_has_damage() then
            perf.call('present', ui.present, kFastMode)
            wait_for_ink()
          end
        end
        tap_map(gx, gy)
      end
      gesture = touch.gesture()
    end
    if social.is_open() then social.tick() end
    if kMini.settings_view then kMini.settings.tick(kMini) end
    if not kMini.settings_view and not social.is_open() then
      kMini.bell = minimap.hour_tick(kMini)
      if kMini.bell then hint = kMini.bell; update_texts(); combat.hour_change() end
    end
    if kMini.ask_new then
      kMini.ask_new = false
      kMini.settings.confirm_new(kMini, W, H, kMargin, kFastMode, wait_for_ink)
    end
    if kMini.open_map then
      kMini.open_map = false
      cache.open_map_view()
    end
    if kMini.close_map then
      kMini.close_map = false
      cache.close_map_view()
    end
    if kMini.open_settings then
      kMini.open_settings = false
      cache.open_settings_view()
    elseif kMini.close_settings then
      kMini.close_settings = false
      cache.close_settings_view()
    end
    if kMini.start_new then
      kMini.start_new = false
      kMini.dialog_closed = false
      cache.start_new_game()
    elseif kMini.dialog_closed then
      kMini.dialog_closed = false
      perf.call('present', ui.present, kFastMode)
      wait_for_ink()
    end
    if kMini.dialog == nil and not kMini.map_view and not kMini.settings_view and not social.is_open() then
      local now = sys.time_ms()
      if room_list[1] ~= nil and script.respect_tick(npc_ctx(), now) and map_canvas ~= nil then
        update_texts()
        map_canvas:invalidate()
        perf.call('present', ui.present, kFastMode)
      end
      combat.update(now)
      update_walk(now)
      combat.auto_attack(now)
    end
    sys.delay((walk.moving or combat.busy) and 5 or 20):await()
  end
end
require('battle').install({
  combat = combat, walk = walk, cache = cache, kMini = kMini, perf = perf,
  paint_partial = paint_partial, box_union = box_union, current_box = current_box,
  update_texts = update_texts, enemy_ai = enemy_ai, index_of = index_of, cell_world = cell_world,
  ui = ui, kProbe = kProbe, kFastMode = kFastMode, kWalk = kWalk, kAnim = kAnimFrameMs,
  view = function() return map_w, map_h, minimap_canvas end,
})
boot()
run()
