-- images: a picture on the whole glass, and the ones beside it (0.192.27).
--
-- **This app does not walk the disk** (the owner: *«Do not make an explorer inside the image viewer app! we already have "Files" for that»*):
-- the tree is `Files`'s and here there is only the glass a picture deserves. It opens **with a file** —`open png /sd/foto.png`,
-- `run images /sd/foto.png` or a row of `Files`— and what it does is show it whole, at the biggest size that keeps its shape, and
-- **the sides of the glass pass to the one at the side of the same folder**, which is what the PaperOS viewer did when it opened
-- with a path (docs/45):
--
--   - a tap on the third part of the left or of the right, or a drag of sixty pixels to one side, passes to the one before or
--     to the next one;
--   - the middle of the glass hides and shows again the foot, which is what leaves the photo alone;
--   - and the way out is the system's: the cross of the card of the bar, the pinch from big to small and the three keys.
--
-- **The formats are the kernel's and not a list of mine** (docs/30): `ui.image` reads PNG, JPEG, BMP, GIF (the first picture),
-- ICO, the netpbm family and the system's `ICS1` cache, and what it does not read is said with the reason on the page instead of leaving it
-- blank. A format that reaches the system arrives here by itself.

local view = ui.caps()

-- A step of the face is eleven pixels of line with the bold face of the disk and seven with the table of the flash, so
-- the sizes are asked in pixels and the face answers with the steps it has (0.121.0, docs/30).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end

  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end

  return scale
end

local kSmall = scale_for(30)
local kMargin = 12
local kFootH = 2 * 30 + 10 -- the two lines of the bottom, which is the room the picture does not have
local kPictureMode = 'gc16' -- a photograph is sixteen tones and a clean: `du` is text and menus (docs/50)
local kTextMode = 'gld16'
local kSwipe = 60           -- the same number as the paper's viewer: less than this is a finger that has moved

-- ---------------------------------------------------------------- the shape of the view (`state`, docs/30)

local kStateBytes = 512
local kLayout = 'v1'
local state_block = nil

local function the_state()
  -- **A block the system has taken back cannot be used** (0.192.55): the session blocks are the first thing the allocator
  -- gives back when the memory is short, and every call on one that is gone raises `the session memory was given back`, which ends
  -- the app. It is asked again —that is what the contract says an app must do— and if there is no room the page is built as if it
  -- were the first time (docs/30, docs/75).
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function escape(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\n', '\\n'))
end

local function unescape(text)
  return (text:gsub('\\(.)', function(c) return (c == 'n') and '\n' or c end))
end

local function save_state(now)
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'folder', 'picture' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. escape(now[key]) end
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  -- **The block is bigger than what is written into it**: what is behind is the zero the kernel made it with, and a line
  -- with zeros at the back is not a value (docs/30).
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now = {}
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = unescape(value) end
    end
  end
  if first then return nil end
  return now
end

local saved = load_state() or {}
local shape = { folder = saved.folder or '', picture = saved.picture or '' }

-- ---------------------------------------------------------------- the pictures of a folder

local pictures = {}   -- the pictures of the folder, by name: {name, path, format, w, h}
local at_index = 0    -- which one is on the glass (0 = none)
local showing_the_foot = true

local function name_of(path)
  return path:match('([^/]+)$') or path
end

local function folder_of(path)
  local folder = path:match('^(.*)/[^/]+$') or '/'
  if folder == '' then folder = '/' end
  return folder
end

local function join(folder, name)
  if folder == '/' then return '/' .. name end
  return folder .. '/' .. name
end

-- **A file is a picture if the system can tell its format**: that is the whole test, and it is why this app carries no
-- table of extensions that could fall behind the decoders (docs/30).
local function picture_of(path)
  local info = ui.image_info(path)
  if info == nil or info.width == nil or info.height == nil then return nil end

  return info
end

local function by_name(a, b)
  local left, right = a.name:lower(), b.name:lower()
  if left == right then return a.name < b.name end
  return left < right
end

-- **The pictures of the folder, and that is that** (docs/45): the folders are not read and the names that begin with a dot are not
-- listed —the `.cache.ics` of a thumbnail beside the picture it belongs to is not a picture a person asked for.
local function read_the_neighbours(folder)
  pictures = {}
  local entries = fs.list(folder) or {}
  for i = 1, #entries do
    local entry = entries[i]
    local name = entry.name
    if name ~= nil and name:sub(1, 1) ~= '.' and entry.type ~= 'dir' then
      local path = join(folder, name)
      local info = picture_of(path)
      if info ~= nil then
        pictures[#pictures + 1] = { name = name, path = path, format = info.format or '', w = info.width,
                                    h = info.height }
      end
    end
  end
  table.sort(pictures, by_name)
end

-- ---------------------------------------------------------------- the page

local show_picture, step_picture

local function say_the_page()
  -- **The page is washed before anything is put on it** (docs/30, docs/50): the picture covers the glass and the ink of the page
  -- before it has to go away whole.
  ui.clear(15)
end

-- **A sentence instead of a blank page** when the app opens with no file: this app does not walk the disk —`Files`
-- does that— so what it says is how to get here with one (docs/30, docs/40). Two lines, because a single one oversteps
-- the width of the glass in the system's face.
local function build_nothing()
  say_the_page()
  pictures = {}
  at_index = 0
  ui.title('Images')

  local scale = kSmall
  local first = 'Open a picture from Files,'
  local second = 'or run images <path>.'
  local step = ui.line_height(scale)
  local top = math.floor((view.height - 2 * step) / 2)
  local one = math.floor((view.width - ui.text_width(first, scale)) / 2)
  local two = math.floor((view.width - ui.text_width(second, scale)) / 2)
  ui.text(one, top, first, scale, 0, kTextMode)
  ui.text(two, top + step + 8, second, scale, 0, kTextMode)
  ui.present('gc16')
  console.print('images: no file, nothing to show')
end

-- **The picture, whole and scaled to what fits**: the box is the page above the line of the bottom and the picture keeps its
-- shape —a photograph stretched to the glass is a photograph nobody recognises—. **A whole factor when it grows** (the paper's
-- icons) **and the nearest one when it shrinks**: `ui.image` does not interpolate and there is no need for it with sixteen tones (docs/30).
show_picture = function(path)
  if path == nil or path == '' then
    build_nothing()
    return
  end

  local folder = folder_of(path)
  if folder ~= shape.folder or #pictures == 0 then
    shape.folder = folder
    read_the_neighbours(folder)
  end

  at_index = 0
  for i = 1, #pictures do
    if pictures[i].path == path then at_index = i end
  end
  if at_index == 0 then
    -- **A file the folder does not have is a file that is not there**: the list of the neighbours is the folder's, and a path
    -- that came from outside has to be one of them or there is nothing to pass to (docs/30).
    local info = picture_of(path)
    if info == nil then
      console.print('images: ' .. path .. ' is not a picture this system reads')
      build_nothing()
      return
    end
    pictures[1] = { name = name_of(path), path = path, format = info.format or '', w = info.width, h = info.height }
    at_index = 1
  end

  local one = pictures[at_index]
  say_the_page()
  ui.title(one.name)

  local box_w = view.width - 2 * kMargin
  local box_h = view.height - kFootH - 2 * kMargin
  if box_h < 40 then box_h = 40 end
  local factor = math.min(box_w / one.w, box_h / one.h)
  local scale = math.floor(factor)
  if scale < 1 then scale = factor end
  local draw_w = math.max(1, math.floor(one.w * scale + 0.5))
  local draw_h = math.max(1, math.floor(one.h * scale + 0.5))

  local left = kMargin + math.max(0, math.floor((box_w - draw_w) / 2))
  local top = kMargin + math.max(0, math.floor((box_h - draw_h) / 2))

  local ok, why = ui.image(left, top, one.path, draw_w, draw_h, kPictureMode)
  if ok == nil then
    -- **What the system has said is said on the page**: a picture that this build does not read is a sentence and not a blank
    -- page (an interlaced PNG, a progressive JPEG, a file that is not a picture at all) (docs/30).
    console.print('images: ' .. one.path .. ' did not come out: ' .. tostring(why))
    ui.text(kMargin, top, tostring(why), kSmall, 0, kTextMode)
  end

  -- **Two lines at the foot**: the format with the two sizes and which place the picture makes in the folder, and below what the finger can do
  -- with it —a side passes from one to the other and the middle hides the foot—, which is what a photo alone does not say (docs/30).
  if showing_the_foot then
    local said = string.format('%s  %dx%d  ->  %dx%d    %d/%d', one.format, one.w, one.h, draw_w, draw_h, at_index,
                               #pictures)
    ui.text(kMargin, view.height - kFootH, said, kSmall, 0, kTextMode)
    local hint = 'sides: pass   middle: hide this'
    local hint_w = ui.text_width(hint, kSmall)
    ui.text(view.width - kMargin - hint_w, view.height - kFootH + ui.line_height(kSmall) + 4, hint, kSmall, 0, kTextMode)
  end

  ui.present(kPictureMode)

  shape.picture = one.name
  save_state(shape)
  console.print(string.format('images: open %s %s %dx%d at %dx%d, %d of %d', one.path, one.format, one.w, one.h, draw_w,
                              draw_h, at_index, #pictures))
end

-- **The sides pass from one picture to the other**, and the one that arrives at the end goes back to the first: a folder of three pictures that
-- stops at the third is a folder a person has to leave and enter again (the paper's viewer wraps, docs/45).
step_picture = function(delta)
  if #pictures == 0 or at_index == 0 then return end

  local next_index = at_index + delta
  if next_index < 1 then next_index = #pictures end
  if next_index > #pictures then next_index = 1 end
  show_picture(pictures[next_index].path)
end

-- **The three doors of the goodbye**: the shape is saved here as well, because an app does not always see the end coming
-- (docs/30, docs/40).
function on_pause() save_state(shape) end
function on_save() save_state(shape) end
function on_close() save_state(shape) end

-- --------------------------------------------------------------------- the app

-- **A path that arrives by the door opens** (0.65.0): `open png /sd/foto.png` and a row of `Files` give this app the
-- file they ask it for, which is the only way in (docs/30, docs/40).
local asked = (app.args ~= nil) and (app.args.path or '') or ''
if asked ~= '' then
  console.print('images: asked for ' .. asked)
  show_picture(asked)
elseif shape.picture ~= '' then
  -- **And coming back from a deep sleep, the picture that was on the glass**: the shape is the folder and the name, and a picture that is no
  -- longer there is the page that says how to open one (docs/30).
  show_picture(join(shape.folder, shape.picture))
else
  build_nothing()
end

-- The page is the app's: the finger and the keys are the system's controls, and what this loop does is keep the kernel turning
-- and answer the two gestures of a picture (docs/30, docs/90).
while true do
  ui.present()

  if at_index > 0 then
    local gesture = touch.gesture()
    while gesture do
      -- **The sides of the picture**: a tap on the left third is the one before and the right third the one after.
      if gesture.kind == 'tap' or gesture.kind == 'long' then
        if gesture.x < view.width / 3 then
          console.print('images: the left of the picture')
          step_picture(-1)
        elseif gesture.x > (2 * view.width) / 3 then
          console.print('images: the right of the picture')
          step_picture(1)
        else
          -- **The middle hides the foot and shows it again**: the picture alone is what a person asked for, and the numbers are
          -- there when they are wanted (docs/30).
          showing_the_foot = not showing_the_foot
          show_picture(pictures[at_index].path)
        end
      elseif gesture.kind == 'drag' and math.abs(gesture.dx) >= kSwipe and math.abs(gesture.dx) > math.abs(gesture.dy) then
        -- **And the drag to one side too**, which is the gesture the paper's viewer already had: to the left the next one and
        -- to the right the one before, so the finger goes where the page goes (docs/45).
        console.print(string.format('images: a swipe of %d px', gesture.dx))
        step_picture((gesture.dx < 0) and 1 or -1)
      end
      gesture = touch.gesture()
    end
  else
    local gesture = touch.gesture()
    while gesture do gesture = touch.gesture() end
  end

  sys.delay(50):await()
end
