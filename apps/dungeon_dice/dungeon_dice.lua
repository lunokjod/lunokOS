-- dungeon_dice: a die of board games that rolls under the finger and lands on a face (0.2.0).
--
-- The cube is a model of the system's 3D view: `ui.view3d` loads `res/die.mesh`, projects it and puts the six faces on it, and this
-- page only says where the camera is and how the die is turned. What happens inside the view —the inertia, the landing on a face, the
-- fall to the invisible floor and the rise to the pose of the value— is this page's, because not every view wants that: the same
-- control is a viewer of models that stands still. README.md has the why and the controls.

local kStateBytes = 1024
local kLayout = 'v2'
local kModel = '/apps/dungeon_dice/res/die.mesh'
local kRadPerPx = math.pi / 400  -- 200 px of drag is a quarter of a turn
local kCheapMs = 100             -- two `du` closer than this are the same painting
local kSwipeGain = 0.8           -- pixels per millisecond to radians per millisecond
local kOmegaMax = 0.005          -- a frame of 170 ms turns 49 degrees at most
local kOmegaDecay = 0.0016       -- per millisecond: a fast roll lasts about a second and a half
local kOmegaMin = 0.0012         -- below this the die is slow enough for the last turn to the face
local kSpinMin = 0.0002          -- a drag slower than this does not spin
local kSpinMaxMs = 4000          -- the ceiling of a roll, whatever the velocity says
-- **The last turn is the brake**: its length follows how far the die still has to go, so a correction of ten degrees
-- takes a blink and one of sixty takes the time a die takes to stop. The curve is a smoothstep, which ends at rest.
local kSettleBaseMs = 240
local kSettleSpanMs = 340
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
  block:write(0, kLayout .. '\nfocus=back\nm=' .. table.concat(values, ' ') .. '\n')
  return true
end

local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
kProbe = asked:find('probe', 1, true) ~= nil

-- **The six faces of the die** in the die's own axes: the normal that points out of each one, and the two axes the pips are drawn
-- on, which are what make a landing have the pips upright. Opposite faces sum seven (3+4, 1+6, 2+5).
local kFaces = {
  { value = 3, n = { 1, 0, 0 }, ax = { 0, 0, -1 }, ay = { 0, 1, 0 } },
  { value = 4, n = { -1, 0, 0 }, ax = { 0, 0, 1 }, ay = { 0, 1, 0 } },
  { value = 1, n = { 0, 1, 0 }, ax = { 1, 0, 0 }, ay = { 0, 0, -1 } },
  { value = 6, n = { 0, -1, 0 }, ax = { 1, 0, 0 }, ay = { 0, 0, 1 } },
  { value = 2, n = { 0, 0, 1 }, ax = { 1, 0, 0 }, ay = { 0, 1, 0 } },
  { value = 5, n = { 0, 0, -1 }, ax = { -1, 0, 0 }, ay = { 0, 1, 0 } },
}

-- **The 24 orientations that put a face to the glass with its pips upright**: a roll ends in the nearest one, which is what makes the
-- die show a face and not a corner.
local kSnaps = {}
for _, face in ipairs(kFaces) do
  local ax, ay, n = face.ax, face.ay, face.n
  local neg_ax = { -ax[1], -ax[2], -ax[3] }
  local neg_ay = { -ay[1], -ay[2], -ay[3] }
  kSnaps[#kSnaps + 1] = { m = { ax, ay, n }, value = face.value }
  kSnaps[#kSnaps + 1] = { m = { ay, neg_ax, n }, value = face.value }
  kSnaps[#kSnaps + 1] = { m = { neg_ax, neg_ay, n }, value = face.value }
  kSnaps[#kSnaps + 1] = { m = { neg_ay, ax, n }, value = face.value }
end

local function nearest_snap(m)
  local best_m, best_value, best_score = nil, nil, -1e9
  for _, candidate in ipairs(kSnaps) do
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
  for _, face in ipairs(kFaces) do
    local n = apply(m, face.n)
    if n[3] > best_z then best_z, best_value = n[3], face.value end
  end
  if best_z >= kResultZ then return best_value end
  return nil
end

local W, H = 540, 960
local kLine4 = 28
local content_top = 104
local view = nil
local cube_x, cube_y, cube_side = 0, 0, 0
local widgets = {}
local rotation = load_rotation() or mul(turn_x(math.pi * 28 / 180), turn_y(-math.pi * 32 / 180))
local result = result_of(rotation)
local hint_widget = nil
local spinning = false
local settling = false
local settle_from, settle_to, settle_value = nil, nil, nil
local settle_start, settle_ms = 0, 300
local omega_x, omega_y = 0, 0
local spin_started, spin_last = 0, 0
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
  for _, face in ipairs(kFaces) do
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
  if kProbe and mode ~= 'du' and not spinning and not settling then
    console.print(string.format('[dungeon_dice] cube x=%d y=%d side=%d visible=%s result=%s', cube_x, cube_y, cube_side,
                                table.concat(visible_faces(), ','), (result ~= nil) and tostring(result) or '-'))
  end
end

local function update_hint()
  if hint_widget == nil then return end
  if spinning or settling then
    hint_widget.text = 'Rolling...'
  elseif result ~= nil then
    hint_widget.text = string.format('Result: %d. Swipe again', result)
  else
    hint_widget.text = 'Swipe to roll the die'
  end
  hint_widget:invalidate()
end

local function begin_settle()
  local snapped, value, score = nearest_snap(rotation)
  settle_from = rotation
  settle_to = snapped
  settle_value = value
  settle_start = sys.time_ms()
  -- The angle that is left comes from the score of the snap: the dot of two turns is `1 + 2 cos θ`, which is what makes the
  -- brake as long as the die needs and not a fixed time that is a blink for sixty degrees.
  local cos_angle = (score - 1) * 0.5
  if cos_angle > 1 then cos_angle = 1 elseif cos_angle < -1 then cos_angle = -1 end
  local angle = math.acos(cos_angle)
  settle_ms = kSettleBaseMs + kSettleSpanMs * (angle / math.pi)
  spinning = false
  settling = true
  dirty = false
  omega_x, omega_y = 0, 0
  -- The die comes back up and a little closer while it turns to the face that shows the value.
  move_scene(1, kFinalDrop, settle_ms)
  update_hint()
end

local function finish_settle(paint_it)
  rotation = settle_to
  settling = false
  result = settle_value
  update_hint()
  if paint_it then
    -- `gl16` erases the trace of the roll and lands on the tone without the flash of a `gc16`: the pose that stays is the only
    -- pass the person waits for after the roll, and it must be clean.
    paint('gl16', false)
  end
  save_rotation(rotation)
  last_cheap = sys.time_ms()
end

local function release_page()
  for _, widget in ipairs(widgets) do widget:release() end
  widgets = {}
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

  local hint_y = H - 16 - kLine4
  local body_h = hint_y - 8 - content_top
  if body_h < 80 then body_h = 80 end
  local side = math.min(W - 32, body_h)
  if side > 512 then side = 512 end
  if side < 80 then side = 80 end
  cube_side = side
  cube_x = math.floor((W - side) / 2)
  cube_y = content_top + math.floor((body_h - side) / 2)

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
    view.model = kModel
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

local function turn_by(dx, dy)
  if dx == 0 and dy == 0 then return end
  rotation = orthonormal(mul(mul(turn_x(dy * kRadPerPx), turn_y(dx * kRadPerPx)), rotation))
end

local function clamp(value, low, high)
  if value < low then return low end
  if value > high then return high end
  return value
end

-- A finger on the die takes it where it is: the roll stops, no value is claimed, and the size it has is kept until the next swipe
-- takes it down to the floor.
local function take_over()
  if spinning or settling then
    spinning, settling = false, false
    omega_x, omega_y = 0, 0
    result = nil
    move_scene(scene_zoom, scene_drop, 0)
    update_hint()
  end
end

while true do
  local gesture = touch.gesture()
  while gesture ~= nil do
    local kind = gesture.kind
    local gy = gesture.y or 0
    if kind == 'move' then
      if gy >= content_top then
        take_over()
        local dx = gesture.dx or 0
        local dy = gesture.dy or 0
        turn_by(dx, dy)
        moved_x = moved_x + dx
        moved_y = moved_y + dy
        dirty = true
      end
    elseif kind == 'drag' then
      -- The `drag` carries the whole travel and the `move`s already applied it: only the rest turns.
      if gy >= content_top then
        take_over()
        turn_by((gesture.dx or 0) - moved_x, (gesture.dy or 0) - moved_y)
        rotation = orthonormal(rotation)
        dirty = false
        result = nil

        -- The swipe leaves its speed behind: the die keeps turning around the same two screen axes and the decay brings it to
        -- rest. `held_ms` is the contact's own time, not the window the gesture waits to be said.
        local held = gesture.held_ms or 0
        if held < 1 then held = 1 end
        local vx = (gesture.dx or 0) / held
        local vy = (gesture.dy or 0) / held
        local ox = clamp(vy * kRadPerPx * kSwipeGain, -kOmegaMax, kOmegaMax)
        local oy = clamp(vx * kRadPerPx * kSwipeGain, -kOmegaMax, kOmegaMax)
        if math.abs(ox) < kSpinMin and math.abs(oy) < kSpinMin then
          begin_settle()
        else
          omega_x, omega_y = ox, oy
          spinning = true
          update_hint()
          if kProbe then console.print(string.format('[dungeon_dice] spin vx=%.3f vy=%.3f', vx, vy)) end
          -- The drop to the floor is short and the roll is the cheap two-ink pass: there is no clean frame between the finger and
          -- the inertia, and the hint waits for the value.
          move_scene(kFloorZoom, kFloorDrop, kFallMs)
          spin_started = sys.time_ms()
          spin_last = spin_started
          last_cheap = spin_started
        end
      end
      moved_x, moved_y = 0, 0
    elseif kind == 'tap' then
      if gy >= content_top then
        if spinning then
          begin_settle()
        elseif settling then
          finish_settle(true)
        end
      end
    end
    gesture = touch.gesture()
  end

  if spinning then
    local now = sys.time_ms()
    local dt = now - spin_last
    update_scene(now)
    if dt > 400 then
      -- A pause of the page is not a frame of the roll: the die lands where it is instead of taking a whole turn for the time the
      -- glass was somebody else's.
      begin_settle()
    elseif dt > 0 then
      rotation = orthonormal(mul(mul(turn_x(omega_x * dt), turn_y(omega_y * dt)), rotation))
      local decay = math.exp(-kOmegaDecay * dt)
      omega_x = omega_x * decay
      omega_y = omega_y * decay
      spin_last = now
      if (math.abs(omega_x) < kOmegaMin and math.abs(omega_y) < kOmegaMin) or (now - spin_started) >= kSpinMaxMs then
        begin_settle()
      elseif now - last_cheap >= kCheapMs and ui.idle() then
        paint('du', true)
        last_cheap = now
      end
    end
  elseif settling then
    local now = sys.time_ms()
    local t = (now - settle_start) / settle_ms
    if t >= 1 then
      finish_settle(true)
    else
      if t > 0 then
        local eased = t * t * (3 - 2 * t)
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
