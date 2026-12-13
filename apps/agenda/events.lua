-- agenda :: events.lua — ONE EVENT PER LINE, AND THIS FILE IS THE ONLY ONE THAT KNOWS WHAT A LINE IS (0.189.171).
--
-- WHAT IS HERE AND WHAT IS NOT: no screen, no control and no promise. This module parses the file, writes it back,
-- says whether an event falls on a day and says when the next one is. The month, the buttons and the alarms live in
-- `agenda.lua`, which is the file that has them.
--
-- **THE LINE, AND THE FORMAT IS TEXT ON PURPOSE** (it is read with `cat` and it can be edited by hand):
--
--      2026-10-08|13:30|W|Lunch with Marta|table by the window
--      2026-10-08|13:30-14:30|W|Lunch, the long one|
--      2026-10-09|--:--|-|Camping day|
--      \________/ \_________/ | \______________/ \____________________/
--         the day     the    |    what it is            the notes
--                     hour  the repeat: `-` once, `D` every day,
--                           `W` every week, `M` every month,
--                           `Q` every quarter, `Y` every year
--
-- **AND THE HOUR FIELD SAYS THREE THINGS WITHOUT THE LINE GAINING A FIELD**: `HH:MM` is an event with an hour,
-- `HH:MM-HH:MM` is a range and `--:--` is a day WITHOUT an hour. A line written before this existed still
-- has five fields and is read the same, which is the reason why the range lives inside the hour and not in a sixth field.
--
-- **AND `|` is not a character of a title**: it is the wall between the fields. The screen refuses it and says why, and a
-- line that cannot be read IS COUNTED AND SAID, it does not disappear in silence.
--
-- **A repeat goes forward from the day of the event** and never backward: a weekly event is that day and every
-- seven days AFTER. So the day of the event is always one of its days.
--
-- **And a monthly, quarterly or yearly event on a day the month does not have does not happen**: the 31st repeats in the months of 31
-- days and in no other, and the 29th of February only in a leap year. The other choice —turning it into the last day of the
-- short month— would be the app editing a date nobody has asked it for.

local M = {}

-- The name of the file inside the app's own ground; WHICH GROUND IT IS IS NOT DECIDED HERE (the app asks `fs.data` for
-- the path and this module is told which one to use, because a data module does not choose the memory) (docs/30, docs/70).
M.File = 'agenda.txt'

local DayMinutes = 24 * 60

-- **The ceiling of a promise, in milliseconds, is said by the app** (`alarm.caps().max`) and not this file: here it only
-- serves to say «this is too far for a promise» and the one that knows the number is the system (docs/30, docs/60).
M.MaxMs = 0

M.Once, M.Daily, M.Weekly, M.Monthly = '-', 'D', 'W', 'M'
M.Quarterly, M.Yearly = 'Q', 'Y'

--- The hour field of a day that has no hour.
M.AllDay = '--:--'

--- The six, in the order a form offers them.
M.Repeats = { M.Once, M.Daily, M.Weekly, M.Monthly, M.Quarterly, M.Yearly }

--- What each one is called on a screen.
M.RepeatName = {
  ['-'] = 'once',
  ['D'] = 'every day',
  ['W'] = 'every week',
  ['M'] = 'every month',
  ['Q'] = 'every quarter',
  ['Y'] = 'every year',
}

-- ======================================================= the calendar's maths
--
-- **IT IS DONE IN MINUTES AND NOT WITH DATES**, like the `Clock`: what the chip gives is an hour and a minute, a subtraction of minutes has no
-- rare cases, and the calendar only comes in as the sum of the days of the previous months. **And the leap years are
-- counted with the rule of the centuries**, the same one as the kernel's, because 2100 is not a leap year and 2000 is.

local MonthDays = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 }

--- True if that year is a leap year, with the rule of the centuries.
local function leapYear(y)
  if y % 4 ~= 0 then return false end
  if y % 100 ~= 0 then return true end
  return y % 400 == 0
end

--- How long a month is, which is the one copy of the rule in this app.
function M.daysInMonth(y, mo)
  if mo == 2 and leapYear(y) then return 29 end
  return MonthDays[mo] or 30
end

local function leapsBefore(y)
  local function leaps(n)
    return math.floor(n / 4) - math.floor(n / 100) + math.floor(n / 400)
  end

  return leaps(y - 1) - leaps(1999)
end

--- The days from the 1st of January 2000 to that date, which is the only thing a difference of dates needs.
local function dayOfEpoch(y, mo, d)
  local days = 365 * (y - 2000) + leapsBefore(y)

  for i = 1, mo - 1 do
    days = days + M.daysInMonth(y, i)
  end

  return days + d - 1
end

--- The minutes since the 1st of January 2000, which is where the counting starts.
local function minutesOfEpoch(y, mo, d, h, m)
  return (dayOfEpoch(y, mo, d) * DayMinutes) + (h * 60) + m
end

--- True if that is a date that exists.
function M.validDate(y, mo, d)
  if not y or not mo or not d then return false end
  if mo < 1 or mo > 12 or d < 1 then return false end

  return d <= M.daysInMonth(y, mo)
end

--- The day of the week of a date: 0 = Sunday, the order the system counts in.
function M.weekdayOf(y, mo, d)
  if not M.validDate(y, mo, d) then return nil end

  -- **The 1st of January 2000 was a Saturday**, which is 6 with Sunday at zero: it is the same expression the
  -- clock of the kernel uses, and it is here because a page that draws a calendar from Lua must not write it twice.
  local days = math.floor(minutesOfEpoch(y, mo, d, 12, 0) / DayMinutes)

  return (days + 6) % 7
end

--- The date `n` days after this one (or before it, if `n` is negative).
function M.addDays(y, mo, d, n)
  local day, mon, yr = d, mo, y

  while n > 0 do
    day = day + 1

    if day > M.daysInMonth(yr, mon) then
      day = 1
      mon = mon + 1

      if mon > 12 then mon = 1; yr = yr + 1 end
    end

    n = n - 1
  end

  while n < 0 do
    day = day - 1

    if day < 1 then
      mon = mon - 1

      if mon < 1 then mon = 12; yr = yr - 1 end

      day = M.daysInMonth(yr, mon)
    end

    n = n + 1
  end

  return yr, mon, day
end

-- ======================================================== what falls on a day

--- True if that event has a day on that date.
function M.occursOn(e, y, mo, d)
  if not e or not M.validDate(y, mo, d) then return false end

  -- **The day of the event is counted once and it stays**: it is asked for every day of every month that is drawn, and
  -- asking it again and again is the call that made the script of the paper run out of budget.
  if not e.startDays then
    e.startDays = dayOfEpoch(e.y, e.mo, e.d)
  end

  local this = dayOfEpoch(y, mo, d)

  -- Never before the day it was written: a repeat goes forward and not both ways.
  if this < e.startDays then return false end

  if e.rep == M.Daily then return true end
  if e.rep == M.Weekly then return (this - e.startDays) % 7 == 0 end
  if e.rep == M.Monthly then return d == e.d end
  if e.rep == M.Yearly then return d == e.d and mo == e.mo end

  -- **A quarter is counted in months and not in days**: ninety days is not a quarter, and a quarterly event that fell
  -- in October has to fall in January.
  if e.rep == M.Quarterly then
    local months = (y - e.y) * 12 + (mo - e.mo)

    return d == e.d and months % 3 == 0
  end

  return y == e.y and mo == e.mo and d == e.d
end

--- The events of a day, in the order of the clock: `{ i = <line>, e = <event> }`.
--
-- **The line number travels with the event** because the screen has to be able to change or remove THE one of the row a finger has
-- marked, and a table of events has no other name than its place in the file.
--
-- **And a day without an hour goes first**, as in every calendar: it takes the whole day, and -1 is the sort key that says
-- «before 00:00» without inventing an hour it does not have.
function M.ofDay(list, y, mo, d)
  local out = {}

  for i = 1, #list do
    if M.occursOn(list[i], y, mo, d) then
      out[#out + 1] = { i = i, e = list[i] }
    end
  end

  table.sort(out, function(a, b)
    local ka = a.e.h and (a.e.h * 60 + a.e.m) or -1
    local kb = b.e.h and (b.e.h * 60 + b.e.m) or -1

    return ka < kb
  end)

  return out
end

--- The days of a month that have something, which is what a calendar marks.
function M.daysWithSomething(list, y, mo)
  local days = {}

  for d = 1, M.daysInMonth(y, mo) do
    for i = 1, #list do
      if M.occursOn(list[i], y, mo, d) then
        days[#days + 1] = d
        break
      end
    end
  end

  return days
end

-- ============================================================== the next one

--- The first date on or after `y-mo-d` on which the event happens, or nil.
--
-- **IT IS COUNTED IN MONTHS AND NOT WALKING DAYS**, and it is a trap this file has already paid once: the first version
-- walked day by day looking for a repeat, and sixty-two days turned into thousands of calls and the script was left
-- with no budget with half a screen drawn. The candidate months come out of the month of the event, jumping by the step of
-- the repeat, and the months that do not have that day are skipped without asking for any date.
local function nextDate(e, y, mo, d)
  if e.rep == M.Once then return e.y, e.mo, e.d end
  if e.rep == M.Daily then return y, mo, d end

  if e.rep == M.Weekly then
    local today = M.weekdayOf(y, mo, d)
    local first = M.weekdayOf(e.y, e.mo, e.d)

    if not today or not first then return nil end

    return M.addDays(y, mo, d, (first - today) % 7)
  end

  -- **Monthly, quarterly and yearly: the day of the event and the months that are on its grid.** Five attempts cover the
  -- worst case, which is a 29th of February that has to reach a leap year.
  local step = 1

  if e.rep == M.Quarterly then step = 3 elseif e.rep == M.Yearly then step = 12 end

  local gap = (y - e.y) * 12 + (mo - e.mo)

  if gap < 0 then gap = 0 end

  local n = math.floor(gap / step)

  for _ = 1, 5 do
    local total = (e.y * 12 + (e.mo - 1)) + n * step
    local cy = math.floor(total / 12)
    local cm = total % 12 + 1

    if (cy > y) or (cy == y and cm >= mo) then
      if e.d <= M.daysInMonth(cy, cm) then
        if (cy > y) or (cm > mo) or (e.d >= d) then return cy, cm, e.d end
      end
    end

    n = n + 1
  end

  return nil
end

--- How long until the next time that event happens, in ms, or nil.
--
-- **The second value says whether something was too far** (`true`), and it is not a detail: a nil with «too far» is what
-- makes the app hold a promise in stages, and a nil without this —an event without an hour, or one that has already passed— must
-- arm nothing at all.
--
-- **An event without an hour promises nothing**: it has no moment, and a warning at midnight would be a waking at an hour nobody has chosen.
function M.msToNext(e, now)
  if not e or not now or not now.year or not now.hour then return nil end
  if not e.h or not e.m then return nil end

  local y, mo, d = nextDate(e, now.year, now.month, now.day)

  if not y then return nil end

  local here = minutesOfEpoch(now.year, now.month, now.day, now.hour, now.min)
  local delta = minutesOfEpoch(y, mo, d, e.h, e.m) - here

  -- **Zero is not «now»**: what the chip gives is the hour and the minute and not the second, so a delta of zero means
  -- «this same minute». A promise armed at zero would ring again at the moment of being armed, and today's hour that has already
  -- passed is sent to the next day of the repeat.
  if delta <= 0 then
    if e.rep == M.Once then return nil end

    y, mo, d = M.addDays(now.year, now.month, now.day, 1)
    y, mo, d = nextDate(e, y, mo, d)

    if not y then return nil end

    delta = minutesOfEpoch(y, mo, d, e.h, e.m) - here
  end

  if delta <= 0 then return nil end
  if M.MaxMs > 0 and delta * 60000 > M.MaxMs then return nil, true end

  return delta * 60000
end

--- Which event is the next one, how long is left of it, and whether some event was out of the reach of one promise.
function M.soonest(list, now)
  local best, bestMs, tooFar = nil, nil, false

  for i = 1, #list do
    local ms, far = M.msToNext(list[i], now)

    if far then tooFar = true end
    if ms and (not bestMs or ms < bestMs) then
      best, bestMs = i, ms
    end
  end

  return best, bestMs, tooFar
end

-- ================================================================ the file

--- A row of the list of a day: the hour and what it is. **Short on purpose** —a row of this system is cut and not
-- split— and the repeat is not there: the line below the list says it when a finger marks the row.
--
-- **Three shapes and not one**: `all day` for the day that has no hour, `08:00-09:00` for the range, and `13:00` for the hour
-- that is a moment and not a piece.
function M.rowOf(e)
  if not e.h then return 'all day  ' .. e.title end
  if e.eh then
    return string.format('%02d:%02d-%02d:%02d  %s', e.h, e.m, e.eh, e.em, e.title)
  end

  return string.format('%02d:%02d  %s', e.h, e.m, e.title)
end

--- The hour field of a line: the three shapes in one place, so the screen has to write it and the file has to
-- read it the same way.
function M.timeOf(e)
  if not e.h then return M.AllDay end
  if e.eh then
    return string.format('%02d:%02d-%02d:%02d', e.h, e.m, e.eh, e.em)
  end

  return string.format('%02d:%02d', e.h, e.m)
end

--- One line of the file, as text.
function M.lineOf(e)
  return string.format('%04d-%02d-%02d|%s|%s|%s|%s', e.y, e.mo, e.d, M.timeOf(e), e.rep, e.title,
                       e.note or '')
end

--- The whole list, as the file holds it.
function M.textOf(list)
  local out = {}

  for i = 1, #list do
    out[#out + 1] = M.lineOf(list[i])
  end

  return table.concat(out, '\n') .. (#out > 0 and '\n' or '')
end

--- What a line of the file means, or nothing.
--
-- **The hour field can say three things**, and a line that says another one is counted as unreadable and it is said:
-- `HH:MM`, the range `HH:MM-HH:MM`, and `--:--` for the day that has no hour at all.
function M.eventOf(line)
  local y, mo, d, when, rep, title, note =
    string.match(line, '^(%d%d%d%d)%-(%d%d)%-(%d%d)|([%d:%-]+)|([%-DWMTQY])|([^|]*)|(.*)$')

  if not y then return nil end

  local e = {
    y = tonumber(y), mo = tonumber(mo), d = tonumber(d),
    rep = rep,
    title = title,
    note = note or '',
  }

  if not M.validDate(e.y, e.mo, e.d) then return nil end
  if title == '' then return nil end

  if when ~= M.AllDay then
    local h, m = string.match(when, '^(%d%d):(%d%d)$')
    local eh, em

    if not h then
      h, m, eh, em = string.match(when, '^(%d%d):(%d%d)%-(%d%d):(%d%d)$')
    end

    if not h then return nil end

    e.h, e.m = tonumber(h), tonumber(m)

    if e.h > 23 or e.m > 59 then return nil end

    if eh then
      e.eh, e.em = tonumber(eh), tonumber(em)

      -- **An end that is not after the start is not a range**: the line is not an event, and saying it is better
      -- than drawing an event of zero minutes that the person has not written.
      if e.eh > 23 or e.em > 59 then return nil end
      if e.eh * 60 + e.em <= e.h * 60 + e.m then return nil end
    end
  end

  return e
end

--- The list and the number of lines that could not be read.
--
-- **A line that is not an event is counted and not swallowed**: the file is text and somebody can edit it by hand, and a list
-- that comes out short in silence is a defect.
function M.parse(text)
  local list, bad = {}, 0

  for line in string.gmatch(text or '', '[^\n]+') do
    local e = M.eventOf(line)

    if e then
      list[#list + 1] = e
    else
      bad = bad + 1
    end
  end

  return list, bad
end

--- The list, read from the file of the app.
--
-- **Here the file is read whole and not in pieces** (docs/30): `fs.read` reads any size in windows of half
-- a kilobyte and what remains as a limit is the memory of the interpreter, so the walk from four kilobytes to
-- four kilobytes of the paper design is not needed here.
function M.load(path)
  local text, why = fs.read(path)

  if text == nil then
    -- **A file that is not there is not an error**: the first time an agenda is opened there is nothing, and that is an
    -- empty agenda and not a failure.
    if why == nil or why.code == 'E_NOENT' then return {}, 0 end

    return nil, why.code or why
  end

  return M.parse(text)
end

--- The list, written back. **The whole file**, because a change can be anywhere.
--
-- And `fs.write` is **atomic** —it writes a temporary and renames it—, so a write that dies halfway does not leave
-- half an agenda under the name of the whole one (docs/30, docs/70).
function M.save(path, list)
  local written, why = fs.write(path, M.textOf(list))

  if type(written) ~= 'number' then return false, (why and why.code) or why or 'no room' end

  return true
end

return M
