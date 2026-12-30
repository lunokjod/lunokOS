-- **The visions** (30/12/2026, the owner: *«Que son les visions? escenes animátiques a les localitzacions del joc on
-- el jugador no es present. Suceeixen dialegs, personatges movent-se entre sales. Lluites...»* and *«Les visions no
-- han de ser de text, ha de veure's la sala on succeix l'acció, però la camera segueix a un NPC mentre succeix»*):
-- while the knight stands still, or when the bell of the hour turns, the page becomes a room of the dungeon —the
-- floor and the walls of the zone, the people of the room— and the camera walks after one of them across the room.
-- No word is written: the scene is the tiles and the figures. It lasts a few seconds and the room where the knight
-- is comes back as it was, the run going on.

local kRole = require('roles')
local sprites = require('sprites')

local M = {}

M.still_ms = 60 * 1000   -- the knight still for a minute before a vision may come
M.rest_ms = 40000        -- the least time between two visions
M.duration_ms = 12000    -- how long a vision stays on the glass
M.step_ms = 900          -- a cell crossing of the figures of the scene
M.frame_ms = 300         -- one paint of the scene

local kStepX, kStepY = 64, 32
local kSceneCols, kSceneRows = 8, 5
local kFarmer = 'npc_farmer'

local state = {
  control = nil, scene = nil, frame = 0, frame_at = 0, next_frame = 0, last_end = nil, last_hour = nil,
  cell = nil, still_since = nil, mini = nil, seed = 0,
}

local function now_ms()
  return (sys ~= nil and sys.time_ms ~= nil) and sys.time_ms() or 0
end

local function hash(a, b)
  local h = ((tonumber(a) or 0) % 2147483647) * 17 + 7
  h = (h + (tonumber(b) or 0) * 131) % 2147483647
  return (h * 1103515245 + 12345) % 2147483647
end

local function one_of(list, n)
  if list == nil or #list == 0 then return nil end
  return list[(math.abs(n) % #list) + 1]
end

-- **The floor of the scene**: the names the room of the knight is drawn with, so the vision is a room of this
-- dungeon and not a picture of another game. A room whose zone is open —the wood, the gardens— has no wall to stand
-- on and none is drawn.
local function room_floors(ctx)
  local out, seen = {}, {}
  local floor_at, room_at, index_of = ctx.floor_at, ctx.room_at, ctx.index_of
  if floor_at ~= nil and index_of ~= nil then
    for r = 1, ctx.rows or 0 do
      for c = 1, ctx.cols or 0 do
        local idx = index_of(r, c)
        local name = floor_at[idx]
        if name ~= nil and (room_at == nil or room_at[idx] == ctx.view_room) and not seen[name] then
          seen[name] = true
          out[#out + 1] = name
        end
      end
    end
  end
  if #out == 0 then
    local role = ctx.theme ~= nil and kRole[ctx.theme] or nil
    if role ~= nil and role.floors ~= nil then
      for i = 1, #role.floors do out[#out + 1] = role.floors[i] end
    elseif role ~= nil and role.floor ~= nil then
      out[1] = role.floor
    end
  end
  return out
end

local function scene_walls(ctx)
  local role = ctx.theme ~= nil and kRole[ctx.theme] or nil
  if role == nil or role.open or role.walls == nil then return nil end
  return role.walls
end

-- **The people of the scene**: the ones of the room where the knight is, so the vision is about faces he can meet.
-- The first is the one the camera follows, and the second is another person or, in a room with none, a beast.
local function room_people(ctx, seed)
  local people, beasts = {}, {}
  for i = 1, #(ctx.enemies or {}) do
    local e = ctx.enemies[i]
    if e.alive and e.variant ~= nil then
      if e.variant:sub(1, 4) == 'npc_' then people[#people + 1] = e.variant
      else beasts[#beasts + 1] = e.variant end
    end
  end
  local known = {}
  local function sprite_base(variant)
    if known[variant] == nil then
      local ok, script = pcall(require, 'script')
      local base = ok and script ~= nil and script.sprite_base ~= nil and script.sprite_base(variant) or nil
      known[variant] = base or variant
    end
    return known[variant]
  end
  local first = one_of(people, seed) or kFarmer
  local second = nil
  if #people > 1 then
    second = one_of(people, seed + 1)
    if second == first then second = one_of(people, seed + 2) end
  elseif #beasts > 0 then
    second = one_of(beasts, seed)
  end
  return sprite_base(first), second ~= nil and sprite_base(second) or nil
end

-- **The way of a figure**: the cells of a diagonal walk across the room, one cell after another.
local function diagonal_path(from_r, from_c, to_r, to_c)
  local cells = { { r = from_r, c = from_c } }
  local r, c = from_r, from_c
  while r ~= to_r or c ~= to_c do
    if r ~= to_r then r = r + ((to_r > r) and 1 or -1) else c = c + ((to_c > c) and 1 or -1) end
    cells[#cells + 1] = { r = r, c = c }
    if r ~= to_r and c ~= to_c then
      c = c + ((to_c > c) and 1 or -1)
      cells[#cells + 1] = { r = r, c = c }
    end
  end
  return cells
end

local function dir_of(from_r, from_c, to_r, to_c)
  if to_c == from_c + 1 then return 'se' end
  if to_c == from_c - 1 then return 'nw' end
  if to_r == from_r + 1 then return 'sw' end
  return 'ne'
end

-- **The scene of a vision**: a room of the dungeon with its floor and its walls, and the figures that walk it.
local function make_scene(ctx, kind, seed)
  local cols, rows = kSceneCols, kSceneRows
  local floors = room_floors(ctx)
  local scene = { cols = cols, rows = rows, kind = kind, seed = seed,
    floors = {}, walls_ne = {}, walls_nw = {}, actors = {}, cam_x = 0, cam_y = 0 }
  for r = 1, rows do
    for c = 1, cols do
      local idx = (r - 1) * cols + c
      scene.floors[idx] = one_of(floors, hash(seed, idx * 7)) or 'floor_grass'
    end
  end
  local walls = scene_walls(ctx)
  if walls ~= nil then
    for r = 1, rows do
      for c = 1, cols do
        local idx = (r - 1) * cols + c
        if r == 1 and c == 1 then
          scene.walls_ne[idx] = 'wall_corner'
        elseif r == 1 then
          scene.walls_ne[idx] = one_of(walls.ne, hash(seed, idx * 11))
        elseif c == 1 then
          scene.walls_nw[idx] = one_of(walls.nw, hash(seed, idx * 13))
        end
      end
    end
  end
  local first, second = room_people(ctx, seed)
  scene.actors[1] = { base = first, cells = diagonal_path(rows, 2, 1, cols - 1) }
  if second ~= nil then
    scene.actors[2] = { base = second, cells = diagonal_path(1, cols - 1, rows, 2) }
  end
  for i = 1, #scene.actors do
    local a = scene.actors[i]
    a.at, a.t = 1, 0
    local to = a.cells[2]
    a.dir = (to ~= nil) and dir_of(a.cells[1].r, a.cells[1].c, to.r, to.c) or 'se'
    a.wx, a.wy = (a.cells[1].c - a.cells[1].r) * kStepX, (a.cells[1].c + a.cells[1].r - 2) * kStepY
  end
  scene.min_x, scene.max_x = (1 - rows) * kStepX, (cols - 1) * kStepX
  scene.max_y = (cols + rows - 2) * kStepY
  return scene
end

local function place_actors(scene)
  for i = 1, #scene.actors do
    local a = scene.actors[i]
    local from = a.cells[a.at]
    local to = a.cells[a.at + 1] or a.cells[a.at]
    local fx, fy = (from.c - from.r) * kStepX, (from.c + from.r - 2) * kStepY
    local tx, ty = (to.c - to.r) * kStepX, (to.c + to.r - 2) * kStepY
    a.wx, a.wy = fx + (tx - fx) * a.t, fy + (ty - fy) * a.t
    a.moving = (a.cells[a.at + 1] ~= nil)
  end
end

-- **The camera walks after the first figure**: it is centred on him and kept inside the room, so the room scrolls
-- while he goes.
local function follow_camera(scene, w, h)
  local a = scene.actors[1]
  if a == nil then return 0, 0 end
  local x = math.floor(a.wx - w // 2)
  local y = math.floor(a.wy - h // 2 + 90)
  local left, right = scene.min_x - 96, scene.max_x + 96
  local top, bottom = -180, scene.max_y + 180
  if right - left <= w then x = left + ((right - left) - w) // 2
  else
    if x < left then x = left end
    if x > right - w then x = right - w end
  end
  if bottom - top <= h then y = top + ((bottom - top) - h) // 2
  else
    if y < top then y = top end
    if y > bottom - h then y = bottom - h end
  end
  scene.cam_x, scene.cam_y = x, y
  return x, y
end

local function paint(canvas)
  local scene = state.scene
  if scene == nil then return end
  local w, h = scene.w, scene.h
  local cam_x, cam_y = follow_camera(scene, w, h)
  canvas:clear(15)
  canvas:rect(0, 0, w, 2, 0)
  canvas:rect(0, h - 2, w, 2, 0)
  canvas:rect(0, 0, 2, h, 0)
  canvas:rect(w - 2, 0, 2, h, 0)
  for sum = 2, scene.cols + scene.rows do
    local cmin = math.max(1, sum - scene.rows)
    local cmax = math.min(scene.cols, sum - 1)
    for c = cmax, cmin, -1 do
      local r = sum - c
      local idx = (r - 1) * scene.cols + c
      local wx, wy = (c - r) * kStepX - cam_x, (c + r - 2) * kStepY - cam_y
      local floor = scene.floors[idx]
      if floor ~= nil then sprites.tile(canvas, wx, wy, floor, w, h) end
      local ne = scene.walls_ne[idx]
      if ne ~= nil then sprites.tile(canvas, wx, wy, ne, w, h) end
      local nw = scene.walls_nw[idx]
      if nw ~= nil then sprites.tile(canvas, wx, wy, nw, w, h) end
    end
  end
  local order = {}
  for i = 1, #scene.actors do
    local a = scene.actors[i]
    local frame = a.moving and (state.frame % 2) or 0
    order[#order + 1] = { wy = a.wy, name = a.base .. ((a.moving and '_walk_' or '_idle_') .. a.dir .. '_' .. frame),
                          wx = math.floor(a.wx - cam_x), py = math.floor(a.wy - cam_y) }
  end
  if #order == 2 and order[2].wy < order[1].wy then order[1], order[2] = order[2], order[1] end
  for i = 1, #order do sprites.tile(canvas, order[i].wx, order[i].py, order[i].name, w, h) end
  local left = scene.ends - now_ms()
  local total = math.max(1, scene.ends - scene.starts)
  local done = math.max(0, math.min(total, total - left))
  local bar = (w - 48) * done // total
  if bar > 0 then canvas:rect(24, h - 20, bar, 5, 0) end
end

local function close(mini)
  local ctrl = state.control
  state.control, state.scene = nil, nil
  if ctrl ~= nil then ctrl:release() end
  local m = mini or state.mini
  if m ~= nil and m.item_changed ~= nil then m.item_changed(nil) end
end

-- **A vision comes in**: the page of the room is covered by the scene, the figures walk it and the vision closes
-- itself when its time is out, leaving the room where the knight is exactly as it was.
function M.play(mini, ctx, kind)
  if state.control ~= nil then return false end
  local caps = ui.caps()
  local w = (caps ~= nil and caps.width) or 540
  local h = (caps ~= nil and caps.height) or 892
  -- **The scene is a panel and not the whole glass**: a `du` of seven eighths of the page goes up as a `gc16`
  -- (`docs/50`), and a full refresh at every frame of the vision is a blink and a ghost. The panel keeps a third of
  -- the page clear, so the frames of the scene are partial updates of the ink.
  local pw, ph = math.min(w - 32, 508), math.min(h - 180, 720)
  local px, py = (w - pw) // 2, (h - ph) // 2
  local ctrl = ui.control(pw, ph)
  if ctrl == nil then return false end
  state.seed = (state.seed + 1) * 131 + (ctx ~= nil and (ctx.seed or 0) or 0) % 997
  local now = now_ms()
  local scene = make_scene(ctx, kind or 'idle', state.seed)
  scene.w, scene.h = pw, ph
  scene.starts, scene.ends = now, now + M.duration_ms
  place_actors(scene)
  state.scene, state.frame = scene, 0
  state.frame_at, state.next_frame = now, now + M.frame_ms
  state.control, state.mini = ctrl, mini
  ctrl.focusable = false
  ctrl.on_draw = function(canvas) paint(canvas) end
  ctrl:place(px, py)
  ctrl:invalidate()
  ui.present('du')
  return true
end

function M.active()
  return state.control ~= nil
end

-- **The scene on the glass** (the tests and the probe read it): the room, its figures and where the camera is.
function M.scene()
  return state.scene
end

local function danger_near(ctx)
  local enemies = ctx ~= nil and ctx.enemies or nil
  if enemies == nil or ctx.player_r == nil or ctx.player_c == nil then return false end
  for i = 1, #enemies do
    local e = enemies[i]
    if e.alive and e.neutral ~= true then
      local d = math.abs(e.r - ctx.player_r) + math.abs(e.c - ctx.player_c)
      if d <= 5 then return true end
    end
  end
  return false
end

-- **The life of the scene**: the figures cross their cells and the page is painted again, and at the end the room
-- comes back.
function M.tick(mini, ctx)
  local now = now_ms()
  if state.control ~= nil then
    local scene = state.scene
    if now >= scene.ends then
      close(mini)
      state.last_end = now
      return true
    end
    if mini ~= nil then mini.swallow = true end
    local dt = math.max(0, now - state.frame_at)
    state.frame_at = now
    for i = 1, #scene.actors do
      local a = scene.actors[i]
      if a.cells[a.at + 1] ~= nil then
        a.t = a.t + dt / M.step_ms
        while a.t >= 1 do
          if a.cells[a.at + 1] == nil then a.t = 0 break end
          a.at = a.at + 1
          a.t = a.t - 1
          local next_cell = a.cells[a.at + 1]
          if next_cell ~= nil then
            a.dir = dir_of(a.cells[a.at].r, a.cells[a.at].c, next_cell.r, next_cell.c)
          end
        end
      end
    end
    place_actors(scene)
    if now >= state.next_frame then
      state.frame = state.frame + 1
      state.next_frame = now + M.frame_ms
      if state.control ~= nil then
        state.control:invalidate()
        ui.present('du')
      end
    end
    return true
  end
  if mini == nil or ctx == nil or mini.item_ctx == nil then return false end
  if mini.map_view or mini.settings_view or mini.diary_view then return false end
  if ctx.combat ~= nil and (ctx.combat.hp == nil or ctx.combat.hp <= 0) then return false end
  if ctx.combat ~= nil and ctx.combat.busy then return false end
  -- **The bell of the hour**: the routine of the house turns, and the vision is the change of a duty.
  if mini.hour ~= nil and state.last_hour ~= nil and mini.hour ~= state.last_hour then
    state.last_hour = mini.hour
    if not danger_near(ctx) and (state.last_end == nil or now - state.last_end >= M.rest_ms) then
      return M.play(mini, ctx, 'hour')
    end
  end
  state.last_hour = mini.hour or state.last_hour
  -- **The knight still**: a minute in the same cell of the room and a vision may come.
  local cell = tostring(ctx.player_r) .. ',' .. tostring(ctx.player_c) .. ',' .. tostring(ctx.seed)
  if state.cell ~= cell then
    state.cell, state.still_since = cell, now
    return false
  end
  if state.still_since == nil then state.still_since = now end
  if now - state.still_since >= M.still_ms and not danger_near(ctx) and
     (state.last_end == nil or now - state.last_end >= M.rest_ms) then
    if M.play(mini, ctx, 'idle') then
      state.still_since = now
      return true
    end
  end
  return false
end

function M.new_run()
  state.last_end, state.last_hour, state.cell, state.still_since = nil, nil, nil, nil
  state.seed = 0
  if state.control ~= nil then close(state.mini) end
end

return M
