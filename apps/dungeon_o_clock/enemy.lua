-- The AI of the room: what the eyes reach, the step towards a target, the record of a character. The cast itself —
-- who is in the room and what each one does in the hour — is the script (script.lua).
local M = {}
local script = require('script')
local kNames = require('names')
-- **The view the bubbles and the marks of the turn are asked of**: the app installs it once (`install_view`).
local view = nil

function M.report(combat, probe)
  if not probe then return end
  console.print(string.format('[dungeon_o_clock] combat hp=%d enemies=%d hearts=%d mask=%d',
    combat.hp, #combat.enemies, #combat.pickups, combat.mask and 1 or 0))
  for i = 1, #combat.enemies do
    local e = combat.enemies[i]
    local friends, enemies = script.ensure_relations(e)
    local ft = script.relation_text(friends)
    local et = script.relation_text(enemies)
    if ft == '' then ft = '-' end
    if et == '' then et = '-' end
    if e.neutral then
      console.print(string.format(
        '[dungeon_o_clock] npc %s %d,%d dir=%s action=%s patrol=%d post=%d talk=%d friends=%s enemies=%s name=%s surname=%s',
        e.variant, e.r, e.c, e.dir, e.action, #(e.patrol or {}), e.sentry and 1 or 0,
        M.want_talk(e) and 1 or 0, ft, et, (e.name ~= nil and e.name ~= '') and e.name or '-',
        (e.surname ~= nil and e.surname ~= '') and e.surname or '-'))
    else
      console.print(string.format(
        '[dungeon_o_clock] enemy %s %d,%d hp=%d alive=%d patrol=%d alert=%d friends=%s enemies=%s slain=%d',
        e.variant, e.r, e.c, e.hp, e.alive and 1 or 0, #(e.patrol or {}), e.alerted and 1 or 0, ft, et,
        e.slain and 1 or 0))
    end
  end
end

-- **Whether the character is in the room at all**: one that is not -a sleeper, one that has left- is not drawn,
-- holds no cell, takes no turn and cannot be touched. The record keeps the flag, so a night in another room does
-- not bring it back.
function M.shown(e)
  return e.visible ~= false
end

function M.set_visible(ctx, e, shown)
  e.visible = shown and true or false
  local idx = ctx.index_of(e.r, e.c)
  if not e.visible then
    if ctx.at[idx] == e then ctx.at[idx] = nil end
    ctx.blocked[idx] = false
  elseif ctx.at[idx] == nil and not (ctx.player_r == e.r and ctx.player_c == e.c) then
    ctx.at[idx] = e
    ctx.blocked[idx] = true
  end
end

-- **Whether the person has something to say**: the bubble over his head, which the hour of the office turns on and
-- off (`script.hour`) and which the tap walks the knight to. **A person on his way says nothing** (26/12/2026, the
-- owner: *«els NPC que estiguin caminant no han de tenir la bombolla de text activada»*): the bubble waits for him to
-- arrive and for nothing left to walk, so the pause of the pace between two steps of a route is not a moment to talk
-- either, and a person that only wanders has no bubble at all. The mourning of a corpse stops him where he stands and
-- is worth its own sign even with the task of the hour still pending.
function M.want_talk(e)
  if e.want_talk ~= true or script.is_animal(e.variant) then return false end
  if e.action ~= nil and e.action ~= 'idle' then return false end
  if e.bubble_text == ':-(' then return true end
  return e.goal == nil and e.wander == nil and e.fleeing ~= true
end

function M.set_want_talk(e, on)
  e.want_talk = on and true or false
end

-- **The symbol inside the bubble**: a shopkeeper shows `$` so the trade is known without opening him, respect shows
-- `:-(`, and an ordinary talker leaves the `!` of the sprite.
function M.bubble_symbol(e)
  if e == nil or not M.want_talk(e) then return nil end
  if e.bubble_text ~= nil and e.bubble_text ~= '' then return e.bubble_text end
  -- **The three signs of a bubble**: `?` for the person who has a mission to offer, `$` for the trade that is known
  -- without opening him, and nothing at all, which is the `!` of the sprite of the bubble —a word and that is it—
  -- (26/12/2026, the owner: *«una altra bombolla de text per indicar els NPC que tenen una missió que oferir»*).
  if e.mission_offer == true then return '?' end
  if script.is_shopkeeper(e.variant) then return '$' end
  return nil
end

-- **The bubble is 84 px, 9 mm of the paper**, standing 90 px over the ground point of the character: its box is what
-- the sprite covers and what the finger has to hit. **The name of a person the knight knows takes the strip between
-- the head and the bubble** (26/12/2026, the owner: *«El nom surt massa abaix, ha de ser sobre el cap, just el nom li
-- tapa el cap»*): the bubble is lifted by the height of the name and its gap, so the two never share a pixel.
local kTalk = { w = 84, h = 84, up = 90 }
local kName = { h = 33, over_head = 4, head = 88 }

function M.name_shown(e)
  return e ~= nil and e.known == true and e.name ~= nil and e.name ~= ''
end

-- **How high the bubble stands** of the ground point of a person: its own 90 px, or 90 plus the strip of the name.
function M.talk_up(e)
  if M.name_shown(e) then return kTalk.up + kName.h + kName.over_head end
  return kTalk.up
end

function M.talk_box(e, cam_x, cam_y)
  local cx, cy = e.draw_x - cam_x, e.draw_y - cam_y
  return { cx - kTalk.w // 2, cy - M.talk_up(e) - kTalk.h, kTalk.w, kTalk.h }
end

local function signed(ctx, e)
  return M.want_talk(e) and M.shown(e) and ctx.room_at[ctx.index_of(e.r, e.c)] == ctx.view_room
end

-- **The person whose bubble covers a point of the view**, if there is one.
function M.talk_at(ctx, cam_x, cam_y, mx, my)
  for i = 1, #ctx.enemies do
    local e = ctx.enemies[i]
    if signed(ctx, e) then
      local b = M.talk_box(e, cam_x, cam_y)
      if mx >= b[1] and mx < b[1] + b[3] and my >= b[2] and my < b[2] + b[4] then return e end
    end
  end
end

-- **A bubble may carry a text or an icon in its centre**: `:-(` for respect, or nothing for the exclamation mark
-- already drawn in the sprite.
local function paint_bubble(canvas, sprite, b, text)
  sprite(canvas, b[1], b[2], 'npc_talk', b[3], b[4])
  if text == nil or text == '' then return end
  local x, y, w, h = b[1], b[2], b[3], b[4]
  local scale = (#text > 1) and 2 or 3
  local tw = (ui ~= nil and ui.text_width) and ui.text_width(text, scale) or (#text * 6 * scale)
  local th = (ui ~= nil and ui.line_height) and ui.line_height(scale) or (7 * scale)
  local bw = w - 2 * (w * 14 // 100)
  if bw < tw + 4 then bw = tw + 4 end
  local bx = x + (w - bw) // 2
  local by = y + h * 12 // 100
  local bh = math.max(th, h * 44 // 100)
  canvas:rect(bx, by, bw, bh, 15)
  canvas:text(x + (w - tw) // 2, by + (bh - th) // 2, text, scale, 0)
end

-- **A bubble the window does not see is not painted at all**: its mark is not cut, it is not asked for.
local function in_view(box)
  return view == nil or view.in_view == nil or view.in_view(box)
end

-- **The name of a person the knight already knows** (26/12/2026, the owner: *«quan t'acostis a un personatge que ja
-- coneixes apareixerà el nom sobre el seu cap»*): a strip of paper with the name at scale 3 —the secondary line of
-- the interface (docs/93)— **resting on the crown of the head**, the head being 88 px of the ground point, and the
-- bubble lifted above it (`talk_up`). It is read from two steps away and a name never heard is not written.
local kNameNear = 2

local function paint_name(canvas, e, cx, cy)
  -- **The whole name of the person** (26/12/2026): the first name and the surname of his house, when he has one.
  local name = kNames.full_name(e, nil)
  if name == nil or name == '' then return end
  local scale = 3
  local tw = (ui ~= nil and ui.text_width) and ui.text_width(name, scale) or (#name * 6 * scale)
  local w = tw + 8
  local x = cx - w // 2
  local y = cy - kName.head - kName.over_head - kName.h
  canvas:rect(x, y, w, kName.h, 15)
  canvas:text(x + 4, y, name, scale, 0)
end

local function near_player(ctx, e)
  if ctx.player_r == nil or ctx.player_c == nil then return false end
  return math.abs(e.r - ctx.player_r) + math.abs(e.c - ctx.player_c) <= kNameNear
end

-- **The bubbles of the room**, painted over everything so that no wall hides what a finger can tap.
function M.draw_talk(ctx, cam_x, cam_y, canvas, sprite)
  for i = 1, #ctx.enemies do
    local e = ctx.enemies[i]
    if M.name_shown(e) and e.alive and M.shown(e) and near_player(ctx, e) and
       ctx.room_at[ctx.index_of(e.r, e.c)] == ctx.view_room then
      local cx, cy = e.draw_x - cam_x, e.draw_y - cam_y
      local box = { cx - 60, cy - kName.head - kName.over_head - kName.h, 120, kName.h }
      if in_view(box) then paint_name(canvas, e, cx, cy) end
    end
    if signed(ctx, e) then
      local box = M.talk_box(e, cam_x, cam_y)
      if in_view(box) then paint_bubble(canvas, sprite, box, M.bubble_symbol(e)) end
    end
  end
end

-- **One enemy of a level record**, written and read in one place: the five fields the record always had and a
-- sixth with the flag, which a record written before it does not carry and reads as visible, a seventh with
-- the sign of having something to say, two with the relations and a tenth with the kill of the knight.
-- **The name of the person rides at the end of the record** (eleventh field): the record of a person without a name
-- keeps the fields it always had, and the commas are filled so the name is always the eleventh.
local function pack_name(e, text)
  if e.name == nil or e.name == '' then return text end
  local commas = 0
  for _ in text:gmatch(',') do commas = commas + 1 end
  -- Nine commas are ten fields and the name takes the eleventh: the record of a person without one keeps the ten. **And the
  -- surname of his house is the twelfth** (26/12/2026): a record of before has no twelfth field and reads as a person of the
  -- name alone.
  while commas < 9 do
    text = text .. ','
    commas = commas + 1
  end
  local out = text .. ',' .. e.name
  if e.surname ~= nil and e.surname ~= '' then out = out .. ',' .. e.surname end
  return out
end

function M.pack(e)
  local variant = script.canonical_variant(e.variant)
  local base = string.format('%s,%d,%d,%d,%s,%d,%d', variant, e.r, e.c, e.hp,
                             e.alive and '1' or '0', M.shown(e) and 1 or 0, e.want_talk == true and 1 or 0)
  local friends, enemies = script.ensure_relations(e)
  local killed = e.slain and '1' or ''
  local out
  if #friends == 0 and #enemies == 0 then
    if killed == '' then out = pack_name(e, base)
    else out = pack_name(e, base .. ',,,' .. killed) end
  else
    local rel = script.relation_text(friends) .. ',' .. script.relation_text(enemies)
    if killed == '' then out = pack_name(e, base .. ',' .. rel)
    else out = pack_name(e, base .. ',' .. rel .. ',' .. killed) end
  end
  if e.sentry == true then
    local commas = 0
    for _ in out:gmatch(',') do commas = commas + 1 end
    while commas < 11 do out = out .. ','; commas = commas + 1 end
    out = out .. ',1'
  end
  return out
end

function M.record(e)
  local friends, enemies = script.ensure_relations(e)
  return { variant = script.canonical_variant(e.variant), r = e.r, c = e.c, hp = e.hp, alive = e.alive,
           visible = M.shown(e), want_talk = e.want_talk == true, friends = friends, enemies = enemies,
           slain = e.slain == true, name = e.name, surname = e.surname, sentry = e.sentry == true }
end

function M.unpack(item, into)
  local parts = {}
  for field in (item .. ','):gmatch('([^,]*),') do parts[#parts + 1] = field end
  if #parts < 5 then return end
  local r, c, hp = tonumber(parts[2]), tonumber(parts[3]), tonumber(parts[4])
  if r == nil or c == nil or hp == nil then return end
  local variant = script.canonical_variant(parts[1])
  local friends, enemies = {}, {}
  if parts[8] ~= nil and (parts[8] ~= '' or (parts[9] or '') ~= '') then
    friends = script.relation_list(parts[8])
    enemies = script.relation_list(parts[9] or '')
  else
    friends, enemies = script.default_relations({ variant = variant })
  end
  into[#into + 1] = { variant = variant, r = r, c = c, hp = hp, alive = parts[5] == '1',
                      visible = parts[6] ~= '0', want_talk = parts[7] == '1',
                      friends = friends, enemies = enemies, slain = parts[10] == '1',
                      name = (parts[11] ~= nil and parts[11] ~= '') and parts[11] or nil,
                      surname = (parts[12] ~= nil and parts[12] ~= '') and parts[12] or nil,
                      sentry = parts[13] == '1' }
end

function M.npc_step(ctx, e)
  return script.step(ctx, e, M.step_toward)
end

function M.dir_to(r0, c0, r1, c1)
  local dr, dc = r1 - r0, c1 - c0
  if dc == 1 then return 'se' elseif dc == -1 then return 'nw' elseif dr == 1 then return 'sw' else return 'ne' end
end

-- **What the eyes reach**: the whole room, with a clear line between the two, and nothing through a wall.
function M.sees(ctx, e, pr, pc)
  local index_of, room_at, floor_at, blocked = ctx.index_of, ctx.room_at, ctx.floor_at, ctx.blocked
  local er, ec = e.r, e.c
  local proom = room_at[index_of(er, ec)]
  if proom == nil or room_at[index_of(pr, pc)] ~= proom then return false end
  local dr, dc = pr - er, pc - ec
  local adr, adc = math.abs(dr), math.abs(dc)
  if adr + adc <= 1 then return true end
  local steps = math.max(adr, adc)
  for i = 1, steps - 1 do
    local r = math.floor(er + dr * i / steps + 0.5)
    local c = math.floor(ec + dc * i / steps + 0.5)
    local ci = index_of(r, c)
    if floor_at[ci] == nil or blocked[ci] or room_at[ci] ~= proom then return false end
  end
  return true
end

-- **The nearest enemy of the list that the eyes reach**: the player or another character (a monster sees the
-- townsfolk, a guard sees monsters, a dog sees cats).
function M.target(ctx, e, player_r, player_c)
  local best, bestd = nil, nil
  local function consider(r, c, obj)
    if not M.sees(ctx, e, r, c) then return end
    local d = math.abs(r - e.r) + math.abs(c - e.c)
    if bestd == nil or d < bestd then best, bestd = obj, d end
  end
  if script.is_enemy(e, script.PLAYER) then
    consider(player_r, player_c, { player = true, r = player_r, c = player_c })
  end
  for i = 1, #ctx.enemies do
    local o = ctx.enemies[i]
    if o ~= e and o.alive and M.shown(o) and script.is_enemy(e, o) then
      consider(o.r, o.c, o)
    end
  end
  -- **The respect of the knight's nearness does not keep a guard from a monster**: he goes for what he sees, and it
  -- is only the knight himself he holds back from.
  local monster = best ~= nil and best.variant ~= nil and script.is_monster_npc(best.variant)
  if not monster and script.pauses_for_respect(ctx, e, player_r, player_c) then return nil end
  return best
end

function M.auto_target(ctx)
  local pr, pc = ctx.player_r, ctx.player_c
  local here = ctx.room_at[ctx.index_of(pr, pc)]
  for i = 1, #ctx.enemies do
    local e = ctx.enemies[i]
    if e.alive and (script.is_enemy(e, script.PLAYER) or script.is_enemy(script.PLAYER, e)) and M.shown(e) then
      local dr, dc = e.r - pr, e.c - pc
      if math.abs(dr) + math.abs(dc) == 1 and ctx.room_at[ctx.index_of(e.r, e.c)] == here then
        return e
      end
    end
  end
  return nil
end

-- **The turn of the room while the knight is still**: the same pace as one of his steps, so a
-- monster that sees him closes in and the task of the hour advances without a tap.
local kIdleTurnMs = 900

function M.auto_action(combat, ctx, now, moving, idle)
  if combat.busy or moving or combat.hp <= 0 then
    combat.idle_at = nil
    return
  end
  local e = M.auto_target(ctx)
  if e ~= nil then
    combat.attack_enemy(e)
    return
  end
  if not idle then
    combat.idle_at = nil
    return
  end
  if combat.idle_at == nil then
    combat.idle_at = now + kIdleTurnMs
  elseif now >= combat.idle_at then
    combat.idle_at = nil
    combat.enemy_turn()
  end
end

local function is_light(name)
  if type(name) ~= 'string' then return false end
  return name:find('torch', 1, true) ~= nil or name:find('lantern', 1, true) ~= nil or
    name:find('sconce', 1, true) ~= nil or name:find('fireplace', 1, true) ~= nil or
    name:find('brazier', 1, true) ~= nil or name:find('candelabra', 1, true) ~= nil
end

local function lit_map(ctx)
  if ctx.lit_map ~= nil then return ctx.lit_map end
  local lit = {}
  if ctx.cols ~= nil and ctx.rows ~= nil and (ctx.cell_obj ~= nil or ctx.cell_wallprop ~= nil) then
    for r = 1, ctx.rows do
      for c = 1, ctx.cols do
        local idx = ctx.index_of(r, c)
        if ctx.floor_at[idx] ~= nil and
           (is_light(ctx.cell_obj and ctx.cell_obj[idx]) or
            is_light(ctx.cell_wallprop and ctx.cell_wallprop[idx])) then
          local room = ctx.room_at[idx]
          for dr = -2, 2 do
            for dc = -2, 2 do
              if math.abs(dr) + math.abs(dc) <= 2 then
                local nr, nc = r + dr, c + dc
                if nr >= 1 and nr <= ctx.rows and nc >= 1 and nc <= ctx.cols then
                  local ni = ctx.index_of(nr, nc)
                  if ctx.room_at[ni] == room then lit[ni] = true end
                end
              end
            end
          end
        end
      end
    end
  end
  ctx.lit_map = lit
  return lit
end

local function danger_map(ctx)
  if ctx.danger_map ~= nil then return ctx.danger_map end
  local danger = {}
  if ctx.cols ~= nil and ctx.rows ~= nil and ctx.enemies ~= nil then
    for i = 1, #ctx.enemies do
      local o = ctx.enemies[i]
      if o.alive and M.shown(o) and script.is_monster_npc(o.variant) then
        for dr = -2, 2 do
          for dc = -2, 2 do
            if math.abs(dr) + math.abs(dc) <= 2 then
              local nr, nc = o.r + dr, o.c + dc
              if nr >= 1 and nr <= ctx.rows and nc >= 1 and nc <= ctx.cols then
                danger[ctx.index_of(nr, nc)] = true
              end
            end
          end
        end
      end
    end
  end
  ctx.danger_map = danger
  return danger
end

local function path_cell(ctx, idx)
  local name = ctx.floor_at and ctx.floor_at[idx]
  return type(name) == 'string' and name:find('path_', 1, true) ~= nil
end

local function walk_cost(ctx, idx, lit, danger)
  local on_path = path_cell(ctx, idx)
  local bright = lit[idx] == true
  local cost
  if on_path then
    cost = bright and 1 or 2
  elseif script.is_day(ctx.hour) then
    cost = bright and 3 or 5
  else
    cost = bright and 4 or 8
  end
  if danger[idx] then cost = cost + 20 end
  return cost
end

function M.step_toward(ctx, e, tr, tc)
  -- **The frozen probe leaves the dog where the record put it**: he does not run after the cat of the room while the
  -- probe reads it, so a case that has to stand the knight beside him finds him there. The people, the sheep and the
  -- monsters still walk: a turn of the room is what a case of the cost of a step measures.
  if M.frozen and script.canonical_variant(e.variant) == 'npc_dog' then return nil end
  local index_of, is_floor, cols = ctx.index_of, ctx.is_floor, ctx.cols
  local room_at, blocked, protected_cells, at = ctx.room_at, ctx.blocked, ctx.protected_cells, ctx.at
  local protected_pass = ctx.protected_pass == true and not e.neutral
  local portal_at = ctx.portal_at
  local start, target = index_of(e.r, e.c), index_of(tr, tc)
  local parent, seen, queue = {}, { [start] = true }, { start }
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  local room = room_at[start]
  if (e.neutral or script.is_npc(e.variant)) and not script.is_monster_npc(e.variant) then
    local lit, danger = lit_map(ctx), danger_map(ctx)
    local dist, done, open, inopen = { [start] = 0 }, {}, { start }, { [start] = true }
    while #open > 0 do
      local bi = 1
      for i = 2, #open do if dist[open[i]] < dist[open[bi]] then bi = i end end
      local here = table.remove(open, bi)
      inopen[here] = nil
      if not done[here] then
        done[here] = true
        if here == target then break end
        local r, c = (here - 1) // cols + 1, (here - 1) % cols + 1
        for i = 1, 4 do
          local d = dirs[i]
          local nr, nc = r + d[1], c + d[2]
          if is_floor(nr, nc) then
            local n = index_of(nr, nc)
            if not done[n] and not blocked[n] and room_at[n] == room and
               (n == target or portal_at == nil or portal_at[n] == nil) and (n == target or at[n] == nil) and
               (n == target or protected_pass or not protected_cells[n] or path_cell(ctx, n)) then
              local nd = dist[here] + walk_cost(ctx, n, lit, danger)
              if dist[n] == nil or nd < dist[n] then
                dist[n], parent[n] = nd, here
                if not inopen[n] then inopen[n] = true; open[#open + 1] = n end
              end
            end
          end
        end
      end
    end
    if dist[target] == nil then return nil end
    local here = target
    while parent[here] ~= nil and parent[here] ~= start do here = parent[here] end
    if parent[here] ~= start then return nil end
    return (here - 1) // cols + 1, (here - 1) % cols + 1
  end
  local head = 1
  local dirs = { { -1, 0 }, { 1, 0 }, { 0, -1 }, { 0, 1 } }
  -- **The flock does not march in step**: a sheep searches the four sides of its walk from another corner each step,
  -- so two of them seeking the same cell take lines of the same length that are not the same line.
  local off = 0
  if e.variant == 'npc_sheep' then off = ((e.rng or (e.r * 7 + e.c * 13)) // 65536) % 4 end
  while head <= #queue do
    local here = queue[head]
    head = head + 1
    if here == target then break end
    local r, c = (here - 1) // cols + 1, (here - 1) % cols + 1
    for i = 1, 4 do
      local d = dirs[((i - 1 + off) % 4) + 1]
      local nr, nc = r + d[1], c + d[2]
      if is_floor(nr, nc) then
        local n = index_of(nr, nc)
        if not seen[n] and not blocked[n] and room_at[n] == room and
           (n == target or portal_at == nil or portal_at[n] == nil) and (n == target or at[n] == nil) and
           (n == target or protected_pass or not protected_cells[n]) then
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
  if parent[here] ~= start then return nil end
  return (here - 1) // cols + 1, (here - 1) % cols + 1
end

function M.install_view(handlers)
  view = handlers
end

local function shown_here(e)
  return M.shown(e) and view.room_at()[view.index_of(e.r, e.c)] == view.view_room()
end

function M.view_marks()
  local marks = {}
  local enemies = view.enemies()
  local cx, cy = view.cam_x(), view.cam_y()
  for i = 1, #enemies do
    local e = enemies[i]
    if shown_here(e) then
      local sprite = view.sprite_box(e)
      if in_view(sprite) then
        local want = M.want_talk(e)
        marks[i] = { sprite = sprite, bubble = want and M.talk_box(e, cx, cy) or nil,
                     want = want, text = e.bubble_text }
      end
    end
  end
  return marks
end

local function box_differs(a, b)
  if a == nil or b == nil then return a ~= b end
  return a[1] ~= b[1] or a[2] ~= b[2] or a[3] ~= b[3] or a[4] ~= b[4]
end

function M.box_between(before, after)
  local box = nil
  for i = 1, #view.enemies() do
    local a, b = before[i], after[i]
    if (a == nil) ~= (b == nil) then
      if a ~= nil then box = view.box_union(box, view.box_union(a.sprite, a.bubble)) end
      if b ~= nil then box = view.box_union(box, view.box_union(b.sprite, b.bubble)) end
    elseif a ~= nil then
      if box_differs(a.sprite, b.sprite) then
        box = view.box_union(box, a.sprite)
        box = view.box_union(box, b.sprite)
      end
      if a.want ~= b.want or a.text ~= b.text or box_differs(a.bubble, b.bubble) then
        box = view.box_union(box, a.bubble)
        box = view.box_union(box, b.bubble)
      end
    end
  end
  return box
end

function M.bubble_box(obj)
  if obj == nil or obj.r == nil or obj.c == nil then return nil end
  if view.room_at()[view.index_of(obj.r, obj.c)] ~= view.view_room() then return nil end
  if obj.variant == nil or not M.shown(obj) or not M.want_talk(obj) then return nil end
  local box = M.talk_box(obj, view.cam_x(), view.cam_y())
  if not in_view(box) then return nil end
  return box
end

function M.repaint_bubble(obj, old_box)
  local box = view.box_union(old_box, M.bubble_box(obj))
  if box ~= nil then view.mark_partial(box) end
  return true
end

function M.respect_marks(now)
  local before, box = nil, nil
  local enemies = view.enemies()
  for i = 1, #enemies do
    local e = enemies[i]
    if e.respect_dirty then box = view.box_union(box, M.bubble_box(e)) end
    if before == nil and e.respect_until ~= nil and
       (not e.alive or (now ~= nil and now >= e.respect_until) or
        (e.bubble_text == ':-(' and e.want_talk ~= true)) then
      before = M.view_marks()
    end
  end
  return before, box
end

function M.respect_box(before, box)
  if before ~= nil then box = view.box_union(box, M.box_between(before, M.view_marks())) end
  return box
end

return M
