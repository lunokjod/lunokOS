-- moon: a lunar calendar for the glass.
--
-- The month is drawn by this page, not by `ui.month`, because every cell carries the moon of its
-- noon and the system calendar only knows dots. The phase is computed from the Moon's elongation
-- with a low-precision series; the names, the size rules and the whys are in README.md.

local kStateBytes = 1024
local kLayout = 'v2'

local state = nil
local function the_state()
  if state ~= nil and not state:alive() then state = nil end
  if state == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state = block
  end
  return state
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
  for _, key in ipairs({ 'focus', 'year', 'month', 'day', 'page', 'tab', 'scroll', 'marked' }) do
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
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    elseif line:sub(1, 6) == 'check:' then
      local name, value = line:match('^check:([^=]+)=(%d)$')
      if name ~= nil then now.check[name] = (value == '1') end
    elseif line:sub(1, 5) == 'text:' then
      local name, value = line:match('^text:([^=]+)=(.*)$')
      if name ~= nil then now.text[name] = unescape(value) end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end
  return now
end

local SYNODIC = 29.530588853
local kInk = 'gld16'

local MONTHS = { 'January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September',
                 'October', 'November', 'December' }
local MONTH_SHORT = { 'Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec' }
local DAYS_LONG = { 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday', 'Sunday' }
local DAYS_SHORT = { 'Mo', 'Tu', 'We', 'Th', 'Fr', 'Sa', 'Su' }

local function wrap_degrees(value)
  value = value % 360
  if value < 0 then value = value + 360 end
  return value
end

-- The Moon's elongation, from the low-precision series of Meeus: about a degree, which is a few
-- hours of the cycle and enough for a day-by-day calendar.
local function moon_at(epoch)
  local days = epoch / 86400 + 2440587.5 - 2451545.0
  local rad = math.rad
  local sun_mean = wrap_degrees(280.460 + 0.9856474 * days)
  local sun_anomaly = rad(wrap_degrees(357.528 + 0.9856003 * days))
  local sun = wrap_degrees(sun_mean + 1.915 * math.sin(sun_anomaly) + 0.020 * math.sin(2 * sun_anomaly))
  local moon_mean = wrap_degrees(218.316 + 13.176396 * days)
  local moon_anomaly = rad(wrap_degrees(134.963 + 13.064993 * days))
  local latitude_node = rad(wrap_degrees(93.272 + 13.229350 * days))
  local moon = wrap_degrees(moon_mean + 6.289 * math.sin(moon_anomaly))
  local latitude = 5.128 * math.sin(latitude_node)
  local elongation = wrap_degrees(moon - sun)
  local cos_psi = math.cos(rad(latitude)) * math.cos(rad(elongation))
  if cos_psi > 1 then cos_psi = 1 elseif cos_psi < -1 then cos_psi = -1 end
  local psi = math.deg(math.acos(cos_psi))
  return {
    phase = elongation / 360,
    lit = (1 - math.cos(rad(psi))) / 2,
  }
end

local function phase_name(phase)
  local age = phase * SYNODIC
  if age < 1.0 or age >= SYNODIC - 1.0 then return 'New moon' end
  if age < 6.4 then return 'Waxing crescent' end
  if age < 8.1 then return 'First quarter' end
  if age < 13.8 then return 'Waxing gibbous' end
  if age < 15.8 then return 'Full moon' end
  if age < 21.4 then return 'Waning gibbous' end
  if age < 23.1 then return 'Last quarter' end
  return 'Waning crescent'
end

local function principal_name(fraction)
  if fraction < 0.125 then return 'New moon' end
  if fraction < 0.375 then return 'First quarter' end
  if fraction < 0.625 then return 'Full moon' end
  return 'Last quarter'
end

-- The first of the four principal phases after `epoch`, found by walking the days and interpolating
-- inside the one that crosses it. Two calls a day are enough for a date and a minute.
local function next_principal(epoch)
  local start = moon_at(epoch).phase
  local cumulative = start
  local previous_raw = start
  local previous_time = epoch
  local first = math.floor(start * 4) + 1
  for i = 1, 40 do
    local moment = epoch + i * 86400
    local raw = moon_at(moment).phase
    local step = raw - previous_raw
    if step < 0 then step = step + 1 end
    local following = cumulative + step
    for k = first, first + 3 do
      local target = k * 0.25
      if cumulative < target and target <= following then
        local fraction = (target - cumulative) / step
        if fraction < 0 then fraction = 0 elseif fraction > 1 then fraction = 1 end
        return target % 1, math.floor(previous_time + fraction * 86400)
      end
    end
    previous_raw = raw
    previous_time = moment
    cumulative = following
  end
  return nil, nil
end

local function days_in_month(year, month)
  for day = 31, 28, -1 do
    local epoch = time.epoch(year, month, day, 12, 0)
    if epoch ~= nil then return day end
  end
  return 28
end

local function epoch_of_day(year, month, day)
  return time.epoch(year, month, day, 12, 0) or 0
end

local function day_wday(year, month, day)
  local date = time.date(epoch_of_day(year, month, day))
  return date.wday
end

local function add_month(year, month, step)
  local index = year * 12 + (month - 1) + step
  return math.floor(index / 12), index % 12 + 1
end

-- The view

-- There is no key on this page: the month is turned with the finger, as in the agenda, and the cell
-- is measured from what the month leaves for the detail below it. The day is at scale 4, one step of
-- the body (28 px with the flash face, 44 with the disk one).
local W, H = 540, 892
local margin, header, line4, line3 = 12, 56, 28, 21
local cell_w, cell_h, grid_x, grid_y, week_y = 73, 73, 14, 124, 92
local text_x, text_w, detail_y, detail_h = 132, 396, 582, 298
local moon_r, moon_x, moon_y = 58, 70, 640
local title_w = 516

local uiw = {}

local now_date = time.date()
local clock_ok = time.now() > 0
local today = { year = now_date.year, month = now_date.month, day = now_date.day }

local saved = load_state() or {}
local year = math.min(math.max(1900, tonumber(saved.year) or today.year), 2100)
local month = math.min(math.max(1, tonumber(saved.month) or today.month), 12)
local days = days_in_month(year, month)
local selected = math.min(math.max(1, tonumber(saved.day) or today.day), days)

local function save_now()
  save_state({ year = year, month = month, day = selected })
end

local function today_in_view()
  if year == today.year and month == today.month then return today.day end
  return 0
end

-- The moon is a black disc and the lit part is put back in paper: the new moon is the dark circle and
-- the full one the white circle, which is how a calendar reads it. The terminator is the ellipse of the
-- phase and not a second circle, or the shape would be a lune.
local function draw_moon(cx, cy, radius, phase)
  ui.disc(cx, cy, radius, 0, kInk)
  local cosine = math.cos(phase * 2 * math.pi)
  local waxing = phase < 0.5
  for dy = -radius, radius do
    local half = math.sqrt(radius * radius - dy * dy)
    local span = math.floor(half + 0.5)
    if span > 0 then
      local x0, x1
      if waxing then
        x0 = cx + math.floor(cosine * half + 0.5)
        x1 = cx + span
      else
        x0 = cx - span
        x1 = cx + math.floor(-cosine * half + 0.5)
      end
      if x1 >= x0 then ui.rect(x0, cy + dy, x1 - x0 + 1, 1, 15, kInk) end
    end
  end
  -- The edge, or the full moon would be paper on paper and the new one would have no shape to hold
  -- the lit part. Two pixels on the big disc and one on the cell's.
  ui.circle(cx, cy, radius, 0, kInk)
  if radius >= 20 then ui.circle(cx, cy, radius - 1, 0, kInk) end
end

local function cell_of(day)
  local first = day_wday(year, month, 1)
  local week_start = time.week()
  local offset = (first - week_start) % 7
  local index = offset + day - 1
  return index % 7, math.floor(index / 7)
end

local function paint_cell(day)
  local column, row = cell_of(day)
  local x = grid_x + column * cell_w
  local y = grid_y + row * cell_h
  ui.rect(x, y, cell_w, cell_h, 15, kInk)
  if day == selected then
    ui.frame(x + 2, y + 2, cell_w - 4, cell_h - 4, 0, kInk)
    ui.frame(x + 3, y + 3, cell_w - 6, cell_h - 6, 0, kInk)
  end
  -- The number takes its line and the moon takes what is left: a cell too short for both keeps the
  -- number and leaves the moon out, which is what `docs/93` asks of a drawing that does not fit.
  local moon_radius = math.min(15, math.floor((cell_h - line4 - 4) / 2))
  if moon_radius >= 4 then
    local phase = moon_at(epoch_of_day(year, month, day)).phase
    draw_moon(x + math.floor(cell_w / 2), y + cell_h - 6 - moon_radius, moon_radius, phase)
  end
  local text = tostring(day)
  local text_width = ui.text_width(text, 4)
  local tx = x + math.floor((cell_w - text_width) / 2 + 0.5)
  local ty = y + 1
  if day == today_in_view() then
    ui.rect(tx - 4, ty, text_width + 8, line4, 0, kInk)
    ui.text(tx, ty, text, 4, 15, kInk)
  else
    ui.text(tx, ty, text, 4, 0, kInk)
  end
end

local function paint_detail_moon()
  local phase = moon_at(epoch_of_day(year, month, selected)).phase
  ui.rect(moon_x - moon_r - 3, moon_y - moon_r - 3, 2 * moon_r + 6, 2 * moon_r + 6, 15, kInk)
  draw_moon(moon_x, moon_y, moon_r, phase)
end

local function text_of(label, text, scale)
  if label == nil then return end
  label.scale = scale
  if label.text ~= text then label.text = text end
end

local function update_texts()
  local phase = moon_at(epoch_of_day(year, month, selected))
  local date = time.date(epoch_of_day(year, month, selected))

  -- The header takes the whole month and the year, and it goes down a step while the face is wide.
  local title = MONTHS[month] .. ' ' .. year
  local scale = 5
  while scale > 3 and ui.text_width(title, scale) > title_w - 8 do scale = scale - 1 end
  text_of(uiw.title, title, scale)

  local is_today = (year == today.year and month == today.month and selected == today.day)
  local words = DAYS_LONG[date.wday] .. ' ' .. selected
  if is_today then words = 'Today, ' .. words end
  text_of(uiw.date1, words, 4)
  text_of(uiw.date2, MONTHS[month] .. ' ' .. year, 3)
  text_of(uiw.phase, phase_name(phase.phase), 4)
  text_of(uiw.lit, string.format('%d%% lit', math.floor(phase.lit * 100 + 0.5)), 4)
  text_of(uiw.age, string.format('%.1f days', phase.phase * SYNODIC), 4)

  if clock_ok then
    -- After the selected day, not later the same day: a new moon at noon and a new moon at dusk are
    -- the same page, and the one that matters is the next turn of the cycle.
    local fraction, at = next_principal(epoch_of_day(year, month, selected) + 12 * 3600)
    if at ~= nil then
      local when = time.date(at)
      text_of(uiw.next, 'Next: ' .. principal_name(fraction), 3)
      text_of(uiw.next_date, string.format('%d %s, %02d:%02d', when.day, MONTH_SHORT[when.month], when.hour,
                                           when.min), 4)
    else
      text_of(uiw.next, 'Next phase', 3)
      text_of(uiw.next_date, '', 4)
    end
  else
    text_of(uiw.next, 'Clock not set', 3)
    text_of(uiw.next_date, 'Set the clock', 4)
  end
end

local function draw_page()
  for day = 1, days do paint_cell(day) end
  paint_detail_moon()
end

local function paint_all()
  -- `ui.clear` and not a paper rectangle: it is what draws the widgets that were there again
  -- (docs/30), and a label that has not changed does not paint itself.
  ui.clear(15, kInk)
  update_texts()
  draw_page()
  ui.present(kInk)
end

local function select_day(day)
  if day == selected or day < 1 or day > days then return end
  local old = selected
  selected = day
  paint_cell(old)
  paint_cell(day)
  update_texts()
  paint_detail_moon()
  save_now()
  ui.present(kInk)
end

local function set_month(new_year, new_month, new_day)
  if new_year < 1900 or new_year > 2100 then return end
  year, month = new_year, new_month
  days = days_in_month(year, month)
  selected = math.min(math.max(1, new_day or selected), days)
  paint_all()
  save_now()
end

local function previous_month()
  local new_year, new_month = add_month(year, month, -1)
  set_month(new_year, new_month, selected)
end

local function next_month()
  local new_year, new_month = add_month(year, month, 1)
  set_month(new_year, new_month, selected)
end

local function go_today()
  if year == today.year and month == today.month then
    select_day(today.day)
  else
    set_month(today.year, today.month, today.day)
  end
end

local function make_label(x, y, w, h, scale, align)
  local label = ui.label(w, h)
  if label == nil then return nil end
  label.scale = scale
  label.align = align or 'left'
  label.valign = 'middle'
  label.color = 0
  label.background = 15
  label:place(x, y)
  return label
end

local function forget_widgets()
  for _, widget in pairs(uiw) do
    if widget ~= nil then widget:release() end
  end
  uiw = {}
end

local function build_layout()
  local caps = ui.caps()
  W, H = caps.width, caps.height
  margin = math.max(8, math.floor(W * 0.022))
  line4 = ui.line_height(4)
  if line4 <= 0 then line4 = 28 end
  line3 = ui.line_height(3)
  if line3 <= 0 then line3 = 21 end

  -- Nothing on this page is touched in a fixed place: the title is a line and the month is turned
  -- with the finger, so the head is as tall as its own line and no millimetre of key is paid for it.
  header = math.max(56, ui.line_height(5))
  title_w = W - 2 * margin
  week_y = margin + header + 6
  grid_y = week_y + line4 + 4
  cell_w = math.floor((W - 2 * margin) / 7)
  grid_x = math.floor((W - 7 * cell_w) / 2)

  -- What the detail needs is counted before the grid takes its room: four lines of the body, two of
  -- the secondary ones and the air between them. The grid keeps whatever is left, square at most.
  local needed = 4 * line4 + 2 * line3 + 8
  cell_h = math.floor((H - margin - grid_y - needed) / 6)
  if cell_h > cell_w then cell_h = cell_w end
  if cell_h < 52 then cell_h = 52 end

  detail_y = grid_y + 6 * cell_h + 10
  detail_h = H - margin - detail_y

  moon_r = math.min(58, math.floor((detail_h - 12) / 2))
  if moon_r < 24 then moon_r = 24 end
  moon_x = margin + moon_r
  moon_y = detail_y + moon_r + 2
  text_x = margin + 2 * moon_r + 16
  text_w = W - text_x - margin

  forget_widgets()
  uiw.title = make_label(margin, margin, title_w, header, 5, 'center')

  for index = 1, 7 do
    local wday = ((time.week() - 1 + index - 1) % 7) + 1
    local label = make_label(grid_x + (index - 1) * cell_w, week_y, cell_w, line4, 4, 'center')
    if label ~= nil then
      label.text = DAYS_SHORT[wday]
      uiw['day' .. index] = label
    end
  end

  local left = text_x
  local top = detail_y + 4
  uiw.date1 = make_label(left, top, text_w, line4, 4, 'left')
  top = top + line4
  uiw.date2 = make_label(left, top, text_w, line3, 3, 'left')
  top = top + line3 + 2
  uiw.phase = make_label(left, top, text_w, line4, 4, 'left')
  top = top + line4 + 2
  -- The lit part and the age share one line: the width is there and the detail wins a line it does
  -- not have when the face of the disk makes every line of the body forty-four pixels.
  local half = math.floor(text_w / 2)
  uiw.lit = make_label(left, top, half, line4, 4, 'left')
  uiw.age = make_label(left + text_w - half, top, half, line4, 4, 'right')
  top = top + line4 + 2
  uiw.next = make_label(left, top, text_w, line3, 3, 'left')
  top = top + line3
  uiw.next_date = make_label(left, top, text_w, line4, 4, 'left')

  paint_all()
  -- The hole a card leaves is the page's to paint: paper first, then the primitives that fall inside
  -- the clip. The system composes the widgets on top after this.
  ui.root().on_draw = function(self)
    ui.rect(0, 0, W, H, 15, kInk)
    draw_page()
  end
end

local spots = {}
do
  local keys = button.list()
  for _, key in ipairs(keys) do spots[key.key] = key.spot end
end

function on_button(kind, held_ms, key)
  if kind ~= 'press' and kind ~= 'long' then return end
  local spot = 'centre'
  if key ~= nil and spots[key] ~= nil then spot = spots[key] end
  if kind == 'long' then
    go_today()
  elseif spot == 'up' or spot == 'left' then
    previous_month()
  elseif spot == 'down' or spot == 'right' then
    next_month()
  else
    go_today()
  end
end

function on_resize()
  build_layout()
end

function on_pause() save_now() end
function on_save() save_now() end
function on_close() save_now() end

build_layout()

local function day_at(x, y)
  if y < grid_y or y >= grid_y + 6 * cell_h or x < grid_x or x >= grid_x + 7 * cell_w then return nil end
  local column = math.floor((x - grid_x) / cell_w)
  local row = math.floor((y - grid_y) / cell_h)
  local offset = (day_wday(year, month, 1) - time.week()) % 7
  local day = row * 7 + column - offset + 1
  if day < 1 or day > days then return nil end
  return day
end

-- The gesture is the agenda's: a finger that walks sideways turns the month —left is the next one and
-- right the previous one, like the pages of a list— and one that walks up or down moves the year, which
-- is what a person does not have to count. A finger that falls still picks the day it is on.
while true do
  local gesture = touch.gesture()
  while gesture do
    local dx = gesture.dx or 0
    local dy = gesture.dy or 0
    if gesture.kind == 'drag' then
      if math.abs(dx) > 40 and math.abs(dx) > math.abs(dy) then
        if dx < 0 then next_month() else previous_month() end
      elseif math.abs(dy) > 40 then
        local new_year = year + ((dy < 0) and 1 or -1)
        if new_year >= 1900 and new_year <= 2100 then set_month(new_year, month, selected) end
      end
    elseif gesture.kind == 'tap' then
      local day = day_at(gesture.x or 0, gesture.y or 0)
      if day ~= nil then select_day(day) end
    end
    gesture = touch.gesture()
  end

  sys.delay(120):await()
end
