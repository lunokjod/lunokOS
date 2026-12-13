-- **Clock**: the clock of the paper project, with its four tabs.
--
-- Port of `OLD/PaperOS/data/app/Clock/` (`pos_launch.lua`, `dial.lua` and `alarms.lua`) and it has to be **the same app**: the
-- same four tabs —Time, Alarm, Timer and Chrono—, the dial with its sixty ticks (which since 0.1.9 has become
-- thinner and carries the twelve figures, see below), the same two sentences, the same buttons and the same texts of
-- every screen, at the same sizes (a small letter of 33 pixels of line, a body of 43 and a big number of 82, which here are
-- steps 3, 4 and 7 of this face).
--
-- What changes is only what touches the system: `paperos.ui.tabs()` is here `ui.tabs`, the `selector` and the `button`
-- are this kernel's, the list of alarms is a `ui.list` of rows with its tap (the pact of PaperOS: the finger picks
-- a row and takes it to the form), and the alarms are saved in a file of the app and armed with `alarm.at` —which is the
-- same pact: a live promise for the next alarm and the whole list on the disk.
--
-- **The dial is the only thing that cannot be made with a control**, and it is the drawing that had to change the most times in
-- PaperOS: the ring with the same thickness everywhere —an annulus and not a band, or at twelve there is a hair left—, the sixty
-- ticks hang from the inner edge of the ring, the twelve marks with the hour's one thicker, and the hands with a tail and with
-- a cap in the middle. Everything comes from the short side of the box, so the same drawing is the same with the panel turned.
--
-- **And since 0.1.9 the dial has two layers** (the owner: *«Lift the hour outside the dial / Lower the date outside the dial
-- / Make the dial richer, with more detail and colour. If the minute hand is made a bit shorter (just enough not to touch the dial)
-- it will not be necessary to redraw the dial on every change»*): the frame, the track, the ticks and the twelve figures are a layer that only
-- changes with the hour, and the hands turn inside the paper centre, which is the only thing repainted every minute. The big hour and
-- the date are outside the circle, above and below.

local TABS = { 'Time', 'Alarm', 'Timer', 'Chrono' }

-- **The three letter sizes of the paper app and the steps of this face**: ui28b (33 pixels of line), ui36b (43) and
-- ui70b (82), which with the face of the disk are steps 3, 4 and 7 and with the five by seven are others. The number is not
-- written: it is asked for, because an app that carries the size of the letter inside is an app that breaks the day the
-- face changes (docs/30, docs/92).
local function step_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end
  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end
  return scale
end

local kSmall, kBody, kBig = step_for(33), step_for(43), step_for(82)

-- **The tone of the dial is a decision of the waveform and not of taste**: the greys are on the crown and there are few, because the
-- cheap pass of the panel draws four of them. The hands and the figure of the hour where it is are ink: the dial is the stage and
-- what is read is the black.
local INK = 0

-- **The centre is paper and not a grey, and the tones are on the crown** (the owner: *«Would it not be smarter for the centre of the
-- clock to be white to make the quick repaint easier and THE REST with 16 colours?»*): the disc where the hands turn is painted again
-- every minute, and a white is the only level that a cheap pass restores exactly —a grey is a dither, and what it
-- leaves on the next pass is the ghost of the previous hand—. What stays still is what carries the tones: the frame,
-- the inner hairline, the ticks, the figures and the mark of the hour.
local kField = 15
local kRing, kEdge, kTick, kMark, kNum = 8, 13, 7, 3, 2

-- **The crown is thin and the centre is big** (the owner: *«this dial is horrible... so thick... can you make it thinner,
-- with numbers and details and so the minute hand and the hour can be longer and thicker»*): the frame is six pixels, the ticks
-- hang from inside it and the twelve figures are at the edge of the centre, so what is left for the hands is almost the whole
-- disc. **And the tip of the minute hand has to stay inside the paper centre** (the owner: *«If the minute hand is made a bit
-- shorter (just enough not to touch the dial) it will not be necessary to redraw the dial on every change»*): a hand that touches the frame or a
-- figure makes the whole crown return to the pass. The sizes are parts of the radius, so the drawing is the same on the upright
-- panel and on the turned one.
local kFieldR, kMinuteR, kHourR, kTailR, kNumeralR = 0.78, 0.74, 0.53, 0.15, 0.84

-- **The two qualities this app names**: the face of the dial carries a grey, so the system chooses it
-- (`gl16`/`gc16`, docs/30), and a line of ink on paper can be painted with the cheapest of all.
local kCheapMode = 'du'
local kCleanMode = 'gc16'
-- **Sixteen levels and no flash, and the paper stays paper**: `du` is the cheapest but leaves five sixteenths of the previous
-- figure —the number ends up reading double—, and the quality the system chooses for a box of ink and paper only is
-- the two-level one, which on this glass comes out as a grey band around the figures (seen on the emulator).
local kSoftMode = 'gld16'

local MARGIN, GAP, TABS_H = 12, 8, 63
local ROW_H, MAX_ROWS = 56, 4

local QUARTERS = { '00', '15', '30', '45' }
local WEEKDAYS = { 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday', 'Sunday' }

local DAYS, HOURS, MINUTES, SECONDS = {}, {}, {}, {}
for i = 1, 31 do DAYS[i] = string.format('%d', i) end
for i = 0, 23 do HOURS[i + 1] = string.format('%02d', i) end
for i = 0, 59 do
  MINUTES[i + 1] = string.format('%02d', i)
  SECONDS[i + 1] = string.format('%02d', i)
end

-- ---------------------------------------------------------------- the state

local page = 1
local hint = ''

-- The list of alarms: `{h, m, note}` for a daily one and `{h, m, note, d, mo}` for one with a date.
local alarms = {}
local marked = 0

-- **The countdown and the chronograph are two clocks and not two numbers of the page** (the owner: *«Clock -> Chronomether, it does not
-- keep the time nor go on counting after closing the app or the restart … one assumes that these apps used the disk and the
-- clocks they may have»*). The run is measured with `sys.time_ms()` —which never jumps, and NTP can move the second— and
-- it is anchored to the real hour with `time.now_ms()`, which is the board's and survives a restart: the two together
-- give a chronograph that counts while the app is not there (docs/30, docs/60).
-- **The two fields of the countdown are declared here and not with the other controls** because the file of the run reads them
-- and writes them, and a `local` that does not exist yet is an empty global inside a function that is already written.
local minSel, secSel
local counting, leftMs, leftFrom, leftAt = false, 0, 0, 0
local chronoRun, chronoAcc, chronoFrom, chronoAt, chronoWhy = false, 0, 0, 0, ''
local timerWhy = ''

-- The alarm that has rung, if there is one: while it is there, the screen is this one and nothing else.
local fired = nil

local box = {}

-- ---------------------------------------------------------------- the disk

local function store_path() return fs.data('alarms.txt') end

local function read_alarms()
  alarms = {}
  local path = store_path()
  if path == nil then return end
  local text = fs.read(path)
  if text == nil then return end
  for row in text:gmatch('[^\n]+') do
    local mo, d, h, m, note = row:match('^(%d%d)%-(%d%d) (%d%d):(%d%d)\t(.*)$')
    if mo == nil then
      h, m, note = row:match('^(%d%d):(%d%d)\t(.*)$')
      if h ~= nil then alarms[#alarms + 1] = { h = tonumber(h), m = tonumber(m), note = note } end
    else
      alarms[#alarms + 1] = { h = tonumber(h), m = tonumber(m), note = note, d = tonumber(d), mo = tonumber(mo) }
    end
  end
end

local function write_alarms()
  local path = store_path()
  if path == nil then return end
  local lines = {}
  for _, a in ipairs(alarms) do
    if a.d ~= nil and a.mo ~= nil then
      lines[#lines + 1] = string.format('%02d-%02d %02d:%02d\t%s', a.mo, a.d, a.h, a.m, a.note or '')
    else
      lines[#lines + 1] = string.format('%02d:%02d\t%s', a.h, a.m, a.note or '')
    end
  end
  if #lines == 0 then lines[1] = '' end
  fs.write(path, table.concat(lines, '\n') .. '\n')
end

-- ============================================================ the run
--
-- **The run is saved with the hour of the board and not with the one of the boot**: `sys.time_ms()` measures the run of this
-- boot and `time.now_ms()` says at which moment of the world it began, so what is written on the disk is
-- **what it already counted plus the moment it started**, and from there it is computed again when the app comes back. A chronograph that
-- stops when the app closes is not a chronograph, and a countdown that stops is not one either (docs/30, docs/45).
--
--   chrono	run|hold	12345	1763234567890
--   timer	run|hold	600000	1763234567890
--   pick	05	30
--
-- **This file is app data and not a `state` session**: a session is the shape of the view, and a number that runs is not
-- a shape (docs/30, the rule of the session).
local runPick = nil    -- the countdown the person had picked, until the two fields exist

local function epoch_ms()
  local ok, now = pcall(time.now_ms)
  if not ok or type(now) ~= 'number' or now <= 0 then return 0 end
  return math.floor(now)
end

local function run_path() return fs.data('run.txt') end

local function write_run()
  local path = run_path()
  if path == nil then return end
  local min = (minSel ~= nil) and math.max(0, minSel.index - 1) or 0
  local sec = (secSel ~= nil) and math.max(0, secSel.index - 1) or 0
  local text = string.format('chrono\t%s\t%d\t%d\ntimer\t%s\t%d\t%d\npick\t%d\t%d\n',
    chronoRun and 'run' or 'hold', chronoAcc, chronoRun and chronoAt or 0,
    counting and 'run' or 'hold', math.floor(leftMs), counting and leftAt or 0, min, sec)
  local written, why = fs.write(path, text)
  if written == nil then
    -- **The code and what it means** (0.190.24): `fs.write` answers `nil, {code, message}`, and the code alone left a person
    -- with `E_IO` and no sentence. The disk's own line (`[W][SD] … errno N`) says which of the failures it was (docs/30).
    local said = (type(why) == 'table') and (why.code or why.message) or why
    local more = (type(why) == 'table') and why.message or nil
    console.print(string.format('clock: the run is not on the disk (%s%s)', tostring(said or 'the disk'),
      (more ~= nil and more ~= said) and (': ' .. more) or ''))
  end
end

-- **The return**: what the disk says becomes what the app shows. The clock difference is checked before
-- using it —a board with no hour, or a clock that has gone backwards, cannot invent a run— and when it cannot be
-- known, the app says it on the line below instead of lying.
local function read_run()
  local path = run_path()
  if path == nil then return end
  local text = fs.read(path)
  if text == nil then return end
  local now = epoch_ms()
  for row in text:gmatch('[^\n]+') do
    local pick_min, pick_sec = row:match('^pick\t(%d+)\t(%d+)$')
    if pick_min ~= nil then
      -- **The fields do not exist yet when this is read**: the run file is read before the page is built, so the pick
      -- waits for the two fields and is put there once they are (docs/30).
      runPick = { min = tonumber(pick_min), sec = tonumber(pick_sec) }
    end
    local kind, mode, value, at = row:match('^([%a]+)\t(%a+)\t(%d+)\t(%d+)$')
    if kind == 'chrono' then
      local acc = tonumber(value) or 0
      if mode == 'run' then
        local started = (now > 0 and tonumber(at) ~= nil and tonumber(at) > 0) and tonumber(at) or 0
        local delta = (started > 0) and (now - started) or 0
        if delta > 0 then
          chronoAcc = acc + delta
          -- **The anchor becomes this moment**: the value on the disk is the one the run started with, and what is on the
          -- page now is that value plus the time it ran, so the pair has to move together or the next boot counts it twice
          -- (docs/30).
          chronoAt = now
        else
          chronoAcc = acc
          chronoAt = 0
          chronoWhy = 'the clock is not set: the chronograph lost the time it ran while the app was away'
          console.print('clock: the chronograph is back without the time it ran (' .. chronoWhy .. ')')
        end
        chronoRun = true
        chronoFrom = sys.time_ms()
      else
        chronoAcc = acc
        chronoRun = false
      end
    elseif kind == 'timer' then
      local left = tonumber(value) or 0
      if mode == 'run' then
        local started = (now > 0 and tonumber(at) ~= nil and tonumber(at) > 0) and tonumber(at) or 0
        local delta = (started > 0) and (now - started) or 0
        left = left - delta
        if delta <= 0 then
          timerWhy = 'the clock is not set: the countdown lost the time it ran while the app was away'
        end
        if left <= 0 then
          counting = false
          leftMs = 0
          leftAt = 0
          if delta > 0 then
            timerWhy = 'the countdown ran out while the app was away'
            console.print('clock: the countdown ran out while the app was away')
          end
        else
          counting = true
          leftMs = left
          leftFrom = sys.time_ms()
          leftAt = now
        end
      else
        counting = false
        leftMs = (left > 0) and left or 0
      end
    end
  end
end

-- The row of an alarm, like the one of the PaperOS list: the date if it has one, the hour and the note.
local function row_text(a)
  if a.d ~= nil and a.mo ~= nil then
    return string.format('%02d/%02d %02d:%02d', a.d, a.mo, a.h, a.m), a.note or ''
  end
  return string.format('%02d:%02d', a.h, a.m), a.note or ''
end

-- **How many minutes are left for this alarm**, counted in the day and not in a date: a daily alarm is the next
-- hour of that day, and one with a date is the one of that day of the year —if it has already passed, the one of next year—.
local function minutes_to(a, now)
  local target = a.h * 60 + a.m
  local today = now.hour * 60 + now.min
  if a.d == nil or a.mo == nil then
    local delta = target - today
    if delta <= 0 then delta = delta + 1440 end
    return delta
  end
  local day = a.d - now.day
  local month = a.mo - now.month
  local delta = (day + month * 31) * 1440 + (target - today)
  if delta <= 0 then delta = delta + 365 * 1440 end
  return delta
end

local function sort_alarms()
  local now = time.date()
  if now == nil then return end
  table.sort(alarms, function(a, b) return minutes_to(a, now) < minutes_to(b, now) end)
end

-- The alarms live on the disk and the system has to carry **one**: the next. When it rings, `on_alarm` arms another
-- one, which is the pact of `alarm.at` of this kernel.
local armed = 0

local function arm_next()
  if armed ~= 0 then
    alarm.cancel(armed)
    armed = 0
  end
  sort_alarms()
  local a = alarms[1]
  local now = time.date()
  if a == nil or now == nil then return end
  local ms = minutes_to(a, now) * 60000
  if ms <= 0 then return end
  -- **The payload is the text of the row and not a date**: it is what the big screen writes when it rings, and so what
  -- has been saved and what is seen are the same thing (docs/30).
  -- **And `persist`, or the board takes it to the grave** (0.190.19, the owner: *«Does the Clock app set alarms? And does it raise … when an alarm has
  -- come due?»*): a deep sleep of this board is a reset, and the queue that comes back from the disk only carries the alarms that said yes —the ones of
  -- `battery`, `meteo` and `agenda` do—. A daily alarm without `persist` was armed, the board went to sleep waiting for it... and it was not there.
  local spec = { in_ms = ms, raise = true, persist = true, payload = (row_text(a)) }
  -- **`repeat` is a Lua word** and a field written with its name is not even parsed: it is read and written
  -- with the index (docs/30).
  if a.d == nil then spec['repeat'] = 86400 end
  -- **An alarm that cannot be armed is not a dead app**: the queue of the system is finite and says no, and what has to
  -- happen is that it is said to the console and the list stays as it is (docs/30, docs/60).
  local ok, id = pcall(alarm.at, spec)
  if ok and type(id) == 'number' then
    armed = id
  else
    armed = 0
    console.print('clock: the next alarm is not armed (' .. tostring(ok and id or id.code or id) .. ')')
  end
end

-- ---------------------------------------------------------------- the drawing

local function at_angle(cx, cy, r, deg)
  local a = math.rad(deg - 90)
  return math.floor(cx + r * math.cos(a) + 0.5), math.floor(cy + r * math.sin(a) + 0.5)
end

-- **A stroke of thickness `t`**: this canvas has no lines with thickness, and what a pencil does is pass a disc the size
-- of the thickness along the path. The ends come out round, which is how the PaperOS view has them.
local function brush_line(x0, y0, x1, y1, t, level)
  local steps = math.max(math.abs(x1 - x0), math.abs(y1 - y0))
  local r = math.max(1, t // 2)
  if steps <= 0 then
    ui.disc(x0, y0, r, level)
    return
  end
  for i = 0, steps do
    local k = i / steps
    ui.disc(math.floor(x0 + (x1 - x0) * k + 0.5), math.floor(y0 + (y1 - y0) * k + 0.5), r, level)
  end
end

-- **The ring, and this is the difference between a sharp dial and a hair at twelve**: every row is filled from the outer edge
-- inwards, so the thickness is a distance to the circle and not a counter of pixels, and it comes out the same on all
-- sides.
local function annulus(cx, cy, r, thick, level)
  if r < 8 then return end
  local inner = r - thick
  for dy = -r, r do
    local dx = math.floor(math.sqrt(math.max(0, r * r - dy * dy)) + 0.5)
    if dy > -inner and dy < inner then
      local din = math.floor(math.sqrt(math.max(0, inner * inner - dy * dy)) + 0.5)
      if dx > din then
        ui.rect(cx - dx, cy + dy, dx - din, 1, level)
        ui.rect(cx + din + 1, cy + dy, dx - din, 1, level)
      end
    else
      ui.rect(cx - dx, cy + dy, dx * 2 + 1, 1, level)
    end
  end
end

-- **The dial that does not move**: the double frame, the ticks, the twelve figures and the mark of the hour where it is. It is drawn when the
-- page arrives and when the hour changes, and not every minute.
local function paint_ornaments(cx, cy, r, hour)
  -- A frame of six pixels: what makes the dial look drawn and not a hoop.
  annulus(cx, cy, r, 6, kRing)

  -- The sixty ticks, short, hanging from inside the frame; the five-minute ones longer and darker, and the one of the hour where it is
  -- in ink and thicker —it is the "you are here" of the dial, and it changes with the hour like the figure—.
  local out = r - 12
  for i = 0, 59 do
    local five = (i % 5) == 0
    local here = five and (hour ~= nil) and (i == (hour % 12) * 5)
    local len = math.floor(r * (five and 0.055 or 0.030))
    local x0, y0 = at_angle(cx, cy, out, i * 6)
    local x1, y1 = at_angle(cx, cy, out - len, i * 6)
    brush_line(x0, y0, x1, y1, here and 5 or (five and 3 or 2), here and INK or (five and kMark or kTick))
  end

  -- The track of the minutes: a light hairline that passes through the tip of the short ticks, like the one of a printed clock.
  annulus(cx, cy, out - math.floor(r * 0.030) + 1, 2, kEdge)

  -- The twelve figures, all of them: it is what makes the crown a clock and not a scale. The one of the hour where it is goes in ink.
  local scale = math.max(1, math.floor(r / 96))
  for i = 1, 12 do
    local text = string.format('%d', i)
    local here = (hour ~= nil) and ((i % 12) == (hour % 12))
    local tx, ty = at_angle(cx, cy, math.floor(r * kNumeralR), (i % 12) * 30)
    ui.text(tx - ui.text_width(text, scale) // 2, ty - ui.line_height(scale) // 2, text, scale,
            here and INK or kNum)
  end
end

-- **The hands and the clean centre**: the paper disc is painted whole again and that takes away the ones of the minute before, so
-- the pass of the panel is the centre and not the crown (docs/50). **And a hand is not a cylinder**: this canvas makes
-- a stroke of constant thickness, so the taper is of two pieces, the one of the base thicker than the one of the tip.
local function paint_hands(cx, cy, r, now)
  local field = math.floor(r * kFieldR)
  ui.disc(cx, cy, field, kField)
  if now == nil then return end
  local function hand(deg, len, wide, thin)
    local kx, ky = at_angle(cx, cy, math.floor(len * 0.55), deg)
    local tx, ty = at_angle(cx, cy, len, deg)
    brush_line(cx, cy, kx, ky, wide, INK)
    brush_line(kx, ky, tx, ty, thin, INK)
  end
  local tx, ty = at_angle(cx, cy, -math.floor(r * kTailR), now.min * 6)
  brush_line(tx, ty, cx, cy, 9, INK)
  hand(now.min * 6, math.floor(r * kMinuteR), 11, 7)
  hand((now.hour % 12) * 30 + now.min * 0.5, math.floor(r * kHourR), 17, 10)
  ui.disc(cx, cy, math.max(9, r // 17), INK)
end

-- ---------------------------------------------------------------- the flow

-- **The four screens are a single vertical flow**, like the PaperOS tree: the strip of tabs, the box that eats
-- the room that is left over (the dial in Time, the list in Alarm), the big line, the note, the fields, the text box and the
-- buttons. What is not of this tab is not seen and takes no room, which is what keeps the alarm form
-- at the bottom and the list at the top with no number written by hand.
local function wrapped(text, width, scale)
  local lines, line = {}, ''
  for word in text:gmatch('%S+') do
    local next_line = (line == '') and word or (line .. ' ' .. word)
    if line ~= '' and ui.text_width(next_line, scale) > width then
      lines[#lines + 1] = line
      line = word
    else
      line = next_line
    end
  end
  if line ~= '' then lines[#lines + 1] = line end
  return lines
end

-- ============================================================ the `state` session
--
-- **The shape of the view and nothing else** (0.189.12, docs/30): the tab it was on, the marked row of the list and what is
-- written in the note. The countdown and the chronograph are not there because they are not shape: a number that runs is a fact of the
-- session and not a view, and the app makes it again with the clock of the system. The block is the one copied from docs/30.
local kStateBytes = 1024
local kLayout = 'v1'      -- raise it when a control changes its name or the page changes shape

local session = nil
local function the_state()
  if session == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    session = block
  end
  return session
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
  for _, key in ipairs({ 'focus', 'page', 'tab', 'scroll', 'marked' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. tostring(now[key]) end
  end
  for name, value in pairs(now.check or {}) do
    lines[#lines + 1] = 'check:' .. name .. '=' .. (value and '1' or '0')
  end
  for name, value in pairs(now.text or {}) do
    lines[#lines + 1] = 'text:' .. name .. '=' .. escape(value)
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now = { check = {}, text = {} }
  local first = true
  for line_in in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line_in ~= kLayout then return nil end
    elseif line_in:sub(1, 6) == 'check:' then
      local name, value = line_in:match('^check:([^=]+)=(%d)$')
      if name ~= nil then now.check[name] = (value == '1') end
    elseif line_in:sub(1, 5) == 'text:' then
      local name, value = line_in:match('^text:([^=]+)=(.*)$')
      if name ~= nil then now.text[name] = unescape(value) end
    else
      local key, value = line_in:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end
  return now
end

-- ============================================================ the controls
--
-- **Every control is made once and moved** (docs/30, docs/50): a page that makes them and undoes them at every change of
-- tab is a page that flickers, and what changes between tabs is where they are and what they say, not which ones they are.
local kField, kButton, kBox = 56, 63, 48

local function line(sc) return ui.line_height(sc) end

local function refused(what, why)
  console.print('clock: no ' .. what .. ' (' .. tostring(why and why.code or 'the memory') .. ')')
end

local tabs, primary, secondary, dismiss, alarmList
local daySel, moSel, hourSel, quarSel, noteBox

-- What has the ring goes by name and not by number (docs/30), so the app has to know which one it is.
local shape = { focus = nil }

local function save_form()
  save_state({
    tab = page,
    marked = (marked > 0) and marked or nil,
    focus = shape.focus,
    text = { note = (noteBox ~= nil) and noteBox.text or '' },
  })
end

local function remember(on, name)
  if not on then return end
  shape.focus = name
  save_form()
end

local function placed(x, y, w, h)
  return { x = x, y = y, w = w, h = h }
end


-- ============================================================ what the page says
local wid, hei = 0, 0

local function measure()
  local v = ui.caps()
  wid, hei = v.width, v.height
end

local function mmss(ms)
  if ms < 0 then ms = 0 end
  local total = math.floor(ms / 1000)
  return string.format('%02d:%02d', math.floor(total / 60), total % 60)
end

-- **The countdown is not a loop that goes down**: it is a date and a subtraction, so it is right even if the app has not
-- run for a while. The chronograph is the same arithmetic on the other side (the uptime of the last boot
-- plus what it already counted), and the negative difference is not hidden: it means the board restarted and it is said.
local function left_now()
  if not counting then return leftMs end
  local left = leftMs - (sys.time_ms() - leftFrom)
  return (left > 0) and left or 0
end

local function chrono_now()
  if not chronoRun then return chronoAcc end
  local run = sys.time_ms() - chronoFrom
  if run < 0 or run > 100000000 then run = 0 end
  return chronoAcc + run
end

-- **Seconds and nothing finer, and it is a decision of the paper**: a hundredth cannot be shown on this panel and every second that
-- changes is a pass. Below the hour, the two fields of the countdown; from there on, the third, because an hour
-- of chronograph passes.
local function chrono_text(ms)
  if ms < 0 then ms = 0 end
  local total = math.floor(ms / 1000)
  if total >= 3600 then
    return string.format('%d:%02d:%02d', math.floor(total / 3600), math.floor(total / 60) % 60, total % 60)
  end
  return mmss(ms)
end

-- **What the line below says**, which is the manual of this app: every tab has its sentence and all of them are the ones of
-- PaperOS, word for word (docs/45).
local function note_text()
  if fired ~= nil then return fired.note or '' end
  if hint ~= '' then return hint end
  if page == 1 then
    return (time.date() == nil) and 'The clock is not set yet: it sets itself from the network' or ''
  end
  if page == 2 then
    if #alarms == 0 then return 'no alarms. Pick the hour and the quarter, then Add' end
    sort_alarms()
    local extra = #alarms - MAX_ROWS
    local head = (extra > 0)
      and string.format('%d alarms, %d more are not listed', #alarms, extra)
      or string.format('%d alarm(s)', #alarms)
    return head .. ', next ' .. row_text(alarms[1])
  end
  if page == 3 then
    if timerWhy ~= '' then return timerWhy end
    return counting and 'counting down' or 'Pick the minutes and the seconds, then Start — an empty one is zero'
  end
  if chronoWhy ~= '' then return chronoWhy end
  if chronoRun then return 'counting up: Pause holds it, Reset goes back to zero' end
  if chrono_now() > 0 then return 'held: Start goes on, Reset goes back to zero' end
  return 'Start counts up from zero'
end

local function big_text()
  if fired ~= nil then return fired.when end
  if page == 3 then return mmss(left_now()) end
  if page == 4 then return chrono_text(chrono_now()) end
  return ''
end

-- ============================================================ the card of a field
--
-- **The card is the system's** (0.189.102, the owner: *«I want them like the original, a drop-down that shows you a modal with the
-- minutes/hours/days and two buttons to go forward and back … All under UIControl. I do not want painted and
-- hand-made controls»*): the field is a door and what opens is **`ui.picker`**, the card of the paper project's `OptionPicker` —
-- the name of the field, the values of one page as the rows of the system, the chosen one as a band of ink, and **the two
-- keys of the foot** that turn the page. The app says the words and which one is chosen and hears the pick: **it does not
-- lay the card out, paint it or walk it** (docs/30, docs/90).
--
-- **What a control asks for is done on the next turn and not inside its hook**: a button that has been released paints itself again
-- *after* the hook has repainted the page, and its word stays stamped where it no longer is
-- (seen on the emulator: the «Delete» of a page that no longer has it). It is the same rule the `tz` already follows with the clock's button:
-- the hook leaves the wish and the loop does it (docs/30, docs/90).
local wanted = nil

-- **The two jobs that are declared below and that the card needs written down**: the pick of a value lays the
-- form out again and repaints the page, and a `wanted` that named a local of a hundred lines below would name a global that
-- does not exist —and the app dies with `attempt to call a nil value` on the very tap that chose a day— (0.189.102).
local paint_page, layout
local card, card_field = nil, nil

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

-- **What the card has to know of the field is the name, the words and the chosen one, and nothing else**: the card is as big as the room
-- under the strip of tabs and the kernel works out how many rows fit in it, which page the chosen value is on and how many
-- the two keys of the foot can turn (docs/30, docs/90).
local function open_picker(field, choose)
  close_card()
  -- **A card without values does not open** (0.189.102): a card with no words is a card a person cannot answer, and the fault
  -- has to be read in the log and not looked for on the glass —a blank card is the same picture as a card nobody filled—
  -- (docs/30, docs/90).
  if type(field.items) ~= 'table' or #field.items == 0 then
    console.print('clock: the field ' .. tostring(field.label) .. ' has no values to show')
    return refused('card', 'the field has no values')
  end
  local top = MARGIN + TABS_H + GAP
  local picker, why = ui.picker(wid - 2 * MARGIN, hei - top - MARGIN)
  if picker == nil then
    return refused('picker', why)
  end
  picker.title = field.label
  picker.items = field.items
  picker.index = field.index
  picker.on_pick = function(self, index)
    -- **Read, close and then do**: the card is gone when the field is written, so the page below it does not move with
    -- the finger still on the glass (docs/90).
    wanted = function()
      close_card()
      if index ~= nil and index > 0 then
        choose(index)
        field.index = index
        hint = ''
        save_form()
      end
      layout()
      paint_page()
    end
  end
  picker:place(MARGIN, top)
  card, card_field = picker, field
  field.choosing = true
  -- **The ring goes to the card**: it is the only stop of the walk while it is up —`ui.picker` is a card of the system and
  -- the page under it answers nothing— and its two keys are the ones that walk the values (docs/30, docs/90).
  ui.focus(picker)
  ui.present(kCheapMode)
end

-- ============================================================ the flow of the page
--
-- **The four screens are a single vertical flow**, like the PaperOS tree: the strip of tabs, the box that eats
-- the room that is left over (the dial in Time, the list in Alarm), the big line, the note, the fields, the text box and the
-- buttons, with the margin of 12 and the gap of 8 of the paper app.
local box = {}
local rows_box

-- What is already on the glass: the hour of the dial and the hands, the hour above, the date, the big line and the note. A line
-- that is written with what it already says is a pass of the panel paid for nothing.
local tick = { orn = nil, hands = nil, hour = nil, day = nil, big = nil, note = nil }

-- **The ghost of a cheap pass is killed from time to time** (seen on the emulator): at `gld16` the paper that covers the hand
-- of the minute before does not come out completely white and the hand reads double after a while. Every ten minutes the pass of
-- the dial is clean (`gc16`) and the paper is paper again; the count is here and not on the disk.
local passes = 0

local function face_box(y, h)
  box.face = placed(MARGIN, y, wid - 2 * MARGIN, h)
end

rows_box = function(y, h)
  local room = math.min(h, MAX_ROWS * ROW_H)
  box.rows = placed(MARGIN, y, wid - 2 * MARGIN, room)
end

local function big_box(y, h) box.big = placed(MARGIN, y, wid - 2 * MARGIN, h) end

local function note_box_of(y, h)
  box.note = placed(MARGIN, y, wid - 2 * MARGIN, h)
end

-- The height of the note is the one of the lines that fit in it, and it is asked before placing it because the flow has to know
-- how much room it takes (a note of two lines pushes the fields eight pixels and does not leave them on top).
local function note_height()
  local text = note_text()
  if text == '' then return 0 end
  return math.max(1, #wrapped(text, wid - 2 * MARGIN, kSmall)) * line(kSmall)
end

local function place_pair(y, h, left, right)
  local w = (wid - 2 * MARGIN - GAP) // 2
  left:resize(w, h)
  left:place(MARGIN, y)
  right:resize(w, h)
  right:place(MARGIN + w + GAP, y)
  box.pair = placed(MARGIN, y, wid - 2 * MARGIN, h)
end

local function place_one(control, y, h)
  control:resize(wid - 2 * MARGIN, h)
  control:place(MARGIN, y)
end

layout = function()
  measure()
  box = {}
  for _, control in ipairs({ tabs, dismiss, alarmList, daySel, moSel, hourSel, quarSel, minSel, secSel,
                             noteBox, primary, secondary }) do
    if control ~= nil then control:place(0, hei + 400) end
  end
  local items = {}

  local function add(h, place, flex)
    items[#items + 1] = { h = h, place = place, flex = flex or false }
  end

  if fired ~= nil then
    -- **The big screen takes it all**: the hour, the note and the button that takes it away (PaperOS, `apply`).
    add(line(kBig), big_box)
    add(math.max(note_height(), line(kSmall)), note_box_of)
    add(kButton, function(y, h)
      place_one(dismiss, y, h)
      -- **The ring goes to the only door there is**: without this the dial stays on a control this screen does not have, and
      -- a board without touch could not dismiss the alarm (docs/30).
      ui.focus(dismiss)
    end)
  else
    add(TABS_H, function(y, h)
      tabs:resize(wid - 2 * MARGIN, h)
      tabs:place(MARGIN, y)
      box.tabs = placed(MARGIN, y, wid - 2 * MARGIN, h)
    end)

    if page == 1 then
      add(0, face_box, true)
    elseif page == 2 then
      add(0, rows_box, true)
    else
      add(line(kBig), big_box)
    end

    local said = note_height()
    if said > 0 then add(said, note_box_of) end

    if page == 2 then
      add(kField, function(y, h) place_pair(y, h, daySel, moSel) end)
      add(kField, function(y, h) place_pair(y, h, hourSel, quarSel) end)
      add(kBox, function(y, h)
        noteBox:resize(wid - 2 * MARGIN, h)
        noteBox:place(MARGIN, y)
        box.text = placed(MARGIN, y, wid - 2 * MARGIN, h)
      end)
    elseif page == 3 then
      add(kField, function(y, h) place_pair(y, h, minSel, secSel) end)
    end

    if page ~= 1 then add(kButton, function(y, h) place_one(primary, y, h) end) end
    if (page == 2 and marked > 0) or page >= 3 then
      add(kButton, function(y, h) place_one(secondary, y, h) end)
    end
  end

  -- The room left over is for what is flexible, and what is not does not move from its own.
  local fixed = 0
  for _, it in ipairs(items) do
    if not it.flex then fixed = fixed + it.h end
  end
  local slack = hei - 2 * MARGIN - fixed - GAP * (#items - 1)
  if slack < 0 then slack = 0 end
  local y = MARGIN
  for _, it in ipairs(items) do
    local h = it.flex and slack or it.h
    it.place(y, h)
    y = y + h + GAP
  end
end

-- ============================================================ the drawing by hand
--
-- **What is not a control is painted by the app**: the dial, the big line and the note. Everything that is a button, a field, a
-- box or the strip of tabs is drawn by the kernel (docs/30, docs/90).
local function paint_note()
  local b = box.note
  if b == nil then return end
  ui.rect(b.x, b.y, b.w, b.h, 15)
  local text = note_text()
  if text == '' then return end
  local lines = wrapped(text, b.w, kSmall)
  for i, one in ipairs(lines) do
    ui.text(b.x, b.y + (i - 1) * line(kSmall), one, kSmall, INK)
  end
end

local function paint_big()
  local b = box.big
  if b == nil then return end
  ui.rect(b.x, b.y, b.w, b.h, 15)
  local text = big_text()
  if text == '' then return end
  ui.text(b.x + (b.w - ui.text_width(text, kBig)) // 2, b.y, text, kBig, INK)
end

-- **The three things of the Time tab are a single drawing in the middle of the room the flow gives it** (the owner: *«Lift the hour out
-- of the dial / Lower the date outside the dial»*): the hour above and outside the circle, the dial, and the date below and
-- outside. Because everything comes from the flexible box, the same code works for the upright panel and the turned one.
local function dial_places()
  local b = box.face
  if b == nil then return nil end
  local hour_h, day_h = line(kBig), line(kSmall)
  local side = math.min(b.w, b.h - hour_h - day_h - 2 * GAP)
  if side < 96 then side = 96 end
  local group = hour_h + day_h + 2 * GAP + side
  local top = b.y + math.max(0, (b.h - group) // 2)
  local dy = top + hour_h + GAP
  return placed(b.x + (b.w - side) // 2, dy, side, side),
         placed(b.x, top, b.w, hour_h),
         placed(b.x, dy + side + GAP, b.w, day_h)
end

local function hour_text()
  local now = time.date()
  if now == nil then return '--:--' end
  return string.format('%02d:%02d', now.hour, now.min)
end

local function day_text()
  local now = time.date()
  if now == nil then return '' end
  return string.format('%s %04d-%02d-%02d', WEEKDAYS[now.wday] or '', now.year, now.month, now.day)
end

-- A line centred in its box, which is what the two outside the dial are.
local function paint_centred(b, text, scale, level)
  if b == nil then return end
  ui.rect(b.x, b.y, b.w, b.h, 15)
  if text == '' then return end
  ui.text(b.x + (b.w - ui.text_width(text, scale)) // 2, b.y + (b.h - line(scale)) // 2, text, scale, level)
end

local function paint_hour()
  local _, b = dial_places()
  paint_centred(b, hour_text(), kBig, INK)
end

local function paint_day()
  local _, _, b = dial_places()
  paint_centred(b, day_text(), kSmall, kMark)
end

-- **The page of one hour and nothing else**: the dial with its figures and the hands, the hour above and the date below. It is made
-- when the page arrives and when the hour changes, because the mark of the hour where it is is part of the dial and is the only part of it
-- that is not always the same.
local function paint_dial()
  local b = box.face
  if b == nil then return end
  ui.rect(b.x, b.y, b.w, b.h, 15)
  local dial, hour_b, day_b = dial_places()
  if dial == nil then return end
  local now = time.date()
  local r = math.min(dial.w, dial.h) // 2 - 10
  local cx, cy = dial.x + dial.w // 2, dial.y + dial.h // 2
  paint_ornaments(cx, cy, r, now and now.hour)
  paint_hands(cx, cy, r, now)
  paint_centred(hour_b, hour_text(), kBig, INK)
  paint_centred(day_b, day_text(), kSmall, kMark)
end

-- **What is repainted when a minute passes**: the field of the hands and nothing else, so the dial does not return to the pass
-- (the owner: *«the dial will not have to be redrawn on every change»*).
local function paint_hands_only()
  local dial = dial_places()
  if dial == nil then return end
  local r = math.min(dial.w, dial.h) // 2 - 10
  paint_hands(dial.x + dial.w // 2, dial.y + dial.h // 2, r, time.date())
end

-- **The two keys of repainting**: the dial changes with the hour (the mark where it is), and the field of the hands with the minute.
local function orn_key()
  local now = time.date()
  if now == nil then return 'no clock' end
  return string.format('%04d-%02d-%02d %02d', now.year, now.month, now.day, now.hour)
end

local function hands_key()
  local now = time.date()
  if now == nil then return 'no clock' end
  return string.format('%02d:%02d', now.hour, now.min)
end

local function everything()
  return { tabs, dismiss, alarmList, daySel, moSel, hourSel, quarSel, minSel, secSel, noteBox,
           primary, secondary }
end

local apply_page

-- **The whole page**, which is what is done on opening and on changing tab: the paper, the drawing by hand and the controls,
-- which have to be asked for again because `ui.clear` has painted the paper over what they had (docs/30).
paint_page = function(held)
  if apply_page ~= nil then apply_page() end
  -- **The wash of the page goes with its quality and not with the default one**: without a mode, `ui.clear` only
  -- erases what the system already has marked as dirty, and the drawing of a control that has gone stays on the parent's canvas
  -- for ever —the alarm screen came back with the buttons of the previous page underneath—. With the mode, the wash is
  -- of the whole view and of a clean pass (docs/30, docs/50).
  ui.clear(15, kCleanMode)
  paint_dial()
  paint_big()
  paint_note()
  for _, control in ipairs(everything()) do
    if control ~= nil then control:invalidate() end
  end
  -- **What has just arrived on the glass is not asked for again**: the whole page already carries the dial, the big line and the
  -- note that says this minute (docs/50).
  tick.orn, tick.hands, tick.hour, tick.day = orn_key(), hands_key(), hour_text(), day_text()
  tick.big, tick.note = big_text(), note_text()
  -- **And the pass that leaves the dial has to be clean** (PaperOS, `Clock.md`): the face carries a grey, the cheap pass
  -- has only two levels of it and what is left of the ring in the alarms tab is a blot that never goes away. It costs
  -- the flash of a `gc16` and it is paid once per change of tab, which is what the paper app chose.
  if not held then ui.present(kCleanMode) end
end

-- ============================================================ what every screen does

-- What the form has inside: the row that is being saved (zero = a new one) and the promise of the countdown.
local armedTimer = 0
local editing = 0

-- **The February of the leap is what the system says** (`time.leap`), and the 31st of February is not hidden from the list: it is
-- refused with a sentence, because a list that changes while a finger is using it is a control that moves under the hand.
local function days_in_month(month)
  local days = { 31, (time.leap() and 29 or 28), 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }
  return days[month] or 31
end

local function clear_form()
  daySel.index = 0
  moSel.index = 0
  hourSel.index = 0
  quarSel.index = 0
  noteBox.text = ''
end

local function rows_dirty()
  if alarmList ~= nil then
    alarmList:release()
    alarmList = nil
  end
end

local arm_countdown

local function dismiss_alarm()
  fired = nil
  layout()
  paint_page()
end

-- **Add or save**: a day and a month chosen are a date and are not if the other is missing, and the 31st of February is refused with
-- a sentence instead of hiding the day from the list (PaperOS, `primary.on_click`).
local function add_or_save()
  local month, day = moSel.index, daySel.index
  local hour, quar = hourSel.index, quarSel.index
  local now = time.date()

  if month == 0 or day == 0 then month, day = nil, nil end

  if (month and not day) or (day and not month) then
    hint = 'Pick the day and the month, or leave both empty'
  elseif hour == 0 or quar == 0 then
    hint = 'Pick the hour and the quarter (00, 15, 30 or 45)'
  elseif day ~= nil and now ~= nil and day > days_in_month(month) then
    hint = 'That month has no such day'
  else
    local one = { h = hour - 1, m = (quar - 1) * 15, note = noteBox.text or '' }
    if day ~= nil then
      one.d, one.mo = day, month
    end
    if editing ~= 0 then
      alarms[editing] = one
    else
      alarms[#alarms + 1] = one
    end
    editing = 0
    clear_form()
    hint = ''
    sort_alarms()
    write_alarms()
    rows_dirty()
    arm_next()
  end

  layout()
  paint_page()
end

local function delete_alarm()
  if marked > 0 and alarms[marked] ~= nil then
    table.remove(alarms, marked)
    marked = 0
    clear_form()
    editing = 0
    hint = ''
    sort_alarms()
    write_alarms()
    rows_dirty()
    arm_next()
  else
    hint = 'Tap a row first, then Delete takes it away'
  end
  layout()
  paint_page()
end

-- **The tap of a row takes its alarm to the form**, and it is not a second Delete: the row stays marked and the
-- word still says Delete (the owner's decision in PaperOS, 4/10).
local function load_form(i)
  local one = alarms[i]
  if one == nil then return end
  daySel.index = one.d or 0
  moSel.index = one.mo or 0
  hourSel.index = one.h + 1
  local q = math.floor((one.m or 0) / 15)
  quarSel.index = q + 1
  noteBox.text = one.note or ''
  editing = i
  hint = ((one.m or 0) % 15) ~= 0
    and string.format('%02d:%02d is not a quarter: it is saved as %02d:%02d', one.h, one.m, one.h, q * 15)
    or ''
end

local function start_or_pause()
  if page == 3 then
    if counting then
      leftMs = left_now()
      counting = false
      armedTimer = 0
      leftAt = 0
      arm_next()
    else
      -- **An empty field is a zero** (the owner: *«the seconds have to be there!!! ridiculous! if I do not put them, 00 has to be assumed»*): a countdown
      -- of five minutes is five minutes and no seconds, and a page that demands both fields for it is a page that asks a
      -- question whose answer is already known. **What cannot be** is a countdown of nothing (docs/30, docs/45).
      local minutes = (minSel.index > 0) and (minSel.index - 1) or 0
      local seconds = (secSel.index > 0) and (secSel.index - 1) or 0
      local ms = (minutes * 60 + seconds) * 1000
      if ms < 1000 then
        hint = 'A countdown of nothing is not one: pick the minutes or the seconds'
        layout()
        paint_page()
        return
      end
      leftMs = ms
      leftFrom = sys.time_ms()
      leftAt = epoch_ms()
      counting = true
      hint = ''
      timerWhy = ''
      arm_countdown()
    end
  elseif page == 4 then
    if chronoRun then
      chronoAcc = chrono_now()
      chronoRun = false
      chronoAt = 0
    else
      chronoFrom = sys.time_ms()
      chronoAt = epoch_ms()
      chronoRun = true
    end
    chronoWhy = ''
    hint = ''
  end
  -- **Every change of the run goes to the disk before it is painted**: a board that runs out of battery half a minute after
  -- starting the chronograph is a chronograph that has to come back (docs/30).
  write_run()
  layout()
  paint_page()
end

local function reset_or_hold()
  if page == 2 then
    delete_alarm()
    return
  end
  if page == 4 then
    chronoRun = false
    chronoAcc = 0
    chronoFrom = 0
    chronoAt = 0
    chronoWhy = ''
  else
    counting = false
    leftMs = 0
    leftAt = 0
    timerWhy = ''
    armedTimer = 0
    arm_next()
  end
  hint = ''
  write_run()
  layout()
  paint_page()
end

-- ============================================================ the list of alarms
-- **The list of alarms are rows of the system with their tap**: four at most —which is what the sentence below says— and
-- every row carries the hour and the note, which is the drawing of the PaperOS list.
rows_box = function(y, h)
  local room = math.min(h, MAX_ROWS * ROW_H)
  box.rows = placed(MARGIN, y, wid - 2 * MARGIN, room)
  if alarmList ~= nil and box.rows_w == box.rows.w and box.rows_h == room then
    alarmList:place(MARGIN, y)
    return
  end
  if alarmList ~= nil then alarmList:release() end
  alarmList = nil
  local list, why = ui.list(box.rows.w, room)
  if list == nil then return refused('the list of alarms', why) end
  list.row_height = ROW_H
  list.separator = true
  for i = 1, math.min(#alarms, MAX_ROWS) do
    local entry = ui.list_entry(box.rows.w, ROW_H)
    if entry ~= nil then
      local when_text, note = row_text(alarms[i])
      -- **The words do not cover the line of the separator**: a `ui.label` paints its paper and one of the height of the row
      -- takes away the line below, which is what makes two alarms read as two rows (docs/30).
      local when_words = ui.label(box.rows.w // 2, ROW_H - 2)
      local note_words = ui.label(box.rows.w // 2 - 24, ROW_H - 2)
      if when_words ~= nil and note_words ~= nil then
        when_words.text = when_text
        when_words.valign = 'middle'
        when_words.scale = kSmall
        when_words:place(12, 0)
        note_words.text = note
        note_words.valign = 'middle'
        note_words.scale = kSmall
        note_words:place(12 + ui.text_width(when_text, kSmall) + 16, 0)
        entry:add(when_words)
        entry:add(note_words)
      end
      entry.marked = (marked == i)
      entry.on_click = function()
        marked = i
        load_form(i)
        save_form()
        rows_box(y, h)
        layout()
        paint_page()
      end
      list:add(entry)
    end
  end
  list.marked = marked
  list:place(MARGIN, y)
  alarmList = list
  box.rows_w, box.rows_h = box.rows.w, room
end

-- ============================================================ the controls, once
local MONTHS = { 'January', 'February', 'March', 'April', 'May', 'June',
                 'July', 'August', 'September', 'October', 'November', 'December' }

local named = {}      -- the name of the `state` block and the control that carries it

local function field(name, label, items, choose)
  local one
  local why
  one, why = ui.selector(2, 2)
  if one == nil then
    refused(name, why)
    return nil
  end
  one.label = label
  one.items = items
  one.empty = '-'
  one.index = 0
  one.scale = kBody
  one.on_open = function(self)
    wanted = function() open_picker(self, choose) end
  end
  one.on_focus = function(self, on) remember(on, name) end
  named[name] = one
  return one
end

local function make_controls()
  local why
  tabs, why = ui.tabs(2, 2)
  if tabs == nil then return refused('the strip of tabs', why) end
  tabs.items = TABS
  tabs.index = page
  -- **The four words have to fit whole**: in four columns of 129 pixels, «Chrono» at the letter of the body is
  -- left as «Chr…», and the paper writes them at the small size (docs/92).
  tabs.scale = kSmall
  tabs.on_change = function(self, index)
    if index == nil or index == page then return end
    wanted = function()
      close_card()
      page = index
      hint = ''
      layout()
      paint_page()
      save_form()
    end
  end
  named.tabs = tabs

  daySel = field('day', 'Day', DAYS, function(i) end)
  moSel = field('month', 'Month', MONTHS, function(i) end)
  hourSel = field('hour', 'Hour', HOURS, function(i) end)
  quarSel = field('minute', 'Minute', QUARTERS, function(i) end)
  minSel = field('minutes', 'Minutes', MINUTES, function(i) end)
  secSel = field('seconds', 'Seconds', SECONDS, function(i) end)

  noteBox, why = ui.textbox(2, 2)
  if noteBox == nil then return refused('the note', why) end
  noteBox.text = ''
  noteBox.scale = kBody
  noteBox.keyboard = 'alpha'
  noteBox.on_focus = function(self, on) remember(on, 'note') end
  named.note = noteBox

  primary, why = ui.button(2, 2)
  if primary == nil then return refused('the button', why) end
  primary.title = 'Add'
  primary.primary = true
  primary.scale = kBody
  primary.on_click = function()
    wanted = function()
      if page == 2 then add_or_save() else start_or_pause() end
    end
  end
  primary.on_focus = function(self, on) remember(on, 'commit') end
  named.commit = primary

  secondary, why = ui.button(2, 2)
  if secondary == nil then return refused('the second button', why) end
  secondary.title = 'Reset'
  secondary.scale = kBody
  secondary.on_click = function() wanted = function() reset_or_hold() end end
  secondary.on_focus = function(self, on) remember(on, 'more') end
  named.more = secondary

  dismiss, why = ui.button(2, 2)
  if dismiss == nil then return refused('the door of the alarm', why) end
  dismiss.title = 'Dismiss'
  dismiss.primary = true
  dismiss.scale = kBody
  dismiss.on_click = function() wanted = function() dismiss_alarm() end end
  named.dismiss = dismiss
end

-- **The name of the button is the work of the tab that is in front**, and the blinker of the tab is none of them:
-- the screen that is only to be read does not ask for the finger (PaperOS, `apply`).
apply_page = function()
  tabs.index = page
  if page == 2 then
    primary.title = (editing ~= 0) and 'Save' or 'Add'
    secondary.title = 'Delete'
  elseif page == 4 then
    primary.title = chronoRun and 'Pause' or 'Start'
    secondary.title = 'Reset'
  else
    primary.title = counting and 'Pause' or 'Start'
    secondary.title = 'Reset'
  end
end

-- ============================================================ what rings
arm_countdown = function()
  if armedTimer ~= 0 then
    alarm.cancel(armedTimer)
    armedTimer = 0
  end
  local left = left_now()
  if left <= 0 then return end
  -- **`persist` because the countdown is not of this boot**: the countdown has to ring even if the board was
  -- unplugged and plugged back in, which is the same promise the daily alarm asks for with its `repeat` (docs/30).
  local ok, id = pcall(alarm.at, { in_ms = left, raise = true, payload = 'timer', persist = true })
  armedTimer = (ok and type(id) == 'number') and id or 0
  if armedTimer == 0 then
    console.print('clock: the countdown is running without a promise (' .. tostring(ok and id or id.code or id) .. ')')
  end
end

-- **The countdown is a promise like the alarm and wakes the board the same way**, so when it expires the system opens
-- the app, calls this and the big screen is the same for both (PaperOS, `countdownDone`).
function on_alarm(id, payload, meta)
  if armedTimer ~= 0 and id == armedTimer then
    armedTimer = 0
    counting = false
    leftMs = 0
    leftAt = 0
    timerWhy = ''
    fired = { when = 'Time is up', note = 'The countdown has finished.' }
    out_of_place = true
    write_run()
    return
  end
  if armed ~= 0 and id == armed then
    armed = 0
    local when_text = tostring(payload or '')
    local note = 'It is time.'
    for _, one in ipairs(alarms) do
      local text, said = row_text(one)
      if text == when_text then
        note = (said ~= '') and said or 'It is time.'
        break
      end
    end
    fired = { when = (when_text ~= '') and when_text or 'Alarm', note = note }
    out_of_place = true
    return
  end
  -- **And what comes from a `raise` has no id to compare itself with** (0.190.7): a page that was raised is a fresh start, so
  -- `armed` and `armedTimer` are zero and the only thing that says what has rung is the payload —the text of the row as it was
  -- armed, or `timer`—. Without this a wake-up alarm that rings with the clock closed opens the clock and does not say that it has rung, which is
  -- what happened since the `raise` exists (docs/30, docs/60).
  if fired == nil and type(payload) == 'string' and payload ~= '' then
    if payload == 'timer' then
      fired = { when = 'Time is up', note = 'The countdown has finished.' }
    else
      local note = 'It is time.'
      for _, one in ipairs(alarms) do
        local text, said = row_text(one)
        if text == payload then
          note = (said ~= '') and said or 'It is time.'
          break
        end
      end
      fired = { when = payload, note = note }
    end
    out_of_place = true
  end
end

-- **A window only carries the call of the alarm**: the system loads the entry to open the app and straight away calls
-- `on_alarm`, and without this door every window would arm a new alarm and the system would call itself for ever
-- (docs/30, tried on the board).
if not console.is_foreground() then return end

-- ============================================================ the app
read_alarms()
sort_alarms()
-- **The chronograph and the countdown come back before the page** (0.189.103): what the disk says is what the person
-- left running, and the countdown leaves its promise to the system again so that it rings even if the app is not there.
read_run()

make_controls()

-- **And the countdown the person had picked, now that the two fields exist**: a countdown that comes back with the
-- right minutes and seconds is a countdown that was never lost (docs/30, docs/45).
if runPick ~= nil and runPick.min ~= nil and runPick.sec ~= nil then
  minSel.index = math.min(math.max(1, runPick.min + 1), #MINUTES)
  secSel.index = math.min(math.max(1, runPick.sec + 1), #SECONDS)
end

-- **The view the person left**: the tab, the marked row and the note, and the ring on the control that had it. What
-- is not of this shape is thrown away and the page starts like a new app (docs/30).
do
  local was = load_state()
  if was ~= nil then
    local tab = tonumber(was.tab or '')
    if tab ~= nil then page = math.min(math.max(1, tab), #TABS) end
    local mark = tonumber(was.marked or '')
    if mark ~= nil then marked = math.min(math.max(0, mark), #alarms) end
    if was.text.note ~= nil then
      noteBox.text = was.text.note
    end
    shape.focus = was.focus
  end
end

-- **The old promises of this app are given as finished before arming a new one**: the queue of the system survives
-- the restarts and the copies of the board, and an app that arrives with six of its own cannot arm any more
-- (`E_NOMEM`, measured on the emulator). What counts is one promise and not two (docs/30, docs/60).
-- **And only its own**: until 0.189.172 this loop emptied the whole queue and opening `Clock` erased the notices of
-- the `agenda` and the `meteo`, which armed them again on the next load (docs/30, docs/60).
local function forget_old_promises()
  local ok, mine = pcall(alarm.list)
  if not ok or type(mine) ~= 'table' then return end
  for _, one in ipairs(mine) do
    if type(one) == 'table' and one.id ~= nil and one.app == app.id then pcall(alarm.cancel, one.id) end
  end
end

forget_old_promises()
-- **And the promise of the countdown is left again AFTER erasing the old ones** (0.189.103): `forget_old_promises` empties
-- the queue of this app —an alarm of the previous copy of the board cannot count as one of this one— and arming it before is
-- arming it for the next line to throw it away (docs/30, docs/60).
if counting then arm_countdown() end
-- And the run as it is now on the disk: the moment of the return is the new anchor (docs/30).
write_run()
apply_page()
layout()
paint_page()
arm_next()

if shape.focus ~= nil and named[shape.focus] ~= nil then ui.focus(named[shape.focus]) end

-- **An alarm is the system's and its call is between two turns**: what has rung is left said and the loop does the work.
-- **And what the hook may have left is not erased** (0.190.7): a page raised by an alarm receives the hook just after
-- these lines and, if the flag were set to false here, the alarm screen would never be painted. It is cleaned only when there
-- is nothing to show.
if fired == nil then out_of_place = false end

while true do
  -- **The wish of a control**, which is what the finger or the dial has asked for on the previous turn.
  if wanted ~= nil then
    local doing = wanted
    wanted = nil
    -- **Half a pass before doing it**: the system has just written the button that has been released *after* the hook, and
    -- a page repainted inside the same gesture keeps the word of the old button stamped where it no longer is.
    sys.delay(300):await()
    doing()
  end

  if out_of_place then
    out_of_place = false
    apply_page()
    layout()
    paint_page()
    -- **The alarm screen is painted twice, and the second one is the one that counts**: the system has just written there
    -- the release of the button that has fired the countdown, and that pass falls over the new page and leaves there
    -- the drawing of the previous page. The second pass washes it, and it is paid once per alarm.
    sys.delay(400):await()
    layout()
    paint_page()
  end

  local caps = ui.caps()
  if caps.width ~= wid or caps.height ~= hei then
    apply_page()
    layout()
    paint_page()
  end

  local dirty = false

  -- **What changes with the minute is the field of the hands and the hour above**, and what changes with the hour is the dial
  -- with its mark. The two questions are separate so that the dial does not return to the pass sixty times an hour
  -- (the owner: *«the dial will not have to be redrawn on every change»*).
  local face_dirty = false
  if fired == nil and page == 1 then
    if orn_key() ~= tick.orn then
      tick.orn, tick.hands, tick.hour, tick.day = orn_key(), hands_key(), hour_text(), day_text()
      paint_dial()
      face_dirty = true
    else
      if hands_key() ~= tick.hands then
        tick.hands = hands_key()
        paint_hands_only()
        face_dirty = true
        passes = passes + 1
      end
      local hour_now = hour_text()
      if hour_now ~= tick.hour then
        tick.hour = hour_now
        paint_hour()
        dirty = true
      end
      local day_now = day_text()
      if day_now ~= tick.day then
        tick.day = day_now
        paint_day()
        dirty = true
      end
    end
  end

  local big_now = big_text()
  if big_now ~= tick.big then
    tick.big = big_now
    paint_big()
    dirty = true
  end

  local note_now = note_text()
  if note_now ~= tick.note then
    tick.note = note_now
    paint_note()
    dirty = true
  end

  -- **The quality is chosen by the system, and it is a decision**: the face carries a grey that `du` cannot paint (PaperOS,
  -- `Clock.md`) and the number of the countdown changes every second, where `du` leaves five sixteenths of the previous figure and the
  -- number ends up reading double. The system is the one that knows what the glass bears: `gld16` while it is fine and the clean wash when
  -- it says it has had enough (docs/30, docs/50) —and once every ten minutes, so that the ghost of the previous hand does not stay
  -- there—.
  if dirty or face_dirty then
    local clean = face_dirty and (passes >= 10)
    if clean then passes = 0 end
    ui.present(clean and kCleanMode or kSoftMode)
  end

  -- **And a tap outside the card closes it**, which is what a card over a page means: the values and the two keys
  -- are the system's and the page under it answers nothing, so the way out is a finger that lands beside the card. It is asked
  -- of the **gestures** and not of `touch.read()`: a card of the system owns the fingers that fall on it, and a page that read
  -- the raw points while one is up read none of them —nor the ones beside it— (docs/30, docs/90).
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
