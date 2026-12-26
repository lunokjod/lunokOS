-- energy: **the consumption of the board, and how far it can be known** (0.190.156, the owner: *«Make a lua app "Energy" that gives all the information
-- about the consumption of the board and of every device whose consumption can be measured. Also look at the battery for more electrical
-- data»*).
--
-- **The big number is the power**, which is what a person wants to know and not the current: milliwatts come from the voltage of the cell
-- times the current the coulomb counter sees there, and the sign says which way it goes. Below is what the board can say of its own
-- battery (health, cycles, temperature) and of its input (which cable it is, what goes in, and the rail of the system).
--
-- **And the weakness, said in one line**: this board **has no series resistor per device**, so what is measured
-- is the whole —the glass, the radio, the card and the chip at once— and any number per part would be an invented split. The
-- line of the devices says what is soldered, which is what could be measured the day there is a shunt; what it does not
-- do is invent a consumption for each one (docs/50, docs/60, docs/95).
--
-- **The doors it uses**: `power.battery` (the cell and what the counter knows of it), `power.charger` (the BQ25896), `power.cpu`,
-- `sys.caps`/`sys.board`, `ui.*` and `sys.session` for the shape of the view. None of them is new.

-- **The face of the marks of this app**, loaded from its own `res` like the TimeClock's (docs/45). Without it the button
-- keeps the mark of the system and the tap does the same.
local marks = ui.load_font('/res/keys.ttf')
local kRefresh = string.char(1)

-- **`v2`** (0.190.156): the title of the page has been taken out —the bar above already says «Energy»— and the shape of the block changes.
local kLayout = 'v3'
local kStateBytes = 1024
local kPageMode = 'gld16'     -- text on paper: sixteen greys and without the ghost of the reading before

local MARGIN = 20
local GAP = 12
local TITLE_H = 30
-- **The height of the number goes with the body** (0.190.160): a label cuts what does not fit in its box, so with sixty-four
-- pixels a body of nine was left with no visible row —the hole was there and the number was not— (docs/30, docs/92).
local BIG_H = 130
local DETAIL_H = 40
local ROW_H = 52
-- **The sizes of the landscape page** (0.190.156): the T5 S3 Pro has 960 px of width and 540 of height, and what is over is width,
-- so the body of the text can be bigger there than on a glass 540 wide (docs/30, docs/92).
local BIG_H_WIDE = 150
local DETAIL_H_WIDE = 40
local ROW_TEXT_WIDE = 40
local NOTE_H_WIDE = 24

-- **The block of `state`, copied from the rest of the apps** (docs/30): a format that only one file reads is a format nobody reads.
local state_block = nil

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

local function save_state(now)
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'focus', 'page', 'tab' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. tostring(now[key]) end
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
  local now = {}
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end
  return now
end

-- **The shape of this page**: no control with a ring —the tap on the paper is the reading—, so the block only remembers the
-- version of the shape and whatever comes in the future (docs/30).
local shape = { focus = 'again' }

-- **One label per row and not a single one with breaks** (0.190.156): a label is one line of text —the shell has its own control for
-- a page of them— and what came out of the first test was «Battery 76% 874/1150 mAhCell 100% hea...»: two rows glued together and
-- cut. The rows are a bench of controls and what does not fit stays empty (docs/30, docs/92).
local kRows = 14
local big, detail, again, note, note2
local rows = {}
local kShown = 0          -- how many of them the glass can hold at the body they are drawn with
local wid, hei = 0, 0
-- **The button is a control and the icon goes inside it** (0.190.160, the owner: *«I explicitly asked for a button (of the UI) with an icon
-- inside to refresh»*): a picture painted over a rectangle was a gesture and not a control, so the tap is read by the
-- button and the mark is painted by it (docs/30, docs/92).
--
-- **The arrow comes from FontAwesome** (the owner: *«use a fontawesome font, man!»*), like the five keys of the TimeClock and the mark
-- of Life: `tools/make_keys.py --marks refresh=0x01 --drop 350 --out apps/energy/res/keys.ttf` takes the outlines of `refresh`
-- (U+F021) and leaves them in a face of two glyphs where the code `\1` is the arrow. **The `drop` is the centring** (0.190.160, the owner:
-- *«centre the icon a bit inside the button»*): the line a button centres is `face.height` (eleven pixels per step) and the outlines are
-- drawn at nine, so every mark of these comes out two pixels per step above the middle and the drawing goes down three hundred
-- and fifty units to come back (docs/30, docs/45, docs/92).
-- **The size of the button is the TimeClock's** (0.190.160, the owner: *«Look at the size of the button in TimeClock»*): the eye of that app is a
-- mark inside a control of seventy-eight by sixty-three, so this refresh does the same —a mark on the face of a button
-- of the size of the house and not a picture stretched to the edge— (docs/30, docs/45).
local ICON_W, ICON_H = 78, 63
local button_x, button_y = 0, 0
local asked = false      -- the button asked for a reading; the loop is what paints it

-- ---------------------------------------------------------------- the numbers

-- **A field the chip does not say is not invented**: `nil` is painted as a dash and never as a zero, because a zero is a measurement and an
-- absence is not (docs/30).
local function number_or_dash(value, format)
  if value == nil then return '--' end
  return string.format(format, value)
end

-- **The power in milliwatts**, which is the voltage of the cell times the current. `mv * ma / 1000` and not `mv * ma / 1000000` because what
-- comes out is mW and not W: a board that draws 0.4 W next to a number that looks like zero says nothing (docs/95).
local function milliwatts(mv, ma)
  if mv == nil or ma == nil or mv <= 0 then return nil end
  return (mv * ma) / 1000
end

-- **The sentence of the current**: who feeds whom. It is the sign of the counter and not a deduction from the cable, because the board can be
-- plugged in and not be charging (docs/50, docs/60).
-- **One word and not a sentence** (0.190.156): the detail line shares the column with the big number on the wide glass, and «feeding
-- the board» at body two no longer fits; what is lost is not the meaning, because the sign and the word say the same (docs/92).
local function flow_words(ma)
  if ma == nil then return 'no current' end
  if ma < 0 then return 'feeding' end
  if ma > 0 then return 'charging' end
  return 'idle'
end

local function clock_words()
  local ok, one = pcall(time.caps)
  if not ok or type(one) ~= 'table' then return '' end
  if type(one.chip) ~= 'string' or one.chip == '' then return '' end
  return one.chip
end

-- **The sensors, as they are named in a row** (0.190.157): the app names a magnitude and a place and not a chip, so the
-- same code paints an SHT30, a BQ27220 or an INA219 without knowing they exist. The name comes from the table and, if one day the board
-- has a new one, what is missing is a line here and not a branch in the middle of the page (docs/30, docs/50).
-- **The magnitudes of this page are the ones that are paid for** (0.190.161, the owner: *«Why do data like temperature and humidity come out?
-- the Energy app is to know how much each device that can be measured consumes ... all the electrical information, consumption of the
-- system»*): volts, amperes, the ampere-hours of the cell and —if one day a board has them— the watts. The temperature and the
-- humidity belong to another page: a board that pants is not a board that spends, and what is read here is the bill.
local kElectrical = { voltage = true, current = true, charge = true, power = true }

local kShortName = {
  ['charge|cell'] = 'Charge',
  ['voltage|cell'] = 'Cell V',
  ['voltage|input'] = 'Input V',
  ['voltage|system'] = 'System V',
  ['current|cell'] = 'Cell I',
  ['current|input'] = 'Input I',
  ['power|cell'] = 'Cell P',
  ['power|input'] = 'Input P',
  ['power|system'] = 'System P',
}

local function sensor_name(one, kind)
  local key = tostring(kind or one.kind) .. '|' .. tostring(one.where)
  return kShortName[key] or key
end

-- **The unit rules the decimals**: volts to two, degrees to one, milliamperes and percent with no decimals. A row that says
-- «350.00 mA» is a precision the chip does not have (docs/30, docs/95).
local function sensor_words(one, value)
  if one.unit == 'V' then return string.format('%.2f V', value) end
  if one.unit == 'C' then return string.format('%.1f C', value) end
  if one.unit == '%' then return string.format('%.0f %%', value) end
  return string.format('%.0f %s', value, one.unit)
end

-- **The rows of the body**: first what the battery is as a whole —the charge, its health, what the cable is— and then **every
-- magnitude the board can measure**, in the order of its ids, which is what the app can know without asking which chip it comes from
-- (docs/30, docs/50). What does not answer does not leave an empty row.
local function body_lines()
  -- **What the board has, asked here** (1.1.35, and it was a global that did not exist): the row of the parts reads `sys.caps()` and
  -- the name had to be at hand; without this line the page crashed with `attempt to index a nil value (global 'caps')` on the
  -- first paint, which is what the case of Energy showed when the app could run on a board that was not the Paper
  -- (docs/30, docs/50).
  local caps = sys.caps() or {}
  local lines = {}
  local function row(name, value)
    if value == nil or value == '' then return end
    lines[#lines + 1] = string.format('%-9s %s', name, value)
  end

  local okb, b = pcall(power.battery)
  if okb and type(b) == 'table' then
    -- **The charge is a magnitude and it comes from the sensors** (`power.charge[0]`), so only what is not one goes here: the
    -- capacity of the cell (0.190.158). A page with two «76%» is a page that does not know what each number is.
    if b.mah ~= nil and b.mah_full ~= nil then
      row('Battery', string.format('%d/%d mAh', b.mah, b.mah_full))
    elseif b.pct ~= nil then
      row('Battery', string.format('%d%%', b.pct))
    end
    -- **Short, because on the T5 S3 Pro the row goes at body three and only a quarter of the world fits** (0.190.156): at that size a column of
    -- 552 px holds about twenty-six characters, so «100% health, 0 cycles» does not fit and «100%, 0 cycles» does (docs/92).
    if b.health ~= nil or b.cycles ~= nil then
      local parts = {}
      if b.health ~= nil then parts[#parts + 1] = string.format('%d%%', b.health) end
      if b.cycles ~= nil then parts[#parts + 1] = string.format('%d cycles', b.cycles) end
      row('Cell', table.concat(parts, ', '))
    end
  end

  local okc, c = pcall(power.charger)
  if okc and type(c) == 'table' then
    local state = c.charge
    if c.input ~= nil and c.input ~= 'no input' then
      state = string.format('%s, %s', c.input, c.charge or '?')
    end
    row('Charger', state)
  end

  -- **And every magnitude the board has, asked by its id** (0.190.157): the list is the hardware's answer and not a
  -- guess of this file, so a board with three thermometers paints three and one with none paints none.
  local oks, list = pcall(sensors.list)
  if oks and type(list) == 'table' then
    -- **What each point of measurement spends** (0.190.161): a place that says its volts and its amperes at once says its watts too,
    -- so the bill is made here and is not invented —the current of the cell is the whole board's, and the one of the input is what
    -- arrives by the cable— (docs/30, docs/95).
    local at = {}
    for _, one in ipairs(list) do
      if kElectrical[one.kind] then
        -- **Each sensor reads itself** (0.190.158): `one.read()` and not a call of the module with an id, which is what the owner
        -- asked for —the object is the sensor and the number is given by it— (docs/30).
        local fine, value = pcall(one.read)
        if fine and type(value) == 'number' then
          row(sensor_name(one), sensor_words(one, value))
          local place = tostring(one.where)
          at[place] = at[place] or { where = place }
          at[place][one.kind] = value
          at[place].unit = one.unit
          -- **The volts of a sensor come in volts**: the power behind the two figures is
          -- `milliwatts(mV, mA)` and a cell of 4.37 V times -102 mA is 0 mW unless the volts are
          -- brought to millivolts first (found on the phone, 26/12/2026). Only the sensor of volts
          -- says this: the one of amperes after it writes the same place and would clear it.
          if one.kind == 'voltage' then at[place].volts = (one.unit == 'V') end
        end
      end
    end
    -- **And the power of each one of them, behind its two figures**: the sign of the current is kept, so a
    -- negative number is power that goes out and a positive one the power that comes in (docs/30, docs/95).
    for _, place in ipairs({ 'cell', 'input', 'system' }) do
      local one = at[place]
      if one ~= nil and one.voltage ~= nil and one.current ~= nil then
        local mv = one.volts and (one.voltage * 1000) or one.voltage
        local mw = milliwatts(mv, one.current)
        if mw ~= nil then
          row(sensor_name({ kind = 'power', where = place }, 'power'), string.format('%d mW', math.floor(mw + 0.5)))
        end
      end
    end
  end

  -- **The names are those of `sys.caps()` and not invented ones** (`hal::cap_name`): display, touch, net_wifi, sd, battery, imu, env,
  -- rtc and littlefs, which is what this board has soldered and what a page can name without lying (docs/30, docs/50).
  local has = {}
  for _, one in ipairs({ 'display', 'touch', 'net_wifi', 'sd', 'battery', 'imu', 'env', 'rtc', 'littlefs' }) do
    if caps[one] then has[#has + 1] = one end
  end
  -- **The list breaks itself according to the width that fits** (0.190.156): at a wide glass about twenty-four characters fit
  -- in a row of this size, so the nine names go down to two or three rows instead of coming out with ellipses (docs/92).
  if #has > 0 then
    local line, first = {}, true
    local function flush()
      row(first and 'Parts' or '', table.concat(line, ', '))
      first = false
      line = {}
    end
    for _, one in ipairs(has) do
      local candidate = (#line == 0) and one or (table.concat(line, ', ') .. ', ' .. one)
      if #candidate > 24 and #line > 0 then flush() end
      line[#line + 1] = one
    end
    if #line > 0 then flush() end
  end

  -- **The megahertz go at the end** (0.190.160): the parts are what a person can measure and the clock of the cpu is what
  -- changes by itself, so on a glass that only has twelve rows what stays out is this one (docs/30, docs/92).
  local mhz = power.cpu()
  if mhz ~= nil then row('Board', string.format('%d MHz', mhz)) end
  return lines
end

-- ---------------------------------------------------------------- the page

local function refresh()
  local mv, pct, ma = nil, nil, nil
  local okb, b = pcall(power.battery)
  if okb and type(b) == 'table' then
    mv = b.mv
    pct = b.pct
    ma = b.ma
  end

  local mw = milliwatts(mv, ma)
  if big ~= nil then
    if mw ~= nil then
      local shown = math.abs(mw)
      if shown >= 1000 then
        big.text = string.format('%.1f W', shown / 1000)
      else
        big.text = string.format('%d mW', math.floor(shown + 0.5))
      end
    elseif pct ~= nil then
      big.text = string.format('%d%%', pct)
    else
      big.text = '--'
    end
  end
  if detail ~= nil then
    if mv ~= nil then
      detail.text = string.format('%.3f V   %s mA', mv / 1000, number_or_dash(ma, '%+d'))
    else
      detail.text = 'this board cannot read its cell'
    end
  end
  -- **The rows, one by one and in order of priority**: the first ones are the battery and the charger and the last ones are the
  -- details, so a short glass cuts at the end and not in the middle (docs/92).
  local lines = body_lines()
  for i = 1, kShown do
    if rows[i] ~= nil then rows[i].text = lines[i] or '' end
  end
  -- **Two short lines at body one** (0.190.156): on a wide glass the left column is 344 px, so forty-nine characters is
  -- all that fits; the whole sentence arrives broken (docs/92).
  if note ~= nil then
    note.text = 'One number for the board:'
  end
  if note2 ~= nil then
    note2.text = 'no shunt per part.'
  end
end

-- **Two layouts and not a stretched one** (0.190.156, the owner: *«Make the text of the values bigger, it is a very small screen and
-- it has a lot of resolution»*). The T5 E-Paper S3 Pro is **960 by 540** —wide and short— and the Paper is 540 by 960: the same page in one
-- column would leave the big number squeezed and the rows tiny on the board a person actually holds, so when the glass is
-- wider than tall the page splits in two: the power on the left and the rows on the right, each one with the whole height
-- (docs/30, docs/92).
-- **The body of the text is decided by the glass, and it is decided again on each placement** (0.190.156): the first version only set it when
-- the page was built, so a glass that changed its shape kept the body of the one before —what was seen in the landscape
-- test, with the power small and the rows at two— (docs/30, docs/92).
local function set_the_body(wide)
  -- **Seven is what fits and not twelve** (0.190.156): at scale 12 the six characters of «475 mW» need 500 px in a column of 344,
  -- so the label cut them with boxes; and above a thousand what is read is «8.4 W» and not «8400 mW» (docs/92).
  -- **Six and not twelve** (0.190.156): at scale 12 the six characters of «475 mW» need 500 px in a column of 344, so the label
  -- cut them with boxes; and above a thousand what is read is «8.4 W» and not «8400 mW». Six gives room, because the cut
  -- of the label is not exactly the width it is given and a cut number is not a number (docs/92).
  -- **Six is the real ceiling, and not because of the width** (0.190.160, the owner: *«Make the texts bigger!»*): at body eight or nine the page
  -- lost the «mW» and kept the «0» —the outlines reader paints each glyph in a block of sixty-four pixels
  -- (`kOutlineMaxWidth`), so at ninety pixels of body the wide letters (`m`, `W`) do not fit and the number is left with
  -- holes— (docs/30, docs/92). What does go up is everything that is text: the detail and the rows at three and the notes at two.
  if big ~= nil then big.scale = 6 end
  -- **Three and not two, with the line shortened**: «3.960 V  -120 mA  feeding» at body three does not fit in the column of 344 px, and what
  -- is over is the word —the sign of the current already says which way it goes— (docs/92).
  if detail ~= nil then detail.scale = 3 end
  for i = 1, kRows do
    if rows[i] ~= nil then rows[i].scale = 3 end
  end
  if note ~= nil then note.scale = 2 end
  if note2 ~= nil then note2.scale = 2 end
end

local function layout()
  local c = ui.caps()
  wid, hei = c.width, c.height
  local wide = wid > hei
  set_the_body(wide)

  if wide then
    local left_w = math.floor(wid * 0.40) - 2 * MARGIN
    local x = MARGIN
    local y = MARGIN
    button_x, button_y = wid - MARGIN - ICON_W, MARGIN
    if again ~= nil then
      again:resize(ICON_W, ICON_H)
      again:place(button_x, button_y)
    end
    if big ~= nil then
      big:resize(left_w, BIG_H_WIDE)
      big:place(x, y)
      y = y + BIG_H_WIDE + GAP
    end
    if detail ~= nil then
      detail:resize(left_w, DETAIL_H_WIDE)
      detail:place(x, y)
    end
    -- The foot of the left: the button, and the two notes above it.
    local note_h = NOTE_H_WIDE
    if note2 ~= nil then
      note2:resize(left_w, note_h)
      note2:place(x, hei - MARGIN - note_h)
    end
    if note ~= nil then
      note:resize(left_w, note_h)
      note:place(x, hei - MARGIN - 2 * note_h - 4)
    end
    -- And the rows, with the whole height of the glass for them.
    local rows_x = MARGIN + left_w + 2 * GAP
    local rows_w = wid - rows_x - MARGIN
    -- **The rows begin under the button** (0.190.159): the button lives in the top right corner of the glass, and the first row
    -- of the right column would pass over it; sixty-eight pixels of margin at the top is what it needs (docs/92).
    local rows_top = MARGIN + ICON_H + 12
    local available = hei - rows_top - MARGIN
    -- **The text does not shrink to make a row fit** (0.190.160, the owner: *«Make the texts bigger!»*): the height of a row
    -- is the height of the line at body three and no less, so the page shows the rows that fit and the ones that do not
    -- stay out —and the list already goes by priority, with the devices ahead of the megahertz— (docs/30, docs/92).
    kShown = 0
    for i = 1, kRows do
      if rows[i] ~= nil and (i - 1) * ROW_TEXT_WIDE + ROW_TEXT_WIDE <= available then
        rows[i]:resize(rows_w, ROW_TEXT_WIDE)
        rows[i]:place(rows_x, rows_top + (i - 1) * ROW_TEXT_WIDE)
        kShown = i
      end
    end
    return
  end

  button_x, button_y = wid - MARGIN - ICON_W, MARGIN
  if again ~= nil then
    again:resize(ICON_W, ICON_H)
    again:place(button_x, button_y)
  end
  if big ~= nil then
    big:resize(wid - 2 * MARGIN - ICON_W - 4, BIG_H)
    big:place(MARGIN, MARGIN)
  end
  if detail ~= nil then
    detail:resize(wid - 2 * MARGIN, DETAIL_H)
    detail:place(MARGIN, MARGIN + BIG_H + GAP)
  end
  local body_top = MARGIN + BIG_H + DETAIL_H + 2 * GAP
  local note_h = 24
  -- **The foot leaves the eighty rows below free** (0.190.157): they are the system's button under the glass —a centred band
  -- of 120 by 80 px—, so an app that puts a button there sees the system eat it and close the page; what is
  -- behind this comment is exactly what happened with «Read again» on the board (docs/30, docs/50).
  local foot = hei - MARGIN - 80
  if note2 ~= nil then
    note2:resize(wid - 2 * MARGIN, note_h)
    note2:place(MARGIN, foot - note_h)
  end
  if note ~= nil then
    note:resize(wid - 2 * MARGIN, note_h)
    note:place(MARGIN, foot - 2 * note_h - 4)
  end
  -- **The rows share the space that is left and that is all**: there is no scrolling on this page, so what does not fit
  -- stays out and there is no need to hide it (docs/30).
  local available = foot - 2 * note_h - 4 - GAP - body_top
  kShown = 0
  for i = 1, kRows do
    if rows[i] ~= nil and (i - 1) * ROW_TEXT_WIDE + ROW_TEXT_WIDE <= available then
      rows[i]:resize(wid - 2 * MARGIN, ROW_TEXT_WIDE)
      rows[i]:place(MARGIN, body_top + (i - 1) * ROW_TEXT_WIDE)
      kShown = i
    end
  end
end

local function build()
  local saved = load_state()
  if saved ~= nil and type(saved.focus) == 'string' then shape.focus = saved.focus end

  -- **The body of the text is decided by the glass** (0.190.156): 960 px of width hold a body of three and a power of nine; 540 does not.
  local why = nil
  big, why = ui.label(2, BIG_H)
  if big == nil then
    console.print('energy: no power line (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  big.text = '--'

  detail, why = ui.label(2, DETAIL_H)
  if detail == nil then
    console.print('energy: no detail line (' .. tostring(why and why.code or 'the memory') .. ')')
    return false
  end
  detail.text = ''

  -- **A row that could not be created does not bring the page down** (0.190.156): a board with little heap left loses a row and keeps the
  -- number that matters, because a sudden home says nothing and a page with a row less does (docs/30, docs/90).
  for i = 1, kRows do
    local one = nil
    one, why = ui.label(2, 30)
    if one == nil then
      console.print('energy: no row ' .. i .. ' (' .. tostring(why and why.code or 'the memory') .. ')')
    else
      one.text = ''
      rows[i] = one
    end
  end

  again, why = ui.button(ICON_W, ICON_H)
  if again ~= nil then
    -- **The mark is the title of the button, with a face of the app** (0.190.160): it is the road of the TimeClock and of Life —a face
    -- of the app's own folder with the figure at the code one, because a text here is one byte a character and `↻` is three—, and
    -- so the button paints the arrow with its ink and its body and no picture on top is needed (docs/30, docs/45).
    if marks ~= nil then
      again:font(marks)
      again.title = kRefresh
      -- **Four and not five** (0.190.160, the owner: *«centre the icon a bit inside the button»*): the figure of FontAwesome fills its
      -- em from edge to edge, so at body five the arrow touched the frame at the top and left it with five pixels of gap at
      -- the bottom; at body four the ink is a third of the face and stays in the middle (docs/30, docs/92).
      again.scale = 4
    else
      -- A board whose disk lost the face keeps a key that says what it does, which is what the TimeClock does too.
      again.icon = 'reboot'
    end
    again.primary = true
    -- **The callback only asks and the loop does it** (0.190.156): painting inside the tap was what closed the app.
    again.on_click = function() asked = true end
  else
    console.print('energy: no button (' .. tostring(why and why.code or 'the memory') .. ')')
  end

  note, why = ui.label(2, 22)
  if note ~= nil then
    note.text = ''
  end

  note2, why = ui.label(2, 22)
  if note2 ~= nil then
    note2.text = ''
  end

  return true
end

local function paint()
  ui.clear(15)
  layout()
  refresh()
  save_state(shape)
  ui.present(kPageMode)
end

if not build() then return end
paint()

console.print('energy: the board and its cell, in one page')

-- **And the loop that keeps it alive** (0.190.156, the owner: *«Every time I open the app it goes back home»*). A page is not a script that runs
-- and ends: **when the last line returns, the kernel closes the app and opens the home**, so a page painted perfectly and
-- followed by nothing is a page that flashes and goes away. What the loop does is keep the turn of the kernel going and ask for the
-- page again —a present with nothing new draws nothing, and the tap on the paper is what asks for a new reading— and
-- arranges the page once more only when the glass has changed size under it (docs/30, docs/90).
-- **Every turn, protected** (0.190.156, the owner: *«Is it a crash? why is the lua error modal not visible with all the data
-- of the crash that is possible?????»*). The kernel paints its page of the error only when the interpreter says the app failed, and a
-- page that goes off without saying anything leaves exactly the doubt this one left: the turn can fall because of a call of the hardware
-- —the gauge on the I2C the finger has just been talking to, a block of the session that the memory took— and what must
-- happen then is that the page says so and goes on, not that the app disappears. Every turn goes inside a `pcall` and what comes out
-- goes to the console with its message (docs/30, docs/90).
-- **And if somebody closes it, let it say so** (0.190.156): an app that ends without a word is an app nobody can tell from one that
-- crashed, so the three goodbyes of the system leave one line each in the console (docs/30, docs/40).
function on_pause() console.print('energy: paused') end
function on_save() console.print('energy: saving') end
function on_close() console.print('energy: closed by the system') end

while true do
  local fine, why = pcall(function()
    local now = ui.caps()
    if now.width ~= wid or now.height ~= hei then
      layout()
      ui.present(kPageMode)
    elseif asked then
      asked = false
      refresh()
      save_state(shape)
      ui.present(kPageMode)
    else
      ui.present()
    end
  end)
  if not fine then console.print('energy: the turn failed: ' .. tostring(why)) end
  sys.delay(50):await()
end

