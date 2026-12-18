local M = {}

function M.paint_path(E, from_idx, to_idx)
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
    if r > 1 and path_cells[E.index_of(r - 1, c)] then parts[#parts + 1] = 'ne' end
    if c < cols and path_cells[E.index_of(r, c + 1)] then parts[#parts + 1] = 'se' end
    if r < rows and path_cells[E.index_of(r + 1, c)] then parts[#parts + 1] = 'sw' end
    if c > 1 and path_cells[E.index_of(r, c - 1)] then parts[#parts + 1] = 'nw' end
    floor_at[idx] = (#parts == 0) and 'path_dirt_edges_isolated' or
                    ('path_dirt_edges_' .. table.concat(parts, '_'))
    protected_cells[idx] = true
  end
end

-- Screen-pixel radius that covers the three front cells around the knight and not the next ring.
local kBubble2 = 92 * 92

local function hidden_by_bubble(wx, wy, rank, px, py)
  if rank <= 100 then return false end
  local dx, dy = wx - px, wy - py
  if dx * dx + dy * dy > kBubble2 then return false end
  return wy > py or (wy == py and (wx > px or wx == px))
end

local function occlusion_box(E, view, px, py, cam_x, cam_y)
  if E == nil then return nil end
  local cols, rows = E.cols, E.rows
  local gr = math.floor((py / 32 - px / 64 + 2) / 2 + 0.5)
  local gc = math.floor((px / 64 + py / 32 + 2) / 2 + 0.5)
  local x0, y0, x1, y1
  local function add(bx, by)
    if x0 == nil or bx < x0 then x0 = bx end
    if y0 == nil or by < y0 then y0 = by end
    if x1 == nil or bx + 128 > x1 then x1 = bx + 128 end
    if y1 == nil or by + 160 > y1 then y1 = by + 160 end
  end
  for r = math.max(1, gr - 2), math.min(rows, gr + 2) do
    for c = math.max(1, gc - 2), math.min(cols, gc + 2) do
      local idx = (r - 1) * cols + c
      if E.room_at[idx] == view and E.floor_at[idx] ~= nil then
        local wx, wy = (c - r) * 64, (c + r - 2) * 32
        local sx, sy = wx - cam_x - 64, wy - cam_y - 128
        if hidden_by_bubble(wx, wy, 110, px, py) then
          if E.cell_wall_se[idx] ~= nil then add(sx, sy) end
          if E.cell_wall_sw[idx] ~= nil then add(sx, sy) end
        end
      end
    end
  end
  if x0 == nil then return nil end
  return { x0, y0, x1 - x0, y1 - y0 }
end

M.hidden = hidden_by_bubble
M.occlusion_box = occlusion_box

return M
