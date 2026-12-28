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

local kLayout = 'v2'
local kStateBytes = 128

-- **How long the page waits before asking Android for the screen** (27/12/2026, the owner: *«l'app Screenshoot ha de tenir una
-- opció de delay per fer la captura de pantalla. Posa un desplegable de segons. 5, 10 o 15 segons.»*): the field is a
-- `ui.selector` and the list the system's `ui.picker` (docs/90, docs/94).
local kDelaySeconds = { 0, 5, 10, 15 }
local kDelayWords = { 'No delay', '5 s', '10 s', '15 s' }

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

local title, note, take_key, settings_key, delay_sel
local state_block = nil
local focus_id = nil
local wanted = nil
local said = ''
local enabled = false
local bound = false
local can_shot = false
local delay_at = 1        -- which of `kDelaySeconds` the field is showing
local due_at = nil        -- the moment the picture is owed, in the clock of the board
local said_left = nil     -- the seconds of the countdown that are written on the page
local card = nil          -- the `ui.picker` of the delay while it is up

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
  lines[#lines + 1] = 'delay=' .. tostring(delay_at)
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
  local at = tonumber(text:match('\ndelay=(%d+)') or '')
  if at ~= nil and at >= 1 and at <= #kDelaySeconds then delay_at = at end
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

-- **The card of the delay is the system's and closing it belongs to the app** (docs/90): the field that opened it is
-- marked `choosing` by the system and it goes back to plain when the card leaves.
local function close_card()
  if delay_sel ~= nil then delay_sel.choosing = false end
  if card == nil then return end
  pcall(card.release, card)
  card = nil
end

local function give_back()
  close_card()
  if title ~= nil then title:release() end
  if note ~= nil then note:release() end
  if take_key ~= nil then take_key:release() end
  if settings_key ~= nil then settings_key:release() end
  if delay_sel ~= nil then delay_sel:release() end
  title, note, take_key, settings_key, delay_sel = nil, nil, nil, nil, nil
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
  -- **The switch can say «on» over a service Android has not bound** (27/12/2026, found on the phone: the service was in
  -- the list of crashed ones and every door answered nothing) (docs/30, docs/85).
  if not bound then return 'The service is on and Android has not bound it: open the settings, turn it off and on.' end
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

  if access ~= nil and enabled and bound and can_shot then
    delay_sel = ui.selector(inner, kKeyH)
    if delay_sel ~= nil then
      delay_sel.label = 'Delay'
      delay_sel.items = kDelayWords
      delay_sel.index = delay_at
      delay_sel.empty = '-'
      delay_sel:place(kMargin, y)
      delay_sel.on_open = function() ask('delay') end
      y = y + kKeyH + kGap
    end
    if due_at ~= nil then
      take_key = a_key('cancel', 'Cancel', kMargin, y, inner)
    else
      take_key = a_key('take', 'Take the picture', kMargin, y, inner)
    end
    y = y + kKeyH + kGap
  end
  if access ~= nil and (not enabled or not bound) then
    settings_key = a_key('settings', 'Open the settings', kMargin, y, inner)
    y = y + kKeyH + kGap
  end

  if y > view.height then console.print('screenshot: the page does not fit the glass of this board') end
end

-- ---------------------------------------------------------------- the picture

local function the_picture()
  fs.mkdir('/data/screenshot')
  local bytes, where = access.screenshot(kInTheApp)
  if bytes == nil then
    said = 'The picture did not come: ' .. tostring(where and where.message or where)
    console.print('screenshot: ' .. said)
  else
    said = string.format('%s \183 %d bytes', where, bytes)
    console.print(string.format('screenshot: %s %d bytes', where, bytes))
  end
end

local function take_the_picture()
  if access == nil then return end
  local seconds = kDelaySeconds[delay_at] or 0
  if seconds > 0 then
    due_at = (sys.time_ms() or 0) + seconds * 1000
    said_left = nil
    said = string.format('The picture in %d s\133', seconds)
    console.print(string.format('screenshot: the picture in %d s', seconds))
    return
  end
  the_picture()
end

-- **The card of the seconds**: the field says it was asked and the picker is the system's, put up here (docs/30, docs/90).
local function ask_the_delay()
  if card ~= nil or delay_sel == nil then return end
  local inner = view.width - 2 * kMargin
  local tall = math.min(ui.line_height(kBody) * 12, view.height - 2 * kMargin)
  local made = ui.picker(inner, tall)
  if made == nil then return end
  made.title = 'Delay'
  made.items = kDelayWords
  made.index = delay_at
  made.on_pick = function(self, index)
    delay_at = index
    save_state()
    close_card()
    build()
    ui.present()
  end
  -- **A touch outside the card is its way out without choosing** (docs/30, docs/90).
  made.on_cancel = function()
    close_card()
    ui.present()
  end
  made:place(kMargin, (view.height - tall) // 2)
  card = made
  ui.focus(made)
  ui.present()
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
  bound = (c ~= nil) and (c.bound == true) or false
  can_shot = (c ~= nil) and (c.screenshot == true) or false
end

local function run_what(what)
  if what == 'take' then
    take_the_picture()
  elseif what == 'cancel' then
    due_at = nil
    said = 'No picture was taken.'
  elseif what == 'delay' then
    ask_the_delay()
    return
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
  if due_at ~= nil then
    local now = sys.time_ms() or 0
    if now >= due_at then
      due_at = nil
      said = ''
      the_picture()
      read_the_caps()
      build()
      ui.present()
    else
      -- **The seconds left are written once each**: the line is the only thing of the page a countdown touches (docs/90).
      local left = math.ceil((due_at - now) / 1000)
      if left ~= said_left then
        said_left = left
        said = string.format('The picture in %d s\133', left)
        if note ~= nil then
          note.text = the_words()
          ui.present()
        end
      end
    end
  end
  sys.delay(50):await()
end
