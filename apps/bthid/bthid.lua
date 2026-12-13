-- bt HID: this board, as the mouse of another device (0.190.259).
--
-- **What this page is** (the owner: *«make a lua app, an app to hook up a bluetooth HID device with a keyboard and a mouse. As soon as
-- somebody connects it goes to the next view, a totally empty screen will be the mouse and it will transmit with the finger…»*, and then:
-- *«the idea is to use the panel as a mouse. Make one of the devices work, either the mouse or the keyboard. When it works we will
-- put them together»*). **One device and no more**: the mouse. The keyboard was there (0.190.204 made it, with the mode `both` that carries the two
-- reports in a single map) and it did not come to work for real; what this page does is what the owner asked for: **one thing that
-- works**, and the keyboard comes back when the mouse is tried in his own hand (docs/30, docs/50).
--
-- Two views and no more:
--
--   - **Waiting**: what this board is, the name it announces itself with and what a person has to do on the other device. The switch
--     of the radio is the only button, and **nothing turns itself on** (the owner: *«a button to turn bluetooth on and off. That the app
--     does not do it automatically at start»*): getting the radio costs thirty kilobytes of heap and stops the scans, that is, it is a
--     decision of a person and not an effect of opening a page.
--   - **Alive**: the page is the mouse. The finger that walks on it moves the cursor of the other device and the one that touches it and lifts without
--     walking is a click.
--
-- **Nothing is painted while the finger walks**: the cursor is on the other device, that is, the mouse of this page does not cost a single
-- pass of ink. The only thing repainted is what says what has happened —the radio that has been turned on, the device that has arrived or that has
-- left— and that is one line.
--
-- **And the report is the one of the Espressif example** (`esp_hid_device`, IDF 5.2.1, the one the owner passed): four bytes —buttons, x, y and
-- the wheel— over a map of three axes, that is, this board announces itself as the mouse everybody tries first. The movement of a
-- finger that jumps more than one hundred and twenty-seven pixels is split by the system into as many reports as needed (`bt.move`, docs/30).

-- **The three taps of the glass belong to this mouse and not to the system** (0.190.266, the owner: *«Turn off the 3 taps to close the app of
-- the mouse program.»*). This page reads every finger that falls on it —not the cooked gesture, the fingers—, and at the other end of the link **a
-- tap is a click of the left button**: three taps in a row are three clicks, that is, the third one cannot be the system closing the page
-- in the middle of a session with the phone already paired. The gesture stays in the queue and nobody reads it here (`poll_the_finger` only looks at
-- fingers); when the app ends, the system takes the three taps back by itself, which is the hand of `ui::give_back_the_glass` and not a promise
-- of this page (docs/30, docs/46).
if (touch.triple_tap_close ~= nil) then touch.triple_tap_close(false) end

local caps = ui.caps()
local view = { width = caps.width, height = caps.height }

local kMargin = 8
-- **The buttons, a little taller and more separated** (0.190.209, the owner: *«make the buttons a little taller, all of them, and separate them a little more
-- from each other»*): the row is the height of a control of this page, and the gap is the same inside the row and between rows.
local kRowH = 58
-- **The button takes the whole width**: it is the only control of the waiting page, and a word that does not fit there («Turn Blu…») is a button a
-- person has to guess (found in the emulator on 22/11).
local kButtonW = 520
-- **The hole between the three buttons of the mouse** (0.190.267): the same 12 px the old row of this page used, that is, the row is read
-- as three boxes and not as a single box broken in two.
local kGap = 12

-- **The text is asked for in pixels and the face answers with the steps it has** (the owner: *«when you open bluetooth and the whole works I expect you to
-- notify it in the log or in the view of the app (with text at a decent size!)»*): the size is what this page wants a line to take, and the
-- same file stays readable on a small board and on a big one (docs/45).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end

  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end

  return scale
end

-- **The two numbers of every size, and not one alone**: `draw_block` asks for **pixels** —the largest letter that fits in a line of that
-- height— and a control asks for **steps** (`scale`), and confusing them is a page that paints itself at the smallest size it has (found in
-- the emulator on 22/11: the title came out seven pixels high with `want=5` in the log, which was a scale and not a height).
local kSmallPx, kBodyPx, kBigPx = 20, 30, 52
-- And the switch of the radio is a control and wants steps, that is, the same height said the other way.
local kBody = scale_for(kBodyPx)

-- **The shape of the view**: which of the two. Nothing else —the connected device and the radio are the world, not the shape—.
local kStateBytes = 1024
local kLayout = 'v3'

-- **What this file declares before using it**: Lua resolves names at the moment of the call and not of the definition, that is,
-- what a function will touch has to have been said up here (docs/45).
local page = 1          -- 1 waiting, 2 alive
local note = ''         -- the last thing that has happened, on one line
local state = nil
local the_buttons = {}  -- the three buttons of the mouse: left, middle and right
local drag = nil        -- { id, x, y, travelled }
local move_refused = false  -- a movement that did not travel, said once (0.190.295)
local paint = nil
local layout = nil

local function the_state()
  if state == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state = block
  end
  return state
end

local function save_state()
  local block = the_state()
  if block == nil then return end
  block:write(0, string.format('%s v%d %d\n', kLayout, page, #note))
end

local function read_state()
  local block = the_state()
  if block == nil then return nil end
  local raw = block:read(0, kStateBytes)
  if raw == nil or #raw == 0 then return nil end
  local layout_word, rest = raw:match('^(%S+) (.*)$')
  if layout_word ~= kLayout then return nil end  -- a shape from before is dropped, never migrated
  local v = rest:match('^v(%d+) %d+$')
  local which = tonumber(v or '')
  if which ~= 1 and which ~= 2 then which = 1 end
  return which
end

-- **What happens is said in both places**: the line of the page is for whoever looks at the board, and the log is for whoever looks at the console and for
-- whoever, tomorrow, has to know where the radio stayed if it stayed anywhere.
local function announce(text)
  note = text
  console.print('bt hid: ' .. text)
end

-- And what the page already says by itself —the status line— only goes to the log.
local function inform(text)
  console.print('bt hid: ' .. text)
end

-- **The pad starts under the row of the three buttons** (0.190.267, the owner: *«add 2 or 3 buttons to the “btHID Mouse” app at the top
-- of the panel that acts as a mouse, under the system bar, to act as mouse buttons»*): the row is at the top of the view —which already
-- begins under the bar of the system— and everything below it is the pointer. The finger polls this rectangle, that is, a finger that
-- falls on a button is not a movement nor a click of the pad, and the two ways do not mix (docs/30).
local function pad_rect()
  return kMargin, kMargin * 2 + kRowH, view.width - kMargin * 2, view.height - kRowH - kMargin * 3
end

-- ================================================================ the radio

-- **There is nothing to choose** (0.191.0, the owner: *«and can we not announce both devices always? after there is a keyboard or a mouse app
-- it is indifferent»*): the board always publishes the keyboard and the mouse, that is, this page moves the pointer —and the map the other
-- device read when it paired is the same one it would read with the keyboard app open, that is, **it no longer has to be paired
-- again** when changing app— (docs/30, docs/50). **And the radio is not turned on by this page** (1.0.18): Bluetooth is a killswitch
-- (the owner: *«the buttons of the Wifi, Bluetooth and GPS drop-down panel are killswitch… Apps without admin can only consult»*), the
-- key is turned by the panel or by the Bluetooth app, and here what is done is **asking for the service** and saying what is missing (docs/30, docs/50).

-- **Connected and heard are two things** (0.190.208): `bt.connected()` says there is a device at the other side; `bt.ready()` says it
-- has also turned the reports on, which is what makes a movement arrive there. In between there is a moment in which the board sends and the other
-- end does not receive anything yet —what a person sees as «it connects but it does not send»— and this line is the one that says it (docs/30, docs/50).
--
-- **And the question carries the report of the mouse** (0.191.0): the board publishes two, and a host may have turned the keyboard one on and not the one of the
-- pointer —that is, looking at the «any» was a page that believed itself a pointer with no door— (docs/30, docs/50).
local function the_mouse_is_heard()
  if bt.ready == nil then return true end
  if not bt.ready('mouse') then return false end
  return true
end

local function state_words()
  if not cfg.bt() then return 'Bluetooth is off: turn it on with the Bluetooth key of the bar.' end
  if not bt.connected() then return 'Waiting for a device...' end
  if not the_mouse_is_heard() then return 'Connected. The other device is switching the reports on.' end
  return 'A device is connected: this page is its pointer.'
end

-- ================================================================ the drawing

local function a_line(scale)
  local h = ui.line_height(scale)
  if h <= 0 then h = 8 * scale end
  return h
end

-- **The largest size that fits** (and not one chosen by eye): the page asks for a size in pixels and the face answers with the largest
-- step that still fits the width of this board (docs/45).
local function wrap_at(text, s, room)
  local lines, current = {}, ''
  for word in text:gmatch('%S+') do
    local trial = (#current == 0) and word or (current .. ' ' .. word)
    if #current > 0 and ui.text_width(trial, s) > room then
      lines[#lines + 1] = current
      current = word
    else
      current = trial
    end
  end
  if #current > 0 then lines[#lines + 1] = current end
  return lines
end

local function block_that_fits(text, want_px, max_lines, room)
  for s = scale_for(want_px), 1, -1 do
    local lines = wrap_at(text, s, room)
    if #lines <= max_lines then return s, lines end
  end
  return 1, wrap_at(text, 1, room)
end

local function draw_block(x, y, text, want_px, max_lines, room, ink)
  if text == nil or #text == 0 then return y end
  local s, lines = block_that_fits(text, want_px, max_lines or 1, room)
  for i, l in ipairs(lines) do
    ui.text(x, y + (i - 1) * a_line(s), l, s, ink)
  end
  return y + #lines * a_line(s)
end

paint = function(clean)
  ui.clear(15)
  local room = view.width - kMargin * 2
  if page == 1 then
    local y = kMargin
    y = draw_block(kMargin, y, 'btHID Mouse', kBigPx, 1, room, 0) + 18
    y = draw_block(kMargin, y, 'This board is a mouse: the empty page is the pointer of the other device.', kBodyPx, 2, room, 0) + 10
    y = draw_block(kMargin, y, 'Pair with this name:', kBodyPx, 1, room, 0) + 6
    y = draw_block(kMargin, y, bt.name(), kBodyPx, 1, room, 0) + 12
    y = draw_block(kMargin, y, state_words(), kBodyPx, 2, room, 0)
    if #note > 0 then draw_block(kMargin, y + 10, note, kSmallPx, 2, room, 0) end
  else
    -- **The alive page is the pad and no more**: the frame is what says a finger has somewhere to land, and the two lines at the top say what
    -- it does —a hint that costs no repaint, because it never changes while the pad is alive— (docs/30).
    local x, y, w, h = pad_rect()
    ui.frame(x, y, w, h, 8)
    local inside = w - 24
    local top = draw_block(x + 12, y + 12, 'Drag here to move the pointer - tap to click', kSmallPx, 1, inside, 8) + 6
    top = draw_block(x + 12, top, state_words(), kBodyPx, 2, inside, 8) + 8
    draw_block(x + 12, top, note, kSmallPx, 2, inside, 8)
  end
  ui.present(clean and 'gc16' or 'du')
end

-- **What is not touched is not on the page**: off the glass the control is not drawn and the finger does not find it.
layout = function()
  -- **The three buttons, in a row that shares out the width** (the owner: *«at the top of the panel … under the system bar»*):
  -- three equal boxes with the same gap, and they are off the glass while the page is waiting, on the page the switch is. The width is
  -- the room left after the margins and the two gaps, split in three, and what does not fit there is not a button that shrinks to nothing.
  local room = view.width - kMargin * 2 - kGap * 2
  local each = math.floor(room / 3)
  for i, b in ipairs(the_buttons) do
    b:resize(each, kRowH)
    if page == 2 then
      b:place(kMargin + (i - 1) * (each + kGap), kMargin)
    else
      b:place(0, view.height + 400)
    end
  end
end

-- ================================================================ the mouse

-- **The finger that gives the movement**: a finger that starts on the pad is tracked by its id and every frame is a relative movement; the one
-- that lifts where it fell, without walking, is a click. **The movement is split by the system** if it goes over one hundred and twenty-seven pixels, that
-- is, what is counted here is what the finger has really walked (docs/30, docs/50).
local function poll_the_finger()
  if page ~= 2 or not bt.connected() then
    drag = nil
    -- **The sentence of the movement belongs to a link** (0.190.295): one that falls and comes back earns a fresh one.
    move_refused = false
    return
  end
  local fingers = touch.read()
  if drag == nil then
    local x, y, w, h = pad_rect()
    for _, f in ipairs(fingers) do
      if f.x >= x and f.x < x + w and f.y >= y and f.y < y + h then
        drag = { id = f.id, x = f.x, y = f.y, travelled = 0 }
        break
      end
    end
    return
  end
  local seen = nil
  for _, f in ipairs(fingers) do
    if f.id == drag.id then
      seen = f
      break
    end
  end
  if seen ~= nil then
    local dx = seen.x - drag.x
    local dy = seen.y - drag.y
    if dx ~= 0 or dy ~= 0 then
      -- **A movement that does not travel says so once** (0.190.295, the owner: *«it connects, but it does not seem to send the mouse signals… before
      -- it worked»*): `bt.move` answers false when this board is a keyboard or when the other side has not switched the reports on
      -- yet, and this page used to throw that answer away —so it kept quiet exactly when a sentence was what was needed—. The click
      -- already says its own; the movement did not. Once per link and no more: a finger that moves is a report per frame.
      local went = bt.move(dx, dy)
      if not went and not move_refused then
        move_refused = true
        inform(the_mouse_is_heard() and 'the movement does not travel: the other side is not taking the pointer'
               or 'the other device has not switched the reports on yet')
      end
      drag.travelled = drag.travelled + math.abs(dx) + math.abs(dy)
      drag.x = seen.x
      drag.y = seen.y
    end
    return
  end
  -- The finger has gone: one that did not walk was a click, and one that walked already sent what it moved. **A tap repaints nothing**:
  -- the click happens on the other device, and this page is the same page (docs/50).
  if drag.travelled < 24 then bt.click('left') end
  drag = nil
end

-- ================================================================ the page

-- **The three buttons of the mouse** (0.190.267): left, middle and right, in a row under the bar of the system. A button the finger presses is
-- a `bt.click` of the word it carries, and **the pad does not see it** because the rectangle of the pointer begins under the row. What must not
-- be hidden is a click that does not go out: when there is nobody at the other end it is said on the line and in the log, and if it goes out nothing is said —a
-- mouse that writes to the log on every click is a log that cannot be read (docs/30, docs/50).
for _, one in ipairs({ { 'Left', 'left' }, { 'Middle', 'middle' }, { 'Right', 'right' } }) do
  local b = ui.button(kButtonW, kRowH)
  if b ~= nil then
    b.scale = kBody
    b.title = one[1]
    local word = one[2]
    b.on_click = function()
      if not bt.click(word) then inform('the ' .. word .. ' button of the mouse did not go out') end
    end
    the_buttons[#the_buttons + 1] = b
  end
end
if #the_buttons == 0 then console.print('bt hid: there is no room for the buttons of the mouse') end

-- **What the person left behind**: the view. The connected device is not there —it is the world and not the shape— and there is nothing else to remember,
-- because what this board is does not depend on this page (0.191.0: the keyboard and the mouse, always) (docs/30).
local restored = read_state()
if restored == nil then restored = 1 end
page = (restored == 2 and bt.connected() and cfg.bt()) and 2 or 1
if cfg.bt() then inform('the radio is already up, as it was left') end
if page == 2 then inform('back to the pad: a device is connected') end

-- **Opening this page means wanting to move the cursor** (1.0.8, the owner: *«The HID mouse one has to do the same with the bt dev mouse on»*): the
-- report of the pointer can be **off** from the Bluetooth page (`bt dev mouse off`), and a page that moves a cursor with the side off moves
-- nothing and says it nowhere. Here it is turned on, and **it is turned off again on leaving only if we turned it on** (docs/30, docs/50).
--
-- **And it happens again when the page comes back** from a window of an alarm: the body of this file runs again and `on_close` has left the
-- side as it was (docs/30, docs/60).
local we_turned_the_mouse_on = false
do
  local asked, was = pcall(bt.mouse)
  if asked and was ~= true then
    local ok, now = pcall(bt.mouse, true)
    we_turned_the_mouse_on = (ok and now == true)
    if we_turned_the_mouse_on then inform('the pointer of this board is on, which is what this page sends') end
  end
end

layout()
paint(true)

-- **The view changes its size when the system gives it another one** (docs/30): the pad is what the view leaves it, that is, what has to
-- be done is placing the button again and painting again.
function on_resize()
  local fresh = ui.caps()
  view.width = fresh.width
  view.height = fresh.height
  layout()
  paint(true)
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  -- **And the side of the mouse goes back as it was if this page turned it on** (1.0.8, docs/30, docs/50).
  if we_turned_the_mouse_on then pcall(bt.mouse, false) end
end

-- **The loop of the page**: twenty-five milliseconds is what the glass of this board takes to give a frame of the finger, that is,
-- the cursor of the other device moves as finely as the one here. What every turn looks at is the finger and, when waiting, whether somebody has connected.
local waited = 0
-- **What the page has to see change without having done it itself** (0.190.209): the radio can be turned on or off by another thing —the
-- switch of `cfg`, the prompt, a pause— and a device can arrive or leave. It is looked at every two hundred milliseconds and it is only repainted
-- when what is painted is no longer true, because this glass charges for every pass.
local was_on = cfg.bt()
local was_connected = bt.connected()
while true do
  sys.delay(25):await()
  if page == 1 then
    waited = waited + 25
    if waited >= 200 then
      waited = 0
      local now_on = cfg.bt()
      local now_connected = bt.connected()
      if now_on ~= was_on or now_connected ~= was_connected then
        was_on = now_on
        was_connected = now_connected
        layout()
        paint(false)
      end
      if now_connected and now_on then
        inform('a device is connected, the page is the pad')
        note = ''
        page = 2
        drag = nil
        layout()
        paint(true)
        save_state()
      end
    end
  elseif not bt.connected() then
    -- **The other device has left**: it waits again and it says so, because a page that is still a mouse with nobody at the other
    -- end is a page that does nothing and does not say it. **And if what has been turned off is Bluetooth, it also goes back**.
    drag = nil
    page = 1
    was_on = cfg.bt()
    was_connected = false
    announce(cfg.bt() and 'the device went away, waiting again' or 'bluetooth is off, so the pad is not sending anything')
    layout()
    paint(true)
    save_state()
  else
    poll_the_finger()
  end
end
