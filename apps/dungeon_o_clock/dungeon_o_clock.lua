if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end
local kStateBytes = 1024
local kLayout = 'v11'
local kSaveFormat = 'dungeon_o_clock 14'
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
local kMini = { size = 168, radius = 78, border = 4, gap = 8, room_w = 22, room_h = 14, button_w = 84, button_h = 84, mark = string.char(1), mark_face = nil, dirty = false, clean = false, dialog = nil, ask_new = false, start_new = false, dialog_closed = false, swallow = false }
kMini.mark_face = ui.load_font('/res/reload.ttf')
local kMapMarginX = 8
local kMaxMapH = 600
local kTiles = '/res/tiles/tiles.tpk#'
local kCleanMode = 'gld16'
local kFastMode = 'du'
local kDefaultHint = 'Tap a tile to walk there.'
local kStepMs = 360
local kAnimFrameMs = 100
local kWalkFrameMs = 180
local kRoomGridCols, kRoomGridRows = 5, 5
local kPlanPitchX, kPlanPitchY = 24, 20
local kCorridorLinks = 6
local kRole = require('roles')
local rooms = require('rooms')
local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
local kProbe = asked:find('probe', 1, true) ~= nil
local seed_arg = tonumber(asked:match('seed=(%d+)'))
local quiet_return = (app.args ~= nil) and (app.args.restore == true) and (app.args.quiet == true)
local cols, rows = 0, 0
local floor_at, blocked, room_at, protected_cells = {}, {}, {}, {}
local extra_for = {}
local cell_rug, cell_wall_ne, cell_wall_nw, cell_wall_se, cell_wall_sw, cell_wallprop, cell_obj, cell_surf = {}, {}, {}, {}, {}, {}, {}, {}
local floor_cells, floor_count = {}, 0
local room_list = {}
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
local cleared_levels = {}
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
  version = 17, key_bytes = 2048, header = 16, magic = 'DNG1B001', limit = 6,
  blocks = {}, keys = {}, seen = {}, index = nil, sig = '', hits = 0, misses = 0,
  fresh = false, blit = nil, ground = false,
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
  enemies = {}, at = {}, pickups = {}, pickup_at = {},
  hp = 6, max_hp = 6, shown_hp = -1, heart = 36, heart_step = 42, busy = false,
  types = {
    skeleton_unarmed = { hp = 2, damage = 1 },
    skeleton_sword = { hp = 3, damage = 1 },
    skeleton_axe = { hp = 4, damage = 1 },
  },
}
local map_captured = false
local map_base_cam_x, map_base_cam_y = 0, 0
local map_base_w, map_base_h, map_base_room = 0, 0, 0
local last_visible = 0
local shape_cuts = 0
local map_connected = false
local W, H = 540, 892
local l4 = 44
local map_x, map_y, map_w, map_h = 0, 0, 524, 420
local cache_reset
local loading_view = false
local hint = kDefaultHint
local fresh_touch = false
local state_block = nil
local widgets = {}
local map_canvas, minimap_canvas = nil, nil
local status_label, counters_label, hint_label, hearts_canvas = nil, nil, nil, nil
local failed = {}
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
  return rng_state % n
end
local function pick(list)
  return list[rnd(#list) + 1]
end
-- state session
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
-- map generator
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
local function make_world(the_seed)
  rng_state = next_seed(the_seed)
  local theme_roles = { 'corridor', 'dining', 'kitchen', 'bedroom', 'barracks', 'prison',
                        'chapel', 'library', 'armory', 'forge' }
  local castle_wing = { 'castle_feast', 'castle_guard', 'castle_chapel', 'castle_chamber',
                        'castle_treasury' }
  for i = #theme_roles, 2, -1 do
    local j = rnd(i) + 1
    theme_roles[i], theme_roles[j] = theme_roles[j], theme_roles[i]
  end
  local rooms, grid, base = {}, {}, {}
  for gr = 1, kRoomGridRows do grid[gr] = {} end
  local theme_at = 1
  local function role_at(gc, gr)
    if gr == 3 and gc == 1 then return 'castle'
    elseif gr == 3 and gc == 2 then return 'forest'
    elseif gr == 3 and gc == 3 then return 'garden'
    elseif gr == 3 and gc == 4 then return 'forest_deep'
    elseif gc == 5 and gr == 1 then return 'catacombs'
    elseif gr == kRoomGridRows - 1 then return castle_wing[gc]
    elseif gr == kRoomGridRows then return (gc % 2 == 1) and 'castle_garden' or 'abbey_garden' end
    local role = theme_roles[theme_at]
    theme_at = theme_at + 1
    return role
  end
  for gr = 1, kRoomGridRows do
    for gc = 1, kRoomGridCols do
      local room = { grid_col = gc, grid_row = gr, doors = {}, door_list = {}, role = role_at(gc, gr) }
      room.id = #rooms + 1
      rooms[room.id] = room
      grid[gr][gc] = room
      base[#base + 1] = room.id
    end
  end
  for i = 1, #base do
    rooms[base[i]].seed = next_seed((the_seed + base[i] * 2654435761) % 4294967296)
  end
  local function size_room(room)
    local role = room.role
    if role == 'forest' then
      room.w, room.h = 13 + rnd(3), 11 + rnd(3)
    elseif role == 'castle' then
      room.w, room.h = 14 + rnd(3), 12 + rnd(3)
    elseif role == 'catacombs' then
      room.w, room.h = 10 + rnd(3), 9 + rnd(3)
    elseif role == 'garden' or role == 'forest_deep' then
      room.w, room.h = 9 + rnd(3), 8 + rnd(3)
    elseif role == 'castle_feast' then
      room.w, room.h = 11 + rnd(3), 8 + rnd(3)
    elseif role == 'castle_guard' then
      room.w, room.h = 8 + rnd(3), 6 + rnd(3)
    elseif role == 'castle_chapel' or role == 'castle_chamber' then
      room.w, room.h = 9 + rnd(3), 8 + rnd(3)
    elseif role == 'castle_treasury' then
      room.w, room.h = 8 + rnd(3), 6 + rnd(3)
    elseif role == 'castle_garden' then
      room.w, room.h = 11 + rnd(4), 10 + rnd(3)
    elseif role == 'abbey_garden' then
      room.w, room.h = 10 + rnd(4), 9 + rnd(3)
    elseif role == 'corridor' then
      if rnd(2) == 0 then
        room.w, room.h = 8 + rnd(5), 3 + rnd(2)
        room.horizontal = true
      else
        room.w, room.h = 3 + rnd(2), 8 + rnd(5)
        room.horizontal = false
      end
    else
      local shape = rnd(5)
      if shape == 0 then
        room.w, room.h = 4 + rnd(3), 4 + rnd(3)
      elseif shape == 1 then
        room.w, room.h = 6 + rnd(3), 5 + rnd(4)
      elseif shape == 2 then
        room.w, room.h = 8 + rnd(3), 7 + rnd(3)
      elseif shape == 3 then
        room.w, room.h = 8 + rnd(4), 4 + rnd(2)
      else
        room.w, room.h = 4 + rnd(2), 8 + rnd(4)
      end
    end
  end
  for i = 1, #base do size_room(rooms[base[i]]) end
  for i = 1, #base do
    local room = rooms[base[i]]
    local sx = (room.grid_col - 1) * kPlanPitchX
    local sy = (room.grid_row - 1) * kPlanPitchY
    room.x = sx + (kPlanPitchX - room.w) // 2
    room.y = sy + (kPlanPitchY - room.h) // 2
    room.cx = room.x + (room.w - 1) // 2
    room.cy = room.y + (room.h - 1) // 2
  end

  local function add_hdoor(left, right)
    local m = math.min(left.h, right.h)
    local lr = (m > 2) and (2 + rnd(m - 2)) or 1
    local variant = (rnd(2) == 0) and 'arch' or 'door'
    local a = { side = 'right', r = lr, c = left.w + 1, fr = lr, fc = left.w,
                to_room = right.id, edge = 'nw', variant = variant }
    local b = { side = 'left', r = lr, c = 1, fr = lr, fc = 2,
                to_room = left.id, edge = 'nw', variant = variant }
    left.doors.right = a
    left.door_list[#left.door_list + 1] = a
    right.doors.left = b
    right.door_list[#right.door_list + 1] = b
  end
  local function add_vdoor(top, bottom)
    local m = math.min(top.w, bottom.w)
    local lc = (m > 2) and (2 + rnd(m - 2)) or 1
    local variant = (rnd(2) == 0) and 'arch' or 'door'
    local a = { side = 'bottom', r = top.h + 1, c = lc, fr = top.h, fc = lc,
                to_room = bottom.id, edge = 'ne', variant = variant }
    local b = { side = 'top', r = 1, c = lc, fr = 2, fc = lc,
                to_room = top.id, edge = 'ne', variant = variant }
    top.doors.bottom = a
    top.door_list[#top.door_list + 1] = a
    bottom.doors.top = b
    bottom.door_list[#bottom.door_list + 1] = b
  end
  local function add_corridor(a, b, horiz)
    local c = { role = 'corridor', doors = {}, door_list = {}, horizontal = horiz,
                link_a = a.id, link_b = b.id }
    if horiz then
      c.w, c.h = 6 + rnd(4), 3 + rnd(2)
      c.x = (a.x + a.w + b.x - c.w) // 2
      c.y = a.y + (a.h - c.h) // 2
    else
      c.w, c.h = 3 + rnd(2), 6 + rnd(4)
      c.x = a.x + (a.w - c.w) // 2
      c.y = (a.y + a.h + b.y - c.h) // 2
    end
    c.id = #rooms + 1
    c.seed = next_seed((the_seed + c.id * 2654435761) % 4294967296)
    c.cx = c.x + (c.w - 1) // 2
    c.cy = c.y + (c.h - 1) // 2
    rooms[c.id] = c
    if horiz then add_hdoor(a, c); add_hdoor(c, b)
    else add_vdoor(a, c); add_vdoor(c, b) end
    return c
  end

  local catacomb_links = {
    { grid[2][5], grid[3][5], false },
    { grid[2][4], grid[2][5], true }, { grid[2][3], grid[2][4], true },
    { grid[2][2], grid[2][3], true }, { grid[2][1], grid[2][2], true },
    { grid[1][1], grid[2][1], false }, { grid[1][1], grid[1][2], true },
    { grid[1][2], grid[1][3], true }, { grid[1][3], grid[1][4], true },
    { grid[1][4], grid[1][5], true },
  }
  for gc = 2, kRoomGridCols do
    catacomb_links[#catacomb_links + 1] = { grid[1][gc], grid[2][gc], false }
  end
  for i = #catacomb_links, 2, -1 do
    local j = rnd(i) + 1
    catacomb_links[i], catacomb_links[j] = catacomb_links[j], catacomb_links[i]
  end
  add_hdoor(grid[3][1], grid[3][2])
  add_hdoor(grid[3][2], grid[3][3])
  add_hdoor(grid[3][3], grid[3][4])
  add_hdoor(grid[3][4], grid[3][5])
  add_vdoor(grid[3][1], grid[4][1])
  add_hdoor(grid[4][1], grid[4][2])
  add_hdoor(grid[4][2], grid[4][3])
  add_hdoor(grid[4][3], grid[4][4])
  add_hdoor(grid[4][4], grid[4][5])
  add_vdoor(grid[2][1], grid[3][1])
  add_vdoor(grid[3][2], grid[4][2])
  add_vdoor(grid[3][3], grid[4][3])
  add_vdoor(grid[3][5], grid[4][5])
  for gc = 1, kRoomGridCols do
    add_vdoor(grid[kRoomGridRows - 1][gc], grid[kRoomGridRows][gc])
  end
  for gc = 1, kRoomGridCols - 1 do
    add_hdoor(grid[kRoomGridRows][gc], grid[kRoomGridRows][gc + 1])
  end
  local corridors = 0
  for i = 1, #catacomb_links do
    local link = catacomb_links[i]
    if i <= kCorridorLinks then
      add_corridor(link[1], link[2], link[3])
      corridors = corridors + 1
    elseif link[3] then
      add_hdoor(link[1], link[2])
    else
      add_vdoor(link[1], link[2])
    end
  end
  local start_room, exit_room = 12, 5
  local reach = { [start_room] = true }
  local queue, head = { start_room }, 1
  while head <= #queue do
    local room = rooms[queue[head]]
    head = head + 1
    for i = 1, #room.door_list do
      local to = room.door_list[i].to_room
      if not reach[to] then reach[to] = true; queue[#queue + 1] = to end
    end
  end
  local min_x, min_y, max_x, max_y = nil, nil, nil, nil
  for i = 1, #rooms do
    local room = rooms[i]
    if min_x == nil or room.x < min_x then min_x = room.x end
    if min_y == nil or room.y < min_y then min_y = room.y end
    if max_x == nil or room.x + room.w > max_x then max_x = room.x + room.w end
    if max_y == nil or room.y + room.h > max_y then max_y = room.y + room.h end
  end
  return { seed = the_seed, rooms = rooms, start = start_room, exit = exit_room,
           corridors = corridors, plan_x = min_x or 0, plan_y = min_y or 0,
           plan_w = (max_x or 1) - (min_x or 0), plan_h = (max_y or 1) - (min_y or 0),
           exit_reachable = exit_room ~= start_room and reach[exit_room] == true }
end
local function path_exists()
  local start = entrance_idx
  if start == nil or floor_at[start] == nil or blocked[start] or portal_at[start] ~= nil then
    start = nil
    for i = 1, #portals do
      local foot = portals[i].foot_idx
      if floor_at[foot] ~= nil and not blocked[foot] then start = foot; break end
    end
    if start == nil then
      for i = 1, #floor_cells do
        local idx = floor_cells[i]
        if not blocked[idx] and portal_at[idx] == nil then start = idx; break end
      end
    end
  end
  if start == nil then return false end
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  local function flood(walls)
    local seen, queue, head = {[start] = true}, {start}, 1
    while head <= #queue do
      local at = queue[head]
      head = head + 1
      local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
      for i = 1, 4 do
        local dr, dc = dirs[i][1], dirs[i][2]
        local n = is_floor(r + dr, c + dc) and index_of(r + dr, c + dc)
        if n and not seen[n] and not blocked[n] and portal_at[n] == nil and (not walls or not protected_cells[n]) then
          seen[n] = true
          queue[#queue + 1] = n
        end
      end
    end
    return seen
  end
  local function all_free(seen)
    for i = 1, #floor_cells do
      local idx = floor_cells[i]
      if floor_at[idx] ~= nil and not blocked[idx] and portal_at[idx] == nil and not protected_cells[idx] and not seen[idx] then return false end
    end
    return true
  end
  local walk=flood(false)
  for i = 1, #portals do
    if not walk[portals[i].foot_idx] then return false end
  end
  if entrance_idx ~= nil and not walk[entrance_idx] then return false end
  if not all_free(walk) then return false end
  local role = room_list[1] and kRole[room_list[1].role]
  if role and role.open then return true end
  return all_free(flood(true))
end
local function wall_variant(edge, row, col)
  return kRole.wall(room_list[1] and room_list[1].role or '', edge, row, col)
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
local function paint_path(from_idx, to_idx)
  if from_idx == nil or to_idx == nil or floor_at[from_idx] == nil or floor_at[to_idx] == nil then return end
  local path_cells, order = {}, {}
  local parent, seen, q = {}, { [from_idx] = true }, { from_idx }
  local head = 1
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  while head <= #q do
    local at = q[head]
    head = head + 1
    if at == to_idx then break end
    local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
    for i = 1, 4 do
      local nr, nc = r + dirs[i][1], c + dirs[i][2]
      if is_floor(nr, nc) then
        local n = index_of(nr, nc)
        local old = floor_at[n] or ''
        local on_path = old:find('path_dirt', 1, true) ~= nil
        if not seen[n] and not blocked[n] and
           (not protected_cells[n] or n == to_idx or n == from_idx or on_path) then
          seen[n] = true
          parent[n] = at
          q[#q + 1] = n
        end
      end
    end
  end
  if seen[to_idx] then
    local at = to_idx
    while at ~= from_idx do
      path_cells[at] = true
      order[#order + 1] = at
      at = parent[at]
    end
    path_cells[from_idx] = true
    order[#order + 1] = from_idx
  else
    path_cells[from_idx], path_cells[to_idx] = true, true
    order = { from_idx, to_idx }
  end
  for i = 1, #order do
    local idx = order[i]
    local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
    local parts = {}
    if r > 1 and path_cells[index_of(r - 1, c)] then parts[#parts + 1] = 'ne' end
    if c < cols and path_cells[index_of(r, c + 1)] then parts[#parts + 1] = 'se' end
    if r < rows and path_cells[index_of(r + 1, c)] then parts[#parts + 1] = 'sw' end
    if c > 1 and path_cells[index_of(r, c - 1)] then parts[#parts + 1] = 'nw' end
    floor_at[idx] = (#parts == 0) and 'path_dirt_edges_isolated' or
                    ('path_dirt_edges_' .. table.concat(parts, '_'))
    protected_cells[idx] = true
  end
end
local function build_room(room_id)
  -- 1-2: the plan chooses the room type and the room descriptor fixes its size.
  local pr = world.rooms[room_id]
  local key = tostring(game_seed) .. ':' .. tostring(room_id)
  local rec = levels[key]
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
  extra_for = {}
  cell_rug, cell_wall_ne, cell_wall_nw, cell_wall_se, cell_wall_sw, cell_wallprop, cell_obj, cell_surf = {}, {}, {}, {}, {}, {}, {}, {}
  portals, portal_at = {}, {}
  combat.enemies, combat.at = {}, {}
  combat.pickups, combat.pickup_at = {}, {}
  floor_cells, floor_count = {}, 0
  for i = 1, count do blocked[i] = true end
  local theme = kRole[rec.theme] and rec.theme or 'forest'
  rec.theme = theme
  local role = kRole[theme]
  room_list = {}
  -- 3: floor tiles, then 4: walls, portals and stairs, then 5: decoration.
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
    -- 4: walls and their variants before the doors and wall props.
    for r = 1, rh do
      for c = 1, rw do
        local mr, mc = oy + r, ox + c
        local idx = index_of(mr, mc)
        local miss_ne = (r == 1)
        local miss_nw = (c == 1)
        local w_ne, w_nw = nil, nil
        if miss_ne then w_ne = wall_variant('ne', mr, mc) end
        if miss_nw then w_nw = wall_variant('nw', mr, mc) end
        if miss_ne and miss_nw then w_ne, w_nw = 'wall_corner_edges_ne_nw', nil end
        cell_wall_ne[idx], cell_wall_nw[idx] = w_ne, w_nw
      end
    end
  end
  local function eerie(r, c, name)
    if r < 1 or r > rows or c < 1 or c > cols then return end
    local idx = index_of(r, c)
    if floor_at[idx] == nil or blocked[idx] or protected_cells[idx] or cell_obj[idx] or portal_at[idx] ~= nil then return end
    cell_obj[idx] = name
    if kRole.is_passable(name) then return end
    blocked[idx] = true
    if not path_exists() then blocked[idx], cell_obj[idx] = false, nil end
  end
  local near_stairs = {}
  local castle_target = nil
  rng_state = next_seed(rec.room_seed)
  for i = 1, #pr.door_list do
    local d = pr.door_list[i]
    local target = world.rooms[d.to_room]
    local target_role = (target ~= nil) and target.role or ''
    if theme == 'forest' and target_role == 'castle' then
      castle_target = d.to_room
    else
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
        name = (open_side and 'fence_wood_gate_open_edge_' or 'wall_arch_open_edge_') .. edge
      else
        name = (d.variant == 'arch') and ('wall_arch_open_edge_' .. edge) or
               ('wall_door_open_edge_' .. edge)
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
  end
  local eerie_names = { 'skull', 'bones_pile', 'coffin_closed_ne_sw', 'sarcophagus_effigy_ne_sw', 'skull', 'bones_pile' }
  local eerie_offs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 }, { -1, -1 }, { 1, 1 } }
  for i = 1, #near_stairs do
    local st = near_stairs[i]
    for j = 1, #eerie_offs do
      eerie(st.r + eerie_offs[j][1], st.c + eerie_offs[j][2], eerie_names[((i + j) % #eerie_names) + 1])
    end
  end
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
         portal_at[fidx] == nil then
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
          if floor_at[idx] ~= nil and not blocked[idx] and not protected_cells[idx] and portal_at[idx] == nil then
            for d = 1, #dirs do
              local fr, fc = r + dirs[d][1], c + dirs[d][2]
              if inside(fr, fc) then
                local fidx = index_of(fr, fc)
                if floor_at[fidx] ~= nil and not blocked[fidx] and not protected_cells[fidx] and
                   portal_at[fidx] == nil then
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
    if arch and not role.open then cell_wall_ne[s.idx] = 'wall_arch_open_edge_ne' end
    cell_obj[s.idx] = sprite
    local p = { kind = kind, idx = s.idx, r = s.r, c = s.c, foot_idx = s.fidx,
                foot_r = s.fr, foot_c = s.fc }
    portals[#portals + 1] = p
    portal_at[p.idx] = p
    pr.stair = { kind = kind, u = (s.c - ox - 0.5) / rw, v = (s.r - oy - 0.5) / rh }
    return p
  end
  entrance_r, entrance_c, entrance_idx, entrance_edge = nil, nil, nil, nil
  local walk_to = nil
  for i = 1, #portals do
    if portals[i].kind == 'door' then walk_to = portals[i].foot_idx; break end
  end
  local inner = { r0 = oy + 2, c0 = ox + 2, r1 = oy + rh - 1, c1 = ox + rw - 1 }
  if rec.theme == 'forest' then
    entrance_r, entrance_c, entrance_edge = oy + 1, ox + 2 + rnd(math.max(1, rw - 3)), 'ne'
    entrance_idx = index_of(entrance_r, entrance_c)
    protected_cells[entrance_idx] = true
    local cw = math.max(5, math.min(7, rw // 2 + 1))
    local ch = math.max(5, math.min(6, rh // 2 + 1))
    local castle_r1 = oy + rh - 1
    local castle_r0 = castle_r1 - ch + 1
    local castle_c0 = ox + 1
    local castle_c1 = castle_c0 + cw - 1
    local gate_c = castle_c0 + cw // 2
    local gate_idx = index_of(castle_r0, gate_c)
    for r = castle_r0, castle_r1 do
      for c = castle_c0, castle_c1 do
        local idx = index_of(r, c)
        if r > castle_r0 and c > castle_c0 then protected_cells[idx] = true end
        floor_at[idx] = 'ground_cobblestone_0' .. tostring(1 + ((idx * 2654435761) % 4))
      end
    end
    for r = castle_r0, castle_r1 do
      for c = castle_c0, castle_c1 do
        local idx = index_of(r, c)
        if r == castle_r0 then
          if c == castle_c0 then
            cell_wall_ne[idx] = 'wall_corner_edges_ne_nw'
            cell_wall_nw[idx] = nil
          elseif c == gate_c then
            cell_wall_ne[idx] = 'wall_arch_open_edge_ne'
          else
            cell_wall_ne[idx] = 'wall_straight_edge_ne'
          end
        elseif c == castle_c0 then
          cell_wall_nw[idx] = 'wall_straight_edge_nw'
        end
        local solid = (r == castle_r0 or c == castle_c0)
        if r == castle_r1 then
          cell_wall_sw[idx] = 'wall_straight_edge_sw'
          solid = true
        end
        if c == castle_c1 then
          cell_wall_se[idx] = 'wall_straight_edge_se'
          solid = true
        end
        if solid and not (r == castle_r0 and c == gate_c) then
          blocked[idx] = true
        end
      end
    end
    protected_cells[gate_idx] = true
    local path_to = index_of(castle_r0 - 1, gate_c)
    paint_path(entrance_idx, path_to)
    if walk_to ~= nil then paint_path(entrance_idx, walk_to) end
    if castle_target ~= nil then
      local p = { kind = 'door', idx = gate_idx, r = castle_r0, c = gate_c,
                  foot_idx = path_to, foot_r = castle_r0 - 1, foot_c = gate_c,
                  to_room = castle_target, side = 'gate' }
      portals[#portals + 1] = p
      portal_at[gate_idx] = p
    end
  elseif rec.theme == 'castle' then
    place_stairs('up', 'stairs_up_ne_rise_48', false, inner)
  elseif rec.theme == 'catacombs' or rec.theme == 'royal_hall' then
    place_stairs('down', 'stairs_down_ne_recessed', false, inner)
  end
  if role.open and rec.theme ~= 'forest' then
    local feet = {}
    for i = 1, #portals do
      if portals[i].kind == 'door' then feet[#feet + 1] = portals[i].foot_idx end
    end
    if #feet >= 2 then paint_path(feet[1], feet[2]) end
  end
  -- 5: decoration, always keeping every portal reachable.
  shape_cuts = 0
  for i = 1, #room_list do
    local room = room_list[i]
    shape_cuts = shape_cuts + (rooms.decorate({
      room = room, role = kRole[room.role], portals = portals,
      floor_at = floor_at, blocked = blocked, protected_cells = protected_cells, room_at = room_at,
      floor_cells = floor_cells,
      cell_obj = cell_obj, cell_surf = cell_surf, cell_rug = cell_rug,
      cell_wall_ne = cell_wall_ne, cell_wall_nw = cell_wall_nw,
      cell_wall_se = cell_wall_se, cell_wall_sw = cell_wall_sw, cell_wallprop = cell_wallprop,
      rows = rows, cols = cols,
      index_of = index_of, path_exists = path_exists, surface_items = surface_items,
      surface_lift = kSurfaceLift, altar_lift = kAltarLift, rnd = rnd, pick = pick,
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
    local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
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
    local barred_ne = cell_wall_ne[idx] == 'wall_door_barred_edge_ne'
    local barred_nw = cell_wall_nw[idx] == 'wall_door_barred_edge_nw'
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
    for i = 1, #targets do
      local start, seen, parent = route_search(false)
      if start == nil then return false end
      local target = targets[i]
      if not seen[target] then
        local _, loose, lparent = route_search(true)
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
  if rec.enemies ~= nil then
    for i = 1, #rec.enemies do
      local s = rec.enemies[i]
      local r, c = tonumber(s.r), tonumber(s.c)
      if r ~= nil and c ~= nil and r >= oy + 1 and r <= oy + rh and c >= ox + 1 and c <= ox + rw then
        local idx = index_of(r, c)
        if floor_at[idx] ~= nil and not blocked[idx] and not protected_cells[idx] and
           portal_at[idx] == nil and combat.at[idx] == nil then
          local variant = (combat.types[s.variant] ~= nil) and s.variant or 'skeleton_unarmed'
          local info = combat.types[variant]
          local hp = tonumber(s.hp) or info.hp
          local alive = s.alive == true
          local enemy = {
            variant = variant, r = r, c = c, room = 1,
            hp = alive and hp or 0, max_hp = info.hp, dir = 'se',
            action = alive and 'idle' or 'death', anim_frame = alive and 0 or 2,
            draw_x = (c - r) * kStepX, draw_y = (c + r - 2) * kStepY,
            alive = alive, skip_turn = false,
          }
          combat.enemies[#combat.enemies + 1] = enemy
          if alive then
            combat.at[idx] = enemy
            if not path_exists() then
              combat.at[idx] = nil
              combat.enemies[#combat.enemies] = nil
            end
          end
        end
      end
    end
  elseif rec.theme ~= 'forest' and rec.theme ~= 'garden' and rec.theme ~= 'forest_deep' then
    local variants = { 'skeleton_unarmed', 'skeleton_sword', 'skeleton_axe' }
    local cells = {}
    for r = oy + 1, oy + rh do
      for c = ox + 1, ox + rw do
        local idx = index_of(r, c)
        if floor_at[idx] ~= nil and not protected_cells[idx] and not blocked[idx] and
           combat.at[idx] == nil and cell_obj[idx] == nil then
          cells[#cells + 1] = { r = r, c = c, idx = idx }
        end
      end
    end
    local want = 1
    if rec.theme == 'corridor' or rec.theme == 'castle' then want = rnd(2) end
    local made = 0
    for _ = 1, want * 5 do
      if made >= want or #cells == 0 then break end
      local cell = table.remove(cells, rnd(#cells) + 1)
      local variant = variants[rnd(3) + 1]
      local info = combat.types[variant]
      local enemy = {
        variant = variant, r = cell.r, c = cell.c, room = 1,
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
    local want = (rec.theme == 'castle' or rec.theme == 'catacombs') and 3 or 1 + rnd(2)
    if rec.theme == 'forest' or rec.theme == 'garden' or rec.theme == 'forest_deep' then want = 1
    elseif rec.theme == 'corridor' then want = rnd(2) end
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
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    es[#es + 1] = { variant = e.variant, r = e.r, c = e.c, hp = e.hp, alive = e.alive }
  end
  rec.enemies = es
  local hs = {}
  for i = 1, #combat.pickups do hs[#hs + 1] = { r = combat.pickups[i].r, c = combat.pickups[i].c } end
  rec.hearts = hs
end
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
local function choose_axis(min_bound, max_bound, view_size, margin_lo, margin_hi, player_world, keep)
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
  local candidates = tram_positions(lo, hi, step)
  if keep ~= nil and keep >= valid_lo and keep <= valid_hi then
    for i = 1, #candidates do
      if candidates[i] == keep then return keep end
    end
  end
  local best, best_dist = nil, nil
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
  cam_x = choose_axis(left, right, map_w, kBoxRight, kBoxRight, px, cam_x)
  cam_y = choose_axis(top, bottom, map_h, -kBoxTop, kBoxBottom, py, cam_y)
end
local function sync_view()
  view_room = room_of_player()
  update_camera()
end
local function ensure_ground()
  if cache.ground then return end
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
  cache.ground = true
end
local function load_levels()
  levels = {}
  last_levels_text = nil
  local text = fs.read(fs.data('levels.txt'))
  if type(text) ~= 'string' then return end
  local first = true
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do
    if line ~= '' then
      if first then
        first = false
        if line ~= 'dungeon_o_clock_levels 10' then return end
      else
        local fields = {}
        for field in (line .. '|'):gmatch('([^|]*)|') do fields[#fields + 1] = field end
        local seed, room = tonumber(fields[1]), tonumber(fields[2])
        local w, h, room_seed = tonumber(fields[4]), tonumber(fields[5]), tonumber(fields[6])
        if seed ~= nil and room ~= nil and fields[3] ~= nil and w ~= nil and h ~= nil and room_seed ~= nil then
          local rec = { seed = seed, room = room, theme = fields[3], w = w, h = h,
                        room_seed = room_seed, enemies = {}, hearts = {} }
          for item in tostring(fields[7] or ''):gmatch('[^;]+') do
            local variant, r, c, hp, alive = item:match('^([^,]+),(-?%d+),(-?%d+),(-?%d+),([01])$')
            if variant ~= nil then
              rec.enemies[#rec.enemies + 1] = { variant = variant, r = tonumber(r), c = tonumber(c),
                                                hp = tonumber(hp), alive = alive == '1' }
            end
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
end
local function save_levels()
  snapshot_current_level()
  local list = {}
  for _, rec in pairs(levels) do list[#list + 1] = rec end
  table.sort(list, function(a, b)
    if a.seed == b.seed then return a.room < b.room end
    return a.seed < b.seed
  end)
  local lines = { 'dungeon_o_clock_levels 10' }
  for i = 1, #list do
    local rec = list[i]
    local pack, pack_hearts = {}, {}
    local enemies = rec.enemies or {}
    for j = 1, #enemies do
      local e = enemies[j]
      pack[#pack + 1] = string.format('%s,%d,%d,%d,%d', e.variant, e.r, e.c, e.hp, e.alive and 1 or 0)
    end
    local hearts = rec.hearts or {}
    for j = 1, #hearts do pack_hearts[#pack_hearts + 1] = string.format('%d,%d', hearts[j].r, hearts[j].c) end
    lines[#lines + 1] = string.format('%d|%d|%s|%d|%d|%d|%s|%s', rec.seed, rec.room, rec.theme,
                                      rec.w, rec.h, rec.room_seed, table.concat(pack, ';'),
                                      table.concat(pack_hearts, ';'))
  end
  local text = table.concat(lines, '\n') .. '\n'
  if text ~= last_levels_text then
    local written, why = fs.write(fs.data('levels.txt'), text)
    if written == nil then
      local said = (type(why) == 'table') and (why.code or why.message) or why
      console.print('[dungeon_o_clock] the levels were not saved: ' .. tostring(said))
    else
      last_levels_text = text
    end
  end
end
local save_due, save_at = false, 0
local function save_game()
  save_due = false
  local done = {}
  for seed in pairs(cleared_levels) do done[#done + 1] = tostring(seed) end
  table.sort(done, function(a, b) return tonumber(a) < tonumber(b) end)
  local body = table.concat({
    kSaveFormat,
    'depth=' .. tostring(depth),
    'steps=' .. tostring(steps),
    'seed=' .. tostring(game_seed),
    'room=' .. tostring(current_room),
    'player=' .. tostring(player_r) .. ',' .. tostring(player_c),
    'size=' .. tostring(cols) .. 'x' .. tostring(rows),
    'hp=' .. tostring(combat.hp),
    'cleared=' .. tostring(cleared),
    'kills=' .. tostring(kills),
    'cleared_seeds=' .. table.concat(done, ','),
  }, '\n') .. '\n'
  local written, why = fs.write(fs.data(kGameFile), body)
  if written == nil then
    local said = (type(why) == 'table') and (why.code or why.message) or why
    console.print('[dungeon_o_clock] the game was not saved: ' .. tostring(said))
    return false
  end
  save_levels()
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
  local room = tonumber(v.room)
  if d == nil or st == nil or st < 0 or sd == nil or sd < 0 or room == nil then return false end
  local cl, kl = tonumber(v.cleared) or 0, tonumber(v.kills) or 0
  if cl < 0 or kl < 0 then return false end
  local pr, pc = tostring(v.player or ''):match('^(%d+),(%d+)$')
  pr, pc = tonumber(pr), tonumber(pc)
  if pr == nil or pc == nil or pr < 1 or pc < 1 then return false end
  local sc, sr = tostring(v.size or ''):match('^(%d+)x(%d+)$')
  sc, sr = tonumber(sc), tonumber(sr)
  depth, steps, game_seed, cleared, kills = d, st, sd, cl, kl
  cleared_levels = {}
  for seed in tostring(v.cleared_seeds or ''):gmatch('%d+') do cleared_levels[tonumber(seed)] = true end
  world = make_world(game_seed)
  if world.rooms[room] == nil then return false end
  current_room = room
  build_room(current_room)
  if sc ~= nil and (sc ~= cols or sr ~= rows) then return false end
  if pr > rows or pc > cols then return false end
  local pidx = index_of(pr, pc)
  if floor_at[pidx] == nil or blocked[pidx] or portal_at[pidx] ~= nil then return false end
  player_r, player_c = pr, pc
  player_dir = 'se'
  local hp = tonumber(v.hp)
  if hp == nil or hp < 1 then hp = combat.max_hp end
  if hp > combat.max_hp then hp = combat.max_hp end
  combat.hp = hp
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  return true
end
local function fresh_game(start_seed)
  depth, steps, cleared, kills = 1, 0, 0, 0
  cleared_levels = {}
  levels = {}
  last_levels_text = nil
  game_seed = start_seed
  if game_seed == nil then
    game_seed = (sys.time_ms() * 2654435761 + 40503) % 4294967296
  end
  if game_seed < 0 then game_seed = -game_seed end
  if game_seed == 0 then game_seed = 1 end
  world = make_world(game_seed)
  current_room = world.start
  build_room(current_room)
  player_r, player_c = entrance_r or room_list[1].cx, entrance_c or room_list[1].cy
  player_dir = 'se'
  combat.hp = combat.max_hp
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  hint = 'Follow the forest path to the castle gate.'
end
local function enter_room(room_id, from_room, message)
  snapshot_current_level()
  current_room = room_id
  build_room(room_id)
  local arrive_r, arrive_c = nil, nil
  for i = 1, #portals do
    local p = portals[i]
    if p.kind == 'door' and p.to_room == from_room then
      arrive_r, arrive_c = p.foot_r, p.foot_c
      break
    end
  end
  if arrive_r == nil then
    arrive_r, arrive_c = room_list[1].cx, room_list[1].cy
  end
  cache_reset()
  steps = 0
  player_r, player_c = arrive_r, arrive_c
  player_dir = 'se'
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  update_camera()
  map_serial = map_serial + 1
  hint = message
end
local function travel(delta, message)
  snapshot_current_level()
  if delta > 0 and not cleared_levels[game_seed] then
    cleared_levels[game_seed] = true
    cleared = cleared + 1
  end
  depth = depth + delta
  steps = 0
  game_seed = (delta > 0) and next_seed(game_seed) or prev_seed(game_seed)
  world = make_world(game_seed)
  current_room = (delta > 0) and world.start or world.exit
  build_room(current_room)
  cache_reset()
  local want_kind = (delta > 0) and 'up' or 'down'
  local placed = false
  for i = 1, #portals do
    local q = portals[i]
    if q.kind == want_kind then
      player_r, player_c = q.foot_r, q.foot_c
      placed = true
      break
    end
  end
  if not placed then
    if entrance_r ~= nil then
      player_r, player_c = entrance_r, entrance_c
    else
      player_r, player_c = room_list[1].cx, room_list[1].cy
    end
  end
  player_dir = 'se'
  combat.hp = combat.max_hp
  clear_walk()
  sync_draw_to_player()
  view_room = room_of_player()
  update_camera()
  map_serial = map_serial + 1
  hint = message
end
-- drawing
local sprite_paths = {}
local function sprite(canvas, x, y, name, w, h)
  local path = sprite_paths[name]
  if path == nil then
    path = kTiles .. name
    sprite_paths[name] = path
  end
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
            name = cell_wall_se[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
            name = cell_wall_sw[idx]
            if name ~= nil then sprite(canvas, x, y, name) end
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
local function map_row_bytes()
  return (map_w + 7) // 8
end
local function map_bytes()
  return map_row_bytes() * map_h
end
local function cache_signature()
  local theme = (room_list[1] ~= nil) and room_list[1].role or 'none'
  return string.format('dungeon_o_clock tiles %d seed=%d room=%d theme=%s size=%dx%d view=%dx%d',
    cache.version, game_seed, current_room, theme, cols, rows, map_w, map_h)
end
local function cache_write_index()
  if cache.index == nil or not cache.index:alive() then return end
  cache.index:clear()
  local body = cache.sig .. '\n'
  if #cache.keys > 0 then body = body .. table.concat(cache.keys, '\n') .. '\n' end
  cache.index:write(0, body)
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
  if cache.index == nil or not cache.index:alive() or cache.seen[key] then return end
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
local function view_key()
  return string.format('t%d_%x_%x', view_room, cam_x + 4096, cam_y + 4096)
end
cache.hit_view = function()
  local need = map_bytes()
  local key = view_key()
  local block = cache.blocks[key]
  if block ~= nil and block:alive() then
    if block:size() >= cache.header + need and (block:read(0, #cache.magic) or '') == cache.magic then
      return true
    end
    block = nil
  end
  if not cache.seen[key] or cache.index == nil or not cache.index:alive() then return false end
  block = sys.session(key, cache.header + need)
  cache.blocks[key] = block
  return block ~= nil and block:alive() and block:size() >= cache.header + need and
         (block:read(0, #cache.magic) or '') == cache.magic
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
      cache.fresh = false
      cache.touch(key)
      mark_base(block)
      return true
    end
  end
  cache.misses = cache.misses + 1
  draw_base(map_canvas)
  cache.fresh = true
  map_block = block
  map_block_bytes = block ~= nil and block:size() or 0
  map_captured = false
  if block ~= nil and block:alive() and block:size() >= cache.header + need then
    local captured = map_canvas:capture(block, cache.header, 1)
    if captured ~= nil and captured >= need and (block:write(0, cache.magic) or 0) > 0 then
      mark_base(block)
      cache_register(key)
    end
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
  local ok = canvas:blit(map_block, cache.header, x0, y0, w, h, nil, map_row_bytes(), x0, y0, 1)
  if ok == nil then
    draw_base(canvas)
  end
end
local minimap = require('minimap')
cache.draw_minimap = function(canvas)
  minimap.draw(canvas, {
    world = world, levels = levels, game_seed = game_seed, current_room = current_room,
    player_r = player_r, player_c = player_c, room = room_list[1], portals = portals,
    enemies = combat.enemies, mini = kMini, ink = kInk, paper = kPaper,
  })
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
    local x = math.floor((map_w - tw) / 2)
    local y = math.floor((map_h - lh) / 2)
    if x < 0 then x = 0 end
    if y < 0 then y = 0 end
    canvas:text(x, y, words, scale, kInk)
    return
  end
  if cache.fresh then
    cache.fresh = false
  elseif base_valid() then
    cache.blit_base(canvas)
  else
    draw_base(canvas)
  end
  cache.blit = nil
  combat.draw(canvas)
end
-- page
local function keep(widget)
  if widget ~= nil then widgets[#widgets + 1] = widget end
  return widget
end
local function release_page()
  if kMini.dialog ~= nil then
    kMini.dialog:release()
    kMini.dialog = nil
  end
  for _, widget in ipairs(widgets) do widget:release() end
  widgets = {}
  map_canvas, minimap_canvas, status_label, counters_label, hint_label, hearts_canvas = nil, nil, nil, nil, nil, nil
  combat.shown_hp = -1
  map_captured = false
  cache.fresh = false
  cache.blit = nil
  kMini.dirty = false
  kMini.clean = false
  kMini.dialog = nil
  kMini.ask_new = false
  kMini.start_new = false
  kMini.dialog_closed = false
  kMini.swallow = false
end
local function status_text()
  return string.format('Dungeon %d', depth)
end
local function update_texts()
  if status_label ~= nil then
    local text = status_text()
    if status_label.text ~= text then
      status_label.text = text
      status_label:invalidate()
    end
  end
  if hearts_canvas ~= nil and combat.shown_hp ~= combat.hp then
    combat.shown_hp = combat.hp
    hearts_canvas:invalidate()
  end
  if counters_label ~= nil then
    local text = string.format('Cleared %d  Kills %d', cleared, kills)
    if counters_label.text ~= text then
      counters_label.text = text
      counters_label:invalidate()
    end
  end
  if hint_label ~= nil then
    if hint_label.text ~= hint then
      hint_label.text = hint
      hint_label:invalidate()
    end
  end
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
  local top = kMargin + 2 * l4 + 16
  kMini.x = W - kMargin - kMini.size
  kMini.y = H - kMargin - kMini.size
  local hint_top = H - kMargin - 2 * l4
  local button_y = hint_top - 12 - kMini.button_h
  local bottom = math.min(kMini.y, button_y) - 8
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
  counters_label = keep(ui.label(W - 2 * kMargin, l4))
  if counters_label ~= nil then
    counters_label.scale = 4
    counters_label.align, counters_label.valign = 'left', 'middle'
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
        canvas:image((i - 1) * combat.heart_step, hy, kTiles .. name, hs, hs, nil, true)
      end
    end
  end
  local hint_h = 2 * l4
  local hint_w = W - 2 * kMargin - kMini.size - 12
  if hint_w < 120 then hint_w = W - 2 * kMargin end
  hint_label = keep(ui.label(hint_w, hint_h))
  if hint_label ~= nil then
    hint_label.scale = 4
    hint_label.lines = 2
    hint_label.align, hint_label.valign = 'left', 'bottom'
    hint_label.color, hint_label.background = kInk, kPaper
    hint_label:place(kMargin, H - kMargin - hint_h)
  end
  local new_button = keep(ui.button(kMini.button_w, kMini.button_h))
  if new_button ~= nil then
    new_button.framed = false
    new_button.background = kPaper
    new_button.color = 4
    if kMini.mark_face ~= nil then
      new_button:font(kMini.mark_face)
      new_button.title = kMini.mark
      new_button.scale = 5
    else
      new_button.icon = 'reboot'
    end
    new_button.on_click = function()
      if not walk.moving and not combat.busy and kMini.dialog == nil then kMini.ask_new = true end
    end
    new_button:place(kMargin, H - kMargin - hint_h - 12 - kMini.button_h)
  end
  map_canvas = ui.canvas(map_w, map_h)
  if map_canvas ~= nil then
    map_canvas:place(map_x, map_y)
    map_canvas.on_draw = function(canvas) draw_map(canvas) end
    keep(map_canvas)
  else
    console.print('[dungeon_o_clock] the map canvas was not made')
  end
  minimap_canvas = keep(ui.canvas(kMini.size, kMini.size))
  if minimap_canvas ~= nil then
    minimap_canvas:place(kMini.x, kMini.y)
    minimap_canvas.on_draw = function(canvas) cache.draw_minimap(canvas) end
  else
    console.print('[dungeon_o_clock] the minimap canvas was not made')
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
local function say_state()
  if not kProbe then return end
  console.print(string.format('[dungeon_o_clock] state depth=%d steps=%d player=%d,%d seed=%d cam=%d,%d hp=%d cleared=%d kills=%d room=%d',
    depth, steps, player_r, player_c, game_seed, cam_x, cam_y, combat.hp, cleared, kills, current_room))
end
cache.open_new_game = function()
  if kMini.dialog ~= nil then return end
  local h = math.min(320, H - 2 * kMargin)
  local card = ui.dialog(W - 2 * kMargin, h)
  if card == nil then
    console.print('[dungeon_o_clock] the new game card was not made')
    return
  end
  card.title = 'Are you sure?'
  card.text = 'The current dungeon and its saved rooms will be lost.'
  card.accept = 'New game'
  card.cancel = 'Keep'
  card.emphasis = 1
  card.choice = 1
  card:place(kMargin, math.max(kMargin, (H - h) // 2))
  card.on_accept = function(self)
    self:release()
    kMini.dialog = nil
    kMini.start_new = true
    kMini.dialog_closed = true
    kMini.swallow = true
  end
  card.on_cancel = function(self)
    self:release()
    kMini.dialog = nil
    kMini.dialog_closed = true
    kMini.swallow = true
  end
  ui.root():add(card)
  kMini.dialog = card
  ui.present(kCleanMode)
  wait_for_ink()
end
cache.start_new_game = function()
  local old_seed = game_seed
  fresh_game(nil)
  if game_seed == old_seed then
    fresh_game(next_seed((old_seed + 1099511628) % 4294967296))
  end
  combat.busy = false
  combat.queue = {}
  combat.active = nil
  loading_view = false
  cache.blit = nil
  cache.fresh = false
  cache_reset()
  sync_view()
  map_serial = map_serial + 1
  fresh_touch = false
  update_texts()
  if map_canvas ~= nil then map_canvas:invalidate() end
  if minimap_canvas ~= nil then
    minimap_canvas:invalidate()
    kMini.dirty = false
    kMini.clean = false
  end
  save_game()
  ui.present(kCleanMode)
  wait_for_ink()
  say_state()
end
local function show_loading()
  if map_canvas == nil then return end
  loading_view = true
  cache.blit = nil
  map_canvas:invalidate()
  ui.present(kFastMode)
  if kProbe then console.print('[dungeon_o_clock] loading') end
end
local function show_map(mode)
  ensure_base()
  cache.blit = nil
  if map_canvas ~= nil then map_canvas:invalidate() end
  if minimap_canvas ~= nil then
    minimap_canvas:invalidate()
    kMini.dirty = false
    kMini.clean = false
  end
  if loading_view then wait_for_ink() end
  loading_view = false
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
cache.minimap_mark = function()
  kMini.dirty = true
end
local function paint_partial(old_box, new_box, mode, wait)
  local u = box_union(old_box, new_box)
  clean_add(old_box)
  clean_add(new_box)
  if kMini.dirty and minimap_canvas ~= nil then
    minimap_canvas:invalidate()
    kMini.dirty = false
    kMini.clean = true
  end
  if map_canvas ~= nil and u ~= nil then
    local x0 = math.max(0, u[1])
    local y0 = math.max(0, u[2])
    local x1 = math.min(map_w, u[1] + u[3])
    local y1 = math.min(map_h, u[2] + u[4])
    if x1 > x0 and y1 > y0 then
      cache.blit = { x0, y0, x1, y1 }
      map_canvas:invalidate(x0, y0, x1 - x0, y1 - y0)
    end
  end
  ui.present(mode)
  if wait then wait_for_ink() end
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
local function say_layout()
  if not kProbe then return end
  count_visible_room()
  console.print(string.format('[dungeon_o_clock] minimap x=%d y=%d size=%d radius=%d',
    kMini.x, kMini.y, kMini.size, kMini.radius))
  console.print(string.format('[dungeon_o_clock] dungeon start=%d exit=%d reachable=%d',
    world.start or 0, world.exit or 0, world.exit_reachable and 1 or 0))
  console.print(string.format('[dungeon_o_clock] view x=%d y=%d w=%d h=%d cam=%d,%d step=%d,%d anchor=%d,%d',
    map_x, map_y, map_w, map_h, cam_x, cam_y, kStepX, kStepY, kAnchorX, kAnchorY))
  local theme = (room_list[1] ~= nil) and room_list[1].role or 'none'
  console.print(string.format('[dungeon_o_clock] level depth=%d seed=%d room=%d theme=%s cols=%d rows=%d floor=%d visible=%d connected=%d',
    depth, game_seed, current_room, theme, cols, rows, floor_count, last_visible, map_connected and 1 or 0))
  console.print(string.format('[dungeon_o_clock] shape carved=%d', shape_cuts))
  local sr = world.rooms[world.start or 1]
  local er = world.rooms[world.exit or 1]
  if sr ~= nil and er ~= nil then
    console.print(string.format('[dungeon_o_clock] plan rooms=%d corridors=%d start_size=%dx%d exit_size=%dx%d',
      #world.rooms, world.corridors or 0, sr.w, sr.h, er.w, er.h))
  end
  local doors, rich, gardens = 0, 0, 0
  for i = 1, #world.rooms do
    local r = world.rooms[i]
    doors = doors + #r.door_list
    if r.grid_col ~= nil and #r.door_list > 2 then rich = rich + 1 end
    if r.role == 'castle_garden' or r.role == 'abbey_garden' then gardens = gardens + 1 end
  end
  console.print(string.format('[dungeon_o_clock] network doors=%d rich=%d gardens=%d', doors, rich, gardens))
  local path_tiles, castle_tiles = 0, 0
  for i = 1, #floor_cells do
    local name = floor_at[floor_cells[i]] or ''
    if name:find('path_dirt', 1, true) then path_tiles = path_tiles + 1
    elseif name:find('ground_cobblestone', 1, true) then castle_tiles = castle_tiles + 1 end
  end
  console.print(string.format('[dungeon_o_clock] forest path=%d castle=%d', path_tiles, castle_tiles))
  local chars = {}
  for r = 1, rows do
    for c = 1, cols do
      local idx = index_of(r, c)
      local ch
      if floor_at[idx] == nil then ch = '_'
      elseif idx == entrance_idx then ch = 'E'
      elseif portal_at[idx] ~= nil then
        local kind = portal_at[idx].kind
        ch = (kind == 'door') and 'D' or ((kind == 'up') and 'U' or 'X')
      elseif blocked[idx] then ch = 'o'
      else ch = '.' end
      chars[#chars + 1] = ch
    end
  end
  console.print('[dungeon_o_clock] grid ' .. table.concat(chars))
  for i = 1, #portals do
    local p = portals[i]
    console.print(string.format('[dungeon_o_clock] portal %s %d,%d foot=%d,%d to=%d',
      p.kind, p.r, p.c, p.foot_r, p.foot_c, p.to_room or 0))
  end
  console.print(string.format('[dungeon_o_clock] cache hit=%d miss=%d', cache.hits, cache.misses))
  combat.say()
  say_state()
end
local function find_path(target_r, target_c)
  local start = index_of(player_r, player_c)
  local target = index_of(target_r, target_c)
  if target == start or blocked[target] or combat.at[target] ~= nil then return nil end
  local target_portal = portal_at[target]
  local target_foot = target_portal and target_portal.foot_idx or nil
  local parent = {}
  local seen = { [start] = true }
  local queue = { start }
  local head = 1
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    if at == target then break end
    if portal_at[at] == nil then
      local r = (at - 1) // cols + 1
      local c = (at - 1) % cols + 1
      for i = 1, 4 do
        local dr, dc = dirs[i][1], dirs[i][2]
        local nr, nc = r + dr, c + dc
        if is_floor(nr, nc) then
          local n = index_of(nr, nc)
          if not seen[n] and not blocked[n] and combat.at[n] == nil then
            local ok
            if portal_at[n] ~= nil then
              ok = (n == target and at == target_foot)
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
  if hint ~= kDefaultHint then hint = kDefaultHint end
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
    cache.minimap_mark()
    steps = steps + 1
    local old_cam_x, old_cam_y = cam_x, cam_y
    local arrived_idx = index_of(player_r, player_c)
    local heart = combat.pickup_at[arrived_idx]
    if heart ~= nil and combat.hp < combat.max_hp then
      combat.hp = combat.hp + 1
      combat.pickup_at[arrived_idx] = nil
      for i = 1, #combat.pickups do
        if combat.pickups[i] == heart then
          table.remove(combat.pickups, i)
          break
        end
      end
      hint = 'A heart restores one life.'
      update_texts()
    end
    local portal = portal_at[arrived_idx]
    if portal ~= nil then
      show_loading()
      clear_walk()
      if portal.kind == 'door' then
        local from_room = current_room
        enter_room(portal.to_room, from_room, 'A new room opens.')
      elseif portal.kind == 'up' then
        travel(-1, 'You go up a level.')
      else
        travel(1, 'A new dungeon opens.')
      end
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
        if not cache.hit_view() then show_loading() end
        update_texts()
        show_map(kCleanMode)
        walk.shown_box = current_box()
        clean_add(walk.shown_box)
        setup_step()
      else
        clean_add(current_box())
        setup_step()
      end
      return
    end
    walk.moving = false
    walk.path = nil
    walk.index = 0
    walk.frame = 0
    walk.action = 'idle'
    save_due, save_at = true, now + 1200
    if full then
      map_serial = map_serial + 1
      walk.clean = nil
      if not cache.hit_view() then show_loading() end
      update_texts()
      show_map(kCleanMode)
    else
      clean_add(current_box())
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
local function portal_for_tap(idx)
  local p = portal_at[idx]
  if p ~= nil then return p end
  for i = 1, #portals do
    local q = portals[i]
    if q.foot_idx == idx then return q end
  end
  return nil
end
local function tap_map(x, y)
  if walk.moving or combat.busy then return end
  local r, c = cell_at(x, y)
  if r == nil then return end
  local idx = index_of(r, c)
  local portal = portal_for_tap(idx)
  if portal ~= nil then
    r, c, idx = portal.r, portal.c, portal.idx
  end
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
        if combat.at[nidx] == nil and not blocked[nidx] and portal_at[nidx] == nil then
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
-- combat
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
  for i = 1, #combat.pickups do
    local p = combat.pickups[i]
    if room_at[p.idx] == view_room then
      local wx, wy = (p.c - p.r) * kStepX, (p.c + p.r - 2) * kStepY
      local px, py = wx - cam_x, wy - cam_y - 8
      if px + 24 > 0 and px - 24 < map_w and py + 18 > 0 and py - 30 < map_h then
        canvas:disc(px, py, 22, kPaper)
        canvas:circle(px, py, 22, kInk)
        sprite(canvas, px - 16, py - 16, 'heart_full', 32, 32)
      end
    end
  end
  local list = {}
  local first_wy, first_wx = nil, nil
  local function add_char(wx, wy, name)
    local item = { wx = wx, wy = wy, rank = 100, name = name, char = true }
    list[#list + 1] = item
    if first_wy == nil or wy < first_wy or (wy == first_wy and wx < first_wx) then
      first_wy, first_wx = wy, wx
    end
  end
  add_char(walk.draw_x, walk.draw_y, combat.player_sprite())
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if room_at[index_of(e.r, e.c)] == view_room then
      add_char(e.draw_x, e.draw_y, combat.enemy_sprite(e))
    end
  end
  local function add_static(wx, wy, rank, name, sx, sy)
    if first_wy == nil then return end
    local after = wy > first_wy or
                  (wy == first_wy and (wx > first_wx or (wx == first_wx and rank > 100)))
    if after then
      list[#list + 1] = { wx = wx, wy = wy, rank = rank, name = name, sx = sx, sy = sy }
    end
  end
  for sum = 2, cols + rows do
    local cmin = math.max(1, sum - rows)
    local cmax = math.min(cols, sum - 1)
    for c = cmin, cmax do
      local r = sum - c
      local idx = index_of(r, c)
      if room_at[idx] == view_room and floor_at[idx] ~= nil and portal_at[idx] == nil then
        local wx, wy = (c - r) * kStepX, (c + r - 2) * kStepY
        local name = cell_wall_ne[idx]
        if name ~= nil then add_static(wx, wy, 10, name, -kAnchorX, -kAnchorY) end
        name = cell_wall_nw[idx]
        if name ~= nil then add_static(wx, wy, 20, name, -kAnchorX, -kAnchorY) end
        name = cell_wallprop[idx]
        if name ~= nil then add_static(wx, wy, 30, name, -kAnchorX, -kAnchorY) end
        name = cell_obj[idx]
        if name ~= nil then add_static(wx, wy, 40, name, -kAnchorX, -kAnchorY) end
        local surface = cell_surf[idx]
        if surface ~= nil then
          for j = 1, #surface do
            local item = surface[j]
            add_static(wx, wy, 50 + j, item.name, item.ox - kAnchorX, item.oy - item.lift - kAnchorY)
          end
        end
        name = cell_wall_se[idx]
        if name ~= nil then add_static(wx, wy, 110, name, -kAnchorX, -kAnchorY) end
        name = cell_wall_sw[idx]
        if name ~= nil then add_static(wx, wy, 111, name, -kAnchorX, -kAnchorY) end
      end
    end
  end
  table.sort(list, function(a, b)
    if a.wy ~= b.wy then return a.wy < b.wy end
    if a.wx ~= b.wx then return a.wx < b.wx end
    return a.rank < b.rank
  end)
  for i = 1, #list do
    local it = list[i]
    local cx, cy = it.wx - cam_x, it.wy - cam_y
    if it.char then
      if cx + char.x > 0 and cx - char.x < map_w and cy + (char.h - char.y) > 0 and cy - char.y < map_h then
        sprite(canvas, cx - char.x, cy - char.y, it.name, char.w, char.h)
      end
    elseif cell_in_view(cx, cy) then
      sprite(canvas, cx + it.sx, cy + it.sy, it.name)
    end
  end
end
combat.say = function()
  if not kProbe then return end
  console.print(string.format('[dungeon_o_clock] combat hp=%d enemies=%d hearts=%d',
    combat.hp, #combat.enemies, #combat.pickups))
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    console.print(string.format('[dungeon_o_clock] enemy %s %d,%d hp=%d alive=%d',
      e.variant, e.r, e.c, e.hp, e.alive and 1 or 0))
  end
end
combat.enemy_dir = function(e, tr, tc)
  local dr, dc = tr - e.r, tc - e.c
  if dc == 1 then return 'se' elseif dc == -1 then return 'nw' elseif dr == 1 then return 'sw' else return 'ne' end
end
combat.player_dir_to = function(tr, tc)
  local dr, dc = tr - player_r, tc - player_c
  if dc == 1 then return 'se' elseif dc == -1 then return 'nw' elseif dr == 1 then return 'sw' else return 'ne' end
end
combat.queue = {}
combat.active = nil
combat.enqueue = function(task) combat.queue[#combat.queue + 1] = task end
combat.run_fn = function(fn) combat.enqueue({ fn = fn }) end
combat.clean_task = function(done) combat.enqueue({ clean = true, done = done }) end
combat.player_anim = function(action, frames, hold, done)
  combat.enqueue({ player = true, action = action, frames = frames, hold = hold, done = done })
end
combat.enemy_anim = function(e, action, frames, hold, done)
  combat.enqueue({ enemy = e, action = action, frames = frames, hold = hold, done = done })
end
combat.enemy_move = function(e, nr, nc, done)
  combat.enqueue({ move_enemy = e, nr = nr, nc = nc, done = done })
end
combat.anim_box = function(task)
  if task.player then return current_box() end
  return combat.enemy_box(task.enemy)
end
combat.anim_set = function(task, index)
  local value = task.frames[index]
  if task.player then
    walk.action = task.action
    walk.frame = value
  else
    task.enemy.action = task.action
    task.enemy.anim_frame = value
  end
end
combat.anim_finish = function(task)
  if not task.hold then
    if task.player then
      walk.action = 'idle'
      walk.frame = 0
    else
      task.enemy.action = 'idle'
      task.enemy.anim_frame = 0
    end
  end
  clean_add(task.prev)
  combat.active = nil
  if task.done ~= nil then task.done() end
end
combat.anim_start = function(task, now)
  task.index = 1
  combat.anim_set(task, 1)
  local box = combat.anim_box(task)
  task.prev = box
  clean_add(box)
  paint_partial(box, box, kFastMode, false)
  if #task.frames <= 1 then
    combat.anim_finish(task)
    return
  end
  task.next_time = now + kAnimFrameMs
  combat.active = task
end
combat.anim_step = function(task, now)
  task.index = task.index + 1
  combat.anim_set(task, task.index)
  local box = combat.anim_box(task)
  local prev = task.prev
  task.prev = box
  paint_partial(prev, box, kFastMode, false)
  if task.index >= #task.frames then
    combat.anim_finish(task)
    return
  end
  task.next_time = now + kAnimFrameMs
end
combat.move_start = function(task)
  local e = task.move_enemy
  local old_box = combat.enemy_box(e)
  local old_idx = index_of(e.r, e.c)
  local to_x, to_y = cell_world(task.nr, task.nc)
  e.dir = combat.enemy_dir(e, task.nr, task.nc)
  e.action = 'walk'
  e.anim_frame = 1
  e.draw_x, e.draw_y = to_x, to_y
  e.r, e.c = task.nr, task.nc
  combat.at[old_idx] = nil
  combat.at[index_of(e.r, e.c)] = e
  cache.minimap_mark()
  local new_box = combat.enemy_box(e)
  clean_add(old_box)
  clean_add(new_box)
  paint_partial(old_box, new_box, kFastMode, false)
  e.action = 'idle'
  e.anim_frame = 0
  clean_add(new_box)
  if task.done ~= nil then task.done() end
end
combat.start_clean = function()
  if combat.hp > 0 then update_texts() end
  if (kMini.dirty or kMini.clean) and minimap_canvas ~= nil then
    minimap_canvas:invalidate()
    kMini.dirty = false
    kMini.clean = false
  end
  local c = walk.clean
  walk.clean = nil
  if map_canvas ~= nil and c ~= nil then
    cache.blit = { c[1], c[2], c[3], c[4] }
    map_canvas:invalidate(c[1], c[2], c[3] - c[1], c[4] - c[2])
  end
  if cache.page_has_damage() then
    ui.present(kCleanMode)
    return true
  end
  return false
end
combat.queue_run = function(now)
  if combat.active ~= nil then
    if not ui.idle() then return end
    if combat.active.wait_ink then
      local done = combat.active.done
      combat.active = nil
      if done ~= nil then done() end
      return
    end
    if now < combat.active.next_time then return end
    combat.anim_step(combat.active, now)
    return
  end
  while #combat.queue > 0 do
    local task = combat.queue[1]
    if task.fn ~= nil then
      table.remove(combat.queue, 1)
      task.fn()
    elseif task.clean then
      if not ui.idle() then return end
      table.remove(combat.queue, 1)
      if combat.start_clean() then
        combat.active = { wait_ink = true, done = task.done }
      elseif task.done ~= nil then
        task.done()
      end
      if combat.active ~= nil then return end
    elseif task.move_enemy ~= nil then
      if not ui.idle() then return end
      table.remove(combat.queue, 1)
      combat.move_start(task)
    else
      if not ui.idle() then return end
      table.remove(combat.queue, 1)
      combat.anim_start(task, now)
      if combat.active ~= nil then return end
    end
  end
end
combat.update = function(now)
  combat.queue_run(now)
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
  local kept = {}
  for key, rec in pairs(levels) do
    if rec.seed ~= game_seed then kept[key] = rec end
  end
  levels = kept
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
  save_game()
  if not cache.hit_view() then show_loading() end
  update_texts()
  show_map(kCleanMode)
  say_state()
end
combat.finish_enemy_turn = function()
  combat.clean_task(function()
    combat.busy = false
    if kProbe then console.print(string.format('[dungeon_o_clock] combat hp=%d', combat.hp)) end
  end)
end
combat.start_enemy_turn = function()
  local function act_next(i)
    while i <= #combat.enemies do
      local e = combat.enemies[i]
      local pidx = index_of(player_r, player_c)
      local proom = room_at[pidx]
      if combat.hp > 0 and e.alive and room_at[index_of(e.r, e.c)] == proom then
        if e.skip_turn then
          e.skip_turn = false
        else
          local eidx = index_of(e.r, e.c)
          local dr, dc = e.r - player_r, e.c - player_c
          if math.abs(dr) + math.abs(dc) == 1 and can_cross(pidx, eidx, dr, dc) then
            e.dir = combat.enemy_dir(e, player_r, player_c)
            combat.enemy_anim(e, 'attack', { 0, 2 }, false, function()
              local info = combat.types[e.variant]
              combat.hp = combat.hp - ((info ~= nil) and info.damage or 1)
              player_dir = combat.player_dir_to(e.r, e.c)
              if combat.hp > 0 then
                combat.player_anim('hit', { 0 }, false, function() act_next(i + 1) end)
              else
                combat.player_anim('death', { 0, 2 }, true, function()
                  combat.clean_task(function()
                    combat.busy = false
                    combat.restart_after_death()
                  end)
                end)
              end
            end)
            return
          else
            local dist = math.abs(dr) + math.abs(dc)
            if dist <= 6 then
              local nr, nc = combat.step_toward(e, player_r, player_c)
              if nr ~= nil then
                combat.enemy_move(e, nr, nc, function() act_next(i + 1) end)
                return
              end
            end
          end
        end
      end
      i = i + 1
    end
    combat.finish_enemy_turn()
  end
  act_next(1)
end
combat.attack_enemy = function(e)
  if combat.busy or e == nil or not e.alive then return end
  combat.busy = true
  player_dir = combat.player_dir_to(e.r, e.c)
  combat.player_anim('attack', { 0, 2 }, false, function()
    e.dir = combat.enemy_dir(e, player_r, player_c)
    e.hp = e.hp - 1
    if e.hp <= 0 then
      e.alive = false
      e.skip_turn = false
      combat.at[index_of(e.r, e.c)] = nil
      kills = kills + 1
      cache.minimap_mark()
      combat.enemy_anim(e, 'death', { 0, 2 }, true)
    else
      e.skip_turn = true
      combat.enemy_anim(e, 'hit', { 0 }, false)
    end
    combat.run_fn(function()
      if kProbe then console.print(string.format('[dungeon_o_clock] attack %s %d,%d hp=%d',
        e.variant, e.r, e.c, e.hp)) end
      say_state()
      combat.start_enemy_turn()
    end)
  end)
end
combat.enemy_turn = function()
  if combat.busy then return end
  combat.busy = true
  combat.start_enemy_turn()
end
combat.auto_attack = function()
  if combat.busy or walk.moving or combat.hp <= 0 then return end
  local here = index_of(player_r, player_c)
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if e.alive then
      local dr, dc = e.r - player_r, e.c - player_c
      if math.abs(dr) + math.abs(dc) == 1 and can_cross(here, index_of(e.r, e.c), dr, dc) then
        combat.attack_enemy(e)
        return
      end
    end
  end
end
-- app
local function boot()
  ensure_ground()
  load_shape()
  load_levels()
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
  walk.clean = nil
  build_page()
  cache_reset()
  sync_view()
  show_map(kCleanMode)
  say_layout()
end
local function leave()
  save_game()
  save_shape()
  cache_write_index()
end
on_pause = leave
on_save = leave
on_close = leave
boot()
while true do
  local gesture = touch.gesture()
  while gesture ~= nil do
    local kind_name = gesture.kind
    local gx, gy = gesture.x or 0, gesture.y or 0
    if not kMini.swallow and kMini.dialog == nil and kind_name == 'tap' and not walk.moving then
      if fresh_touch then
        fresh_touch = false
        if cache.page_has_damage() then
          ui.present(kCleanMode)
          wait_for_ink()
        end
      end
      tap_map(gx, gy)
    end
    gesture = touch.gesture()
  end
  kMini.swallow = false
  if kMini.ask_new then
    kMini.ask_new = false
    cache.open_new_game()
  end
  if kMini.start_new then
    kMini.start_new = false
    kMini.dialog_closed = false
    cache.start_new_game()
  elseif kMini.dialog_closed then
    kMini.dialog_closed = false
    if map_canvas ~= nil then map_canvas:invalidate() end
    ui.present(kCleanMode)
    wait_for_ink()
  end
  if kMini.dialog == nil then
    local now = sys.time_ms()
    combat.update(now)
    update_walk(now)
    combat.auto_attack()
    if save_due and now >= save_at then save_game() end
  end
  sys.delay(20):await()
end
