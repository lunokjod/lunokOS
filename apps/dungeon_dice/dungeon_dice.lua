-- dungeon_dice: a die of board games that rolls under the finger and lands on a face (0.3.0), and the die is one of four.
--
-- The cube is a model of the system's 3D view: `ui.view3d` loads `res/die.mesh`, projects it and puts the six faces on it, and this
-- page only says where the camera is and how the die is turned. What happens inside the view —the roll, the landing on a face, the
-- fall to the invisible floor and the rise to the pose of the value— is this page's, because not every view wants that: the same
-- control is a viewer of models that stands still. README.md has the why and the controls.

local kStateBytes = 1024
local kLayout = 'v4'
local kRadPerPx = math.pi / 400  -- 200 px of drag is a quarter of a turn
local kCheapMs = 100             -- two `du` closer than this are the same painting
local kSwipeGain = 0.8           -- pixels per millisecond to radians per millisecond
local kOmegaMax = 0.005          -- the fastest a finger rolls the die, in radians per millisecond
local kSpinMin = 0.0012          -- a drag slower than this places the die and does not roll it
local kRollMinMs = 700           -- the time of a slow roll
local kRollMs = 900              -- and what the fastest one adds
-- **The brake is the end of the slowing and not a jump** (0.3.0): the die comes to rest on its face, so the time of the last turn
-- is the one its own speed asks for —a constant braking from that speed to zero over the angle that is left, `2·angle / speed`—
-- with a floor and a ceiling, so a roll neither stops in a blink nor lasts ten seconds. It used to be a 240 to 580 ms smoothstep
-- whatever the speed: it stopped the cube, made it turn a second time and stopped it again.
local kSettleMinMs = 120
local kSettleMaxMs = 1200
local kFallMs = 180              -- the drop to the floor when the roll starts
local kResultZ = 0.99            -- the face that is square to the glass, which is what the die is left showing
local kFloorZoom = 0.72          -- the die on the floor is smaller
local kFloorDrop = 42            -- and sits lower in the control
local kFinalDrop = -10           -- the presented die is lifted a little
local kBlockMoving = 6           -- the sample of a texture while the die moves
local kBlockStill = 3            -- and the one of the pose that stays, which is worth the finer one

local kProbe = false

local state_block = nil
local function the_state()
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function clamp(value, low, high)
  if value < low then return low end
  if value > high then return high end
  return value
end

local function unit(v)
  local n = math.sqrt(v[1] * v[1] + v[2] * v[2] + v[3] * v[3])
  if n < 1e-9 then return { 1, 0, 0 } end
  return { v[1] / n, v[2] / n, v[3] / n }
end

local function crossed(a, b)
  return {
    a[2] * b[3] - a[3] * b[2],
    a[3] * b[1] - a[1] * b[3],
    a[1] * b[2] - a[2] * b[1],
  }
end

-- **The matrix's rows are the images of the die's own axes**, which is what `ui.view3d` reads and what decides which face is in
-- front. A drag pre-multiplies a turn of the screen, so the die follows the finger instead of spinning around its own last axis.
local function apply(m, v)
  return {
    m[1][1] * v[1] + m[1][2] * v[2] + m[1][3] * v[3],
    m[2][1] * v[1] + m[2][2] * v[2] + m[2][3] * v[3],
    m[3][1] * v[1] + m[3][2] * v[2] + m[3][3] * v[3],
  }
end

local function mul(a, b)
  local m = { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } }
  for i = 1, 3 do
    for j = 1, 3 do
      m[i][j] = a[i][1] * b[1][j] + a[i][2] * b[2][j] + a[i][3] * b[3][j]
    end
  end
  return m
end

local function turn_x(angle)
  local c, s = math.cos(angle), math.sin(angle)
  return { { 1, 0, 0 }, { 0, c, -s }, { 0, s, c } }
end

local function turn_y(angle)
  local c, s = math.cos(angle), math.sin(angle)
  return { { c, 0, s }, { 0, 1, 0 }, { -s, 0, c } }
end

local function orthonormal(m)
  local x = unit({ m[1][1], m[1][2], m[1][3] })
  local y = { m[2][1], m[2][2], m[2][3] }
  local d = y[1] * x[1] + y[2] * x[2] + y[3] * x[3]
  y = unit({ y[1] - d * x[1], y[2] - d * x[2], y[3] - d * x[3] })
  return { x, y, crossed(x, y) }
end

local function read_matrix(text)
  local values = {}
  for token in text:gmatch('%-?%d+%.%d+') do
    values[#values + 1] = tonumber(token)
    if #values == 9 then break end
  end
  if #values ~= 9 then return nil end
  local m = {}
  for i = 1, 3 do
    m[i] = { values[(i - 1) * 3 + 1], values[(i - 1) * 3 + 2], values[(i - 1) * 3 + 3] }
  end
  return m
end

local function load_rotation()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first, rest = body:match('^([^\n]*)\n(.*)$')
  if first ~= kLayout then return nil end
  local line = rest:match('m=([^\n]*)')
  local m = (line ~= nil) and read_matrix(line) or nil
  if m == nil then return nil end
  return orthonormal(m)
end

local function save_rotation(m)
  local block = the_state()
  if block == nil then return false end
  local values = {}
  for i = 1, 3 do
    for j = 1, 3 do values[#values + 1] = string.format('%.6f', m[i][j]) end
  end
  block:clear()
  block:write(0, kLayout .. '\nfocus=die\nm=' .. table.concat(values, ' ') .. '\n')
  return true
end

local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
kProbe = asked:find('probe', 1, true) ~= nil

-- **A die is a model and the faces it carries** (0.3.0): the value of each face, the normal that points out of it and the two axes
-- its mark is drawn on, which are what make a landing have it upright. `symmetry` is how many quarter turns of a face keep the mark
-- upright —four on the six with its pips, one on a face with a number—, so the rests of a roll are `faces × symmetry` and not a
-- table written by hand: the four dice of the page come out of the same table and `tools/make_dice_faces.py` writes them, so a
-- normal here and the plane of the model it belongs to cannot disagree.
local kD6 = {
  id = 'd6',
  mesh = '/apps/dungeon_dice/res/die.mesh',
  symmetry = 4,
  -- Opposite faces sum seven (3+4, 1+6, 2+5).
  faces = {
    { value = 3, n = { 1, 0, 0 }, ax = { 0, 0, -1 }, ay = { 0, 1, 0 } },
    { value = 4, n = { -1, 0, 0 }, ax = { 0, 0, 1 }, ay = { 0, 1, 0 } },
    { value = 1, n = { 0, 1, 0 }, ax = { 1, 0, 0 }, ay = { 0, 0, -1 } },
    { value = 6, n = { 0, -1, 0 }, ax = { 1, 0, 0 }, ay = { 0, 0, 1 } },
    { value = 2, n = { 0, 0, 1 }, ax = { 1, 0, 0 }, ay = { 0, 1, 0 } },
    { value = 5, n = { 0, 0, -1 }, ax = { -1, 0, 0 }, ay = { 0, 1, 0 } },
  },
}
local kD4 = {
  id = 'd4',
  mesh = '/apps/dungeon_dice/res/die4.mesh',
  faces = {
    { value = 1, n = { -0.577350, 0.577350, 0.577350 }, ax = { 0.707107, 0.000000, 0.707107 }, ay = { 0.408248, 0.816497, -0.408248 } },
    { value = 2, n = { 0.577350, 0.577350, -0.577350 }, ax = { -0.707107, 0.000000, -0.707107 }, ay = { -0.408248, 0.816497, 0.408248 } },
    { value = 3, n = { 0.577350, -0.577350, 0.577350 }, ax = { 0.707107, 0.000000, -0.707107 }, ay = { 0.408248, 0.816497, 0.408248 } },
    { value = 4, n = { -0.577350, -0.577350, -0.577350 }, ax = { -0.707107, 0.000000, 0.707107 }, ay = { -0.408248, 0.816497, -0.408248 } },
  },
  symmetry = 1,
}

local kD8 = {
  id = 'd8',
  mesh = '/apps/dungeon_dice/res/die8.mesh',
  faces = {
    { value = 1, n = { 0.577350, 0.577350, 0.577350 }, ax = { 0.707107, 0.000000, -0.707107 }, ay = { -0.408248, 0.816497, -0.408248 } },
    { value = 2, n = { -0.577350, 0.577350, 0.577350 }, ax = { 0.707107, 0.000000, 0.707107 }, ay = { 0.408248, 0.816497, -0.408248 } },
    { value = 3, n = { 0.577350, 0.577350, -0.577350 }, ax = { -0.707107, 0.000000, -0.707107 }, ay = { -0.408248, 0.816497, 0.408248 } },
    { value = 4, n = { -0.577350, 0.577350, -0.577350 }, ax = { -0.707107, 0.000000, 0.707107 }, ay = { 0.408248, 0.816497, 0.408248 } },
    { value = 5, n = { 0.577350, -0.577350, 0.577350 }, ax = { 0.707107, 0.000000, -0.707107 }, ay = { 0.408248, 0.816497, 0.408248 } },
    { value = 6, n = { -0.577350, -0.577350, 0.577350 }, ax = { 0.707107, 0.000000, 0.707107 }, ay = { -0.408248, 0.816497, 0.408248 } },
    { value = 7, n = { 0.577350, -0.577350, -0.577350 }, ax = { -0.707107, 0.000000, -0.707107 }, ay = { 0.408248, 0.816497, -0.408248 } },
    { value = 8, n = { -0.577350, -0.577350, -0.577350 }, ax = { -0.707107, 0.000000, 0.707107 }, ay = { -0.408248, 0.816497, -0.408248 } },
  },
  symmetry = 1,
}

local kD12 = {
  id = 'd12',
  mesh = '/apps/dungeon_dice/res/die12.mesh',
  faces = {
    { value = 1, n = { 0.000000, 0.850651, 0.525731 }, ax = { 1.000000, -0.000000, 0.000000 }, ay = { 0.000000, 0.525731, -0.850651 } },
    { value = 2, n = { -0.000000, 0.850651, -0.525731 }, ax = { -1.000000, 0.000000, 0.000000 }, ay = { 0.000000, 0.525731, 0.850651 } },
    { value = 3, n = { 0.850651, 0.525731, 0.000000 }, ax = { 0.000000, 0.000000, -1.000000 }, ay = { -0.525731, 0.850651, 0.000000 } },
    { value = 4, n = { -0.850651, 0.525731, -0.000000 }, ax = { -0.000000, 0.000000, 1.000000 }, ay = { 0.525731, 0.850651, 0.000000 } },
    { value = 5, n = { 0.525731, -0.000000, 0.850651 }, ax = { 0.850651, 0.000000, -0.525731 }, ay = { 0.000000, 1.000000, 0.000000 } },
    { value = 6, n = { -0.525731, 0.000000, 0.850651 }, ax = { 0.850651, -0.000000, 0.525731 }, ay = { 0.000000, 1.000000, 0.000000 } },
    { value = 7, n = { 0.525731, 0.000000, -0.850651 }, ax = { -0.850651, 0.000000, -0.525731 }, ay = { 0.000000, 1.000000, 0.000000 } },
    { value = 8, n = { -0.525731, -0.000000, -0.850651 }, ax = { -0.850651, 0.000000, 0.525731 }, ay = { 0.000000, 1.000000, 0.000000 } },
    { value = 9, n = { 0.850651, -0.525731, -0.000000 }, ax = { 0.000000, 0.000000, -1.000000 }, ay = { 0.525731, 0.850651, 0.000000 } },
    { value = 10, n = { -0.850651, -0.525731, -0.000000 }, ax = { 0.000000, -0.000000, 1.000000 }, ay = { -0.525731, 0.850651, 0.000000 } },
    { value = 11, n = { -0.000000, -0.850651, 0.525731 }, ax = { 1.000000, -0.000000, 0.000000 }, ay = { 0.000000, 0.525731, 0.850651 } },
    { value = 12, n = { -0.000000, -0.850651, -0.525731 }, ax = { -1.000000, 0.000000, 0.000000 }, ay = { 0.000000, 0.525731, -0.850651 } },
  },
  symmetry = 1,
}

local kDice = { kD4, kD6, kD8, kD12 }
local kDieFile = 'die.txt'
local the_die = kD6
local the_die_at = 2

-- A turn about any axis of space, which is what a die tumbling on the table does and not a turn of the screen's two axes: the
-- matrix of Rodrigues, `cos·I + (1 − cos)·a aᵀ + sin·A`.
local function turn_about(a, angle)
  local c, s = math.cos(angle), math.sin(angle)
  local k = 1 - c
  return {
    { k * a[1] * a[1] + c, k * a[1] * a[2] - s * a[3], k * a[1] * a[3] + s * a[2] },
    { k * a[1] * a[2] + s * a[3], k * a[2] * a[2] + c, k * a[2] * a[3] - s * a[1] },
    { k * a[1] * a[3] - s * a[2], k * a[2] * a[3] + s * a[1], k * a[3] * a[3] + c },
  }
end

local function transposed(m)
  return { { m[1][1], m[2][1], m[3][1] }, { m[1][2], m[2][2], m[3][2] }, { m[1][3], m[2][3], m[3][3] } }
end

-- The axis and the angle of a turn, and the only turn it can be. A half turn has no skew part to read the axis from —the
-- difference of the two off-diagonal terms is zero— and the axis is the diagonal it flips.
local function axis_angle(d)
  local angle = math.acos(clamp((d[1][1] + d[2][2] + d[3][3] - 1) * 0.5, -1, 1))
  local ax, ay, az = d[3][2] - d[2][3], d[1][3] - d[3][1], d[2][1] - d[1][2]
  local s = math.sqrt(ax * ax + ay * ay + az * az)
  if s > 1e-6 then
    return { ax / s, ay / s, az / s }, angle
  end
  local x = math.sqrt(math.max(0, (d[1][1] + 1) * 0.5))
  local y = math.sqrt(math.max(0, (d[2][2] + 1) * 0.5))
  local z = math.sqrt(math.max(0, (d[3][3] + 1) * 0.5))
  if d[1][2] + d[2][1] < 0 then y = -y end
  if d[1][3] + d[3][1] < 0 then z = -z end
  return unit({ x, y, z }), angle
end

-- **The orientations that put a face to the glass with its pips upright**: a roll ends in the nearest one, which is what makes the
-- die show a face and not a corner. The four of a square are the same face turned a quarter; a face that is a triangle with a
-- number has one upright turn and `symmetry` says so.
local function the_snaps(d)
  local out = {}
  for _, face in ipairs(d.faces) do
    local ux, uy = face.ax, face.ay
    for _ = 1, d.symmetry do
      out[#out + 1] = { m = { ux, uy, face.n }, value = face.value }
      ux, uy = uy, { -ux[1], -ux[2], -ux[3] }
    end
  end
  return out
end

local the_names = {}
for i = 1, #kDice do the_names[i] = kDice[i].id end

-- **Which die is the person's and not the page's** (0.3.0): it goes in the app's data and not in the `state`, because the state is
-- the shape of the view and this is a decision of the person (docs/30, docs/45).
local function load_die()
  fs.mkdir(fs.data())
  local text = fs.read(fs.data(kDieFile))
  if type(text) ~= 'string' then return end
  local id = text:match('^(%w+)')
  for i = 1, #kDice do
    if kDice[i].id == id then
      the_die_at, the_die = i, kDice[i]
      return
    end
  end
end

local function save_die()
  fs.write(fs.data(kDieFile), the_die.id .. '\n')
end

load_die()
local snaps = the_snaps(the_die)

local function nearest_snap(m)
  local best_m, best_value, best_score = nil, nil, -1e9
  for _, candidate in ipairs(snaps) do
    local score = 0
    for i = 1, 3 do
      for j = 1, 3 do score = score + candidate.m[i][j] * m[i][j] end
    end
    if score > best_score then
      best_score, best_m, best_value = score, candidate.m, candidate.value
    end
  end
  if best_m == nil then return m, nil, 3 end
  return best_m, best_value, best_score
end

-- **The value is the face that is square to the glass**: the die is left flat, because a pose in perspective reads as a trick and
-- not as a die. The starting corner's best face is at 0.75, under the threshold, so the first page is not a result.
local function result_of(m)
  local best_value, best_z = nil, 0
  for _, face in ipairs(the_die.faces) do
    local n = apply(m, face.n)
    if n[3] > best_z then best_z, best_value = n[3], face.value end
  end
  if best_z >= kResultZ then return best_value end
  return nil
end

local W, H = 540, 960
local kLine4 = 28
local content_top = 104
local kSelectorH = 84     -- the field of the die is 9 mm, like the key that goes back (docs/93)
local view = nil
local cube_x, cube_y, cube_side = 0, 0, 0
local widgets = {}
local rotation = load_rotation() or mul(turn_x(math.pi * 28 / 180), turn_y(-math.pi * 32 / 180))
local result = result_of(rotation)
local hint_widget = nil
local rolling = false
local settling = false
local settle_from, settle_to = nil, nil
local settle_start, settle_ms = 0, 300
local roll_from, roll_to = nil, nil
local roll_axis, roll_angle = nil, 0
local roll_start, roll_ms = 0, 0
local roll_risen = false
local picker_ctl = nil
local card_ctl = nil
local wanted_card = false
local closing_card = false
local chosen_die = 0
local last_cheap = 0
local dirty = false
local moved_x, moved_y = 0, 0
local scene_zoom, scene_drop = 1, 0
local scene_from_zoom, scene_from_drop = 1, 0
local scene_to_zoom, scene_to_drop = 1, 0
local scene_start, scene_ms = 0, 1
-- A pose read back with a value is the tilted one the page was left on, and it was lifted.
if result ~= nil then
  scene_drop = kFinalDrop
  scene_to_drop = kFinalDrop
end

-- The nine numbers of the turn, kept in one table: the control reads it at every paint and a table a frame would be a table the
-- collector has to take (docs/75).
local turn_numbers = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }

-- The die falls to the floor (smaller and lower), rolls there, and at the end rises to the pose that presents the value. The floor
-- is not drawn: it is only the place the die is at, and it is the camera's and not the model's.
local function move_scene(zoom, drop, ms)
  scene_from_zoom, scene_from_drop = scene_zoom, scene_drop
  scene_to_zoom, scene_to_drop = zoom, drop
  scene_start = sys.time_ms()
  scene_ms = ms
  if ms <= 0 then
    scene_zoom, scene_drop = zoom, drop
  end
end

local function update_scene(now)
  if scene_ms <= 0 then
    scene_zoom, scene_drop = scene_to_zoom, scene_to_drop
    return
  end
  local t = (now - scene_start) / scene_ms
  if t >= 1 then
    scene_zoom, scene_drop = scene_to_zoom, scene_to_drop
  elseif t > 0 then
    local eased = t * t * (3 - 2 * t)
    scene_zoom = scene_from_zoom + (scene_to_zoom - scene_from_zoom) * eased
    scene_drop = scene_from_drop + (scene_to_drop - scene_from_drop) * eased
  end
end

local function blend(a, b, t)
  local m = { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } }
  for i = 1, 3 do
    for j = 1, 3 do m[i][j] = a[i][j] * (1 - t) + b[i][j] * t end
  end
  return m
end

local function visible_faces()
  local values = {}
  for _, face in ipairs(the_die.faces) do
    local n = apply(rotation, face.n)
    if n[3] > 0.02 then values[#values + 1] = face.value end
  end
  table.sort(values)
  return values
end

-- **The page says the pose and the system paints it**: the turn in the nine numbers of the control, the fit and the lift of the
-- floor, and the quality of the sample. `ui.present` is what asks the control to draw, which is one call of C++ and not a pixel
-- through the bridge.
local function paint(mode, fast)
  if view == nil then return end
  for i = 1, 3 do
    local row = rotation[i]
    local base = (i - 1) * 3
    turn_numbers[base + 1] = row[1]
    turn_numbers[base + 2] = row[2]
    turn_numbers[base + 3] = row[3]
  end
  view.zoom = scene_zoom
  view.shift_y = scene_drop
  view.block = fast and kBlockMoving or kBlockStill
  view:invalidate()
  ui.present(mode)
  if kProbe and mode ~= 'du' and not rolling and not settling then
    console.print(string.format('[dungeon_dice] cube x=%d y=%d side=%d visible=%s result=%s', cube_x, cube_y, cube_side,
                                table.concat(visible_faces(), ','), (result ~= nil) and tostring(result) or '-'))
  end
end

local function update_hint()
  if hint_widget == nil then return end
  if rolling or settling then
    hint_widget.text = 'Rolling...'
  elseif result ~= nil then
    hint_widget.text = string.format('Result: %d. Swipe again', result)
  else
    hint_widget.text = 'Swipe to roll the die'
  end
  hint_widget:invalidate()
end

local function begin_settle(speed)
  local snapped, _, score = nearest_snap(rotation)
  settle_from = rotation
  settle_to = snapped
  settle_start = sys.time_ms()
  -- The angle that is left comes from the score of the snap: the dot of two turns is `1 + 2 cos θ`.
  local cos_angle = (score - 1) * 0.5
  if cos_angle > 1 then cos_angle = 1 elseif cos_angle < -1 then cos_angle = -1 end
  local angle = math.acos(cos_angle)
  -- **The die comes to rest and does not turn the other way** (0.3.0): the brake is a constant deceleration from the speed the
  -- die has now to zero, so it lasts `2·angle / speed` — one arriving at sixty degrees still at a crawl goes on turning for a while
  -- and one that is a blink from the face stops at once. A smoothstep would stop the die and start it again.
  speed = speed or 0
  local by_speed = (speed > 0) and (2 * angle / speed) or kSettleMaxMs
  settle_ms = clamp(by_speed, kSettleMinMs, kSettleMaxMs)
  rolling = false
  settling = true
  dirty = false
  -- The die comes back up and a little closer while it turns to the face it lands on.
  move_scene(1, kFinalDrop, settle_ms)
  update_hint()
end

-- **The die lands on a face it chooses** (1.1.86): the finger gives the roll its energy, and a cube that tumbles does not stop
-- where a wheel would. The landing is drawn from the orientations the die rests in, one chance each, and the die turns to it
-- about the only axis that takes it there, with a whole turn or two on top so the eye reads a roll and not a snap. Before, what
-- the die turned was written in the swipe: a flick of the usual length went half a turn, and the list came out 5, 2, 5, 2.
local function begin_roll(energy)
  roll_from = rotation
  roll_to = snaps[math.random(#snaps)].m
  roll_axis, roll_angle = axis_angle(mul(roll_to, transposed(roll_from)))
  local push = clamp(energy / kOmegaMax, 0, 1)
  roll_angle = roll_angle + 2 * math.pi * (1 + math.floor(push * 1.3))
  roll_ms = clamp(kRollMinMs + kRollMs * push, kRollMinMs, kRollMinMs + kRollMs)
  roll_start = sys.time_ms()
  roll_risen = false
  rolling = true
  settling = false
  dirty = false
  -- The drop to the floor is short and the roll is the cheap two-ink pass: there is no clean frame between the finger and the
  -- roll, and the hint waits for the value.
  move_scene(kFloorZoom, kFloorDrop, kFallMs)
  last_cheap = roll_start
  update_hint()
end

-- **The die comes to rest on `to` and the value is collected there** (0.3.0): the face that is square to the glass of the pose
-- it stopped in, so the number is read from the matrix and not kept from the one chosen before the brake: what is in the list is
-- what the glass shows.
local function finish_settle(to)
  rotation = to
  settling, rolling = false, false
  result = result_of(rotation)
  if kProbe and result ~= nil then
    console.print(string.format('[dungeon_dice] landed die=%s value=%d', the_die.id, result))
  end
  update_hint()
  -- `gl16` erases the trace of the roll and lands on the tone without the flash of a `gc16`: the pose that stays is the only pass
  -- the person waits for after the roll, and it must be clean.
  paint('gl16', false)
  save_rotation(rotation)
  last_cheap = sys.time_ms()
end

local function release_page()
  for _, widget in ipairs(widgets) do widget:release() end
  widgets = {}
  picker_ctl, card_ctl = nil, nil
  wanted_card = false
  if view ~= nil then
    view:forget()
    view:release()
    view = nil
  end
end

local function build_page()
  release_page()
  local caps = ui.caps()
  W, H = caps.width, caps.height
  kLine4 = ui.line_height(4)
  if kLine4 <= 0 then kLine4 = 28 end
  content_top = 12 + 84 + 8

  -- **The die is chosen at the top** (0.3.0): the field is 84 px —9 mm, the height a finger gets everywhere (docs/93)— and the
  -- cube takes the rest of the body under it.
  local hint_y = H - 16 - kLine4
  local die_top = content_top + kSelectorH + 12
  local body_h = hint_y - 8 - die_top
  if body_h < 80 then body_h = 80 end

  local side = math.min(W - 32, body_h)
  if side > 512 then side = 512 end
  if side < 80 then side = 80 end
  cube_side = side
  cube_x = math.floor((W - side) / 2)
  cube_y = die_top + math.floor((body_h - side) / 2)

  ui.clear(15)

  -- The back key is 84 px = 9 mm (docs/93), 16 px from the left and 12 below the system bar.
  local back = ui.button(84, 84)
  if back ~= nil then
    back.icon = 'back'
    back.on_click = function() app.exit() end
    back:place(16, 12)
    widgets[#widgets + 1] = back
    ui.focus(back)
  end

  local title = ui.label(W - 16 - 84 - 12 - 16, 84)
  if title ~= nil then
    title.text = 'Dungeon dice'
    title.scale = 5
    title.align = 'left'
    title.valign = 'middle'
    title.color = 0
    title.background = 15
    title:place(16 + 84 + 12, 12)
    widgets[#widgets + 1] = title
  end

  -- **The die is picked with the system's field and the system's card** (0.3.0): the question in the dim tone, the die in ink and
  -- the arrow that says the list is a card over the page, which is the door the finger, the dial and the centre all know (docs/30).
  picker_ctl = ui.selector(W - 32, kSelectorH)
  if picker_ctl ~= nil then
    picker_ctl.label = 'Die'
    picker_ctl.items = the_names
    picker_ctl.index = the_die_at
    picker_ctl.on_open = function() wanted_card = true end
    picker_ctl:place(16, content_top)
    widgets[#widgets + 1] = picker_ctl
    ui.focus(picker_ctl)
  end

  local hint = ui.label(W - 32, kLine4)
  if hint ~= nil then
    hint.scale = 4
    hint.align = 'center'
    hint.valign = 'middle'
    hint.color = 0
    hint.background = 15
    hint:place(16, hint_y)
    widgets[#widgets + 1] = hint
  end
  hint_widget = hint
  update_hint()

  -- **The cube is a control of the system**: the model, the turn, the camera and the two inks are the page's, and the pixels are
  -- the kernel's (docs/30).
  view = ui.view3d(cube_side, cube_side)
  if view ~= nil then
    view.model = the_die.mesh
    view.camera = 3.5
    view.paper = 15
    view.ink = 0
    view.edges = true
    view.rotation = turn_numbers
    view:place(cube_x, cube_y)
    if not view:load() then
      console.print('[dungeon_dice] the model did not load: ' .. tostring(view.error))
    end
  end

  if kProbe then
    console.print(string.format('[dungeon_dice] die %s faces=%d', the_die.id, #the_die.faces))
    console.print(string.format('[dungeon_dice] field x=16 y=%d w=%d h=%d', content_top, W - 32, kSelectorH))
  end
end

-- **Another die** (0.3.0): the rests are the new die's, the pose starts from a corner of its own —so the page claims no value— and
-- the page is built again because the model it projects is another one.
local function choose_die(index)
  if index < 1 or index > #kDice or index == the_die_at then return end
  the_die_at = index
  the_die = kDice[index]
  snaps = the_snaps(the_die)
  rolling, settling = false, false
  rotation = orthonormal(mul(turn_x(math.pi * 28 / 180), turn_y(-math.pi * 32 / 180)))
  result = nil
  save_die()
  build_page()
  paint('gc16', false)
end

-- The card of the dice is the system's and not a second list of the page: the field only says that it was asked, and the card goes up
-- one turn later because the system writes `choosing` after the hook it calls (docs/30).
local function open_the_card()
  if picker_ctl == nil or card_ctl ~= nil then return end
  local card = ui.picker(W - 64, math.min(H // 2, 4 * 56 + 96))
  if card == nil then return end
  card.title = 'Die'
  card.items = the_names
  card.index = the_die_at
  card.on_pick = function(self, index) chosen_die = index end
  card.on_cancel = function() closing_card = true end
  card:place(32, content_top + kSelectorH + 8)
  if kProbe then
    console.print(string.format('[dungeon_dice] card x=%d y=%d w=%d h=%d', 32, content_top + kSelectorH + 8, W - 64,
                                math.min(H // 2, 4 * 56 + 96)))
  end
  card_ctl = card
  widgets[#widgets + 1] = card
  picker_ctl.choosing = true
  ui.focus(card)
  ui.present()
end

local function close_the_card()
  if picker_ctl ~= nil then picker_ctl.choosing = false end
  if card_ctl == nil then return end
  for i = #widgets, 1, -1 do
    if widgets[i] == card_ctl then table.remove(widgets, i) end
  end
  card_ctl:release()
  card_ctl = nil
  if picker_ctl ~= nil then ui.focus(picker_ctl) end
  paint('gl16', false)
end

function on_resize()
  build_page()
  paint('gc16', false)
end

function on_pause() save_rotation(rotation) end
function on_save() save_rotation(rotation) end
function on_close()
  if view ~= nil then view:forget() end
  save_rotation(rotation)
end

build_page()
paint('gc16', false)

-- **The die is its box** (0.3.0): the row of the hint and the title take a contact of their own and are not the die. `ui.view3d` is
-- the box the model is fitted in, so the box is the die.
local function on_cube(x, y)
  return (view ~= nil) and x >= cube_x and x < cube_x + cube_side and y >= cube_y and y < cube_y + cube_side
end

local function turn_by(dx, dy)
  if dx == 0 and dy == 0 then return end
  rotation = orthonormal(mul(mul(turn_x(dy * kRadPerPx), turn_y(dx * kRadPerPx)), rotation))
end

-- A finger on the die takes it where it is: the roll stops, no value is claimed, and the size it has is kept until the next swipe
-- takes it down to the floor.
local function take_over()
  if rolling or settling then
    rolling, settling = false, false
    result = nil
    move_scene(scene_zoom, scene_drop, 0)
    update_hint()
  end
end

-- **A contact that begins away from the die is not the die's** (0.3.0): the contact is measured where it landed —`nil` while no
-- frame of it has been seen— so a finger that falls on the hint and walks up over the cube does not take it.
local on_the_die = nil

while true do
  -- **The card of the dice and the choice it makes, one turn later** (docs/30): the system writes `choosing` after the hook, so the
  -- card goes up here and not inside it.
  if wanted_card and picker_ctl ~= nil and card_ctl == nil then
    wanted_card = false
    open_the_card()
  end
  if chosen_die ~= 0 then
    local pick = chosen_die
    chosen_die = 0
    close_the_card()
    choose_die(pick)
  elseif closing_card then
    closing_card = false
    close_the_card()
  end

  local gesture = touch.gesture()
  while gesture ~= nil do
    local kind = gesture.kind
    local gy = gesture.y or 0
    local gx = gesture.x or 0
    if kind == 'move' then
      local dx = gesture.dx or 0
      local dy = gesture.dy or 0
      if on_the_die == nil then
        -- A frame of a walk carries the step it has just made, so the place of the landing is this one minus the step.
        on_the_die = on_cube(gx - dx, gy - dy)
      end
      if on_the_die then
        take_over()
        turn_by(dx, dy)
        moved_x = moved_x + dx
        moved_y = moved_y + dy
        dirty = true
      end
    elseif kind == 'drag' then
      -- The `drag` carries the whole travel and the `move`s already applied it: only the rest turns, and it says the landing.
      on_the_die = on_cube(gx, gy)
      if on_the_die then
        take_over()
        turn_by((gesture.dx or 0) - moved_x, (gesture.dy or 0) - moved_y)
        rotation = orthonormal(rotation)
        dirty = false
        result = nil

        -- **The swipe decides whether the die rolls and how hard, and not what it rolls to** (1.1.86). `held_ms` is the
        -- contact's own time, not the window the gesture waits to be said.
        local held = gesture.held_ms or 0
        if held < 1 then held = 1 end
        local vx = (gesture.dx or 0) / held
        local vy = (gesture.dy or 0) / held
        local energy = clamp(math.sqrt(vx * vx + vy * vy) * kRadPerPx * kSwipeGain, 0, kOmegaMax)
        if energy < kSpinMin then
          -- A hand that places the die instead of rolling it: the die turns with the finger and stops on the face it was taken
          -- to, which is the only way of asking for one.
          begin_settle(energy)
        else
          if kProbe then console.print(string.format('[dungeon_dice] spin vx=%.3f vy=%.3f', vx, vy)) end
          begin_roll(energy)
        end
      end
      moved_x, moved_y = 0, 0
      on_the_die = nil
    elseif kind == 'tap' then
      if on_cube(gx, gy) then
        -- A finger on the die ends the roll at the face it was already turning to.
        if rolling then
          finish_settle(roll_to)
        elseif settling then
          finish_settle(settle_to)
        end
      end
      on_the_die = nil
    else
      on_the_die = nil
    end
    gesture = touch.gesture()
  end

  if rolling then
    local now = sys.time_ms()
    local t = (now - roll_start) / roll_ms
    update_scene(now)
    if t >= 1 then
      finish_settle(roll_to)
    else
      if t > 0.7 and not roll_risen then
        roll_risen = true
        move_scene(1, kFinalDrop, (1 - t) * roll_ms)
      end
      if t > 0 then
        -- **A constant braking and not a decay**: the roll starts at the energy the finger gave and ends at rest, exactly on the
        -- face, so the die slows down once and does not start again.
        local eased = 1 - (1 - t) * (1 - t)
        rotation = orthonormal(mul(turn_about(roll_axis, roll_angle * eased), roll_from))
      end
      if now - last_cheap >= kCheapMs and ui.idle() then
        paint('du', true)
        last_cheap = now
      end
    end
  elseif settling then
    local now = sys.time_ms()
    local t = (now - settle_start) / settle_ms
    if t >= 1 then
      finish_settle(settle_to)
    else
      if t > 0 then
        -- An ease-out and not a smoothstep: the speed falls from the one the die had to zero and never starts again.
        local eased = 1 - (1 - t) * (1 - t)
        rotation = orthonormal(blend(settle_from, settle_to, eased))
      end
      update_scene(now)
      -- The rise is painted in the cheap pass like the roll: only the pose that stays is `gl16`.
      if now - last_cheap >= kCheapMs and ui.idle() then
        paint('du', true)
        last_cheap = now
      end
    end
  elseif dirty then
    local now = sys.time_ms()
    if now - last_cheap >= kCheapMs and ui.idle() then
      paint('du', true)
      last_cheap = now
      dirty = false
    end
  end

  sys.delay(20):await()
end
