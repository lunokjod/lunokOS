local M = {}

-- **The probe log of a level**: the lines the tests read about the world, the view, the room and the cache.
-- The app passes what is its own in one table, because the generator, the rooms and the cache live there.
function M.layout(E)
  local visible = 0
  local b, view = E.box, E.view
  for r = 1, E.rows do
    for c = 1, E.cols do
      if E.room_at[E.index_of(r, c)] == E.view_room then
        local cx, cy = (c - r) * view[7] - view[5], (c + r - 2) * view[8] - view[6]
        if cx + b[3] > 0 and cx + b[1] < view[3] and cy + b[4] > 0 and cy + b[2] < view[4] then
          visible = visible + 1
        end
      end
    end
  end
  E.log(E.fmt(E.tag .. 'minimap x=%d y=%d size=%d radius=%d',
    E.mini.x, E.mini.y, E.mini.size, E.mini.radius))
  E.log(E.fmt(E.tag .. 'dungeon start=%d exit=%d reachable=%d',
    E.world.start or 0, E.world.exit or 0, E.world.exit_reachable and 1 or 0))
  E.log(E.fmt(E.tag .. 'plan check all=%d two_ways=%d attempts=%d',
    E.world.all_reachable and 1 or 0, E.world.exit_two_ways and 1 or 0, E.world.attempts or 1))
  E.log(E.fmt(E.tag .. 'view x=%d y=%d w=%d h=%d cam=%d,%d step=%d,%d anchor=%d,%d',
    E.view[1], E.view[2], E.view[3], E.view[4], E.view[5], E.view[6], E.view[7], E.view[8], -E.view[9], -E.view[10]))
  if E.combat ~= nil and E.combat.item_at ~= nil then
    local chest = E.mission ~= nil and E.mission.chest or nil
    for idx in pairs(E.combat.item_at) do
      local r, c = (idx - 1) // E.cols + 1, (idx - 1) % E.cols + 1
      if chest == nil or chest.r ~= r or chest.c ~= c then
        E.log(E.fmt(E.tag .. 'item %d,%d', r, c))
      end
    end
  end
  local theme = (E.room ~= nil) and E.room.role or 'none'
  E.log(E.fmt(E.tag .. 'level depth=%d seed=%d room=%d theme=%s cols=%d rows=%d floor=%d visible=%d connected=%d',
    E.depth, E.seed, E.room_id, theme, E.cols, E.rows, E.floor_count, visible, E.connected and 1 or 0))
  E.log(E.tag .. 'pool ' .. E.rooms.pool_themes())
  E.log(E.tag .. 'roles ' .. E.rooms.plan_roles(E.world))
  local tiers = { specific = 0, secondary = 0, fill = 0 }
  for i = 1, #E.world.rooms do
    local r = E.world.rooms[i]
    if r.grid_col ~= nil and r.tier ~= nil then
      tiers[r.tier] = (tiers[r.tier] or 0) + 1
    end
  end
  E.log(E.fmt(E.tag .. 'architect zones=%s specific=%d secondary=%d fill=%d',
    E.architect.zone_names(), tiers.specific or 0, tiers.secondary or 0, tiers.fill or 0))
  for i = 1, #E.world.rooms do
    local r = E.world.rooms[i]
    if r.grid_col ~= nil then
      E.log(E.fmt(
        E.tag .. 'arch room=%d zone=%s tier=%s role=%s design=%s gc=%d gr=%d w=%d h=%d',
        r.id, r.zone or 'none', r.tier or 'none', r.role, r.design or 'none',
        r.grid_col, r.grid_row, r.w, r.h))
    end
  end
  E.log(E.fmt(E.tag .. 'shape carved=%d', E.cuts))
  local function box(key)
    local a = E.areas ~= nil and E.areas[key] or nil
    if a == nil then return 'none' end
    return E.fmt('%d,%d,%d,%d', a[1], a[2], a[3], a[4])
  end
  E.log(E.tag .. 'areas pen=' .. box('pen') .. ' home=' .. box('home') .. ' field=' .. box('field'))
  local place_order = E.areas ~= nil and E.areas.place_order or nil
  if place_order ~= nil then
    for i = 1, #place_order do
      local id = place_order[i]
      local at = E.areas.places ~= nil and E.areas.places[id] or nil
      if at ~= nil then E.log(E.fmt(E.tag .. 'story %s %d,%d', id, at.r, at.c)) end
    end
  end
  local signs = E.areas ~= nil and E.areas.signs or nil
  if signs ~= nil then
    for i = 1, #signs do
      local s = signs[i]
      E.log(E.fmt(E.tag .. 'sign %s %d,%d', s.title, s.r, s.c))
    end
  end
  local sr = E.world.rooms[E.world.start or 1]
  local er = E.world.rooms[E.world.exit or 1]
  if sr ~= nil and er ~= nil then
    E.log(E.fmt(E.tag .. 'plan rooms=%d corridors=%d start_size=%dx%d exit_size=%dx%d',
      #E.world.rooms, E.world.corridors or 0, sr.w, sr.h, er.w, er.h))
  end
  local doors, rich, gardens = 0, 0, 0
  for i = 1, #E.world.rooms do
    local r = E.world.rooms[i]
    doors = doors + #r.door_list
    if r.grid_col ~= nil and #r.door_list > 2 then rich = rich + 1 end
    if r.role == 'castle_garden' or r.role == 'abbey_garden' then gardens = gardens + 1 end
  end
  E.log(E.fmt(E.tag .. 'network doors=%d rich=%d gardens=%d', doors, rich, gardens))
  local path_tiles, castle_tiles = 0, 0
  for i = 1, #E.floors do
    local name = E.floor[E.floors[i]] or ''
    if name:find('path_', 1, true) then path_tiles = path_tiles + 1
    elseif name:find('floor_cobble', 1, true) then castle_tiles = castle_tiles + 1 end
  end
  E.log(E.fmt(E.tag .. 'forest path=%d castle=%d', path_tiles, castle_tiles))
  local chars = {}
  for r = 1, E.rows do
    for c = 1, E.cols do
      local idx = E.index_of(r, c)
      local ch
      if E.floor[idx] == nil then ch = '_'
      elseif idx == E.entrance then ch = 'E'
      elseif E.portal_at[idx] ~= nil then
        local kind = E.portal_at[idx].kind
        ch = (kind == 'door') and 'D' or ((kind == 'up') and 'U' or 'X')
      elseif E.blocked[idx] then ch = 'o'
      else ch = '.' end
      chars[#chars + 1] = ch
    end
  end
  E.log(E.tag .. 'grid ' .. table.concat(chars))
  for i = 1, #E.portals do
    local p = E.portals[i]
    E.log(E.fmt(E.tag .. 'portal %s %d,%d foot=%d,%d to=%d',
      p.kind, p.r, p.c, p.foot_r, p.foot_c, p.to_room or 0))
  end
  local landing = E.rooms.portal_landing(E.portals, E.index_of, E.cols, E.rows)
  local blocked_props = 0
  for idx in pairs(landing) do
    -- A wall prop counts too: no prop hangs on the wall beside a door, either side.
    if E.cell_wallprop[idx] ~= nil or
       (E.blocked[idx] and E.cell_obj[idx] ~= nil and E.portal_at[idx] == nil) then
      blocked_props = blocked_props + 1
    end
  end
  E.log(E.fmt(E.tag .. 'landing blocked=%d', blocked_props))
  E.log(E.fmt(E.tag .. 'hour %d', E.mini.hour or 0))
  if E.mission ~= nil then
    local m, chest = E.mission, E.mission.chest
    local reward = m.reward or {}
    E.log(E.fmt(E.tag .. 'mission seed=%d giver=%d/%s target=%d/%s state=%s chest=%d,%d reward=%s:%s',
      m.seed, m.giver_room, m.giver_kind, m.target_room, m.target_kind, m.state,
      chest and chest.r or 0, chest and chest.c or 0, reward.kind or 'none',
      tostring(reward.id or reward.amount)))
  end
  E.log(E.fmt(E.tag .. 'cache hit=%d miss=%d', E.cache.hits, E.cache.misses))
  E.say()
  E.state()
end

-- **Where the time goes** (docs/96, phase 0): counts and milliseconds of the paths a step and a turn pay.
function M.perf(E)
  local p = E.perf
  local blocks = #E.cache.keys
  E.log(E.fmt(E.tag ..
    'perf base=%d/%dms/%dspr hit=%d miss=%d capfail=%d blockfail=%d blit=%d/%dB/%dms ' ..
    'combat=%d/%dms mini=%d/%dms save=%d/%dms loading=%d/%dms show=%d/%dms clean=%d/%dms ' ..
    'present=%d/%dms wait=%d/%dms images=%d walk=%d/%dms/%dp turn=%d/%dms/%dp ' ..
    'mapbytes=%d blocks=%d session=%dB',
    p.base_n, p.base_ms, p.base_spr, E.cache.hits, E.cache.misses, p.capfail, p.blockfail,
    p.blit_n, p.blit_b, p.blit_ms, p.combat_n, p.combat_ms, p.mini_n, p.mini_ms,
    p.save_n, p.save_ms, p.loading_n, p.loading_ms, p.show_n, p.show_ms,
    p.clean_n, p.clean_ms, p.present_n, p.present_ms, p.wait_n, p.wait_ms,
    E.images, p.step_n, p.step_ms, p.step_p, p.turn_n, p.turn_ms, p.turn_p,
    E.map_bytes, blocks, blocks * (E.cache.header + E.map_bytes)))
end

return M
