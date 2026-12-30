local M = {}

-- **The probe does not walk anybody**: a run that only reads the room leaves every character on the cell the record gave
-- it, so a case that has to stand the knight beside a dog or a heart finds it there (`probe.lua` says so and `enemy.lua`
-- obeys it). The walking is the game's and not the measure's.
do
  local asked = (app ~= nil and app.args ~= nil) and tostring(app.args.path or '') or ''
  if asked:find('probe', 1, true) ~= nil then require('enemy').frozen = true end
end

-- **The timers of the probe**: one counter pair per call of the app, written only when the app says it probes, so
-- outside the probe build a timed call costs a comparison and no clock (docs/96).
M.timers = {
  base_n = 0, base_ms = 0, base_spr = 0, capfail = 0, blockfail = 0,
  blit_n = 0, blit_b = 0, blit_ms = 0, combat_n = 0, combat_ms = 0,
  mini_n = 0, mini_ms = 0, save_n = 0, save_ms = 0, loading_n = 0, loading_ms = 0,
  show_n = 0, show_ms = 0, clean_n = 0, clean_ms = 0, present_n = 0, present_ms = 0,
  wait_n = 0, wait_ms = 0, step_n = 0, step_ms = 0, step_p = 0, turn_n = 0, turn_ms = 0,
  turn_p = 0,
}
function M.timers.p_add(walk)
  if walk.step_p0 then
    M.timers.step_p = M.timers.step_p + M.timers.present_n - walk.step_p0
    walk.step_p0 = nil
  end
end
function M.timers.call(key, fn, ...)
  if not M.timers.on then return fn(...) end
  local t0 = sys.time_ms()
  local r = fn(...)
  M.timers[key .. '_n'] = (M.timers[key .. '_n'] or 0) + 1
  M.timers[key .. '_ms'] = (M.timers[key .. '_ms'] or 0) + sys.time_ms() - t0
  return r
end

-- **The people at the task of the hour**: a neutral person with a goal is put on the goal cell, as after his walk, so
-- the pose of its act (praying, sitting) is the one drawn and the report speaks of the room the picture shows — a
-- person on his way has no bubble (`enemy.want_talk`) until he is there. The frozen probe never walks anybody, so
-- this is where the hour's walk is already over.
local function settle(E)
  if E.combat == nil or E.combat.enemies == nil then return end
  local sc = require('script')
  local stepx, stepy = E.view[7], E.view[8]
  for i = 1, #E.combat.enemies do
    local e = E.combat.enemies[i]
    local goal = e.goal
    if goal ~= nil and e.alive ~= false and not sc.is_monster_npc(e.variant) then
      local from, to = E.index_of(e.r, e.c), E.index_of(goal.r, goal.c)
      if E.floor[to] ~= nil and not E.blocked[to] and
         (E.combat.at[to] == nil or E.combat.at[to] == e) then
        if E.combat.at[from] == e then E.combat.at[from] = nil end
        E.combat.at[to] = e
        e.r, e.c = goal.r, goal.c
        e.draw_x, e.draw_y = (e.c - e.r) * stepx, (e.c + e.r - 2) * stepy
        e.goal = nil
      end
    end
  end
end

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
  -- **What the dressing of the room put down**: the names of the props of the floor and of the walls, once each, so a
  -- layout is checked from the log and not only from the picture.
  local objs, hangs, seen = {}, {}, {}
  if E.cell_obj ~= nil then
    for i = 1, E.cols * E.rows do
      local name = E.cell_obj[i]
      if name ~= nil and not seen[name] then seen[name] = true; objs[#objs + 1] = name end
      local hang = E.cell_wallprop ~= nil and E.cell_wallprop[i] or nil
      if hang ~= nil and not seen[hang] then seen[hang] = true; hangs[#hangs + 1] = hang end
    end
  end
  table.sort(objs)
  table.sort(hangs)
  E.log(E.tag .. 'props ' .. table.concat(objs, ' '))
  E.log(E.tag .. 'hangs ' .. table.concat(hangs, ' '))
  -- **Where the tall trees stand** (30/12/2026): the cell of every tree of the floor, so a case can stand the knight
  -- behind one and ask whether the drawing of the tree hides him.
  local trees = {}
  if E.cell_obj ~= nil then
    for i = 1, E.cols * E.rows do
      local name = E.cell_obj[i]
      if name ~= nil and name:sub(1, 5) == 'tree_' then
        trees[#trees + 1] = E.fmt('%d,%d:%s', (i - 1) // E.cols + 1, (i - 1) % E.cols + 1, name)
      end
    end
  end
  E.log(E.tag .. 'trees ' .. table.concat(trees, ' '))
  local place_order = E.areas ~= nil and E.areas.place_order or nil
  if place_order ~= nil then
    for i = 1, #place_order do
      local id = place_order[i]
      local at = E.areas.places ~= nil and E.areas.places[id] or nil
      if at ~= nil then E.log(E.fmt(E.tag .. 'story %s %d,%d', id, at.r, at.c)) end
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
  -- **The cobbled plaza of the crossroads is the one paving the surface carries**: any cobble off it is castle
  -- masonry, which the surface must not have.
  local road = E.areas ~= nil and E.areas.crossroads or nil
  for i = 1, #E.floors do
    local idx = E.floors[i]
    local name = E.floor[idx] or ''
    if name:find('path_', 1, true) then
      path_tiles = path_tiles + 1
    elseif name:find('floor_cobble', 1, true) then
      local r, c = (idx - 1) // E.cols + 1, (idx - 1) % E.cols + 1
      if road == nil or math.abs(r - road[1]) > 2 or math.abs(c - road[2]) > 2 then
        castle_tiles = castle_tiles + 1
      end
    end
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
  local blocked_props, where = 0, {}
  for idx in pairs(landing) do
    -- A wall prop counts too: no prop hangs on the wall beside a door, either side.
    local wall = E.cell_wallprop[idx] ~= nil
    if wall or (E.blocked[idx] and E.cell_obj[idx] ~= nil and E.portal_at[idx] == nil) then
      blocked_props = blocked_props + 1
      -- **What stands on a landing and where**: the line names every cell, so a failure says which prop and which
      -- door it covers instead of a count with no place on the map.
      where[#where + 1] = E.fmt('%d,%d:%s', (idx - 1) // E.cols + 1, (idx - 1) % E.cols + 1,
        tostring(wall and E.cell_wallprop[idx] or E.cell_obj[idx]))
    end
  end
  table.sort(where)
  E.log(E.fmt(E.tag .. 'landing blocked=%d%s', blocked_props,
    blocked_props > 0 and (' at ' .. table.concat(where, ' ')) or ''))
  -- **The oak of the season**: the sprite the wood asks for, which carries the season of the run on its name.
  E.log(E.fmt(E.tag .. 'hour %d season %s tree %s', E.mini.hour or 0, require('minimap').season(E.mini),
    require('tile_anchors').path('tree_oak_young')))
  if E.mission ~= nil then
    local m, chest = E.mission, E.mission.chest
    local reward = m.reward or {}
    E.log(E.fmt(E.tag .. 'mission seed=%d giver=%d/%s target=%d/%s state=%s chest=%d,%d reward=%s:%s',
      m.seed, m.giver_room, m.giver_kind, m.target_room, m.target_kind, m.state,
      chest and chest.r or 0, chest and chest.c or 0, reward.kind or 'none',
      tostring(reward.id or reward.amount)))
  end
  E.log(E.fmt(E.tag .. 'cache hit=%d miss=%d', E.cache.hits, E.cache.misses))
  settle(E)
  E.say()
  E.state()
  local asked = (app ~= nil and app.args ~= nil) and tostring(app.args.path or '') or ''
  if asked:find('shot', 1, true) ~= nil then
    M.shot(E)
    app.exit()
  end
end

-- **The whole room as a list of pictures**: with `probe shot` the app lays out every sprite of the room — floors,
-- rugs, walls, props, objects, the people and the hearts — in the order the page draws them, with the world point
-- of its anchor, so a tool outside the board composes the full room as a PNG at real size.
function M.shot(E)
  local anchors = require('tile_anchors')
  local grid = require('grid')
  local stepx, stepy = E.view[7], E.view[8]
  local function world(r, c) return (c - r) * stepx, (c + r - 2) * stepy end
  local ops = {}
  local function add(name, ax, ay)
    if name == nil or anchors.box(name) == nil then return end
    ops[#ops + 1] = E.fmt('pic %d %d %s', ax, ay, name)
  end
  local function diagonal(fn)
    for sum = 2, E.cols + E.rows do
      local cmin = math.max(1, sum - E.rows)
      local cmax = math.min(E.cols, sum - 1)
      for c = cmax, cmin, -1 do
        local r = sum - c
        local idx = E.index_of(r, c)
        if E.room_at[idx] == E.view_room then fn(idx, r, c) end
      end
    end
  end
  local order = grid.floor_order(E.cols, E.rows, E.floor, E.index_of, E.floors)
  for i = 1, #order do
    local idx = order[i]
    if E.room_at[idx] == E.view_room then
      local wx, wy = world((idx - 1) // E.cols + 1, (idx - 1) % E.cols + 1)
      add(E.floor[idx], wx, wy)
    end
  end
  diagonal(function(idx, r, c)
    local name = E.cell_rug ~= nil and E.cell_rug[idx] or nil
    if name ~= nil then local wx, wy = world(r, c); add(name, wx, wy) end
  end)
  local draw = {}
  local function add_draw(rank, name, ox, oy, dup, wx, wy)
    if name == nil then return nil end
    local g = anchors.box(name)
    if g == nil then return nil end
    local dy = (dup ~= nil) and dup or (g[2] - g[4])
    draw[#draw + 1] = { wy = wy, wx = wx, dy = dy, rank = rank, name = name, ox = ox or 0, oy = oy or 0 }
    return dy
  end
  diagonal(function(idx, r, c)
    if E.floor[idx] == nil then return end
    local wx, wy = world(r, c)
    add_draw(10, E.cell_wall_ne and E.cell_wall_ne[idx], 0, 0, -stepy // 2, wx, wy)
    add_draw(20, E.cell_wall_nw and E.cell_wall_nw[idx], 0, 0, -stepy // 2, wx, wy)
    add_draw(30, E.cell_wallprop and E.cell_wallprop[idx], 0, 0, -stepy // 2, wx, wy)
    local obj_dy = add_draw(40, E.cell_obj and E.cell_obj[idx], 0, 0, nil, wx, wy)
    local surface = E.cell_surf and E.cell_surf[idx] or nil
    if surface ~= nil then
      for j = 1, #surface do
        local item = surface[j]
        add_draw(50 + j, item.name, item.ox, item.oy - item.lift, (obj_dy or 0) + 1, wx, wy)
      end
    end
    add_draw(110, E.cell_wall_se and E.cell_wall_se[idx], 0, 0, stepy // 2, wx, wy)
    add_draw(111, E.cell_wall_sw and E.cell_wall_sw[idx], 0, 0, stepy // 2, wx, wy)
  end)
  local feet = E.char_dy or 0
  settle(E)
  if E.player ~= nil and E.combat ~= nil and E.combat.player_sprite ~= nil then
    local wx, wy = world(E.player[1], E.player[2])
    add_draw(100, E.combat.player_sprite(), 0, 0, feet, wx, wy)
  end
  if E.combat ~= nil and E.combat.enemies ~= nil then
    for i = 1, #E.combat.enemies do
      local e = E.combat.enemies[i]
      if e.visible ~= false and E.room_at[E.index_of(e.r, e.c)] == E.view_room then
        local name = E.combat.enemy_sprite(e)
        -- The sitter is painted over its seat, as the game draws it: it takes the depth of the seat's footprint.
        local dy = feet
        if name ~= nil and name:find('_sit_', 1, true) ~= nil and E.cell_obj ~= nil then
          local seat = E.cell_obj[E.index_of(e.r, e.c)]
          local g = seat ~= nil and anchors.box(seat) or nil
          if g ~= nil and g[2] - g[4] >= dy then dy = g[2] - g[4] + 1 end
        end
        add_draw((not e.alive) and 99 or 100, name, 0, 0, dy, e.draw_x, e.draw_y)
      end
    end
  end
  local function before(a, b)
    local aw, bw = a.wy + a.dy, b.wy + b.dy
    if aw ~= bw then return aw < bw end
    if a.wx ~= b.wx then return a.wx > b.wx end
    return a.rank < b.rank
  end
  table.sort(draw, before)
  for i = 1, #draw do
    local d = draw[i]
    add(d.name, d.wx + d.ox, d.wy + d.oy)
  end
  if E.combat ~= nil and E.combat.pickups ~= nil then
    for i = 1, #E.combat.pickups do
      local p = E.combat.pickups[i]
      if E.room_at[p.idx] == E.view_room then
        local wx, wy = world(p.r, p.c)
        ops[#ops + 1] = E.fmt('heart %d %d', wx, wy - 8)
      end
    end
  end
  local theme = (E.room ~= nil) and E.room.role or 'none'
  E.log(E.fmt(E.tag .. 'shot begin room=%d seed=%d theme=%s zone=%s cols=%d rows=%d',
    E.room_id, E.seed, theme, anchors.zone, E.cols, E.rows))
  for i = 1, #ops do E.log(E.tag .. 'shot ' .. ops[i]) end
  E.log(E.tag .. 'shot end')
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
