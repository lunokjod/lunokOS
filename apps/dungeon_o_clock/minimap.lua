local M = {}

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

function M.draw(canvas, s)
  local world, levels, game_seed = s.world, s.levels, s.game_seed
  local current_room, player_r, player_c = s.current_room, s.player_r, s.player_c
  local local_room, portals, enemies = s.room, s.portals, s.enemies
  local mini, kInk, kPaper = s.mini, s.ink, s.paper
  local size = mini.size
  local cx, cy = size // 2, size // 2
  local inner = mini.radius - mini.border - 1
  canvas:clear(kPaper)

  local function clip(x0, y0, x1, y1)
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
    canvas:rect(x - 8, y - 8, 17, 17, kPaper)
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
  local scale = inner / 15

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
    if is_seen(id) and not room.mini_corridor then
      local bx, by, bw, bh = room_box(room)
      if not (bx > cx + inner or bx + bw < cx - inner or
              by > cy + inner or by + bh < cy - inner) then
        hwall(bx, bx + bw, by)
        hwall(bx, bx + bw, by + bh)
        vwall(bx, by, by + bh)
        vwall(bx + bw, by, by + bh)
      end
    end
  end

  for id = 1, #world.rooms do
    local room = world.rooms[id]
    if is_seen(id) and not room.mini_corridor then
      local bx, by, bw, bh = room_box(room)
      if not (bx > cx + inner or bx + bw < cx - inner or
              by > cy + inner or by + bh < cy - inner) then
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
    if is_seen(id) and room.mini_corridor then
      local bx, by, bw, bh = room_box(room)
      if not (bx > cx + inner or bx + bw < cx - inner or
              by > cy + inner or by + bh < cy - inner) then
        canvas:rect(bx, by, bw + 2, bh + 2, kPaper)
        hwall(bx, bx + bw, by)
        hwall(bx, bx + bw, by + bh)
        vwall(bx, by, by + bh)
        vwall(bx + bw, by, by + bh)
      end
    end
  end

  for id = 1, #world.rooms do
    local room = world.rooms[id]
    if is_seen(id) and not room.mini_corridor and room.grid_col ~= nil then
      local kind = nil
      if room.role == 'castle' then kind = 'up'
      elseif room.role == 'catacombs' or room.role == 'royal_hall' then kind = 'down' end
      if kind ~= nil then
        local bx, by, bw, bh = room_box(room)
        if not (bx > cx + inner or bx + bw < cx - inner or
                by > cy + inner or by + bh < cy - inner) then
          local fx, fy = 0.5, 0.5
          if room.stair ~= nil then
            kind = room.stair.kind or kind
            fx = room.stair.u or 0.5
            fy = room.stair.v or 0.5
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
          local dx, dy = sx - cx, sy - cy
          if dx * dx + dy * dy <= inner * inner then
            stairs(sx, sy, kind)
          end
        end
      end
    end
  end

  if cur ~= nil then
    if local_room ~= nil and local_room.w > 0 and local_room.h > 0 then
      for i = 1, #enemies do
        local e = enemies[i]
        if e.alive then
          local ex, ey = room_point(cur, e.r, e.c)
          thick(ex - 2, ey - 2, ex + 2, ey + 2)
          thick(ex - 2, ey + 2, ex + 2, ey - 2)
        end
      end
    end
    canvas:disc(cx, cy, 4, kInk)
  end

  for d = 0, mini.border - 1 do
    canvas:circle(cx, cy, mini.radius - d, kInk)
  end
  mini.dirty = false
end

return M
