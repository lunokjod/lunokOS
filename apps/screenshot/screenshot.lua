-- screenshot: **a picture of the screen of the phone** (26/12/2026, the owner: *«pots implementar
-- AccessibilityService.takeScreenshot() accesible a Lua ?»*).
--
-- The door is `access.screenshot(path)`, which asks Android's accessibility service for the screen of the whole device
-- and writes the PNG where it is told (docs/30, docs/50). **The picture goes to the card and not to the page**: a screen
-- of a phone is a megabyte or two and this board has a hundred and sixty kilobytes of memory, so the file is the answer
-- and the page says where it went and how big it is.
--
-- **The access is the person's**: Android answers nothing until the service is turned on in its settings, so a page that
-- would say «the picture did not come» without saying why would be a page that lies. This one says it and carries the
-- key that opens the switch of the system (`access.ask()`), nine millimetres high (docs/93, docs/85).

local kLayout = 'v1'
local kStateBytes = 128

local view = ui.caps()

-- **Every size is a millimetre first** (docs/93): the margin of two millimetres is twenty pixels, the title is scale 5
-- and the keys are nine millimetres high, which is eighty-four pixels.
local kMargin = 20
local kTop = 12
local kTitleH = 56
local kKeyH = 84
local kGap = 12
local kBody = 4
local kSmall = 3
-- **Where the picture goes**: the ground of the app (docs/70). **The card was the first answer and it is not allowed**:
-- an app writes in its ground and nowhere else, and the door of the screenshot obeys the same rule as `fs.write`
-- (26/12/2026, the review the agent mode of the chat asked for). The card stays readable, not writable (docs/30, docs/70).
local kInTheApp = '/data/screenshot/shot'
-- **The finger that opened the page does not press its key** (docs/30, docs/90).
local kSettle = 1000
local built_at = 0

local function fresh()
  return (sys.time_ms() or 0) < built_at + kSettle
end

local title, note, take_key, settings_key
local state_block = nil
local focus_id = nil
local wanted = nil
local said = ''
local enabled = false
local can_shot = false

local function the_state()
  -- **A block the system has taken back cannot be used** (0.192.55, docs/30): it is asked again, and if there is no room
  -- the page is built as if it were the first time.
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function save_state()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  local lines = { kLayout }
  if focus_id ~= nil then lines[#lines + 1] = 'key=' .. focus_id end
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, kStateBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  if (text:match('^([^\n]*)') or '') ~= kLayout then return end
  focus_id = text:match('\nkey=([^\n]+)')
end

-- ---------------------------------------------------------------- the page

local function a_label(x, y, wide, height, scale, lines)
  local label = ui.label(wide, height)
  if label == nil then return nil end
  -- **The place before the words**: a label paints its text where it is at the moment the words arrive, and one that is
  -- given its text while it is still at (0, 0) leaves that ink on the page for ever (docs/30).
  label:place(x, y)
  label.scale = scale
  label.align = 'left'
  label.color = 0
  label.background = 15
  if lines ~= nil then label.lines = lines end
  return label
end

local function give_back()
  if title ~= nil then title:release() end
  if note ~= nil then note:release() end
  if take_key ~= nil then take_key:release() end
  if settings_key ~= nil then settings_key:release() end
  title, note, take_key, settings_key = nil, nil, nil, nil
end

local function ask(what)
  wanted = what
end

local function a_key(what, text, x, y, wide)
  local key = ui.button(wide, kKeyH)
  if key == nil then return nil end
  key:place(x, y)
  key.title = text
  key.scale = kBody
  key.background = 15
  key.border = 0
  key.color = 0
  key.on_click = function() ask(what) end
  key.on_focus = function(self, on)
    if not on then return end
    focus_id = what
    save_state()
  end
  return key
end

local function the_words()
  if access == nil then return 'This board is not a phone.' end
  if not enabled then return 'The accessibility service is not on. Open the settings of Android and turn this app on.' end
  if not can_shot then return 'This phone does not give a picture of its screen.' end
  if said ~= '' then return said end
  return 'No picture yet.'
end

local function build()
  give_back()
  ui.clear(15)
  local inner = view.width - 2 * kMargin
  local y = kTop

  title = a_label(kMargin, y, inner, ui.line_height(5) + 4, 5)
  if title ~= nil then title.text = 'Screenshot' end
  y = y + ui.line_height(5) + 2

  local words = the_words()
  local height = math.max(ui.line_height(kBody), ui.wrap_height(words, inner, kBody, 0))
  note = a_label(kMargin, y + kGap, inner, height, kBody, 0)
  if note ~= nil then note.text = words end
  y = y + kGap + height + kGap

  if access ~= nil and enabled and can_shot then
    take_key = a_key('take', 'Take the picture', kMargin, y, inner)
    y = y + kKeyH + kGap
  end
  if access ~= nil and not enabled then
    settings_key = a_key('settings', 'Open the settings', kMargin, y, inner)
    y = y + kKeyH + kGap
  end

  if y > view.height then console.print('screenshot: the page does not fit the glass of this board') end
end

-- ---------------------------------------------------------------- the picture

local function take_the_picture()
  if access == nil then return end
  fs.mkdir('/data/screenshot')
  local bytes, where = access.screenshot(kInTheApp)
  if bytes == nil then
    said = 'The picture did not come: ' .. tostring(where and where.message or where)
    console.print('screenshot: ' .. said)
  else
    said = string.format('%s · %d bytes', where, bytes)
    console.print(string.format('screenshot: %s %d bytes', where, bytes))
  end
end

local function open_the_settings()
  if access == nil then return end
  local ok, err = access.ask()
  if ok == nil then
    console.print('screenshot: the settings did not open: ' .. tostring(err and err.message or err))
  end
end

local function read_the_caps()
  if access == nil then return end
  local c = access.caps()
  enabled = (c ~= nil) and (c.enabled == true) or false
  can_shot = (c ~= nil) and (c.screenshot == true) or false
end

local function run_what(what)
  if what == 'take' then
    take_the_picture()
  elseif what == 'settings' then
    open_the_settings()
  else
    return
  end
  read_the_caps()
  build()
  ui.present()
end

-- ---------------------------------------------------------------- the app

load_state()
built_at = sys.time_ms() or 0
read_the_caps()
build()
ui.present()
console.print(string.format('screenshot: caps %s %s', tostring(enabled), tostring(can_shot)))

function on_resize(w, h)
  view = ui.caps()
  ui.clear(15)
  built_at = sys.time_ms() or 0
  read_the_caps()
  build()
  ui.present()
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  give_back()
end

while true do
  if wanted ~= nil then
    local what = wanted
    wanted = nil
    run_what(what)
  end
  sys.delay(50):await()
end
