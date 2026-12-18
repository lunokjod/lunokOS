local M = {}
local npcs = require('npcs')
local rooms = require('rooms')

function M.patrol_route(ctx, theme, seed, slot)
  local oy, ox, rw, rh = ctx.oy, ctx.ox, ctx.rw, ctx.rh
  local floor_at, room_at, blocked = ctx.floor_at, ctx.room_at, ctx.blocked
  local protected_cells, portal_at, index_of = ctx.protected_cells, ctx.portal_at, ctx.index_of
  local cells = {}
  for r = oy + 1, oy + rh do
    for c = ox + 1, ox + rw do
      local idx = index_of(r, c)
      if floor_at[idx] ~= nil and room_at[idx] == 1 and not blocked[idx] and
         not protected_cells[idx] and portal_at[idx] == nil then
        cells[#cells + 1] = { r = r, c = c, idx = idx }
      end
    end
  end
  if #cells < 2 then return nil end
  local state = (seed + slot * 2654435761) % 4294967296
  if state == 0 then state = 1 end
  local function prnd(n)
    state = (state * 1664525 + 1013904223) % 4294967296
    return state % n
  end
  local function dist2(a, b)
    local dr, dc = a.r - b.r, a.c - b.c
    return dr * dr + dc * dc
  end
  local route, chosen = {}, {}
  local first = cells[prnd(#cells) + 1]
  route[1], chosen[first.idx] = first, true
  local want = (theme == 'corridor') and (2 + prnd(2)) or (3 + prnd(3))
  if want > #cells then want = #cells end
  while #route < want do
    local pick, best = nil, -1
    local function consider(cell)
      if chosen[cell.idx] then return end
      local near = 1e9
      for i = 1, #route do
        local d = dist2(cell, route[i])
        if d < near then near = d end
      end
      if near > best then pick, best = cell, near end
    end
    for _ = 1, math.min(#cells, 24) do consider(cells[prnd(#cells) + 1]) end
    if pick == nil then
      for i = 1, #cells do consider(cells[i]) end
    end
    if pick == nil then break end
    chosen[pick.idx] = true
    route[#route + 1] = pick
  end
  return route
end

function M.report(combat, probe)
  if not probe then return end
  console.print(string.format('[dungeon_o_clock] combat hp=%d enemies=%d hearts=%d',
    combat.hp, #combat.enemies, #combat.pickups))
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if e.neutral then
      console.print(string.format('[dungeon_o_clock] npc %s %d,%d dir=%s action=%s patrol=%d',
        e.variant, e.r, e.c, e.dir, e.action, #(e.patrol or {})))
    else
      console.print(string.format('[dungeon_o_clock] enemy %s %d,%d hp=%d alive=%d patrol=%d alert=%d',
        e.variant, e.r, e.c, e.hp, e.alive and 1 or 0, #(e.patrol or {}), e.alerted and 1 or 0))
    end
  end
end

local function assign_patrol(E)
  local rec, combat = E.rec, E.combat
  local patrol_kind = nil
  if rec.theme == 'corridor' then
    patrol_kind = 'corridor'
  elseif rec.w * rec.h >= 56 or npcs.is_peaceful(rec.theme) then
    patrol_kind = 'large'
  end
  if patrol_kind == nil then return end
  local patrol_env = { oy = E.oy, ox = E.ox, rw = E.rw, rh = E.rh, floor_at = E.floor_at,
    room_at = E.room_at, blocked = E.blocked, protected_cells = E.protected_cells,
    portal_at = E.portal_at, index_of = E.index_of }
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    if e.alive and (not e.neutral or npcs.mobile[e.variant]) then
      e.patrol = M.patrol_route(patrol_env, patrol_kind, rec.room_seed, i)
      e.patrol_i = 1
    end
  end
end

function M.populate(E)
  local rec, combat = E.rec, E.combat
  local oy, ox, rw, rh = E.oy, E.ox, E.rw, E.rh
  local index_of, floor_at, blocked = E.index_of, E.floor_at, E.blocked
  local protected_cells, portal_at, cell_obj = E.protected_cells, E.portal_at, E.cell_obj
  local at = combat.at
  if rec.enemies ~= nil then
    for i = 1, #rec.enemies do
      local s = rec.enemies[i]
      local r, c = tonumber(s.r), tonumber(s.c)
      if r ~= nil and c ~= nil and r >= oy + 1 and r <= oy + rh and c >= ox + 1 and c <= ox + rw then
        local idx = index_of(r, c)
        if floor_at[idx] ~= nil and not blocked[idx] and not protected_cells[idx] and
           portal_at[idx] == nil and at[idx] == nil and combat.pickup_at[idx] == nil then
          local neutral = npcs.is_npc(s.variant)
          local variant = s.variant
          if not neutral and combat.types[variant] == nil then variant = 'skeleton_unarmed' end
          local info = combat.types[variant]
          local hp = neutral and 1 or (tonumber(s.hp) or info.hp)
          local max_hp = neutral and 1 or info.hp
          local alive = neutral and true or s.alive == true
          local e = {
            variant = variant, r = r, c = c, room = 1,
            hp = alive and hp or 0, max_hp = max_hp, dir = 'se',
            action = alive and 'idle' or 'death', anim_frame = alive and 0 or 2,
            draw_x = (c - r) * 64, draw_y = (c + r - 2) * 32,
            alive = alive, alerted = false, neutral = neutral,
          }
          combat.enemies[#combat.enemies + 1] = e
          if alive then
            at[idx] = e
            blocked[idx] = true
            local ok = E.path_exists()
            blocked[idx] = false
            if not ok then
              at[idx] = nil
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
           at[idx] == nil and cell_obj[idx] == nil and combat.pickup_at[idx] == nil then
          cells[#cells + 1] = { r = r, c = c, idx = idx }
        end
      end
    end
    local want = rooms.enemy_wanted(rec.theme, rec.room, rec.w, rec.h)
    local made = 0
    for _ = 1, want * 5 do
      if made >= want or #cells == 0 then break end
      local cell = table.remove(cells, E.rnd(#cells) + 1)
      local variant = variants[E.rnd(3) + 1]
      local info = combat.types[variant]
      local e = {
        variant = variant, r = cell.r, c = cell.c, room = 1,
        hp = info.hp, max_hp = info.hp, dir = 'se', action = 'idle', anim_frame = 0,
        draw_x = (cell.c - cell.r) * 64, draw_y = (cell.c + cell.r - 2) * 32,
        alive = true, alerted = false,
      }
      at[cell.idx] = e
      combat.enemies[#combat.enemies + 1] = e
      blocked[cell.idx] = true
      local ok = E.path_exists()
      blocked[cell.idx] = false
      if ok then
        made = made + 1
      else
        at[cell.idx] = nil
        combat.enemies[#combat.enemies] = nil
      end
    end
  end
  assign_patrol(E)
end

function M.spawn_npcs(E)
  if E.rec.enemies ~= nil then return end
  if npcs.spawn(E) > 0 then assign_patrol(E) end
end

function M.npc_step(ctx, e)
  return npcs.step(ctx, e, M.step_toward)
end

function M.dir_to(r0, c0, r1, c1)
  local dr, dc = r1 - r0, c1 - c0
  if dc == 1 then return 'se' elseif dc == -1 then return 'nw' elseif dr == 1 then return 'sw' else return 'ne' end
end

function M.sees(ctx, e, pr, pc)
  local index_of, room_at, floor_at, blocked = ctx.index_of, ctx.room_at, ctx.floor_at, ctx.blocked
  local er, ec = e.r, e.c
  local proom = room_at[index_of(er, ec)]
  if proom == nil or room_at[index_of(pr, pc)] ~= proom then return false end
  local dr, dc = pr - er, pc - ec
  if math.abs(dr) + math.abs(dc) <= 1 then return true end
  local steps = math.max(math.abs(dr), math.abs(dc))
  for i = 1, steps - 1 do
    local r = math.floor(er + dr * i / steps + 0.5)
    local c = math.floor(ec + dc * i / steps + 0.5)
    local ci = index_of(r, c)
    if floor_at[ci] == nil or blocked[ci] or room_at[ci] ~= proom then return false end
  end
  return true
end

function M.step_toward(ctx, e, tr, tc)
  local index_of, is_floor, cols = ctx.index_of, ctx.is_floor, ctx.cols
  local room_at, blocked, protected_cells, at = ctx.room_at, ctx.blocked, ctx.protected_cells, ctx.at
  local start, target = index_of(e.r, e.c), index_of(tr, tc)
  local parent, seen, queue = {}, { [start] = true }, { start }
  local head = 1
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  local room = room_at[start]
  while head <= #queue do
    local here = queue[head]
    head = head + 1
    if here == target then break end
    local r, c = (here - 1) // cols + 1, (here - 1) % cols + 1
    for i = 1, 4 do
      local nr, nc = r + dirs[i][1], c + dirs[i][2]
      if is_floor(nr, nc) then
        local n = index_of(nr, nc)
        if not seen[n] and not blocked[n] and room_at[n] == room and
           at[n] == nil and (n == target or not protected_cells[n]) then
          seen[n] = true
          parent[n] = here
          queue[#queue + 1] = n
        end
      end
    end
  end
  if not seen[target] then return nil end
  local here = target
  while parent[here] ~= nil and parent[here] ~= start do here = parent[here] end
  if here == target or parent[here] ~= start then return nil end
  return (here - 1) // cols + 1, (here - 1) % cols + 1
end

return M
