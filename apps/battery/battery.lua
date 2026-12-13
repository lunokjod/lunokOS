-- battery: **the battery of the last hours, in a chart** (0.189.144, a port of `data/app/Battery` of the paper
-- project). The paper project wrote it with three decisions that this port keeps whole (its README §10.4): **the sample is
-- taken by an ALARM** —the only way the system calls an app that is not in front—, **the data is in a FILE** —the RAM goes
-- off— and **no prediction is made**: the page says what the battery did and not what it will do.
--
-- What changes from the original is what the system already has: the page is one `ui.label` and three `ui.button` and the
-- chart is **a control of the system** (`ui.chart`, new here because the paper's chart was a drawing of the app), and the
-- log lives in the folder of the app (`fs.data`) instead of a drive chosen by hand.
--
-- **The doors it uses**: `power.battery` (the number now), `time.date` (the hour of the sample), `fs.data`/`fs.read`/
-- `fs.write` (the log and the preference), `alarm.at` (a sample every ten minutes), `sys.session` (the shape of the view) and
-- `ui.*` (the page). None of them is new.
--
-- **What is a preference and what is shape**: the window chosen (1, 6 or 24 hours) is a decision of the person and goes to the
-- file of the app; the ring of the dial, which is where the person was, goes to the `state` session (docs/30, docs/45 §5 bis).

local kLayout = 'v1'          -- raise it when a control changes its name or the page changes its shape
-- **The page is washed with sixteen levels and without a blink** (0.189.144): the chart is a line that is made again
-- whole every time, and a `du` leaves the ghost of the line before it —the same lesson the paper project wrote down
-- about its chart: the drawing is repainted with sixteen greys and not with the cheap pass— (docs/50, docs/90).
local kPageMode = 'gld16'

local MARGIN = 20
local GAP = 14
local BIG_H = 96              -- the percentage, which is the number of the page
local DETAIL_H = 32           -- the volts and the cable, below
local LEGEND_H = 34           -- the sentence of the window
local NOTE_H = 66             -- two lines: the foot and what could not be done
local ROW_H = 63              -- the row of the three buttons

-- **A sample every ten minutes**, which is what the paper project chose (docs/60): the battery of a board moves
-- about a percent every half hour, and a sample a minute would be a log of paper.
local kSampleMs = 10 * 60 * 1000
local kSampleMinutes = 10

-- **Twenty-four hours at ten minutes are a hundred and forty-four samples**, and the chart draws forty-eight: the log
-- keeps the whole day and the window shown takes one of every three when it has to. The ceiling is the log's and not
-- the control's, because a window of twenty-four hours with forty-eight samples is half an hour a sample.
local kMostSamples = 144
local kChartSamples = 48

-- The three windows, said in hours, and the name of each button.
local Ranges = { 1, 6, 24 }

-- **The threshold of this app is nine percent** and not the system's: what turns the board off is another number (docs/60), and
-- the warning here is that of a page that looks at what happened, not that of a system that has to protect itself.
local kLowPct = 9

local kLog = 'samples.txt'    -- in `fs.data()`, which is the folder of this app
local kPrefs = 'settings.txt'

-- The window shown, by index of `Ranges`; the six hours is the one on open, as in the original.
local range = 2

-- The log, from the oldest sample to the newest: `{t=minutes of the day or -1, p=percentage}`. Two lists of tables
-- would be twice the memory for the same numbers, and a sample is a table of two keys.
local samples = {}

local trouble = ''            -- what could not be read or saved
local armed = nil             -- the alarm that carries the samples

local shape = { focus = nil }
local session = nil
local named = {}              -- the name of each button, for the session

local wid, hei = 0, 0
local big, detail, chart, legend, note, note2
local buttons = {}

-- ---------------------------------------------------------------- the folder of the app

local function my_folder()
  local ok, folder = pcall(fs.data)
  if not ok or type(folder) ~= 'string' or folder == '' then return nil end
  pcall(fs.mkdir, folder)     -- it is almost always there already, and an error from here is nothing
  return folder
end

local function my_file(name)
  local folder = my_folder()
  if folder == nil then return nil end
  return folder .. '/' .. name
end

-- ---------------------------------------------------------------- the `state` session

local function the_state()
  if session == nil then
    session = sys.session('state', 1024)
  end
  return session
end

local function save_state()
  local block = the_state()
  if block == nil then return end
  local lines = { kLayout }
  if shape.focus ~= nil then lines[#lines + 1] = 'focus=' .. shape.focus end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
end

-- **The block is read whole and it ends at the first zero mark** (0.189.52): the block is a kilobyte and what was
-- written is shorter, so what comes after is the zero the kernel made it with —and the zero of the page that was longer
-- before—, and a line with zeros behind it is not a value (docs/30, docs/45 §5 bis).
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

-- ---------------------------------------------------------------- the preference

local function read_range()
  local path = my_file(kPrefs)
  if path == nil then return end
  local ok, text = pcall(fs.read, path)
  if not ok or type(text) ~= 'string' then return end
  local wanted = tonumber(text:match('range=(%d+)') or '')
  if wanted ~= nil and Ranges[wanted] ~= nil then range = wanted end
end

local function write_range()
  local path = my_file(kPrefs)
  if path == nil then return end
  -- **`fs.write` returns the bytes and not a boolean** (docs/30): a `pcall` does not care whether the door answers `nil, error`, and
  -- a preference that could not be saved is no drama; what must not be done is to say yes.
  fs.write(path, string.format('range=%d\n', range))
end

-- ---------------------------------------------------------------- the log

-- **A sample is a line `minutes,percentage`**, and the minute is **-1 when this board has no clock**: the paper
-- project wrote the same shape and this is the one a person can read with `cat` if the app ever goes wrong (docs/30).
local function read_log()
  samples = {}
  local path = my_file(kLog)
  if path == nil then return end
  -- **A file that is not there is not an error**: it is the first time of this log (docs/30).
  local text, why = fs.read(path)
  if type(text) ~= 'string' then
    local code = type(why) == 'table' and why.code or nil
    if code ~= nil and code ~= 'E_NOENT' and code ~= 'E_IO' then
      trouble = 'The log could not be read (' .. tostring(code) .. ').'
    end
    return
  end
  for line in text:gmatch('[^\n]+') do
    local t, p = line:match('^(%-?%d+),(%-?%d+)$')
    if t ~= nil then
      local minutes, percent = tonumber(t), tonumber(p)
      if minutes ~= nil and percent ~= nil and percent >= 0 and percent <= 100 then
        samples[#samples + 1] = { t = minutes, p = percent }
      end
    end
  end
  while #samples > kMostSamples do table.remove(samples, 1) end
end

local function write_log()
  local path = my_file(kLog)
  if path == nil then
    trouble = 'This app has no folder of its own, so the log is in this page only.'
    return false
  end
  local text = ''
  for _, one in ipairs(samples) do
    text = text .. one.t .. ',' .. one.p .. '\n'
  end
  -- **The answer is what says whether it was written**: `fs.write` returns the bytes or `nil, error`, and a lone `pcall` does not see it
  -- (docs/30). A page that says it saved when it did not is worse than one that does not save.
  local written, why = fs.write(path, text)
  if type(written) ~= 'number' then
    trouble = 'The log could not be saved: ' .. tostring(why and why.code or why or 'no room')
    return false
  end
  trouble = ''
  return true
end

-- ---------------------------------------------------------------- what the board says now

local function now_of_the_board()
  local ok, battery = pcall(power.battery)
  if not ok or type(battery) ~= 'table' then return nil end
  if type(battery.pct) ~= 'number' or battery.pct < 0 then return nil end
  -- **The hour of the sample is the minute of the day**, and **-1 if the clock does not answer**: a board with no hour cannot order
  -- its log and the page has to say so instead of inventing an axis (docs/60).
  local t = -1
  local today = time.date()
  if today ~= nil then t = today.hour * 60 + today.min end
  -- **And what the coulomb counter knows on top of that** (0.190.155, the owner: *«Look at the battery examples (is it the hardware we have?)
  -- ... If they are of use, add the information to the battery app»*): the BQ27220 of this board counts coulombs, so it also says
  -- the current that goes in or out of the cell and the charge that is left in it. A board with a divider on an ADC has no such fields and
  -- the page does not find them (`nil`), which is what a page that does not know whether its number is true must do (docs/30, docs/50).
  return t, battery.pct, battery.mv, battery.charging, battery.ma, battery.mah, battery.mah_full
end

-- **The clock that carries the samples** (0.190.153, the owner: *«Add the information to the Battery app»*). The alarm that takes a
-- sample every ten minutes is worth exactly what the clock that keeps it is worth: a board whose chip is holding the hour
-- samples with the board powered off, and one whose chip lost its cell —or has none— only samples while somebody is using it.
-- `time.caps()` already said it and nobody looked at it, so the chart could stay flat and look like a quiet battery.
-- **The model is given by the board** (`chip`: "PCF8563" here, "BM8563" on the Paper, empty where there is none) and **the state by the chip** (`cell`:
-- "ok", "lost", "silent" or "none"), which is the difference between changing a cell and looking for a cable (docs/30, docs/50, docs/60).
local function clock_of_the_board()
  local ok, one = pcall(time.caps)
  if not ok or type(one) ~= 'table' then return nil end
  return one
end

-- **One sample a minute at most**: two readings inside the same minute are the same sample, and the clock is what
-- says so. With no clock, one per call, which is what the original did.
local function record()
  local t, percent = now_of_the_board()
  if percent == nil then return false end
  local last = samples[#samples]
  if last ~= nil and t >= 0 and last.t == t then return false end
  samples[#samples + 1] = { t = t, p = percent }
  while #samples > kMostSamples do table.remove(samples, 1) end
  trouble = ''
  write_log()
  -- **Every sample leaves a line in the log of the system**: it is what a person reads when the page says something that does
  -- not look right, and what a case of the suite measures (docs/30, docs/85).
  console.print(string.format('battery: sample %d%% at %s', percent,
                              (t >= 0) and string.format('%02d:%02d', t // 60, t % 60) or 'no clock'))
  return true
end

-- ---------------------------------------------------------------- the windows

-- **The window chosen, in samples**: the ones of the last N hours when the clock is known, and the last N times ten
-- minutes when it is not —a board with no clock still knows how often the alarm comes—.
local function window_of(index)
  local n = #samples
  if n == 0 then return 0, -1 end
  local last = samples[n]
  local first = n
  if last.t >= 0 then
    local limit = last.t - Ranges[index] * 60
    while first > 1 and samples[first - 1].t >= limit do first = first - 1 end
  else
    first = math.max(1, n - Ranges[index] * 60 / kSampleMinutes + 1)
  end
  return first, n
end

-- **One sample of every so many when the window does not hold them**: the chart holds forty-eight and a day of samples is a hundred
-- and forty-four, so the window is thinned evenly and the last sample is always the last one. A chart that dropped the
-- newest sample would say the battery stopped an hour ago (docs/90).
local function thin(first, last)
  local count = last - first + 1
  if count <= kChartSamples then return first, last, 1 end
  return first, last, math.ceil(count / kChartSamples)
end

-- **The minutes have to go up for the log to be a timeline**: a clock that was set from the network or a page
-- that crossed the hour of summer can put a sample behind the one before it, and a chart that draws that as a timeline is a
-- chart that says the battery went backwards. From the first sample that breaks it the window has **no clock** and the page
-- says so, which is the rule the paper project followed with a sample of its own (docs/60).
local function timeline(first, last)
  local before = nil
  for i = first, last do
    local t = samples[i].t
    if t < 0 then return false end
    if before ~= nil and t < before then return false end
    before = t
  end
  return true
end

local function trend_of(first, last)
  if last - first < 1 then return nil end
  local a, b = samples[first], samples[last]
  local minutes = 0
  if a.t >= 0 and b.t >= 0 then
    minutes = b.t - a.t
  else
    minutes = (last - first) * kSampleMinutes
  end
  if minutes < 20 then return nil end
  return (b.p - a.p) * 60 / minutes
end

-- **The sentence of the window says the window for real**: with a log of two hours the page says "Last 2 h" and not "Last 6 h",
-- because a ceiling that looks like a measurement is a lie (the rule the paper project wrote for this line).
local function legend_text(first, last)
  local n = last - first + 1
  if n <= 0 then return 'No samples yet.' end
  -- **One sample is not a trend**: one sample says where the battery is and nothing about where it goes, and a page
  -- that wrote "steady" would be inventing a measurement (the rule the paper project wrote for this line).
  if n < 2 then return 'One sample so far.' end
  local a, b = samples[first], samples[last]
  local with_clock = timeline(first, last)
  local trend = trend_of(first, last)
  local how = 'steady'
  if trend ~= nil and trend > 0.2 then how = string.format('+%.1f %%/h', trend) end
  if trend ~= nil and trend < -0.2 then how = string.format('%.1f %%/h', trend) end
  if not with_clock then return string.format('%d samples, no clock, %s', n, how) end
  -- **The window said is the one there is**, not the one chosen: a log of two hours says "Last 2 h" and not "Last 6 h"
  -- (the paper project's rule for this line).
  local minutes = b.t - a.t
  local window
  if minutes < Ranges[range] * 60 then
    if minutes < 60 then window = string.format('Last %d min', minutes) else
      window = string.format('Last %d h', math.floor(minutes / 60))
    end
  else
    window = string.format('Last %d h', Ranges[range])
  end
  return string.format('%s: %d samples, %s', window, n, how)
end

-- ---------------------------------------------------------------- the page

local function collect()
  local first, last, every = thin(window_of(range))
  -- **With no timeline the chart draws none**: the samples go one after the other and the axis says "no clock",
  -- which is what the control does when its minutes are negative (docs/30).
  local ordered = timeline(first, last)
  local values, times = {}, {}
  for i = first, last, every do
    values[#values + 1] = samples[i].p
    times[#times + 1] = ordered and samples[i].t or -1
  end
  -- **The last sample is always there**: the thinning must not lose where the history arrives.
  if #values > 0 and (last - first) % every ~= 0 then
    values[#values + 1] = samples[last].p
    times[#times + 1] = ordered and samples[last].t or -1
  end
  return values, times
end

local function refresh()
  local _, percent, mv, charging, ma, mah, mah_full = now_of_the_board()
  if big ~= nil then
    big.text = (percent ~= nil) and string.format('%d%%', percent) or '--'
  end
  if detail ~= nil then
    local words = ''
    if mv ~= nil and mv > 0 then words = string.format('%.3f V', mv / 1000) end
    -- **The current, with its sign** (0.190.155): what goes in and what goes out are the same number with two signs, and it is what
    -- explains the slope of the chart. **The capacities only fit on a wide glass**: on a small one what would be lost is the
    -- cable, and the cable is what a person looks at when the board does not charge (docs/30, docs/92).
    if ma ~= nil then words = words .. string.format('   %+d mA', ma) end
    local wide = (wid <= 0) or (wid >= 400)
    if wide and mah ~= nil and mah_full ~= nil and mah_full > 0 then
      words = words .. string.format('   %d/%d mAh', mah, mah_full)
    end
    if charging then words = words .. '   plugged in' end
    detail.text = words
  end
  if chart ~= nil then
    local values, times = collect()
    chart.values = values
    chart.times = times
    chart.suffix = '%'
    -- **The physical range of a battery is zero to a hundred**, and the chart does not leave it even with the look of a point: a full battery
    -- still says 100 (docs/90).
    chart.min = 0
    chart.max = 100
  end
  if legend ~= nil then
    local first, last = window_of(range)
    legend.text = legend_text(first, last)
  end
  if note ~= nil then
    if trouble ~= '' then
      note.text = trouble
      if note2 ~= nil then note2.text = '' end
    else
      -- **The sentence of the foot says who counts the samples** (0.190.153): the chip with a cell carries them with the board off, and the one
      -- that has none —or has lost it— only while the board is awake. It is what explains a chart that ends when it goes off.
      local clock = clock_of_the_board()
      local chip = (clock ~= nil and type(clock.chip) == 'string') and clock.chip or ''
      local cell = (clock ~= nil and type(clock.cell) == 'string') and clock.cell or 'none'
      if cell == 'lost' or cell == 'silent' or cell == 'none' then
        if cell == 'none' then
          note.text = 'This board has no clock chip:'
        elseif cell == 'lost' then
          note.text = ((chip ~= '') and chip or 'The clock chip') .. ' lost its cell:'
        else
          note.text = ((chip ~= '') and chip or 'The clock chip') .. ' does not answer:'
        end
        if note2 ~= nil then note2.text = 'the samples stop while the board is off.' end
      else
        note.text = (chip ~= '') and string.format('A sample every ten minutes, on the %s.', chip)
                                  or 'A sample every ten minutes,'
        if note2 ~= nil then note2.text = 'A tap on the paper takes one now.' end
      end
    end
  end
  -- **The window chosen carries the thick frame**, which is the signal this system has for «this is the chosen one»: the
  -- primary frame is three pixels and the others one, and the ring of the dial is still the person's (docs/30, docs/92).
  for index, one in ipairs(buttons) do
    one.primary = (index == range) and true or false
  end
end

-- **A new window is washed whole and a new sample is not**: a range change draws a whole other line in the same box, and
-- the sixteen-level pass of the paper project leaves the ghost of the one before it —which is what the emulator showed on
-- the third tap—; a new sample moves the end of the line and the cheap wash is enough. The two blinks of a `gc16` are paid
-- once, when a person asks for another window, and never on the ten-minute sample (docs/50, docs/90).
local function paint_page(mode)
  refresh()
  ui.present(mode or kPageMode)
end

local function layout()
  local width = wid - 2 * MARGIN
  if big ~= nil then
    big:resize(width, BIG_H)
    big:place(MARGIN, MARGIN)
  end
  local y = MARGIN + BIG_H + 2
  if detail ~= nil then
    detail:resize(width, DETAIL_H)
    detail:place(MARGIN, y)
  end
  y = y + DETAIL_H + GAP

  -- **The chart takes what is left**: the three buttons and the two lines are fixed, and the chart is the elastic one
  -- (the rule the paper project wrote for this page, and the reason its own chart filled the middle).
  local bottom = hei - MARGIN - ROW_H
  local note_top = bottom - GAP - NOTE_H
  local legend_top = note_top - GAP - LEGEND_H
  local chart_h = legend_top - GAP - y
  if chart ~= nil then
    chart:resize(width, math.max(80, chart_h))
    chart:place(MARGIN, y)
  end
  if legend ~= nil then
    legend:resize(width, LEGEND_H)
    legend:place(MARGIN, legend_top)
  end
  if note ~= nil then
    note:resize(width, NOTE_H / 2)
    note:place(MARGIN, note_top)
  end
  if note2 ~= nil then
    note2:resize(width, NOTE_H / 2)
    note2:place(MARGIN, note_top + NOTE_H / 2)
  end

  -- **The three buttons share the width in equal parts**, and the one with the chosen window stays marked.
  local count = #buttons
  if count > 0 then
    local each = math.floor((width - (count - 1) * GAP) / count)
    for index, one in ipairs(buttons) do
      one:resize(each, ROW_H)
      one:place(MARGIN + (index - 1) * (each + GAP), bottom)
    end
  end
end

local function settle()
  local c = ui.caps()
  if c.width == wid and c.height == hei then
    layout()
    paint_page()
    return
  end
  wid, hei = c.width, c.height
  layout()
  paint_page()
end

local function build()
  wid, hei = ui.caps().width, ui.caps().height
  named = {}

  local why = nil
  big, why = ui.label(2, 72)
  if big == nil then
    console.print('battery: no big number (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  big.text = '--'
  big.scale = 7
  big.align = 'left'

  detail, why = ui.label(2, 3)
  if detail == nil then
    console.print('battery: no line under the number (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  detail.text = ''
  detail.scale = 2

  chart, why = ui.chart(2, 2)
  if chart == nil then
    console.print('battery: no chart (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end

  legend, why = ui.label(2, 3)
  if legend == nil then
    console.print('battery: no line of the window (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  legend.text = ''
  legend.scale = 2

  -- **The foot is two lines and not one**: a label does not wrap (docs/30) and the sentence of this foot is longer than the
  -- page at the size of a text, so the second line is its own label instead of a sentence cut with "..." —the rule the
  -- paper project wrote for its notice, which had two lines of room (docs/92).
  note, why = ui.label(2, 3)
  if note == nil then
    console.print('battery: no line of the foot (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  note.text = ''
  note.scale = 2

  note2, why = ui.label(2, 3)
  if note2 == nil then
    console.print('battery: no second line of the foot (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  note2.text = ''
  note2.scale = 2

  -- **Three buttons and not a chooser**: the window of a chart is a thing a person presses while looking at the picture, and a
  -- card over the page would hide the picture it is choosing from (docs/30, docs/92).
  buttons = {}
  for index, hours in ipairs(Ranges) do
    local one = nil
    one, why = ui.button(2, 2)
    if one == nil then
      console.print('battery: no button for ' .. hours .. ' h (' .. tostring(why and why.code or 'the memory') .. ')')
      return false
    end
    one.title = hours .. ' h'
    one.primary = (index == range) and true or false
    local name = 'range' .. hours
    one.on_focus = function(self, on)
      if on then shape.focus = name end
    end
    one.on_click = function()
      range = index
      write_range()
      save_state()
      layout()
      paint_page('gc16')
    end
    named[name] = one
    buttons[#buttons + 1] = one
  end

  if shape.focus ~= nil and named[shape.focus] ~= nil then ui.focus(named[shape.focus]) end
  return true
end

-- **What has rung is done inside the hook and not in the loop** (0.189.145): an alarm that comes due with the app closed opens a
-- **window**, and a window calls `on_alarm` and right after closes the app — so a sample left for the loop of the
-- page is a sample that is never taken, which is exactly what the alarm had to do. The hook cannot wait, and
-- writing down a sample waits for nothing: it reads what the board says, adds it to the list and writes the file (docs/30, docs/60).
local due = nil
local loaded = false

function on_alarm(id, payload, meta)
  local mine = (payload == 'sample') or (meta ~= nil and meta.missed ~= nil and meta.missed > 0)
  if not mine then return end
  -- **In a window the block above has read nothing**: the entry of a window runs only down to this point, so the log has to
  -- be read here or the sample would be saved over a day of samples with one line (docs/30, docs/60).
  if not loaded then
    read_log()
    loaded = true
  end
  record()
  due = true
end

-- **A window only carries the call of the alarm** (0.189.145): the system loads the entry to open the app and calls
-- `on_alarm` right away, and without this door every window would build a page nobody sees and arm an alarm that the system
-- would answer with another window, for ever (docs/30, tried on the board).
if not console.is_foreground() then return end

read_range()
read_log()
loaded = true
if not build() then return end
local was = load_state()
if was ~= nil and was.focus ~= nil then shape.focus = was.focus end
-- **A name that is not one of the buttons is not a focus, it is a page with no ring**: the name is valued before it is used
-- (docs/30, docs/45 §5 bis).
if shape.focus ~= nil and named[shape.focus] ~= nil then ui.focus(named[shape.focus]) end

-- **A sample on open**, which is what gives the page a point before ten minutes pass, and **an alarm
-- for the others**: the app records, and then the system calls it every ten minutes whether it is in front or not.
record()
console.print(string.format('battery: %d h window, %d in the log', Ranges[range], #samples))
layout()
paint_page()

-- **The old promises of this app are given as finished before arming a new one**: the queue of the system survives
-- a restart and a copy of the board, and an app that comes back with six of its own cannot arm another one (docs/30).
-- **And only its own**: until 0.189.172 this loop cancelled the whole queue —the `meteo` one and the `agenda` one too—
-- and opening `battery` erased the notices of the other apps, which armed them again on the next load (docs/30, docs/60).
local function forget_old_promises()
  local ok, mine = pcall(alarm.list)
  if not ok or type(mine) ~= 'table' then return end
  for _, one in ipairs(mine) do
    if type(one) == 'table' and one.id ~= nil and one.app == app.id then pcall(alarm.cancel, one.id) end
  end
end

forget_old_promises()
-- **`repeat` is a reserved word of Lua** and a table written `{repeat = 600}` does not parse: the field is written with
-- brackets and that is what the queue of the system expects (docs/30, docs/60).
local armed_ok, id = pcall(alarm.at, { in_ms = kSampleMs, payload = 'sample',
                                       ["repeat"] = math.floor(kSampleMs / 1000), persist = true })
if armed_ok then
  armed = id
else
  trouble = 'No alarm: this page only records when it is opened.'
end
save_state()

-- **The ring and the window are saved when the page leaves**, which is the pact of the `state` session (docs/30, docs/45).
function on_pause() save_state() end
function on_save() save_state() end
function on_close() save_state() end

while true do
  if due ~= nil then
    due = nil
    paint_page()
  end

  -- **A change of size makes the whole page again**: the system makes a new view for the whole glass or for the band of
  -- the keyboard, and every canvas of the page comes back dead, so the page is built again in the box it has now.
  local c = ui.caps()
  if c.width ~= wid or c.height ~= hei then
    wid, hei = c.width, c.height
    if build() then
      local again = load_state()
      if again ~= nil and again.focus ~= nil then shape.focus = again.focus end
      if shape.focus ~= nil and named[shape.focus] ~= nil then ui.focus(named[shape.focus]) end
      layout()
      paint_page()
    end
  end

  -- **A tap on the paper takes a sample now**: a gesture no control has taken is the page's, and the foot of the page says
  -- so (docs/30, docs/90).
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'tap' then
      if record() then paint_page() end
    end
    gesture = touch.gesture()
  end

  sys.delay(150):await()
end
