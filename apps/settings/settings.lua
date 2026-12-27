-- settings: **the system's panel of settings** (0.189.106, the owner: *«Lua app of system Settings … We will make a classic
-- settings panel, with tabs grouping controls by theme, buttons, textbox, togglebox, dropdowns…»*).
--
--   THE TABS       clock, CPU, disk, input, system, battery and privacy, in a strip of the system of three rows —the tabs
--                  of the kernel can make more than one since this version (0.189.106)—.
--   THE ROWS       **every control is the system's**: a `ui.checkbox` with its word inside, a `ui.selector` that
--                  opens a `ui.picker` of the system, a `ui.button` for the actions, a `ui.row` for what is only
--                  read and a `ui.dialog` for the questions. There is no drawing made by hand nor any list painted by
--                  the app. **What a row shows is read again from the door** every time it is placed, so
--                  what is seen there is what the system has accepted and not what the app has asked for (docs/45).
--   THE SIZE       **a new view gives every canvas of the page back what it had** (the lock of the screen makes one), so
--                  every write goes through `settle()`: if `ui.caps()` has the same size, it places and paints; if
--                  not, it builds everything again and leaves the ring on the control where it was (docs/45).
--   WHO WRITES     **the doors of the system**, which are the ones of the `cfg` command: `cfg.keyboard`, `cfg.boot`, `cfg.home`,
--                  `cfg.sort`, `cfg.turn`, `cfg.cursor`, `cfg.freq` (the three speeds the governor can use),
--                  `cfg.settings` (the app the button of the panel's settings opens), `cfg.lock`/`cfg.lock_on`/`cfg.lock_after`
--                  (the page that covers the glass, whether the lock is active and how many minutes without hands trigger it; 0.189.150),
--                  plus `time.tz`/`dst`/`week`/`set`, `fs.cfg`, `power.cpu` and `power.cpu_auto`. Every door **answers what
--                  is still standing**, and the page reads the value again after writing it: what is shown is what the
--                  system has accepted (docs/30, docs/70).
--   THE MEASURE    the CPU tab **says what the number of a turn is and what it is worth on this board**: the lap of
--                  `k = k + 1` gives the price of an instruction and `sys.stats()` the real turns the system has done and the
--                  part of Lua inside it (0.189.108, docs/75 and docs/95).
--
-- **What this app does not do yet, and why** (docs/45): the policy of thumbnails, the sessions on disk, the NTP at
-- boot, the painted paper of the background, its own splash and the PIN ask for a subsystem the kernel does not have; the rows are not there
-- so as not to show a door that opens nothing. **The sleep times are no longer on this list** (0.190.5): the kernel has the policy
-- of sleeping and the two rows of the Battery tab —`Sleep when idle` and `Sleep after`— turn it off, save it and tell it how much quiet time
-- it wants (docs/60).
--
-- **And what belongs to the app and not to the system**: the tab where it was and the control with the ring, in the usual `state` block.

local caps = sys.caps()

-- **The shape that is saved has not changed** (0.189.148): the `state` of this page is the tab and the name of the control with
-- the ring, and the two rows that the CPU tab gained are `read_row`s —`ui.row` is born `focusable = false`, so a read row
-- never takes the dial and its name never reaches the block—. A `kLayout` that went up here would throw away the tab a
-- person left for nothing, which is the one thing the block exists to remember (docs/30, docs/45 §5 bis).
-- **v2** (0.190.5): the `sleep` switch went from the System tab to the Battery one, and a block that says «tab 5 and ring at
-- `sleep`» is a pair that no longer exists; what a person had left is chosen again once and that is all (docs/30).
-- **v3** (0.192.57): the `leap` box of the Clock tab went away —the leap year is counted from the date and not chosen—, so
-- a block that had it with the ring is a pair that does not exist and is thrown away (docs/30, docs/60).
local kLayout = 'v4'   -- goes up when a control WITH FOCUS changes its name, or when the shape of the block changes
local kCheapMode = 'du'
-- **How long an hour from a server waits** (0.189.143): the same deadline the page of the time zone asks with, because the two
-- buttons are the same request and a person should not wait longer on one page than on the other (docs/30, docs/60).
local kSyncTimeoutMs = 8000

-- **The settings of a phone** (26/12/2026, the owner: *«A l'app settings per la placa android no han de sortir les següents
-- opcions … Pestanya Clock amagada … Pestanya Disk amagada … Pestanya battery: amagada … Pestanya privacy: amagada»*): a board
-- that is a phone —`caps.launcher`, the door to the apps of the phone— runs Android underneath, and the hour and its zone,
-- the disk and the erase of the flash, the cell and the sleep and the lock of the screen are Android's and not set from
-- here. What is left is the processor, the finger and the keyboard, and the apps the system opens: three tabs of the seven
-- (docs/30, docs/45).
local phone = caps.launcher == true
-- **The seven tabs the code builds rows for** and where each of them lands on the strip: a tab with no place on the strip
-- makes no row at all, so its controls are not made and the ring never stops on something nobody sees.
local kClockTab, kCpuTab, kDiskTab, kInputTab, kSystemTab, kBatteryTab, kPrivacyTab = 1, 2, 3, 4, 5, 6, 7
local ALL_TABS = { 'Clock', 'CPU', 'Disk', 'Input', 'System', 'Battery', 'Privacy' }
local TABS, place_of = {}, {}
if phone then
  TABS = { 'CPU', 'Input', 'System' }
  place_of = { [kCpuTab] = 1, [kInputTab] = 2, [kSystemTab] = 3 }
else
  TABS = ALL_TABS
  for i = 1, #ALL_TABS do place_of[i] = i end
end
local MARGIN, GAP, ROW, NOTE_H, TABS_H = 12, 8, 56, 56, 156
-- **The strip of the phone is one row** (26/12/2026): three tabs make a row of three and the seven make three rows of
-- three on a board of 540 px (docs/30, docs/90). One row and not three leaves the page to the rows that are left under it.
local kTabRow = 52

local page = 1
local hint = ''

local wid, hei = 0, 0

-- The words of the dropdowns, which are the app's and not the control's.
local HOURS, MINUTES, DAYS = {}, {}, {}
for i = 0, 23 do HOURS[i + 1] = string.format('%02d', i) end
for i = 0, 59 do MINUTES[i + 1] = string.format('%02d', i) end
for i = 1, 31 do DAYS[i] = string.format('%d', i) end
local MONTHS = { 'January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October',
                 'November', 'December' }
-- **The year is one more field of the clock** (0.190.144, the owner: *«Year (which is missing) and the "Set the clock" button on the same row»*): the page
-- had the hour, the minute, the day and the month and set the clock **with the year of that moment**, so a board whose calendar is in
-- another year could not be fixed from here. The list is this one and not a field with the digits because every other row of the page
-- is a card of the system (docs/45).
local kFirstYear = 2024
local YEARS = {}
for y = kFirstYear, kFirstYear + 20 do YEARS[#YEARS + 1] = string.format('%d', y) end

-- **The zones are whole hours** (0.189.142, the owner: *«Take out the +30 selection in the time zones, I have never seen
-- +X.5, always hours +1, -3, +3…»*): from -12:00 to +14:00, one hour per row, and no half hour in the list. The system **does**
-- accept any minute —`cfg tz 90` is an hour and a half and `time.tz` does not argue—, and a board set that way shows the row
-- empty (`empty = '-'`) instead of a number the dropdown cannot write back: what the page cannot say it does not say
-- by halves (docs/30, docs/60).
local OFFSETS = {}
for i = 1, (14 + 12) + 1 do
  local minutes = (i - 1) * 60 - 12 * 60
  local sign = (minutes < 0) and '-' or '+'
  local m = math.abs(minutes)
  OFFSETS[i] = string.format('%s%02d:%02d', sign, m // 60, m % 60)
end

local SPEEDS, SPEED_MHZ = { '80 MHz', '160 MHz', '240 MHz' }, { 80, 160, 240 }
-- **The two steps that are a setting** (0.190.175, the owner: *«the middle toggle, out»*): the DFS of the chip moves between a floor and
-- a ceiling and picks the frequencies of the middle itself, so 80 and 240 are the only two toggles and the `Speed` list keeps
-- the three values because with the scale off it is one speed and that is all (docs/50, docs/60).
local STEP_MHZ = { 80, 240 }
-- **The gears of the turn, with a name and not with a number** (0.189.107, the owner: *«Number of instructions per cycle …
-- Measurements must be made with Lua per turn, giving slow, normal, fast speed»*): a turn of the interpreter is the latency of the
-- glass and the keys, so a person chooses how long a finger may wait and not how many instructions the hook counts. The
-- milliseconds of each one are measured on this board when the tab is opened, and the numbers are the hook's own.
-- **And `Ultra-fast`** (26/12/2026, the owner: *«Afegeix "ultra-fast" com a opció del desplegable "Lua per turn"»*): a hundred
-- thousand instructions, twice the one of `Fast`, and the ceiling of the door is two hundred thousand (docs/30, docs/45).
local TURNS, TURN_VALUE = { 'Slow', 'Normal', 'Fast', 'Ultra-fast' }, { 5000, 20000, 50000, 100000 }
local CURSORS, CURSOR_MS = { '600 ms', '850 ms', '1 100 ms' }, { 600, 850, 1100 }
local UNITS = { 'auto', 'sd', 'littlefs' }
-- **The three times of quiet before the deep sleep** (0.190.9, the owner: *«add a time selector for the idle of settings->battery
-- (to do the DeepSleep)»*): the seconds are the setting (`cfg.idle`) and the words are the app's, like the hours of the clock.
local IDLE_SECONDS = { 300, 600, 900 }
local IDLE_WORDS = { '5 minutes', '10 minutes', '15 minutes' }
local WEEKS = { 'Monday', 'Sunday' }

-- ---------------------------------------------------------------- the `state` session
--
-- **The tab where it was and the control with the ring, and nothing else** (docs/30): the panel's settings are the system's and live in the
-- store of the kernel; what belongs to the page is where the person was.
local shape = { focus = nil }
local tabs, note
local rows = {}          -- per tab, the rows in order
local named = {}         -- the name of every control, for the session
local words_of = {}      -- the words of a checkbox, which come after the capsule
local refresh_of = {}    -- how what a row shows is read again

local session = nil

local function the_state()
  if session == nil then
    session = sys.session('state', 1024)
  end
  return session
end

local function save_state()
  local block = the_state()
  if block == nil then return end
  local lines = { kLayout, 'tab=' .. page }
  if shape.focus ~= nil then lines[#lines + 1] = 'focus=' .. shape.focus end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, 1024) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local was = {}
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then was[key] = value end
    end
  end
  if first then return nil end
  return was
end

-- ---------------------------------------------------------------- the cards of the system
--
-- **What a control asks for is done in the next turn and not inside its hook**: the system repaints the button that was released
-- after the hook has repainted the page, and a page painted inside the gesture keeps the old word where it no longer is
-- (docs/30, docs/90).
local wanted = nil
local card = nil
local card_field = nil
-- **The page is placed and painted again from inside a card**, and the cards are made before the two functions
-- that know how to do it: without the declaration up front, `layout` would be a global and the `wanted` would crash on the first tap (docs/45).
local layout, paint_page, settle, build

local function say(what)
  hint = what or ''
  if note ~= nil then note.text = hint end
end

-- **The card never reaches the bottom of the page**: a card of the system owns the fingers that fall on it, so the one way
-- out of a picker that changes its mind is a strip of paper beside it, and a card that ends at the bottom edge leaves no
-- paper to tap (docs/30, docs/90).
local kTapStrip = 40

local function card_top() return MARGIN + ((phone and kTabRow) or TABS_H) + GAP end

local function card_height()
  return math.max(240, hei - MARGIN - NOTE_H - kTapStrip - card_top())
end

local function close_card()
  if card ~= nil then
    card:release()
    card = nil
  end
  if card_field ~= nil then
    card_field.choosing = false
    card_field = nil
  end
end

local function open_picker(field, put_index)
  close_card()
  if type(field.items) ~= 'table' or #field.items == 0 then
    console.print('settings: the field ' .. tostring(field.label) .. ' has no values on this board')
    say('That setting offers no values on this board')
    return
  end
  local picker, why = ui.picker(wid - 2 * MARGIN, card_height())
  if picker == nil then
    console.print('settings: no card (' .. tostring(why and why.code or 'the memory') .. ')')
    return
  end
  picker.title = field.label
  picker.items = field.items
  picker.index = field.index
  picker.on_pick = function(self, index)
    wanted = function()
      close_card()
      if index ~= nil and index > 0 then put_index(index) end
      settle()
    end
  end
  picker:place(MARGIN, card_top())
  card, card_field = picker, field
  field.choosing = true
  ui.focus(picker)
  ui.present(kCheapMode)
end

-- **The question of an erase is a card of the system** (docs/30): `ui.dialog` with its title, its text and the two
-- buttons; the app only says what it wants to ask and what to do if the answer is yes.
local function ask(title, text, on_yes, on_no)
  close_card()
  local dialog, why = ui.dialog(wid - 2 * MARGIN, card_height())
  if dialog == nil then
    console.print('settings: no card for the question (' .. tostring(why and why.code or 'the memory') .. ')')
    return
  end
  dialog.title = title
  dialog.text = text
  dialog.accept = 'Erase'
  dialog.cancel = 'Keep'
  dialog.on_accept = function()
    wanted = function()
      close_card()
      if on_yes ~= nil then on_yes() end
      settle()
    end
  end
  dialog.on_cancel = function()
    wanted = function()
      close_card()
      if on_no ~= nil then on_no() end
      settle()
    end
  end
  dialog:place(MARGIN, card_top())
  card = dialog
  card_field = nil
  ui.focus(dialog)
  ui.present(kCheapMode)
end

-- ---------------------------------------------------------------- the rows

local function remember(on, name)
  if on then shape.focus = name end
end

-- **A checkbox row**: the control of the system with the word inside, which is how `life` uses it (docs/45).
local function check_row(tab, name, label, get, put)
  if place_of[tab] == nil then return nil end
  local box, why = ui.checkbox(2, 2)
  if box == nil then
    console.print('settings: no box for ' .. name .. ' (' .. tostring(why and why.code or 'the memory') .. ')')
    return nil
  end
  local words, why2 = ui.label(2, 2)
  if words == nil then
    box:release()
    console.print('settings: no words for ' .. name .. ' (' .. tostring(why2 and why2.code or 'the memory') .. ')')
    return nil
  end
  words.text = label
  words.valign = 'middle'
  box:add(words)
  words_of[box] = words
  box.checked = get() and true or false
  refresh_of[box] = function() box.checked = get() and true or false end
  box.on_focus = function(self, on) remember(on, name) end
  box.on_change = function(self, on)
    wanted = function()
      put(on)
      settle()
    end
  end
  named[name] = box
  local list_of_the_tab = rows[place_of[tab]]
  list_of_the_tab[#list_of_the_tab + 1] = box
  return box
end

-- **A row that is chosen**: the field of the system and the card it opens, with the translation between the number of the list and the
-- value of the system. **The value is read again from the door** after writing it, so a setting the system
-- refuses is seen to come back to what was there (docs/30).
local function choice_row(tab, name, label, items, get_index, put_index)
  if place_of[tab] == nil then return nil end
  local one, why = ui.selector(2, 2)
  if one == nil then
    console.print('settings: no field for ' .. name .. ' (' .. tostring(why and why.code or 'the memory') .. ')')
    return nil
  end
  one.label = label
  one.items = items
  one.empty = '-'
  one.index = get_index()
  refresh_of[one] = function() one.index = get_index() end
  one.on_open = function(self)
    wanted = function() open_picker(self, put_index) end
  end
  one.on_focus = function(self, on) remember(on, name) end
  named[name] = one
  local list_of_the_tab = rows[place_of[tab]]
  list_of_the_tab[#list_of_the_tab + 1] = one
  return one
end

-- **Half a page each thing** (0.190.144): a row of the tab is one control across the width, and two of them can share it —the hour and
-- the minute, the day and the month, the year and the button that writes it—. The pair lives in `rows` as a table of two, so the layout
-- walks the same list it always walks (docs/45).
local function pair_rows(tab, first, second)
  if first == nil or second == nil or place_of[tab] == nil then return end
  local list = rows[place_of[tab]]
  for i = 1, #list do
    if list[i] == first then
      for j = 1, #list do
        if list[j] == second then
          table.remove(list, j)
          break
        end
      end
      list[i] = { first, second }
      return
    end
  end
end

local function button_row(tab, name, label, on_click)
  if place_of[tab] == nil then return nil end
  local one, why = ui.button(2, 2)
  if one == nil then
    console.print('settings: no button for ' .. name .. ' (' .. tostring(why and why.code or 'the memory') .. ')')
    return nil
  end
  one.title = label
  -- **And what the button says is seen** (0.189.143): the action of a button runs in the loop of the page, and nothing presented after
  -- it, so the line under the rows —the one that says what the page has just done— was written and never painted: it only came up
  -- when something else repainted the page, and the owner found it on the glass with the clock he had just set. A button that
  -- leaves no card of its own asks for the page; one that opens a card (the question of an erase) leaves the work for the next
  -- turn, and the card paints itself (docs/30, docs/45).
  one.on_click = function()
    wanted = function()
      on_click()
      if wanted == nil then settle() end
    end
  end
  one.on_focus = function(self, on) remember(on, name) end
  named[name] = one
  local list_of_the_tab = rows[place_of[tab]]
  list_of_the_tab[#list_of_the_tab + 1] = one
  return one
end

-- **A row that is only read**: the `ui.row` of the system, with the name on the left and the number on the right. It is not
-- focusable and it is not written: what it says is what the board answered when the tab was placed (docs/30).
local function read_row(tab, name, label, get_text)
  if place_of[tab] == nil then return nil end
  local one, why = ui.row(2, 2)
  if one == nil then
    console.print('settings: no row for ' .. name .. ' (' .. tostring(why and why.code or 'the memory') .. ')')
    return nil
  end
  one.title = label
  -- **The name changes too**: a row that says the number it is talking about («a turn of 20 000») gets both from the same
  -- question, and the label is the one it was given when the answer has no name of its own (docs/45).
  refresh_of[one] = function()
    local title, detail = get_text()
    if title ~= nil then one.title = title end
    one.detail = detail or ''
  end
  named[name] = one
  local list_of_the_tab = rows[place_of[tab]]
  list_of_the_tab[#list_of_the_tab + 1] = one
  return one
end

-- **What a turn costs, measured and not copied** (0.189.107, the owner: *«Measurements must be made with Lua per turn»*): a lap of
-- `k = k + 1` is three instructions —ADDI, MMBINI and FORLOOP— and a known number of laps timed with `sys.time_ms()` says what
-- an instruction costs with the kernel's turn already inside it; `sys.turn()` says how many instructions a turn is worth, so
-- the milliseconds of one turn are that arithmetic and nothing else. The cheapest of three tries, because a page of ink that
-- is still going up only ever adds time (docs/75, docs/95, and `apps/luaperf` is the whole recipe).
local us_per_lap = nil

local function measure_a_lap()
  if us_per_lap ~= nil then return us_per_lap end
  local function spin(n)
    local k = 0
    for i = 1, n do k = k + 1 end
    return k
  end
  local best = nil
  for _ = 1, 3 do
    local laps = 8000
    local started = sys.time_ms()
    spin(laps)
    local ms = sys.time_ms() - started
    if ms > 0 then
      local us = ms * 1000 / laps
      if best == nil or us < best then best = us end
    end
  end
  us_per_lap = best
  return best
end

local function turn_ms()
  local us = measure_a_lap()
  if us == nil then return nil end
  return (sys.turn() / 3) * us / 1000
end

-- **The tempos, from the table of counters** (0.189.108, the owner: *«if possible take the tempos of the Lua apps from the statistics,
-- so one can judge which is the magic number and which values are safe for both systems»*): `sys.stats(<word>)`
-- answers the calls and the microseconds of one meter and a page divides them, because what decides a turn is the mean and
-- not the total. `kernel.loop` is the whole lap of the system, `lua.run` the part of Lua inside it and `lua.call` a call of an
-- app to the system (docs/30, docs/75, docs/95).
local function stats_of(word)
  if sys.stats == nil then return nil, nil end
  local calls, us = sys.stats(word)
  if calls == nil or calls == 0 then return nil, nil end
  return calls, us
end

local function mean_us(word)
  local calls, us = stats_of(word)
  if calls == nil then return nil end
  return us / calls
end

-- **What a counter costs per turn of the system**: `lua.run` is counted once for every entry into Lua and what it pays again
-- is the turn of the kernel, so the part of Lua in a turn is its total between the turns and not its own
-- mean (docs/30, docs/95).
local function per_turn_us(word)
  local turns = stats_of('kernel.loop')
  local _, us = stats_of(word)
  if turns == nil or us == nil then return nil end
  return us / turns
end

-- **What the number of a turn means, said in the owner's words** (0.189.107: *«the number is instructions of the LUA virtual
-- machine it can run per turn»*): the line under the rows is the definition and the rows are the numbers —the slice in
-- force and what it costs here, the mean of a turn of the system and the part of it that is Lua—, so a person
-- reads what the number is and what it is worth before moving it (docs/75, docs/95).
local kTurnNote = 'Instructions of the Lua VM in one turn'

-- **The whole turn, and which part of it goes waiting** (0.189.148): `kernel.loop` is the lap of the system with everything inside
-- —the app, the devices, the clock— and `queue.wait` is the piece that spent time stopped at the queue of events, which
-- is also inside the turn. The number alone deceives: on a quiet board almost everything is waiting, and that is why the kernel separated
-- the two counters (`meter.h`, 0.189.85) —a turn of ten milliseconds is work or it is silence, and they are two different lives
-- for the board— (docs/30, docs/95).
local function whole_turn_us()
  return mean_us('kernel.loop')
end

local function turn_wait_us()
  local turns = stats_of('kernel.loop')
  local wait_calls, wait_us = stats_of('queue.wait')
  if turns == nil or wait_calls == nil or wait_us == nil then return nil end
  return wait_us / turns
end

local function us_text(us)
  if us == nil then return '-' end
  if us >= 1000 then return string.format('%d ms', math.floor(us / 1000 + 0.5)) end
  return string.format('%d us', math.floor(us + 0.5))
end

-- **The turn, said in the log with how many laps it has been measured over** (0.189.148): the rows are read when the page is laid out, and
-- a board that opens straight onto this tab has taken one turn —so the number is a curiosity and not a measurement—; the line
-- under it says the count, which is the only thing that tells the two apart, and it is written when a person opens the tab
-- and not on every paint, because a line per turn is a console nobody reads (docs/30, docs/95).
local function note_the_turn()
  local calls = stats_of('kernel.loop') or 0
  -- **And on the PC the turn is the PC's** (0.189.148): `kernel.loop` is measured with the real clock, and on this machine
  -- that clock is the PC's —a fast one— while `lua.run` is the model of what it would cost on the board (`--lua-cpu`,
  -- sixty nanoseconds an instruction). On the board the two are the same coin and the piece of Lua fits inside the turn; on
  -- the emulator not, and that is why the line says it instead of letting the sum not add up (docs/85, docs/95).
  console.print(string.format('settings: a whole turn is %s over %d %s, %s of it waiting%s',
                              us_text(whole_turn_us()), calls, (calls == 1) and 'turn' or 'turns',
                              us_text(turn_wait_us()),
                              sys.emulator and ' (the clock of this PC, not the board\'s)' or ''))
end

-- **The speeds the governor can use**: the list the door answers, which is the same mask the policy reads.
local function allowed(mhz)
  local list = cfg.freq() or {}
  for _, one in ipairs(list) do
    if one == mhz then return true end
  end
  return false
end

local function index_of(list, value)
  for i, one in ipairs(list) do
    if one == value then return i end
  end
  return 0
end

-- ---------------------------------------------------------------- the hour and the date
--
-- **The epoch of a local moment is made by the system** (0.189.130): `time.epoch` is the inverse of `time.date()` and carries the offset of the
-- board —the hour of the map and the daylight saving hour—, which is the same number the strip of the bar and the rest of the pages use.
-- Here there was the civil arithmetic and the offset of the map by hand, and it ignored `time.dst()`: a clock set from this page
-- with the summer marked stayed an hour off the one the page of the time zone said (docs/30, docs/60).
-- **And the day that does not exist is said as such** (0.189.142): the column of days offers the thirty-first of every month, and the
-- system refuses the thirty-first of February and the one of the months of thirty. Before, the number became the second of March and the page
-- said the day the person had chosen; now it returns `nil` and a sentence, and a page that said «this board has no
-- calendar» would be saying a lie about a day (docs/30, docs/60).
local function epoch_of(year, day, month, hour, minute)
  local today = time.date()
  if today == nil then return nil, 'This board has no calendar to write an hour into' end
  local at = time.epoch(year, month, day, hour, minute)
  if at == nil then return nil, string.format('%d %s does not exist', day, MONTHS[month]) end
  return at
end

-- **Daylight saving time is one hour and one single place says it** (docs/60): the box writes `time.dst` and the offset of the board is the
-- map's plus this one, exactly as `cfg::offset_minutes` counts it.
local kDaylightMinutes = 60

local function tz_text(minutes)
  local sign = (minutes < 0) and '-' or '+'
  local m = math.abs(minutes)
  return string.format('%s%02d:%02d', sign, m // 60, m % 60)
end

-- **The row of the zone shows the effective hour** (0.189.141): `time.offset()` is the number the glass shows everywhere
-- —the strip of the bar, the page of the time zone and this row—, and what it saves is `time.tz()`, the number of the map.
local function tz_here() return tz_text(time.offset()) end

-- **And the number of the map behind an offset of the glass**: while the box of summer is ticked they are an hour apart, and the row
-- knows how much because it asks the same door the box writes. Until 0.189.140 it saved what it showed, so accepting
-- the value that was already on the screen moved the clock of the board one hour more (docs/30, docs/60).
local function map_minutes(showing)
  return showing - (time.dst() and kDaylightMinutes or 0)
end

-- ---------------------------------------------------------------- the tabs and the rows

-- **The words of a checkbox come after the capsule, and the capsule is only known when the row has width**: the child
-- of a `ui.checkbox` is a label and the system says its box with `cb:box()`, which is the measure of the picture and not a number
-- of the app (docs/30, docs/45).
local function place_at(control, x, y, width, h)
  -- **What a row shows is read again from the system before placing it** (0.190.146): the field of a choice keeps the
  -- `index` the app gave it and a control that changed its tone has to be read before the page is composed, not after: the refresh
  -- that went at the end said the right value and the page painted it old, which is the button that came up full (docs/30, docs/45).
  local refresh = refresh_of[control]
  if refresh ~= nil then refresh() end
  control:resize(width, h)
  control:place(x, y)
  local words = words_of[control]
  if words ~= nil then
    local left = control:box() + 10
    words:resize(math.max(0, width - left - 8), h)
    words:place(left, 0)
  end
end

local function place(control, y, h)
  local width = wid - 2 * MARGIN
  if type(control) == 'table' and control[1] ~= nil then
    local half = (width - GAP) // 2
    place_at(control[1], MARGIN, y, half, h)
    place_at(control[2], MARGIN + half + GAP, y, width - half - GAP, h)
    return
  end
  place_at(control, MARGIN, y, width, h)
end

function layout()
  -- **The tone of a button is decided on every page and with the control that is placed there** (0.190.146): a `refresh_of` keyed on the control
  -- of the build in hand was lost when the page was made again —the view changes size and `settle` builds it a second time—, and the
  -- button that was left on the glass was the new one, without the tone. `named` is filled again by every build, so this is the same control that is
  -- about to be placed (docs/30, docs/45).
  if named.ntp ~= nil then
    named.ntp.disabled = (not caps.net_wifi) or (net.stored() == nil)
  end
  local strip_height = phone and kTabRow or TABS_H
  tabs:resize(wid - 2 * MARGIN, strip_height)
  tabs:place(MARGIN, MARGIN)
  local function park(control)
    if type(control) == 'table' and control[1] ~= nil then
      park(control[1])
      park(control[2])
    else
      control:place(0, hei + 400)
    end
  end
  for i = 1, #TABS do
    for _, control in ipairs(rows[i] or {}) do
      park(control)
    end
  end
  local y = MARGIN + strip_height + GAP
  for _, control in ipairs(rows[page] or {}) do
    place(control, y, ROW)
    y = y + ROW + GAP
  end
  if note ~= nil then
    note:resize(wid - 2 * MARGIN, NOTE_H)
    note:place(MARGIN, hei - MARGIN - NOTE_H)
    note.text = hint
  end
end

function paint_page()
  ui.clear(15, kCheapMode)
  ui.present(kCheapMode)
end

-- **A write can make the glass again** (0.189.106): the lock of the screen takes the bar away and the system makes the
-- view again, and a view made again gives every canvas of the page back —the control the finger pressed included—, so the
-- page is built again in the box it has now. Every road that writes asks this instead of laying the page out, and a page
-- whose box has not changed is the page it already had: one comparison and one present, which is what a write always cost
-- (docs/30, docs/45, docs/90).
function settle()
  local c = ui.caps()
  if c.width == wid and c.height == hei then
    layout()
    paint_page()
    return
  end
  wid, hei = c.width, c.height
  close_card()
  words_of, refresh_of, named = {}, {}, {}
  if not build() then return end
  layout()
  paint_page()
  if shape.focus ~= nil and named[shape.focus] ~= nil then ui.focus(named[shape.focus]) end
end

function build()
  local c = ui.caps()
  wid, hei = c.width, c.height
  for i = 1, #TABS do rows[i] = {} end

  local why
  tabs, why = ui.tabs(2, 2)
  if tabs == nil then
    console.print('settings: no strip of tabs (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  tabs.items = TABS
  tabs.index = page
  tabs.scale = 2
  tabs.on_change = function(self, index)
    if index == nil or index == page then return end
    wanted = function()
      close_card()
      page = index
      say('')
      -- **The measure is made when somebody looks at the processor** (0.189.107): the milliseconds of a turn are what the numbers of
      -- the slice are worth on this board, so they are measured the first time the tab is opened and said in the line
      -- under the rows, which is where a person looks after moving something (docs/75, docs/95).
      if page == place_of[kCpuTab] then
        say(kTurnNote)
        note_the_turn()
      end
      settle()
      save_state()
    end
  end
  named.tabs = tabs

  note, why = ui.label(2, 2)
  if note == nil then
    console.print('settings: no line of help (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  note.text = ''
  note.scale = 2

  -- ---- the tab of the clock: the hour, the date, and the three settings of the calendar
  local today = time.date()
  local clock = {
    hour = (today ~= nil) and today.hour or 0,
    minute = (today ~= nil) and today.min or 0,
    day = (today ~= nil) and today.day or 1,
    month = (today ~= nil) and today.month or 1,
    -- **A year out of the list is not a valid choice** (0.200.33): a board with no epoch answers 1970 —or an hour the list does
    -- not have— and the selector that takes it refuses the page with `a selector's index is not a value it can use`, so
    -- what is read from the clock is put inside its list before asking it (docs/30, docs/60).
    year = (today ~= nil) and math.max(kFirstYear, math.min(kFirstYear + 20, today.year)) or kFirstYear,
  }
  choice_row(1, 'hour', 'Hour', HOURS, function() return clock.hour + 1 end, function(index)
    clock.hour = index - 1
    say('')
  end)
  choice_row(1, 'minute', 'Minute', MINUTES, function() return clock.minute + 1 end, function(index)
    clock.minute = index - 1
    say('')
  end)
  choice_row(1, 'day', 'Day', DAYS, function() return clock.day end, function(index) clock.day = index end)
  choice_row(1, 'month', 'Month', MONTHS, function() return clock.month end, function(index) clock.month = index end)
  choice_row(1, 'year', 'Year', YEARS, function() return clock.year - kFirstYear + 1 end,
             function(index) clock.year = kFirstYear + index - 1 end)
  local set_the_clock = button_row(1, 'setclock', 'Set', function()
    local epoch, why_not = epoch_of(clock.year, clock.day, clock.month, clock.hour, clock.minute)
    if epoch == nil then
      say(why_not)
      console.print('settings: the clock was not set: ' .. tostring(why_not))
      return
    end
    local ok, kept = pcall(time.set, epoch)
    if ok and type(kept) == 'number' then
      say(string.format('The clock is set to %02d:%02d, %d %s %d', clock.hour, clock.minute, clock.day,
                        MONTHS[clock.month], clock.year))
      console.print(string.format('settings: the clock is set to %02d:%02d on day %d of month %d of %d', clock.hour,
                                  clock.minute, clock.day, clock.month, clock.year))
    else
      say('This board does not take an hour')
      console.print('settings: the clock refuses the hour (' .. tostring(ok and kept or kept.code) .. ')')
    end
  end)
  -- **Two things that are chosen together go on the same row** (0.190.144, the owner: *«Hour and Minute on the same row. Day and the month
  -- too. Year and the "Set the clock" button on the same row»*): the half of the page is `pair_rows`, and the row is one control on each
  -- half —the hour and the minute, the day and the month, the year and the button that writes them (docs/45).
  pair_rows(1, named.hour, named.minute)
  pair_rows(1, named.day, named.month)
  pair_rows(1, named.year, set_the_clock)
  -- **The box of the summer says the two numbers** (0.189.141): the zone of the map and the hour of the board, which are an hour
  -- apart while it is ticked, so the line under the rows and the row of the zone cannot disagree about what moved (docs/30).
  check_row(1, 'dst', 'Daylight saving time', function() return time.dst() end, function(on)
    time.dst(on)
    console.print(string.format('settings: daylight time %s, the zone is %s and the board shows %s',
                                on and 'on' or 'off', tz_text(time.tz()), tz_text(time.offset())))
  end)
  choice_row(1, 'tz', 'Time zone', OFFSETS, function() return index_of(OFFSETS, tz_here()) end, function(index)
    local text = OFFSETS[index]
    local sign = (text:sub(1, 1) == '-') and -1 or 1
    local h, m = text:match('^[+-](%d+):(%d+)$')
    if h == nil then return end
    -- **The hour chosen is the glass's; the one that is saved is the map's** (0.189.141): `kDaylightMinutes` comes out of what the
    -- person chose, because the box of summer has already written its own hour (docs/30, docs/60).
    local kept = map_minutes(sign * (tonumber(h) * 60 + tonumber(m)))
    time.tz(kept)
    console.print(string.format('settings: zone %s, and the board shows %s', tz_text(kept), tz_text(time.offset())))
  end)
  if sync_btn ~= nil then
  end
  choice_row(1, 'week', 'First day', WEEKS, function() return (time.week() == 7) and 2 or 1 end,
             function(index) time.week((index == 2) and 7 or 1) end)
  -- **The switch of the sky** (0.192.63, the owner: *«If the signal can be used to set the hour and the time zone of the system:
  -- add the option to the Settings->Clock app, a ToggleBox "Sync with GPS" (disabled when the system has no gps)»*). On,
  -- the clock of the board and its RTC are set with the date of the receiver, and the time zone with the longitude —the hour of the sun—,
  -- because the NMEA carries no zone (docs/30, docs/60).
  --
  -- **And on a board that does not look at the sky it is seen and cannot be touched**: the dial does not go there (it is not focusable) and the box is painted
  -- off, which is what this system knows how to do with a control that is no use on this board —the button of the network does the same
  -- when there is no wifi saved— (docs/30, docs/45).
  local gps_box = check_row(1, 'gpssync', 'Sync with GPS', function()
    local ok, on = pcall(cfg.gps_sync)
    return ok and on == true
  end, function(on)
    local ok, kept = pcall(cfg.gps_sync, on)
    if not ok then
      say('This board does not look at the sky')
      console.print('settings: the sky cannot set the clock here (' .. tostring(kept and kept.code or 'no door') .. ')')
      return
    end
    say(on and 'The clock is set from the sky' or 'The clock is set by hand again')
    console.print(string.format('settings: gps sync %s, the clock is %s', on and 'on' or 'off',
                                tz_text(time.offset())))
  end)
  if gps_box ~= nil and not caps.gps then
    gps_box.focusable = false
    gps_box.border = 8
    gps_box.mark = 8
    local words = words_of[gps_box]
    if words ~= nil then
      words.text = 'Sync with GPS (none)'
      words.color = 8
    end
  end
  -- **The button of the hour waits for the answer and tells the truth** (0.189.143): `net.ntp` is a promise of the kernel's queue like every
  -- other request of the radio, and this button was calling it **without `await`**: `pcall` answered `true` with the promise in
  -- its hand, so the page said *«The hour comes from the network»* on a board with no network saved —the commonest board there
  -- is— and the clock it promised had never been set. The shape is the one the page of the time zone has: the promise inside a
  -- `pcall` with a deadline, and the sentence for a person instead of the code of the kernel (docs/30, docs/60).
  -- **With no network saved the button is seen and cannot be pressed** (0.190.145, the owner: *«let the "Sync from the
  -- network" button come up disabled if there is no wifi saved»*): `net.stored()` is the network the board remembers —the one `wifi` and `provision` write—
  -- and it is asked every time the row is placed, so the button comes alive the moment a network is saved without leaving the page
  -- (docs/30, docs/45).
  button_row(1, 'ntp', 'Sync from the network', function()
    local why = 'this board has no radio'
    local ok = false
    if caps.net_wifi then
      local asked, answer = pcall(function() return net.ntp(nil, kSyncTimeoutMs):await() end)
      ok = asked and answer == true
      if not asked then
        local code = (type(answer) == 'table') and answer.code or nil
        if code == 'E_NONET' then
          why = 'no network saved'
        elseif code == 'E_NORADIO' then
          -- **The killswitch of the panel and not a broken radio** (1.0.19): this page may read the state of every key and it does
          -- not turn them —the key is the person's—, so the row asks and says which key is closed (docs/30, docs/40, docs/50).
          why = 'the Wi-Fi key of the panel is off'
        elseif code == 'E_TIMEOUT' then
          why = 'the server did not answer'
        elseif code == 'E_BUSY' then
          why = 'the radio is busy'
        else
          why = 'the request did not go out'
        end
      end
    end
    if ok then
      say('The hour comes from the network')
      console.print('settings: the time server set the clock')
    else
      say('No clock: ' .. why)
      console.print('settings: no clock: ' .. why)
    end
  end)

  -- ---- CPU: **the policy, the floor and the ceiling, and the gear of the turn** (0.189.107, 0.190.175; the owner: *«(dropdown)
  -- Speed … [X] Frequency scaling allowed: [X] 80Mhz [X] 160Mhz [X] 240Mhz»*, and then: *«the middle toggle, out»*).
  -- The switch is the policy —on, the chip's power management moves the processor between the floor and the ceiling by its own
  -- load; off, the board runs at `Speed` and nothing else— and the **two** boxes are the floor and the ceiling: `esp_pm` decides the
  -- frequencies of the middle (160 included) and that is why they cannot be allowed or forbidden one by one (docs/50, docs/60).
  --
  -- **And on a phone the policy of the processor is Android's** (26/12/2026, the owner: *«Pestanya CPU sense els toggle
  -- d' Allow XX Mhz i Automatic scaling, tampoc el desplegable Speed»*): what is left is how much Lua a turn is worth and
  -- what the system is really costing, which is the part of this tab that says something about the board and not about
  -- the chip of a phone (docs/30, docs/45).
  if not phone then
    check_row(kCpuTab, 'autospeed', 'Automatic scaling', function() return power.cpu_auto() end,
              function(on) power.cpu_auto(on) end)
    for _, mhz in ipairs(STEP_MHZ) do
      check_row(kCpuTab, 'freq' .. mhz, 'Allow ' .. mhz .. ' MHz', function() return allowed(mhz) end,
                function(on) cfg.freq(mhz, on) end)
    end
    choice_row(kCpuTab, 'speed', 'Speed', SPEEDS, function() return index_of(SPEED_MHZ, power.cpu()) end,
               function(index)
                 power.cpu(SPEED_MHZ[index])
                 say(kTurnNote)
               end)
  end
  choice_row(2, 'turn', 'Lua per turn', TURNS, function() return index_of(TURN_VALUE, cfg.turn()) end,
             function(index)
               cfg.turn(TURN_VALUE[index])
               say(kTurnNote)
             end)
  -- **What the turn that is set costs, measured here** (0.189.107): the slice is a number of instructions of the Lua VM and
  -- what a person needs to judge it is the milliseconds the glass and the keys wait for it, which is the slice divided by the
  -- price of an instruction on this board (docs/75, docs/95).
  read_row(2, 'cost', 'A turn', function()
    local ms = turn_ms()
    return string.format('A turn of %s', sys.turn()), (ms ~= nil) and string.format('%d ms', math.floor(ms + 0.5)) or '-'
  end)
  -- **And what the system is really doing**: the mean of a **whole** turn of the kernel and how many there have been, which is the
  -- number the row above only *forecasts*: there the arithmetic comes from the price of an instruction and the slice chosen, and
  -- here it comes from the clock. If the two do not look alike, what fails is the forecast or the board, and a person has to
  -- be able to see it (0.189.148, docs/30, docs/95).
  read_row(2, 'whole', 'A whole turn', function()
    local calls, us = stats_of('kernel.loop')
    if calls == nil then return nil, 'nothing counted' end
    -- **The number alone, and the count in the log** (0.189.148): the row used to say `12, 338 us each`, and a row that says a count
    -- and a time side by side reads as one thousand two hundred and thirty-eight microseconds. What a person wants here is the
    -- time; the number of turns the mean is worth is in the line of the log and in `stats` (docs/30, docs/95).
    return nil, us_text(us / calls)
  end)
  -- **And which piece of that turn is waiting and not work** (0.189.148): `queue.wait` is the time stopped at the queue, which the
  -- clock of the turn also counts. Without this row, «a whole turn: 10 ms» reads as a saturated CPU when it is a
  -- board waiting for a key; with it, the piece of work is what is left (docs/30, docs/95).
  read_row(2, 'waiting', 'Of that, waiting', function()
    local us = turn_wait_us()
    if us == nil then return nil, '-' end
    return nil, us_text(us)
  end)
  read_row(2, 'lua', 'Of that, Lua', function()
    local us = per_turn_us('lua.run')
    if us == nil then return nil, '-' end
    return nil, us_text(us)
  end)

  -- ---- Disc
  local function format_volume(root, what)
    ask('Erase ' .. what, 'Every file of ' .. what .. ' goes away, and it cannot be taken back.',
        function()
          local ok, err = pcall(fs.format, root)
          if ok then
            say(what .. ' is empty')
            console.print('settings: ' .. what .. ' is empty')
          else
            say(what .. ' could not be erased')
            console.print('settings: ' .. what .. ' refused the format (' .. tostring(err and err.code or err) .. ')')
          end
        end)
  end
  choice_row(3, 'unit', 'Preferred disk', UNITS, function() return index_of(UNITS, (fs.cfg() or {}).unit or '') end,
             function(index) fs.cfg(UNITS[index]) end)
  -- **Where the data of the apps lives, which is the preferred disk above** (0.190.8, the owner: *«why are the historic
  -- data of Battery and TimeClock lost when a new firmware is uploaded? … and I have SD»*): `/data/<id>/` was the flash always and `-t uploadfs` rewrites
  -- the whole partition, and now it follows the same choice as `/cfg` — a single preference, because two could say different
  -- things and because the Paper has no DRAM for two answers. This row **reads the mount** and not a door of `cfg`:
  -- what it shows is where it has really ended up, which is what a person wants to know before flashing (docs/30, docs/70, docs/80).
  read_row(3, 'ground', 'Apps data', function()
    for _, one in ipairs(fs.mounts() or {}) do
      if one.path == '/data' then
        return nil, (one.type == 'sd') and 'the card' or 'the flash'
      end
    end
    return nil, 'nowhere'
  end)
  button_row(3, 'format-nvs', 'Format the store', function() format_volume('/nvs', 'the store') end)
  button_row(3, 'format-flash', 'Format the flash', function() format_volume('/littlefs', 'the flash') end)
  button_row(3, 'format-sd', 'Format the card', function() format_volume('/sd', 'the card') end)

  -- ---- Input
  local keyboards = cfg.keyboards() or {}
  choice_row(4, 'keyboard', 'Keyboard', keyboards, function() return index_of(keyboards, cfg.keyboard() or '') end,
             function(index) cfg.keyboard(keyboards[index]) end)
  choice_row(4, 'cursor', 'Cursor blink', CURSORS, function() return index_of(CURSOR_MS, cfg.cursor()) end,
             function(index) cfg.cursor(CURSOR_MS[index]) end)
  check_row(4, 'sort', 'Order by uses', function() return cfg.sort() end, function(on) cfg.sort(on) end)
  -- ---- **The regime of the scans of the glass** (0.190.107, the owner: *«add to Settings->Input a toggle that says "Adaptative touch scan",
  -- this option turns on or off the behaviour of the panel of lowering the sensitivity and raising it when there is a finger. Leaving the panel at maximum
  -- speed while the device is awake»*). On —and that is how it comes from the factory— the glass lowers the scans when nobody is there and
  -- raises them with a finger; off it stays at maximum while the board is awake. **Sleep does not go through here**: a nap or a deep sleep configure the
  -- glass as they need it, and the row is only there on the boards that have a glass (docs/30, docs/45, docs/50).
  -- **The scan of the glass is Android's on a phone** (26/12/2026, the owner: *«Pestanya input; Treu l'"adaptative touch scan"
  -- i el Bluetooth keyboard»*): the panel is not the board's to set there (docs/30, docs/45).
  if caps.touch and not phone then
    check_row(kInputTab, 'touchscan', 'Adaptative touch scan', function() return cfg.touch_adaptive() ~= false end,
              function(on) cfg.touch_adaptive(on) end)
  end
  -- ---- **The button below the glass** (0.190.110, the owner: *«Add to Settings->Input a Toggle to enable or disable it "Use software
  -- button"»*). The row is only there on the boxes that have the circle —`button.software()` is the hardware and not the switch—, and what it does is
  -- say whether the system turns that zone of the touch into one more key: the second button of the board, at the front, which acts as *back* (docs/30, docs/45).
  local has_software = false
  if button and button.software ~= nil then
    local ok_sw, sw = pcall(button.software)
    has_software = (ok_sw and sw == true)
  end
  if has_software then
    check_row(4, 'swbutton', 'Use software button', function() return cfg.software_button() ~= false end,
              function(on) cfg.software_button(on) end)
  end
  do
    local boots = cfg.boots() or {}
    choice_row(4, 'boot', 'Boot picture', boots, function() return index_of(boots, cfg.boot() or '') end,
               function(index) cfg.boot(boots[index]) end)
  end
  -- **And the Bluetooth keyboard** (0.190.180, the owner: *«add bluetooth to the project, let us do an experiment»*): the board can be a
  -- keyboard for a phone or a computer, and that is a way of typing like the keys and the glass, so the row lives here and not on
  -- System. **A board with no radio has no row**: a door that leads nowhere is not shown (docs/30, docs/45, docs/50).
  --
  -- **And what the row has to say is not only a taste**: while it is on, the chip **does not nap** —a light sleep stops the clocks the
  -- link lives on— and the sentence says so when it is turned on, because what a person notices is that the board spends a little more battery (docs/50, docs/60).
  local ok_bt, has_bt = pcall(bt.available)
  if ok_bt and has_bt == true and not phone then
    check_row(4, 'bt', 'Bluetooth keyboard', function() return cfg.bt() == true end, function(on)
      local asked = cfg.bt(on)
      local standing = (asked == true)
      if on and not standing then
        say('The radio did not come up, and the reason is in the log')
      else
        say(standing and 'This board is offered as a keyboard' or 'The keyboard is off')
      end
      console.print(string.format('settings: bluetooth keyboard is %s%s', standing and 'on' or 'off',
                                  standing and ', and the waits are spent awake' or ''))
    end)
  end

  -- ---- System: **the three apps the system opens for a person** (0.189.109, the third at 0.189.150): the one that comes
  -- up with the board (`cfg.home`), **the one the gear of the panel opens** (`cfg.settings`, the owner: *«Add a selector
  -- of app to manage the settings … on the tab "System" where it says "App at start" then the same»*) and **the one that covers the
  -- glass when the system locks** (`cfg.lock`). The list is the apps of this disk and `none` for all three, which are the
  -- same door and the same words (docs/30, docs/40).
  -- **The list of apps of this disk, and the two below are the same door** (0.189.109): `none` first —an app that is not there
  -- is a choice and not a hole— and then everything the disk has. **The app of the settings is not offered as a start app** (a page
  -- that opens the settings is not the page a board starts with), but it is in the list of the button, which is its place.
  local every = {}
  local ok, mine = pcall(apps.list)
  if ok and type(mine) == 'table' then
    for _, id in ipairs(mine) do every[#every + 1] = id end
  end
  local list = { 'none' }
  for _, id in ipairs(every) do
    if id ~= 'settings' then list[#list + 1] = id end
  end
  -- **The three names the owner asked for** (0.189.150): `Home` is the app of the start, `Settings` the one of the button of the panel and **`Lock`
  -- the one that covers the glass**. The names are the owner's and the value is the app's, so a page that says `Home` is saying what
  -- the setting is and not the name of a variable (docs/30, docs/45).
  choice_row(5, 'home', 'Home', list, function() return index_of(list, cfg.home() or 'none') end,
             function(index) cfg.home(list[index]) end)
  local gears = { 'none' }
  for _, id in ipairs(every) do gears[#gears + 1] = id end
  choice_row(5, 'gear', 'Settings', gears, function()
    local id = cfg.settings() or ''
    if id == '' then return 1 end
    return index_of(gears, id)
  end, function(index)
    cfg.settings((index == 1) and 'none' or gears[index])
  end)
  local locks = { 'none' }
  for _, id in ipairs(every) do locks[#locks + 1] = id end
  choice_row(5, 'lock', 'Lock', locks, function()
    local id = cfg.lock() or ''
    if id == '' then return 1 end
    return index_of(locks, id)
  end, function(index)
    cfg.lock((index == 1) and 'none' or locks[index])
  end)

  -- ---- **How many lines a person wants to see** (0.190.89, the owner: *«Add "Log level" to Settings->System with the log levels, by
  -- default Debug (like the log command)»*): the threshold of the log, with the four words of the prompt (`cfg loglevel`) and the default that
  -- is what the system has always done —**Debug, everything**—. What the row shows is what the ring obeys, and lowering it does not erase what
  -- is already there: what it does is that nothing from below reaches it (docs/30, docs/45, docs/50).
  local LOG_LEVELS = { 'Debug', 'Info', 'Warning', 'Error' }
  local LOG_WORDS = { 'debug', 'info', 'warn', 'error' }
  choice_row(5, 'loglevel', 'Log level', LOG_LEVELS, function()
    return index_of(LOG_WORDS, cfg.loglevel() or 'debug')
  end, function(index)
    local word = LOG_WORDS[index]
    local now = cfg.loglevel(word)
    say(string.format('The log keeps the lines from %s up', LOG_LEVELS[index]))
    console.print(string.format('settings: the log is %s (%s)', tostring(now), word))
  end)

  -- ---- **The light of the glass** (0.190.106, the owner: *«Add to Settings->System a toggle with "Use backlight" and a dropdown selector with
  -- every possible value of the backlight (if the device has no led declared as backlight this option comes up disabled)»*). What
  -- the board says is what rules: `led.caps().backlight` is true when its light is **the one of the glass** and not a light that says things, and
  -- `max` is the ceiling of that light. The list are the possible values spread over twenty steps —the duty of an eight-bit PWM has
  -- two hundred and fifty-six, and a dropdown of two hundred and fifty-six rows on a glass of ink is used by nobody— and the row that has no
  -- hardware behind **is there and cannot be touched**, which is what the same message asks for (docs/30, docs/45, docs/50).
  local light_caps = nil
  local read_caps = led and led.caps
  if read_caps ~= nil then
    local ok_caps, caps_light = pcall(read_caps)
    if ok_caps and type(caps_light) == 'table' then light_caps = caps_light end
  end
  local has_backlight = (light_caps ~= nil and light_caps.backlight == true and (light_caps.count or 0) > 0)
  local ceiling = (has_backlight and (light_caps.max or 255) or 255)
  local LIGHT_NAMES, LIGHT_VALUES = {}, {}
  for step = 1, 20 do
    local value = math.floor(ceiling * step / 20)
    if value < 1 then value = 1 end
    LIGHT_NAMES[#LIGHT_NAMES + 1] = string.format('%d%%', step * 5)
    LIGHT_VALUES[#LIGHT_VALUES + 1] = value
  end
  local light_switch = check_row(5, 'backlight', 'Use backlight', function()
    return cfg.backlight() == true
  end, function(on)
    cfg.backlight(on)
  end)
  local light_level = choice_row(5, 'backlightlevel', 'Backlight', LIGHT_NAMES, function()
    -- **A board with no light answers zero and not an empty** (0.190.120): the `index` of a selector is `1..count` with **zero for nothing
    -- chosen**, and `nil` is not a value the control can hold —it threw `a selector's index is not a value it can use` and the whole page
    -- of Settings was a card of «an application has stopped» on every board without a backlight— (docs/30, docs/45).
    if not has_backlight then return 0 end
    local now = cfg.backlight_level() or 0
    local best = 1
    for i, value in ipairs(LIGHT_VALUES) do
      if value <= now then best = i end
    end
    return best
  end, function(index)
    cfg.backlight_level(LIGHT_VALUES[index])
  end)
  -- ---- **And the light that goes out when nobody looks** (0.190.118, the owner: *«Add to Settings->System->under the % backlight selector another Toggle
  -- "Dim when idle" like the Sleep when idle or the Lock the screen. This one in 1 minute without touching it turns the backlight off and it
  -- comes on again when they touch the panel»*). It lives under the level because it is the same light; the minute is the system's and the switch is the
  -- person's. **The first tap only lights** and clicks nothing: the glass was dark and what is below has not been seen (docs/30, docs/50).
  local light_dim = check_row(5, 'dimidle', 'Dim when idle', function() return cfg.dim_when_idle() ~= false end,
                              function(on) cfg.dim_when_idle(on) end)
  if not has_backlight then
    -- **The row stays and cannot be touched**: a disabled control is still the page saying that the board has no light for the glass, and
    -- what it must not do is pretend that it has one (0.100.0, docs/45).
    if light_switch ~= nil then
      light_switch.disabled = true
      light_switch.checked = false
      refresh_of[light_switch] = nil
    end
    if light_level ~= nil then
      light_level.disabled = true
      light_level.index = 0
      refresh_of[light_level] = nil
    end
    if light_dim ~= nil then
      light_dim.disabled = true
      light_dim.checked = false
      refresh_of[light_dim] = nil
    end
  end

  -- ---- **And the picture of the cable** (0.190.165, the owner: *«Add a toggle to Settings->System "Announce charge" (default true) that will show the
  -- splash of "charging" when it is detected that it is plugged in. Until it is unplugged the charging splash cannot be shown again»*): the picture
  -- lives on System, with the moments of the glass, and not on Battery, which is the battery. It comes on; what the row writes is whether the kernel shows the
  -- picture when the charger starts to give current, and **once per cable**: until it is unplugged it does not come back (docs/30, docs/45, docs/50).
  check_row(5, 'announcecharge', 'Announce charge', function() return cfg.announce_charge() ~= false end,
            function(on) cfg.announce_charge(on) end)

  -- ---- Battery: **what the board knows of its battery**, which is a number and not a setting of this page (docs/30). The
  -- rows are the system's and they are read again every time the tab is placed.
  read_row(6, 'battery', 'Battery', function()
    local ok2, one = pcall(power.battery)
    if ok2 and type(one) == 'table' then
      return string.format('%d%% of %d mV%s', one.pct or 0, one.mv or 0, one.charging and ', charging' or '')
    end
    return 'this board does not know'
  end)
  read_row(6, 'board', 'Board', function() return string.format('%s, %d MHz', sys.board, power.cpu()) end)
  -- ---- **And the sleep of the board, here** (0.190.5, the owner: *«have you put the option in Settings->Battery ?»*): the switch of the board's power
  -- lives with what the battery knows —a person who opens Battery is asking what the board does with its charge— and not with the three
  -- apps the system opens on System. The board powers itself off until its next alarm when nobody has touched it for the time of
  -- *Sleep after* —no console, no finger on the glass and no key of the dial—, which is law 9 and what makes the quartz count the hour. **A person who wants the
  -- board awake** —a demo, a session of measures, an app that writes a log— turns it off here, and the answer stays
  -- (`cfg.sleep`) so that the next boot does not go back to the policy of the system. What the row shows is what the policy has, not what
  -- the app has asked for (docs/30, docs/45).
  -- **And the finger as a door** (0.190.16, the owner: *«optionally the touch panel (false by default) so the panel does not have to be kept awake»*)
  -- a finger on the glass wakes the board from a deep sleep, and it comes off by default because hearing a finger means leaving the
  -- controller of the touch awake and scanning all through the sleep (the rail of the panel does go down: what counts is the controller, which is the one
  -- that has to see the finger). What the row shows is what the system has accepted (docs/30, docs/45).
  -- **And the row is only there where the board can hear it** (0.190.17, the owner: *«on koala, atom and matri[x] the parameter is simply ignored»*): a
  -- board with no touch panel keeps the setting and does nothing with it, so a switch that says nothing would be a door to nowhere. The
  -- question is `caps.touch` and not the value, because what decides whether the row has work is the hardware (docs/30, docs/50).
  if caps.touch then
    check_row(6, 'touchwake', 'Wake on touch', function() return cfg.touch_wake() == true end, function(on)
      cfg.touch_wake(on)
      say(on and 'A finger on the glass wakes the board' or 'The glass stays asleep with the board')
      console.print(string.format('settings: touch to wake is %s', on and 'on' or 'off'))
    end)
  end
  -- **And the waits, spent asleep** (0.190.63, the owner: *«[X] Light sleep instead of wait»*): the system spends half of its life waiting
  -- —the turn of the kernel when nothing is happening, the ink of the glass, the margin of the card before the current goes— and waiting
  -- awake is the easiest current to save on this board: a light sleep stops the clocks and keeps the RAM, the interpreter and the page, and
  -- the RTC timer brings it back. **What the row shows is what the system does**, and it comes on by default; a board that does not know how —the one of
  -- USB as a console— accepts it and does nothing with it (docs/30, docs/45, docs/50).
  -- **And this board does not do it, sleep** (0.200.75, the owner: *«the m5-atom models (all of them) do not have sleep nor light nor deep enabled …
  -- The system and the settings of cfg must agree with the lack of sleep of the esp32»*): the four rows of the sleep —the nap, the
  -- console as a door, the board going down on its own and after how long— are not there on a board whose `sys.caps()` says it does not
  -- sleep, because a switch that has nothing to light is a door to nowhere (the same rule as the row of the finger, docs/30, docs/45).
  local sleeps = caps.sleep_light == true or caps.sleep_deep == true
  if sleeps then
    check_row(6, 'nap', 'Light sleep instead of wait', function() return cfg.nap() == true end, function(on)
      cfg.nap(on)
      say(on and 'The waits of the board are spent asleep' or 'The board waits awake')
      console.print(string.format('settings: light sleep instead of wait is %s', on and 'on' or 'off'))
    end)
  end
  -- **And whether the console behind wakes the board** (0.190.147, the owner: *«Put a toggle in Settings->Battery that gives the option to "Wake
  -- from UART"»*): the light sleep comes back on a key, on the glass and on the console, and a board on a shelf that only wants a finger
  -- to wake it can take the console out of that list. It comes on, which is what the system did before the switch (docs/30, docs/45, docs/50).
  if sleeps then
    check_row(6, 'uartwake', 'Wake from UART', function() return cfg.uart_wake() == true end, function(on)
      cfg.uart_wake(on)
      say(on and 'Typing on the console wakes the board' or 'The console stays asleep with the board')
      console.print(string.format('settings: wake from the serial console is %s', on and 'on' or 'off'))
    end)
  end
  -- **And the cable, which makes the glass breathe** (0.190.162, the owner: *«If the T5S3 is charging battery I want the "breathe" effect on the backlight until
  -- it stops charging. Add a Toggle to the Settings->Battery app that says "Breathe while charging"»*): the switch lives on Battery, with
  -- the cell and the cable, which is where a person who looks at the charge already is; the breathing and stopping are the kernel's —the charger is the one that says whether there
  -- is current— and what the row writes is whether the glass does it. **On a board with no backlight the row is there and cannot be touched**: a
  -- switch that has nothing to light is a door to nowhere (docs/30, docs/45, docs/50).
  local breathe_row = check_row(6, 'breathe', 'Breathe while charging', function()
    return cfg.breathe_while_charging() ~= false
  end, function(on) cfg.breathe_while_charging(on) end)
  local ok_light, the_light = pcall(led.caps)
  local can_breathe = ok_light and type(the_light) == 'table' and the_light.backlight == true
  if not can_breathe and breathe_row ~= nil then
    breathe_row.disabled = true
    breathe_row.checked = false
    refresh_of[breathe_row] = nil
  end
  if sleeps then
    check_row(6, 'sleep', 'Sleep when idle', function() return cfg.sleep() == true end, function(on)
      cfg.sleep(on)
      say(on and 'The board sleeps when nobody uses it' or 'The board stays awake')
      console.print(string.format('settings: the idle sleep is %s', on and 'on' or 'off'))
    end)
  -- **And how much quiet is «idle»** (0.190.9, the owner: *«a dropdown selector … to select when it goes into DeepSleep»*):
  -- the same door the minutes of the lock use —a `ui.selector` that opens the card of the system with the three times— and
  -- `cfg.idle` the number the policy reads before turning the board off. Three and no more —**five minutes (the default), ten and fifteen**,
  -- the same three of the latch—, and what the row shows is what the system has accepted (docs/30, docs/45, docs/60).
    choice_row(6, 'idle', 'Sleep after', IDLE_WORDS, function() return index_of(IDLE_SECONDS, cfg.idle()) end,
               function(index) cfg.idle(IDLE_SECONDS[index]) end)
  end

  -- ---- Privacy: **the lock of the screen, which is an app and not a bar that disappears** (0.189.150, the owner: *«The Toggle
  -- of the tab "Privacy" turns on that the app chosen as lock is started at the start of the system and on waking from a sleep.
  -- Add also a time selector to the Privacy panel "Lock after:" 5, 10, 15 minutes, by default 10 minutes»*). The switch
  -- writes `cfg.lockon` and the dropdown the minutes; the app that opens is the row `Lock` of the System tab, and if there is none
  -- the switch has nothing to open and says so instead of starting a page that does not exist (docs/30, docs/45, docs/60).
  check_row(7, 'lockon', 'Lock the screen', function() return cfg.lock_on() == true end, function(on)
    cfg.lock_on(on)
    local page = cfg.lock() or ''
    if on and page == '' then
      say('No lock app: choose one in System')
      console.print('settings: the lock is on and no page is chosen (`cfg lock <id>`)')
    else
      say(on and 'The screen locks at the start, after a sleep and when idle' or '')
    end
  end)
  -- **The minutes without touching anything**, with the three of the list and the ten by default: `cfg.lock_after` saves them and the kernel
  -- counts them with the clock of the durations, not with the hour (docs/30, docs/60).
  local LOCK_AFTER = { '5 minutes', '10 minutes', '15 minutes' }
  local LOCK_AFTER_MIN = { 5, 10, 15 }
  choice_row(7, 'lockafter', 'Lock after', LOCK_AFTER, function()
    return index_of(LOCK_AFTER_MIN, cfg.lock_after() or 10)
  end, function(index) cfg.lock_after(LOCK_AFTER_MIN[index]) end)

  return true
end

-- ---------------------------------------------------------------- the app

if not build() then
  console.print('settings: the page cannot be built')
  return
end

do
  local was = load_state()
  if was ~= nil then
    local tab = tonumber(was.tab or '')
    if tab ~= nil then page = math.min(math.max(1, tab), #TABS) end
    shape.focus = was.focus
    tabs.index = page
  end
end

layout()
paint_page()
if shape.focus ~= nil and named[shape.focus] ~= nil then ui.focus(named[shape.focus]) end

console.print('settings: ' .. #TABS .. ' tabs, and the doors of cfg behind them')
-- **And if the page opens already on the processor, the turn is said all the same** (0.189.148): the tab that was left is the tab that comes
-- back (the `state` session), so the road of the dropdown is not the only one that gets there (docs/30, docs/95).
if page == place_of[kCpuTab] then note_the_turn() end

function on_pause() save_state() end
function on_save() save_state() end
function on_close() save_state() end

while true do
  if wanted ~= nil then
    local doing = wanted
    wanted = nil
    sys.delay(300):await()
    doing()
  end

  -- **A change of size makes the whole page again** (0.189.106): the system makes a new view for the whole glass or for
  -- the band of the keyboard, and a view made again gives every canvas of the page back —the controls the page had are not
  -- on the screen any more— so the page is built again with the box it has now, which is what the timeclock does (docs/30,
  -- docs/45, docs/90). The question costs one call per turn and the page is painted only when the answer is a new box.
  local c = ui.caps()
  if c.width ~= wid or c.height ~= hei then settle() end

  -- **A tap outside the card closes it**, which is what a card over a page means: the card of the system owns
  -- the fingers that fall on it and the page under it answers nothing, so the way out is a gesture beside it (docs/30, docs/90).
  local gesture = touch.gesture()
  while gesture do
    if card ~= nil and (gesture.kind == 'tap' or gesture.kind == 'long') then
      local where = card:caps()
      if gesture.x < where.x or gesture.x >= where.x + where.width or gesture.y < where.y or
         gesture.y >= where.y + where.height then
        wanted = function()
          close_card()
          paint_page()
        end
      end
    end
    gesture = touch.gesture()
  end

  sys.delay(150):await()
end
