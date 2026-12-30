-- The combat queue, the walk of the turn and the strike of two characters.
-- The entry hands its state and helpers once through `install`.

local M = {}
local floor = math.floor

function M.install(e)
  local combat, walk = e.combat, e.walk
  local kWalk, kAnim = e.kWalk, e.kAnim
  local paint_partial, box_union = e.paint_partial, e.box_union
  local current_box, update_texts = e.current_box, e.update_texts
  local enemy_ai, index_of, cell_world = e.enemy_ai, e.index_of, e.cell_world
  local cache, kMini, ui, perf = e.cache, e.kMini, e.ui, e.perf
  local kProbe, kFastMode, view = e.kProbe, e.kFastMode, e.view
  local in_view = e.in_view
  local set_dir, reset_hint = e.set_dir, e.reset_hint
  -- **A character the window does not see paints nothing**: its box asks for no paint at all.
  local function paints(box) return in_view == nil or in_view(box) end

  combat.queue = {}
  combat.active = nil
  combat.enqueue = function(task) combat.queue[#combat.queue + 1] = task end
  combat.run_fn = function(fn) combat.enqueue({ fn = fn }) end
  combat.clean_task = function(done) combat.enqueue({ clean = true, done = done }) end
  -- **A strike is one lunge and one answer**: attacker and defender on the same paint, then both settle.
  -- `att` and `def` are enemies; nil is the knight; `old` is the box shown before the strike.
  combat.strike = function(att, def, dead, done, old)
    combat.enqueue({ strike = true, att = att, def = def, dead = dead, done = done, old = old })
  end
  combat.actor_box = function(actor)
    if actor == nil then return current_box() end
    return combat.enemy_box(actor)
  end
  combat.actor_pose = function(actor, action, frame)
    if actor == nil then
      walk.action, walk.frame = action, frame
    else
      actor.action, actor.anim_frame = action, frame
    end
  end
  combat.strike_set = function(task, step)
    if step == 1 then
      combat.actor_pose(task.att, 'attack', 2)
      combat.actor_pose(task.def, task.dead and 'death' or 'hit', 0)
    else
      combat.actor_pose(task.att, 'idle', 0)
      combat.actor_pose(task.def, task.dead and 'death' or 'idle', task.dead and 2 or 0)
    end
  end
  combat.anim_box = function(task)
    if task.strike then return box_union(combat.actor_box(task.att), combat.actor_box(task.def)) end
    return task.area
  end
  combat.anim_finish = function(task)
    if task.strike then
      combat.active = nil
      if task.done ~= nil then task.done() end
      return
    end
    for i = 1, #task.members do
      local m = task.members[i]
      m.action, m.anim_frame = 'idle', 0
    end
    -- A stopped character paints idle, not its last frame.
    local box = task.area
    for i = 1, #task.members do box = box_union(box, combat.enemy_box(task.members[i])) end
    if task.prev ~= nil and paints(box) then
      paint_partial(task.prev, box, false)
      task.prev = box
    end
    combat.active = nil
    if task.done ~= nil then task.done() end
  end
  -- **Where a group of the turn is** (`t` 0..1).
  combat.place_group = function(task, t)
    for i = 1, #task.members do
      local m = task.members[i]
      m.draw_x = floor(m.from_x + (m.to_x - m.from_x) * t + 0.5)
      m.draw_y = floor(m.from_y + (m.to_y - m.from_y) * t + 0.5)
    end
  end
  -- **The walk cycle turns one frame at each paint**; `anim_finish` goes idle.
  combat.pose_group = function(task)
    for i = 1, #task.members do
      local m = task.members[i]
      m.walk_pose = ((m.walk_pose or 0) + 1) % 2
      m.action = 'walk'
      m.anim_frame = m.walk_pose
    end
  end
  combat.anim_start = function(task, now)
    task.index = 1
    if task.members ~= nil then
      combat.place_group(task, 0)
      task.prev = task.area
      task.paint = 0
      task.next_time = now + kWalk.step_ms // kWalk.paints
      combat.active = task
      return
    end
    local old_box = task.old or box_union(combat.actor_box(task.att), combat.actor_box(task.def))
    task.old = nil
    combat.strike_set(task, 1)
    local box = combat.anim_box(task)
    task.prev = box_union(old_box, box)
    if paints(task.prev) then paint_partial(old_box, box, false) end
    task.next_time = now + kAnim
    combat.active = task
  end
  combat.anim_step = function(task, now)
    if task.members ~= nil then
      task.paint = task.paint + 1
      if task.paint < kWalk.paints then
        combat.place_group(task, task.paint / kWalk.paints)
        combat.pose_group(task)
        if paints(task.area) then paint_partial(task.area, task.area, false) end
        task.next_time = now + kWalk.step_ms // kWalk.paints
        return
      end
      combat.place_group(task, 1)
      combat.anim_finish(task)
      return
    end
    task.index = 2
    combat.strike_set(task, 2)
    local box = combat.anim_box(task)
    if paints(box) then paint_partial(task.prev, box, false) end
    task.prev = box
    combat.anim_finish(task)
  end
  -- **A turn step**: the cell changes now, the group walks in one paint.
  combat.turn_move = function(moves, m, nr, nc)
    local old_box = combat.enemy_box(m)
    local old_idx = index_of(m.r, m.c)
    local old_x, old_y = m.draw_x, m.draw_y
    local to_x, to_y = cell_world(nr, nc)
    m.dir = enemy_ai.dir_to(m.r, m.c, nr, nc)
    m.from_x, m.from_y, m.to_x, m.to_y = m.draw_x, m.draw_y, to_x, to_y
    m.action = 'walk'
    m.anim_frame = m.walk_pose or 0
    m.draw_x, m.draw_y = to_x, to_y
    m.r, m.c = nr, nc
    combat.at[old_idx] = nil
    combat.at[index_of(m.r, m.c)] = m
    cache.minimap_mark()
    local box = old_box
    for f = 0, 1 do
      box = box_union(box, box_union(combat.pose_box(m, f, old_x, old_y),
                                     combat.pose_box(m, f, to_x, to_y)))
    end
    -- **Off the map window**: only the war map mark changed, and the pose goes back to idle.
    local mw, mh = view()
    if box == nil or box[1] + box[3] <= 0 or box[1] >= mw or box[2] + box[4] <= 0 or box[2] >= mh then
      m.action, m.anim_frame = 'idle', 0
      return
    end
    local g = moves[1]
    if g == nil then
      moves[1] = { area = box, members = { m } }
    else
      g.area = box_union(g.area, box)
      g.members[#g.members + 1] = m
    end
  end
  combat.walk_moves = function(moves)
    for i = 1, #moves do combat.enqueue(moves[i]) end
  end
  combat.start_clean = function()
    if combat.hp > 0 then update_texts() end
    local _, _, mini = view()
    if kMini.dirty and mini ~= nil then
      mini:invalidate()
      kMini.dirty = false
    end
    if cache.page_has_damage() then
      perf.call('present', ui.present, kFastMode)
      perf.clean_n = perf.clean_n + 1
      return true
    end
    return false
  end
  combat.queue_run = function(now)
    if combat.active ~= nil then
      if not ui.idle() then return end
      if combat.active.wait_ink then
        local done = combat.active.done
        combat.active = nil
        if done ~= nil then done() end
        return
      end
      if now < combat.active.next_time then return end
      combat.anim_step(combat.active, now)
      return
    end
    while #combat.queue > 0 do
      local task = combat.queue[1]
      if task.fn ~= nil then
        table.remove(combat.queue, 1)
        task.fn()
      elseif task.clean then
        if not ui.idle() then return end
        table.remove(combat.queue, 1)
        if combat.start_clean() then
          combat.active = { wait_ink = true, done = task.done }
        elseif task.done ~= nil then
          task.done()
        end
        if combat.active ~= nil then return end
      else
        if not ui.idle() then return end
        table.remove(combat.queue, 1)
        combat.anim_start(task, now)
        if combat.active ~= nil then return end
      end
    end
  end
  combat.update = function(now)
    combat.queue_run(now)
    combat.carry_tick()
  end

  -- **The storm carries the knight** (30/12/2026, the owner: *«Els pergamins poden fer coses. Transportar al jugador»*):
  -- the scroll starts the same walk of a tap to the nearest door or stair of the room, one step after another with
  -- the clock of the step shortened, and the room takes him when the last step lands on it. The first step is set up
  -- here as the entry sets up a tap; the steps after it are the entry's own. The walk of the knight takes its clock
  -- back as soon as the ride is over.
  local kCarryStepMs = 70
  combat.carrying = nil
  combat.carry_ms = nil
  local function carry_path(ctx, goal, start)
    local index_of, floor_at, cols, rows = ctx.index_of, ctx.floor_at, ctx.cols, ctx.rows
    if index_of == nil or floor_at == nil or cols == nil or rows == nil then return nil end
    local goal_idx = index_of(goal.r, goal.c)
    local prev, seen, queue, head = {}, { [start] = true }, { start }, 1
    local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
    while head <= #queue do
      local at = queue[head]
      head = head + 1
      if at == goal_idx then break end
      local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
      for i = 1, 4 do
        local nr, nc = r + dirs[i][1], c + dirs[i][2]
        if nr >= 1 and nr <= rows and nc >= 1 and nc <= cols then
          local n = index_of(nr, nc)
          if not seen[n] and floor_at[n] ~= nil and not (ctx.blocked ~= nil and ctx.blocked[n]) and
             not (ctx.protected_cells ~= nil and ctx.protected_cells[n]) and
             (n == goal_idx or ctx.portal_at == nil or ctx.portal_at[n] == nil) and
             (ctx.room_at == nil or ctx.room_at[n] == ctx.room_at[start]) then
            seen[n] = true
            prev[n] = at
            queue[#queue + 1] = n
          end
        end
      end
    end
    if prev[goal_idx] == nil then return nil end
    local cells, at = {}, goal_idx
    while at ~= nil and at ~= start do
      local r, c = (at - 1) // cols + 1, (at - 1) % cols + 1
      table.insert(cells, 1, { r = r, c = c })
      at = prev[at]
    end
    if #cells == 0 then return nil end
    return cells
  end
  combat.carry = function(ctx)
    if ctx == nil or walk.moving or ctx.portal_at == nil or ctx.index_of == nil then return false end
    local pr, pc = ctx.player_r, ctx.player_c
    if pr == nil or pc == nil then return false end
    local start = ctx.index_of(pr, pc)
    local here = ctx.room_at ~= nil and ctx.room_at[start] or nil
    local best, bestd = nil, nil
    for _, p in pairs(ctx.portal_at) do
      if p.foot_r ~= nil and p.foot_c ~= nil and not (p.foot_r == pr and p.foot_c == pc) then
        local fi = ctx.index_of(p.foot_r, p.foot_c)
        if ctx.room_at == nil or here == nil or ctx.room_at[fi] == here then
          local d = math.abs(p.foot_r - pr) + math.abs(p.foot_c - pc)
          if bestd == nil or d < bestd then best, bestd = { r = p.foot_r, c = p.foot_c }, d end
        end
      end
    end
    if best == nil then return false end
    local path = carry_path(ctx, best, start)
    if path == nil then return false end
    local to = path[1]
    walk.path, walk.index, walk.moving = path, 1, true
    -- **The first step faces the way of the ride** (30/12/2026): `setup_step` does it from the second one on.
    if set_dir ~= nil then
      if to.c == pc + 1 then set_dir('se')
      elseif to.c == pc - 1 then set_dir('nw')
      elseif to.r == pr + 1 then set_dir('sw')
      else set_dir('ne') end
    end
    if reset_hint ~= nil then reset_hint() end
    walk.from_x, walk.from_y = cell_world(pr, pc)
    walk.to_x, walk.to_y = cell_world(to.r, to.c)
    walk.step_start = sys.time_ms()
    walk.step_t0 = kProbe and walk.step_start or nil
    walk.step_p0 = perf.present_n
    walk.paint = 0
    walk.action = 'walk'
    walk.step_wide = true
    walk.shown_box = current_box()
    if combat.carrying == nil then
      combat.carrying = true
      combat.carry_ms = kWalk.step_ms
      kWalk.step_ms = kCarryStepMs
    end
    return true
  end
  combat.carry_tick = function()
    if combat.carrying and not walk.moving then
      combat.carrying = nil
      if combat.carry_ms ~= nil then kWalk.step_ms = combat.carry_ms end
      combat.carry_ms = nil
    end
  end
end

return M
