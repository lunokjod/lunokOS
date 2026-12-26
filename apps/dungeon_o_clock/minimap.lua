local M = {}

local anchors = require('tile_anchors')

local root_canvas = {
  clear = function(_, level) return ui.clear(level or 15) end,
  rect = function(_, x, y, w, h, level) return ui.rect(x, y, w, h, level or 0) end,
  line = function(_, x0, y0, x1, y1, level) return ui.line(x0, y0, x1, y1, level or 0) end,
  circle = function(_, x, y, r, level) return ui.circle(x, y, r, level or 0) end,
  disc = function(_, x, y, r, level) return ui.disc(x, y, r, level or 0) end,
}

-- **The hours of the office**: a whole cycle of the eight to a day of the game, so the bell says when one turns.
M.hours = { 'Matins', 'Lauds', 'Prime', 'Terce', 'Sext', 'None', 'Vespers', 'Compline' }
-- **How long a day of the game lasts on the wall clock and how many days a season takes**: the two settings of the
-- clock page. Three hours a day makes each hour twenty-two minutes and a half; the settings page offers three, six
-- or nine hours a day and five, ten or twenty days a season.
M.day_hours = 3
M.season_days = 5
-- **Always daylight** (26/12/2026, the owner: *«Afegeix un toggle a Settings, "Always daylight", si està habilitada,
-- el joc no inverteix els colors durant la nit»*): the hour still turns and the bell still rings; what is left out
-- is the inversion of the paper at Matins.
M.always_daylight = false

local function cycle_ms() return M.day_hours * 60 * 60 * 1000 end
local function hour_ms() return cycle_ms() // 8 end

-- **The seasons of the year**, in Latin as the office names them: the run opens in the autumn and the wood turns
-- every `M.season_days` days of the run.
M.seasons = { 'autumnus', 'hiems', 'ver', 'aestas' }

-- The line of the face in use and not a number of the five by seven: the disk's face is taller.
local function small_line()
  local line = ui.line_height(3)
  if line == nil or line <= 0 then line = 21 end
  return line
end

-- The air between the two words of the sign, and the air of the rules over and under them.
local kSignGap, kSignAir = 4, 5

-- **The height of the sign of the hour**: the hour over the season, one line each, the air and the two rules. The
-- map stops at `mini.y - M.hour_tall() - 4`, which is where the canvas of the sign is placed.
function M.hour_tall()
  return 2 * small_line() + kSignGap + 2 * kSignAir + 4
end

-- **The sign of the hour and the season**, centred on the ring and just above it: as wide as the minimap, so it
-- reads as hers. A rule over and a rule under, a small cross on each side of the words, the hour at scale 3 —the
-- widest name fills seven eighths of the band and scale 4 does not fit inside the ring— and under it the season
-- of the run, at the same scale because scale 2 is a blot (docs/93). Each word is centred by the line of its own
-- scale, so both clear the rules whichever face is in use.
function M.paint_hour(canvas, mini)
  local w, h = mini.size, mini.hour_h
  canvas:clear(15)
  canvas:rect(0, 0, w, 2, 0)
  canvas:rect(0, h - 2, w, 2, 0)
  local line = small_line()
  local top = (h - (2 * line + kSignGap)) // 2
  local word = M.hours[mini.hour] or ''
  local tw = ui.text_width(word, 3) or 0
  canvas:text((w - tw) // 2, top, word, 3, 0)
  local season = M.season(mini)
  local sw = ui.text_width(season, 3) or 0
  canvas:text((w - sw) // 2, top + line + kSignGap, season, 3, 0)
  local cy = h // 2
  for _, cx in ipairs({ 6, w - 7 }) do
    canvas:rect(cx - 1, cy - 5, 3, 11, 0)
    canvas:rect(cx - 3, cy - 1, 7, 3, 0)
  end
end

function M.hour_page(keep, mini)
  local tall = M.hour_tall()
  mini.hour_h = tall
  local art = ui.canvas(mini.size, tall)
  if art == nil then return end
  art:place(mini.x, mini.y - tall - 4)
  art.on_draw = function(canvas) M.paint_hour(canvas, mini) end
  keep(art)
  mini.hour = 0
  mini.hour_art = art
  M.hour_tick(mini)
end

-- **The clock the office is read from**: the board's own when it knows the hour, and the one that never jumps when it
-- does not. The second answer says which of the two it is: an uptime is not an hour of the day, and a board that
-- boots without one must not open the game at night (docs/96).
function M.now_ms()
  local t = time.now_ms()
  if t == nil or t <= 0 then return sys.time_ms(), false end
  return t, true
end

-- **The run's clock**: a fresh game sets `day_at` to `-1`, and the first Matins is put one hour before now so
-- the new run opens at Lauds, the first daylight hour. An old save without the field keeps the wall clock.
local function cycle_at(mini, t)
  local at = mini.day_at
  if at == -1 then
    at = t - hour_ms()
    if at == -1 then at = -2 end
    mini.day_at = at
  end
  return at
end

-- The hour whose turn it is, and the sentence of the bell when it has turned since the last look.
-- **A board that does not know the hour does not start the night** (25/12/2026, the owner: *«es Matins i es veu el
-- color invertit però marxa en pocs segons»*): an uptime is not an hour of the day —a board counts it from its
-- boot, the emulator from the machine that runs it—, so the first read is the anchor and the office starts at Lauds,
-- the first daylight hour, as a new run does. The night —Matins— only ever comes from a real hour, and the hour the
-- GPS gives a few seconds after the boot turns the office once, which is right.
local function since_open(mini, t)
  if mini.office_at == nil then mini.office_at = t end
  return t - mini.office_at
end
function M.hour_tick(mini)
  local t, known = M.now_ms()
  local elapsed
  if known then
    mini.office_at = nil
    local at = cycle_at(mini, t)
    elapsed = (at ~= nil and at ~= 0 and t >= at) and (t - at) or t
  else
    elapsed = since_open(mini, t) + hour_ms()
  end
  local cycle = cycle_ms()
  local index = ((elapsed % cycle) * 8 // cycle) + 1
  if index == mini.hour then return nil end
  local first = mini.hour == 0
  mini.hour = index
  if mini.hour_art ~= nil then mini.hour_art:invalidate() end
  if first then return nil end
  return 'The bell rings ' .. M.hours[index] .. '.'
end

-- **The day of the run**: the eight hours make a day, so the day is a turn of the same cycle and it keeps turning
-- with the game closed. `mini.day_at` is the clock the day count starts from, kept in the save, and the day is the
-- cycle counted from there.
function M.day(mini)
  local t, known = M.now_ms()
  local cycle = cycle_ms()
  -- **The day is not written down without an hour**: `day_at` is an epoch, and an uptime written into it would lose
  -- the run's clock —the day and the season of the save— the moment the board is given one.
  if not known then return 1 end
  local at = cycle_at(mini, t)
  if at == nil or at == 0 or t < at then
    at = t - (t % cycle)
    mini.day_at = at
  end
  return 1 + (t - at) // cycle
end

-- **The season of the run**: `M.season_days` days of the clock each, and the year turns from the autumn the run
-- opens in.
function M.season(mini)
  return M.seasons[((M.day(mini) - 1) // M.season_days) % #M.seasons + 1]
end

-- **A longer or shorter day keeps the day the run is in**: the clock of the first Matins moves so the day number
-- and the hour of the day are the ones already on the glass, and only the pace from here on changes.
function M.set_day_hours(hours, mini)
  if hours == nil or hours == M.day_hours then return end
  if mini == nil then
    M.day_hours = hours
    return
  end
  local t = M.now_ms()
  local at = cycle_at(mini, t)
  local cycle = cycle_ms()
  if at ~= nil and at ~= 0 and t >= at then
    local elapsed = t - at
    local day = 1 + elapsed // cycle
    local phase = (elapsed % cycle) / cycle
    M.day_hours = hours
    local next_cycle = cycle_ms()
    mini.day_at = t - (day - 1) * next_cycle - math.floor(phase * next_cycle)
    if mini.day_at == -1 then mini.day_at = -2 end
  else
    M.day_hours = hours
  end
  if mini.hour_art ~= nil then mini.hour_art:invalidate() end
end

-- **A longer or shorter season reads the year of the day the run is in** with the new length, and the sign of the
-- hour is painted again.
function M.set_season_days(days, mini)
  if days == nil or days == M.season_days then return end
  M.season_days = days
  if mini ~= nil and mini.hour_art ~= nil then mini.hour_art:invalidate() end
end

function M.set_always_daylight(on)
  M.always_daylight = on == true
end

-- **Whether the glass is at night**: Matins, unless the person asked for daylight always.
function M.night(mini)
  return mini ~= nil and mini.hour == 1 and not M.always_daylight
end

local function decode_shape(shape, w, h)
  if type(shape) ~= 'string' then return nil end
  local digits = (w + 3) // 4
  local sep = shape:find(';', 1, true)
  local floor = (sep ~= nil) and shape:sub(1, sep - 1) or shape
  if w <= 0 or h <= 0 or #floor < h * digits then return nil end
  local hex = '0123456789abcdef'
  local rows = {}
  for lr = 1, h do
    local row = {}
    local base = (lr - 1) * digits
    for lc = 1, w do
      local ch = floor:sub(base + (lc - 1) // 4 + 1, base + (lc - 1) // 4 + 1)
      local n = hex:find(ch, 1, true)
      if n == nil then return nil end
      row[lc] = (math.floor((n - 1) / 2 ^ ((lc - 1) % 4)) % 2) == 1
    end
    rows[lr] = row
  end
  return rows
end

local function decode_walls(shape, w, h)
  local walls = {}
  local sep = (type(shape) == 'string') and shape:find(';', 1, true) or nil
  if sep == nil then return walls end
  local hex = '0123456789abcdef'
  for tok in shape:sub(sep + 1):gmatch('[^;]+') do
    local lr, lc, ch = tok:match('^(%d+),(%d+),(%x)$')
    if lr ~= nil then
      lr, lc = tonumber(lr), tonumber(lc)
      local n = hex:find(ch, 1, true)
      if n ~= nil and lr >= 1 and lr <= h and lc >= 1 and lc <= w then
        local row = walls[lr]
        if row == nil then row = {}; walls[lr] = row end
        row[lc] = n - 1
      end
    end
  end
  return walls
end

local function build_layout(world)
  if world.mini_layout then return end
  world.mini_layout = true
  local rows, cols = 1, 1
  for i = 1, #world.rooms do
    local room = world.rooms[i]
    if room.grid_col ~= nil and room.grid_row ~= nil then
      if room.grid_col > cols then cols = room.grid_col end
      if room.grid_row > rows then rows = room.grid_row end
    end
  end
  local grid = {}
  for r = 1, rows do grid[r] = {} end
  for i = 1, #world.rooms do
    local room = world.rooms[i]
    if room.grid_col ~= nil and room.grid_row ~= nil then
      grid[room.grid_row][room.grid_col] = room
    end
  end
  local vertical = {}
  for r = 1, rows - 1 do vertical[r] = {} end
  local function link(top_row, col)
    if top_row >= 1 and top_row < rows and col ~= nil then
      vertical[top_row][col] = true
    end
  end
  for i = 1, #world.rooms do
    local room = world.rooms[i]
    if room.grid_col == nil then
      local a = world.rooms[room.link_a or 0]
      local b = world.rooms[room.link_b or 0]
      if a ~= nil and b ~= nil and a.grid_col ~= nil and a.grid_col == b.grid_col then
        local dr = a.grid_row - b.grid_row
        if dr == 1 or dr == -1 then
          link((a.grid_row < b.grid_row) and a.grid_row or b.grid_row, a.grid_col)
        end
      end
    else
      for j = 1, #room.door_list do
        local t = world.rooms[room.door_list[j].to_room]
        if t ~= nil and t.grid_col == room.grid_col then
          local dr = t.grid_row - room.grid_row
          if dr == 1 or dr == -1 then
            link((room.grid_row < t.grid_row) and room.grid_row or t.grid_row, room.grid_col)
          end
        end
      end
    end
  end
  local row_w, row_h = {}, {}
  local x0, wcell = {}, {}
  for r = 1, rows do
    x0[r], wcell[r] = {}, {}
    local total, heights = 0, 0
    for c = 1, cols do
      local room = grid[r][c]
      x0[r][c] = total
      wcell[r][c] = room.w
      total = total + room.w
      heights = heights + math.log(room.h)
    end
    row_w[r] = total
    row_h[r] = math.exp(heights / cols)
  end
  local margin = 0.8
  local scale = {}
  for r = 1, rows do scale[r] = 1 end
  for r = 1, rows - 1 do
    local cs = {}
    for c = 1, cols do
      if vertical[r][c] then cs[#cs + 1] = c end
    end
    if #cs == 0 then
      scale[r + 1] = scale[r]
    else
      local lo, hi, top = 0.2, 5, scale[r]
      for i = 1, #cs do
        local cl = cs[i]
        for j = 1, #cs do
          local ch = cs[j]
          local coeff = x0[r + 1][ch] - (x0[r + 1][cl] + wcell[r + 1][cl])
          local rhs = (x0[r][ch] + wcell[r][ch]) - x0[r][cl] - 2 * margin / top
          if coeff > 0 then
            local t = rhs / coeff
            if t < hi then hi = t end
          elseif coeff < 0 then
            local t = rhs / coeff
            if t > lo then lo = t end
          end
        end
      end
      local t = 1
      if lo > hi then t = 1
      elseif t < lo then t = lo
      elseif t > hi then t = hi end
      scale[r + 1] = top * t
    end
  end
  local sum = 0
  for r = 1, rows do sum = sum + scale[r] end
  local mean = sum / rows
  for r = 1, rows do scale[r] = scale[r] / mean end
  local off = {}
  for r = 1, rows do off[r] = 0 end
  for r = 1, rows - 1 do
    local cs = {}
    for c = 1, cols do
      if vertical[r][c] then cs[#cs + 1] = c end
    end
    local delta = (row_w[r] * scale[r] - row_w[r + 1] * scale[r + 1]) / 2
    if #cs > 0 then
      local lo, hi = -1e9, 1e9
      for i = 1, #cs do
        local c = cs[i]
        local l1 = scale[r] * x0[r][c]
        local u1 = scale[r] * (x0[r][c] + wcell[r][c])
        local l2 = scale[r + 1] * x0[r + 1][c]
        local u2 = scale[r + 1] * (x0[r + 1][c] + wcell[r + 1][c])
        if l1 - u2 + margin > lo then lo = l1 - u2 + margin end
        if u1 - l2 - margin < hi then hi = u1 - l2 - margin end
      end
      if lo <= hi then
        if delta < lo then delta = lo
        elseif delta > hi then delta = hi end
      else
        delta = (lo + hi) / 2
      end
    end
    off[r + 1] = off[r] + delta
  end
  local y = 0
  for r = 1, rows do
    for c = 1, cols do
      local room = grid[r][c]
      room.mx = off[r] + scale[r] * x0[r][c]
      room.my = y
      room.mw = scale[r] * room.w
      room.mh = row_h[r]
    end
    y = y + row_h[r]
  end
  local span = 3
  for i = 1, #world.rooms do
    local room = world.rooms[i]
    if room.grid_col == nil and room.link_a ~= nil then
      local a = world.rooms[room.link_a]
      local b = world.rooms[room.link_b]
      if a ~= nil and b ~= nil and a.mx ~= nil and b.mx ~= nil then
        local short = span * math.min(room.w, room.h) / math.max(room.w, room.h)
        if short < 1.1 then short = 1.1 end
        if a.grid_row == b.grid_row then
          local bx = (a.grid_col < b.grid_col) and (a.mx + a.mw) or (b.mx + b.mw)
          local cy = a.my + a.mh / 2
          room.mx, room.my, room.mw, room.mh = bx - span / 2, cy - short / 2, span, short
        else
          local by = (a.grid_row < b.grid_row) and (a.my + a.mh) or (b.my + b.mh)
          local x0o = math.max(a.mx, b.mx)
          local x1o = math.min(a.mx + a.mw, b.mx + b.mw)
          local cx = (x0o + x1o) / 2
          if x1o <= x0o then
            cx = ((a.mx + a.mw / 2) + (b.mx + b.mw / 2)) / 2
          end
          room.mx, room.my, room.mw, room.mh = cx - short / 2, by - span / 2, short, span
        end
        room.mini_corridor = true
      end
    end
  end
end

-- **The ground of the war map is kept in a session block** (docs/96): rooms, doors and stairs change only
-- when the room, the level or the seen rooms change; the enemies and the knight are painted over it.
local kBgMagic = 'DNG1M001'
local kBgHeader = 16
local bg_block = nil

local function bg_signature(s, size)
  local parts = { tostring(s.game_seed), tostring(s.current_room), tostring(size),
    tostring(s.player_r), tostring(s.player_c) }
  local prefix = tostring(s.game_seed) .. ':'
  local ids = {}
  for key in pairs(s.levels) do
    if key:sub(1, #prefix) == prefix then ids[#ids + 1] = key end
  end
  table.sort(ids)
  for i = 1, #ids do
    local rec = s.levels[ids[i]]
    local stair = rec.stair
    parts[#parts + 1] = ids[i] .. '=' .. tostring(rec.shape or '') .. ':' .. tostring(rec.w or 0) .. 'x' ..
      tostring(rec.h or 0) .. ':' .. ((stair ~= nil) and (tostring(stair.kind) .. ',' .. tostring(stair.u) ..
        ',' .. tostring(stair.v)) or '-')
  end
  local lr = s.room
  if lr ~= nil then
    parts[#parts + 1] = 'cur=' .. tostring(lr.shape or '') .. ':' .. tostring(lr.w or 0) .. 'x' ..
      tostring(lr.h or 0) .. ':' .. tostring(lr.x) .. ',' .. tostring(lr.y) .. ':' ..
      tostring(#(s.portals or {}))
  end
  for i = 1, #(s.portals or {}) do
    local p = s.portals[i]
    if p.kind == 'up' or p.kind == 'down' then
      parts[#parts + 1] = 'st=' .. p.kind .. ',' .. tostring(p.r) .. ',' .. tostring(p.c)
      break
    end
  end
  local text = table.concat(parts, '|')
  local h = 2166136261
  for i = 1, #text do
    h = ((h ~ text:byte(i)) * 16777619) & 0xFFFFFFFF
  end
  return string.format('%08x', h)
end

local function bg_make(size)
  local row = (size + 7) // 8
  local need = kBgHeader + row * size
  local block = bg_block
  if block ~= nil and block:alive() and block:size() >= need then return block, row end
  if block ~= nil then sys.session_destroy('mini') end
  block = sys.session('mini', need)
  bg_block = block
  if block == nil or not block:alive() or block:size() < need then return nil, row end
  return block, row
end

local function render(canvas, s, full)
  local world, levels, game_seed = s.world, s.levels, s.game_seed
  local current_room, player_r, player_c = s.current_room, s.player_r, s.player_c
  local local_room, portals, enemies = s.room, s.portals, s.enemies
  local mini, kInk, kPaper = s.mini, s.ink, s.paper
  local cx, cy, inner
  if full ~= nil then
    cx = full.x + full.w // 2
    cy = full.y + full.h // 2
    inner = 0
  else
    local size = mini.size
    cx, cy = size // 2, size // 2
    inner = mini.radius
  end
  local bg_hit = false
  local bg_buf, bg_row, bg_head, bg_bytes = nil, 0, nil, 0
  if full == nil then
    local size = mini.size
    bg_buf, bg_row = bg_make(size)
    if bg_buf ~= nil then
      bg_bytes = bg_row * size
      bg_head = kBgMagic .. bg_signature(s, size)
      if bg_buf:size() >= kBgHeader + bg_bytes and (bg_buf:read(0, kBgHeader) or '') == bg_head then
        bg_hit = canvas:blit(bg_buf, kBgHeader, 0, 0, size, size, nil, bg_row, 0, 0, 1) ~= nil
      end
    end
  end
  if not bg_hit then canvas:clear(kPaper) end

  local clip
  if full ~= nil then
    local fx0, fy0 = full.x, full.y
    local fx1, fy1 = full.x + full.w, full.y + full.h
    clip = function(x0, y0, x1, y1)
      local dx, dy = x1 - x0, y1 - y0
      local t0, t1 = 0, 1
      if dx == 0 then
        if x0 < fx0 or x0 > fx1 then return nil end
      else
        local a, b = (fx0 - x0) / dx, (fx1 - x0) / dx
        if a > b then a, b = b, a end
        if a > t0 then t0 = a end
        if b < t1 then t1 = b end
        if t0 > t1 then return nil end
      end
      if dy == 0 then
        if y0 < fy0 or y0 > fy1 then return nil end
      else
        local a, b = (fy0 - y0) / dy, (fy1 - y0) / dy
        if a > b then a, b = b, a end
        if a > t0 then t0 = a end
        if b < t1 then t1 = b end
        if t0 > t1 then return nil end
      end
      return x0 + dx * t0, y0 + dy * t0, x0 + dx * t1, y0 + dy * t1
    end
  else
    clip = function(x0, y0, x1, y1)
      local dx, dy = x1 - x0, y1 - y0
      local ax, ay = x0 - cx, y0 - cy
      local a = dx * dx + dy * dy
      if a == 0 then
        if ax * ax + ay * ay <= inner * inner then return x0, y0, x1, y1 end
        return nil
      end
      local b = 2 * (ax * dx + ay * dy)
      local c = ax * ax + ay * ay - inner * inner
      local d = b * b - 4 * a * c
      if d < 0 then return nil end
      local sq = math.sqrt(d)
      local t0, t1 = (-b - sq) / (2 * a), (-b + sq) / (2 * a)
      if t0 < 0 then t0 = 0 end
      if t1 > 1 then t1 = 1 end
      if t0 > t1 then return nil end
      return x0 + dx * t0, y0 + dy * t0, x0 + dx * t1, y0 + dy * t1
    end
  end

  local function seg(x0, y0, x1, y1, level)
    local a, b, c, d = clip(x0, y0, x1, y1)
    if a == nil then return end
    canvas:line(math.floor(a + 0.5), math.floor(b + 0.5), math.floor(c + 0.5), math.floor(d + 0.5),
                level or kInk)
  end

  local function thick(x0, y0, x1, y1)
    seg(x0, y0, x1, y1)
    if math.abs(y1 - y0) < math.abs(x1 - x0) then
      seg(x0, y0 + 1, x1, y1 + 1)
    else
      seg(x0 + 1, y0, x1 + 1, y1)
    end
  end

  local function hwall(x0, x1, y)
    if x1 <= x0 then return end
    seg(x0, y, x1, y)
    seg(x0, y + 1, x1, y + 1)
  end

  local function fill_rect(x, y, w, h, level)
    if full ~= nil then
      local x0, y0 = math.max(x, full.x), math.max(y, full.y)
      local x1, y1 = math.min(x + w, full.x + full.w), math.min(y + h, full.y + full.h)
      if x1 <= x0 or y1 <= y0 then return end
      canvas:rect(x0, y0, x1 - x0, y1 - y0, level)
    else
      local yy0, yy1 = math.max(y, cy - inner), math.min(y + h - 1, cy + inner)
      for yy = yy0, yy1 do
        local dy = yy + 0.5 - cy
        local half2 = inner * inner - dy * dy
        if half2 > 0 then
          local half = math.sqrt(half2)
          local xa = math.max(x, math.ceil(cx - half))
          local xb = math.min(x + w - 1, math.floor(cx + half))
          if xb >= xa then canvas:line(xa, yy, xb, yy, level) end
        end
      end
    end
  end

  local function disc(x, y, r, level)
    if full ~= nil then
      canvas:disc(x, y, r, level)
      return
    end
    for yy = math.floor(y - r), math.ceil(y + r) do
      local dy = yy + 0.5 - y
      local half2 = r * r - dy * dy
      if half2 >= 0 then
        local half = math.sqrt(half2)
        local xa = math.floor(x - half + 0.5)
        local xb = math.floor(x + half - 0.5)
        local dyc = yy + 0.5 - cy
        local hc2 = inner * inner - dyc * dyc
        if hc2 >= 0 then
          local hc = math.sqrt(hc2)
          xa = math.max(xa, math.ceil(cx - hc))
          xb = math.min(xb, math.floor(cx + hc))
          if xb >= xa then canvas:line(xa, yy, xb, yy, level) end
        end
      end
    end
  end

  local function vwall(x, y0, y1)
    if y1 <= y0 then return end
    seg(x, y0, x, y1)
    seg(x + 1, y0, x + 1, y1)
  end

  local function erase_h(x0, x1, y)
    if x1 <= x0 then return end
    seg(x0, y, x1, y, kPaper)
    seg(x0, y + 1, x1, y + 1, kPaper)
  end

  local function erase_v(x, y0, y1)
    if y1 <= y0 then return end
    seg(x, y0, x, y1, kPaper)
    seg(x + 1, y0, x + 1, y1, kPaper)
  end

  local function arrow(x0, y0, x1, y1)
    thick(x0, y0, x1, y1)
    local dx, dy = x1 - x0, y1 - y0
    if dx ~= 0 then
      local sx = (dx > 0) and 1 or -1
      thick(x1, y1, x1 - sx * 4, y1 - 4)
      thick(x1, y1, x1 - sx * 4, y1 + 4)
    else
      local sy = (dy > 0) and 1 or -1
      thick(x1, y1, x1 - 4, y1 - sy * 4)
      thick(x1, y1, x1 + 4, y1 - sy * 4)
    end
  end

  local function stairs(x, y, kind)
    fill_rect(x - 8, y - 8, 17, 17, kPaper)
    thick(x - 6, y - 5, x - 6, y + 5)
    thick(x - 2, y - 5, x - 2, y + 5)
    thick(x - 6, y - 3, x - 2, y - 3)
    thick(x - 6, y, x - 2, y)
    thick(x - 6, y + 3, x - 2, y + 3)
    local ax = x + 4
    thick(ax, y - 6, ax, y + 6)
    if kind == 'down' then
      thick(ax, y + 6, ax - 3, y + 2)
      thick(ax, y + 6, ax + 3, y + 2)
    else
      thick(ax, y - 6, ax - 3, y - 2)
      thick(ax, y - 6, ax + 3, y - 2)
    end
  end

  build_layout(world)
  local cur = world.rooms[current_room]
  local center_x, center_y = 0, 0
  local scale
  if full ~= nil then
    local minx, miny, maxx, maxy
    for id = 1, #world.rooms do
      local room = world.rooms[id]
      if room.mx ~= nil then
        local x0, y0 = room.mx, room.my
        local x1, y1 = x0 + room.mw, y0 + room.mh
        if minx == nil or x0 < minx then minx = x0 end
        if maxx == nil or x1 > maxx then maxx = x1 end
        if miny == nil or y0 < miny then miny = y0 end
        if maxy == nil or y1 > maxy then maxy = y1 end
      end
    end
    if minx == nil then minx, miny, maxx, maxy = 0, 0, 1, 1 end
    center_x, center_y = (minx + maxx) / 2, (miny + maxy) / 2
    local spanx, spany = maxx - minx, maxy - miny
    if spanx < 0.001 then spanx = 0.001 end
    if spany < 0.001 then spany = 0.001 end
    local pad = 18
    local sx = (full.w - 2 * pad) / spanx
    local sy = (full.h - 2 * pad) / spany
    scale = math.min(sx, sy)
    if scale < 0.1 then scale = 0.1 end
  else
    if cur ~= nil then
      local fx, fy = 0.5, 0.5
      if local_room ~= nil and local_room.w > 0 and local_room.h > 0 then
        fx = (player_c - local_room.x + 0.5) / local_room.w
        fy = (player_r - local_room.y + 0.5) / local_room.h
        if fx < 0 then fx = 0 elseif fx > 1 then fx = 1 end
        if fy < 0 then fy = 0 elseif fy > 1 then fy = 1 end
      end
      center_x = cur.mx + fx * cur.mw
      center_y = cur.my + fy * cur.mh
    end
    scale = inner / 15
  end

  local function in_box(bx, by, bw, bh)
    if full ~= nil then
      return not (bx > full.x + full.w or bx + bw < full.x or
                  by > full.y + full.h or by + bh < full.y)
    end
    return not (bx > cx + inner or bx + bw < cx - inner or
                by > cy + inner or by + bh < cy - inner)
  end
  local function in_point(x, y)
    if full ~= nil then
      return x >= full.x and x <= full.x + full.w and y >= full.y and y <= full.y + full.h
    end
    local dx, dy = x - cx, y - cy
    return dx * dx + dy * dy <= inner * inner
  end

  local function room_box(room)
    local sx0 = cx + (room.mx - center_x) * scale
    local sy0 = cy + (room.my - center_y) * scale
    local sx1 = cx + (room.mx + room.mw - center_x) * scale
    local sy1 = cy + (room.my + room.mh - center_y) * scale
    local bx, by = math.floor(sx0 + 0.5), math.floor(sy0 + 0.5)
    local bw = math.floor(sx1 + 0.5) - bx
    local bh = math.floor(sy1 + 0.5) - by
    if bw < 3 then bw = 3 end
    if bh < 3 then bh = 3 end
    return bx, by, bw, bh
  end

  local function room_shape(room, id)
    local shape, w, h
    if id == current_room and local_room ~= nil and local_room.shape ~= nil then
      shape, w, h = local_room.shape, local_room.w, local_room.h
    else
      local rec = levels[tostring(game_seed) .. ':' .. tostring(id)]
      if rec ~= nil and rec.shape ~= nil and rec.shape ~= '' then
        shape, w, h = rec.shape, rec.w, rec.h
      end
    end
    if shape == nil then return nil end
    local cache = world.mini_shapes
    if cache == nil then cache = {}; world.mini_shapes = cache end
    local hit = cache[id]
    if hit ~= nil and hit.shape == shape and hit.w == w and hit.h == h then
      return hit.rows, hit.walls, w, h
    end
    local rows = decode_shape(shape, w, h)
    if rows == nil then return nil end
    local walls = decode_walls(shape, w, h)
    cache[id] = { shape = shape, w = w, h = h, rows = rows, walls = walls }
    return rows, walls, w, h
  end

  local function shape_box(bx, by, bw, bh, rows, walls, w, h)
    local xs, ys = {}, {}
    for c = 0, w do xs[c + 1] = bx + math.floor(c * bw / w + 0.5) end
    for r = 0, h do ys[r + 1] = by + math.floor(r * bh / h + 0.5) end
    local function alive(lr, lc)
      local row = rows[lr]
      return row ~= nil and row[lc] == true
    end
    for lr = 1, h do
      for lc = 1, w do
        if alive(lr, lc) then
          local x0, x1 = xs[lc], xs[lc + 1]
          local y0, y1 = ys[lr], ys[lr + 1]
          local wrow = walls[lr]
          local bits = (wrow ~= nil and wrow[lc]) or 0
          if not alive(lr - 1, lc) or (bits % 2) >= 1 then hwall(x0, x1, y0) end
          if not alive(lr + 1, lc) or math.floor(bits / 8) % 2 == 1 then hwall(x0, x1, y1) end
          if not alive(lr, lc - 1) or math.floor(bits / 2) % 2 == 1 then vwall(x0, y0, y1) end
          if not alive(lr, lc + 1) or math.floor(bits / 4) % 2 == 1 then vwall(x1, y0, y1) end
        end
      end
    end
  end

  local function room_point(room, r, c)
    local bx, by, bw, bh = room_box(room)
    local fx = (c - local_room.x + 0.5) / local_room.w
    local fy = (r - local_room.y + 0.5) / local_room.h
    if fx < 0 then fx = 0 elseif fx > 1 then fx = 1 end
    if fy < 0 then fy = 0 elseif fy > 1 then fy = 1 end
    return math.floor(bx + fx * bw + 0.5), math.floor(by + fy * bh + 0.5)
  end

  local function door_point(room, side, bx, by, bw, bh)
    local d = room.doors and room.doors[side]
    if d == nil then return nil end
    if side == 'top' or side == 'bottom' then
      local f = (d.c - 0.5) / room.w
      if f < 0 then f = 0 elseif f > 1 then f = 1 end
      local x = bx + math.floor(f * bw + 0.5)
      if x < bx + 2 then x = bx + 2 elseif x > bx + bw - 2 then x = bx + bw - 2 end
      return x, (side == 'top') and by or (by + bh)
    end
    local f = (d.r - 0.5) / room.h
    if f < 0 then f = 0 elseif f > 1 then f = 1 end
    local y = by + math.floor(f * bh + 0.5)
    if y < by + 2 then y = by + 2 elseif y > by + bh - 2 then y = by + bh - 2 end
    return (side == 'left') and bx or (bx + bw), y
  end

  local function door_gap(span)
    local g = math.max(1, math.min(3, span // 10 + 1))
    if g > span // 2 - 1 then g = math.max(1, span // 2 - 1) end
    return g
  end

  local arrow_len = 7
  local sides = { 'top', 'bottom', 'left', 'right' }

  local prefix = tostring(game_seed) .. ':'
  local seen = {}
  for id = 1, #world.rooms do
    seen[id] = (id == current_room) or levels[prefix .. tostring(id)] ~= nil
  end
  local function is_seen(id)
    return seen[id] == true
  end

  for id = 1, #world.rooms do
    local room = world.rooms[id]
    if not bg_hit and is_seen(id) and not room.mini_corridor then
      local bx, by, bw, bh = room_box(room)
      if in_box(bx, by, bw, bh) then
        local rows, walls, w, h = room_shape(room, id)
        if rows ~= nil then
          shape_box(bx, by, bw, bh, rows, walls, w, h)
        else
          hwall(bx, bx + bw, by)
          hwall(bx, bx + bw, by + bh)
          vwall(bx, by, by + bh)
          vwall(bx + bw, by, by + bh)
        end
      end
    end
  end

  for id = 1, #world.rooms do
    local room = world.rooms[id]
    if not bg_hit and is_seen(id) and not room.mini_corridor then
      local bx, by, bw, bh = room_box(room)
      if in_box(bx, by, bw, bh) then
        for k = 1, #sides do
          local side = sides[k]
          local d = room.doors and room.doors[side]
          if d ~= nil then
            local x, y = door_point(room, side, bx, by, bw, bh)
            if side == 'top' or side == 'bottom' then
              local g = door_gap(bw)
              erase_h(x - g, x + g, y)
            else
              local g = door_gap(bh)
              erase_v(x, y - g, y + g)
            end
            local target = d.to_room
            if target ~= nil and not is_seen(target) then
              if side == 'top' then arrow(x, y, x, y - arrow_len)
              elseif side == 'bottom' then arrow(x, y, x, y + arrow_len)
              elseif side == 'left' then arrow(x, y, x - arrow_len, y)
              else arrow(x, y, x + arrow_len, y) end
            end
          end
        end
      end
    end
  end

  for id = 1, #world.rooms do
    local room = world.rooms[id]
    if not bg_hit and is_seen(id) and room.mini_corridor then
      local bx, by, bw, bh = room_box(room)
      if in_box(bx, by, bw, bh) then
        fill_rect(bx, by, bw + 2, bh + 2, kPaper)
        local rows, walls, w, h = room_shape(room, id)
        if rows ~= nil then
          shape_box(bx, by, bw, bh, rows, walls, w, h)
        else
          hwall(bx, bx + bw, by)
          hwall(bx, bx + bw, by + bh)
          vwall(bx, by, by + bh)
          vwall(bx + bw, by, by + bh)
        end
      end
    end
  end

  for id = 1, #world.rooms do
    local room = world.rooms[id]
    if not bg_hit and is_seen(id) and not room.mini_corridor and room.grid_col ~= nil then
      local kind = room.stair_kind
      if kind == nil then
        if room.role == 'castle' then kind = 'up'
        elseif room.role == 'catacombs' then kind = 'down' end
      end
      if kind ~= nil then
        local bx, by, bw, bh = room_box(room)
        if in_box(bx, by, bw, bh) then
          local fx, fy = 0.5, 0.5
          local stair = room.stair
          if id ~= current_room then
            local rec = levels[prefix .. tostring(id)]
            if rec ~= nil and rec.stair ~= nil then stair = rec.stair end
          end
          if stair ~= nil then
            kind = stair.kind or kind
            fx = stair.u or 0.5
            fy = stair.v or 0.5
          end
          if id == current_room and local_room ~= nil and local_room.w > 0 and local_room.h > 0 then
            for i = 1, #portals do
              local p = portals[i]
              if p.kind == 'up' or p.kind == 'down' then
                fx = (p.c - local_room.x + 0.5) / local_room.w
                fy = (p.r - local_room.y + 0.5) / local_room.h
                kind = p.kind
                break
              end
            end
          end
          if fx < 0 then fx = 0 elseif fx > 1 then fx = 1 end
          if fy < 0 then fy = 0 elseif fy > 1 then fy = 1 end
          local sx = bx + math.floor(fx * bw + 0.5)
          local sy = by + math.floor(fy * bh + 0.5)
          if bw > 20 then
            if sx < bx + 10 then sx = bx + 10
            elseif sx > bx + bw - 10 then sx = bx + bw - 10 end
          else
            sx = bx + bw // 2
          end
          if bh > 20 then
            if sy < by + 10 then sy = by + 10
            elseif sy > by + bh - 10 then sy = by + bh - 10 end
          else
            sy = by + bh // 2
          end
          if in_point(sx, sy) then
            stairs(sx, sy, kind)
          end
        end
      end
    end
  end

  if full == nil and not bg_hit and bg_buf ~= nil then
    local got = canvas:capture(bg_buf, kBgHeader, 1)
    if got ~= nil and got >= bg_bytes then bg_buf:write(0, bg_head) end
  end

  if cur ~= nil then
    local slain = {}
    if local_room ~= nil and local_room.w > 0 and local_room.h > 0 then
      for i = 1, #enemies do
        local e = enemies[i]
        if e.alive and e.visible ~= false then
          local ex, ey = room_point(cur, e.r, e.c)
          disc(ex, ey, 5, kInk)
          -- A neutral NPC is a ring two pixels wide; a monster is the whole disc.
          if e.neutral then disc(ex, ey, 3, kPaper) end
        elseif e.slain then
          -- **The kill stays**: kept to be drawn over the knight's mark.
          local ex, ey = room_point(cur, e.r, e.c)
          local n = #slain
          slain[n + 1], slain[n + 2] = ex, ey
        end
      end
    end
    if full ~= nil then
      local fx, fy = 0.5, 0.5
      if local_room ~= nil and local_room.w > 0 and local_room.h > 0 then
        fx = (player_c - local_room.x + 0.5) / local_room.w
        fy = (player_r - local_room.y + 0.5) / local_room.h
        if fx < 0 then fx = 0 elseif fx > 1 then fx = 1 end
        if fy < 0 then fy = 0 elseif fy > 1 then fy = 1 end
      end
      local bx, by, bw, bh = room_box(cur)
      local px = bx + math.floor(fx * bw + 0.5)
      local py = by + math.floor(fy * bh + 0.5)
      canvas:disc(px, py, 14, kPaper)
      canvas:circle(px, py, 13, kInk)
      canvas:circle(px, py, 12, kInk)
      canvas:disc(px, py, 6, kInk)
      thick(px - 24, py, px - 17, py)
      thick(px + 17, py, px + 24, py)
      thick(px, py - 24, px, py - 17)
      thick(px, py + 17, px, py + 24)
    else
      canvas:disc(cx, cy, 4, kInk)
    end
    -- **The kill is read over the knight**: the x is painted after his mark, as wide as a monster disc, with a
    -- pale halo under it — the monster falls at his side and ink over ink hides the x (26/12/2026).
    for i = 1, #slain, 2 do
      local ex, ey = slain[i], slain[i + 1]
      for d = -2, 2 do
        seg(ex - 5 + d, ey - 5, ex + 5 + d, ey + 5, kPaper)
        seg(ex - 5 + d, ey + 5, ex + 5 + d, ey - 5, kPaper)
      end
      for d = -1, 1 do
        seg(ex - 5 + d, ey - 5, ex + 5 + d, ey + 5)
        seg(ex - 5 + d, ey + 5, ex + 5 + d, ey - 5)
      end
    end
  end

  if full == nil then
    -- The medallion round the war map: the plan is clipped to the hole of its inner circle.
    canvas:image(0, 0, anchors.path('minimap_frame'), mini.size, mini.size, nil, true)
    mini.dirty = false
  end
end

function M.draw(canvas, s) render(canvas, s, nil) end

function M.show_full(keep, mini, W, H, margin, s)
  local top = margin + mini.button_h + mini.gap
  local area = { x = margin, y = top, w = W - 2 * margin, h = H - margin - top }
  if area.w < 1 then area.w = 1 end
  if area.h < 1 then area.h = 1 end
  render(root_canvas, s, area)
  local back = ui.button(mini.button_w, mini.button_h)
  if back ~= nil then
    back.framed = false
    back.background = s.paper or 15
    back.color = s.ink or 0
    back.icon = 'back'
    back.on_click = function() mini.close_map = true end
    back:place(margin, margin)
    keep(back)
  end
  local title_w = W - 2 * margin - mini.button_w - mini.gap
  if title_w < 1 then title_w = 1 end
  local title = ui.label(title_w, mini.button_h)
  if title ~= nil then
    title.text = 'Map'
    title.scale = 4
    title.align, title.valign = 'left', 'middle'
    title.color, title.background = s.ink or 0, s.paper or 15
    title:place(margin + mini.button_w + mini.gap, margin)
    keep(title)
  end
end

function M.open(mini, W, H, margin, keep, save, fast, wait, release, quiet, probe, state)
  release()
  local caps = ui.caps()
  if caps ~= nil then W, H = caps.width, caps.height end
  mini.map_view = true
  save()
  M.show_full(keep, mini, W, H, margin, state())
  if quiet then
    ui.forget_damage()
    if probe then console.print('[dungeon_o_clock] quiet return: the page is composed and not presented') end
  else
    ui.present(fast)
    wait()
  end
  return W, H
end

function M.close(mini, save, build, sync, show)
  mini.map_view = false
  save()
  build()
  sync()
  show()
end

return M
