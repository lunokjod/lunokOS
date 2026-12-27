-- luaperf: **what Lua costs on this board, and the keys that measure it** (0.169.3, remade 26/12/2026).
--
-- The owner: *«Revisa l'app "Lua perf" segur pots modernitzar-la, fer mes proves i donar mes informacio. Tens les dades
-- d'stats sobre lua i pots posar botons per fer test de rendiment.»*
--
-- **What it measures**: five probes, each one a loop whose work is known and timed with the clock of the millisecond —
-- the arithmetic lap of three instructions (`ADDI`, `MMBINI`, `FORLOOP`), a Lua call, a table write and its read, a
-- `string.format`, and a call into the system (`sys.time_ms`). The count of operations grows until the clock can see
-- them (20 ms) and the answer is the smallest of three runs with the glass still: a paint only ever adds time, never
-- takes it away (docs/95).
--
-- **The headline is the instruction**, because that is the number that decides whether a turn of the kernel is a wait a
-- hand feels: a turn is `sys.turn()` instructions —read and not copied, 0.174.7— and the verdict compares it with the
-- ten milliseconds a person does not notice (docs/95, E-9).
--
-- **And the counters of the system about Lua are on the page too** (`sys.stats`): what a call into the system costs
-- (`lua.call`), what the app's own instructions have cost (`lua.own`), what the interpreter has run (`lua.run`) and the
-- turns of the kernel (`kernel.loop`). Those are since the boot, and they are read when the page opens and after every
-- probe (docs/30, docs/95).
--
-- **A key leaves a wish and the work is done in the turn of the app** (docs/30, docs/90): a probe awaits the glass to be
-- still, and a hook cannot await.

local kLayout = 'v1'
local kStateBytes = 256

local caps = sys.caps()
local view = ui.caps()

-- **Every size is a millimetre first** (docs/93): the page keeps the 9.2 pixels a millimetre of the system, so the
-- margin of two millimetres is twenty pixels and the keys are nine millimetres high (84 px), which is what a finger
-- finds without looking. Scale 4 is what is read and scale 3 the secondary line.
local kMargin = 20
local kTop = 12
local kGap = 12
local kBigScale = 5
local kBodyScale = 4
local kSmallScale = 3
local kKeyH = 84
local kKeyGap = 10

-- **The lap of the arithmetic probe is three instructions and nothing else**, counted on the bytecode of `spin`.
local kInstrPerLap = 3
-- **The two numbers the verdict compares with**: ten milliseconds is what a hand does not notice and a page of ink is
-- about a hundred and twenty (docs/95, E-7).
local kHandMs = 10
local kInkMs = 120
-- **What the clock of the millisecond has to see** so that its rounding is not the answer, and the ceiling of the
-- operations of a probe, so that a board whose clock does not move cannot make the page wait for ever.
local kLeastMs = 20
local kMostOps = 2000000
local kTries = 3

local budget = sys.turn() or 20000

-- ------------------------------------------------------------------ the probes

local function spin(laps)
  local n = 0
  for i = 1, laps do n = n + 1 end
  return n
end

local function bump(x) return x + 1 end

local function call_lua(n)
  local x = 0
  for i = 1, n do x = bump(x) end
  return x
end

local function touch_a_table(n)
  local t = {}
  local s = 0
  for i = 1, n do
    local k = (i % 64) + 1
    t[k] = i
    s = s + t[k]
  end
  return s
end

local function format_a_text(n)
  local s = 0
  for i = 1, n do s = s + #string.format('%d', i) end
  return s
end

local function call_the_system(n)
  local s = 0
  for i = 1, n do s = s + (sys.time_ms() or 0) end
  return s
end

local PROBES = {
  { id = 'instructions', label = 'Instructions', work = spin, noun = 'a lap' },
  { id = 'calls', label = 'Calls', work = call_lua, noun = 'a call' },
  { id = 'table', label = 'Table', work = touch_a_table, noun = 'a write' },
  { id = 'text', label = 'Text', work = format_a_text, noun = 'a format' },
  { id = 'system', label = 'System', work = call_the_system, noun = 'a call' },
}

local by_id = {}
for i = 1, #PROBES do by_id[PROBES[i].id] = PROBES[i] end

-- ------------------------------------------------------------------ the measurement

-- **A warm-up thrown away**: the first laps of an interpreter pay for what it has not done yet, and this is not a price.
spin(20000)

-- **The glass is asked to be still before a measurement** (0.179.9): a page of ink goes into the wall time of a loop,
-- and a page is a hundred milliseconds (docs/95). A board with no glass has nothing to wait for.
local function quiet()
  if not caps.display then return end
  if ui.idle() then return end
  local waited = 0
  while not ui.idle() and waited < 3000 do
    sys.delay(20):await()
    waited = waited + 20
  end
end

local function run_ms(n, work)
  local started = sys.time_ms() or 0
  work(n)
  local spent = (sys.time_ms() or 0) - started
  if spent < 0 then spent = 0 end
  return spent
end

-- **The count grows until the clock sees it**, and then the answer is the smallest of three runs: `nanoseconds`,
-- `operations` and the milliseconds of the best one.
local function measure(work)
  local n = 1000
  local best = nil
  while n <= kMostOps do
    quiet()
    local ms = run_ms(n, work)
    best = ms
    if ms >= kLeastMs then break end
    n = n * 4
  end
  for _ = 2, kTries do
    quiet()
    local ms = run_ms(n, work)
    if best == nil or (ms > 0 and ms < best) then best = ms end
  end
  if best == nil or best < 1 then best = 1 end
  return (best * 1000000.0) / n, n, best
end

-- **The numbers of the page**: what each probe said, the turn that the budget is worth and the counters of the system.
local results = {}
local counters = {}

local function ns_text(ns)
  if ns == nil then return '-' end
  if ns < 1000 then return string.format('%.0f ns', ns) end
  if ns < 1000000 then return string.format('%.1f us', ns / 1000) end
  return string.format('%.2f ms', ns / 1000000)
end

-- **A tenth of a millisecond is kept below ten and dropped above**: a number that says nothing there costs two glyphs
-- that the line of `kernel.loop` does not have to spare (docs/93).
local function us_text(us)
  if us == nil then return '-' end
  if us < 1000 then return string.format('%d us', math.floor(us)) end
  local ms = us / 1000
  if ms < 10 then return string.format('%.1f ms', ms) end
  if ms < 1000 then return string.format('%.0f ms', ms) end
  local s = ms / 1000
  if s < 60 then return string.format('%.2f s', s) end
  return string.format('%d min %02d s', math.floor(s / 60), math.floor(s) % 60)
end

local function say(text)
  console.print('luaperf: ' .. text)
end

local function turn_ms()
  local ns_instr = results.instructions
  if ns_instr == nil then return nil end
  return (budget * ns_instr) / 1000000.0
end

-- ------------------------------------------------------------------ the counters of the system

-- **The four meters that are about Lua** (docs/30, docs/95): a call into the system, the app's own instructions, what
-- the interpreter has run and the turns of the kernel —which are the piece the other three sit inside—.
local kMeters = { 'lua.call', 'lua.own', 'lua.run', 'kernel.loop' }

local function read_the_counters()
  counters = {}
  for i = 1, #kMeters do
    local word = kMeters[i]
    local calls, us, shortest, longest = sys.stats(word)
    counters[word] = {
      calls = (type(calls) == 'number') and calls or nil,
      us = (type(us) == 'number') and us or nil,
      longest = (type(longest) == 'number') and longest or nil,
    }
  end
end

-- **How wide a text is on the page of this board**: the disc's face and the flash's five by seven table do not make the
-- same line, and a row that does not fit is a word a person reads cut with `...` (docs/92, docs/93).
local function fits(text, scale, wide)
  if ui.text_width == nil then return true end
  return ui.text_width(text, scale) <= wide
end

-- **What each meter says in a line**: a call into the system and a turn of the kernel are a mean —the title of the block
-- says so— and a count; the interpreter and the app's own work are a total. The name and the number share the line: a
-- table of two columns cut `kernel.loop` and the count of turns with `...`, and this line with the word `mean` inside it
-- was 529 px where a label of the page holds 492.
local function meter_text(word)
  local one = counters[word]
  if one == nil or one.calls == nil then return word .. ': -' end
  local inner = view.width - 2 * kMargin - 8
  if word == 'lua.call' or word == 'kernel.loop' then
    if one.calls == 0 then return word .. ': never called' end
    local what = (word == 'kernel.loop') and 'turn' or 'call'
    if one.calls > 1 then what = what .. 's' end
    local mean = us_text(one.us / one.calls)
    local whole = string.format('%s: %s \183 %d %s', word, mean, one.calls, what)
    if fits(whole, kSmallScale, inner) then return whole end
    -- **And the last word goes when the face is wide**: with the five by seven table the same row is a hundred pixels
    -- longer, and the count is worth more than the noun that names it.
    return string.format('%s: %s \183 %d', word, mean, one.calls)
  end
  if one.us == nil or one.us == 0 then return word .. ': -' end
  return string.format('%s: %s total', word, us_text(one.us))
end

-- ------------------------------------------------------------------ the page

local headline, under, turn_line, verdict
local name_labels, value_labels, meter_lines
local keys = {}
local state_block = nil
local focus_id = nil
local wanted = nil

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

local function a_label(x, y, wide, scale, align, ink)
  local label = ui.label(wide, ui.line_height(scale) + 4)
  if label == nil then return nil end
  -- **The place before the words**: a label paints its text where it is when the words arrive (seen on the phone).
  label:place(x, y)
  label.scale = scale
  label.align = align or 'left'
  label.color = ink or 0
  label.background = 15
  return label
end

local function give_back()
  local all = { headline, under, turn_line, verdict }
  for i = 1, #all do
    if all[i] ~= nil then all[i]:release() end
  end
  headline, under, turn_line, verdict = nil, nil, nil, nil
  for i = 1, #keys do
    if keys[i] ~= nil then keys[i]:release() end
  end
  keys = {}
  for i = 1, #name_labels do
    if name_labels[i] ~= nil then name_labels[i]:release() end
    if value_labels[i] ~= nil then value_labels[i]:release() end
  end
  name_labels, value_labels = {}, {}
  for i = 1, #meter_lines do
    if meter_lines[i] ~= nil then meter_lines[i]:release() end
  end
  meter_lines = {}
end

local function refresh_the_words()
  if headline ~= nil then
    headline.text = (results.instructions ~= nil) and ns_text(results.instructions) or '--'
  end
  if under ~= nil then under.text = 'an instruction' end
  local ms = turn_ms()
  if turn_line ~= nil then
    turn_line.text = (ms ~= nil) and string.format('a turn of %d: %.1f ms', budget, ms)
                                 or string.format('a turn of %d', budget)
  end
  if verdict ~= nil then
    if ms == nil then
      verdict.text = ''
    elseif ms > kHandMs then
      verdict.text = 'a hand feels it: cut the slice'
    else
      verdict.text = 'a hand does not feel it'
    end
  end
  for i = 1, #PROBES do
    local one = PROBES[i]
    if value_labels[i] ~= nil then value_labels[i].text = ns_text(results[one.id]) end
    if name_labels[i] ~= nil then name_labels[i].text = one.label:lower() end
  end
  local inner = view.width - 2 * kMargin
  for i = 1, #kMeters do
    local text = meter_text(kMeters[i])
    if meter_lines[i] ~= nil then meter_lines[i].text = text end
    -- **A line wider than the page is a line a person reads with `...` in the middle of a word**, and a text is judged
    -- by the face of this board and not by a count of letters (docs/93).
    if not fits(text, kSmallScale, inner - 8) then
      say('a line of the counters does not fit the page: ' .. text)
    end
  end
end

local function ask(what)
  wanted = what
end

local function a_key(what, text, x, y, wide)
  local key = ui.button(wide, kKeyH)
  if key == nil then return nil end
  key:place(x, y)
  key.title = text
  key.scale = kBodyScale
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

local function build()
  give_back()
  ui.clear(15)
  local w, h = view.width, view.height
  local inner = w - 2 * kMargin
  local y = kTop

  headline = a_label(kMargin, y, inner, kBigScale, 'left', 0)
  y = y + ui.line_height(kBigScale) + 2
  under = a_label(kMargin, y, inner, kSmallScale, 'left', 0)
  y = y + ui.line_height(kSmallScale) + kGap
  turn_line = a_label(kMargin, y, inner, kBodyScale, 'left', 0)
  y = y + ui.line_height(kBodyScale) + 2
  verdict = a_label(kMargin, y, inner, kBodyScale, 'left', 0)
  y = y + ui.line_height(kBodyScale) + kGap

  -- **The keys of the probes**: three of them on the first row and two halves on the second, all nine millimetres high
  -- (docs/93). Five columns of a hundred and sixty pixels left `System` cut with `...`, and a fourth row of keys did not
  -- fit in the 892 px of a page under the bar.
  local col_w = (inner - 2 * kKeyGap) // 3
  local three = { 'calls', 'table', 'text' }
  for i = 1, #three do
    local what = three[i]
    keys[#keys + 1] = a_key(what, by_id[what].label, kMargin + (i - 1) * (col_w + kKeyGap), y, col_w)
  end
  local half = (inner - kKeyGap) // 2
  local y2 = y + kKeyH + kKeyGap
  keys[#keys + 1] = a_key('system', by_id.system.label, kMargin, y2, half)
  keys[#keys + 1] = a_key('all', 'All five', kMargin + half + kKeyGap, y2, half)
  y = y + 2 * (kKeyH + kKeyGap)

  -- **The results of the probes**: the name on the left and the number on the right, at scale 4 because it is what is
  -- read (docs/93).
  for i = 1, #PROBES do
    name_labels[i] = a_label(kMargin, y, inner - 150, kBodyScale, 'left', 0)
    value_labels[i] = a_label(w - kMargin - 150, y, 150, kBodyScale, 'right', 0)
    if name_labels[i] ~= nil then name_labels[i].text = PROBES[i].label:lower() end
    if value_labels[i] ~= nil then value_labels[i].text = ns_text(results[PROBES[i].id]) end
    y = y + ui.line_height(kBodyScale) + 2
  end
  y = y + kGap

  -- **And the counters of the system about Lua**, at scale 3: they are the second line of the page (docs/93).
  local title = a_label(kMargin, y, inner, kSmallScale, 'left', 4)
  if title ~= nil then title.text = 'Lua since the boot \183 mean' end
  y = y + ui.line_height(kSmallScale) + 2
  for i = 1, #kMeters do
    meter_lines[i] = a_label(kMargin, y, inner, kSmallScale, 'left', 0)
    if meter_lines[i] ~= nil then meter_lines[i].text = meter_text(kMeters[i]) end
    y = y + ui.line_height(kSmallScale) + 2
  end
  refresh_the_words()
  if y > h then say('the page does not fit the glass of this board') end
end

-- ------------------------------------------------------------------ the probes, run

local function run_one(id)
  local one = by_id[id]
  if one == nil then return end
  local ns, n, ms = measure(one.work)
  if id == 'instructions' then
    results.instructions = ns / kInstrPerLap
    local turns = (n * kInstrPerLap) / budget
    say(string.format('%d laps in %d ms: %.1f turns, %.1f ns an instruction', n, ms, turns, results.instructions))
    local worth = turn_ms()
    say(string.format("a turn of %d instructions is worth %.1f ms, the kernel's own turn in it", budget, worth))
    say(string.format('a key waits at most %.1f ms, against the %d ms a page of ink costs', worth, kInkMs))
    if worth > kHandMs then
      say(string.format('over %d ms a hand waits: cut the slice with `cfg turn`', kHandMs))
    else
      say(string.format('under %d ms a hand does not notice it: the slice is not what makes a key slow', kHandMs))
    end
  else
    results[id] = ns
    say(string.format('%s: %s (%d in %d ms)', one.label:lower(), ns_text(ns), n, ms))
  end
end

local function run_what(what, fresh_counters)
  if what == 'all' then
    for i = 1, #PROBES do run_one(PROBES[i].id) end
  else
    run_one(what)
  end
  if fresh_counters then read_the_counters() end
  refresh_the_words()
  save_state()
end

-- ------------------------------------------------------------------ the app

say(string.format('%s on %s%s', sys.name(), sys.board, sys.emulator and ' (the emulator: the price is its model)' or ''))

read_the_counters()
load_state()
name_labels, value_labels = {}, {}
meter_lines = {}

-- **A board with no glass keeps the console and nothing else** (docs/30, docs/50): the caps were asked at the top, before
-- anything of the page exists.
if caps.display ~= true or ui == nil then
  say('this board has no glass: the probes stay in the console')
  while true do
    if wanted ~= nil then
      local what = wanted
      wanted = nil
      run_what(what, true)
    end
    sys.delay(50):await()
  end
end

build()
ui.present()

-- **The first measurement is the instruction**, which is what the app is; the other probes are the keys (docs/95, E-9).
run_what('instructions', true)
ui.present()

function on_resize(w, h)
  view = ui.caps()
  ui.clear(15)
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
    run_what(what, true)
    ui.present()
  end
  sys.delay(50):await()
end
