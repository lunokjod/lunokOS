local M = {}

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

  local function seg(x0, y0, x1, y1)
    local a, b, c, d = clip(x0, y0, x1, y1)
    if a == nil then return end
    canvas:line(math.floor(a + 0.5), math.floor(b + 0.5), math.floor(c + 0.5), math.floor(d + 0.5), kInk)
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
    thick(x - 4, y - 4, x + 4, y - 4)
    thick(x - 4, y + 4, x + 4, y + 4)
    thick(x - 4, y - 4, x - 4, y + 4)
    thick(x + 4, y - 4, x + 4, y + 4)
    thick(x - 3, y - 2, x + 3, y - 2)
    thick(x - 3, y + 2, x + 3, y + 2)
    local ax = x + 9
    local dir = (kind == 'down') and 1 or -1
    thick(ax, y - 4, ax, y + 4)
    thick(ax, y + dir * 4, ax - 3, y + dir * 4 - dir * 3)
    thick(ax, y + dir * 4, ax + 3, y + dir * 4 - dir * 3)
  end

  local gap = 0.25
  local function is_corridor_link(room, side)
    local d = room.doors[side]
    if d == nil then return false end
    local t = world.rooms[d.to_room]
    return t ~= nil and t.grid_col == nil
  end

  local function display_box(room)
    if room.grid_col ~= nil then
      local x, y, w, h = room.grid_col - 1, room.grid_row - 1, 1, 1
      local left, right = is_corridor_link(room, 'left'), is_corridor_link(room, 'right')
      local top, bottom = is_corridor_link(room, 'top'), is_corridor_link(room, 'bottom')
      if left then x, w = x + gap, w - gap end
      if right then w = w - gap end
      if top then y, h = y + gap, h - gap end
      if bottom then h = h - gap end
      local ratio = room.w / room.h
      local rw, rh = w, h
      if ratio >= 1 then
        rh = w / ratio
        if rh > h then rh, rw = h, h * ratio end
      else
        rw = h * ratio
        if rw > w then rw, rh = w, w / ratio end
      end
      local bx, by = x + (w - rw) / 2, y + (h - rh) / 2
      if left then bx = x end
      if right then bx = x + w - rw end
      if top then by = y end
      if bottom then by = y + h - rh end
      return bx, by, rw, rh
    end
    local a = world.rooms[room.link_a or 1]
    local b = world.rooms[room.link_b or 1]
    if a == nil or b == nil then return 0, 0, 0, 0 end
    if room.horizontal then
      local x = math.min(a.grid_col or 1, b.grid_col or 1)
      local r = a.grid_row or 1
      local w = 2 * gap
      local h = math.max(0.14, w * room.h / room.w)
      if h > 0.7 then h = 0.7 end
      return x - gap, r - 0.5 - h / 2, w, h
    end
    local col = a.grid_col or 1
    local y = math.min(a.grid_row or 1, b.grid_row or 1)
    local h = 2 * gap
    local w = math.max(0.14, h * room.w / room.h)
    if w > 0.7 then w = 0.7 end
    return col - 0.5 - w / 2, y - gap, w, h
  end

  local cur = world.rooms[current_room]
  local center_x, center_y = 0, 0
  if cur ~= nil then
    local dx, dy, dw, dh = display_box(cur)
    local fx, fy = 0.5, 0.5
    if local_room ~= nil and local_room.w > 0 and local_room.h > 0 then
      fx = (player_c - local_room.x + 0.5) / local_room.w
      fy = (player_r - local_room.y + 0.5) / local_room.h
      if fx < 0 then fx = 0 elseif fx > 1 then fx = 1 end
      if fy < 0 then fy = 0 elseif fy > 1 then fy = 1 end
    end
    center_x, center_y = dx + fx * dw, dy + fy * dh
  end
  local scale = (2 * inner) / 2.2
  local half_gap, arrow_len = 4, 6

  local function room_box(room)
    local x, y, w, h = display_box(room)
    local bx = math.floor(cx + (x - center_x) * scale + 0.5)
    local by = math.floor(cy + (y - center_y) * scale + 0.5)
    local bw = math.max(5, math.floor(w * scale + 0.5))
    local bh = math.max(4, math.floor(h * scale + 0.5))
    return bx, by, bw, bh
  end

  local function room_point(room, r, c)
    local dx, dy, dw, dh = display_box(room)
    local fx = (c - local_room.x + 0.5) / local_room.w
    local fy = (r - local_room.y + 0.5) / local_room.h
    if fx < 0 then fx = 0 elseif fx > 1 then fx = 1 end
    if fy < 0 then fy = 0 elseif fy > 1 then fy = 1 end
    local wx, wy = dx + fx * dw, dy + fy * dh
    return math.floor(cx + (wx - center_x) * scale + 0.5),
           math.floor(cy + (wy - center_y) * scale + 0.5)
  end

  for id = 1, #world.rooms do
    local room = world.rooms[id]
    local key = tostring(game_seed) .. ':' .. tostring(id)
    if id == current_room or levels[key] ~= nil then
      local bx, by, bw, bh = room_box(room)
      if not (bx > cx + inner or bx + bw < cx - inner or by > cy + inner or by + bh < cy - inner) then
        local mx, my = bx + bw // 2, by + bh // 2
        local doors = room.doors or {}
        local corridor = room.grid_col == nil
        if doors.top ~= nil then
          hwall(bx, mx - half_gap, by)
          hwall(mx + half_gap, bx + bw, by)
          if not corridor then arrow(mx, by, mx, by - arrow_len) end
        else
          hwall(bx, bx + bw, by)
        end
        if doors.bottom ~= nil then
          hwall(bx, mx - half_gap, by + bh)
          hwall(mx + half_gap, bx + bw, by + bh)
          if not corridor then arrow(mx, by + bh, mx, by + bh + arrow_len) end
        else
          hwall(bx, bx + bw, by + bh)
        end
        if doors.left ~= nil then
          vwall(bx, by, my - half_gap)
          vwall(bx, my + half_gap, by + bh)
          if not corridor then arrow(bx, my, bx - arrow_len, my) end
        else
          vwall(bx, by, by + bh)
        end
        if doors.right ~= nil then
          vwall(bx + bw, by, my - half_gap)
          vwall(bx + bw, my + half_gap, by + bh)
          if not corridor then arrow(bx + bw, my, bx + bw + arrow_len, my) end
        else
          vwall(bx + bw, by, by + bh)
        end
        local stair_room = (room.role == 'castle' or room.role == 'catacombs' or
                            room.role == 'royal_hall')
        if not corridor and stair_room then
          local kind = (room.role == 'castle') and 'up' or 'down'
          local sx, sy = mx, my
          if id == current_room and local_room ~= nil and local_room.w > 0 and local_room.h > 0 then
            for i = 1, #portals do
              local p = portals[i]
              if p.kind == 'up' or p.kind == 'down' then
                sx, sy = room_point(room, p.r, p.c)
                kind = p.kind
                break
              end
            end
          end
          stairs(sx, sy, kind)
        end
        if id == current_room and local_room ~= nil and local_room.w > 0 and local_room.h > 0 then
          for i = 1, #enemies do
            local e = enemies[i]
            if e.alive then
              local ex, ey = room_point(room, e.r, e.c)
              thick(ex - 2, ey - 2, ex + 2, ey + 2)
              thick(ex - 2, ey + 2, ex + 2, ey - 2)
            end
          end
          canvas:disc(cx, cy, 4, kInk)
        end
      end
    end
  end

  for d = 0, mini.border - 1 do
    canvas:circle(cx, cy, mini.radius - d, kInk)
  end
  mini.dirty = false
end

return M
