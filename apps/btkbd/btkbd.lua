-- btHID Keyboard: this board, as the keyboard of another device (0.190.267).
--
-- **What this page is** (the owner: *«Now do the keyboard version of the app “btHID Keyboard”, check the requirements
-- https://novelbits.io/bluetooth-hid-device-design-example-project/ . It has an added difficulty... You will have to put a TextBox under the
-- system bar at the very top... If there is no focus, the software keyboard does not come out or stay»*). Two views and that is it:
--
--   - **Waiting**: what this board is, the name it announces itself with and what a person has to do on the other device. The switch of the
--     radio is the only button, and **nothing turns on by itself**: getting the radio costs thirty kilobytes of heap and stops the scans.
--   - **Alive**: a text box at the very top —under the system bar— and the keyboard band at the bottom. **What is typed there leaves
--     as pressed keys**, letter by letter, and the box is the mirror of what has gone out.
--
-- **The difficulty the owner pointed out, and why the box goes at the top**: the keyboard band is the system's and **follows the focus** —
-- it comes out when a box that takes keys has it and goes when the focus leaves to a button or to the empty page (docs/30, docs/90). A box
-- that is not focused is a page where the keyboard does not come out, and a box at the very bottom is a box **covered by the band** that it itself makes
-- come out (256 px on the Paper). So the box goes **at the top of the view, touching the bar**, and the page gives it the focus and
-- raises the band just as it enters (`kb.target` and `kb:show`) instead of waiting for the finger to find it.
--
-- **What this page does not do**: it is not the mouse. **And it must choose nothing** (0.191.0, the owner: *«after there is a keyboard app or a
-- mouse one it is indifferent»*): the board always publishes the keyboard and the mouse —the map carries the two reports with their IDs, 1 and 2—, so
-- this page only turns the radio on and writes; what the other device read when it paired is the same it would read
-- with the mouse app open, and **it must never be paired again** to change app (docs/50).

-- **The page in landscape while this app is open** (0.190.281, the owner: *«it should turn on start to put itself horizontal
-- (bigger keyboard) and it should leave it as it was on exit or close»*): the keys of the band are as wide as the page
-- divided by ten, so a turned page is a keyboard of practically double. The turn that leaves the glass in
-- its own frame is asked for —zero, and the hundred and eighty one if the first cannot—, and what was there stays here to give it back at the
-- goodbye. A board that takes none stays as it was and the page is drawn exactly the same.
local turn_before = ui.rotation()
local turned = false
local caps = ui.caps()
if caps ~= nil and caps.width > 0 and caps.height > 0 and caps.width < caps.height then
  local tries = { 0, 180 }
  for i = 1, #tries do
    ui.rotation(tries[i])
    caps = ui.caps()
    if caps.width > caps.height then
      turned = true
      break
    end
  end
  if not turned then
    ui.rotation(turn_before)
    caps = ui.caps()
  end
end
local view = { width = caps.width, height = caps.height }

local kMargin = 8
local kRowH = 58

-- **The text is asked for in pixels and the font answers with the steps it has**: the size is what this page wants a line to take, and the same
-- file stays readable on a small board and on a big one (docs/45).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end

  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end

  return scale
end

-- **The two numbers of each size, and not just one**: `draw_block` asks for **pixels** and a control asks for **steps** (`scale`), and
-- confusing them is a page that paints itself at the smallest size it has (docs/45).
local kSmallPx, kBodyPx, kBigPx = 20, 30, 52
local kBody = scale_for(kBodyPx)

-- **The shape of the view** (docs/30 § «The `state` session»): which of the two and what was in the box. Nothing else —the connected device and
-- the radio are the world, not the shape—. The text **is** there: a text box is part of the shape a person leaves, and what
-- has gone out is not sent again (this page's `sent` starts where the box starts).
local kStateBytes = 1024
local kLayout = 'v1'

-- **What this file declares before using it**: Lua resolves the names at the moment of the call and not of the definition.
local page = 1          -- 1 waiting, 2 alive
local note = ''         -- the last thing that happened, in one line
local state = nil
local box = nil         -- the box that is the keyboard
local kb = nil          -- the system band
local typed = ''        -- what is in the box
local sent = ''         -- what has already gone out to the other device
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

-- **The shape, in two lines and that is it**: `v1 <page>` and what was in the box under it. The text is not cleaned of anything, so
-- what is read is exactly what a person left (docs/30).
local function save_state()
  local block = the_state()
  if block == nil then return end
  block:write(0, string.format('%s v%d\n%s', kLayout, page, typed))
end

local function read_state()
  local block = the_state()
  if block == nil then return nil end
  local raw = block:read(0, kStateBytes)
  if raw == nil or #raw == 0 then return nil end
  local layout_word, rest = raw:match('^(%S+) (.*)$')
  if layout_word ~= kLayout then return nil end  -- a shape from before is dropped, never migrated
  local number, text = rest:match('^v(%d+)\n(.*)$')
  local which = tonumber(number or '')
  if which ~= 1 and which ~= 2 then which = 1 end
  return which, text or ''
end

-- **What happens is said in both places**: the page's line is for whoever looks at the board, and the log for whoever looks at the console.
local function announce(text)
  note = text
  console.print('bt kbd: ' .. text)
end

-- And what the page already says on its own —the state line— only goes to the log.
local function inform(text)
  console.print('bt kbd: ' .. text)
end

-- ================================================================ the radio

-- **The radio is not turned on by this page** (0.190.209 and 1.0.18): getting it costs thirty kilobytes and stops the scans, so it is
-- a person's decision. **And since 1.0.18 Bluetooth is a killswitch** (the owner: *«the buttons of the Wifi, Bluetooth and GPS
-- drop-down panel are killswitch. Admin apps can also turn the killswitch on and off. Apps without admin can only
-- check whether they have permission and, if they make any request, the system lets them or not depending on the state of the killswitch»*): this page does not turn it
-- —what it does is **ask for the service** and say what is missing—, and the key lives in the panel of the bar and in the Bluetooth app, which can turn it
-- (docs/30, docs/50).

-- **Connected and listened are two things** (0.190.208): `bt.connected()` says there is a device on the other side; `bt.ready()` says
-- that it has also turned the reports on. In between there is a moment when the board sends and the other end receives nothing yet, and this line is
-- the one that says so (docs/30, docs/50).
local function state_words()
  if not cfg.bt() then return 'Bluetooth is off: turn it on with the Bluetooth key of the bar.' end
  if not bt.connected() then return 'Waiting for a device...' end
  -- **And the report of the keyboard, not the mouse's** (0.191.0): the board publishes two and the other end may have turned the pointer's on and not
  -- the one of the keys, so the question carries the word (docs/30, docs/50).
  if bt.ready ~= nil and not bt.ready('keyboard') then return 'Connected. The other device is switching the reports on.' end
  return 'A device is connected: what you type here goes to it.'
end

-- ================================================================ the drawing

local function a_line(scale)
  local h = ui.line_height(scale)
  if h <= 0 then h = 8 * scale end
  return h
end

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
    y = draw_block(kMargin, y, 'btHID Keyboard', kBigPx, 1, room, 0) + 18
    y = draw_block(kMargin, y, 'This board is a keyboard: what you type in the box goes to the other device.', kBodyPx, 2, room, 0) + 10
    y = draw_block(kMargin, y, 'Pair with this name:', kBodyPx, 1, room, 0) + 6
    y = draw_block(kMargin, y, bt.name(), kBodyPx, 1, room, 0) + 12
    y = draw_block(kMargin, y, state_words(), kBodyPx, 2, room, 0)
    if #note > 0 then draw_block(kMargin, y + 10, note, kSmallPx, 2, room, 0) end
  else
    -- **What is under the box is what must not be covered**: the box is at the top and the band at the bottom, so these two lines
    -- fall in the middle and are always seen. What is never repainted on its own is the box: the controls paint themselves (docs/30, docs/90).
    local y = kRowH + kMargin
    y = draw_block(kMargin, y, 'Type here: every letter goes to the other device.', kSmallPx, 2, room, 0) + 10
    y = draw_block(kMargin, y, state_words(), kBodyPx, 2, room, 0) + 8
    draw_block(kMargin, y, note, kSmallPx, 2, room, 0)
  end
  ui.present(clean and 'gc16' or 'du')
end

-- **What does not touch is not on the page**: off the glass the control is not drawn and the finger does not find it. The box is only there in
-- the alive view: in the wait there is nothing to type and an empty box that sends nothing would be lying. **And there is no radio
-- switch** (1.0.18): Bluetooth is a killswitch and the panel or the Bluetooth app turns it, not this page (docs/30, docs/50).
layout = function()
  if box ~= nil then
    if page == 2 then
      -- **At the very top and the whole width**: the owner said it like that —«a TextBox under the system bar at the very top»— and it is not a
      -- taste: the band takes the 256 px of the bottom, and a box there would be a box covered by the keyboard it makes come out (docs/30, docs/90).
      box:resize(view.width - kMargin * 2, kRowH)
      box:place(kMargin, 0)
    else
      box:place(0, view.height + 400)
    end
  end
end

-- ================================================================ the keys

-- **What has been sent and what is there**: the box is the keyboard, so what counts is the difference with what has already gone out
-- —what has been erased are backspaces and what has been added are the keys, in that order— and not the whole text once more. A text
-- that is fixed in the middle rewrites the tail, which is what any real keyboard does (docs/30).
local function send_the_difference(text)
  if not bt.connected() then return end  -- what could not be sent stays in the difference and leaves when someone connects
  if text == sent then return end
  local common = 0
  local shortest = math.min(#text, #sent)
  while common < shortest and text:byte(common + 1) == sent:byte(common + 1) do common = common + 1 end
  local erased = #sent - common
  for _ = 1, erased do bt.type('\b') end
  local added = text:sub(common + 1)
  local went = 0
  if #added > 0 then went = bt.type(added) end
  sent = text
  -- **What has gone out is not repainted**: the box already shows the text and this glass charges for every pass; what must not be kept quiet is
  -- a character that has not travelled, because the box would have it and the other device would not (docs/30, docs/50).
  if went < #added then inform('a character of what you typed does not travel on this keyboard') end
end

-- ================================================================ the page

-- **The box at the top, which is the whole keyboard**: the cross inside (the system's `clear`) empties the box and that is exactly what has
-- to happen —every letter that goes is a backspace on the other device, because the box is the mirror of what has gone out— (docs/30).
box = ui.textbox(view.width, kRowH)
if box == nil then
  console.print('bt kbd: there is no room for the box')
  return
end
box.scale = kBody
box.keyboard = 'alpha'

-- **And the band's <intro> is a key and not a letter** (0.190.280, the owner: *«the <intro> is not sent»*): a box of one line turns the
-- Enter into `on_enter` and writes **nothing** in its text —the enter ends the edition, it is not a letter (docs/30)—, so the
-- box's mirror never saw it and the other device received no Enter.
--
-- **And the line closes** (0.190.282, the owner: *«it does not clear the text of the control when <enter> is pressed»*): the box is the mirror of what has
-- gone out, and a keyboard that has just sent the enter has a new line in front and none behind, so the box has to be emptied and
-- **`sent` with it**: what was there is already on the other device and nothing is owed to it, and from there comes that the next letter sends no
-- backspace. A box that empties itself with the wire, then, only when the enter has really travelled: with no device at the other end what
-- is typed stays in the box so that it leaves when someone connects (docs/30, docs/50).
-- **AND THE SHEET KEEPS WRITING AFTER THE ENTER** (1.1.43): `on_enter` that returns `true` tells the system that the band and
-- the box stay where they are —this page is a keyboard, and an enter that left it without keys would be a keyboard of one line—.
-- The system's rule, without this answer, is the 1.1.42 one: the 13 ends the edition and lowers the band, because the app in
-- pause can do nothing with what it has just been told (docs/30, docs/50, docs/90).
box.on_enter = function(self)
  typed = self.text or typed
  local went = 0
  if bt.connected() then went = bt.type('\n') end
  if went < 1 then
    if bt.connected() then inform('the enter did not travel to the other device') end
    save_state()
    return true
  end
  typed = ''
  sent = ''
  self.text = ''
  self.cursor = 0
  save_state()
  return true
end

box.on_change = function(self, text)
  local what = text or ''
  -- **The carriage return of the band is the Enter key** (docs/90): it travels as a key and the box does not keep it, because a box of one
  -- line with a break inside is not what a person has written. It is done after sending it, and the second pass —the one that enters here with the
  -- clean text— finds no difference and sends nothing.
  typed = what
  send_the_difference(what)
  local clean = (what:gsub('[\r\n]', ''))
  if clean ~= what then
    typed = clean
    sent = clean
    self.text = clean
  end
  save_state()
end

kb = ui.keyboard()

-- **What the person left**: the view and what was in the box. The connected device is not there —it is the world and not the shape—.
local restored, restored_text = read_state()
if restored == nil then restored = 1 end
typed = restored_text or ''
sent = typed
box.text = typed
page = (restored == 2 and bt.connected() and cfg.bt()) and 2 or 1
if cfg.bt() then inform('the radio is already up, as it was left') end
if page == 2 then inform('back to the box: a device is connected') end

-- **And the band, if the alive view is the one that is due** (docs/30, docs/90): `kb:show` demands a box that takes keys and it is what makes the
-- system keyboard come out without any finger having to find the box. Without that the page would be a dead box on a board that has no
-- physical keys.
local function show_or_hide_the_band()
  if kb == nil then return end
  if page == 2 then
    kb.target = box
    kb:show('alpha')
  else
    kb:hide()
  end
end

-- **Opening this page means wanting to type in it** (1.0.8, the owner: *«If the app opens it has to activate the bt dev keyboard on»*): the report of the
-- keyboard can be **off** from the Bluetooth page (`bt dev keyboard off`), and a page that sends keys with the side off writes nothing and
-- does not say so anywhere —what is seen is an app that does not go—. Here it is turned on, and **it is turned off again on leaving only if we turned it on**:
-- the device a person has configured in the Bluetooth app has to keep being theirs (docs/30, docs/50).
--
-- **And it happens again when the page comes back** from an alarm window, because what is closed and opened again is the body of this file and
-- `on_close` has left the side as it was there (docs/30, docs/60).
local we_turned_the_keyboard_on = false
do
  local asked, was = pcall(bt.keyboard)
  if asked and was ~= true then
    local ok, now = pcall(bt.keyboard, true)
    we_turned_the_keyboard_on = (ok and now == true)
    if we_turned_the_keyboard_on then inform('the keyboard of this board is on, which is what this page sends') end
  end
end

layout()
show_or_hide_the_band()
paint(true)

-- **The view changes size when the band comes out or goes** (docs/30): the box goes back to its place and the page is painted again, because a
-- control that moves leaves the ink where it was.
function on_resize(width, height)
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
  -- **And the keyboard's side goes back as it was if this page turned it on** (1.0.8): what a person has turned off in the Bluetooth app
  -- another page does not turn on and leave on (docs/30, docs/50).
  if we_turned_the_keyboard_on then pcall(bt.keyboard, false) end
  -- **And the turn goes back to the system with this page** (0.190.281): the one that comes after —the home, another app— finds the
  -- glass as it was when this one opened, and not a landscape keyboard that nobody has asked for.
  if turned and ui.rotation() ~= turn_before then ui.rotation(turn_before) end
end

-- **The page's loop**: what it looks at each turn is the world —the radio and the device—, because the keys are carried by the system and there is no
-- need to ask anything. A hundred and twenty milliseconds is enough for a page that waits for someone to turn before a person lifts the finger.
local was_on = cfg.bt()
local was_connected = bt.connected()
while true do
  sys.delay(120):await()
  local now_on = cfg.bt()
  local now_connected = bt.connected()
  if page == 1 then
    if now_on ~= was_on or now_connected ~= was_connected then
      was_on = now_on
      was_connected = now_connected
      layout()
      paint(false)
    end
    if now_connected and now_on then
      inform('a device is connected, the box is its keyboard')
      note = ''
      page = 2
      layout()
      show_or_hide_the_band()
      paint(true)
      save_state()
    end
  elseif not now_connected then
    -- **The other device has gone**: the wait starts again and it is said. **And if what has turned off is Bluetooth, it goes back too**.
    page = 1
    was_on = now_on
    was_connected = false
    announce(now_on and 'the device went away, waiting again' or 'bluetooth is off, so nothing you type goes out')
    layout()
    show_or_hide_the_band()
    paint(true)
    save_state()
  end
end
