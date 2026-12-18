local M = {}

M.peaceful = {
  forest = true, forest_deep = true, garden = true,
  castle_garden = true, abbey_garden = true,
  village = true, farm = true,
  castle_chapel = true, castle_chamber = true, castle_treasury = true,
}

M.kinds = {
  farmer = true, farmwoman = true, town_guard = true, gardener = true,
  horse = true, sheep = true, dog = true, cat = true,
  merchant = true, blacksmith = true, monk = true,
  castle_knight = true, nobleman = true,
}

M.mobile = {}
for _, name in ipairs({ 'farmer', 'town_guard', 'gardener', 'horse', 'sheep', 'dog' }) do
  M.mobile['npc_' .. name] = true
end

M.zones = {
  forest = { 'farmer', 'sheep', 'dog', 'cat', 'horse' },
  forest_deep = { 'farmer', 'sheep', 'cat', 'dog' },
  garden = { 'gardener', 'monk', 'cat', 'sheep' },
  castle_garden = { 'gardener', 'nobleman', 'cat', 'sheep' },
  abbey_garden = { 'gardener', 'monk', 'cat' },
  village = { 'farmer', 'farmwoman', 'merchant', 'blacksmith', 'town_guard',
              'horse', 'sheep', 'dog', 'cat' },
  farm = { 'farmer', 'farmwoman', 'horse', 'sheep', 'dog' },
  castle_chapel = { 'monk', 'castle_knight' },
  castle_chamber = { 'nobleman', 'castle_knight' },
  castle_treasury = { 'castle_knight', 'merchant' },
}

function M.is_peaceful(role)
  return M.peaceful[role] == true
end

function M.is_npc(variant)
  if type(variant) ~= 'string' or variant:sub(1, 4) ~= 'npc_' then return false end
  return M.kinds[variant:sub(5)] == true
end

function M.spawn(E)
  local choices = M.zones[E.theme]
  if choices == nil or #choices == 0 then return 0 end
  local area = E.rw * E.rh
  local want = 2 + ((area >= 70) and 1 or 0) + ((area >= 120) and 1 or 0)
  local cells = {}
  for r = E.oy + 1, E.oy + E.rh do
    for c = E.ox + 1, E.ox + E.rw do
      local idx = E.index_of(r, c)
      if E.floor_at[idx] ~= nil and not E.protected_cells[idx] and not E.blocked[idx] and
         E.portal_at[idx] == nil and E.combat.at[idx] == nil and E.cell_obj[idx] == nil and
         E.combat.pickup_at[idx] == nil then
        cells[#cells + 1] = { r = r, c = c, idx = idx }
      end
    end
  end
  if #cells == 0 then return 0 end
  local state = (E.seed + 0x9e3779b9) % 4294967296
  if state == 0 then state = 1 end
  local function prnd(n)
    state = (state * 1664525 + 1013904223) % 4294967296
    return state % n
  end
  local made = 0
  for _ = 1, want * 5 do
    if made >= want or #cells == 0 then break end
    local cell = table.remove(cells, prnd(#cells) + 1)
    local name = nil
    if made == 0 then
      for i = 1, #choices do
        if M.mobile['npc_' .. choices[i]] then name = choices[i]; break end
      end
    end
    if name == nil then name = choices[prnd(#choices) + 1] end
    local variant = 'npc_' .. name
    local e = {
      variant = variant, r = cell.r, c = cell.c, room = 1,
      hp = 1, max_hp = 1, dir = 'se', action = 'idle', anim_frame = 0,
      draw_x = (cell.c - cell.r) * E.stepx, draw_y = (cell.c + cell.r - 2) * E.stepy,
      alive = true, alerted = false, neutral = true,
    }
    E.combat.at[cell.idx] = e
    E.combat.enemies[#E.combat.enemies + 1] = e
    E.blocked[cell.idx] = true
    local ok = E.path_exists()
    E.blocked[cell.idx] = false
    if ok then
      made = made + 1
    else
      E.combat.at[cell.idx] = nil
      E.combat.enemies[#E.combat.enemies] = nil
    end
  end
  return made
end

function M.step(ctx, e, step)
  if not M.mobile[e.variant] or e.patrol == nil or #e.patrol == 0 then return nil end
  local at = e.patrol_i or 1
  local wp = e.patrol[at]
  local nr, nc = step(ctx, e, wp.r, wp.c)
  if nr == nil then
    at = (at % #e.patrol) + 1
    e.patrol_i = at
    wp = e.patrol[at]
    nr, nc = step(ctx, e, wp.r, wp.c)
  end
  if nr == nil then return nil end
  if ctx.player_r ~= nil and nr == ctx.player_r and nc == ctx.player_c then return nil end
  return nr, nc
end

return M
