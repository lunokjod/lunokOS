-- **The diary of the run** (26/12/2026, the owner: *«vull unaltre botó amb un llibre. Aquesta nova vista es el diari,
-- allà s'apuntarà tot el que passa al joc»*): one page for every day of the game, the index of the days that have
-- something written, a calendar of their real dates and the missions of the run with the step they are on. The game writes the page as the run goes, and a person reads
-- it from the button left of the gear: a swipe turns the page, the two bookmarks open the index and the calendar, and
-- a date of either of them goes to the page of that day. **The entries belong to the run**, so they are in `game.txt`
-- (`diary=day|text;...`) and a new game starts with an empty book.
--
-- **The day is the one of the clock of the game** (`minimap.day`), and the real date of a day is counted from the
-- first Matins of the run (`day_at`) with the length of a day the settings have; a day without an hour of the board
-- has no date and the calendar says nothing, which is a board nobody has told where and when it is (docs/60).
--
-- **Every line says the canonical hour it happened in** (`minimap.hours`, the office that was ringing) and the day
-- that does not fit in one page goes on in the next, with the paginator of the system at its foot and the swipe
-- turning the pages before it turns the day (26/12/2026, the owner: *«un paginador "de boletes" a la part inferior
-- de la vista i el gest swipe per canviar de pàgina. A les entrades has de dir quina hora canònica era»*).
local minimap = require('minimap')

local M = {}

local kEntriesMax = 200  -- entries kept: the oldest go, so the file of the game never grows without a ceiling
local kTextMax = 96      -- what a line of the page carries without being cut
local kGap = 8
local kText = 4          -- a sentence of the page at scale 4 (2.5 mm of cap, docs/93)
local kLine = 44         -- a line of that scale on this page
local kTitle = 5         -- the number of the day is the title of the page (docs/93)
local kTitleLine = 56
local kSmall = 3
local kDotsH = 37       -- the box of the paginator of the system (docs/92 §27)

local kMonths = { 'January', 'February', 'March', 'April', 'May', 'June', 'July',
                  'August', 'September', 'October', 'November', 'December' }
local kWeekdays = { 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun' }

-- **The names the knight has heard** (26/12/2026, the owner: *«Al començar el joc, el jugador no coneix els noms dels
-- personatges. Al parlar amb ells es presenten. A partir de llavors, quan t'acostis a un personatge que ja coneixes
-- apareixerà el nom sobre el seu cap»*): the seat of every person that has said his name, in the book of the run,
-- because it is the diary that keeps what the knight knows.
M.known = {}
M.mini = nil
M.entries = {}
M.seen = {}
M.mode = 'day'
M.day = nil
M.page = 1
M.pages = nil
M.year, M.month = nil, nil
M.fresh = false
M.book = nil

local function today()
  if M.mini == nil then return 1 end
  return minimap.day(M.mini)
end

function M.day_now() return today() end

function M.new_run()
  M.entries, M.seen, M.known = {}, {}, {}
  M.mode, M.day, M.page, M.year, M.month = 'day', nil, 1, nil, nil
  M.fresh = true
end

-- **A room the knight walks into for the first time**: the page of the day says it once, with the name the room has
-- in the world (`room.name` or its role) and the underscores of the generator in spaces. The first room of a new run
-- is the line the book opens with, and the rest are the places of the dungeon as they are found.
function M.place(world, seed, room_id)
  if world == nil or seed == nil or room_id == nil then return end
  local stamp = 'place:' .. tostring(seed) .. ':' .. tostring(room_id)
  if M.seen[stamp] then return end
  M.seen[stamp] = true
  local room = (world.rooms ~= nil) and world.rooms[room_id] or nil
  local name = tostring((room ~= nil and (room.name or room.role)) or 'room'):gsub('_', ' ')
  if M.fresh then
    M.fresh = false
    M.note('The journey begins in the ' .. name .. '.')
    return
  end
  local text = 'You discovered the ' .. name .. '.'
  for i = 1, #M.entries do
    if M.entries[i].text == text then return end
  end
  M.note(text)
end

-- **What the game writes**: a sentence of the day the run is in. A `key` is the sign of something that is written
-- once —the same room, the same person in the same day— so the book is not a list of the steps of the knight.
function M.note(text, key)
  if text == nil or text == '' then return false end
  local day = today()
  if key ~= nil then
    local stamp = tostring(key) .. '@' .. tostring(day)
    if M.seen[stamp] then return false end
    M.seen[stamp] = true
  end
  -- **The canonical hour of the board** is what the page says of every line: it is not an invented time of the day,
  -- it is the office that is ringing (`minimap.hour`, 1..8), and a board without one writes no hour at all.
  local hour = (M.mini ~= nil and M.mini.hour ~= nil and M.mini.hour > 0) and M.mini.hour or nil
  local row = tostring(text):gsub('[;|\n\r]', ','):sub(1, kTextMax)
  -- **The same sentence the same day is written once** (28/12/2026): the marks of `seen` live in memory and are
  -- gone when a save comes back, so the same person spoken to again wrote his line twice (docs/30).
  for i = #M.entries, 1, -1 do
    if M.entries[i].day == day and M.entries[i].text == row then return false end
  end
  M.entries[#M.entries + 1] = { day = day, hour = hour, text = row }
  while #M.entries > kEntriesMax do table.remove(M.entries, 1) end
  return true
end

-- **One row of the file** is `day|hour|text`, and a row written before the hour was said is `day|text`: the hour is
-- read only when it is there, so the pages of an old save keep their sentences and lose no line.
-- **The name of a person, learned**: the seat of a person is `e.uid`; the first time the knight speaks with him the
-- name is written in the book and from then on it is read over his head. A person without a name has nothing to
-- learn.
function M.learn(e)
  if e == nil or e.name == nil or e.name == '' or e.uid == nil then return false end
  if M.known[e.uid] then return false end
  M.known[e.uid] = true
  e.known = true
  return true
end

function M.knows(e)
  if e == nil then return false end
  local uid = e.uid
  return uid ~= nil and M.known[uid] == true
end

function M.save_line()
  local rows = {}
  for i = 1, #M.entries do
    local e = M.entries[i]
    if e.hour ~= nil then
      rows[i] = tostring(e.day) .. '|' .. tostring(e.hour) .. '|' .. e.text
    else
      rows[i] = tostring(e.day) .. '|' .. e.text
    end
  end
  local seats = {}
  for uid in pairs(M.known) do seats[#seats + 1] = tostring(uid) end
  table.sort(seats)
  return 'diary=' .. table.concat(rows, ';') .. '\nknown=' .. table.concat(seats, ',')
end

-- **The shape of the book as a person left it** (28/12/2026): the tab, the day and the page travel in the `state`
-- session of the page with the rest of the view (docs/30).
function M.shape()
  return tostring(M.mode or 'day') .. '|' .. tostring(M.day or '') .. '|' .. tostring(M.page or 1) .. '|' ..
    tostring(M.year or '') .. '|' .. tostring(M.month or '')
end

function M.restore(text)
  local mode, day, page, year, month = tostring(text or ''):match('^(%a+)|(%d*)|(%d+)|(%d*)|(%d*)$')
  if mode == 'day' or mode == 'index' or mode == 'calendar' or mode == 'missions' then M.mode = mode end
  if tonumber(day) ~= nil then M.day = tonumber(day) end
  if tonumber(page) ~= nil and tonumber(page) >= 1 then M.page = tonumber(page) end
  if tonumber(year) ~= nil then M.year = tonumber(year) end
  if tonumber(month) ~= nil then M.month = tonumber(month) end
end

function M.load_save(v)
  M.entries, M.seen, M.page, M.known = {}, {}, 1, {}
  if v == nil then return end
  for uid in tostring(v.known or ''):gmatch('[^,]+') do M.known[uid] = true end
  for row in tostring(v.diary or ''):gmatch('[^;]+') do
    local day, hour, text = row:match('^(%d+)|(%d+)|(.+)$')
    if day == nil then day, text = row:match('^(%d+)|(.+)$') end
    local number = tonumber(day)
    if number ~= nil and text ~= nil and text ~= '' then
      M.entries[#M.entries + 1] = { day = number, hour = tonumber(hour), text = text }
    end
  end
end

-- **The days that have something written**, oldest first: the pages of the book and the rows of the index.
function M.days()
  local out, seen = {}, {}
  for i = 1, #M.entries do
    local day = M.entries[i].day
    if not seen[day] then seen[day] = true; out[#out + 1] = day end
  end
  table.sort(out)
  return out
end

-- **The line of a page**: the hour of the office in front of the sentence it belongs to, in the words the clock of
-- the game uses (`minimap.hours`), because a diary that says when is worth more than one that only says what.
function M.text_of(entry)
  if entry == nil then return '' end
  local hour = (entry.hour ~= nil) and minimap.hours[entry.hour] or nil
  if hour == nil then return entry.text end
  return hour .. ': ' .. entry.text
end

local function entries_of(day)
  local out = {}
  for i = 1, #M.entries do
    if M.entries[i].day == day then out[#out + 1] = M.entries[i] end
  end
  return out
end

-- **The pages of a day**: the sentences of that day as far as the paper reaches, one page after another, measured
-- with the same breaking a `label` draws. A day that fits is one page and the paginator of the system draws no ball
-- at all (docs/30); a day that does not fit goes on in the pages that come after it.
function M.pages_of(day, wide, top, foot)
  local rows = entries_of(day)
  local pages = { {} }
  local used = top
  for i = 1, #rows do
    local text = M.text_of(rows[i])
    local height = ui.wrap_height(text, wide, kText, 0) or kLine
    if #pages[#pages] > 0 and used + height > foot then
      pages[#pages + 1] = {}
      used = top
    end
    local page = pages[#pages]
    page[#page + 1] = { text = text, height = height }
    used = used + height + kGap
  end
  return pages
end

-- **The real date of a day of the game**: the clock of the run counts its days from `day_at`, the first Matins, so a
-- day of the book is the date of `day_at` plus as many days as the game has counted, in the person's own time.
local function date_of(day)
  if M.mini == nil or M.mini.day_at == nil or M.mini.day_at <= 0 then return nil end
  -- `day_at` and the hours are milliseconds, as the clock of the run counts them, and `time.date` takes seconds.
  local cycle = (minimap.day_hours or 3) * 3600 * 1000
  return time.date((M.mini.day_at + (day - 1) * cycle) // 1000)
end

local function long_of(day)
  local date = date_of(day)
  if date == nil then return '' end
  return string.format('%d %s %d', date.day, kMonths[date.month] or '', date.year)
end

local function short_of(day)
  local date = date_of(day)
  if date == nil then return '' end
  return string.format('%d %s', date.day, (kMonths[date.month] or ''):sub(1, 3))
end

-- The widgets of the page, rebuilt whole when the mode or the day changes: the app hands its own `release` and
-- `keep` at `open`, so the book is a page of the app like any other (docs/30).
local release_page, keep_widget, present_page = nil, nil, nil

local function again()
  if release_page == nil then return end
  release_page()
  M.show(keep_widget, M.mini, M.W, M.H, M.margin)
  if present_page ~= nil then present_page() end
end

local function page_label(text, x, y, w, h, scale, align, valign)
  local label = ui.label(w, h)
  if label == nil then return nil end
  label.text = text
  label.scale = scale or kText
  label.align, label.valign = align or 'left', valign or 'middle'
  label.color, label.background = 0, 15
  label:place(x, y)
  return label
end

local function show_header(keep, mini, W, margin, title, on_back)
  local back = ui.button(mini.button_w, mini.button_h)
  if back ~= nil then
    back.framed = false
    back.background = 15
    back.color = 0
    back.icon = 'back'
    back.on_click = on_back
    back:place(margin, margin)
    keep(back)
  end
  local wide = W - 2 * margin - mini.button_w - mini.gap
  if wide < 1 then wide = 1 end
  local words = page_label(title, margin + mini.button_w + mini.gap, margin, wide, mini.button_h, 4)
  if words ~= nil then keep(words) end
  return margin + mini.button_h + kGap
end

-- **The three bookmarks**: the index of the days, the calendar of their real dates and the missions of the run, each
-- one a button of nine millimetres, and the one of the page that is open is the primary door (docs/93). The first two
-- share a row; the missions have theirs whole, because a word of eight letters does not fit in a third of the paper
-- at the scale a person reads (docs/93).
local function show_bookmarks(keep, mini, W, margin, y)
  local wide = (W - 2 * margin - kGap) // 2
  local function one(text, mode, x, w, top)
    local key = ui.button(w, mini.button_h)
    if key == nil then return end
    key.background = 15
    key.border = 0
    key.color = 0
    key.scale = 4
    key.title = text
    key.primary = (M.mode == mode)
    key.on_click = function()
      M.mode = mode
      if mode == 'calendar' then M.year, M.month = nil, nil end
      if mode == 'missions' then M.page = 1 end
      again()
    end
    key:place(x, top)
    keep(key)
  end
  one('Index', 'index', margin, wide, y)
  one('Calendar', 'calendar', margin + wide + kGap, wide, y)
  y = y + mini.button_h + kGap
  one('Missions', 'missions', margin, W - 2 * margin, y)
  return y + mini.button_h + kGap
end

-- **The pages of the lines of a section**: the sentences of the day or of the missions, one page after another,
-- and the paginator of the system at the foot (docs/92 §27).
local function draw_pages(keep, W, H, margin, y, pages)
  local wide = W - 2 * margin
  M.pages = pages
  if M.page == nil or M.page < 1 then M.page = 1 end
  if M.page > #pages then M.page = #pages end
  local body = pages[M.page]
  for i = 1, #body do
    local line = page_label(body[i].text, margin, y, wide, body[i].height, kText, 'left', 'top')
    if line == nil then break end
    line.lines = 0
    keep(line)
    y = y + body[i].height + kGap
  end
  local dots = ui.dots(wide, kDotsH)
  if dots ~= nil then
    dots.pages, dots.current = #pages, M.page
    dots.level, dots.background = 0, 15
    dots:place(margin, H - margin - kDotsH)
    keep(dots)
  end
end

local function show_day(keep, mini, W, H, margin, y)
  local day = M.day or today()
  local heading = page_label('Day ' .. tostring(day), margin, y, W - 2 * margin, kTitleLine, kTitle)
  if heading ~= nil then keep(heading) end
  y = y + kTitleLine + kGap
  local words = long_of(day)
  if words ~= '' then
    local when = page_label(words, margin, y, W - 2 * margin, kLine, kText)
    if when ~= nil then keep(when) end
    y = y + kLine + kGap
  end
  local wide = W - 2 * margin
  local foot = H - margin - kDotsH - kGap
  draw_pages(keep, W, H, margin, y, M.pages_of(day, wide, y, foot))
end

-- **The missions of the run** (30/12/2026, the owner: *«Crea sección nueva al diario, la lista de misiones (marcadas
-- como completadas o no), el pas actual i els passos que queden para completarla»*): a sentence for every mission
-- with the mark of done or not, the step it is on and the steps that are left, wrapped and put into pages as the
-- entries of a day are. The module of the missions is asked here and not at the top of the file, because that
-- module asks the diary for its notes and the two would take each other by the neck.
function M.mission_pages(wide, top, foot)
  local rows = {}
  local ok, kMissions = pcall(require, 'missions')
  local list = (ok and kMissions ~= nil and kMissions.list ~= nil) and kMissions.list() or {}
  for i = 1, #list do
    local m = list[i]
    rows[#rows + 1] = tostring(m.title or 'A mission of the valley') ..
      ((m.state == 'done') and ' is done.' or ' is not done.')
    local steps = (kMissions.steps ~= nil) and kMissions.steps(m) or {}
    local now, left = nil, {}
    for s = 1, #steps do
      if not steps[s].done then
        if now == nil then now = steps[s].text else left[#left + 1] = steps[s].text end
      end
    end
    if now ~= nil then
      rows[#rows + 1] = 'Now: ' .. now
      for s = 1, #left do rows[#rows + 1] = '- ' .. left[s] end
    elseif #steps > 0 then
      rows[#rows + 1] = 'Nothing is left to do.'
    elseif m.title == nil and m.state ~= 'done' then
      -- **A mission of a room not walked into yet is only its state in the save** (30/12/2026): the title and the
      -- steps are known when its room is built, so the page says what it can and no more; one already done says no
      -- word about walking into its room (31/12/2026).
      rows[#rows + 1] = 'Walk into its room to see what is asked.'
    end
  end
  if #rows == 0 then rows[1] = 'There is no mission yet.' end
  local pages = { {} }
  local used = top
  for i = 1, #rows do
    local height = ui.wrap_height(rows[i], wide, kText, 0) or kLine
    if #pages[#pages] > 0 and used + height > foot then
      pages[#pages + 1] = {}
      used = top
    end
    local page = pages[#pages]
    page[#page + 1] = { text = rows[i], height = height }
    used = used + height + kGap
  end
  return pages
end

local function show_missions(keep, mini, W, H, margin, y)
  local heading = page_label('Missions', margin, y, W - 2 * margin, kTitleLine, kTitle)
  if heading ~= nil then keep(heading) end
  y = y + kTitleLine + kGap
  local wide = W - 2 * margin
  local foot = H - margin - kDotsH - kGap
  draw_pages(keep, W, H, margin, y, M.mission_pages(wide, y, foot))
end

-- **The page of a book** (30/12/2026, the owner: *«Els llibres es poden llegir (al fer "read" es va a una pantalla amb
-- aspecte de llibre i es poden passar pàgines)»*): the leaf of the book and not a page of the diary — the double rule
-- of the cover, the spine at the left, the title at the head in the face of a book (`kTitle`, scale 5), the passage
-- of the leaf and, at the foot, the number of the page ('Page 2 of 5', the secondary line of scale 3) over the
-- paginator of the system. The swipe turns the leaf.
-- **The rules of the cover and the spine** are the decorative line of docs/93 (1 to 2 px, the one measure counted
-- in pixels); the spine sits 16 px (1.7 mm) inside the left edge, where a cover hinges.
local function book_frame(x, y, w, h)
  ui.rect(x, y, w, 2, 0)
  ui.rect(x, y + h - 2, w, 2, 0)
  ui.rect(x, y, 2, h, 0)
  ui.rect(x + w - 2, y, 2, h, 0)
  -- **The spine**: the line of the hinge inside the left edge, and the second rule of the cover behind it.
  ui.rect(x + 8, y, 2, h, 0)
  ui.rect(x + 16, y + 8, 2, h - 16, 0)
end

local function show_book(keep, mini, W, H, margin, y)
  local book = M.book
  if book == nil then return end
  local fx, fy = margin, y + kGap
  local fw, fh = W - 2 * margin, H - margin - fy
  if fw < 80 or fh < 200 then return end
  book_frame(fx, fy, fw, fh)
  -- **The leaf in millimetres** (docs/93): 28 px (3 mm) from the cover to the words, 16 px (1.7 mm) of head, and
  -- the line of the page at scale 3 in 30 px (3.3 mm), 46 px (5 mm) above the paginator of the system.
  local inner_x, wide = fx + 28, fw - 44
  local texts = book.pages or {}
  local pages = {}
  for i = 1, #texts do
    pages[i] = { { text = texts[i], height = ui.wrap_height(texts[i], wide, kText, 0) or kLine } }
  end
  if #pages == 0 then pages[1] = {} end
  M.pages = pages
  if M.page == nil or M.page < 1 then M.page = 1 end
  if M.page > #pages then M.page = #pages end
  -- **The title of the book in the face of a book** (scale 5): a long one takes two lines of the head instead of
  -- being cut at the right edge of the leaf.
  local title = book.title or 'A book'
  local title_h = kTitleLine
  local need = ui.wrap_height ~= nil and ui.wrap_height(title, wide, kTitle, 0) or nil
  if need ~= nil and need > title_h then title_h = need end
  local heading = page_label(title, inner_x, fy + 16, wide, title_h, kTitle, 'left', 'top')
  if heading ~= nil then
    heading.lines = 0
    keep(heading)
  end
  local top = fy + 16 + title_h + kGap
  local marks = page_label('Page ' .. tostring(M.page) .. ' of ' .. tostring(#pages), inner_x,
    fy + fh - kDotsH - 46, wide, 30, kSmall)
  if marks ~= nil then keep(marks) end
  local dots = ui.dots(wide, kDotsH)
  if dots ~= nil then
    dots.pages, dots.current = #pages, M.page
    dots.level, dots.background = 0, 15
    dots:place(inner_x, fy + fh - kDotsH - 10)
    keep(dots)
  end
  local body = pages[M.page]
  for i = 1, #body do
    local line = page_label(body[i].text, inner_x, top, wide, body[i].height, kText, 'left', 'top')
    if line == nil then break end
    line.lines = 0
    keep(line)
    top = top + body[i].height + kGap
  end
end

-- **Opening a book**: the book is a section of the diary, so the page that reads it is the page of the diary.
function M.open_book(book)
  if book == nil then return false end
  M.book, M.mode, M.page = book, 'book', 1
  return true
end

local function show_index(keep, mini, W, H, margin, y)
  local days = M.days()
  local list = ui.list(W - 2 * margin, H - margin - y)
  if list == nil then return end
  list.row_height = mini.button_h
  list:place(margin, y)
  keep(list)
  for i = #days, 1, -1 do
    local day = days[i]
    local entry = ui.list_entry(W - 2 * margin, mini.button_h)
    if entry ~= nil then
      local mid = (mini.button_h - kLine) // 2
      local name = page_label('Day ' .. tostring(day), 12, mid, W - 2 * margin - 150, kLine, kText)
      if name ~= nil then entry:add(name) end
      local when = page_label(short_of(day), W - 2 * margin - 140, mid, 128, kLine, kSmall, 'right')
      if when ~= nil then entry:add(when) end
      entry.on_click = function()
        M.day, M.mode, M.page = day, 'day', 1
        again()
      end
      list:add(entry)
    end
  end
end

local function find_day(year, month, day)
  local days = M.days()
  for i = 1, #days do
    local date = date_of(days[i])
    if date ~= nil and date.year == year and date.month == month and date.day == day then return days[i] end
  end
  return nil
end

local function show_calendar(keep, mini, W, H, margin, y)
  local day = M.day or today()
  local date = date_of(day)
  local now = time.date()
  if M.year == nil or M.month == nil then
    if date ~= nil then M.year, M.month = date.year, date.month else M.year, M.month = now.year, now.month end
  end
  local marks = {}
  local days = M.days()
  for i = 1, #days do
    local d = date_of(days[i])
    if d ~= nil and d.year == M.year and d.month == M.month then marks[#marks + 1] = d.day end
  end
  local calendar = ui.month(W - 2 * margin, H - margin - y)
  if calendar == nil then return end
  calendar.year, calendar.month = M.year, M.month
  calendar.weekdays = kWeekdays
  calendar.marks = marks
  calendar.today = (now.year == M.year and now.month == M.month) and now.day or 0
  calendar.selected = (date ~= nil and date.year == M.year and date.month == M.month) and date.day or 0
  calendar.on_pick = function(_, picked)
    local found = find_day(M.year, M.month, picked)
    if found ~= nil then M.day, M.mode, M.page = found, 'day', 1; again() end
  end
  calendar:place(margin, y)
  keep(calendar)
end

function M.show(keep, mini, W, H, margin)
  ui.clear(15)
  local on_back = function()
    if M.mode == 'day' or M.mode == 'book' then
      mini.close_diary = true
    else
      M.mode = 'day'
      again()
    end
  end
  local top = show_header(keep, mini, W, margin, 'Diary', on_back)
  -- **A book is read alone**: its pages carry no bookmark of the diary over them.
  local y = top
  if M.mode ~= 'book' then y = show_bookmarks(keep, mini, W, margin, top) end
  if M.mode == 'index' then
    show_index(keep, mini, W, H, margin, y)
  elseif M.mode == 'calendar' then
    show_calendar(keep, mini, W, H, margin, y)
  elseif M.mode == 'missions' then
    show_missions(keep, mini, W, H, margin, y)
  elseif M.mode == 'book' then
    show_book(keep, mini, W, H, margin, y)
  else
    show_day(keep, mini, W, H, margin, y)
  end
end

-- **A swipe turns what the mode reads**: the page of the day, or the month of the calendar. To the left is what
-- comes next and to the right what came before, like the pages of a list of this system (docs/30).
local function swipe(step)
  if M.mode == 'day' then
    -- **First the pages of the day that is open**, and the day only turns when there is no page left in the way.
    local total = (M.pages ~= nil) and #M.pages or 1
    local page = M.page or 1
    if step > 0 and page < total then M.page = page + 1; again() return end
    if step < 0 and page > 1 then M.page = page - 1; again() return end
    local days = M.days()
    if #days == 0 then return end
    local at = 1
    for i = 1, #days do
      if days[i] == (M.day or today()) then at = i end
    end
    local next_at = at + step
    if next_at < 1 or next_at > #days then return end
    M.day, M.page = days[next_at], 1
    again()
  elseif M.mode == 'missions' then
    local total = (M.pages ~= nil) and #M.pages or 1
    local page = M.page or 1
    if step > 0 and page < total then M.page = page + 1; again() return end
    if step < 0 and page > 1 then M.page = page - 1; again() return end
  elseif M.mode == 'book' then
    local total = (M.pages ~= nil) and #M.pages or 1
    local page = M.page or 1
    if step > 0 and page < total then M.page = page + 1; again() return end
    if step < 0 and page > 1 then M.page = page - 1; again() return end
  elseif M.mode == 'calendar' then
    local month = (M.month or 1) + step
    local year = M.year or 2000
    if month < 1 then month, year = 12, year - 1 end
    if month > 12 then month, year = 1, year + 1 end
    M.year, M.month = year, month
    again()
  end
end

function M.open(mini, W, H, margin, keep, save, fast, wait, release, quiet, probe, state)
  release_page, keep_widget = release, keep
  present_page = function()
    ui.present(fast)
    if wait ~= nil then wait() end
  end
  M.mini, M.margin = mini, margin
  release()
  local caps = ui.caps()
  if caps ~= nil then W, H = caps.width, caps.height end
  M.W, M.H = W, H
  mini.diary_view = true
  local days = M.days()
  if M.mode ~= 'day' and M.mode ~= 'index' and M.mode ~= 'calendar' and M.mode ~= 'missions' and
     not (M.mode == 'book' and M.book ~= nil) then
    M.mode = 'day'
  end
  if M.page == nil or M.page < 1 then M.page = 1 end
  if M.day == nil and #days > 0 then M.day = days[#days] end
  save()
  M.show(keep, mini, W, H, margin)
  if quiet then
    ui.forget_damage()
    if probe then console.print('[dungeon_o_clock] quiet return: the page is composed and not presented') end
  else
    ui.present(fast)
    wait()
  end
  return W, H
end

function M.close(mini, save, build, sync, show)
  mini.diary_view = false
  release_page, keep_widget, present_page = nil, nil, nil
  if M.mode == 'book' then M.mode, M.book, M.page = 'day', nil, 1 end
  save()
  build()
  sync()
  show()
end

-- **The gesture of the finger**, which the app hands here from the loop of its page: a drag of more than forty
-- pixels that is more sideways than tall is a swipe of the book (the same measure the other pages of this system
-- use, docs/30).
function M.drag(gesture)
  if gesture == nil then return end
  local dx, dy = gesture.dx or 0, gesture.dy or 0
  if math.abs(dx) > 40 and math.abs(dx) > math.abs(dy) then
    swipe((dx < 0) and 1 or -1)
  end
end

return M
