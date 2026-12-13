-- bluetooth: what this board offers and what it listens to — the page of the radio (0.200.57).
--
-- **The switch at the top is the same lock as the Bluetooth key of the drop-down panel of the bar** (the owner:
-- *«now do the same for bluetooth, On/off turning devs on and off, and putting itself in host mode»*): this page invents no
-- switch, it calls `cfg.bt(on)`, which is `cfg::set_bt_on`, the same one the key of the card presses and the same one `cfg bt on|off`.
--
-- **What the page does**:
--   · **the device side**: the board offers itself as a keyboard and a mouse (`cfg.bt`), and it can also offer the **level of the battery**
--     (Battery Service) and the **console of the system** over BLE (Nordic UART Service), which are the two services that `bt dev battery` and
--     `bt dev console` turn on at the prompt;
--   · **the host side** (the owner: *«putting itself in host mode»*): the board stops being a keyboard for the others and starts
--     looking for one —`bt.host_scan`, `bt.host_pair`, `bt.host_reconnect`, `bt.host_forget`—, and what the keyboard of the other
--     one writes goes into the prompt as if it came from the cable (docs/50).
--
-- **Why it is an app and not a row of Settings**: the same as the wifi —a list of devices is looked at standing up and with the radio at
-- hand, and a row that has to show a scan is not a row— (docs/45).

local view = ui.caps()

local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end

  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end

  return scale
end

local kSmall = scale_for(30)
local kBody = scale_for(40)

local function line(scale)
  return scale * ui.line_height(1)
end

local kMargin = 20
local kRow = line(kBody) + 20
local kButton = line(kBody) + 20
local kGap = 12

-- ------------------------------------------------------------------ what the page has

local peers = {}      -- the last scan: {name, rssi, hid}
local hint = ''       -- what just happened, on the line under the switch
local hint_label = nil -- **where it is said** (0.200.59): an exploration of five seconds has to say so while it lasts, not after
local host_view = false  -- which of the two pages is on the glass
local screen = nil
local pending = nil   -- the work a press leaves for the loop (the scan and the pair block)

-- ============================================================== the shape of the view (`state`, docs/30)

-- **WHICH OF THE TWO PAGES WAS ON THE GLASS COMES BACK AS THE PERSON LEFT IT** (the rule of the `state` session of docs/30 and
-- docs/45 §5 bis). Nothing else goes in: the devices and the explorations belong to the radio, and a page that remembered them would have a
-- second truth (docs/30).
local kStateBytes = 1024
local kLayout = 'v1'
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

local function save_state()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, kLayout .. '\nhost=' .. (host_view and '1' or '0'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return false end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first = true
  for one in body:gmatch('[^\n]+') do
    if first then
      first = false
      if one ~= kLayout then return false end
    else
      local key, value = one:match('^([%w_]+)=(.*)$')
      if key == 'host' then host_view = (value == '1') end
    end
  end
  return not first
end

-- ------------------------------------------------------------------------ the doors

local build_device
local build_host
local scan_the_air
local pair_with

-- **A door that refuses does not throw** (0.200.63): `bt.battery(true)`, `bt.console(true)` and `cfg.bt(true)` raise no error
-- when the radio says no —they return `nil` and their table `{code, message}`, which is what `push_nil_error` does—. This page
-- read the `pcall` as if a refusal were an exception: `asked` was true, `kept` was `nil`, and the line said **«The battery is off
-- the air»** for a service that had never come to start. That is, the person pressed the switch, the switch
-- went back and the page told them that what had happened was that it was off: what the owner saw as *«Battery level and Console cannot be
-- turned on»* (docs/30, docs/50).
--
-- Three answers and not two: **true**, **false** (the door has gone and what is left is that) and **the reason** (the door has not gone).
local function the_answer(ok, kept, why)
  if not ok then return false, tostring(kept) end
  if kept ~= nil then return kept == true, nil end
  if type(why) == 'table' then
    local said = tostring(why.code or 'E_?')
    if why.message ~= nil and tostring(why.message) ~= '' then said = said .. ': ' .. tostring(why.message) end
    return false, said
  end
  return false, (why ~= nil) and tostring(why) or nil
end

-- **And what is said reaches the glass before the wait** (0.200.59): the line used to be built only by `build_host`, that is, a
-- `say` just before an exploration of five seconds —or of a bond, which also waits— was a message nobody saw while the
-- page stayed still. The label is there on both pages and this writes into it; the `ui.present()` of whoever calls is what
-- paints it (docs/30, docs/90).
-- **A line of the page and not a sentence of the log** (0.200.59): what a `say` writes is read on the glass, that is, the
-- messages are short —`ui.label` shortens what does not fit with `...` and a sentence that ends in `f...` says less than a short one—;
-- the detail is already said by the log (docs/30, docs/90). **And the whole reason always goes in** (0.200.63): the glass says `E_BUSY` and
-- the log says `E_BUSY: the battery service did not come up`, which is what can be stuck in a notebook (docs/30, docs/75).
local function say(text, detail)
  hint = text or ''
  if hint_label ~= nil then hint_label.text = hint end
  if hint ~= '' then console.print('bluetooth: ' .. hint) end
  if detail ~= nil and tostring(detail) ~= '' then console.print('bluetooth: ' .. tostring(detail)) end
end

local function give_back()
  if screen ~= nil then
    screen:release()
    screen = nil
  end
  -- **A label that has been released is not touched** (0.200.59): the page that held it is gone and the next `build_host`/`build_device` asks
  -- for a new one; until then a `say` only goes to the log (docs/30, docs/90).
  hint_label = nil
end

-- **What arrives from outside is UTF-8 and the face of this system is Latin-1** (docs/46 D3): the name of a device is not ours —a phone
-- writes «Ratolí»— and a page that draws its bytes as they come says `RatolÃ-`. The two prefixes that carry U+0080 to U+00FF are
-- 0xC2 and 0xC3, that is, what is not ASCII can be turned into one byte and no more; what does not fit the face stays as a question mark,
-- which is what this system does with a glyph it does not have (docs/30, docs/46).
local function on_the_page(text)
  local out = {}
  local i = 1
  while i <= #text do
    local b = text:byte(i)
    if b == nil then break end
    if b < 0x80 then
      out[#out + 1] = string.char(b)
      i = i + 1
    elseif b == 0xC2 or b == 0xC3 then
      local next_byte = text:byte(i + 1) or 0x80
      out[#out + 1] = string.char((b - 0xC0) * 64 + (next_byte - 0x80))
      i = i + 2
    else
      out[#out + 1] = '?'
      i = i + 1
    end
  end
  return table.concat(out)
end

local function make_label(width, text, scale, align, valign)
  local label = ui.label(width, line(scale) + 6)
  if label == nil then return nil end

  label.text = text or ''
  label.scale = scale
  label.align = align or 'left'
  label.valign = valign or 'middle'
  label.color = 0
  label.background = 15
  return label
end

-- **The word is painted by the button and not by a child label** (0.200.59): `title` is the word of a `ui.button` and the control draws
-- it itself with the ink of each state —paper on ink when it has the ring or the finger—. A label inside is a second thing to
-- repaint, and a button that repaints (the ring arriving, a finger pressing) covers the pixels of the child; if the child is not drawn
-- again on that pass, what is left is a bar of ink with no word (seen in the emulator, docs/30, docs/92).
local function a_button(parent, width, height, text, on_click)
  local button = ui.button(width, height)
  if button == nil then return nil end

  button.background = 15
  button.border = 0
  button.scale = kBody
  button.title = text or ''
  button.on_click = on_click
  parent:add(button)
  return button
end

-- **A row of a checkbox**: the control of the system with the word inside, which is how Settings and `life` use it (docs/45).
local function a_switch(parent, word, state, on_change)
  local box = ui.checkbox(view.width - 2 * kMargin, kRow)
  if box == nil then return nil end

  box.checked = state == true
  local words = make_label(view.width - 2 * kMargin - 120, word, kBody, 'left', 'middle')
  if words ~= nil then
    words:place(104, 2)
    box:add(words)
  end
  box.on_change = function(self, checked)
    local kept = on_change(checked)
    self.checked = kept == true
    if words ~= nil then words.text = word end
    ui.present()
  end
  parent:add(box)
  return box
end

local function a_page()
  ui.clear(15)
  local page = ui.panel(view.width, view.height, 'vertical')
  if page == nil then
    console.print('bluetooth: there is no room for the page')
    return nil
  end
  page.padding = kMargin
  page.gap = kGap
  page:place(0, 0)
  return page
end

-- ============================================================== the device side

build_device = function()
  give_back()
  local page = a_page()
  if page == nil then return end

  local heading = make_label(view.width - 2 * kMargin, 'What this board offers', kBody, 'left', 'top')
  if heading ~= nil then page:add(heading) end

  -- **The lock of the radio: the same one as the key of the bar** (docs/30, docs/50).
  local ok, on = pcall(cfg.bt)
  a_switch(page, 'Bluetooth on', ok and on == true, function(checked)
    local kept, why = the_answer(pcall(cfg.bt, checked))
    say(kept and 'Keyboard and mouse offered' or 'The board offers nothing', why)
    return kept
  end)

  -- **The keyboard and the mouse, one by one** (the owner: *«and turning keyboard and mouse on/off in dev mode»*): the map of reports the board
  -- announces carries the two and does not change, that is, the switch says **whether this board writes on that side** (docs/30, docs/50).
  local ok_k, keyboard = pcall(bt.keyboard)
  a_switch(page, 'Keyboard', ok_k and keyboard == true, function(checked)
    local kept, why = the_answer(pcall(bt.keyboard, checked))
    say(kept and 'Keystrokes go out' or 'Keystrokes stay here', why)
    return kept
  end)

  local ok_m, mouse = pcall(bt.mouse)
  a_switch(page, 'Mouse', ok_m and mouse == true, function(checked)
    local kept, why = the_answer(pcall(bt.mouse, checked))
    say(kept and 'The pointer goes out' or 'The pointer stays here', why)
    return kept
  end)

  -- **The two services above**: what comes back is what remains, and turning them on turns the device on if needed (docs/30, docs/50).
  local ok_b, battery = pcall(bt.battery)
  a_switch(page, 'Battery level', ok_b and battery == true, function(checked)
    local kept, why = the_answer(pcall(bt.battery, checked))
    -- **And what has not gone is said with its code** (0.200.63): `E_BUSY` is the radio that has not come up —the log has the
    -- numbers— and `E_UNSUPPORTED` is a board that does not carry the service, which are two different things (docs/30, docs/50).
    if kept then say('The battery is on the air')
    elseif why ~= nil then say('It did not come up: ' .. tostring(why):match('^[%w_]+') , why)
    else say('The battery is off the air') end
    return kept
  end)

  local ok_c, console_service = pcall(bt.console)
  a_switch(page, 'Console over BLE', ok_c and console_service == true, function(checked)
    local kept, why = the_answer(pcall(bt.console, checked))
    if kept then say('The prompt is on the air')
    elseif why ~= nil then say('It did not come up: ' .. tostring(why):match('^[%w_]+'), why)
    else say('The console is off the air') end
    return kept
  end)

  -- **The state of this side, on one line**: connected is not heard, and a person who writes into the void has to be able to know it.
  local ok_c2, connected = pcall(bt.connected)
  local ok_r, ready = pcall(bt.ready)
  local state = 'nothing is connected'
  if ok_c2 and connected == true then
    state = (ok_r and ready == true) and 'a device is connected and listening' or 'a device is connected and not listening yet'
  end
  local status = make_label(view.width - 2 * kMargin, state, kSmall, 'left', 'top')
  if status ~= nil then page:add(status) end

  -- **The line of what has happened is always there, even if it says nothing** (0.200.59): with the box reserved a message does not move the
  -- whole page down —one pass of ink for one line— and there is somewhere to write before waiting for the radio (docs/30, docs/90).
  do
    local words = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
    if words ~= nil then
      page:add(words)
      hint_label = words
    end
  end

  a_button(page, view.width - 2 * kMargin, kButton, 'Host mode', function()
    host_view = true
    peers = {}
    save_state()
    build_host()
    -- **The host page is a view on top of the device one** (docs/30): the pinch from big to small gives the
    -- device page back and the app hears `on_back`; a page the system does not know is on top is a pinch that closes the app.
    app.view_push()
  end)

  screen = page
  ui.present()
end

-- ============================================================== the host side

-- **A row of the list of devices is a control of the app** (docs/30 § «`ui.list` with entries»): the name on the left and what the
-- air has said on the right, inside the paper, the separator and the circle of the row, and the finger presses it where it is. **The bond is made by the
-- touch of the row** (docs/30, docs/90).
local function add_peer(the_list, one, index)
  local width = view.width - 2 * kMargin
  -- **The note fits whole**: «-50 dBm  HID» is the longest text this column has to say (docs/30, docs/85).
  local note_w = 205

  local row = ui.list_entry(width, kRow)
  if row == nil then return nil end

  local shown = (one.name ~= nil and one.name ~= '') and on_the_page(one.name) or '(no name)'
  local name = make_label(width - note_w - 24, shown, kBody, 'left', 'middle')
  if name ~= nil then
    name:place(12, 2)
    row:add(name)
  end

  local note = make_label(note_w, string.format('%d dBm%s', one.rssi or 0, one.hid and '  HID' or ''), kSmall, 'right', 'middle')
  if note ~= nil then
    note:place(width - note_w - 12, 2)
    row:add(note)
  end

  row.on_click = function() pending = function() pair_with(index) end end
  the_list:add(row)
  return row
end

build_host = function()
  give_back()
  local page = a_page()
  if page == nil then return end

  local heading = make_label(view.width - 2 * kMargin, 'Keyboards around', kBody, 'left', 'top')
  if heading ~= nil then page:add(heading) end

  local ok_s, status = pcall(bt.host_status)
  local state = ok_s and tostring(status) or 'no central role in this build'
  a_switch(page, 'Host on', ok_s and (status ~= 'off'), function(checked)
    local asked, kept = pcall(bt.host, checked)
    say(asked and (kept == true and 'Listening for a keyboard' or 'The host side is down')
               or 'The radio did not come up')
    return asked and kept == true
  end)

  local words = make_label(view.width - 2 * kMargin, 'the host is ' .. state, kSmall, 'left', 'top')
  if words ~= nil then page:add(words) end
  do
    local said = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
    if said ~= nil then
      page:add(said)
      hint_label = said
    end
  end

  a_button(page, view.width - 2 * kMargin, kButton, 'Scan for keyboards', function() pending = scan_the_air end)
  a_button(page, view.width - 2 * kMargin, kButton, 'Back', function()
    host_view = false
    peers = {}
    save_state()
    app.view_pop()
    build_device()
  end)

  -- **The devices of the last exploration, in a real list** (the owner: *«scan wifi with buttons? MAKE A UI LIST»*, and this
  -- page is the same): a row is a `ui.list_entry` —paper, separator and circle—, the finger presses it where it is and the list turns the pages
  -- with the foot of the system. **What makes the bond is the touch of the row** and not a button with the face of a row (docs/30 § «`ui.list` with
  -- entries», docs/90).
  if #peers == 0 then
    local none = make_label(view.width - 2 * kMargin, 'Nobody yet: press Scan', kSmall, 'left', 'top')
    if none ~= nil then page:add(none) end
  else
    local the_list = ui.list(view.width - 2 * kMargin, kRow)
    if the_list == nil then
      console.print('bluetooth: there is no room for the list of devices')
    else
      the_list.weight = 1
      the_list.row_height = kRow
      page:add(the_list)
      local first = nil
      for i = 1, #peers do
        local row = add_peer(the_list, peers[i], i)
        if row ~= nil and first == nil then first = row end
      end
      -- **The circle starts on the first row of what has been scanned**: the devices are not kept in the block —an exploration belongs to the
      -- radio and is not a shape the person leaves behind—, that is, the row where the circle was does not come back either (docs/30).
      if first ~= nil then ui.focus(first) end
      local box = the_list:caps()
      console.print(string.format('bluetooth: list %d,%d %dx%d, row %d, %d row(s)', box.x, box.y, box.width, box.height,
                                  kRow, #peers))
    end
  end

  screen = page
  ui.present()
end

-- **The exploration and the bond block the radio**: they are done on the turn of the loop and with the page already said, that is, what the person
-- reads while the radio listens is «listening...» and not a frozen glass (docs/30, docs/50).
scan_the_air = function()
  say('Listening for five seconds...')
  ui.present()
  local asked, found = pcall(bt.host_scan, 5000)
  peers = {}
  if not asked or type(found) ~= 'table' then
    say('The scan did not go: this build has no central role')
  else
    for i = 1, #found do
      local one = found[i]
      peers[#peers + 1] = { name = tostring(one.name or ''), rssi = tonumber(one.rssi) or 0, hid = one.hid == true }
    end
    say(string.format('%d device(s) around', #peers))
  end
  build_host()
end

pair_with = function(index)
  local one = peers[index]
  if one == nil then return end
  say('Pairing with ' .. ((one.name ~= nil and one.name ~= '') and on_the_page(one.name) or 'the device') .. '...')
  ui.present()
  local asked, kept = pcall(bt.host_pair, index)
  if asked and kept == true then
    say('Paired: its keys come here')
  else
    say('The device did not take the bond; the reason is in the log')
  end
  build_host()
end

-- **A pinch from big to small gives the device page back** (docs/30): the system has already given the view back, so this only
-- puts the device page on the glass again and stops saying the host side is the page.
function on_back(depth)
  give_back()
  host_view = false
  peers = {}
  save_state()
  console.print(string.format('bluetooth: back by the gesture, %d views left', depth or 0))
  build_device()
end

-- **A view that changes its size is resized and not made again** (0.200.56): this page has no keyboard band, but a turned
-- board is a view of another width, and then yes it is made again (docs/30).
function on_resize(width, height)
  if width == nil or height == nil then return end
  local turned = (width ~= view.width)
  view = { width = width, height = height }
  if turned then
    if host_view then build_host() else build_device() end
    return
  end
  if screen ~= nil then screen:resize(width, height) end
  ui.present()
end

-- **A job a button has left is done on the next turn**, outside the callback of the control (docs/30, docs/90).
local function settle()
  if pending == nil then return end
  local work = pending
  pending = nil
  work()
end

-- ------------------------------------------------------------------------ the start

load_state()

local ok_on, on = pcall(cfg.bt)
console.print(string.format('bluetooth: the switch is %s, %s, the host is %s',
                            (ok_on and on == true) and 'on' or 'off',
                            tostring(bt.connected() and 'connected' or 'nothing connected'),
                            tostring(bt.host_status())))

if host_view then build_host() else build_device() end

function on_pause() save_state() end
function on_save() save_state() end
function on_close() save_state() end

while true do
  settle()
  ui.present()
  sys.delay(50):await()
end
