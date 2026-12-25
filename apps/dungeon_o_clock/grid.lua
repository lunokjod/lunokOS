local M = {}

function M.paint_path(E, from_idx, to_idx, allow)
  if from_idx == nil or to_idx == nil or E.floor_at[from_idx] == nil or E.floor_at[to_idx] == nil then return end
  local floor_at, blocked, protected_cells = E.floor_at, E.blocked, E.protected_cells
  local cols, rows = E.cols, E.rows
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
      if E.is_floor(nr, nc) then
        local n = E.index_of(nr, nc)
        local old = floor_at[n] or ''
        local on_path = old:find('path_', 1, true) ~= nil
        if not seen[n] and not blocked[n] and
           (not protected_cells[n] or n == to_idx or n == from_idx or on_path) and
           (n == to_idx or n == from_idx or allow == nil or allow(nr, nc)) then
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
  local function on_path(n)
    if path_cells[n] then return true end
    local old = floor_at[n]
    return old ~= nil and old:find('path_', 1, true) ~= nil
  end
  -- Every path tile gets the arms of all its path neighbors, including tiles painted by an earlier call, so two
  -- paths meeting at a junction are drawn connected instead of one of them ending against a straight tile.
  local touched = {}
  for i = 1, #order do
    local idx = order[i]
    touched[idx] = true
    local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
    for i2 = 1, 4 do
      local nr, nc = r + dirs[i2][1], c + dirs[i2][2]
      if nr >= 1 and nr <= rows and nc >= 1 and nc <= cols then
        local n = E.index_of(nr, nc)
        if on_path(n) then touched[n] = true end
      end
    end
  end
  for idx in pairs(touched) do
    local r, c = (idx - 1) // cols + 1, (idx - 1) % cols + 1
    local parts = {}
    local function linked(dr, dc)
      local nr, nc = r + dr, c + dc
      if nr < 1 or nr > rows or nc < 1 or nc > cols then return false end
      return on_path(E.index_of(nr, nc))
    end
    if linked(-1, 0) then parts[#parts + 1] = 'ne' end
    if linked(0, 1) then parts[#parts + 1] = 'se' end
    if linked(1, 0) then parts[#parts + 1] = 'sw' end
    if linked(0, -1) then parts[#parts + 1] = 'nw' end
    floor_at[idx] = (#parts == 0) and 'path_isolated' or
                    ('path_' .. table.concat(parts, '_'))
    protected_cells[idx] = true
  end
end

-- **The ways of the deep wood fork**: the two farthest doors are joined by the trunk way through the room and every
-- other door runs to the nearest way already cut, so the wood is crossed by ways that branch and has no hub in the
-- middle. A room with a single door gets a short way out from it towards the middle. The ways keep off the border
-- of the room (`allow`), or the shortest way round would hug the wall instead of running through the wood.
function M.paint_fork(E, portals, mid_idx, room)
  local feet, cols = {}, E.cols
  for i = 1, #portals do
    if portals[i].kind == 'door' then feet[#feet + 1] = portals[i].foot_idx end
  end
  local allow, depth = nil, nil
  if room ~= nil then
    local r0, r1, c0, c1 = room.y, room.y + room.h - 1, room.x, room.x + room.w - 1
    allow = function(r, c) return r > r0 and r < r1 and c > c0 and c < c1 end
    depth = function(r, c) return math.min(r - r0, r1 - r, c - c0, c1 - c) end
  end
  local function rc(idx) return (idx - 1) // cols + 1, (idx - 1) % cols + 1 end
  local function nearest_way(from_idx)
    local seen, q, head = { [from_idx] = true }, { from_idx }, 1
    while head <= #q do
      local r, c = rc(q[head])
      head = head + 1
      for _, d in ipairs({ { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }) do
        local nr, nc = r + d[1], c + d[2]
        if E.is_floor(nr, nc) then
          local n = E.index_of(nr, nc)
          if not seen[n] and not E.blocked[n] then
            if E.floor_at[n]:find('path_', 1, true) ~= nil then return n end
            seen[n] = true
            q[#q + 1] = n
          end
        end
      end
    end
    return nil
  end
  local a, b, span = nil, nil, -1
  for i = 1, #feet do
    local ar, ac = rc(feet[i])
    for j = i + 1, #feet do
      local br, bc = rc(feet[j])
      local d = math.abs(ar - br) + math.abs(ac - bc)
      if d > span then a, b, span = i, j, d end
    end
  end
  if a == nil then
    if #feet == 1 then M.paint_path(E, feet[1], mid_idx, allow) end
    return
  end
  -- **The trunk bends through the room**: the two ways of the L meet at the corner nearer the middle, so the way
  -- crosses the wood instead of hugging its edge; a corner on the border is no bend at all.
  local ar, ac = rc(feet[a])
  local br, bc = rc(feet[b])
  local bend = nil
  if depth ~= nil and ar ~= br and ac ~= bc then
    local d1, d2 = depth(ar, bc), depth(br, ac)
    local r, c = (d2 > d1) and br or ar, (d2 > d1) and ac or bc
    if depth(r, c) > 0 then bend = E.index_of(r, c) end
  end
  if bend ~= nil then
    M.paint_path(E, feet[a], bend, allow)
    M.paint_path(E, bend, feet[b], allow)
  else
    M.paint_path(E, feet[a], feet[b], allow)
  end
  for i = 1, #feet do
    if i ~= a and i ~= b then
      local into = nearest_way(feet[i])
      if into ~= nil then M.paint_path(E, feet[i], into, allow) end
    end
  end
end

function M.find_path(E, target_r, target_c, tx, ty)
  local index_of, blocked, portal_at, cols = E.index_of, E.blocked, E.portal_at, E.cols
  local start = index_of(E.player_r, E.player_c)
  local target = (target_r ~= nil) and index_of(target_r, target_c) or nil
  if target == start then return nil end
  -- **A character does not stop the knight**: the people of the room are crossed and not walked round, so the
  -- cell of a character is like any other floor of the room (`show` of the script no longer blocks it either).
  if target ~= nil and blocked[target] then target = nil end
  local target_portal = target and portal_at[target]
  local target_foot = target_portal and target_portal.foot_idx or nil
  local parent, seen, queue = {}, { [start] = true }, { start }
  local head = 1
  local best, best_d = nil, nil
  local dirs = E.dirs
  while head <= #queue do
    local at = queue[head]
    head = head + 1
    if at == target then break end
    if portal_at[at] == nil then
      local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
      if tx ~= nil then
        local wx, wy = E.cell_world(r, c)
        local d = (wx - tx) ^ 2 + (wy - ty) ^ 2
        if best_d == nil or d < best_d then best, best_d = at, d end
      end
      for i = 1, 4 do
        local dr, dc = dirs[i][1], dirs[i][2]
        local nr, nc = r + dr, c + dc
        if E.is_floor(nr, nc) then
          local n = index_of(nr, nc)
          if not seen[n] and not blocked[n] then
            local ok
            if portal_at[n] ~= nil then
              ok = (n == target and at == target_foot)
            else
              ok = E.can_cross(at, n, dr, dc)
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
  if target == nil or not seen[target] then target = best end
  if target == nil or target == start then return nil end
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

-- **Whether every door landing and the entrance are reachable** (docs/30): the flood starts at the
-- entrance, the first door landing or the first free cell, and walks the floor; an open room lets
-- skeletons cross protected cells, so it needs a second flood that respects them and covers all.
local connected_dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
local connected_seen, connected_queue, connected_gen = {}, {}, 0
function M.connected(E)
  local floor_at, blocked, portal_at = E.floor_at, E.blocked, E.portal_at
  local portals, floor_cells, protected_cells = E.portals, E.floor_cells, E.protected_cells
  local cols, rows = E.cols, E.rows
  local function is_floor(row, col)
    if row < 1 or row > rows or col < 1 or col > cols then return false end
    return floor_at[(row - 1) * cols + col] ~= nil
  end
  local start = E.entrance_idx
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
  local function flood(walls)
    connected_gen = connected_gen + 1
    local gen = connected_gen
    local head, tail = 1, 1
    connected_queue[1], connected_seen[start] = start, gen
    while head <= tail do
      local at = connected_queue[head]
      head = head + 1
      local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
      for i = 1, 4 do
        local dr, dc = connected_dirs[i][1], connected_dirs[i][2]
        local nr, nc = r + dr, c + dc
        if is_floor(nr, nc) then
          local n = (nr - 1) * cols + nc
          if connected_seen[n] ~= gen and not blocked[n] and portal_at[n] == nil and
             (not walls or not protected_cells[n]) then
            connected_seen[n] = gen
            tail = tail + 1
            connected_queue[tail] = n
          end
        end
      end
    end
    return gen
  end
  local function all_free(gen)
    for i = 1, #floor_cells do
      local idx = floor_cells[i]
      if floor_at[idx] ~= nil and not blocked[idx] and portal_at[idx] == nil and
         not protected_cells[idx] and connected_seen[idx] ~= gen then return false end
    end
    return true
  end
  local gen = flood(false)
  for i = 1, #portals do
    if connected_seen[portals[i].foot_idx] ~= gen then return false end
  end
  if E.entrance_idx ~= nil and connected_seen[E.entrance_idx] ~= gen then return false end
  if not all_free(gen) then return false end
  if E.open then return true end
  return all_free(flood(true))
end

local function centre_axis(at, view, lo, hi, cam, edge, step, turn, back)
  if hi - lo < step then return math.floor((lo + hi) / 2), false end
  if cam == nil or cam < lo or cam > hi then
    return math.max(lo, math.min(hi, math.floor(at - view / 2))), false
  end
  if edge * 2 >= view then edge = view // 4 end
  local near, far, screen = edge, view - edge, at - cam
  local band = far - near
  if screen >= near and screen <= far and (not turn or (screen - near > band / 2 and far - screen > band / 2)) then
    return cam, false
  end
  local place = math.min(edge + back * step, view // 2)
  local want = (screen - near <= far - screen) and (at - (view - place)) or (at - place)
  local turned = math.max(lo, math.min(hi, math.floor(want)))
  return turned, turned ~= cam
end

-- Camera of a cell; a step knows if the map moves.
function M.cam_for(E, r, c)
  local min_x, max_x, min_y, max_y = nil, nil, nil, nil
  for rr = 1, E.rows do
    for cc = 1, E.cols do
      local idx = E.index_of(rr, cc)
      if E.room_at[idx] == E.view_room then
        local wx, wy = (cc - rr) * E.step_x, (cc + rr - 2) * E.step_y
        if min_x == nil or wx < min_x then min_x = wx end
        if max_x == nil or wx > max_x then max_x = wx end
        if min_y == nil or wy < min_y then min_y = wy end
        if max_y == nil or wy > max_y then max_y = wy end
      end
    end
  end
  if min_x == nil then return nil, nil end
  local keep = E.cam_room == E.view_room
  local lox, hix = min_x + E.box.left, max_x + E.box.right - E.map_w
  local loy, hiy = min_y + E.box.top, max_y + E.box.bottom - E.map_h
  local at_x, at_y = (c - r) * E.step_x, (c + r - 2) * E.step_y + E.char.h // 2 - E.char.y
  local camx, camy = keep and E.cam_x or nil, keep and E.cam_y or nil
  local cx, tx = centre_axis(at_x, E.map_w, lox, hix, camx, E.char.edge_x, E.step_x, false, E.char.back)
  local cy, ty = centre_axis(at_y, E.map_h, loy, hiy, camy, E.char.edge_y, E.step_y, false, E.char.back)
  if keep and tx ~= ty then
    if tx then
      cy = centre_axis(at_y, E.map_h, loy, hiy, camy, E.char.edge_y, E.step_y, true, E.char.back)
    else
      cx = centre_axis(at_x, E.map_w, lox, hix, camx, E.char.edge_x, E.step_x, true, E.char.back)
    end
  end
  return cx, cy
end

-- **The floor tiles of the scene from the top of the isometric view down and from the right to the left**: a screen
-- row holds the cells with the same `r + c`, and its rightmost cell is the one with the smaller row. The list is
-- capped to the floor cells table it was built for, so a room rebuilt for another walk gets its own order.
local floor_order_cells, floor_order_list
function M.floor_order(cols, rows, floor_at, index_of, cells)
  if floor_order_cells == cells and floor_order_list ~= nil then return floor_order_list end
  local list = {}
  for sum = 2, cols + rows do
    local cmin = math.max(1, sum - rows)
    local cmax = math.min(cols, sum - 1)
    for c = cmax, cmin, -1 do
      local idx = index_of(sum - c, c)
      if floor_at[idx] ~= nil then list[#list + 1] = idx end
    end
  end
  floor_order_cells, floor_order_list = cells, list
  return list
end

return M
