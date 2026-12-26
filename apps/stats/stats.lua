-- stats: **what the machine costs, with the pies and the charts of the old one** (0.192.36, the owner: *«This does not look like that
-- app at all... I told you the same... with the charts, the pies... the stats in order.... This is very cool what you did. But it has nothing to do
-- with it!»*).
--
-- The original is `OLD/PaperOS/src/apps/log_app.cpp` —an app **in C++ of the kernel**, with four views and a button that walks them—: the
-- **summary** with the counts per category, a **chart** and the repeats; the **energy**, which is a **pie** of four slices with
-- its legend; the **devices**; and the whole **log**. This page does the first three with the counters that this
-- kernel already measures:
--
--   · **Cost**: the statistics **sorted by what they cost** —a dark bar per counter, the name on the left and the total on the
--     right, which is the drawing of the old summary—;
--   · **Time**: the **pie** of four slices with the **legend** next to it: the glass, the storage, Lua and the rest of what has been
--     measured, with a bar, the time and the percentage of each one. The tones of the legend are those of the control (`color`, `+4`, `+8`,
--     `+12`), so the grid and the slice are the same tone (docs/30);
--   · **Load**: two charts that refresh every ten seconds while the tab is on the glass —the load of the system
--     (`power.load()`, the same measure `load` prints at the prompt) and **what the RAM has taken** (`sys.heap()`, the total of the
--     heap minus what is left: what the interpreter has asked for is another thing and goes to the Memory tab)—, which is what the
--     owner asked for: *«In the Stats app: add a new tab: "Load", and go monitoring the load of the system (command
--     load) making a chart. And below another chart with the amount of memory in use now (refresh of the charts
--     timed while the view is active, every 10 seconds)»* (0.192.48). **And the window is half an hour** (0.192.60,
--     the owner: *«That the charts of the Load tab of the Stats app can hold 30 minutes of history back, now the chart
--     barely holds 7 minutes»*), with the history in a session of its own that is found again on entering
--     (*«Use session state to save the history between leaving and coming back to the app»*) and a **`tick`** of the system that takes one
--     a minute while the board is awake;
--   · **Memory**: `sys.heap()` —what the RAM has taken and how much is left, how many of these bytes have a name in the books and how many do not,
--     the biggest block, the extra memory and what the interpreter has asked for—, with **a column of the memory** in the corner that
--     paints the bytes taken and leaves the free ones in white (0.192.92);
--   · **Info**: what `info_app` showed —board, version, uptime, battery, radio—.
--
-- **What it does NOT do**: it resets no counter and erases nothing. A page of diagnosis that touches what it measures lies the next time.
--
-- **And the line chart of the old one cannot be done by any page over counters**: that one was the **rate of lines of the log**
-- ("lines per 2 s") and this system keeps no history —`sys.stats` gives the total of a counter and that is all—. An invented line
-- over data that does not exist is a lie with a good face. **What can be sampled is the present** (0.192.48): the
-- load and the memory are asked every ten seconds, the window is this app's and what is on the chart is what has been measured.

local caps = sys.caps()

-- **`v5`**: **System** and **Log** enter the strip (26/12/2026) and what was `Info` becomes the first rows of `System`,
-- the mounts already go at its end, so a shape of `v4` is thrown away: a `tab=5` from before would now be another page
-- (docs/30, docs/45).
local kLayout = 'v5'
local kStateBytes = 1024

-- **The letter of this page is big and dark** (0.192.66, the owner: *«In the whole Stats app, except the tabs. Bigger text in
-- general, and do not use pale greys»*): the body of the glass is thirty-six pixels (four steps), so a row of three
-- lines at two steps —eighteen— was half a page of text that is not read. The body of the letter here is **three steps** (twenty-seven
-- pixels) everywhere, and the tone of the detail is the dark grey of the house and not the pale one, which on this paper is not seen (docs/30, docs/92).
local MARGIN = 16
local GAP = 10
local TITLE_H = 52
local SUB_H = 34
local TABS_H = 46
local PIE_SIDE = 244   -- the side of the pie; the radius of the glass is cut at 120, so this is the maximum

-- **The order of the strip is the order of the tabs** and its numbers are the ones `shape.tab` saves (docs/30).
local kCostTab, kTimeTab, kLoadTab, kMemoryTab, kSystemTab, kLogTab = 1, 2, 3, 4, 5, 6
local TABS = { 'Cost', 'Time', 'Load', 'Memory', 'System', 'Log' }

local state_block = nil
-- **`shape` before the functions that read it**: a `local` only exists for the functions defined after it.
local shape = { tab = 1, page = 1 }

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

local function save_state()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, string.format('%s\ntab=%d\npage=%d\n', kLayout, shape.tab or 1, shape.page or 1))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, kStateBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  local head = text:match('^([^\n]*)')
  if head ~= kLayout then return end
  local tab = tonumber(text:match('tab=(%-?%d+)'))
  local page = tonumber(text:match('page=(%-?%d+)'))
  if tab ~= nil and tab >= 1 and tab <= #TABS then shape.tab = math.floor(tab) end
  if page ~= nil and page >= 1 then shape.page = math.floor(page) end
end

-- ------------------------------------------------------------------ the numbers, said the way the prompt says them

-- **The same scale as `meter::human_us`**: `845us`, `12.3ms`, `1.98s`, `3 min 07 s`, `1 h 12 min`. It is the letter of the column of the
-- prompt, and a page that said the same number another way would be a second truth (docs/30).
local function human(us)
  if us == nil then return '-' end
  if us < 1000 then return string.format('%dus', math.floor(us)) end
  local ms = us / 1000
  if ms < 1000 then return string.format('%.1fms', ms) end
  local s = ms / 1000
  if s < 60 then return string.format('%.2fs', s) end
  local minutes = math.floor(s / 60)
  local rest = math.floor(s) % 60
  if minutes < 60 then return string.format('%d min %02d s', minutes, rest) end
  return string.format('%dh %02dmin', math.floor(minutes / 60), minutes % 60)
end

local function kb(bytes)
  if bytes == nil then return '-' end
  if bytes >= 1024 * 1024 * 1024 then return string.format('%.1f GB', bytes / (1024 * 1024 * 1024)) end
  if bytes >= 1024 * 1024 then return string.format('%.1f MB', bytes / (1024 * 1024)) end
  return string.format('%.1f KB', bytes / 1024)
end

-- **The text of the glass is a byte per glyph** (docs/30, docs/93): the middle dot of the page is the one of Latin-1, `\183`,
-- and a `·` of UTF-8 goes up as two letters of the font.
local DOT = '\183'

-- **And a row can carry its bar of %** (0.192.67, the owner: *«Using lists we lost the bar of %? can we not nest it?»*):
-- a row of a list is an entry the app fills (`ui.list_entry` + `:add`), so what is inside can be what the page wants:
-- the title, the number and **a bar of the system** (`ui.progress`). `bar` is the percentage, or `nil` when the row has no total to
-- compare itself with (docs/30, docs/90).
local function row(title, detail, subtitle, bar)
  return { title = title, detail = detail, subtitle = subtitle, bar = bar }
end

local function percent_of(part, whole)
  if part == nil or whole == nil or whole <= 0 then return nil end
  local pct = math.floor(part * 100 / whole + 0.5)
  if pct < 0 then pct = 0 end
  if pct > 100 then pct = 100 end
  return pct
end

-- ------------------------------------------------------------------ the four sheets

-- **The counters that contain the others do not count in the pie**: `kernel.loop` is the whole turn and `queue.wait` and `lua.own` are
-- pieces of it, so adding them all would say the time twice. They are taken out by name, which is what the table of the prompt says (docs/30).
local kNotAFamily = { ['kernel.loop'] = true, ['queue.wait'] = true, ['lua.own'] = true }

-- **The four slices of the old one**: the glass, the storage, Lua and the rest of what has been measured (docs/30, docs/95).
local FAMILIES = {
  { name = 'the glass', match = function(w) return w:sub(1, 6) == 'glass.' end },
  { name = 'storage', match = function(w) return w:sub(1, 6) == 'flash.' or w:sub(1, 3) == 'sd.' end },
  { name = 'lua', match = function(w) return w:sub(1, 4) == 'lua.' end },
  { name = 'the rest', match = function(w) return true end },
}

local function meter_table()
  local out = {}
  local words = sys.stats()
  if type(words) ~= 'table' then return out end
  for _, word in ipairs(words) do
    local calls, us, shortest, longest, last_ms = sys.stats(word)
    if type(calls) == 'number' then
      out[#out + 1] = { word = word, calls = calls, us = us, shortest = shortest, longest = longest, last_ms = last_ms }
    end
  end
  return out
end

-- **The statistics SORTED by what they cost** (the owner: *«the stats in order»*): the old summary sorted its categories by count, and here
-- what a person wants to know first is what takes the time, so the total of each counter from more to less. The ones never
-- called go at the end, which is where they get in the way of nobody.
local function cost_rows()
  local meters = meter_table()
  table.sort(meters, function(a, b)
    if (a.calls == 0) ~= (b.calls == 0) then return b.calls == 0 end
    if a.us ~= b.us then return a.us > b.us end
    return a.word < b.word
  end)
  local out = {}
  for _, m in ipairs(meters) do
    if m.calls == 0 then
      out[#out + 1] = row(m.word, '-', 'never called')
    else
      local subtitle = string.format('%d call(s) ' .. DOT .. ' mean %s', m.calls, human(m.us / m.calls))
      if m.longest ~= nil and m.longest > 0 then
        subtitle = subtitle .. string.format(' ' .. DOT .. ' max %s', human(m.longest))
      end
      out[#out + 1] = row(m.word, human(m.us), subtitle)
    end
  end
  return out
end

-- **The numbers of the pie**: the control paints `color`, `color+4`, `color+8` and `color+12`, so the grid of the legend
-- is painted with the number that belongs to it and the slice and its line are the same tone (docs/30).
local function time_slices()
  local meters = meter_table()
  local sum = { 0, 0, 0, 0 }
  for _, m in ipairs(meters) do
    if not kNotAFamily[m.word] then
      for i, family in ipairs(FAMILIES) do
        if family.match(m.word) then
          sum[i] = sum[i] + m.us
          break
        end
      end
    end
  end
  local total = sum[1] + sum[2] + sum[3] + sum[4]
  return sum, total
end

-- **The map is below and the rows up here already talk about it** (0.200.68): the bands and their total are written with the painter,
-- and a page that says how much memory it maps has to ask the same thing the column draws (docs/45).
local memory_bands, map_total

local function memory_rows()
  local out = {}
  local ok, heap = pcall(sys.heap)
  if not ok or type(heap) ~= 'table' then
    out[#out + 1] = row('memory', '-', 'this build cannot say')
    return out
  end
  -- **The RAM of the board, against what it can give** (0.192.92, the owner: *«Are we sure we are getting the real memory used? according to
  -- (one thinks) the app we have 170kb of 8192Kb (hahahaha)»*): `heap.used` is what the interpreter has asked for and `heap.limit` its ceiling, and
  -- comparing them with the eight megabytes of the PSRAM was a page that told a quiet lie. What rules is the heap of the
  -- board: the total of the house and what is taken in it (docs/75).
  local total = heap.ram_total or 0
  local used = heap.ram_used or 0
  out[#out + 1] = row('ram in use', kb(used), (total > 0) and string.format('of %s', kb(total)) or 'this run has no ceiling',
                      percent_of(used, total))
  -- **And how many of these bytes have a name** (0.192.92): the books write down who asked for each block, and what the heap holds and the
  -- books do not explain is the statics of the binary and the asks the table could not fit. Said apart, because a bar that
  -- mixed them would paint one thing where there are two (docs/30, docs/75).
  local booked = heap.ram_booked or 0
  if booked > used then booked = used end
  out[#out + 1] = row('free heap', kb(heap.ram_free), 'the biggest block is ' .. kb(heap.ram_largest),
                      percent_of(heap.ram_free, total))
  out[#out + 1] = row('written down', kb(booked), string.format('%d block(s) in the books', heap.ram_blocks or 0),
                      percent_of(booked, total))
  if used > booked then
    out[#out + 1] = row('no name', kb(used - booked), 'statics and dropped asks',
                        percent_of(used - booked, total))
  end
  if (heap.books_lost or 0) > 0 then
    out[#out + 1] = row('dropped', tostring(heap.books_lost), 'asks with no row in the books')
  end
  if heap.extra_total ~= nil and heap.extra_total > 0 then
    out[#out + 1] = row('extra memory', kb(heap.extra_free), string.format('of %s usable', kb(heap.extra_total)),
                        percent_of(heap.extra_free, heap.extra_total))
  else
    out[#out + 1] = row('extra memory', 'none', 'this board has no PSRAM')
  end
  -- **The memory the chip has and the CPU cannot address** (0.200.68): the bank behind the switcher is not a heap —there is
  -- no pointer to give for it— but it is memory of this board, and the map of the corner counts it (docs/50, docs/75).
  if (heap.himem_total or 0) > 0 then
    out[#out + 1] = row('behind the banks', kb(heap.himem_free),
                        string.format('of %s, not mapped', kb(heap.himem_total)),
                        percent_of(heap.himem_total - heap.himem_free, heap.himem_total))
  end
  if (heap.himem_window or 0) > 0 then
    out[#out + 1] = row('the window', kb(heap.himem_window), 'the pages the switcher needs')
  end
  if (heap.extra_chip or 0) > (heap.extra_total or 0) then
    out[#out + 1] = row('psram chip', kb(heap.extra_chip), string.format('%s of it mapped', kb(heap.extra_total)))
  end
  -- **And the stacks, which are inside what the RAM has taken** (0.200.68): the map paints them in their own tone, and this row says how
  -- many tasks they are and how much of them has never been touched (docs/50, docs/75).
  if (heap.stack_bytes or 0) > 0 then
    out[#out + 1] = row('stacks', kb(heap.stack_bytes),
                        string.format('%d task(s), %s free', heap.stack_tasks or 0, kb(heap.stack_free)),
                        percent_of(heap.stack_bytes, total))
  end
  -- **And what the column measures** (0.200.68): the whole memory of this board, which is what the map is a map of.
  out[#out + 1] = row('the map', kb(map_total(heap)), 'every byte of this board, in the corner')
  -- **And the interpreter, which is not the board**: the pool of Lua has its own ceiling and it is the one the app should watch for itself, not
  -- the memory of the board (docs/30, docs/75).
  out[#out + 1] = row('lua pool', kb(heap.used), string.format('of %s allowed', kb(heap.limit)),
                      percent_of(heap.used, heap.limit))
  out[#out + 1] = row('lua peak', kb(heap.peak), string.format('of %s allowed', kb(heap.limit)),
                      percent_of(heap.peak, heap.limit))
  return out
end

-- **What this board is and what it is doing now** (26/12/2026, the owner: *«revisa stats i tot el que fa el lunokOS ara,
-- s'ha de plasmar a stats»*): the old Info page said the board, the version, the uptime, the heap, the cell and whether the
-- WiFi was on. What the system has today is much more than that: the processor's speed, the cell's current and the
-- charger's chip, the radio and the keyboard of Bluetooth, the air and the sky when the board carries them, the queue of
-- alarms, the hour's zone, and the capability table —which is what says what this machine is—. Everything is asked with
-- `pcall` and a call this board does not have is a row that is not there, never a page that ends (docs/30, docs/45).
local kAirKinds = { temperature = 'Temperature', humidity = 'Humidity', pressure = 'Pressure' }
local kHasNames = { 'display', 'touch', 'input', 'led', 'sd', 'nvs', 'rtc', 'rtc_wake', 'battery', 'sleep_light',
                    'sleep_deep', 'net_wifi', 'net_http', 'imu', 'env', 'lora', 'gps', 'camera', 'notifications',
                    'launcher' }

local function system_rows()
  local out = {}
  local ok, heap = pcall(sys.heap)
  -- **The name of the board goes below and not in the column of the number**: it is the only value of this page that does not fit on the right at three
  -- steps (`lilygo-t5s3-epaper-pro`), and cut with dots it does not say which board it is (docs/45, docs/92).
  out[#out + 1] = row('Board', sys.emulator and 'emulator' or 'the board', tostring(sys.board or '-'))
  out[#out + 1] = row('Version', tostring(sys.version or '-'), 'lunokOS')
  out[#out + 1] = row('Uptime', human((sys.time_ms() or 0) * 1000), 'since it came up')
  local okc, mhz = pcall(power.cpu)
  if okc and type(mhz) == 'number' and mhz > 0 then
    out[#out + 1] = row('CPU', string.format('%d MHz', mhz), 'the clock the processor is at now')
  end
  if ok and type(heap) == 'table' then
    out[#out + 1] = row('Heap', kb(heap.ram_used), string.format('of %s, %s free', kb(heap.ram_total), kb(heap.ram_free)),
                        percent_of(heap.ram_used, heap.ram_total))
    if heap.extra_total ~= nil and heap.extra_total > 0 then
      out[#out + 1] = row('PSRAM', kb(heap.extra_free), string.format('of %s usable', kb(heap.extra_total)),
                          percent_of(heap.extra_free, heap.extra_total))
    end
  end
  local okb, b = pcall(power.battery)
  if okb and type(b) == 'table' and b.mv ~= nil then
    local bit = string.format('%d%%%s', b.pct or 0, b.charging and (DOT .. ' charging') or '')
    if b.ma ~= nil then bit = bit .. string.format((' ' .. DOT .. ' %d mA'), b.ma) end
    if b.temp_c10 ~= nil and b.temp_c10 ~= 0 then bit = bit .. string.format((' ' .. DOT .. ' %.1f C'), b.temp_c10 / 10) end
    out[#out + 1] = row('Battery', string.format('%d mV', b.mv), bit, b.pct)
  else
    out[#out + 1] = row('Battery', 'unknown', 'this board cannot read its cell')
  end
  -- **And the other side of the cell**: the charger's chip, which only the T5S3 has, says what goes in and from where.
  local okg, ch = pcall(power.charger)
  if okg and type(ch) == 'table' then
    local bits = {}
    if ch.vbus_mv ~= nil then bits[#bits + 1] = string.format('vbus %d mV', ch.vbus_mv) end
    if ch.ichgr_ma ~= nil then bits[#bits + 1] = string.format('%d mA in', ch.ichgr_ma) end
    if ch.vsys_mv ~= nil then bits[#bits + 1] = string.format('vsys %d mV', ch.vsys_mv) end
    if ch.ntc_pct ~= nil then bits[#bits + 1] = string.format('ntc %d%%', ch.ntc_pct) end
    out[#out + 1] = row('Charger', ch.good and 'good' or 'not good',
                        (#bits > 0) and table.concat(bits, ' ' .. DOT .. ' ') or 'the chip says nothing more')
  end
  if caps.net_wifi then
    local okn, st = pcall(net.status)
    out[#out + 1] = row('WiFi', tostring(okn and st or '-'), 'the radio of this build')
  end
  local okbt, avail = pcall(bt.available)
  if okbt and avail then
    local okr, ready = pcall(bt.ready)
    local okx, connected = pcall(bt.connected)
    out[#out + 1] = row('Bluetooth', (okx and connected) and 'connected' or 'idle',
                        (okr and ready) and 'the other end listens' or 'the radio is on')
  end
  -- **What the board measures** (26/12/2026): the aggregator `sensors.list()`, which is every measurement point of this
  -- board whatever chip is behind it —so the page runs on every board and says what there is, instead of demanding a
  -- sensor it may not have (docs/30, docs/40). The electrical ones are the two rows above and are not said twice.
  local oks, list = pcall(sensors.list)
  if oks and type(list) == 'table' then
    for _, one in ipairs(list) do
      if kAirKinds[one.kind] ~= nil then
        local fine, value = pcall(one.read)
        if fine and type(value) == 'number' then
          out[#out + 1] = row(kAirKinds[one.kind], string.format('%.1f %s', value, tostring(one.unit or '')),
                              tostring(one.where or 'this board'))
        end
      end
    end
  end
  local oka, alarms = pcall(alarm.list)
  if oka and type(alarms) == 'table' then
    out[#out + 1] = row('Alarms', tostring(#alarms), 'in the queue of the system')
  end
  local okt, tz = pcall(time.tz)
  if okt and type(tz) == 'number' then
    local sign = (tz < 0) and '-' or '+'
    local rest = math.abs(tz)
    out[#out + 1] = row('Time zone', string.format('UTC%s%d:%02d', sign, rest // 60, rest % 60),
                        'what the clock of the page adds')
  end
  -- **And the capability table, which is the row that says what this machine is** (docs/30, docs/50).
  local have = {}
  for _, name in ipairs(kHasNames) do
    if caps[name] then have[#have + 1] = name end
  end
  out[#out + 1] = row('What it has', tostring(#have), table.concat(have, ' '))
  return out
end

-- **Where things are kept** (26/12/2026): the mounts of this board with what is left in each one and the ring of the log,
-- which is the only thing of this page that lives in RAM and never on the flash. The space of a mount is the one `fs.space`
-- gives —the card is a card of 16 GB and the flash is the partition of the board— and the bar of each row is the part that
-- is taken. **`/session` is not listed**: it is the kernel's bookkeeping and the ground of an app answers `E_INVAL` there
-- (docs/30, docs/70).
local function storage_rows()
  local out = {}
  local okm, mounts = pcall(fs.mounts)
  if okm and type(mounts) == 'table' then
    for _, m in ipairs(mounts) do
      local path = tostring(m.path or '?')
      local oks, sp = pcall(fs.space, path)
      local detail, subtitle, bar = '-', tostring(m.type or '?'), nil
      if oks and type(sp) == 'table' and (sp.total or 0) > 0 then
        detail = kb(sp.free)
        subtitle = string.format('of %s, %s', kb(sp.total), tostring(m.type or '?'))
        bar = percent_of(sp.total - sp.free, sp.total)
      end
      if m.writable == false then subtitle = subtitle .. (' ' .. DOT .. ' read only') end
      out[#out + 1] = row(path, detail, subtitle, bar)
    end
  else
    out[#out + 1] = row('mounts', '-', 'this build cannot say')
  end
  if syslog ~= nil then
    local okb, bytes = pcall(syslog.bytes)
    if okb then out[#out + 1] = row('log ring', kb(bytes or 0), 'in RAM, never on the flash') end
  end
  return out
end

-- **The log of the system, as a text** (26/12/2026): the ring that `syslog.dump()` gives, which is the same the `log`
-- command prints at the prompt. A board whose build has no `syslog` table says so instead of leaving an empty box.
local function log_text()
  if syslog == nil then return '(this build does not give the log to an app)' end
  local ok, text = pcall(syslog.dump)
  if not ok or type(text) ~= 'string' then return '(the log cannot be read)' end
  if text == '' then return '(the log is empty)' end
  return text
end

local function log_words()
  local bytes = 0
  if syslog ~= nil then
    local okb, b = pcall(syslog.bytes)
    if okb and type(b) == 'number' then bytes = b end
  end
  local okw, word = pcall(cfg.loglevel)
  return string.format('%s in the ring, level %s', kb(bytes), tostring(okw and word or '-'))
end

-- ------------------------------------------------------------------ the page

-- **The controls of the view that is on the glass and that is all**: changing tab is giving them back and making new ones, because this
-- system has no hidden control (docs/30: *«There is no `visible` and no hidden control»*). The title, the foot and the strip of
-- tabs are never touched, and the rest goes with `release()` when the tab changes (docs/30, docs/90).
local title, subtitle, tabs
local bars, pie, legend, strip, the_list
local load_caption, load_chart, mem_caption, mem_chart, mem_bar, log_box
local wid, hei = 0, 0
-- the moment the list of this tab spent a swipe on its own page (the swipe of the tab reads it, further down)
local page_turned_ms = nil

local owned = {}
-- **The controls of each row of Memory and of Info** (0.192.67): they are made with the tab and given back with it, so they live with
-- the rest of what is of the view.
local facts = {}
local cost_data = {}
local total_measured = 0
local read_at = 0
-- **What the meters cost since the last look** (26/12/2026): `sys.stats()` gives totals since the boot and a page of
-- totals alone says what the machine has done and not what it is doing now. The look before is kept here —in RAM, of
-- this run of the page— and the difference over the seconds between the two looks is the rate of this moment.
local last_cost, last_cost_ms, cost_rate = nil, nil, nil

local function keep(control)
  if control ~= nil then owned[#owned + 1] = control end
  return control
end

local function give_back_the_view()
  for i = #owned, 1, -1 do
    local one = owned[i]
    if one ~= nil then pcall(function() one:release() end) end
  end
  owned = {}
  facts = {}
  bars, pie, legend, strip, the_list = nil, nil, nil, nil, nil
  load_caption, load_chart, mem_caption, mem_chart, mem_bar, log_box = nil, nil, nil, nil, nil, nil
end

-- ------------------------------------------------------------------ the load and the memory, sampled every ten seconds

-- **The window is the app's and not the control's** (docs/30): `ui.chart` draws the samples it is given, and who decides how many and
-- how often is this page. **A sample every ten seconds and half an hour of window** (0.192.60, the owner: *«That the charts of
-- the Load tab of the Stats app can hold 30 minutes of history back»*): a hundred and eighty-one points, which is what the
-- control already knows how to draw since 0.192.60 (`kMaxChartSamples` is no longer forty-eight) and what fits in a block of four
-- kilobytes. Ten seconds and not five because the window is six times longer and the block is not infinite.
local kSampleMs = 10000
local kSamples = 181
local kWindowMs = 30 * 60 * 1000
-- **And when the window fills, the curve walks** (0.192.50, the owner: *«if the chart fills it goes moving to the right
-- (scroll)»*): here no `span` that does not move is needed because the window is already cut by the history —what comes out is forgotten—,
-- and what is left is always the last half hour for real (docs/30, docs/90).
local kGapSeconds = 4 * kSampleMs // 1000
-- **And the memory of the window lives in a session of its own** (0.192.60, the owner: *«Use session state to save the history between
-- leaving and coming back to the app»*). It is not `state` —that is the shape of the view— but a cache with its own key, which is what this
-- house asks for a cache (docs/30, docs/75): it is found again on coming back to the app, and the kernel saves it to the card when the app
-- ends. Four kilobytes for a hundred and eighty-one lines of `ms pct10 memkb` (some seventeen bytes each) and the header.
--
-- **And the window is a circular log that is never erased** (0.192.92, the owner: *«The lua app Stats restarts the view completely and
-- everything goes back to 0?¿? after a while... does it not use a circular log?»* —it did not use one—). The samples are of the block and that is all: there is
-- no copy in the memory of the page, and the block slides when the window fills or when the clock changes scale. What there
-- was was a write per descriptor with its own count of bytes —the loop of the page and the window of the tick write the
-- same block—, and the saved block was found with the last samples **older than the first ones**: lines written over
-- others, and a curve that filled again from zero. Now the block is read, what is outside the window is cut, the sample is added,
-- and the count of bytes is always the one of the text that is there for real (docs/30, docs/60, docs/75).
--
-- **And the scale of the hours, in the header**: `w` is the hour of the world (`time.now_ms`, when the board knows it) and `u` the uptime of this
-- power-on. Two scales cannot be subtracted —and much less two uptimes of two power-ons—, so a block of a scale that is not the one of now
-- **slides** (its spacing is kept and it ends at the hour of now) instead of being thrown away: the curve that was there goes on being what
-- was measured, and what the board did not measure stays as a hole (docs/30, docs/60).
local kHistoryKey = 'load'
local kHistoryLayout = 'v3'
local kHistoryBytes = 4096

-- **The clock of the world, when there is one**: `time.now_ms()` returns zero while nobody has set the hour (docs/30), and a zero is not
-- an hour: the uptime of this power-on is worth more, which at least says when it was with respect to the start.
local function the_world_ms()
  local ok, ms = pcall(time.now_ms)
  if not ok or type(ms) ~= 'number' or ms <= 0 then return nil end
  return ms
end

local function the_clock()
  return (the_world_ms() ~= nil) and 'w' or 'u'
end

local function the_header()
  return kHistoryLayout .. ' ' .. the_clock()
end

-- **The stamp of a sample**: the hour of the world when there is one and the uptime when not, which is what the header says of this block.
local function the_stamp()
  local world = the_world_ms()
  if world ~= nil then return world end
  return sys.time_ms() or 0
end

-- **And a call of the system every minute** (0.192.60, the owner: *«I would like the Stats app to receive a call every minute, but only if
-- the board is awake»*): while the Load tab is on the glass this app samples itself every ten seconds, so what
-- the tick adds is the sample of the other four tabs —looking at the memory or the pie must not leave a hole in the curve— and
-- the one of the page that has stayed open with nobody looking at it (docs/30, docs/60).
local kTickSeconds = 300

-- **The two series, and their hour**: `times` are the seconds since the first sample of the window, so the chart
-- places them by real time and not by their index (docs/30, docs/90). They are rebuilt from the block every time it is written,
-- which is what makes the two writers of the block unable to diverge (docs/75).
local load_values, load_times = {}, {}
local mem_values, mem_times = {}, {}
local load_word, load_pct10 = '-', 0
local mem_used_kb, mem_total_kb = 0, 0
-- **The bytes and not the kilobytes**: `0.5 KB` is half a kilobyte and `0` is nothing, and the Memory tab says the first —a column
-- that said `0 KB` while the RAM had things inside was a column that had not been painted (docs/30, docs/45).
local mem_used_bytes, mem_total_bytes = 0, 0
local last_sample_ms = nil
local history_block = nil

local function copy_of(list)
  local out = {}
  for i = 1, #list do out[i] = list[i] end
  return out
end

-- **The block of the history, and the guard of always** (0.192.55, docs/30): the session blocks are the first thing the allocator
-- gives back when the memory is short, and every call on one that is gone raises and ends the app. It is asked again here, next
-- to the ask and not on each call.
local function the_history()
  if history_block ~= nil and not history_block:alive() then history_block = nil end
  if history_block == nil then
    local block = sys.session(kHistoryKey, kHistoryBytes)
    if block == nil then return nil end
    history_block = block
  end
  return history_block
end

-- **The text of the block** (docs/75): the block is zeroed bytes after its tail, so the string has to be cut at the first zero
-- or the last line arrives with garbage and cannot be read (the trap that 0.192.56 closed in Paint).
local function the_history_text()
  local block = the_history()
  if block == nil then return nil end
  local text = block:read(0, kHistoryBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  return text
end

-- **One line per sample and that is all**: `ms pct10 memkb`, with a `-` where a measurement is missing, so the file of a session can be
-- read by a person and the app writes it whole when needed (docs/45).
local function the_line(one)
  return string.format('%d %s %s\n', math.floor(one.when),
                       (one.pct ~= nil) and string.format('%d', one.pct) or '-',
                       (one.mem ~= nil) and string.format('%d', one.mem) or '-')
end

-- **The samples of the text, in the order of the file**: the header is no sample —it does not begin with a number— and a broken line
-- is thrown away by itself.
local function the_rows_of(text)
  local rows = {}
  if text == nil then return rows end
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do
    local ms, pct, mem = line:match('^(%d+) (%S+) (%S+)$')
    local when = tonumber(ms)
    if when ~= nil then rows[#rows + 1] = { when = when, pct = tonumber(pct), mem = tonumber(mem) } end
  end
  return rows
end

-- **The whole window, written again**: the header of this moment and the samples that stay, which is what makes the block
-- readable by a person and what leaves it in a single write when the window slides (docs/45, docs/75).
local function write_the_rows(rows)
  local block = the_history()
  if block == nil then return false end
  local out = { the_header() .. '\n' }
  for i = 1, #rows do out[#out + 1] = the_line(rows[i]) end
  block:clear()
  block:write(0, table.concat(out))
  return true
end

local function push_sample(values, times, value, second)
  values[#values + 1] = value
  times[#times + 1] = second
  while #values > kSamples do table.remove(values, 1) end
  while #times > kSamples do table.remove(times, 1) end
end

-- **The window that fits** (0.192.92): the samples keep the spacing with which they were measured and lose what is older than
-- `kWindowMs`; and a set of stamps that cannot be read against the hour of now —another scale, another power-on, a clock that has
-- gone back— **slides** until its last sample is now. A hole bigger than the window is the only case in which there is nothing to
-- keep, because all that was there is outside the window.
local function fit_the_window(rows, stamp_now, other_scale)
  local kept = {}
  local last = (#rows > 0) and rows[#rows].when or stamp_now
  local shift = 0
  if other_scale or last > stamp_now then
    shift = stamp_now - last
  elseif (stamp_now - last) > kWindowMs then
    return kept, shift
  end
  for i = 1, #rows do
    local when = rows[i].when + shift
    if when >= stamp_now - kWindowMs and when <= stamp_now + 1000 then
      kept[#kept + 1] = { when = when, pct = rows[i].pct, mem = rows[i].mem }
    end
  end
  while #kept > kSamples do table.remove(kept, 1) end
  return kept, shift
end

-- **The two series, made again from the block**: what is painted is what is written and not a second copy that somebody has to keep
-- in agreement with the first (docs/30, docs/75).
local function rebuild_the_series()
  local rows = the_rows_of(the_history_text())
  load_values, load_times, mem_values, mem_times = {}, {}, {}, {}
  local base = (#rows > 0) and rows[1].when or nil
  for i = 1, #rows do
    local second = math.max(0, math.floor((rows[i].when - base) / 1000))
    if rows[i].pct ~= nil then
      push_sample(load_values, load_times, rows[i].pct, second)
      load_pct10 = rows[i].pct
    end
    if rows[i].mem ~= nil then
      push_sample(mem_values, mem_times, rows[i].mem, second)
      mem_used_kb = rows[i].mem
    end
  end
end

-- **The history that was there, on entering the app** (0.192.60, the owner: *«Use session state to save the history between leaving and
-- coming back to the app»*): the block is read, what is older than the window is dropped, and what is left is written again with the
-- header of this moment. **And a block of a scale that is not the one of now is not thrown away: it slides** (0.192.92) —a board that
-- receives the hour of the GPS with the page open lost the whole window, which is the «everything goes back to 0» that was seen— (docs/30, docs/60,
-- docs/75).
-- **A jump is said** (0.192.92): a window that moves by itself is not what was measured, and the log is the only way to know from
-- outside why the curve has changed place (docs/30).
local function note_the_slide(shift, why)
  if shift == 0 then return end
  console.print(string.format('[stats] the window slides %d s: %s', math.floor(shift / 1000), why))
end

local function load_the_history()
  local text = the_history_text()
  if text == nil then return false end
  local header = text:match('^([^\n]*)') or ''
  local elsewhere = header ~= the_header()
  local rows, shift = fit_the_window(the_rows_of(text), the_stamp(), elsewhere)
  note_the_slide(shift, elsewhere and string.format('the block said %s', (header ~= '') and header or 'nothing')
                                 or 'the clock went back')
  write_the_rows(rows)
  rebuild_the_series()
  last_sample_ms = nil
  return #rows > 0
end

-- **The two questions of a sample.** The load is `power.load()` —the piece of the window the kernel has spent working and not
-- waiting, in tenths of a point; the window is the one there is since the last sample, so ten seconds when the tab is on the
-- glass— and the memory is the **heap of the board**, in KB: what the RAM has taken, which is the total of the house minus what is left.
-- Both can be missing (a board that does not measure the load, a short memory) and then nothing is written down: a bar of zero is not
-- a measurement (docs/30).
--
-- **And the hole is seen, it is not thrown away** (0.192.60): before, a sample that arrived ten minutes after the last one erased the
-- whole window and the curve began from zero —an app that opens and closes every ten minutes never had more than one point—. Now
-- the sample is written where it belongs and what is in between is what the chart draws as a hole (`gap`), which is what happened:
-- the board did not measure it (docs/30, docs/90).
local function take_a_sample()
  -- **The clock of the samples is the world's and the one of the tick is the power-on's** (0.192.68): `now` is the monotone one —the one that measures how
  -- far apart two samples are— and `stamp` is the one written in the block, which has to fly over a restart (docs/30, docs/60).
  local now = sys.time_ms() or 0
  -- **A sample that arrives before its time is not written down**: the loop of this page (each ten seconds while the tab is on the glass)
  -- and the tick of the system (each minute) can call here in the same turn, and two samples in the same second would be a double point
  -- on the curve and one more line in the block for nothing (docs/30).
  if last_sample_ms ~= nil and now - last_sample_ms < kSampleMs // 2 then return false end
  local pct10, mem_kb = nil, nil
  local ok, pct, word = pcall(power.load)
  if ok and type(pct) == 'number' then
    pct10 = math.floor(pct)
    load_word = (type(word) == 'string') and word or '-'
  end
  local okm, heap = pcall(sys.heap)
  -- **The RAM the board has taken, and not the ceiling of the interpreter** (0.192.92, the owner: *«according to (one thinks) the app we have 170kb of
  -- 8192Kb (hahahaha)»*): `heap.used` is what Lua has asked for and `heap.limit` its ceiling of eight megabytes, so the
  -- chart said «memory» and showed another thing. What it has to say is the real heap: the taken against the total of the house (docs/75).
  if okm and type(heap) == 'table' and type(heap.ram_used) == 'number' then
    mem_used_bytes = heap.ram_used
    mem_total_bytes = heap.ram_total or 0
    if mem_total_bytes < mem_used_bytes then mem_total_bytes = mem_used_bytes end
    mem_kb = math.floor(mem_used_bytes / 1024)
    mem_total_kb = math.floor(mem_total_bytes / 1024)
    if mem_total_kb < mem_kb then mem_total_kb = mem_kb end
  end
  if pct10 == nil and mem_kb == nil then return false end
  -- **The window of the block, and the new sample at the end**: what is written rules, and the write is of one line when the window has
  -- not moved (docs/75).
  local block = the_history()
  if block == nil then return false end
  local stamp = the_stamp()
  local text = the_history_text() or ''
  local header = text:match('^([^\n]*)') or ''
  local rows = the_rows_of(text)
  local elsewhere = header ~= the_header()
  local kept, shift = fit_the_window(rows, stamp, elsewhere)
  note_the_slide(shift, elsewhere and 'the clock has another scale now' or 'the clock went back')
  kept[#kept + 1] = { when = stamp, pct = pct10, mem = mem_kb }
  while #kept > kSamples do table.remove(kept, 1) end
  local line = the_line(kept[#kept])
  if shift == 0 and header == the_header() and #kept == #rows + 1 and #text + #line <= kHistoryBytes then
    block:write(#text, line)
  else
    write_the_rows(kept)
  end
  last_sample_ms = now
  rebuild_the_series()
  return true
end

-- **The text of the axis is the app's** (docs/30): the window is mine and I know how long it has lasted, so the head on the left says the
-- seconds or the minutes that are being seen and the one on the right says that the last sample is right now.
-- **The clock is asked for by the app and given by the system** (0.192.60): `tick.every` puts an entry in the queue of the system that **does not arm
-- the wake of the board** —an app must not sound the clock chip for a sample—, and by default **it does not open a window**: if
-- the page is not in front, the call is lost and that is all (the owner: *«But only if the app asks to be shown first. By default it does not open
-- a window.»*). It is asked on open and taken out on close, which is what leaves the queue without the clock of an app that is no longer there
-- (docs/30, docs/60).
local tick_id = nil

local function arm_the_tick()
  local ok, id = pcall(tick.every, kTickSeconds, 'sample')
  if ok and type(id) == 'number' then tick_id = id end
end

local function axis_left_of(times)
  -- **The head on the left is what is seen and not a constant** (0.192.50, 0.192.60): with the window cut by the history, what is
  -- on the left is the oldest sample the block still has, so the text says the truth of each moment —`-12 s` when the
  -- page has just opened, `-30 min` when the window is already full— and not a promise (docs/30).
  local span = (#times > 0) and (times[#times] - times[1]) or 0
  if span >= 120 then return string.format('-%d min', span // 60) end
  return string.format('-%d s', span)
end

local function tenths(pct10)
  return string.format('%d.%d %%', pct10 // 10, pct10 % 10)
end

-- **The two charts, with the number of now above each one**: the band of the chart says the scale of the window and what
-- has been measured a moment ago is in the legend, because a line that goes up does not say whether it goes up from 3 or from 60 (docs/30, docs/45).
local function show_the_samples()
  if load_chart ~= nil then
    load_chart.values = copy_of(load_values)
    load_chart.times = copy_of(load_times)
    load_chart.min = 0
    load_chart.max = 1000
    load_chart.span = 0
    -- **The hole, in the units of the axis** (0.192.50): `gap` counts the same as `times`, which here are seconds; four
    -- lost samples are a hole and the line is cut there (docs/30).
    load_chart.gap = kGapSeconds
    load_chart.left = axis_left_of(load_times)
    load_chart.right = (#load_times > 0) and 'now' or ''
  end
  if load_caption ~= nil then
    load_caption.text = string.format('the load: %s, %s', load_word, tenths(load_pct10))
  end
  if mem_chart ~= nil then
    mem_chart.values = copy_of(mem_values)
    mem_chart.times = copy_of(mem_times)
    mem_chart.min = 0
    -- **The scale of the chart is what the RAM has, and not the ceiling of the interpreter** (0.192.92): the curve of the memory is read
    -- against the whole house, so a rise of ten kilobytes is seen as what it is (docs/75).
    mem_chart.max = (mem_total_kb > 0) and mem_total_kb or 1024
    mem_chart.span = 0
    mem_chart.gap = kGapSeconds
    mem_chart.left = axis_left_of(mem_times)
    mem_chart.right = (#mem_times > 0) and 'now' or ''
  end
  if mem_caption ~= nil then
    mem_caption.text = string.format('in use: %s of %s', kb(mem_used_bytes), kb(mem_total_bytes))
  end
  if mem_bar ~= nil then mem_bar:invalidate() end
end

-- ------------------------------------------------------------------ the map of the memory

-- **The vertical map of the RAM** (0.192.92, and a real map since 0.200.68): a column in the corner of the page that is
-- **all the memory this board has**, with a pixel worth the same bytes all over the drawing. Thus the map of one board and
-- the one of another can be read side by side, and the memory that one has and the other does not —the bank behind the switcher, the bytes
-- of the chip the CPU does not address— is **one more band** and not a hole inside the count (docs/30, docs/45, docs/75).
--
-- **From the bottom to the top**: the RAM of the house, the PSRAM the CPU addresses and the bank behind the switcher. **Inside each
-- band**: black what a book has written, dark the stacks of the tasks, grey what is taken and nobody has written, paper what
-- can still be given, and **hatched** the hole the bank switcher needs and that belongs to nobody (docs/30, docs/75).
local kMemBarW = 46
local kMemBarLabel = 20   -- the word above the column, at two steps

local kMapNamed = 0       -- a block a book has a name for
local kMapStack = 4       -- the stacks of the tasks, which are inside what is taken
local kMapUsed = 9        -- taken and written down by nobody
local kMapHole = 7        -- memory of the chip that nobody can have
local kMapEdge = 12       -- where one memory ends and the next one begins

-- **The bands of the map, from the bottom to the top** (0.200.68): each one says what it holds and how much of it is taken, and the sum of the
-- totals is the whole memory of the board — which is why two boards do not draw the same column, and why the map of a board
-- without a bank switcher is shorter and not emptier (docs/75).
function memory_bands(heap)
  local bands = {}
  local ram_total = heap.ram_total or 0
  if ram_total > 0 then
    local used = heap.ram_used or 0
    if used > ram_total then used = ram_total end
    local named = heap.ram_booked or 0
    if named > used then named = used end
    local stacks = heap.stack_bytes or 0
    if stacks > used - named then stacks = used - named end
    bands[#bands + 1] = { total = ram_total, used = used, named = named, stacks = stacks, hole = 0 }
  end
  local extra = heap.extra_total or 0
  if extra > 0 then
    local free = heap.extra_free or 0
    local used = (extra > free) and (extra - free) or 0
    local named = heap.extra_booked or 0
    if named > used then named = used end
    -- **The window of the switcher is at the very top of what the CPU sees** (0.200.68): the eight pages of 32 KB the bank
    -- needs to map into are inside these four megabytes and belong to nobody (docs/50, docs/75).
    local hole = heap.himem_window or 0
    if hole > extra then hole = extra end
    bands[#bands + 1] = { total = extra, used = used, named = named, stacks = 0, hole = hole }
  end
  local himem = heap.himem_total or 0
  if himem > 0 then
    local free = heap.himem_free or 0
    bands[#bands + 1] = { total = himem, used = (himem > free) and (himem - free) or 0, named = 0,
                          stacks = 0, hole = 0 }
  end
  return bands
end

-- **The total of the map** (0.200.68): what the column is measured against, which is the memory of *this* board.
function map_total(heap)
  local all = 0
  for _, band in ipairs(memory_bands(heap)) do all = all + band.total end
  return all
end

local function paint_the_memory_bar(canvas)
  local box = canvas:caps()
  canvas:clear(15)
  local top = kMemBarLabel
  if box.width < 10 or box.height < top + 20 then return end
  canvas:text(0, 0, 'RAM', 2, 0)
  local ok, heap = pcall(sys.heap)
  if not ok or type(heap) ~= 'table' then
    canvas:text(0, top, 'no heap', 2, 4)
    return
  end
  local bands = memory_bands(heap)
  local all = map_total(heap)
  if all <= 0 then
    canvas:text(0, top, 'no heap', 2, 4)
    return
  end
  local column_h = box.height - top
  canvas:frame(0, top, box.width, column_h, 0)
  local inner_w = box.width - 2
  local inner_h = column_h - 2
  -- **One rule for the whole drawing**: the same pixel is the same number of bytes in every band, so a band twice as tall is
  -- twice as much memory (docs/45).
  local function rows_until(bytes)
    local rows = math.floor(bytes * inner_h / all + 0.5)
    if rows < 0 then rows = 0 end
    if rows > inner_h then rows = inner_h end
    return rows
  end
  local bottom = top + column_h - 1
  local placed = 0
  for _, band in ipairs(bands) do
    local under = rows_until(placed)
    placed = placed + band.total
    local rows = rows_until(placed) - under
    if rows > 0 then
      local function of(bytes)
        local r = math.floor(bytes * rows / band.total + 0.5)
        if r < 0 then r = 0 end
        if r > rows then r = rows end
        -- **A byte taken is a row** (0.192.92): rounding to zero what is taken makes an empty band that says the opposite of the
        -- number of the row beside it (docs/30).
        if r == 0 and bytes > 0 then r = 1 end
        return r
      end
      local named = of(band.named)
      local stacks = of(band.stacks)
      local used = of(band.used)
      local hole = of(band.hole)
      local base = bottom - under
      -- **What is taken, from the bottom to the top**: what has a name, the stacks and the rest; and above, the paper (docs/75).
      if named > 0 then canvas:rect(1, base - named + 1, inner_w, named, kMapNamed) end
      if stacks > 0 then canvas:rect(1, base - named - stacks + 1, inner_w, stacks, kMapStack) end
      local unnamed = used - named - stacks
      if unnamed > 0 then canvas:rect(1, base - used + 1, inner_w, unnamed, kMapUsed) end
      -- **And the hole, hatched and not painted**: paper and ink alternating say «this belongs to nobody» at a glance (docs/30).
      if hole > 0 then
        local hole_top = base - rows + 1
        for row = 0, hole - 1 do
          for column = 0, inner_w - 1, 2 do
            canvas:rect(1 + column, hole_top + row, 1, 1, kMapHole)
          end
        end
      end
      -- **Where one memory ends and the next one begins** (0.200.68): paper touching paper is a column that does not say that the PSRAM
      -- ends in the middle of the drawing, so the border is marked with a line of the tone of the grid. It is the only row of the map
      -- that is not memory, and it is what turns a rectangle into a map of three bands (docs/30, docs/45).
      if under + rows < inner_h then
        canvas:rect(1, base - rows + 1, inner_w, 1, kMapEdge)
      end
    end
  end
end

-- ------------------------------------------------------------------ the drawing of the bars

local kBarPitch = 42     -- the pitch of a row: the name, the bar and the number
local kBarThick = 16     -- the thickness of the bar, the one of the old one
local kBarScale = 3      -- the pitch of the text of the chart
local kNumberW = 150     -- the column of the number, on the right (a `3 min 07 s` at three steps fits)

local function fit(text, width, scale)
  if ui.text_width(text, scale) <= width then return text end
  local cut = text
  while #cut > 1 and ui.text_width(cut .. '...', scale) > width do cut = cut:sub(1, #cut - 1) end
  return cut .. '...'
end

-- **The dark bars of the old one** (the author of PaperOS: *«the progress bars of the LOG app are too pale, make them
-- darker»*, `OLD/PaperOS/src/apps/log_app.cpp`): the answer to «what takes the time» has to be seen at a glance, and with
-- the pale grey of the theme the one that comes out most and the one that comes out least look the same. Each row is a counter —the name, a bar against
-- the one that costs most and the total on the right— and **the counters go sorted by what they cost** (the owner: *«the stats in order»*).
--
-- **And this page does not repaint itself** (docs/45, docs/85): the panel is ink and every pass leaves the ghost of the one
-- that was —the emulator says the same, `emu_ink.cpp`—, so what is read is what was there when the tab was
-- opened, and to have it anew one goes back. The original did the same with its `Refresh` button.
local function paint_the_bars(canvas)
  local box = canvas:caps()
  local lh = ui.line_height(kBarScale)
  local gap = 8
  local name_w = math.floor(box.width * 42 / 100)
  local bar_w = box.width - name_w - kNumberW - 2 * gap
  if bar_w < 40 then bar_w = 40 end

  canvas:clear(15)
  local caption = string.format('%d meters, %s measured', #cost_data, human(total_measured))
  if cost_rate ~= nil then caption = caption .. string.format((' ' .. DOT .. ' %s/s since the last look'), human(cost_rate)) end
  canvas:text(0, 0, caption, kBarScale, 4)

  local peak = 0
  for _, m in ipairs(cost_data) do
    if m.us > peak then peak = m.us end
  end

  local top = lh + 10
  local rows = math.floor((box.height - top - lh) / kBarPitch)
  local drawn = 0
  for i = 1, rows do
    local m = cost_data[i]
    if m == nil then break end
    local y = top + (i - 1) * kBarPitch
    local bar_y = y + (kBarPitch - kBarThick) // 2
    local ty = y + (kBarPitch - lh) // 2
    canvas:text(0, ty, fit(m.word, name_w, kBarScale), kBarScale, 0)
    canvas:rect(name_w + gap, bar_y, bar_w, kBarThick, 8)
    if peak > 0 and m.us > 0 then
      local share = math.floor(bar_w * m.us / peak)
      if share < 3 then share = 3 end
      canvas:rect(name_w + gap, bar_y, share, kBarThick, 0)
    end
    local total = human(m.us)
    canvas:text(box.width - ui.text_width(total, kBarScale), ty, total, kBarScale, 0)
    drawn = drawn + 1
  end

  if drawn < #cost_data then
    local rest = string.format('... and %d more: /stats', #cost_data - drawn)
    canvas:text(0, box.height - lh, rest, kBarScale, 4)
  end
end

-- **The counters, read once and sorted by what they cost**: what has never been called is not an empty bar, it is a
-- row that is not there (the `/stats` of the prompt says them all, with the zeros).
local function count_the_cost()
  local meters = meter_table()
  local out = {}
  local total = 0
  for _, m in ipairs(meters) do
    if m.calls > 0 then
      out[#out + 1] = m
      total = total + m.us
    end
  end
  table.sort(out, function(a, b)
    if a.us ~= b.us then return a.us > b.us end
    return a.word < b.word
  end)
  cost_data = out
  total_measured = total
  local now = sys.time_ms() or 0
  cost_rate = nil
  if last_cost ~= nil and last_cost_ms ~= nil and now > last_cost_ms then
    local delta = 0
    for _, m in ipairs(out) do
      local was = last_cost[m.word] or 0
      if m.us > was then delta = delta + (m.us - was) end
    end
    cost_rate = math.floor(delta * 1000 / (now - last_cost_ms))
  end
  last_cost = {}
  for _, m in ipairs(meters) do last_cost[m.word] = m.us end
  last_cost_ms = now
  read_at = now
end

-- **The pie stretched into a strip** (0.192.36): the four tones in the order of the legend, one next to the other, which is the
-- same shape the original's `timeChart_` drew under its pie — a pie is read slowly, a strip is read at a glance, and the two
-- say the same number or one of them is wrong (docs/30, docs/45).
local kStripBar = 26

local function paint_the_strip(canvas)
  local box = canvas:caps()
  local sum, total = time_slices()
  canvas:clear(15)
  if total > 0 then
    local x = 0
    for i = 1, #FAMILIES do
      local w = (i == #FAMILIES) and (box.width - x) or math.floor(box.width * sum[i] / total)
      if w > 0 then canvas:rect(x, 0, w, kStripBar, math.min(15, (i - 1) * 4)) end
      x = x + w
    end
  end
  canvas:frame(0, 0, box.width, kStripBar, 0)
  canvas:text(0, kStripBar + 8, 'the same shares, the glass first', 3, 4)
end

-- ------------------------------------------------------------------ the layout

-- **The layout is the one of the old one**: the title, the strip of views and the drawing; the pie on the left with the legend to
-- its right when the glass is wider than tall, and the pie above with the legend below when it is the Paper —540 × 960—
-- (docs/30, docs/92).
local function geometry()
  local g = { wide = wid > hei, width = wid - 2 * MARGIN }
  g.top = MARGIN + TITLE_H + SUB_H + GAP + TABS_H + GAP
  g.room = hei - g.top - MARGIN
  g.pie = math.min(PIE_SIDE, math.floor(g.room * 6 / 10))
  -- **The Load tab: two charts and two captions** (0.192.48). Each chart takes the same piece of what is left, which is
  -- what makes the load and the memory comparable at a glance, and the caption above is the one that says the number of now
  -- because a line that goes up does not say whether it goes up from three or from sixty (docs/30, docs/45).
  g.caption = SUB_H
  g.chart = math.max(96, (g.room - 2 * g.caption - 2 * GAP) // 2)
  return g
end

local function layout()
  local g = geometry()
  local y = MARGIN
  if title ~= nil then
    title:resize(g.width, TITLE_H)
    title:place(MARGIN, y)
  end
  y = y + TITLE_H
  if subtitle ~= nil then
    subtitle:resize(g.width, SUB_H)
    subtitle:place(MARGIN, y)
  end
  y = y + SUB_H + GAP
  if tabs ~= nil then
    tabs:resize(g.width, TABS_H)
    tabs:place(MARGIN, y)
  end
  if bars ~= nil then bars:place(MARGIN, g.top) end
  if load_chart ~= nil then
    local body = g.width - kMemBarW - GAP
    load_caption:resize(body, g.caption)
    load_caption:place(MARGIN, g.top)
    load_chart:place(MARGIN, g.top + g.caption)
    local below = g.top + g.caption + g.chart + GAP
    mem_caption:resize(body, g.caption)
    mem_caption:place(MARGIN, below)
    mem_chart:place(MARGIN, below + g.caption)
  end
  if the_list ~= nil then
    local body = (mem_bar ~= nil) and (g.width - kMemBarW - GAP) or g.width
    the_list:resize(body, g.room)
    the_list:place(MARGIN, g.top)
  end
  -- **The column, in the corner at the top right of the body** (0.192.92): it starts where the body does and it ends at the bottom of
  -- the page, so its height is what the tab has to draw with and every pixel is the same number of bytes on both
  -- tabs (docs/30, docs/45).
  if mem_bar ~= nil then
    -- **A column is not resized**: it is born with its pixels and another size is giving it back and making another one, which is what
    -- changing tab does (docs/30, docs/90).
    mem_bar:place(MARGIN + g.width - kMemBarW, g.top)
  end
  if log_box ~= nil then log_box:place(MARGIN, g.top) end
  if pie ~= nil then
    -- **The pie on the left with the legend on the right when the glass is wide** and the pie above with the legend
    -- below when it is the Paper (docs/30, docs/92): the same two shapes the original reflowed between.
    local px = g.wide and MARGIN or ((g.width - g.pie) // 2 + MARGIN)
    pie:place(px, g.top)
    local legend_y = g.top
    if legend ~= nil then
      local legend_x = g.wide and (px + g.pie + 2 * MARGIN) or MARGIN
      legend_y = g.wide and g.top or (g.top + g.pie + GAP)
      legend:place(legend_x, legend_y)
      if strip ~= nil then strip:place(legend_x, legend_y + legend:caps().height + GAP) end
    end
  end
end

-- ------------------------------------------------------------------ the four sheets

-- **The legend is a drawing and not four text controls** (docs/30, docs/45): each row is the square of its slice's tone, the
-- family's name, a dark bar with its share and the time and the percentage on the right, which is what the old one put
-- beside the pie. Thus the name, the bar and the number are aligned by construction and not by three widths that have to
-- coincide.
local kLegendPitch = 58

local function paint_the_legend(canvas)
  local box = canvas:caps()
  local scale = 3
  local lh = ui.line_height(scale)
  local sum, total = time_slices()
  local peak = 0
  for i = 1, #FAMILIES do
    if sum[i] > peak then peak = sum[i] end
  end
  canvas:clear(15)
  local gap = 10
  local name_w = math.floor(box.width * 30 / 100)
  local number_w = 200
  local bar_x = 26 + name_w + gap
  local bar_w = box.width - bar_x - number_w
  if bar_w < 40 then bar_w = 40 end
  for i, family in ipairs(FAMILIES) do
    local top = (i - 1) * kLegendPitch
    local ty = top + (kLegendPitch - lh) // 2
    local bar_y = top + (kLegendPitch - kBarThick) // 2
    -- **The tone of the slice**: `color`, `+4`, `+8` and `+12`, which is exactly what the pie walks, so the
    -- grid of the legend and its piece of the circle cannot disagree (docs/30, docs/90).
    canvas:rect(0, bar_y, 16, 16, math.min(15, (i - 1) * 4))
    canvas:frame(0, bar_y, 16, 16, 0)
    canvas:text(26, ty, family.name, scale, 0)
    canvas:rect(bar_x, bar_y, bar_w, kBarThick, 8)
    if peak > 0 and sum[i] > 0 then
      local share = math.floor(bar_w * sum[i] / peak)
      if share < 3 then share = 3 end
      canvas:rect(bar_x, bar_y, share, kBarThick, 0)
    end
    local share_of_total = (total > 0) and (sum[i] * 100 / total) or 0
    local words = string.format('%s ' .. DOT .. ' %d%%', human(sum[i]), math.floor(share_of_total + 0.5))
    canvas:text(box.width - ui.text_width(words, scale), ty, words, scale, 0)
  end
  -- **The total and what is not there**: `kernel.loop` is the whole turn and `queue.wait` and `lua.own` are pieces of it, so
  -- adding them all would say the time twice; the foot says so, because a wheel that does not agree with the list is a wheel that
  -- lies (docs/30, docs/95).
  local foot = string.format('%s, without the turn itself', human(total))
  canvas:text(0, box.height - lh, foot, scale, 4)
end

-- **A row of Memory or of Info is a control of the app, and that is why a bar fits in it** (0.192.67): `ui.list` with `items` draws
-- the title, the number and the caption below, and nothing more; with **entries** (`ui.list_entry`) the row is mine and I put in it what has to
-- go: two captions at three steps and the **bar of the system** (`ui.progress`) when the row has a total to compare itself with.
-- `facts` keeps the controls of each row to fill them again without making them again (docs/30, docs/90).
local kFactBar = 16

-- **The height of a row is counted with the letter that is in it** (0.192.67): three bands —the title and the number, the caption below and the
-- bar— and the pitch of the letter is given by the system, not by this page. Taking it for granted left the bar under the edge of the row,
-- where the drawing cuts it (docs/30, docs/90).
local function fact_row_height()
  return 4 + 2 * ui.line_height(3) + 4 + kFactBar + 2
end

local function a_label(width, height, text, color, align)
  local label = ui.label(width, height)
  if label == nil then return nil end
  label.text = text
  label.scale = 3
  label.align = align or 'left'
  label.color = color or 0
  label.background = 15
  return label
end

local function fill_a_fact(one, controls)
  if controls.title ~= nil then controls.title.text = one.title end
  if controls.value ~= nil then controls.value.text = one.detail end
  if controls.subtitle ~= nil then controls.subtitle.text = one.subtitle or '' end
  if controls.bar ~= nil and one.bar ~= nil then controls.bar.value = one.bar end
end

-- **The rows of a tab, made once**: the number of rows does not change while the tab is on the glass, so the
-- controls are made on entering and what is refreshed is their content (docs/30, docs/75).
local function facts_of_the_tab()
  if shape.tab == kMemoryTab then return memory_rows() end
  -- **The mounts go at the end of the page of the machine** (26/12/2026): they were a tab of their own and the strip of
  -- seven did not fit the glass —the words of the tabs came cut—, so what is kept is the page that says what this board
  -- is and what it holds (docs/30, docs/90).
  local out = system_rows()
  for _, one in ipairs(storage_rows()) do out[#out + 1] = one end
  return out
end

local function build_the_facts(width, row_height)
  facts = {}
  local list_of = facts_of_the_tab()
  local lh = ui.line_height(3)
  for _, one in ipairs(list_of) do
    local entry = ui.list_entry(width, row_height)
    if entry ~= nil then
      entry.background = 15
      entry.separator = true
      local controls = {}
      local value_w = ui.text_width(one.detail, 3) + 10
      if value_w < 150 then value_w = 150 end
      if value_w > math.floor(width * 46 / 100) then value_w = math.floor(width * 46 / 100) end
      controls.title = a_label(width - value_w - 30, lh + 4, one.title, 0, 'left')
      if controls.title ~= nil then
        controls.title:place(12, 4)
        entry:add(controls.title)
      end
      controls.value = a_label(value_w, lh + 4, one.detail, 0, 'right')
      if controls.value ~= nil then
        controls.value:place(width - value_w - 12, 4)
        entry:add(controls.value)
      end
      controls.subtitle = a_label(width - 24, lh + 4, one.subtitle or '', 4, 'left')
      if controls.subtitle ~= nil then
        controls.subtitle:place(12, 4 + lh + 2)
        entry:add(controls.subtitle)
      end
      -- **The bar below, wide and of the system** (the owner: *«can we not nest it?»*): `track` is the track and `fill` the piece made, both
      -- two tones of the paper of this house, and **it is only in the row that has a total to compare itself with** —an empty bar would say
      -- a zero that is not true— (docs/30, docs/90).
      if one.bar ~= nil then
        local bar = ui.progress(width - 24, kFactBar)
        if bar ~= nil then
          bar.value = one.bar
          bar.background = 15
          bar.track = 8
          bar.fill = 0
          bar.border = 4
          bar:place(12, 4 + 2 * lh + 4)
          entry:add(bar)
          controls.bar = bar
        end
      end
      facts[#facts + 1] = controls
      the_list:add(entry)
    end
  end
end

-- **And what changes is the number, not the row**: `refresh` asks for the rows again and pours them into the controls that are already there.
local function refresh_the_facts()
  if the_list == nil or #facts == 0 then return end
  local list_of = facts_of_the_tab()
  for i, one in ipairs(list_of) do
    local controls = facts[i]
    if controls ~= nil then fill_a_fact(one, controls) end
  end
end

local function refresh()
  if the_list ~= nil then
    refresh_the_facts()
    the_list.page = shape.page
    shape.page = the_list.page
    save_state()
  end
  -- **The Load tab is shown always that it opens and then every ten seconds** (0.192.48): the first sample is taken here, so
  -- a tab that has just opened does not show an empty chart waiting for the clock.
  if load_chart ~= nil then
    take_a_sample()
    show_the_samples()
  end
  if pie ~= nil then
    -- **The pie receives what is seen and not what is measured**: the bridge cuts each slice at 65535, and the microseconds of a
    -- while of work pass a million, so the proportion has to travel small —tenths of a point— and say the same
    -- as the legend (docs/30, docs/90).
    local sum, total = time_slices()
    local scaled = { 0, 0, 0, 0 }
    for i = 1, #FAMILIES do
      scaled[i] = (total > 0) and math.floor(sum[i] * 1000 / total + 0.5) or 0
    end
    pie.slices = scaled
  end
  -- **The column of the memory does not live of any tab** (0.200.61): the bar asks the heap of this moment every time it is
  -- drawn, and what was drawn was the one from before —the column of a page the person left, or the one of some data
  -- that have changed while the app was not there—. Its `invalidate()` was inside `show_the_samples`, so **only the
  -- Load tab asked for it**: the one of Memory kept the drawing the column had, and a page that comes back from a
  -- state repaints itself whole and the column did not know (docs/30, docs/90).
  if mem_bar ~= nil then mem_bar:invalidate() end
end

local function set_the_body(wide)
  if title ~= nil then title.scale = wide and 5 or 4 end
  -- **The strip of tabs is not touched** (the owner: *«In the whole Stats app, except the tabs»*).
  if tabs ~= nil then tabs.scale = wide and 3 or 2 end
  if the_list ~= nil then
    the_list.row_height = fact_row_height()
    the_list.scale = 3
    -- **The value on the right is the number that is looked for**: eight is a grey that is not read on this paper, and what has to
    -- be said is said in ink (docs/30, docs/92).
    the_list.text = 0
    the_list.dim = 4
  end
  if subtitle ~= nil then
    subtitle.scale = 3
    subtitle.align = 'left'
    subtitle.color = 4
  end
end

local function build_the_view()
  local g = geometry()
  if shape.tab == kCostTab then
    count_the_cost()
    bars = keep(ui.canvas(g.width, g.room))
    if bars ~= nil then
      bars.on_draw = function(self) paint_the_bars(self) end
      bars:place(MARGIN, g.top)
    end
    if subtitle ~= nil then
      subtitle.text = string.format('read %s after the boot', human(read_at * 1000))
    end
  elseif shape.tab == kTimeTab then
    pie = keep(ui.pie(g.pie, g.pie))
    if pie ~= nil then
      pie.color = 0
      pie.slices = { 0, 0, 0, 0 }
    end
    legend = keep(ui.canvas(g.width, #FAMILIES * kLegendPitch + ui.line_height(3) + 8))
    if legend ~= nil then
      legend.on_draw = function(self) paint_the_legend(self) end
    end
    strip = keep(ui.canvas(g.width, kStripBar + ui.line_height(3) + 8))
    if strip ~= nil then
      strip.on_draw = function(self) paint_the_strip(self) end
    end
    if subtitle ~= nil then subtitle.text = 'where the time went' end
  elseif shape.tab == kLoadTab then
    -- **The two charts of the new tab** (0.192.48): the load above and the memory below, with its number above
    -- each one. The `decimals = 1` of the load is what makes half a tenth of a point visible (`3.4 %`) in a chart of a
    -- hundred lines; the memory goes in whole KB because a byte is not a thing a person reads (docs/30, docs/90).
    -- **And the column of the memory on the right** (0.192.92): the two charts give up the width of the column, because the bar is what
    -- is read at a glance and what the charts say is the same number with more detail (docs/45).
    local body = g.width - kMemBarW - GAP
    load_caption = keep(ui.label(body, g.caption))
    if load_caption ~= nil then
      load_caption.scale = 3
      load_caption.align = 'left'
      load_caption.color = 0
      load_caption.text = 'the load: -'
    end
    load_chart = keep(ui.chart(body, g.chart))
    if load_chart ~= nil then
      load_chart.suffix = '%'
      load_chart.decimals = 1
      load_chart.min = 0
      load_chart.max = 1000
      load_chart.scale = g.wide and 4 or 3
      load_chart.color = 0
    end
    mem_caption = keep(ui.label(body, g.caption))
    if mem_caption ~= nil then
      mem_caption.scale = 3
      mem_caption.align = 'left'
      mem_caption.color = 0
      mem_caption.text = 'in use: -'
    end
    mem_chart = keep(ui.chart(body, g.chart))
    if mem_chart ~= nil then
      mem_chart.suffix = ' KB'
      mem_chart.decimals = 0
      mem_chart.min = 0
      mem_chart.max = 1024
      mem_chart.scale = g.wide and 4 or 3
      mem_chart.color = 0
    end
    mem_bar = keep(ui.canvas(kMemBarW, g.room))
    if mem_bar ~= nil then mem_bar.on_draw = function(self) paint_the_memory_bar(self) end end
    if subtitle ~= nil then subtitle.text = 'every 10 s, half an hour' end
  elseif shape.tab == kLogTab then
    -- **The log is one text and not a list of rows** (26/12/2026): a line of the system is longer than the glass and has to
    -- wrap, and it has to be read from the oldest to the newest —what a person opens this tab for is at the end—, so the
    -- control is the box of several lines, in read-only, with the end of the log in view (docs/30, docs/90).
    log_box = keep(ui.textbox_multiline(g.width, g.room))
    if log_box ~= nil then
      log_box.readonly = true
      log_box.wrap = true
      log_box.scale = 3
      log_box.color = 0
      log_box.background = 15
      log_box.text = log_text()
      -- the cursor goes at the end so `top = -1` looks at the newest lines and not at the boot
      log_box.cursor = #log_box.text
      log_box.top = -1
    end
    if subtitle ~= nil then subtitle.text = log_words() end
  else
    -- **And the column of the memory, which is where it is looked at here** (0.192.92): the list of the Memory tab loses the width of the bar, and the
    -- drawing is the same as the one of the Load tab because the number and the bar cannot say two things (docs/30, docs/45).
    local body = (shape.tab == kMemoryTab) and (g.width - kMemBarW - GAP) or g.width
    the_list = keep(ui.list(body, g.room))
    if the_list ~= nil then
      the_list.row_height = fact_row_height()
      the_list.on_page = function(self, page)
        shape.page = page
        page_turned_ms = sys.time_ms() or 0
        save_state()
      end
      build_the_facts(body, the_list.row_height)
    end
    if shape.tab == kMemoryTab then
      mem_bar = keep(ui.canvas(kMemBarW, g.room))
      if mem_bar ~= nil then mem_bar.on_draw = function(self) paint_the_memory_bar(self) end end
    end
    if subtitle ~= nil then
      subtitle.text = (shape.tab == kMemoryTab) and 'the memory of this board'
                                                 or tostring(sys.board or '-')
    end
  end
  set_the_body(g.wide)
end

local show_tab

local function build()
  local c = ui.caps()
  wid, hei = c.width, c.height
  ui.clear(15)
  title = ui.label(wid - 2 * MARGIN, TITLE_H)
  if title ~= nil then
    title.text = 'Stats'
    title.scale = 4
    title.align = 'left'
  end
  subtitle = ui.label(wid - 2 * MARGIN, SUB_H)
  tabs = ui.tabs(wid - 2 * MARGIN, TABS_H)
  if tabs ~= nil then
    tabs.items = TABS
    tabs.index = shape.tab
    tabs.on_change = function(_, index) show_tab(index) end
  end
end

-- **The tab that is chosen is a new view**: what was there is given back, the new one is made with the size the glass has now and is
-- placed, and the ring stays on the strip of tabs so another one can be changed with the dial (docs/30, docs/90).
show_tab = function(index)
  if index == nil or index < 1 or index > #TABS then return end
  if index ~= shape.tab then
    shape.tab = index
    shape.page = 1
    save_state()
    give_back_the_view()
    ui.clear(15)
    build_the_view()
    layout()
    refresh()
  end
  if tabs ~= nil then
    tabs.index = shape.tab
    ui.focus(tabs)
  end
  ui.present()
end

-- ------------------------------------------------------------------ the app

-- **A window is not a page** (0.192.70): `console.is_foreground()` is false when the system has opened the app in a window
-- to give it a call —the tick— without putting it on the glass. In that case what is done is what the call needs: loading the
-- shape and the history, leaving the hooks defined and that is all. Nothing of building the page, nothing of painting and no loop: the window lasts
-- one call and closes (docs/30, docs/60).
local in_a_window = not console.is_foreground()

load_state()
-- **The window that was there is found again before painting it** (0.192.60): the block of the session is the history, and what
-- `refresh` paints is what was already there plus the sample of now, not an empty chart that fills little by little (docs/30, docs/75).
load_the_history()

-- **The page is washed every time a control goes away** (0.192.36): the hole a released canvas leaves is not the paper of the
-- page —a grey of card comes out—, and what covers it is the `ui.clear` of the app, which is what `show_tab` does and what these
-- two doors do (docs/30, docs/90).
function on_resume()
  give_back_the_view()
  ui.clear(15)
  build_the_view()
  layout()
  refresh()
  ui.present()
end

-- **The glass has changed size**: a canvas is born with a size and cannot be given another, so the view is
-- made again (docs/30, docs/90).
function on_resize(w, h)
  wid, hei = w, h
  give_back_the_view()
  ui.clear(15)
  build_the_view()
  layout()
  refresh()
  ui.present()
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  -- **The clock does not go away with the page** (0.192.69, the owner: *«the "tick" call disappears when the app closes?… if so what
  -- is it for?… The idea of the tick is that it goes on during the whole session until restarting or shutting down»*): the tick is the app's for the
  -- whole session —asking again with the same configuration gives the same id back, so the cadence never restarts
  -- when the page comes back— and what it does not do while the page is not there is to move the page of the person away to take a sample. The
  -- hole it leaves is seen in the curve, which is what happened (docs/30, docs/60).
end

-- **The call of the system, every minute while the board is awake** (0.192.60): it does what the loop does —one sample—, and with the
-- Load tab on the glass **it does not need to do anything**: the loop already takes one every ten seconds, and the tick only exists for when the
-- page looks at another tab (docs/30, docs/85). **And the answer is said** (0.192.65): `false` means «there was nothing to
-- do with this one», and the log writes it (`#4 for stats: the app had nothing to add`), which is the only way to know from
-- outside what the app has done with the call.
function on_tick(payload, meta)
  if load_chart ~= nil then return false end
  return take_a_sample()
end

-- **And the window ends here**: the hooks are already there, the system calls `on_tick` right after the chunk and what the call has
-- written to the block goes down to the disk when the window closes (docs/30, docs/60, docs/75).
if in_a_window then return end

build()
build_the_view()
layout()
refresh()
arm_the_tick()
ui.focus(tabs)
ui.present()

-- **A hand that walks to the side over the view asks for the tab before it (to the right) or the one after it (to the left)**
-- (26/12/2026): the strip of tabs is a row of small words at the top and a thumb over the page is the way a person walks
-- the views of a page. It is the slop and the shape of the swipe that goes back in this house: `kTabSwipeSlop` pixels or
-- more sideways and more sideways than up or down, **and it has to begin inside the view**, because the strip of tabs is
-- not the view and the title is nothing (docs/30, docs/90).
--
-- **A swipe the list of this tab has spent on its own page is not a change of tab**: the page of the list turns first —the
-- system does it— and its `on_page` says so; the finger that was turning the page keeps the tab it was on, and the swipe
-- that finds the list at its first or last page turns the tab, because the list has nothing more to turn (docs/30).
local kTabSwipeSlop = 64
local kPageSpentMs = 400

local function the_swipe_of_the_tab()
  local wanted = nil
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'drag' and gesture.y >= geometry().top and
        math.abs(gesture.dx) >= kTabSwipeSlop and math.abs(gesture.dx) > math.abs(gesture.dy) then
      wanted = (gesture.dx > 0) and -1 or 1
    end
    gesture = touch.gesture()
  end
  if wanted == nil then return end
  local now = sys.time_ms() or 0
  if page_turned_ms ~= nil and (now - page_turned_ms) <= kPageSpentMs then
    page_turned_ms = nil
    return
  end
  show_tab(shape.tab + wanted)
end

-- **What this loop has to do is let the kernel turn** (docs/30): a `present` with nothing new does not paint a pixel, and
-- this page does not change by itself —what has changed is read by coming back to the tab—. **The exception is the Load tab**
-- (0.192.48, the owner: *«refresh of the charts timed while the view is active, every 10 seconds»*): while it is on the glass
-- the load and the memory are asked every ten seconds and what has changed is painted, with `gl16`, which is the pass that does not make
-- the panel blink (docs/30, docs/50, docs/85).
while true do
  the_swipe_of_the_tab()
  ui.present()
  if load_chart ~= nil then
    local now = sys.time_ms() or 0
    if last_sample_ms == nil or now - last_sample_ms >= kSampleMs then
      take_a_sample()
      show_the_samples()
      ui.present('gl16')
    end
  end
  sys.delay(50):await()
end
