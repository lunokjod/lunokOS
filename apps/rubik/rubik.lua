-- rubik: the 3x3x3 cube in the system's 3D view, turned with the finger and solved with the keys.
--
-- The cube is a `ui.view3d` model of 54 stickers, one for each face of the 26 cubies, and this page only keeps the
-- rotation of every cubie and writes the model of the state in its own ground. README.md has the why and the controls.

if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

local kPaper = 15
local kInk = 0
local kStateBytes = 1024
local kLayout = 'v1'
local kGameFile = 'game.txt'
local kMeshFile = 'cube.mesh'
local kRes = '/apps/rubik/res/'
local kRadPerPx = math.pi / 400
local kCheapMs = 100
local kAnimMs = 120
local kAnimAngles = { 30, 60 }
local kBlockStill = 3
local kBlockMoving = 6
local kScrambleMoves = 20
local kCubies = 26

local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
local kProbe = asked:find('probe', 1, true) ~= nil
local quiet_return = (app.args ~= nil) and (app.args.restore == true) and (app.args.quiet == true)

local kFaceOrder = { 'U', 'D', 'L', 'R', 'F', 'B' }

-- The six faces of a cubie: the normal, the right and the up of its sticker, and the four corners in reading order.
local kDirs = {
  U = { n = { 0, 1, 0 }, right = { 1, 0, 0 }, up = { 0, 0, -1 } },
  D = { n = { 0, -1, 0 }, right = { 1, 0, 0 }, up = { 0, 0, 1 } },
  L = { n = { -1, 0, 0 }, right = { 0, 0, 1 }, up = { 0, 1, 0 } },
  R = { n = { 1, 0, 0 }, right = { 0, 0, -1 }, up = { 0, 1, 0 } },
  F = { n = { 0, 0, 1 }, right = { 1, 0, 0 }, up = { 0, 1, 0 } },
  B = { n = { 0, 0, -1 }, right = { -1, 0, 0 }, up = { 0, 1, 0 } },
}

for _, name in ipairs(kFaceOrder) do
  local d = kDirs[name]
  local r, u = d.right, d.up
  d.corners = {
    { -r[1] + u[1], -r[2] + u[2], -r[3] + u[3] },
    { r[1] + u[1], r[2] + u[2], r[3] + u[3] },
    { r[1] - u[1], r[2] - u[2], r[3] - u[3] },
    { -r[1] - u[1], -r[2] - u[2], -r[3] - u[3] },
  }
end

local kTexture = {
  U = kRes .. 'u.ics',
  D = kRes .. 'd.ics',
  L = kRes .. 'l.ics',
  R = kRes .. 'r.ics',
  F = kRes .. 'f.ics',
  B = kRes .. 'b.ics',
}

local kNormalFace = {}
for _, name in ipairs(kFaceOrder) do
  local n = kDirs[name].n
  kNormalFace[n[1] * 9 + n[2] * 3 + n[3]] = name
end

local kCenters = {}
local kStickerCubie = {}
local kStickerColor = {}
local kStickerSuffix = {}
local sticker_count = 0
local cubie_count = 0
for x = -1, 1 do
  for y = -1, 1 do
    for z = -1, 1 do
      if x ~= 0 or y ~= 0 or z ~= 0 then
        cubie_count = cubie_count + 1
        kCenters[#kCenters + 1] = x
        kCenters[#kCenters + 1] = y
        kCenters[#kCenters + 1] = z
        for _, name in ipairs(kFaceOrder) do
          local n = kDirs[name].n
          if x * n[1] + y * n[2] + z * n[3] == 1 then
            sticker_count = sticker_count + 1
            local base = (sticker_count - 1) * 4
            kStickerCubie[sticker_count] = cubie_count
            kStickerColor[sticker_count] = name
            kStickerSuffix[sticker_count] = string.format('f %s %d/1 %d/2 %d/3 %d/4', kTexture[name], base + 1,
              base + 2, base + 3, base + 4)
          end
        end
      end
    end
  end
end

local kIdentity = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }

local function identity_mats()
  local out = {}
  for i = 1, kCubies do
    local base = (i - 1) * 9
    for j = 1, 9 do out[base + j] = kIdentity[j] end
  end
  return out
end

local function transpose9(m)
  return { m[1], m[4], m[7], m[2], m[5], m[8], m[3], m[6], m[9] }
end

local function axis_matrix(axis, angle)
  local c, s = math.cos(angle), math.sin(angle)
  if axis == 1 then return { 1, 0, 0, 0, c, -s, 0, s, c } end
  if axis == 2 then return { c, 0, s, 0, 1, 0, -s, 0, c } end
  return { c, -s, 0, s, c, 0, 0, 0, 1 }
end

-- A face move clockwise looking at the face from outside, its layer, and the sign of the clock around the axis.
local kMoves = {
  U = { axis = 2, layer = 1, sign = -1, m = { 0, 0, -1, 0, 1, 0, 1, 0, 0 } },
  D = { axis = 2, layer = -1, sign = 1, m = { 0, 0, 1, 0, 1, 0, -1, 0, 0 } },
  L = { axis = 1, layer = -1, sign = 1, m = { 1, 0, 0, 0, 0, -1, 0, 1, 0 } },
  R = { axis = 1, layer = 1, sign = -1, m = { 1, 0, 0, 0, 0, 1, 0, -1, 0 } },
  F = { axis = 3, layer = 1, sign = -1, m = { 0, 1, 0, -1, 0, 0, 0, 0, 1 } },
  B = { axis = 3, layer = -1, sign = 1, m = { 0, -1, 0, 1, 0, 0, 0, 0, 1 } },
}
for _, mv in pairs(kMoves) do mv.inv = transpose9(mv.m) end

local kCutSigns = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } }

local mats = identity_mats()
local history = ''

local function apply_move(face, dir)
  local mv = kMoves[face]
  local m = (dir > 0) and mv.m or mv.inv
  local a1, a2, a3, a4, a5, a6, a7, a8, a9 = m[1], m[2], m[3], m[4], m[5], m[6], m[7], m[8], m[9]
  for i = 1, kCubies do
    local cb = (i - 1) * 3
    local cx, cy, cz = kCenters[cb + 1], kCenters[cb + 2], kCenters[cb + 3]
    local b = (i - 1) * 9
    local r1, r2, r3 = mats[b + 1], mats[b + 2], mats[b + 3]
    local r4, r5, r6 = mats[b + 4], mats[b + 5], mats[b + 6]
    local r7, r8, r9 = mats[b + 7], mats[b + 8], mats[b + 9]
    local wx = r1 * cx + r2 * cy + r3 * cz
    local wy = r4 * cx + r5 * cy + r6 * cz
    local wz = r7 * cx + r8 * cy + r9 * cz
    local coord = (mv.axis == 1) and wx or ((mv.axis == 2) and wy or wz)
    if coord == mv.layer then
      mats[b + 1] = a1 * r1 + a2 * r4 + a3 * r7
      mats[b + 2] = a1 * r2 + a2 * r5 + a3 * r8
      mats[b + 3] = a1 * r3 + a2 * r6 + a3 * r9
      mats[b + 4] = a4 * r1 + a5 * r4 + a6 * r7
      mats[b + 5] = a4 * r2 + a5 * r5 + a6 * r8
      mats[b + 6] = a4 * r3 + a5 * r6 + a6 * r9
      mats[b + 7] = a7 * r1 + a8 * r4 + a9 * r7
      mats[b + 8] = a7 * r2 + a8 * r5 + a9 * r8
      mats[b + 9] = a7 * r3 + a8 * r6 + a9 * r9
    end
  end
end

local function is_solved()
  for s = 1, sticker_count do
    local b = (kStickerCubie[s] - 1) * 9
    local d = kDirs[kStickerColor[s]]
    local nx = mats[b + 1] * d.n[1] + mats[b + 2] * d.n[2] + mats[b + 3] * d.n[3]
    local ny = mats[b + 4] * d.n[1] + mats[b + 5] * d.n[2] + mats[b + 6] * d.n[3]
    local nz = mats[b + 7] * d.n[1] + mats[b + 8] * d.n[2] + mats[b + 9] * d.n[3]
    if kStickerColor[s] ~= kNormalFace[nx * 9 + ny * 3 + nz] then return false end
  end
  return true
end

local function reset_cube()
  mats = identity_mats()
  history = ''
end

local function scramble_cube()
  mats = identity_mats()
  history = ''
  local last = ''
  for _ = 1, kScrambleMoves do
    local face = kFaceOrder[math.random(#kFaceOrder)]
    while face == last do
      face = kFaceOrder[math.random(#kFaceOrder)]
    end
    last = face
    apply_move(face, (math.random(2) == 1) and 1 or -1)
  end
  if is_solved() then apply_move('U', 1) end
end

local function ground()
  local folder = fs.data()
  if folder ~= nil then pcall(fs.mkdir, folder) end
  return folder
end

local function read_lines(text)
  local lines = {}
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do lines[#lines + 1] = line end
  return lines
end

local function rotation_ok(m, base)
  for r = 0, 2 do
    local a = m[base + r * 3 + 1]
    local b = m[base + r * 3 + 2]
    local c = m[base + r * 3 + 3]
    if math.abs(a) + math.abs(b) + math.abs(c) ~= 1 then return false end
  end
  for c = 1, 3 do
    local a = m[base + c]
    local b = m[base + c + 3]
    local d = m[base + c + 6]
    if math.abs(a) + math.abs(b) + math.abs(d) ~= 1 then return false end
  end
  local a, b, c = m[base + 1], m[base + 2], m[base + 3]
  local d, e, f = m[base + 4], m[base + 5], m[base + 6]
  local g, h, i = m[base + 7], m[base + 8], m[base + 9]
  return a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g) == 1
end

local function load_game()
  local text = fs.read(fs.data(kGameFile))
  if type(text) ~= 'string' or text == '' then return false end
  local lines = read_lines(text)
  if lines[1] ~= 'v1' then return false end
  local encoded = lines[2] and lines[2]:match('^mats=([012]+)$')
  if encoded == nil or #encoded ~= kCubies * 9 then return false end
  local loaded = {}
  for i = 1, kCubies * 9 do
    local ch = encoded:sub(i, i)
    loaded[i] = (ch == '2') and -1 or ((ch == '1') and 1 or 0)
  end
  for i = 1, kCubies do
    if not rotation_ok(loaded, (i - 1) * 9) then return false end
  end
  local hist = lines[3] and lines[3]:match('^history=([UDLRFBudlrfb]*)$')
  if hist == nil then return false end
  mats = loaded
  history = hist
  return true
end

local function save_game()
  local chars = {}
  for i = 1, kCubies * 9 do
    local v = mats[i]
    chars[i] = (v < 0) and '2' or ((v > 0) and '1' or '0')
  end
  local body = 'v1\nmats=' .. table.concat(chars) .. '\nhistory=' .. history .. '\n'
  local ok, why = fs.write(fs.data(kGameFile), body)
  if ok == nil then
    console.print('[rubik] the game was not saved: ' .. tostring(why and why.code or why))
    return false
  end
  return true
end

local kHalfText = { [-3] = '-1.5', [-1] = '-0.5', [1] = '0.5', [3] = '1.5' }
local kHalfIndex = { [-3] = 0, [-1] = 1, [1] = 2, [3] = 3 }
local kVertexLine = {}
for ix = 0, 3 do
  local xs = kHalfText[-3 + ix * 2]
  for iy = 0, 3 do
    local ys = kHalfText[-3 + iy * 2]
    for iz = 0, 3 do
      local zs = kHalfText[-3 + iz * 2]
      kVertexLine[ix * 16 + iy * 4 + iz + 1] = 'v ' .. xs .. ' ' .. ys .. ' ' .. zs
    end
  end
end

local function model_text()
  local lines = { 'V3D1' }
  local n = 1
  for s = 1, sticker_count do
    local ci = kStickerCubie[s]
    local cb = (ci - 1) * 3
    local cx, cy, cz = kCenters[cb + 1], kCenters[cb + 2], kCenters[cb + 3]
    local d = kDirs[kStickerColor[s]]
    local nx2 = 2 * cx + d.n[1]
    local ny2 = 2 * cy + d.n[2]
    local nz2 = 2 * cz + d.n[3]
    local mb = (ci - 1) * 9
    local m1, m2, m3 = mats[mb + 1], mats[mb + 2], mats[mb + 3]
    local m4, m5, m6 = mats[mb + 4], mats[mb + 5], mats[mb + 6]
    local m7, m8, m9 = mats[mb + 7], mats[mb + 8], mats[mb + 9]
    local corners = d.corners
    for k = 1, 4 do
      local o = corners[k]
      local px = nx2 + o[1]
      local py = ny2 + o[2]
      local pz = nz2 + o[3]
      local tx = m1 * px + m2 * py + m3 * pz
      local ty = m4 * px + m5 * py + m6 * pz
      local tz = m7 * px + m8 * py + m9 * pz
      n = n + 1
      lines[n] = kVertexLine[kHalfIndex[tx] * 16 + kHalfIndex[ty] * 4 + kHalfIndex[tz] + 1]
    end
  end
  lines[n + 1] = 't 0 0'
  lines[n + 2] = 't 1 0'
  lines[n + 3] = 't 1 1'
  lines[n + 4] = 't 0 1'
  n = n + 4
  for s = 1, sticker_count do
    n = n + 1
    lines[n] = kStickerSuffix[s]
  end
  return table.concat(lines, '\n') .. '\n'
end

local function model_text_animated(face, dir, angle_deg)
  local mv = kMoves[face]
  local turn = axis_matrix(mv.axis, math.rad(mv.sign * dir * angle_deg))
  local tmp = {}
  for i = 1, kCubies * 9 do tmp[i] = mats[i] end
  for i = 1, kCubies do
    local cb = (i - 1) * 3
    local cx, cy, cz = kCenters[cb + 1], kCenters[cb + 2], kCenters[cb + 3]
    local b = (i - 1) * 9
    local r1, r2, r3 = mats[b + 1], mats[b + 2], mats[b + 3]
    local r4, r5, r6 = mats[b + 4], mats[b + 5], mats[b + 6]
    local r7, r8, r9 = mats[b + 7], mats[b + 8], mats[b + 9]
    local wx = r1 * cx + r2 * cy + r3 * cz
    local wy = r4 * cx + r5 * cy + r6 * cz
    local wz = r7 * cx + r8 * cy + r9 * cz
    local coord = (mv.axis == 1) and wx or ((mv.axis == 2) and wy or wz)
    if coord == mv.layer then
      tmp[b + 1] = turn[1] * r1 + turn[2] * r4 + turn[3] * r7
      tmp[b + 2] = turn[1] * r2 + turn[2] * r5 + turn[3] * r8
      tmp[b + 3] = turn[1] * r3 + turn[2] * r6 + turn[3] * r9
      tmp[b + 4] = turn[4] * r1 + turn[5] * r4 + turn[6] * r7
      tmp[b + 5] = turn[4] * r2 + turn[5] * r5 + turn[6] * r8
      tmp[b + 6] = turn[4] * r3 + turn[5] * r6 + turn[6] * r9
      tmp[b + 7] = turn[7] * r1 + turn[8] * r4 + turn[9] * r7
      tmp[b + 8] = turn[7] * r2 + turn[8] * r5 + turn[9] * r8
      tmp[b + 9] = turn[7] * r3 + turn[8] * r6 + turn[9] * r9
    end
  end

  local lines = { 'V3D1' }
  local n = 1
  for s = 1, sticker_count do
    local ci = kStickerCubie[s]
    local cb = (ci - 1) * 3
    local cx, cy, cz = kCenters[cb + 1], kCenters[cb + 2], kCenters[cb + 3]
    local d = kDirs[kStickerColor[s]]
    local nx2 = 2 * cx + d.n[1]
    local ny2 = 2 * cy + d.n[2]
    local nz2 = 2 * cz + d.n[3]
    local mb = (ci - 1) * 9
    local m1, m2, m3 = tmp[mb + 1], tmp[mb + 2], tmp[mb + 3]
    local m4, m5, m6 = tmp[mb + 4], tmp[mb + 5], tmp[mb + 6]
    local m7, m8, m9 = tmp[mb + 7], tmp[mb + 8], tmp[mb + 9]
    local corners = d.corners
    for k = 1, 4 do
      local o = corners[k]
      local px = nx2 + o[1]
      local py = ny2 + o[2]
      local pz = nz2 + o[3]
      local tx = (m1 * px + m2 * py + m3 * pz) * 0.5
      local ty = (m4 * px + m5 * py + m6 * pz) * 0.5
      local tz = (m7 * px + m8 * py + m9 * pz) * 0.5
      n = n + 1
      lines[n] = string.format('v %.2f %.2f %.2f', tx, ty, tz)
    end
  end

  -- The two cut planes close the moving slab and the rest of the cube while the layer turns.
  local cut = 0.5 * mv.layer
  for k = 1, 4 do
    local o = kCutSigns[k]
    local x, y, z
    if mv.axis == 1 then
      x, y, z = cut, 1.5 * o[1], 1.5 * o[2]
    elseif mv.axis == 2 then
      x, y, z = 1.5 * o[1], cut, 1.5 * o[2]
    else
      x, y, z = 1.5 * o[1], 1.5 * o[2], cut
    end
    n = n + 1
    lines[n] = string.format('v %.2f %.2f %.2f', x, y, z)
  end
  for k = 1, 4 do
    local o = kCutSigns[k]
    local x, y, z
    if mv.axis == 1 then
      x, y, z = cut, 1.5 * o[1], 1.5 * o[2]
    elseif mv.axis == 2 then
      x, y, z = 1.5 * o[1], cut, 1.5 * o[2]
    else
      x, y, z = 1.5 * o[1], 1.5 * o[2], cut
    end
    local tx = turn[1] * x + turn[2] * y + turn[3] * z
    local ty = turn[4] * x + turn[5] * y + turn[6] * z
    local tz = turn[7] * x + turn[8] * y + turn[9] * z
    n = n + 1
    lines[n] = string.format('v %.2f %.2f %.2f', tx, ty, tz)
  end

  lines[n + 1] = 't 0 0'
  lines[n + 2] = 't 1 0'
  lines[n + 3] = 't 1 1'
  lines[n + 4] = 't 0 1'
  n = n + 4
  for s = 1, sticker_count do
    n = n + 1
    lines[n] = kStickerSuffix[s]
  end
  n = n + 1
  lines[n] = 'f - 217/1 218/2 219/3 220/4'
  n = n + 1
  lines[n] = 'f - 221/1 222/2 223/3 224/4'
  return table.concat(lines, '\n') .. '\n'
end

local function put_model(text, compare)
  local path = fs.data(kMeshFile)
  if compare then
    local old = fs.read(path)
    if old == text then return true end
  end
  local ok, why = fs.write(path, text)
  if ok == nil then
    console.print('[rubik] the model was not written: ' .. tostring(why and why.code or why))
    return false
  end
  return true
end

local function write_model(force)
  return put_model(model_text(), not force)
end

-- The view's own orientation, dragged with the finger (docs/30, dungeon_dice does the same).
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

local dir = 1
local focus_id = 'U'
local rotation = nil

local function load_state()
  local block = the_state()
  if block == nil then return end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first, rest = body:match('^([^\n]*)\n(.*)$')
  if first ~= kLayout then return end
  local line = rest:match('m=([^\n]*)')
  if line ~= nil then
    local m = read_matrix(line)
    if m ~= nil then rotation = orthonormal(m) end
  end
  local d = tonumber(rest:match('dir=([%+%-]?%d+)') or '')
  dir = (d == -1) and -1 or 1
  local f = rest:match('focus=([%w_]+)')
  if f ~= nil then focus_id = f end
end

local function save_state()
  local block = the_state()
  if block == nil then return false end
  local values = {}
  for i = 1, 3 do
    for j = 1, 3 do values[#values + 1] = string.format('%.6f', rotation[i][j]) end
  end
  block:clear()
  block:write(0, kLayout .. '\nm=' .. table.concat(values) .. '\ndir=' .. tostring(dir) .. '\nfocus=' .. focus_id .. '\n')
  return true
end

local function note_focus(id)
  if focus_id == id then return end
  focus_id = id
  save_state()
end

local W, H = 540, 960
local kLine4 = 28
local widgets = {}
local controls = {}
local view = nil
local cube_x, cube_y, cube_side = 0, 0, 0
local status_ctl, dir_ctl, undo_ctl = nil, nil, nil
local wanted = nil
local anim = nil
local last_frame_ms = 0
local turn_numbers = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }

local function status_text()
  if is_solved() then
    local n = #history
    if n == 0 then return 'Tap New scramble' end
    if n == 1 then return 'Solved in 1 move!' end
    return string.format('Solved in %d moves!', n)
  end
  return string.format('Moves: %d', #history)
end

local function probe_state()
  if not kProbe then return end
  console.print(string.format('[rubik] state moves=%d solved=%d dir=%s', #history, is_solved() and 1 or 0,
    (dir > 0) and 'CW' or 'CCW'))
end

local function update_controls()
  if status_ctl ~= nil then
    local word = status_text()
    if status_ctl.text ~= word then status_ctl.text = word end
  end
  if dir_ctl ~= nil then
    local word = (dir > 0) and 'CW' or 'CCW'
    if dir_ctl.title ~= word then dir_ctl.title = word end
  end
  if undo_ctl ~= nil then
    local off = (#history == 0)
    if undo_ctl.disabled ~= off then undo_ctl.disabled = off end
  end
end

local function paint(mode, fast)
  if view == nil then return nil end
  for i = 1, 3 do
    local row = rotation[i]
    local base = (i - 1) * 3
    turn_numbers[base + 1] = row[1]
    turn_numbers[base + 2] = row[2]
    turn_numbers[base + 3] = row[3]
  end
  view.block = fast and kBlockMoving or kBlockStill
  view:invalidate()
  return ui.present(mode)
end

local function reload_view()
  if view == nil then return end
  view:forget()
  if not view:load() then console.print('[rubik] the model did not load: ' .. tostring(view.error)) end
  view:invalidate()
end

local function after_change(action, used_dir)
  if kProbe then
    if action.kind == 'face' then
      local d = used_dir or dir
      console.print(string.format('[rubik] turn %s %s', action.face, (d > 0) and 'CW' or 'CCW'))
    else
      console.print('[rubik] ' .. action.kind)
    end
  end
  if write_model(true) then reload_view() end
  update_controls()
  save_game()
  save_state()
  probe_state()
  paint('gl16', false)
end

local function show_anim_frame()
  if anim == nil or view == nil then return end
  local angle = kAnimAngles[anim.frame]
  put_model(model_text_animated(anim.face, anim.dir, angle), false)
  reload_view()
  if kProbe then
    console.print(string.format('[rubik] frame %s %d vertices=%d faces=%d', anim.face, angle, view.vertices or 0,
      view.faces or 0))
  end
  anim.shown = false
  if paint('du', true) ~= nil then
    anim.shown = true
    last_frame_ms = sys.time_ms()
  end
end

local function start_anim(face, dir, action)
  anim = { face = face, dir = dir, action = action, frame = 1, shown = false }
  show_anim_frame()
end

local function finish_anim()
  local a = anim
  anim = nil
  apply_move(a.face, a.dir)
  if a.action.kind == 'undo' then
    history = history:sub(1, -2)
  else
    history = history .. ((a.dir > 0) and a.face or a.face:lower())
  end
  after_change(a.action, a.dir)
end

local function make_key(id, x, y, w, h, title, scale, action)
  local b = ui.button(w, h)
  if b == nil then return nil end
  b.title = title
  b.scale = scale
  b.color = kInk
  b.background = kPaper
  b.on_click = function() wanted = action end
  b.on_focus = function() note_focus(id) end
  b:place(x, y)
  widgets[#widgets + 1] = b
  controls[id] = b
  if kProbe then
    console.print(string.format('[rubik] key %s x=%d y=%d w=%d h=%d', id, x, y, w, h))
  end
  return b
end

local function release_page()
  for _, widget in ipairs(widgets) do widget:release() end
  widgets = {}
  controls = {}
  status_ctl, dir_ctl, undo_ctl = nil, nil, nil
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

  ui.clear(kPaper)

  local back = ui.button(84, 84)
  if back ~= nil then
    back.icon = 'back'
    back.on_click = function() wanted = { kind = 'back' } end
    back.on_focus = function() note_focus('back') end
    back:place(16, 12)
    widgets[#widgets + 1] = back
    controls.back = back
    if kProbe then console.print('[rubik] key back x=16 y=12 w=84 h=84') end
  end

  local title = ui.label(W - 16 - 84 - 12 - 16, 84)
  if title ~= nil then
    title.text = 'Rubik'
    title.scale = 5
    title.align = 'left'
    title.valign = 'middle'
    title.color = kInk
    title.background = kPaper
    title:place(16 + 84 + 12, 12)
    widgets[#widgets + 1] = title
  end

  status_ctl = ui.label(W - 32, kLine4)
  if status_ctl ~= nil then
    status_ctl.scale = 4
    status_ctl.align = 'center'
    status_ctl.valign = 'middle'
    status_ctl.color = kInk
    status_ctl.background = kPaper
    status_ctl:place(16, 104)
    widgets[#widgets + 1] = status_ctl
  end

  local controls_h = 3 * 84 + 2 * 12
  local controls_top = H - 16 - controls_h
  local cube_top = 104 + kLine4 + 8
  local avail_h = controls_top - 12 - cube_top
  if avail_h < 80 then avail_h = 80 end
  local side = math.min(W - 32, avail_h)
  if side > 512 then side = 512 end
  if side < 80 then side = 80 end
  cube_side = side
  cube_x = math.floor((W - side) / 2)
  cube_y = cube_top + math.floor((avail_h - side) / 2)

  view = ui.view3d(cube_side, cube_side)
  if view ~= nil then
    view.model = fs.data(kMeshFile)
    view.zoom = 1
    view.camera = 3.5
    view.shift_x = 0
    view.shift_y = 0
    view.paper = kPaper
    view.ink = kInk
    view.edges = true
    view.block = kBlockStill
    view.rotation = turn_numbers
    view:place(cube_x, cube_y)
    if not view:load() then
      console.print('[rubik] the model did not load: ' .. tostring(view.error))
    end
    if kProbe then
      console.print(string.format('[rubik] cube x=%d y=%d side=%d', cube_x, cube_y, cube_side))
      console.print(string.format('[rubik] model vertices=%d faces=%d textures=%d', view.vertices or 0, view.faces or 0,
        view.textures or 0))
    end
  end

  local face_gap = 8
  local face_w = math.floor((W - 32 - 5 * face_gap) / 6)
  local face_y = controls_top
  for i, face in ipairs(kFaceOrder) do
    local x = 16 + (i - 1) * (face_w + face_gap)
    make_key(face, x, face_y, face_w, 84, face, 5, { kind = 'face', face = face })
  end

  local row2_y = controls_top + 84 + 12
  local action_gap = 12
  local action_w = math.floor((W - 32 - 2 * action_gap) / 3)
  dir_ctl = make_key('dir', 16, row2_y, action_w, 84, (dir > 0) and 'CW' or 'CCW', 4, { kind = 'dir' })
  undo_ctl = make_key('undo', 16 + action_w + action_gap, row2_y, action_w, 84, 'Undo', 4, { kind = 'undo' })
  make_key('reset', 16 + 2 * (action_w + action_gap), row2_y, action_w, 84, 'Reset', 4, { kind = 'reset' })

  local new_y = row2_y + 84 + 12
  make_key('new', 16, new_y, W - 32, 84, 'New scramble', 4, { kind = 'scramble' })

  update_controls()

  local focused = controls[focus_id]
  if focused == nil or focused.disabled == true then
    focused = controls.U
    if focused ~= nil then focus_id = 'U' end
  end
  if focused ~= nil then ui.focus(focused) end
  if kProbe then probe_state() end
end

local function do_action(action)
  local kind = action.kind
  if kind == 'back' then
    app.exit()
  elseif kind == 'face' then
    start_anim(action.face, dir, action)
  elseif kind == 'dir' then
    dir = -dir
    save_state()
    update_controls()
    if kProbe then console.print('[rubik] dir') end
    probe_state()
    ui.present('gl16')
  elseif kind == 'undo' then
    if #history > 0 then
      local ch = history:sub(-1)
      local face = ch:upper()
      start_anim(face, (ch == face) and -1 or 1, action)
    end
  elseif kind == 'reset' then
    reset_cube()
    after_change(action)
  elseif kind == 'scramble' then
    scramble_cube()
    after_change(action)
  end
end

local function on_cube(x, y)
  return view ~= nil and x >= cube_x and x < cube_x + cube_side and y >= cube_y and y < cube_y + cube_side
end

local function turn_by(dx, dy, state)
  if dx == 0 and dy == 0 then return end
  rotation = orthonormal(mul(mul(turn_x(dy * kRadPerPx), turn_y(dx * kRadPerPx)), rotation))
  state.rotated = true
end

local function boot()
  ground()
  load_game()
  load_state()
  if rotation == nil then
    rotation = orthonormal(mul(turn_x(math.pi * 28 / 180), turn_y(-math.pi * 32 / 180)))
  end
  write_model(false)
  build_page()
  save_state()
  if quiet_return then
    quiet_return = false
    ui.forget_damage()
    if kProbe then console.print('[rubik] quiet return: the page is composed and not presented') end
  else
    paint('gc16', false)
  end
end

boot()

function on_pause() save_game(); save_state() end
function on_save() save_game(); save_state() end
function on_close()
  save_game()
  save_state()
  if view ~= nil then view:forget() end
end

local on_the_cube = nil
local moved_x, moved_y = 0, 0
local dirty = false
local want_clean = false
local last_cheap = 0
local drag_state = { rotated = false }

while true do
  local caps = ui.caps()
  if caps.width ~= W or caps.height ~= H then
    if anim ~= nil then
      anim = nil
      write_model(true)
    end
    W, H = caps.width, caps.height
    build_page()
    paint('gc16', false)
  end

  if wanted ~= nil and (anim == nil or wanted.kind == 'back') then
    local action = wanted
    wanted = nil
    do_action(action)
  end

  local gesture = touch.gesture()
  while gesture ~= nil do
    if anim == nil then
      local kind = gesture.kind
      local gx = gesture.x or 0
      local gy = gesture.y or 0
      if kind == 'move' then
        local dx = gesture.dx or 0
        local dy = gesture.dy or 0
        if on_the_cube == nil then
          on_the_cube = on_cube(gx - dx, gy - dy)
        end
        if on_the_cube then
          turn_by(dx, dy, drag_state)
          moved_x = moved_x + dx
          moved_y = moved_y + dy
          dirty = true
        end
      elseif kind == 'drag' then
        on_the_cube = on_cube(gx, gy)
        if on_the_cube then
          turn_by((gesture.dx or 0) - moved_x, (gesture.dy or 0) - moved_y, drag_state)
          rotation = orthonormal(rotation)
          if drag_state.rotated then want_clean = true end
        end
        moved_x, moved_y = 0, 0
        on_the_cube = nil
        drag_state.rotated = false
        dirty = false
      else
        on_the_cube = nil
      end
    end
    gesture = touch.gesture()
  end

  if anim == nil and want_clean then
    want_clean = false
    paint('gl16', false)
    save_state()
  end

  if anim == nil and dirty then
    local now = sys.time_ms()
    if now - last_cheap >= kCheapMs and ui.idle() then
      paint('du', true)
      last_cheap = now
      dirty = false
    end
  end

  if anim ~= nil then
    local now = sys.time_ms()
    if ui.idle() then
      if not anim.shown then
        if paint('du', true) ~= nil then
          anim.shown = true
          last_frame_ms = now
        end
      elseif now - last_frame_ms >= kAnimMs then
        if anim.frame < #kAnimAngles then
          anim.frame = anim.frame + 1
          show_anim_frame()
        else
          finish_anim()
        end
      end
    end
  end

  sys.delay(20):await()
end
