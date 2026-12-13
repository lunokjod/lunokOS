-- agenda: **a perpetual calendar with events** (0.189.171, a port of `data/app/Agenda` from the paper project).
--
-- **THE INTERFACE IS THE ORIGINAL'S** (the owner: *«Bring the agenda, remember... all EXACTLY THE SAME, but with our
-- UI controls and our system calls»*): the MONTH on one screen and THE DAY of the month on another.
--
--   THE MONTH   the system calendar (`ui.month`) with the days that hold something **marked with a dot** and today with
--               its own frame, and the month and the year written above. A finger picks a day and the day opens; a finger that walks
--               sideways turns the MONTH and one that walks up and down moves the YEAR, because a year is twelve turns of a month and
--               nobody has to count them. **The system control walks the days with the arrows and picks with the centre**
--               (0.75.0); the sideways gesture is read by this page, because a gesture never reaches the tree of controls
--               and what is not taken here is a gesture that does nothing (docs/30).
--
--   THE DAY     the written date, the events OF THAT DAY in a list —the hour, `all day` or the range, and what it is, in the order
--               of the clock and the day with no hour first—, **the back arrow at the top left and the New at the top on the
--               right** —the two system marks, `back` and `plus`, 1.1.46—, and below the two keys of what is done with
--               the chosen event: Change and Delete. The row a finger marks is the one they act on, and the line below the
--               list says what is there: its note and whether it repeats.
--
--   THE FORM    a name, a note, the date, the hour and the minute, how long and how often, plus `All day` for the day with no
--               hour. **The two boxes are the only thing typed** and everything else is picked (`ui.selector` with the
--               system drop-down, `ui.picker`), so there is almost nothing to validate: an hour of 24 does not
--               exist because the list ends at 23. **And the date is picked on the calendar**: `Date` goes to the month with the day
--               of the form picked, and a finger on a day goes back to the form.
--
-- **WHERE THE EVENTS LIVE, WHICH IS THE OWNER'S DECISION OF THE 7**: in the app's ground (`fs.data`), which is what the system picks
-- —the card if there is one and the flash if not—, and the file is text, one line per event (docs/30, docs/70). **And where it is is said on the
-- screen**, because it is the difference between an event that survives the next firmware load and one that does not.
--
-- **AND THE ALARM, WHICH IS THE OTHER DECISION OF THE OWNER OF THE 7**: a promise is kept with the device on or asleep and **is not kept
-- with the device off** (the rule of 3 October: switching off arms nothing). So **the next event, exactly
-- one** —`alarm.at`— and what is too far away for a single promise is promised **in stages**, as the `Clock` does: a
-- link reaches as far as a promise reaches (`alarm.caps().max`) and, when it falls, the hook arms the next one.
-- **And what rings is done inside the hook** (the lesson of 0.189.145): a promise calls `on_alarm` and the app may be a
-- window, so the hook arms the next alarm and leaves said which event has rung; the page's turn opens the day.
-- **The original opened a system alarm card and here there is no channel at all** (`ui.notification_bar` is a control that the
-- page paints and not a kernel alarm, docs/30): what the alarm does is **open the page on the event's day**, which is what the
-- card did when touched (docs/30, docs/45).

-- ============================================================== the sizes of the paper project
--
-- They are asked in pixels and not in steps because the two faces of this system do not make the same line: the paper project
-- had `small` 33, `body` 43 and `title` 57 (docs/30, docs/92).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end

  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 8 then scale = 8 end

  return scale
end

local kSmall = scale_for(33)
local kBody = scale_for(43)
local kTitle = scale_for(57)

local function line(scale)
  return scale * ui.line_height(1)
end

local INK, PAPER = 0, 15
local MARGIN, GAP = 20, 10

-- **The names of the months and the days belong to the app** and not to the kernel (a language is not the kernel's, docs/30): the ones of the glass
-- of this system are the English ones. The system calendar wants seven short ones **from Monday to Sunday** and turns the first
-- column with `time.week()` (docs/30), and the date text wants Sunday at zero, which is how the clock counts.
local MONTHS = { 'January', 'February', 'March', 'April', 'May', 'June', 'July', 'August', 'September', 'October',
                 'November', 'December' }
local DAY_NAMES = { 'Sunday', 'Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday' }
local DAY_SHORT = { 'Sun', 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat' }
local MONTH_SHORT = { 'Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec' }
local WEEKDAYS = { 'Mo', 'Tu', 'We', 'Th', 'Fr', 'Sa', 'Su' }
local REPEAT_NAMES = { 'once', 'every day', 'every week', 'every month', 'every quarter', 'every year' }

-- **How many events fit on a day screen**: it is the number of the paper project and not a taste —what does not fit is COUNTED
-- and said on the line below— (docs/45).
local MaxRows = 8

-- **The keyboard band makes four rows of sixty-four pixels** (256, docs/30), and `kb:height()` does not say it until the
-- band is on the glass: the form has to be made for the view that will be left **before** the keyboard is there, or the first
-- box that opens makes half of the rows disappear. The number is measured the first time the view shrinks and
-- it stays for the rest of the power-on.
local kBandHeight = 256
local band_h = 0

-- The years the swipe may reach. 2000 is where this app's calendar counts from and 2059 keeps the span inside what one count
-- of a month can carry; what falls outside is refused instead of invented, and the swipe stops at the edge.
local FirstYear, LastYear = 2000, 2059

-- The options of the fields that are picked: the hours, the minutes, the lengths and the repeats. The day is not one of them
-- —it is the one a finger touches on the calendar—.
local HOURS, MINUTES = {}, {}
for i = 0, 23 do HOURS[i + 1] = string.format('%02d', i) end
for i = 0, 59 do MINUTES[i + 1] = string.format('%02d', i) end

-- **The length is a single field and not two hours** (the owner, 26/10: *«lengths of up to 9h:30»*): the end is the start plus
-- this, and zero is «no end», which is an event that is a moment. The midnight rule is what the day can hold, and a start
-- late enough that `start + this` would cross midnight is refused and said.
local LENGTHS = { 0, 15, 30, 45, 60, 90, 120, 180, 240, 480, 570 }
local LENGTH_NAMES = { 'no end', '15 min', '30 min', '45 min', '1 hour', '1h 30', '2 hours', '3 hours', '4 hours',
                       '8 hours', '9h 30' }

-- ============================================================== the module and the file

-- **The data module is a file of the app** (`require` reads the app folder, docs/30) and knows nothing of the screen.
local agenda = nil
do
  local ok, module = pcall(require, 'events')
  -- **A module that is not there is half an app, and half an app is worse than one that says why**: without this the first call that
  -- needs the calendar would blow up with an «attempt to index a nil value» that says nothing of the missing file.
  if not ok or type(module) ~= 'table' then
    console.print('agenda: this app needs its own module: events.lua (' .. tostring(module) .. ')')
    return
  end
  agenda = module
end

local file_ok, agenda_file = pcall(fs.data, agenda.File)
if not file_ok or type(agenda_file) ~= 'string' or agenda_file == '' then
  console.print('agenda: there is no ground for the file of the events')
  return
end

-- ============================================================== what the page is (docs/30 § the `state` session)

local kStateBytes = 1024
local kLayout = 'v1'   -- bumped when a control is renamed or the page changes shape

local state = nil      -- the block: asked once and kept for the life of the app

local function the_state()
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

-- **The code that saves and restores is the same in every app**, with the keys of this one added to the same list
-- (docs/30): the five of the format and the ones this page has —which screen, which day, which month the calendar was
-- showing, which event the form is writing and what the fields hold—, because coming back to a page with the form empty is
-- losing what someone was writing. It is the same format of one thing per line as the calculator's history.
local function save_state(now)
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'focus', 'page', 'tab', 'scroll', 'marked', 'day', 'y', 'mo', 'editing', 'hour', 'min',
                         'len', 'rep', 'formy', 'formmo', 'formd' }) do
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
  for one in body:gmatch('[^\n]+') do
    if first then
      first = false
      if one ~= kLayout then return nil end
    elseif one:sub(1, 6) == 'check:' then
      local name, value = one:match('^check:([^=]+)=(%d)$')
      if name ~= nil then now.check[name] = (value == '1') end
    elseif one:sub(1, 5) == 'text:' then
      local name, value = one:match('^text:([^=]+)=(.*)$')
      if name ~= nil then now.text[name] = unescape(value) end
    else
      local key, value = one:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end
  return now
end

-- ============================================================== the state of the page

local page_ = 1        -- 1 the month, 2 the day, 3 the form
local day_ = 0         -- the day of the day screen
local seenY_, seenMo_ = 0, 0
local marked_ = -1     -- the row a finger marked, zero being the first one
local editing_ = 0     -- the line of the event the form is changing
local hint_ = ''       -- what the last attempt said
local title_, note_ = '', ''
local hour_pick_, min_pick_, len_pick_, rep_pick_ = 0, 1, 1, 1
local all_day_ = false
local lenTouched_, editEnd_ = false, nil
local formY_, formMo_, formD_ = 0, 0, 0
local picking_ = false -- true while the month is the date picker of the form

-- read from the file and from the clock at every mount
local events_ = {}
local bad_ = 0
local problem_ = ''
local armed_ = 0
local armedAt_ = nil    -- the occurrence the alarm will ring at, `{ y, mo, d }`, and not the event's first day
local why_ = ''
local remindAt_ = nil   -- the occurrence that rang, while the turn that opens it has not come
local dayRows_ = {}

-- The controls of the screen that is on the glass, so `paint()` can say their words again.
local wid, hei = 0, 0
local screen = nil
local monthTitle, remindLine, monthHint1, monthHint2, cal = nil, nil, nil, nil, nil
local selected_ = 0     -- the day the month page points at: the one that was opened, or today
local dayTitle, dayHint1, dayHint2, dayList = nil, nil, nil, nil
local dayTitleRoom = 0   -- the width the date has between the two keys of the head of the day
local newBtn, changeBtn, deleteBtn, backBtn = nil, nil, nil, nil
local titleBox, noteBox, allDayChk, dateBtn, saveBtn, cancelBtn = nil, nil, nil, nil, nil, nil
local hourSel, minSel, lenSel, repSel = nil, nil, nil, nil
local rowEntries_ = {}   -- the entries of the day's list, to move the mark without building the page again
local card = nil         -- the drop-down card of a field, while it is on the page
local card_field = nil   -- the field that opened it, which is the one `choosing` has to be taken off
-- **What a control has asked for and the thread has not done yet**: a card opened inside the tap that asked for it takes the same
-- tap, and the system finishes writing the field *after* the hook —so a card put up there is painted over by it—. The wish
-- is left here and the loop does it a turn later (docs/30, docs/45).
local wanted_ = nil

-- forward declarations: the screens call each other and the hooks are called by the system
local paint, open_month, open_day, open_form, save_form, shape_state

-- ============================================================== small words

-- **A text of two lines, cut where it fits** (the original's `wrap = true`, that a `ui.label` of this system does not have):
-- the break is the last word that fits and what does not fit in two lines is the label's business —it ends it with dots—.
local function two_lines(text, width, scale)
  if ui.text_width(text, scale) <= width then return text, '' end

  local cut = nil
  local at = 1
  while true do
    local space = text:find(' ', at, true)
    if space == nil then break end
    if ui.text_width(text:sub(1, space - 1), scale) > width then break end
    cut = space
    at = space + 1
  end
  if cut == nil then return text, '' end
  return text:sub(1, cut - 1), text:sub(cut + 1)
end

--- **A date that fits on the glass**: the long names are the ones of the original and a glass that cannot hold them gets the
-- short ones instead of a sentence that ends in three dots, because a date cut in half is worse than a short date
-- (docs/45).
local function date_text(w, mo, d, scale, with_year, room)
  local index = (agenda.weekdayOf(w, mo, d) or 0) + 1
  local text = string.format('%s %d %s %04d', DAY_NAMES[index] or '?', d, MONTHS[mo] or '?', w)
  if with_year == false then text = string.format('%s %d %s', DAY_NAMES[index] or '?', d, MONTHS[mo] or '?') end
  if room == nil or room <= 0 then room = wid - 2 * MARGIN end
  if ui.text_width(text, scale) <= room then return text end

  -- **And if the whole name does not fit, it drops one step and not two** (1.1.46): the head of the day is two keys wide, and the
  -- short one with the year still did not fit and was left as `Wed 12 ...`, which says neither the month nor anything. What is tried is the short
  -- one with the year and, if it still does not fit, the short one and nothing more: a day of a month the page has just shown does not need the number
  -- of the year to be read (docs/30, docs/45).
  local short = string.format('%s %d %s', DAY_SHORT[index] or '?', d, MONTH_SHORT[mo] or '?')
  if with_year ~= false then
    local with = short .. string.format(' %04d', w)
    if ui.text_width(with, scale) <= room then return with end
  end
  return short
end

local function make_label(width, height, text, scale, align)
  local one = ui.label(width, height)
  if one == nil then return nil end
  one.text = text
  one.scale = scale
  one.align = align or 'left'
  one.color = INK
  one.background = PAPER
  return one
end

--- Today's day, if the month on the glass is the month of today.
local function today_in(y, mo)
  local now = time.date()
  if now == nil or now.year == nil or now.day == nil then return 0 end
  if now.year ~= y or now.month ~= mo then return 0 end
  return now.day
end

--- **Where the file is and how much is in it**, which is the line below the calendar when there is nothing else to say.
--
-- The volume is said by the system (`fs.mounts()`, the card or the flash) and not the app: here the app does not choose where it writes —its ground
-- is its own and the system decides the volume— and what it has to be able to say is where it is (docs/30, docs/70).
local function where_text()
  local volume = 'flash'
  local ok, mounts = pcall(fs.mounts)
  if ok and type(mounts) == 'table' then
    local best = 0
    for _, one in ipairs(mounts) do
      if type(one) == 'table' and type(one.path) == 'string' and #one.path > best and
         agenda_file:sub(1, #one.path) == one.path then
        best = #one.path
        volume = (one.type == 'sd') and 'card' or 'flash'
      end
    end
  end

  -- **The preposition is each volume's own**: a card reads ON the card and an internal memory IN the flash, and it is
  -- what the original said (docs/45).
  local where = (volume == 'card') and 'on the card' or 'in the flash'
  local n = #events_
  local text
  if n == 0 then
    text = where .. ', no events yet'
  elseif n == 1 then
    text = where .. ', 1 event'
  else
    text = string.format('%s, %d events', where, n)
  end
  if bad_ > 0 then text = text .. string.format(' · %d unreadable line(s)', bad_) end
  return text
end

--- The line above the calendar: which month it shows, and whether the finger is picking a day for the form.
local function month_text()
  if seenY_ == 0 then return 'the clock is not set' end

  local text = string.format('%s %04d', MONTHS[seenMo_] or '?', seenY_)
  if picking_ then text = 'Pick the day · ' .. text end
  return text
end

--- **The step of the month title**: the usual one, and the biggest that fits when the line carries the picker's word.
--
-- The whole text is the original's —`Pick the day · November 2026`— and a line that ends in three dots says neither the month
-- nor the year, so what gives way is the font size and not the words (docs/45).
local function month_scale()
  local text = month_text()
  for scale = kTitle, 1, -1 do
    if ui.text_width(text, scale) <= wid - 2 * MARGIN then return scale end
  end
  return 1
end

--- The line under the month: what the reminder is holding, or why nothing is.
--
-- **The truth of the alarm is part of the screen** and not a detail: a promise lives with the device on or asleep and not with
-- the device off, and an app that kept quiet about this would promise something it cannot keep.
local function remind_text()
  if armed_ > 0 then
    local e = events_[armed_]
    -- **And the date that is said is the occurrence's and not the first time's**: an event that repeats every week rings
    -- on the day it falls, and the line has to say that day (0.190.7, docs/30).
    local at = armedAt_ or e
    if e ~= nil and e.h ~= nil and at ~= nil then
      local text = string.format('Reminder: %s %02d:%02d', date_text(at.y, at.mo, at.d, kSmall, false), e.h, e.m)
      if ui.text_width(text, kSmall) <= wid - 2 * MARGIN then return text end
      -- **The day's name stays and the month goes short** if needed: what a reminder needs is the day, and the month is the one a
      -- person is looking at.
      return string.format('Reminder: %s %d %s %02d:%02d', DAY_SHORT[(agenda.weekdayOf(at.y, at.mo, at.d) or 0) + 1] or '?',
                           at.d, MONTH_SHORT[at.mo] or '?', e.h, e.m)
    end
  end

  if why_ ~= '' then return 'No reminder: ' .. why_ end
  return 'No reminder armed'
end

--- The form's own line: the date it is writing and what is chosen, built from the fields —a line that says what is about
-- to be saved by the form is the only way to see the end of a range before saving it—.
local function form_text()
  local date = 'no date yet'
  if agenda.weekdayOf(formY_, formMo_, formD_) ~= nil then
    date = date_text(formY_, formMo_, formD_, kSmall, true)
  end

  local when
  if all_day_ then
    when = 'all day'
  elseif hour_pick_ == 0 then
    when = 'no hour yet'
  else
    local start = (hour_pick_ - 1) * 60 + ((min_pick_ > 0) and (min_pick_ - 1) or 0)
    local len = LENGTHS[len_pick_] or 0
    when = string.format('%02d:%02d', math.floor(start / 60), start % 60)
    if len > 0 then
      local over = start + len
      when = when .. string.format('-%02d:%02d', math.floor(over / 60), over % 60)
    end
  end

  return date .. ', ' .. when
end

--- The lines of the day screen: the date, and what the list is showing.
local function day_texts()
  if dayTitle ~= nil then dayTitle.text = date_text(seenY_, seenMo_, day_, kBody, true, dayTitleRoom) end

  local hint = hint_
  if hint == '' then
    local n = #dayRows_
    if marked_ >= 0 and marked_ < n then
      local e = dayRows_[marked_ + 1].e
      hint = string.format('%s, %s. %s', agenda.RepeatName[e.rep] or 'once', (e.note ~= '' and e.note) or 'no notes',
                           'Change or Delete act on it.')
    elseif n == 0 then
      hint = 'Nothing on this day. The + puts something in it.'
    elseif n > MaxRows then
      hint = string.format('%d events, the first %d are shown.', n, MaxRows)
    else
      hint = 'Tap an event to see it, or the +.'
    end
  end

  if dayHint1 ~= nil and dayHint2 ~= nil then
    dayHint1.text, dayHint2.text = two_lines(hint, wid - 2 * MARGIN, kSmall)
  end
end

-- ============================================================== the file and the day

local function reload_all()
  local list, extra = agenda.load(agenda_file)
  if list ~= nil then
    events_ = list
    bad_ = extra or 0
    problem_ = ''
  else
    -- **A file that cannot be read is not an empty agenda**: saying «no events» of a file that is there would be inviting
    -- a write on top of what could not be read.
    events_ = {}
    bad_ = 0
    problem_ = 'Could not read ' .. agenda.File .. ': ' .. tostring(extra)
  end
end

local function save_events()
  local ok, why = agenda.save(agenda_file, events_)
  if ok then return true end
  -- **The code and not the table** (0.190.24): a `fs.write` that fails answers a table, and `tostring` of it is `table 0x…`
  -- on the line of the page (docs/30).
  hint_ = 'Could not save: ' .. tostring((type(why) == 'table') and (why.code or why.message) or why)
  reload_all()
  return false
end

--- The days of the month on the glass that have something, marked on the calendar with a dot.
local function mark_month()
  if cal == nil then return end
  if seenY_ == 0 then
    cal.marks = {}
    return
  end
  cal.marks = agenda.daysWithSomething(events_, seenY_, seenMo_)
end

-- ============================================================== the reminder

local function cancel_mine()
  local ok, mine = pcall(alarm.list)
  if not ok or type(mine) ~= 'table' then return end
  -- **Only its own**: `alarm.list()` is the system queue —the `battery` one and the `meteo` one are there too— and cancelling
  -- one that is not this app's only leaves a warning line in the log (docs/30).
  for _, one in ipairs(mine) do
    if type(one) == 'table' and one.id ~= nil and one.app == app.id then pcall(alarm.cancel, one.id) end
  end
end

-- **WHAT THIS APP HAS IS ARMED, AND IT HAS ONE**: the next event, whichever it is. The system has no "replace this one", so
-- what changes is asked for again from the start, and only the promises of this app (the `app` field of the queue).
local function arm_next()
  cancel_mine()

  armed_, armedAt_, why_ = 0, nil, ''

  local best, ms, far = agenda.soonest(events_, time.date())

  if best ~= nil and ms ~= nil then
    -- **The payload says WHICH occurrence and not the word «remind»** (0.190.7): a `raise` opens the page from scratch, so the
    -- hook finds `armed_` at zero and the only thing it knows of what has rung is what the alarm carries inside. With the date, the
    -- hook opens the day that rang even if the page was built a moment ago (docs/30, docs/60).
    -- **`time.date` says the names of its table** (`year`, `month`, `day`) and the event says its own (`y`, `mo`, `d`): they are
    -- normalised here so the rest of the file knows only one, and a `day.y` on the clock's table is a `nil`
    -- that blows up at `format` (found on the emulator, 18/11).
    local at = nil
    local now = time.now()
    if now ~= nil and now > 0 then
      local t = time.date(now + math.floor(ms / 1000))
      if t ~= nil and t.year ~= nil and t.year > 0 then at = { y = t.year, mo = t.month, d = t.day } end
    end
    local day = at or events_[best]
    local payload = string.format('%04d-%02d-%02d', day.y, day.mo, day.d)

    -- **`raise` so that the alarm arrives**: a promise that opens the page is the only way this system has to show a
    -- thing at the said hour; without this the alarm would only pass through a window nobody sees (docs/30, docs/60).
    local ok = pcall(alarm.at, { in_ms = math.floor(ms), payload = payload, raise = true, persist = true })
    if ok then
      armed_, armedAt_ = best, { y = day.y, mo = day.mo, d = day.d }
    else
      why_ = 'the system did not take the alarm'
    end
  end

  -- **Here a promise has no twenty-four day ceiling from the paper project**: `in_ms` is a sixty-four
  -- bit integer and the clock accepts an hour months away, so the alarm is promised whole and **the chain by stages is not
  -- needed** —the paper's `stage` was there because its clock counted in thirty-two bit milliseconds—. What is left is the
  -- line that says why it could not be promised, which is the honest part (docs/30, docs/45, docs/60).
  if far and armed_ == 0 and why_ == '' then why_ = 'the next one is out of reach' end
end

-- ============================================================== the screens

local function give_back()
  if card ~= nil then
    pcall(card.release, card)
    card = nil
  end
  if screen ~= nil then
    pcall(screen.release, screen)
    screen = nil
  end
  monthTitle, remindLine, monthHint1, monthHint2, cal = nil, nil, nil, nil, nil
  dayTitle, dayHint1, dayHint2, dayList = nil, nil, nil, nil
  newBtn, changeBtn, deleteBtn, backBtn = nil, nil, nil, nil
  dayTitleRoom = 0
  titleBox, noteBox, allDayChk, dateBtn, saveBtn, cancelBtn = nil, nil, nil, nil, nil, nil
  hourSel, minSel, lenSel, repSel = nil, nil, nil, nil
  rowEntries_ = {}
end

--- The month `delta` months away, carrying the year when it crosses December: the calendar only says which month it shows,
-- so turning it from Lua is writing its two fields, and crossing the year is this arithmetic.
local function add_months(y, mo, delta)
  mo = mo + delta
  while mo < 1 do mo = mo + 12; y = y - 1 end
  while mo > 12 do mo = mo - 12; y = y + 1 end
  return y, mo
end

--- **The month of the screen, moved from anywhere**: it is the ONE place that changes `seenY_` and `seenMo_`, so the
-- calendar and its marks cannot come to disagree.
local function show_month_at(y, mo)
  if y == nil or mo == nil then return end
  if y < FirstYear or y > LastYear or mo < 1 or mo > 12 then return end

  seenY_, seenMo_ = y, mo
  if cal ~= nil then
    cal.year, cal.month = y, mo
    cal.selected = today_in(y, mo)
  end
  mark_month()
  paint()
  -- **The turn of the month asks for the sixteen-level wash**: the whole calendar is new ink over the previous month's and the
  -- cheap pass leaves the ghost of the old numbers under the new ones (docs/50, docs/90).
  ui.present('gl16')
end

local function take_room()
  local c = ui.caps()
  wid, hei = c.width, c.height
end

local function root_panel(gap)
  local root = ui.panel(wid, hei, 'vertical')
  if root == nil then return nil end
  root.padding = MARGIN
  root.gap = gap or GAP
  root:place(0, 0)
  return root
end

-- **What the page says**, which is the text of every line that does not belong to a control.
paint = function()
  if screen == nil then return end

  if page_ == 1 then
    if monthTitle ~= nil then
      monthTitle.text = month_text()
      monthTitle.scale = month_scale()
    end
    if remindLine ~= nil then remindLine.text = remind_text() end
    if monthHint1 ~= nil and monthHint2 ~= nil then
      local hint
      if picking_ then
        -- **While the month is the date picker, it says so**: the file's line and the count are not what a finger needs to know
        -- here, and a screen that did not say what it is waiting for would look hung.
        hint = 'Tap the day of the event. It goes back to the form.'
      else
        hint = problem_
        if hint == '' then hint = where_text() end
      end
      monthHint1.text, monthHint2.text = two_lines(hint, wid - 2 * MARGIN, kSmall)
    end
    if cal ~= nil then
      cal.today = today_in(seenY_, seenMo_)
      if seenY_ > 0 then
        cal.year, cal.month = seenY_, seenMo_
      end
    end
  elseif page_ == 2 then
    day_texts()
  else
    if dayHint1 ~= nil and dayHint2 ~= nil then
      local hint = hint_
      if hint == '' then
        local extra = ''
        if editing_ > 0 then
          local e = events_[editing_]
          if e ~= nil and e.rep ~= agenda.Once then extra = ' A change is for all its days.' end
        end
        hint = form_text() .. extra
      end
      dayHint1.text, dayHint2.text = two_lines(hint, wid - 2 * MARGIN, kSmall)
    end
  end
end

local shape_of
shape_state = function() return shape_of() end

-- ------------------------------------------------------------------ the month

open_month = function(y, mo, select)
  if y ~= nil then seenY_ = y end
  if mo ~= nil then seenMo_ = mo end

  -- **The day the page points at**: the one that was opened, when coming back from the day, and today's when the page opens from zero
  -- —the original did the same with `cal:set_selected(day_)` before going back— (docs/45).
  selected_ = select or 0

  page_, marked_, hint_ = 1, -1, ''

  give_back()
  take_room()
  ui.clear(PAPER)

  local root = root_panel(6)
  if root == nil then return end
  screen = root

  monthTitle = make_label(wid - 2 * MARGIN, line(kTitle), '', kTitle, 'left')
  if monthTitle == nil then return end
  -- **The title stays inside its line even if the font is smaller**: when the line carries the word of whoever
  -- picks the date the step drops, and a text that sticks to the top would leave a hole below (docs/45).
  monthTitle.valign = 'middle'
  root:add(monthTitle)

  remindLine = make_label(wid - 2 * MARGIN, line(kSmall), '', kSmall, 'left')
  if remindLine == nil then return end
  root:add(remindLine)

  -- **The calendar boxes are square**: the control shares its box into seven rows —one for the names of the days and
  -- six for the weeks— and a tall box makes the days long and separated; **what the paper project drew were
  -- boxes the width of a column** (docs/30, docs/45).
  cal = ui.month(wid - 2 * MARGIN, wid - 2 * MARGIN)
  if cal == nil then
    console.print('agenda: no calendar for the month')
    return
  end
  cal.year = (seenY_ > 0) and seenY_ or FirstYear
  cal.month = (seenMo_ > 0) and seenMo_ or 1
  cal.selected = (selected_ > 0) and selected_ or today_in(cal.year, cal.month)
  cal.weekdays = WEEKDAYS
  cal.scale = kBody
  cal.on_pick = function(self, day)
    -- **The day is picked, and what it means depends on the screen**: on the month it opens that day, and while the form has sent us
    -- here with `Date` it fills the form's date and goes back to the form.
    if day == nil or day <= 0 then return end
    if picking_ then
      formY_, formMo_, formD_ = cal.year, cal.month, day
      picking_ = false
      open_form(editing_, false, true)   -- keep: the date is the one just picked
      return
    end
    open_day(day)          -- the month opens the day on top of itself
  end
  root:add(cal)

  -- **What is left over is a blank and not a stretched calendar**: the hints sit at the bottom of the page as they did in the paper.
  local spring = ui.label(wid - 2 * MARGIN, 4)
  if spring ~= nil then
    spring.weight = 1
    spring.text = ''
    root:add(spring)
  end

  monthHint1 = make_label(wid - 2 * MARGIN, line(kSmall), '', kSmall, 'left')
  if monthHint1 == nil then return end
  root:add(monthHint1)

  monthHint2 = make_label(wid - 2 * MARGIN, line(kSmall), '', kSmall, 'left')
  if monthHint2 == nil then return end
  root:add(monthHint2)

  mark_month()
  paint()
  -- **The turn of the month asks for the sixteen-level wash**: the whole calendar is new ink over the previous month's and the
  -- cheap pass leaves the ghost of the old numbers under the new ones (docs/50, docs/90).
  ui.present('gl16')
end

-- ------------------------------------------------------------------ the day

local function reload_day()
  rowEntries_ = {}
  if dayList == nil then return end

  dayRows_ = agenda.ofDay(events_, seenY_, seenMo_, day_)

  for index = 1, math.min(#dayRows_, MaxRows) do
    local entry = ui.list_entry(wid - 2 * MARGIN, 56)
    if entry == nil then break end

    local words = make_label(wid - 2 * MARGIN - 24, 42, agenda.rowOf(dayRows_[index].e), kBody, 'left')
    if words ~= nil then
      words:place(12, 7)
      entry:add(words)
    end

    entry.marked = (index - 1 == marked_)
    -- **The mark moves without repainting the page**: the entries are this app's controls and the list does not say which
    -- one a finger pressed; each row says it itself and the one that was there unsays it.
    entry.on_click = function()
      marked_ = index - 1
      hint_ = ''
      for i = 1, #rowEntries_ do
        if rowEntries_[i] ~= nil then rowEntries_[i].marked = (i - 1 == marked_) end
      end
      paint()
      ui.present()
    end

    dayList:add(entry)
    rowEntries_[index] = entry
  end
end

--- **The day, and whether it is a new view**: `push` is true when the day opens from the month —a page on top of
-- another— and false when what is done is to make it again over the one that is already there (back from the form, delete, the pinch).
open_day = function(d, push)
  if seenY_ == 0 or d == nil or d < 1 then return end
  if d > agenda.daysInMonth(seenY_, seenMo_) then return end

  -- **The row mark stays if the day is the same**: coming back from the form to the day that was being looked at is not
  -- losing which row had the mark.
  if d ~= day_ then marked_ = -1 end
  day_, page_, hint_ = d, 2, ''

  give_back()
  take_room()
  ui.clear(PAPER)

  local root = root_panel(GAP)
  if root == nil then return end
  screen = root

  -- **The day header: the arrow that goes back on the left, the date in the middle and the New on the right** (1.1.46, the owner: *«the Back
  -- button has to be an arrow, like in other apps and be at the top not at the bottom. The New button also has to be an icon like the one we have
  -- used in other apps»*): the way back is the system `back` mark —the chevron of the corner of Handwrite and of Moonlight— and
  -- New is the `plus` mark, and both are system keys with their border, which is what makes a key of an app and the
  -- card of the bar read the same (docs/30, docs/92). What is gained is the whole bottom row: the list has one
  -- key less on top of it and what is under the date keeps what it has left.
  local headH = math.max(line(kBody), 48)
  local keyW = headH
  local head = ui.panel(wid - 2 * MARGIN, headH, 'horizontal')
  if head == nil then return end
  head.gap = 8
  root:add(head)

  backBtn = ui.button(keyW, headH)
  if backBtn ~= nil then
    backBtn.icon = 'back'
    backBtn.on_click = function()
      marked_ = -1
      app.view_pop()
      open_month(seenY_, seenMo_, day_)
    end
    head:add(backBtn)
  end

  -- **The date keeps what the two keys leave** and it is written short again if it does not fit: `date_text` measures against
  -- the space it is given and not against the whole page (docs/30, docs/45).
  dayTitleRoom = wid - 2 * MARGIN - 2 * keyW - 2 * head.gap
  if dayTitleRoom < 1 then dayTitleRoom = 1 end
  dayTitle = make_label(dayTitleRoom, headH, '', kBody, 'left')
  if dayTitle == nil then return end
  dayTitle.valign = 'middle'
  head:add(dayTitle)

  newBtn = ui.button(keyW, headH)
  if newBtn ~= nil then
    newBtn.icon = 'plus'
    newBtn.on_click = function() open_form(0) end
    head:add(newBtn)
  end

  dayList = ui.list(wid - 2 * MARGIN, 200)
  if dayList == nil then
    console.print('agenda: no list for the events of the day')
    return
  end
  dayList.weight = 1
  dayList.row_height = 56
  root:add(dayList)

  dayHint1 = make_label(wid - 2 * MARGIN, line(kSmall), '', kSmall, 'left')
  if dayHint1 == nil then return end
  root:add(dayHint1)

  dayHint2 = make_label(wid - 2 * MARGIN, line(kSmall), '', kSmall, 'left')
  if dayHint2 == nil then return end
  root:add(dayHint2)

  -- **The two keys that are left are the ones of what is done with the picked event**, one per line, which is how the original has them: a
  -- row of three keys of sixty-three pixels does not fit under the fingers of one hand.
  local function mark_first()
    hint_ = 'Mark an event first: tap the row it is in.'
    paint()
    ui.present()
    return (marked_ >= 0 and marked_ < #dayRows_)
  end

  changeBtn = ui.button(wid - 2 * MARGIN, 63)
  if changeBtn ~= nil then
    changeBtn.title = 'Change'
    changeBtn.on_click = function()
      if not mark_first() then return end
      open_form(dayRows_[marked_ + 1].i)
    end
    root:add(changeBtn)
  end

  deleteBtn = ui.button(wid - 2 * MARGIN, 63)
  if deleteBtn ~= nil then
    deleteBtn.title = 'Delete'
    deleteBtn.on_click = function()
      if not mark_first() then return end

      -- **The event is taken out of the list and the file is written**: there is no second copy anywhere, so what has not
      -- been written has not happened.
      local i = dayRows_[marked_ + 1].i
      table.remove(events_, i)

      local said = save_events() and 'The event is gone.' or hint_
      arm_next()
      open_day(day_, false)
      if said ~= nil then
        hint_ = said
        paint()
        ui.present()
      end
    end
    root:add(deleteBtn)
  end

  reload_day()
  paint()
  ui.present()

  if push ~= false then app.view_push() end
end

-- ------------------------------------------------------------------ the form

local function close_card()
  if card == nil then return end
  pcall(card.release, card)
  card = nil
  -- **The field that opened the card is a field again**: the system sets `choosing` when it calls `on_open` and turning it
  -- off again is the app's job, also when the card is closed with a touch outside it (docs/30, docs/90).
  if card_field ~= nil then card_field.choosing = false end
  card_field = nil
end

local function pick_from(selector, names, keep)
  close_card()

  local box = ui.picker(wid - 24, hei - line(kTitle) - 40)
  if box == nil then return end

  box.title = selector.label
  box.items = names
  box.index = selector.index or 0
  box.on_pick = function(self, index)
    selector.index = index
    selector.choosing = false
    keep(index)
    close_card()
    paint()
    -- **The card is half a page of ink and the form comes back under it**: the sixteen-level wash is what makes what
    -- is left on the glass be the form and not its shadow (docs/50, docs/90).
    ui.present('gl16')
  end
  box:place(12, line(kTitle) + 20)
  card, card_field = box, selector
  -- **The circle goes to the card**: while it is on the glass it is the only place where the dial and the fingers stop,
  -- and the field under it answers nothing. When the card leaves, the circle comes back by itself (docs/30, docs/90).
  ui.focus(box)
  ui.present('gl16')
end

open_form = function(which, push, keep)
  local e = nil
  if which ~= nil and which > 0 then
    e = events_[which]
    if e == nil then return end
  end

  if which ~= nil and which > 0 then editing_ = which elseif which == 0 then editing_ = 0 end
  page_, hint_ = 3, ''

  if not keep then
    -- **The date is the one of the day the form was opened** until someone picks another one with `Date`, and that is why
    -- a come-back from the calendar does not write it again: the one who knows it is the picker, not the day under it (docs/45).
    formY_ = e and e.y or seenY_
    formMo_ = e and e.mo or seenMo_
    formD_ = e and e.d or day_
  end

  if keep then
    -- **The form comes back with its words**, which are what the person had written there and are in the `state` block.
  elseif which ~= nil then
    title_ = e and e.title or ''
    note_ = e and (e.note or '') or ''

    -- **A field nobody has touched is on the dash**, which is the control's way of saying «no value»: the hour has to be
    -- picked, and the minute starts at zero because a minute of zero is a minute.
    hour_pick_ = (e and e.h and (e.h + 1)) or 0
    min_pick_ = (e and e.m and (e.m + 1)) or 1

    -- **The length**: the one the event already had if it is one of the choices, and the end it had stored apart —a
    -- `13:30-14:20` written by hand is not a length of this list, and an edit that does not touch the length must not move it—.
    lenTouched_ = false
    editEnd_ = (e and e.eh) and { h = e.eh, m = e.em } or nil

    local len = 1
    if e and e.eh then
      local span = (e.eh * 60 + e.em) - (e.h * 60 + e.m)
      for i = 1, #LENGTHS do
        if LENGTHS[i] == span then len = i end
      end
    end
    len_pick_ = len

    local rep = 1
    if e then
      for i = 1, #agenda.Repeats do
        if agenda.Repeats[i] == e.rep then rep = i end
      end
    end
    rep_pick_ = rep

    all_day_ = (e ~= nil) and (e.h == nil) or false
  end

  give_back()
  take_room()
  ui.clear(PAPER)

  local root = root_panel(6)
  if root == nil then return end
  screen = root

  -- **The nine rows share what is left and they do not have a height written in the file**, and what is left is the one of the view
  -- **with the keyboard band on the glass**: if the form were made for the whole page, opening a box would have to make it
  -- again —and a page made again leaves the keyboard writing in a box that is no longer on the glass—. `kb:height()` says the
  -- band it will take, and with this number the form fits the same before and after (docs/30, docs/45).
  local band = (band_h > 0) and band_h or kBandHeight
  do
    -- **And if the band says what it does, it rules**: `kb:height()` answers zero while the keyboard is not on the glass and the real
    -- number when it is, so what has been measured once is what counts (docs/30).
    local ok, kb = pcall(ui.keyboard)
    if ok and kb ~= nil then
      local h_ok, h = pcall(function() return kb:height() end)
      if h_ok and type(h) == 'number' and h > 0 then band = h end
    end
  end

  -- **Nine rows of variable height** —the two boxes, the row of `All day` and `Date`, the four selectors and the two keys—:
  -- the form line has its place counted apart (`hint_h`) and is not one of these rows (docs/45).
  local rows = 9
  local hint_h = line(kSmall) * 2
  local room = hei - band
  if room < 320 then room = hei end
  local row_h = (room - 2 * MARGIN - hint_h - (rows - 1) * 6 - 6) // rows
  if row_h > 64 then row_h = 64 end
  if row_h < 44 then row_h = 44 end
  console.print(string.format('agenda: the form is laid out in %d px: the band takes %d of %d and a row is %d',
                              room, band, hei, row_h))

  -- **The form line is ABOVE the fields**, which is where it was: the page of the day has the date there and what the form
  -- is about to save, and the fields go under it (docs/45). The title of the day is not there when there is a form, and the line
  -- that replaces it is the one that says what will be done with it.
  dayHint1 = make_label(wid - 2 * MARGIN, line(kSmall), '', kSmall, 'left')
  if dayHint1 == nil then return end
  root:add(dayHint1)

  dayHint2 = make_label(wid - 2 * MARGIN, line(kSmall), '', kSmall, 'left')
  if dayHint2 == nil then return end
  root:add(dayHint2)

  titleBox = ui.textbox(wid - 2 * MARGIN, row_h)
  if titleBox == nil then return end
  titleBox.text = title_
  root:add(titleBox)

  noteBox = ui.textbox(wid - 2 * MARGIN, row_h)
  if noteBox == nil then return end
  noteBox.text = note_
  root:add(noteBox)

  -- `All day` and `Date` share a row: the form has to fit with the keyboard open.
  local dateRow = ui.panel(wid - 2 * MARGIN, row_h, 'horizontal')
  if dateRow == nil then return end
  dateRow.gap = 8
  root:add(dateRow)

  local check_w = (wid - 2 * MARGIN) * 60 // 100
  allDayChk = ui.checkbox(check_w, row_h)
  if allDayChk ~= nil then
    -- **The words of a checkbox are a child and not a field**: the control draws the capsule and its place, and what a
    -- person reads next to it is a label of the app (docs/30, docs/92).
    local words = make_label(check_w - 100, line(kBody) + 6, 'All day', kBody, 'left')
    if words ~= nil then
      words:place(92, (row_h - line(kBody) - 6) // 2)
      allDayChk:add(words)
    end
    allDayChk.checked = all_day_
    allDayChk.on_change = function(self, on)
      all_day_ = on and true or false
      -- **What `All day` changes**: the hour, the minute and the length stop being buttons, because an event with no hour has no
      -- moment and a control that is off says it without anyone explaining it. The values stay where they are.
      -- **A control that is off is `disabled`** and not an invented word (0.100.0): it is drawn in the soft tone and the dial, the finger
      -- and the centre do not reach it, which is what the original said with `set_enabled` (docs/30, docs/92).
      if hourSel ~= nil then hourSel.disabled = all_day_ end
      if minSel ~= nil then minSel.disabled = all_day_ end
      if lenSel ~= nil then lenSel.disabled = all_day_ end
      paint()
      ui.present()
    end
    dateRow:add(allDayChk)
  end

  dateBtn = ui.button((wid - 2 * MARGIN) - check_w - 8, row_h)
  if dateBtn ~= nil then
    dateBtn.title = 'Date'
    dateBtn.weight = 1
    dateBtn.on_click = function()
      -- **The month is the date picker**, and that is all: it goes there with the day of the form that is picked, and the calendar knows it
      -- is picking because `picking_` says so. The view does not change, so the pinch from here goes back to the form.
      if titleBox ~= nil then title_ = titleBox.text or '' end
      if noteBox ~= nil then note_ = noteBox.text or '' end
      picking_ = true
      open_month(formY_, formMo_)
      if cal ~= nil then
        cal.selected = formD_
        mark_month()
        paint()
        ui.present()
      end
    end
    dateRow:add(dateBtn)
  end

  local function a_selector(label_text, names, index, keep)
    local one = ui.selector(wid - 2 * MARGIN, row_h)
    if one == nil then return nil end
    one.label = label_text
    one.items = names
    one.index = index
    one.empty = '-'
    one.on_open = function(self)
      -- **The field leaves the wish and the loop opens the card**: opening it here would be opening it inside the touch that asks for it
      -- (docs/30, docs/45).
      wanted_ = function() pick_from(self, names, keep) end
    end
    root:add(one)
    return one
  end

  hourSel = a_selector('Hour', HOURS, hour_pick_, function(index) hour_pick_ = index end)
  minSel = a_selector('Minute', MINUTES, min_pick_, function(index) min_pick_ = index end)
  lenSel = a_selector('Length', LENGTH_NAMES, len_pick_, function(index)
    len_pick_ = index
    lenTouched_ = true
  end)
  repSel = a_selector('Repeats', REPEAT_NAMES, rep_pick_, function(index) rep_pick_ = index end)

  if all_day_ then
    if hourSel ~= nil then hourSel.disabled = true end
    if minSel ~= nil then minSel.disabled = true end
    if lenSel ~= nil then lenSel.disabled = true end
  end

  local button_h = (row_h < 63) and row_h or 63

  saveBtn = ui.button(wid - 2 * MARGIN, button_h)
  if saveBtn ~= nil then
    saveBtn.title = 'Save'
    saveBtn.on_click = function() save_form() end
    root:add(saveBtn)
  end

  cancelBtn = ui.button(wid - 2 * MARGIN, button_h)
  if cancelBtn ~= nil then
    cancelBtn.title = 'Cancel'
    cancelBtn.on_click = function()
      picking_ = false
      hint_ = ''
      app.view_pop()
      open_day(day_, false)
    end
    root:add(cancelBtn)
  end

  paint()
  ui.present()

  if push ~= false then app.view_push() end
end

--- **What cannot be an event is refused here and said here**, and every refusal has a sentence: the two things the file cannot
-- store, the hour nobody has picked, the date the calendar does not have, and the end that would cross midnight.
save_form = function()
  if titleBox ~= nil then title_ = titleBox.text or '' end
  if noteBox ~= nil then note_ = noteBox.text or '' end

  local rep = agenda.Repeats[rep_pick_] or agenda.Once

  if title_ == '' then
    hint_ = 'An event needs a name.'
  elseif title_:find('|', 1, true) or note_:find('|', 1, true) then
    hint_ = "'|' cannot be written: it separates the fields of the file."
  elseif not all_day_ and hour_pick_ == 0 then
    hint_ = 'The hour has to be chosen.'
  elseif formD_ > agenda.daysInMonth(formY_, formMo_) then
    hint_ = 'That date does not exist.'
  else
    local endH, endM = nil, nil
    local late = false

    if not all_day_ then
      local len = LENGTHS[len_pick_] or 0
      if len > 0 then
        local over = (hour_pick_ - 1) * 60 + ((min_pick_ > 0) and (min_pick_ - 1) or 0) + len
        if over > 23 * 60 + 59 then
          late = true
        else
          endH, endM = math.floor(over / 60), over % 60
        end
      elseif not lenTouched_ and editEnd_ ~= nil then
        -- **The end that a hand-written line had**, which is not one of the choices.
        endH, endM = editEnd_.h, editEnd_.m
      end
    end

    if late then
      hint_ = 'An event cannot end after midnight.'
    else
      local e = { y = formY_, mo = formMo_, d = formD_, rep = rep, title = title_, note = note_ }
      if not all_day_ then
        e.h, e.m = hour_pick_ - 1, (min_pick_ > 0) and (min_pick_ - 1) or 0
        e.eh, e.em = endH, endM
      end

      if editing_ > 0 then
        events_[editing_] = e
      else
        events_[#events_ + 1] = e
      end

      if save_events() then
        -- **The screen goes to the day that has been saved**, which is not always the one that was open: an event with another date would be
        -- saved and then would not be seen, which looks exactly like a save that has not happened.
        seenY_, seenMo_, day_ = e.y, e.mo, e.d
        marked_, hint_ = -1, 'Saved.'
        formY_, formMo_, formD_ = e.y, e.mo, e.d
        arm_next()
        app.view_pop()
        open_day(day_, false)
        -- the line is said on the day the save landed on
        hint_ = 'Saved.'
        paint()
        ui.present()
        return
      end
    end
  end

  paint()
  ui.present()
end

-- ============================================================== the shape of the page, and the hooks

shape_of = function()
  return {
    page = page_,
    day = day_,
    y = seenY_,
    mo = seenMo_,
    sel = selected_,
    marked = (marked_ >= 0) and (marked_ + 1) or nil,
    editing = editing_,
    hour = hour_pick_,
    min = min_pick_,
    len = len_pick_,
    rep = rep_pick_,
    formy = formY_,
    formmo = formMo_,
    formd = formD_,
    text = { title = title_, note = note_ },
    check = { all_day = all_day_ },
  }
end

--- **A promise calls this hook whether there is a page or not** (0.189.145): it cannot wait and it cannot paint a page that may not
-- exist. It says which event rang and arms the next one, and the turn of the page opens that day.
--
-- **And what has rung is read from the payload and not from `armed_`** (0.190.7): an alarm with `raise` opens the page from zero —the
-- block above only runs down to the guard— and when the hook arrives `armed_` is the next event and not the one that has rung. The payload
-- carries the day of the occurrence, which is the only thing that survives the page being born a moment ago (docs/30, docs/60).
function on_alarm(id, payload, meta)
  local text = tostring(payload or '')
  local y, mo, d = text:match('^(%d%d%d%d)-(%d%d)-(%d%d)$')
  if y == nil and text ~= 'remind' and (meta == nil or meta.missed == nil) then return end

  if y ~= nil then
    remindAt_ = { y = tonumber(y), mo = tonumber(mo), d = tonumber(d) }
  else
    -- **The alarm of an earlier version carries the word and not the date**: it stays with what the app knows, which is the next event.
    local e = events_[armed_]
    if e ~= nil then remindAt_ = { y = e.y, mo = e.mo, d = e.d } end
  end
  reload_all()
  arm_next()
end

--- **The pinch that goes back one page**: the system has already taken the view away, so what is left is putting the screen of
-- that depth on the glass again.
function on_back(depth)
  picking_ = false
  if depth >= 1 then
    -- **The page that is left is the one of the day**: the system has already taken away the view on top, so what is done is to make
    -- the day again and not push a new one.
    open_day(day_, false)
  else
    marked_ = -1
    open_month(seenY_, seenMo_)
  end
end

--- **The three doors of the farewell**, and they go before the loop: a chunk that never ends registers nothing that comes after it.
function on_pause() save_state(shape_state()) end
function on_save() save_state(shape_state()) end
function on_close() save_state(shape_state()) end

-- **A window only carries the call of the alarm** (0.189.145): the system loads the entry to open the app and calls the
-- hook right away, and without this door every window would build a page nobody sees.
if not console.is_foreground() then return end

-- ============================================================== the page the person sees

-- **The shape the person left, read before placing anything** (docs/30, docs/45): the screen, the day, the month the
-- calendar was showing, the row with the mark, the form's words and its fields. A value that is not one is dropped here.
do
  local was = load_state()
  if was ~= nil then
    local function number(key, low, high)
      local value = tonumber(was[key])
      if value == nil then return nil end
      value = math.floor(value)
      if value < low or value > high then return nil end
      return value
    end

    page_ = number('page', 1, 3) or page_
    day_ = number('day', 1, 31) or day_
    local y = number('y', FirstYear, LastYear)
    local mo = number('mo', 1, 12)
    if y ~= nil and mo ~= nil then seenY_, seenMo_ = y, mo end
    selected_ = number('sel', 1, 31) or selected_
    local marked = number('marked', 1, MaxRows)
    if marked ~= nil then marked_ = marked - 1 end
    editing_ = number('editing', 0, 9999) or editing_
    hour_pick_ = number('hour', 0, 24) or hour_pick_
    min_pick_ = number('min', 1, 60) or min_pick_
    len_pick_ = number('len', 1, #LENGTHS) or len_pick_
    rep_pick_ = number('rep', 1, #REPEAT_NAMES) or rep_pick_
    formY_ = number('formy', FirstYear, LastYear) or formY_
    formMo_ = number('formmo', 1, 12) or formMo_
    formD_ = number('formd', 1, 31) or formD_
    if was.check ~= nil then all_day_ = was.check.all_day and true or false end
    if was.text ~= nil then
      title_ = was.text.title or ''
      note_ = was.text.note or ''
    end
    console.print(string.format('agenda: came back to the %s screen',
                                (page_ == 3) and 'form' or ((page_ == 2) and 'day' or 'month')))
  end
end

-- **The clock and the file**, which is what the page needs before it is drawn. A clock that is not set leaves the calendar at
-- the edge of the years it may show and the title says so.
do
  local now = time.date()
  -- **A clock that says a year this agenda does not know how to count is a clock that has not been set** (0.190.270): the calendar
  -- of the kernel refuses a year outside what a date can be, and the app that passed one to it crashed on opening. What is not
  -- of this calendar stays at the edge and the line of the month says so, which is what a clock with no hour already does.
  if now ~= nil and now.year ~= nil and now.month ~= nil and
     (now.year < FirstYear or now.year > LastYear or now.month < 1 or now.month > 12) then
    now = nil
  end
  if now ~= nil then
    if seenY_ == 0 then seenY_, seenMo_ = now.year, now.month end
    if day_ == 0 then day_ = now.day or 1 end
    if formY_ == 0 then formY_, formMo_, formD_ = seenY_, seenMo_, day_ end
  end
  if seenY_ == 0 then
    seenY_, seenMo_ = FirstYear, 1
    day_ = 1
  end
  if formY_ == 0 then formY_, formMo_, formD_ = seenY_, seenMo_, day_ end
end

reload_all()
arm_next()
save_state(shape_state())

console.print(string.format('agenda: %d event(s) in %s, %s', #events_, agenda_file,
                            (armed_ > 0) and 'a reminder is armed' or 'nothing armed'))

if page_ == 3 then
  open_day(day_)
  open_form(editing_, true, true)   -- keep: the words and the fields are the state's
elseif page_ == 2 then
  open_month(seenY_, seenMo_)
  open_day(day_)
else
  open_month(seenY_, seenMo_, selected_)
end

-- **The day that has rung opens by itself**: the hook has left the day and the turn of the page does the rest. **And it is the day of
-- the occurrence, not the one of the first time**: an event that comes back every week rings on the day it has to (0.190.7, docs/30).
local function open_reminded()
  if remindAt_ == nil then return end
  local at = remindAt_
  remindAt_ = nil
  seenY_, seenMo_, day_ = at.y, at.mo, at.d
  open_day(at.d)
end

local was_wid, was_hei = wid, hei

while true do
  -- **A change of size is the keyboard arriving or leaving, and the page adapts and is not made again**: a page built again makes
  -- new boxes, and the band the finger opened would be left writing to a box that is not on the glass any more. A panel
  -- with no pixels of its own can be resized and the sharing is done again by it on the next paint (docs/30).
  local c = ui.caps()
  if c.width ~= was_wid or c.height ~= was_hei then
    -- **What the view has lost is the band**, and it stays for the next form: `kb:height()` does not say it until the
    -- band is on the glass, and what has to be done before is the form of the size that will be left (docs/30).
    if c.height < was_hei and band_h == 0 then band_h = was_hei - c.height end
    was_wid, was_hei = c.width, c.height
    wid, hei = c.width, c.height
    if screen ~= nil then pcall(screen.resize, screen, wid, hei) end
    paint()
    ui.present()
  end

  open_reminded()

  -- **The wish of a control**, which is what the finger asked for on the previous turn: the card opens here and not inside the hook,
  -- because the system has just written the field after the hook and would paint it over the card (docs/30, docs/45).
  if wanted_ ~= nil then
    local doing = wanted_
    wanted_ = nil
    sys.delay(300):await()
    doing()
  end

  -- **The gesture of the side is the month and the one of top to bottom is the year**, and both are answered here because a gesture never reaches
  -- the tree of the controls (docs/30): a swipe that is not taken here is a swipe that does nothing. To the left is the next
  -- month and to the right the previous one, like the pages of a list of this system, and up and down are the year.
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'drag' then
      if card ~= nil then
        -- **A card that is open is closed with a touch outside it**, and the gesture is read by the page because a card of the
        -- system owns the fingers that fall on it (docs/30).
        close_card()
        paint()
        ui.present('gl16')
      elseif page_ == 1 and cal ~= nil then
        local dx = gesture.dx or 0
        local dy = gesture.dy or 0
        local y = (seenY_ > 0) and seenY_ or FirstYear
        local mo = (seenMo_ > 0) and seenMo_ or 1
        if math.abs(dx) > 40 and math.abs(dx) > math.abs(dy) then
          local ny, nmo = add_months(y, mo, (dx < 0) and 1 or -1)
          show_month_at(ny, nmo)
        elseif math.abs(dy) > 40 then
          show_month_at(y + ((dy < 0) and 1 or -1), mo)
        end
      end
    end
    gesture = touch.gesture()
  end

  sys.delay(120):await()
end
