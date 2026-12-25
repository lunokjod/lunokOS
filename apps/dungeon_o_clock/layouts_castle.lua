-- The castle's own rooms: the treasury, the king's hall, the dining hall, the royal chapel and the royal chamber.
-- They use nothing of `layouts_extra` but the shape of the room the generator hands every layout (`E`), and they
-- live in a file of their own so the file of the other layouts stays under the ceiling of one module (98 304 B).
local M = {}
local kTrestleLift = 49 -- top surface of the plain feast trestle
local kSmallTableLift = 30 -- top surface of the 56 px bedside table

-- **A piece the layout hangs on a wall itself**: the shape goes straight onto the wall of a cell, or onto the first
-- cell of the span that still takes it, so a door landing is never covered and the piece moves along its wall.
local function wall_shape(E, edge, r, c, name)
  if not E.wall_ok(edge, r, c) then return false end
  local idx = E.index_of(r, c)
  if edge == 'ne' then E.cell_wall_ne[idx] = name else E.cell_wall_nw[idx] = name end
  return true
end

local function wall_near(E, edge, r, c, dr, dc, name, span)
  for k = 0, span or 3 do
    if wall_shape(E, edge, r + dr * k, c + dc * k, name) then return true end
  end
  return false
end

local function layout_castle_treasury(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local table_surface = { 'castle_table_crown', 'castle_table_jewel_box_nw_se', 'coins', 'castle_table_goblet', 'castle_table_silver_plate' }
  local table_cell = E.place_any(E.row_order(y0, E.cx), 'table',
    table_surface, E.surface_lift)
  if table_cell ~= nil then
    local r, c = table_cell.r, table_cell.c
    E.place_any({ { r = r + 1, c = c - 2 }, { r = r + 1, c = c + 2 } }, 'armor_stand')
    E.place_any({ { r = r + 1, c = c + 2 }, { r = r + 1, c = c - 2 } }, 'armor_stand')
  end
  E.fill_side('top', { 'castle_display_cabinet_facing_sw', 'castle_chest_of_drawers_facing_sw',
                       'castle_armoire_facing_sw' }, 2, 1, 4)
  E.fill_side('left', { 'castle_display_cabinet_facing_se', 'castle_chest_of_drawers_facing_se',
                        'castle_sideboard_facing_se' }, 2, 1, 4)
  E.fill_side('bottom', { 'chest' }, 2, 1, 4)
  E.fill_side('right', { 'chest' }, 2, 2, 3)
  E.place_any(E.near(y0, E.cx - 2), 'castle_statue_lion_facing_se')
  E.place_any(E.near(y0, E.cx + 2), 'castle_statue_lion_facing_sw')
  E.place(y1 - 1, E.cx - 2, 'brazier')
  E.place(y1 - 1, E.cx + 2, 'brazier')
  local clutter = { 'coins', 'castle_table_jewel_box_nw_se' }
  local placed = 0
  for _, cell in ipairs(E.near(E.cy, E.cx)) do
    if placed >= 3 then break end
    if E.place(cell.r, cell.c, clutter[(placed % #clutter) + 1]) then
      placed = placed + 1
    end
  end
  E.rug(E.cy, E.cx, 'rug_carpet')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'shield', 'weapon_rack' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'shield', 'weapon_rack' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', 'shield_ne', ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'shield_nw', nw_hang, nw_light, 5, 2)
end

-- **The king's hall**: the audience room of the castle, with the whole court around it. The throne stands on the top
-- wall over a carpeted dais with the great tapestry behind it and a curtain hung on each side of it; the king and
-- the queen stand at the head of the colonnade, two lines of columns and lamps run down both sides of the aisle,
-- lions, saints and busts stand along the walls with the royal coffin, chests, crates and a rock of the keep in
-- the side bays, and the two knight statues of the household guard the front corners; fireplaces, banners,
-- tapestries, shields and torches dress what is left of both walls. The audience — the merchant before the throne
-- with the knights of his formation behind him — and the sentry beside every door, with his back to the door and
-- facing into the hall, are marked in the areas the script posts them on.
local function layout_kings_hall(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local aisle = E.cx
  local throne = E.place_any(E.row_order(y0, aisle), 'throne')
  if throne ~= nil then aisle = throne.c end
  local dais, runner = 'rug_carpet', 'rug_runner'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name == 'rug_runner' then runner = name end
      if name == 'rug_carpet' or name == 'rug_checker' then dais = name end
    end
  end
  for r = y0, y0 + 2 do
    for c = aisle - 1, aisle + 1 do E.rug(r, c, dais) end
  end
  for r = y0 + 3, y1 - 1 do E.rug(r, aisle, runner) end
  -- **The colonnade**: a column on each side of the aisle every two cells from the dais to the front wall, with a
  -- candelabra or a brazier between them. The bay beside the dais starts one row lower when it is narrow, so the
  -- statues of the throne leave it open to walk round.
  local off = 4
  if aisle - off < x0 + 1 or aisle + off > x1 - 1 then off = 3 end
  if aisle - off < x0 + 1 or aisle + off > x1 - 1 then off = 2 end
  local lc = (aisle - off >= x0 + 1) and (aisle - off) or nil
  local rc = (aisle + off <= x1 - 1) and (aisle + off) or nil
  local function colonnade(c, r0, phase)
    if c == nil then return end
    local n = 0
    for r = r0, y1 - 2, 2 do
      E.place(r, c, 'column')
      n = n + 1
      E.place(r + 1, c, ((n + phase) % 2 == 0) and 'candelabra' or 'brazier')
    end
  end
  colonnade(lc, ((aisle - x0) < 5) and (y0 + 4) or (y0 + 3), 1)
  colonnade(rc, y0 + 3, 0)
  -- **The throne's wall**: the great tapestry behind the throne and a curtain hung on each side of it.
  E.wall_put('ne', y0, aisle, 'tapestry_ne')
  -- **A door is the only arch**: an `arch_ne`/`arch_nw` on a bay without a portal reads as a way out that is not
  -- there (the owner: «cap porta al final de la sala sense sortida!»), so only the doors the plan opens are arches.
  wall_near(E, 'ne', y0, aisle - 1, 0, -1, 'curtain_ne')
  wall_near(E, 'ne', y0, aisle + 1, 0, 1, 'curtain_ne')
  -- **The walls**: a fireplace on each wall, then every bay still free dressed with a banner, a tapestry or a
  -- shield and a torch, a sconce or a lantern between them.
  E.wall_put('ne', y0, x1 - 3, 'fireplace_ne')
  E.wall_put('nw', y0 + 4, x0, 'fireplace_nw')
  E.wall_put('nw', y1 - 3, x0, 'fireplace_nw')
  local function dress(edge, hangs, lights)
    local hi, li = 0, 0
    local slots = E.wall_slots(edge)
    for i = 1, #slots do
      local s = slots[i]
      if E.wall_ok(edge, s.r, s.c) then
        if (hi + li) % 2 == 0 then
          E.wall_put(edge, s.r, s.c, hangs[(hi % #hangs) + 1])
          hi = hi + 1
        else
          E.wall_put(edge, s.r, s.c, lights[(li % #lights) + 1])
          li = li + 1
        end
      end
    end
  end
  dress('ne', { 'banner_ne', 'tapestry_ne', 'banner_ne', 'shield_ne' }, { 'torch_ne', 'sconce_ne', 'lantern_ne' })
  dress('nw', { 'banner_nw', 'tapestry_nw', 'banner_nw', 'shield_nw' }, { 'torch_nw', 'sconce_nw', 'lantern_nw' })
  -- **The guardians of the throne**: a candelabra at each corner of the dais, the king and the queen at its head
  -- and a lion on each side of it; a cell the room leaves blocked (a door or a staircase landing) moves the piece
  -- to the nearest free one of its side.
  local function by_near(cells, tr, tc)
    for i = 1, #cells do
      cells[i].d = math.abs(cells[i].r - tr) + math.abs(cells[i].c - tc)
    end
    table.sort(cells, function(a, b) return a.d < b.d end)
    return cells
  end
  local function side_from(sign, r0, r1, span, tr, tc)
    local out = {}
    for r = r0, r1 do
      for c = x0 + 1, x1 - 1 do
        local d = (c - aisle) * sign
        if d >= 2 and d <= span then out[#out + 1] = { r = r, c = c } end
      end
    end
    return by_near(out, tr, tc)
  end
  E.place_any(side_from(-1, y0, y0 + 2, 4, y0, aisle - 2), 'candelabra')
  E.place_any(side_from(1, y0, y0 + 2, 4, y0, aisle + 2), 'candelabra')
  E.place_any(side_from(-1, y0 + 1, y0 + 2, 4, y0 + 1, aisle - 2), 'castle_statue_king_facing_se')
  if E.place_any(side_from(1, y0 + 1, y0 + 2, 4, y0 + 1, aisle + 2), 'castle_statue_queen_facing_sw') == nil then
    local rr = (rc ~= nil) and (rc + 1) or (aisle + 3)
    E.place_any(side_from(1, y0 + 3, y0 + 4, 4, y0 + 3, rr), 'castle_statue_queen_facing_sw')
  end
  E.place_any(side_from(-1, y0, y0 + 2, 4, y0 + 2, aisle - 2), 'castle_statue_lion_facing_se')
  E.place_any(side_from(1, y0, y0 + 2, 4, y0 + 2, aisle + 2), 'castle_statue_lion_facing_sw')
  -- **The furnishings of the hall**: a lion of the palace, a royal coffin, a chest, a rock of the keep and the
  -- crates of the court down the middle of every side bay wide enough for them, with a pair of crates at its head.
  local function side_bay(c0, c1, lion)
    if c1 - c0 < 2 then return end
    local tc = (c0 + c1) // 2
    local kit = { lion, 'coffin_closed_ne_sw', 'chest', 'cliff', 'crate', 'crate' }
    local k = 0
    for r = y0 + 4, y1 - 2, 2 do
      -- A piece the room refuses (the lion of the bay is not against a solid wall) moves on to the next one.
      for i = 1, #kit do
        if E.place(r, tc, kit[((k + i - 1) % #kit) + 1]) then k = k + i; break end
      end
    end
    E.place_any({ { r = y0 + 3, c = tc - 1 }, { r = y0 + 3, c = tc + 1 }, { r = y0 + 4, c = tc - 1 },
                  { r = y0 + 4, c = tc + 1 } }, 'crate')
  end
  if lc ~= nil then side_bay(x0, lc - 1, 'castle_statue_lion_facing_se') end
  if rc ~= nil then side_bay(rc + 1, x1 - 1, 'castle_statue_lion_facing_sw') end
  -- **The statues along the walls and the front corners**: a saint and a bust against a wall whose bay leaves
  -- room to walk beside them, and the two knight statues of the household at the corners of the front wall.
  local mid = (y0 + y1) // 2
  local left_bay = (lc ~= nil) and (lc - x0) or (aisle - x0 - 2)
  local right_bay = (rc ~= nil) and (x1 - rc) or (x1 - aisle - 2)
  if left_bay >= 3 then
    E.place_any({ { r = mid - 2, c = x0 }, { r = mid + 2, c = x0 }, { r = mid - 1, c = x0 }, { r = mid + 1, c = x0 },
                  { r = mid - 3, c = x0 }, { r = mid + 3, c = x0 } }, 'castle_statue_saint_facing_se')
    E.place_any({ { r = mid + 3, c = x0 }, { r = mid - 3, c = x0 }, { r = mid + 4, c = x0 },
                  { r = mid - 4, c = x0 } }, 'castle_statue_bust_facing_sw')
  end
  if right_bay >= 3 then
    E.place_any({ { r = mid - 2, c = x1 - 1 }, { r = mid + 2, c = x1 - 1 }, { r = mid - 1, c = x1 - 1 },
                  { r = mid + 1, c = x1 - 1 } }, 'castle_statue_saint_facing_sw')
    E.place_any({ { r = mid + 4, c = x1 - 1 }, { r = mid - 4, c = x1 - 1 }, { r = mid + 3, c = x1 - 1 },
                  { r = mid - 3, c = x1 - 1 } }, 'castle_statue_lion_facing_sw')
  end
  E.place_any({ { r = y1 - 1, c = x0 + 1 }, { r = y1 - 1, c = x0 + 2 }, { r = y1 - 2, c = x0 + 1 },
                { r = y1 - 1, c = x0 + 3 }, { r = y1 - 2, c = x0 + 2 }, { r = y1 - 3, c = x0 + 1 } },
              'castle_statue_knight_facing_se')
  E.place_any({ { r = y1 - 1, c = x1 - 1 }, { r = y1 - 1, c = x1 - 2 }, { r = y1 - 2, c = x1 - 1 },
                { r = y1 - 1, c = x1 - 3 }, { r = y1 - 2, c = x1 - 2 }, { r = y1 - 3, c = x1 - 1 } },
              'castle_statue_knight_facing_sw')
  -- **A soldier on each side of every door**, with his back to the door and facing into the hall, so the knight
  -- walks in behind them; a post the hall cannot give (the way round it would close) moves one cell further along
  -- the wall.
  local guards = {}
  local inward = { top = 'sw', bottom = 'ne', left = 'se', right = 'nw' }
  local function post_ok(idx)
    if E.floor_at[idx] == nil or E.blocked[idx] or E.protected_cells[idx] then return false end
    local old = E.blocked[idx]
    E.blocked[idx] = true
    local ok = (E.path_exists == nil) or E.path_exists()
    E.blocked[idx] = old
    return ok
  end
  for _, p in ipairs(E.portals or {}) do
    if p.kind == 'door' and p.foot_r ~= nil then
      local dr, dc = 1, 0
      if p.side == 'top' or p.side == 'bottom' then dr, dc = 0, 1 end
      for _, sign in ipairs({ -1, 1 }) do
        for d = 1, 3 do
          local r, c = p.foot_r + dr * sign * d, p.foot_c + dc * sign * d
          if E.inside(r, c) and post_ok(E.index_of(r, c)) then
            guards[#guards + 1] = { r = r, c = c, dr = p.foot_r - r, dc = p.foot_c - c,
                                    dir = inward[p.side] or 'sw' }
            break
          end
        end
      end
    end
  end
  if E.areas ~= nil then E.areas.guards = guards end
  -- **The audience**: a merchant stands on the dais before the throne and a dense block of the king's knights
  -- stands in formation behind him, all of them looking at the throne.
  local court = {}
  local function court_post(kind, r, c, dir)
    if not E.inside(r, c) then return end
    local idx = E.index_of(r, c)
    if E.floor_at[idx] == nil or E.blocked[idx] or E.protected_cells[idx] then return end
    if E.cell_obj[idx] ~= nil or E.portal_at[idx] ~= nil then return end
    court[#court + 1] = { kind = kind, r = r, c = c, dir = dir }
  end
  court_post('merchant', y0 + 2, aisle, 'ne')
  for r = y0 + 3, y0 + 4 do
    for c = aisle - 1, aisle + 1 do court_post('castle_knight', r, c, 'ne') end
  end
  if E.areas ~= nil then E.areas.court = court end
end

-- **The dining hall**: the feast of the castle, the room the court sits down in. The lord's high table stands on the
-- top wall over a carpeted band with the great fireplace behind it, a chair on every seat along its front and a
-- goblet, a candelabra or a silver plate on every cell with the roast in the middle; the heraldic runner of the
-- aisle leads from the front wall up to it, and the long trestles of the household stand in rows either side of the
-- runner, set with roast, bread, cheese, fruit and candelabra with a bench on each side. Sideboards, display
-- cabinets and shelves serve along the top and the left wall, the wine tun, the barrels, the crates and the firewood
-- stand on the right and at the foot, braziers and candelabra mark the ends of the high table, and tapestries,
-- banners, shields, curtains, torches, sconces and lanterns dress both walls. The aisle and the box of the tables
-- are marked in `E.areas` for the script.
local function layout_dining_hall(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local aisle = E.cx
  local runner, carpet = 'rug_runner', 'rug_carpet'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name == 'rug_runner' then runner = name end
      if name == 'rug_carpet' then carpet = name end
    end
  end
  -- **The high table**: three to five cells on the top wall, the roast at its middle and the carpet under it.
  local half = 2
  if aisle - half < x0 then half = aisle - x0 end
  if aisle + half > x1 then half = x1 - aisle end
  local lo, hi = aisle - half, aisle + half
  for r = y0, y0 + 1 do
    for c = lo, hi do E.rug(r, c, carpet) end
  end
  for r = y0 + 1, y1 - 1 do E.rug(r, aisle, runner) end
  local function high_surface(c)
    if c == aisle then return { 'castle_table_roast_nw_se', 'castle_table_goblet' } end
    if c == aisle - 1 or c == aisle + 1 then
      return { 'castle_table_candelabra_nw_se', 'castle_table_goblet' }
    end
    return { 'castle_table_bread_nw_se', 'castle_table_silver_plate' }
  end
  for c = lo, hi do
    if E.place(y0, c, 'table', high_surface(c), kTrestleLift) then
      E.place(y0 + 1, c, 'chair_abbey_facing_ne')
    end
  end
  -- **The long tables**: a row of runs either side of the runner, a chair on each side of every seat, the roast at
  -- the head of each run and the bread, the cheese and the fruit at its foot.
  local rows = {}
  for r = y0 + 3, y1 - 1, 4 do rows[#rows + 1] = r end
  local function surface_for(k, n)
    if k == 0 then return { 'castle_table_roast_nw_se', 'castle_table_goblet' } end
    if k == n - 1 then return { 'castle_table_bread_nw_se', 'castle_table_cheese_nw_se' } end
    if k == n - 2 then return { 'castle_table_fruit_basket', 'castle_table_silver_plate' } end
    return { 'castle_table_candelabra_nw_se', 'castle_table_goblet' }
  end
  local function run(r, c0, len)
    if len <= 0 then return end
    local function usable(c)
      return E.free_cell(r, c) and E.free_cell(r - 1, c) and E.free_cell(r + 1, c)
    end
    local c = c0
    while c < c0 + len do
      if not usable(c) then
        c = c + 1
      else
        local a = c
        while c + 1 < c0 + len and usable(c + 1) do c = c + 1 end
        local n = c - a + 1
        if n >= 2 then
          for k = 0, n - 1 do
            local col = a + k
            if E.place(r, col, 'table', surface_for(k, n), kTrestleLift) then
              E.place(r - 1, col, 'bench')
              E.place(r + 1, col, 'bench')
            end
          end
        end
        c = c + 1
      end
    end
  end
  local left_avail = math.max(0, aisle - x0 - 2)
  local right_avail = math.max(0, x1 - aisle - 2)
  local left_len = math.min(4, left_avail)
  local right_len = math.min(4, right_avail)
  local left_start = aisle - 1 - left_len
  local right_start = aisle + 1
  for ri = 1, #rows do
    run(rows[ri], left_start, left_len)
    run(rows[ri], right_start, right_len)
  end
  -- **The service**: the boards and the cabinets against the top and the left wall, the wine and the wood on the
  -- right and at the foot.
  E.fill_side('top', { 'castle_sideboard_facing_sw', 'castle_display_cabinet_facing_sw', 'shelf_stocked_nw_se' },
              3, 1, 2)
  E.fill_side('left', { 'castle_sideboard_facing_se', 'castle_display_cabinet_facing_se',
                        'castle_armoire_facing_se' }, 3, 1, 3)
  E.fill_side('right', { 'tun', 'barrel', 'crate' }, 3, 1, 3)
  E.fill_side('bottom', { 'barrel', 'crate_stack', 'firewood', 'sack' }, 3, 1, 3)
  -- **The ends of the high table**: a candelabra beyond each end, a brazier when that cell is taken, and a floor urn
  -- at each front corner of the room.
  for _, side in ipairs({ -1, 1 }) do
    for k = 1, 3 do
      local c = (side < 0) and (lo - k) or (hi + k)
      if c < x0 + 1 or c > x1 - 1 then break end
      if E.place(y0, c, (k == 1) and 'candelabra' or 'brazier') then break end
    end
  end
  E.place_any({ { r = y1, c = x0 }, { r = y1, c = x0 + 1 }, { r = y1 - 1, c = x0 } }, 'castle_floor_urn')
  E.place_any({ { r = y1, c = x1 }, { r = y1, c = x1 - 1 }, { r = y1 - 1, c = x1 } }, 'castle_floor_urn')
  -- **The walls**: the fireplace behind the high table, then a banner, a tapestry, a shield or a weapon rack with a
  -- torch, a sconce or a lantern between them.
  E.wall_put('ne', y0, aisle, 'fireplace_ne')
  E.wall_put('nw', y0 + 4, x0, 'fireplace_nw')
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'shield', 'weapon_rack' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'curtain', 'shield' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 5, 2)
  if E.areas ~= nil then
    E.areas.aisle = { y0 + 1, aisle, y1, aisle }
    E.areas.table = { y0, x0 + 1, y1 - 1, x1 - 1 }
  end
end

-- **The royal chapel**: the sanctuary at the top wall under the curtain hung as its dossal, the colonnade of the nave
-- one cell in from each wall, the kneelers of the household either side of the heraldic runner, the saints and the
-- knights of the house in the bays; the areas `altar` and `aisle` are the ones the office walks (pray, sing, kneel
-- and walk the aisle). No arch is hung: the only ones are the doors the plan opens.
local function layout_royal_chapel(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local aisle = E.cx
  local altar = E.place_any(E.row_order(y0, aisle), 'altar_candles_nw_se',
    { 'book_open_ne_sw', 'goblet_ornate', 'castle_table_candelabra_nw_se' }, E.altar_lift)
  if altar ~= nil then aisle = altar.c end
  local dais, runner = 'rug_bordered', 'rug_runner'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name == 'rug_runner' then runner = name end
      if name == 'rug_bordered' then dais = name end
    end
  end
  for r = y0, y0 + 1 do
    for c = aisle - 1, aisle + 1 do E.rug(r, c, dais) end
  end
  for r = y0 + 2, y1 - 1 do E.rug(r, aisle, runner) end
  E.wall_put('ne', y0, aisle, 'curtain_ne')
  wall_near(E, 'ne', y0, aisle - 1, 0, -1, 'curtain_ne')
  wall_near(E, 'ne', y0, aisle + 1, 0, 1, 'curtain_ne')
  -- **The colonnade**: a column one cell in from each wall every two cells down the nave, a candelabra or a brazier
  -- between them; the cell of the wall stays open, so the nave is walked all over.
  local lc, rc = nil, nil
  local offs = { 4, 3, 2 }
  for i = 1, #offs do
    local off = offs[i]
    if lc == nil and aisle - off >= x0 + 1 then lc = aisle - off end
    if rc == nil and aisle + off <= x1 - 1 then rc = aisle + off end
  end
  local function colonnade(c, phase)
    if c == nil then return end
    local n = 0
    for r = y0 + 3, y1 - 1, 2 do
      if E.place(r, c, 'column') then
        n = n + 1
        E.place(r + 1, c, ((n + phase) % 2 == 0) and 'candelabra' or 'brazier')
      end
    end
  end
  colonnade(lc, 1)
  colonnade(rc, 0)
  -- **The kneelers**: a block on each side of the runner, one row in two, so the household walks between them.
  local lo = (lc ~= nil) and (lc + 1) or (x0 + 1)
  local hi = (rc ~= nil) and (rc - 1) or (x1 - 1)
  for r = y0 + 2, y1 - 1, 2 do
    for c = aisle - 1, lo, -1 do E.place(r, c, 'kneeler_chapel_se') end
    for c = aisle + 1, hi do E.place(r, c, 'kneeler_chapel_sw') end
  end
  -- **The sanctuary**: a saint on each side of the altar, the lectern of the office beside it and a candelabra
  -- beyond each of its corners.
  E.place_any(E.near(y0, aisle - 3), 'castle_statue_saint_facing_se')
  E.place_any(E.near(y0, aisle + 3), 'castle_statue_saint_facing_sw')
  E.place_any({ { r = y0 + 1, c = aisle - 2 }, { r = y0 + 1, c = aisle + 2 },
                { r = y0 + 1, c = aisle - 1 }, { r = y0 + 1, c = aisle + 1 } }, 'lectern_open_book_sw')
  E.place_any(E.near(y0 + 1, aisle - 2), 'candelabra')
  E.place_any(E.near(y0 + 1, aisle + 2), 'candelabra')
  -- **The entrance**: the basin of the chapel beside the runner, a knight of the household at each front corner, the
  -- founder's tomb in a side bay and the floor urn of the house in a front corner.
  E.place_any(E.near(y1, aisle - 1), 'castle_floor_basin')
  E.place_any(E.near(y1, x0 + 1), 'castle_statue_knight_facing_se')
  E.place_any(E.near(y1, x1 - 1), 'castle_statue_knight_facing_sw')
  E.place_any(E.near(y1 - 1, x0), 'sarcophagus_effigy_ne_sw')
  E.place_any({ { r = y1, c = x0 }, { r = y1 - 1, c = x0 }, { r = y1, c = x1 }, { r = y1 - 1, c = x1 } },
    'castle_floor_urn')
  -- **The walls**: banners, tapestries, curtains and shields with a torch, a sconce or a lantern between them.
  local ne_hang = E.wall_list('ne', { 'banner', 'tapestry', 'curtain', 'shield' })
  local ne_light = E.wall_list('ne', { 'torch', 'sconce', 'lantern' })
  local nw_hang = E.wall_list('nw', { 'banner', 'tapestry', 'curtain', 'shield' })
  local nw_light = E.wall_list('nw', { 'torch', 'sconce', 'lantern' })
  E.dress_wall('ne', nil, ne_hang, ne_light, 3, 1)
  E.dress_wall('nw', nil, nw_hang, nw_light, 3, 1)
  if E.areas ~= nil then
    E.areas.altar = { y0, x0, math.min(y1, y0 + 2), x1 }
    E.areas.aisle = { y0 + 1, math.max(x0, aisle - 1), y1 - 1, math.min(x1, aisle + 1) }
  end
end

-- **The royal chamber**: the bed of the household against the wall of the north-east, the hearth at its middle, the
-- writing desk in front of the fire, the presses along the other wall, the chest at the foot of the bed and the
-- basin by the door. The four-poster is 132 px wide: on the wall row itself its headboard went into the panels, so
-- it stands one cell in, on a dais carpeted, with its curtain hung behind it.
local function layout_royal_chamber(E)
  local x0, y0, x1, y1, w, h = E.x0, E.y0, E.x1, E.y1, E.w, E.h
  local cx = E.cx
  local dais, runner = 'rug_carpet', 'rug_runner'
  if E.role.rugs ~= nil then
    for i = 1, #E.role.rugs do
      local name = E.role.rugs[i]
      if name == 'rug_runner' then runner = name end
      if name == 'rug_carpet' then dais = name end
    end
  end
  local bedside = { 'castle_table_candelabra_nw_se', 'castle_table_perfume', 'castle_table_flower_vase_roses',
                    'castle_table_sealed_letter_nw_se', 'castle_table_book_illuminated_nw_se', 'castle_table_goblet' }
  local beds = {}
  local function bed_at(c)
    local cell = E.place_any({ { r = y0 + 1, c = c }, { r = y0 + 1, c = c - 1 }, { r = y0 + 1, c = c + 1 } },
                             'castle_bed_four_poster_facing_sw')
    if cell == nil then return end
    beds[#beds + 1] = cell
    for r = y0, math.min(y1, y0 + 2) do
      for cc = math.max(x0, cell.c - 2), math.min(x1, cell.c + 2) do E.rug(r, cc, dais) end
    end
    E.place(cell.r, cell.c - 1, 'table', { E.pick(bedside) }, kSmallTableLift)
    E.place(cell.r, cell.c + 1, 'table', { E.pick(bedside) }, kSmallTableLift)
  end
  if w >= 10 then
    bed_at(cx - 3)
    bed_at(cx + 3)
  else
    bed_at(cx - 2)
    bed_at(cx + 2)
  end
  -- **The hearth and the desk before it**: the fireplace takes the middle of the north-east wall, and the desk of
  -- the letters sits on the rug in front, with the open book, the sealed letter and the candelabra on it.
  local center_ne = 'tapestry_ne'
  if E.wall_put('ne', y0, cx, 'fireplace_ne') then center_ne = nil end
  E.rug(y0 + 1, cx, dais)
  E.place_any(E.row_order(y0 + 1, cx), 'table',
    { 'book_open_ne_sw', 'castle_table_sealed_letter_nw_se', 'castle_table_candelabra_nw_se' }, E.surface_lift)
  -- **The presses**: wardrobes, armoire, chest of drawers, linen cupboard and sideboard along the other wall.
  E.fill_side('left', { 'castle_gothic_wardrobe_facing_se', 'castle_wardrobe_facing_se', 'castle_armoire_facing_se',
                        'castle_chest_of_drawers_facing_se', 'castle_linen_cupboard_facing_se',
                        'castle_sideboard_facing_se' }, 1, 1, 5)
  -- **The chest at the foot of the bed and the basin of the room** beside it.
  if beds[1] ~= nil then
    E.place_any({ { r = y0 + 2, c = beds[1].c }, { r = y0 + 3, c = beds[1].c },
                  { r = y0 + 2, c = beds[1].c + 1 }, { r = y0 + 2, c = beds[1].c - 1 } }, 'chest')
  end
  E.place_any(E.near(y1, cx), 'castle_floor_basin')
  E.place_any(E.near(y1, x0 + 1), 'castle_floor_urn')
  -- **The floor**: the round carpet in the middle of the chamber and the runner down to the door.
  E.rug(E.cy, cx, 'rug_round')
  for r = y0 + 1, y1 - 1 do E.rug(r, cx, runner) end
  -- **The walls**: the curtain behind each bed, hangings and lights down both walls.
  for i = 1, #beds do E.wall_put('ne', beds[i].r - 1, beds[i].c, 'curtain_ne') end
  local ne_hang = E.wall_list('ne', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local ne_light = E.wall_list('ne', { 'sconce', 'lantern', 'torch' })
  local nw_hang = E.wall_list('nw', { 'tapestry', 'banner', 'painting', 'mirror', 'curtain' })
  local nw_light = E.wall_list('nw', { 'sconce', 'lantern', 'torch' })
  E.dress_wall('ne', center_ne, ne_hang, ne_light, 5, 2)
  E.dress_wall('nw', 'tapestry_nw', nw_hang, nw_light, 5, 2)
  if E.areas ~= nil then
    E.areas.bed = { y0, x0, math.min(y1, y0 + 2), x1 }
    E.areas.hearth = { y0, math.max(x0, cx - 1), math.min(y1, y0 + 2), math.min(x1, cx + 1) }
    E.areas.aisle = { y0 + 1, x0 + 1, y1 - 1, x1 - 1 }
  end
end

M.castle_treasury = layout_castle_treasury
M.castle = layout_kings_hall
M.castle_feast = layout_dining_hall
M.castle_chapel = layout_royal_chapel
M.castle_chamber = layout_royal_chamber

return M
