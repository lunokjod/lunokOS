-- weather: **both answers of OpenWeatherMap on the disk, and what they say, with the age in sight** (0.199.0). It does this:
--
--   1. It looks whether the board has credentials in `/data/weather/openweather.txt` (`appid=`, `lat=`, `lon=`). If it has none, it is
--      done: nothing is downloaded and the page says that it can be written with the gear.
--   2. If it has them, it looks at `now.json` and `forecast.json` of `/data/weather/`: **the hour of the file** says whether they are older than
--      **three hours**. If they are —or if they are not there— both answers of 2.5 are downloaded again. When the disk does not know the hour,
--      the mark of `kept.txt` rules, which is that of the clock that does not jump (0.200.73).
--   3. And it **shows what the files hold**, be it from now or from hours ago. The title of the page is **the place** —the `name` of
--      the answer of now— and below, smaller, the notice of when it is: `Data from 3 h ago` or `Data from just now`. An old figure
--      said as old is a figure that serves; the same figure without saying it is a lie. **The days and the hours are
--      graphs** —three per page, with the days on the axis below— and the page is painted with two inks —ink and paper— (0.200.37).
--
-- **The age is the one of the file and not a mark apart** (0.199.0): littlefs keeps the hour of modification and the card too, and
-- `fs.stat(...).mtime` gives it in seconds of the epoch. **But that is only true if the board knows which hour it is**: `mtime` and
-- `time.now()` come from the same clock, and a board that has never been set to the hour answers zero to both, which means that
-- the age cannot be worked out and the app came back to download **on every opening** —two pages every time, until the mount could not do the
-- task of the download— (0.200.73). Since then what can be tried is what rules: if the disk does not give the age, the
-- mark of when it was downloaded with the clock that does not jump (`kept.txt`, `time.mono_ms()`) rules, and where nothing can be known either
-- it is downloaded once per power-on and that is it. **And an attempt that did not arrive is kept all the same**, and it is not tried again until after ten
-- minutes inside the same power-on: a board short of memory must not ask for two pages every time somebody opens the page
-- (docs/30, docs/70, docs/75).
--
-- **And the key and the place are written on the page** (0.199.4, the owner: *«When the app fails it does not let you into the app's Settings»*):
-- the gear button opens the page of `appid`, `lat` and `lon` and keeps **the same file that the app reads**, which means that a
-- board without credentials —or with a key that the service refuses— can be fixed from the glass and not by asking for a text editor.
-- An app that says «write it in a file» and does not let you write it is not a finished app.
--
-- **And that is why it does have a `state` session** (0.199.4): two pages and three text boxes are a shape that must come back as the
-- person left it —the text written and not yet kept too, because the keyboard band changes the height of the view and remakes
-- the page— (docs/30 § «The `state` session»). It closes with what closes any page of this house: the cross of the card
-- of the bar and the pinch from big to small (docs/30, docs/45).

local function say(t) console.print('weather: ' .. t) end

local CONFIG = fs.data('openweather.txt')
local NOW_JSON = fs.data('now.json')
local FORECAST_JSON = fs.data('forecast.json')
-- **When they were downloaded, for the boards that do not know which hour it is** (0.200.73): the age of the answers is read from the disk's
-- hour and that is the truth *only when the board has an hour*. A board whose clock was never set —no network time, no coin cell, a
-- cell that died— answers zero to `time.now()`, which means that `mtime` cannot be compared with anything and the app, before, came back to download
-- **on every opening**, which is what the owner saw as *«of an age this disk does not keep»* and, behind it, *«no room for download»*: two
-- downloads per opening until the mount was left with no room for the task of the download. This file keeps two things in
-- one line: `mono` (the clock that counts since the board was switched on, `time.mono_ms()`) and `at` (the real hour, or zero if there was
-- none). With that the age can be said **inside one same power-on** even if the board does not know which hour it is (docs/30, docs/70).
local KEPT = fs.data('kept.txt')

-- **How often the service is asked again** (0.200.46, the owner: *«change it to 3h instead of 24h»*): the forecast of the service
-- is a piece every three hours and never a new one inside a piece, which means that asking for it more often is asking for the same —and
-- a `forecast.json` of a day ago has already lost eight of the forty pieces—. Three hours is the step of the file itself, and what
-- rules is still the `mtime` and not a counter (docs/30, docs/70).
local kFresh = 3 * 60 * 60
local kTimeoutMs = 22000
-- What a page that the system has answered `E_BUSY` waits: the radio is doing another thing and the document says that
-- this is a «later» —six attempts are seven and a half seconds of wait, which is the connection round or the window of the three
-- segons (docs/30).
local kBusyTries, kBusyWaitMs = 6, 1500
-- **And when a download has not arrived, it is not asked for again at once** (0.200.73): a board that answered «no room for the download
-- task» answers the same a minute later, and what the owner saw was the app asking for two pages every time he opened it until the mount could not
-- do the task. Ten minutes is what can be tried once more without the page looking broken, and the mark is kept with the
-- clock that does not jump, which means that a board restarted tries it again at once, which is what it has to do (docs/30, docs/75).
local kRetryAfterFailure = 10 * 60
-- **The history of the answers** (0.200.53, the owner: *«it must keep the previous files before downloading the new ones to make
-- history»*): every pair of answers that the service gives is a moment of the sky, and the next moment does not replace it without
-- leaving a trace. The last eight pairs —a whole day of three-hour answers— live in `history/` of the ground of the app, with
-- the day and the hour of the answer in the name, and the one that goes when the shelf is full is the oldest (docs/30, docs/70).
local kHistory = 8
local kHistoryDir = 'history'

local DEG = string.char(176)
-- **Two inks and that is it** (0.199.6, the owner: *«DO NOT USE LIGHT GREY COLOUR»*): the hierarchy of this page is made by **the size**, as in
-- `meteo` and in `agenda`, and a light grey on this glass is not a fainter tone but a letter that is read worse (docs/30).
local INK, PAPER = 0, 15
-- **The middle dot of the Latin-1 set** (0xB7) and not the UTF-8 character: what is drawn is one byte (0.200.38).
local kDot = string.char(0xB7)

-- The sizes of the paper project in pixels of line, asked of the face the system draws with: the same page at the same
-- physical size on both boards (docs/45 § 3).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end
  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end
  return scale
end

local kSmall = scale_for(33)
local kBody = scale_for(43)
local kTitle = scale_for(57)
local kBig = scale_for(96)

-- The margin, the two header keys and the strip are the house's numbers —the same as the Jellyfin—: the keys are
-- seven millimetres —the least a finger is given (docs/93): they were 56 x 48 px— and the strip 63 px, and the page
-- of the app starts under them (docs/30, docs/45).
local Margin = 12
-- **Nine millimetres** of the glass for the switch of the receiver (docs/93): what a finger touches is that and never
-- less than seven, and the house takes the round one.
local kKeyH = 84
local GearW, GearH = 65, 65
local TabH = 63
local Gap = 8

-- **It is not asked whether there is glass**: the manifest says `needs: display` and the system does not let this page start on a board that
-- has none (1.0.19, the owner: *«since the manifest gives the list of capabilities, the apps do not need to ask whether there is glass or not»*).
local wid, hei = 0, 0
do
  local c = ui.caps()
  wid, hei = c.width, c.height
end
-- **What this board is**: the switch of the receiver of the sky is only offered where the page can ask it (docs/30, docs/50).
local caps = sys.caps()

-- ---------------------------------------------------------------- the shape that is remembered

-- **The text written and not yet kept is shape and not data** (0.199.4): the keyboard band changes the height of the view and the
-- page is made again, and what the boxes hold must come from the app and not from the control that has gone (docs/30).
local kLayout = 'v4'
local kStateBytes = 1024
local state_block = nil

local page = 'main'    -- 'main' (Now), 'days', 'hours' or 'settings'
local focus_ = ''      -- the name of the control where the circle was
local typed = nil      -- what is being written and has not been kept
local asked = nil      -- what a hook has asked for and the loop does: 'gear', 'refresh', 'save' or 'tab'
local asked_tab = 0    -- which tab the finger has asked for, when `asked` is 'tab'
local again = false    -- the whole work has to be done again (the credentials have changed or refresh asked)
local forced = false   -- the next work is a manual refresh and ignores the three hours and the retry wait
local note = ''        -- the only line that the Settings page has to say that a thing has not gone well
local current = { appid = '', lat = '', lon = '', gps = 'off' }   -- what the file says right now
local painted_ = ''    -- the page that is on the glass: changing it wants a clean pass
local gear_from_ = ''  -- the page where the person was when the gear was pressed

-- A box says what is being written if there is any, and what the file says if not. And what is written is kept in the app on every
-- key, because the page will be made again (the band, a turn) and the new control knows nothing of the old one.
local function value_of(name)
  if typed ~= nil and typed[name] ~= nil then return typed[name] end
  return current[name] or ''
end

local function the_state()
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
  if block == nil then return end
  block:clear()
  -- **What is in the boxes** and not what has been written this while: a box that has not been touched is worth what the
  -- file says, and keeping it empty would make the page come back with a number erased that nobody has erased.
  block:write(0, string.format('layout=%s\npage=%s\nfocus=%s\nappid=%s\nlat=%s\nlon=%s\ngps=%s\n', kLayout, page,
                               focus_, value_of('appid'), value_of('lat'), value_of('lon'), value_of('gps')))
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, block:size()) or ''
  local at = {}
  for line in text:gmatch('[^\r\n]+') do
    local k, v = line:match('^([%w_]+)=(.*)$')
    if k ~= nil then at[k] = v end
  end
  -- A shape of another version is thrown away and the page is made as if it were the first time.
  if at.layout ~= kLayout then return end
  if at.page == 'days' or at.page == 'hours' or at.page == 'settings' then page = at.page end
  if at.focus ~= nil then focus_ = at.focus end
  if at.appid ~= nil or at.lat ~= nil or at.lon ~= nil then
    typed = { appid = at.appid or '', lat = at.lat or '', lon = at.lon or '', gps = at.gps or 'off' }
  end
end

-- ---------------------------------------------------------------- what is written on the Settings page

-- What each box says and what it is worth now: the three numbers that the app asks the person for.
local kFields = {
  { name = 'appid', says = 'API key (appid) from OpenWeatherMap' },
  { name = 'lat', says = 'Latitude, for example 41.4120' },
  { name = 'lon', says = 'Longitude, for example 2.1483' },
}

local gear, refresh_button, strip, save_button = nil, nil, nil, nil
local lists = {}          -- what the page of the glass has of lists (one)
local boxes, captions = {}, {}
local toggles = {}        -- the switches of the page of the settings (one, the receiver of the sky)

local Titles = { 'Now', 'Days', 'Hours' }
local TabOf = { main = 1, days = 2, hours = 3 }
local Pages = { 'main', 'days', 'hours' }

local function let_go()
  if gear ~= nil then gear:release() gear = nil end
  if refresh_button ~= nil then refresh_button:release() refresh_button = nil end
  if strip ~= nil then strip:release() strip = nil end
  if save_button ~= nil then save_button:release() save_button = nil end
  for _, one in ipairs(lists) do one:release() end
  for _, one in ipairs(boxes) do if one.box ~= nil then one.box:release() end end
  for _, one in ipairs(toggles) do if one ~= nil then one:release() end end
  for _, one in ipairs(captions) do one:release() end
  lists, boxes, captions, toggles = {}, {}, {}, {}
end

local function build_gear()
  gear = ui.button(GearW, GearH)
  if gear == nil then return end
  gear.icon = 'settings'
  gear.on_click = function()
    focus_ = 'gear'
    asked = 'gear'
    save_state()
  end
  gear:place(wid - Margin - GearW, Margin)
end

-- The refresh key shares the gear's size and carries only the circular-arrow icon; the loop asks for both answers again.
local function build_refresh()
  refresh_button = ui.button(GearW, GearH)
  if refresh_button == nil then return end
  refresh_button.icon = 'reboot'
  refresh_button.on_click = function()
    focus_ = 'refresh'
    asked = 'refresh'
    save_state()
  end
  refresh_button:place(wid - Margin - 2 * GearW - Gap, Margin)
end

-- **The strip of tabs is the one of the system** (0.199.7): three pages —what it does now, the days and the hours— and the finger and the dial
-- turn them like any other app of this house (docs/30, docs/45).
local function build_strip()
  strip = ui.tabs(wid - 2 * Margin, TabH)
  if strip == nil then return end
  strip.items = Titles
  strip.index = TabOf[page] or TabOf[painted_] or 1
  strip.on_change = function(self, index)
    focus_ = 'strip'
    asked, asked_tab = 'tab', index
    save_state()
  end
  strip:place(Margin, Margin + GearH + Gap)
end

local function page_top() return Margin + GearH + Gap + TabH + Gap end

-- A list of the house, with the sizes of the page: the foot of the pager comes with the control. **The letter of the rows is the
-- small one and not the one of the body** (0.199.7): a row has three places of one line and what does not fit the control cuts it, which means that
-- the smaller the letter the more data goes in (docs/30 § `ui.list`).
local function a_list(y, items, lines, separate)
  if y >= hei - Margin then return nil end
  local list = ui.list(wid - 2 * Margin, hei - Margin - y)
  if list == nil then return nil end
  list.items = items
  list.scale = kSmall
  if lines == 2 then
    list.row_height = 2 * ui.line_height(kSmall) + 10
  else
    list.row_height = ui.line_height(kSmall) + 8
  end
  list.separator = (separate == true)
  -- **The detail of a row, in ink and not in grey** (0.200.38, and it is the rule of 0.199.6 that this page had lost): the
  -- list draws its `detail` —the number on the right— in `dim`, which is born in the eight, and the eight on this glass is not a fainter
  -- tone but a letter that is read worse (the owner: *«DO NOT USE LIGHT GREY COLOUR»*). The hierarchy is made by the size (docs/30).
  list.dim = INK
  list:place(Margin, y)
  lists[#lists + 1] = list
  return list
end

-- The room of a line of a row: the title and the subtitle share what the detail leaves, and the system cuts both at the
-- same place. What is measured here is what fits for real (docs/30 § `ui.list`).
local function row_room(detail, scale)
  local used = 0
  if detail ~= nil and detail ~= '' then used = ui.text_width(detail, scale) + 12 end
  local room = wid - 2 * Margin - 16 - used
  if room < 0 then room = 0 end
  return room
end

-- ---------------------------------------------------------------- the page

local place, notice, problem = '', '', nil

-- **The JSON is read without a tree**: the two answers are small and the page wants six numbers and a list of days, and a
-- parser of the whole document would be memory nobody needs (docs/30, docs/75).
local function num(t, k)
  local v = t and t:match('"' .. k .. '"%s*:%s*(-?%d+%.?%d*)')
  return v and tonumber(v) or nil
end

local function word(t, k)
  return t and t:match('"' .. k .. '"%s*:%s*"(.-)"') or nil
end

local function box(t, k)
  -- **A key that is an array is found too** (0.199.4): `"weather":[{"description":…}]` is what the service gives, and with
  -- the key asked only as an object the description of the sky was never written.
  local at = t and t:find('"' .. k .. '"%s*:%s*%[?%s*{')
  if at == nil then return nil end
  local from = t:find('{', at)
  local _, stop = t:find('^%b{}', from)
  return stop and t:sub(from, stop) or nil
end

local function degree(v)
  if v == nil then return '--' end
  return string.format('%d%s', math.floor(v + 0.5), DEG)
end

local Months = { 'Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec' }
local Weekdays = { 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun' }
local Where = { 'N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW' }

-- **The first day of the week is the system's** (`time.week`): the name of a day cannot say one thing and the calendar another.
local function weekday_word(wday)
  local first = 1
  if time.week ~= nil then
    local got = time.week()
    if got == 7 then first = 7 end
  end
  return Weekdays[((wday or 1) - first) % 7 + 1] or '?'
end

local function clock_of(epoch)
  if epoch == nil then return '--:--' end
  local d = time.date(epoch)
  return string.format('%02d:%02d', d.hour or 0, d.min or 0)
end

local function day_word(epoch)
  local d = time.date(epoch or 0)
  return string.format('%s %d %s', weekday_word(d.wday), d.day or 0, Months[d.month or 1] or '')
end

local function from_where(deg)
  if deg == nil then return nil end
  return Where[math.floor(((deg % 360) / 45) + 0.5) % 8 + 1]
end

--[[
**A PIECE OF THREE HOURS, WITH EVERYTHING THE SERVICE GIVES IN IT** (0.199.7, the owner: *«forecast.json has several days of information, I do not
believe that only the days and the temperature are said. Use all the information»*). It is read once and what the page does not show
is not because it is not there (docs/30).
]]
local function a_piece(part)
  local mainp = box(part, 'main')
  local windp = box(part, 'wind')
  local cloudsp = box(part, 'clouds')
  local skyp = box(part, 'weather') or ''
  local rainp = box(part, 'rain') or ''
  local snowp = box(part, 'snow') or ''
  local sysp = box(part, 'sys') or ''
  return {
    when = num(part, 'dt'),
    temp = num(mainp, 'temp'), feels = num(mainp, 'feels_like'),
    min = num(mainp, 'temp_min'), max = num(mainp, 'temp_max'),
    humidity = num(mainp, 'humidity'), pressure = num(mainp, 'pressure'),
    sea = num(mainp, 'sea_level'), grnd = num(mainp, 'grnd_level'),
    says = word(skyp, 'description'), sky = word(skyp, 'main'), icon = word(skyp, 'icon'),
    wind = num(windp, 'speed'), deg = num(windp, 'deg'), gust = num(windp, 'gust'),
    clouds = num(cloudsp, 'all'), pop = num(part, 'pop'),
    rain = num(rainp, '3h') or num(rainp, '1h'),
    snow = num(snowp, '3h') or num(snowp, '1h'),
    vis = num(part, 'visibility'), pod = word(sysp, 'pod'),
  }
end

-- The forty pieces of three hours of the file, from the first to the last.
local function pieces()
  local body = fs.read(FORECAST_JSON) or ''
  local out = {}
  local at = body:find('"list"%s*:%s*%[')
  if at == nil then return out end
  local i = body:find('{', at)
  while i ~= nil do
    local _, stop = body:find('^%b{}', i)
    if stop == nil then break end
    out[#out + 1] = a_piece(body:sub(i, stop))
    i = body:find('{', stop + 1)
  end
  return out
end

--[[
**The days come out of their pieces** (0.199.7): the service gives thirty-two hours and never a summary per day, and the summary is what
a person reads. The low is the one of the pieces, the high too, the rain is added to it and the sky is what has been said most —an
average of words means nothing—, which means that no number of the page is invented (docs/30).
]]
local function days_of(ps)
  local out, by_day = {}, {}
  for _, p in ipairs(ps) do
    if p.when ~= nil then
      local d = time.date(p.when)
      local key = string.format('%d-%02d-%02d', d.year or 0, d.month or 0, d.day or 0)
      local one = by_day[key]
      if one == nil then
        one = { when = p.when, n = 0, humidity = 0, pressure = 0, clouds = 0, rain = 0, snow = 0,
                feels = 0, n_feels = 0, says = '', said = {}, wind = 0, gust = 0, deg = nil, pop = 0, vis = nil }
        by_day[key] = one
        out[#out + 1] = one
      end
      one.n = one.n + 1
      if p.min ~= nil and (one.min == nil or p.min < one.min) then one.min = p.min end
      if p.max ~= nil and (one.max == nil or p.max > one.max) then one.max = p.max end
      if p.humidity ~= nil then one.humidity = one.humidity + p.humidity end
      if p.feels ~= nil then one.feels = one.feels + p.feels one.n_feels = one.n_feels + 1 end
      if p.pressure ~= nil then one.pressure = one.pressure + p.pressure end
      if p.clouds ~= nil then one.clouds = one.clouds + p.clouds end
      if p.rain ~= nil then one.rain = one.rain + p.rain end
      if p.snow ~= nil then one.snow = one.snow + p.snow end
      if p.pop ~= nil and p.pop > one.pop then one.pop = p.pop end
      if p.wind ~= nil and p.wind > one.wind then one.wind = p.wind one.deg = p.deg end
      if p.gust ~= nil and p.gust > one.gust then one.gust = p.gust end
      if p.vis ~= nil and (one.vis == nil or p.vis < one.vis) then one.vis = p.vis end
      if p.says ~= nil and p.says ~= '' then
        one.said[p.says] = (one.said[p.says] or 0) + 1
        if one.said[p.says] > (one.said[one.says] or 0) then one.says = p.says one.icon = p.icon end
      end
    end
  end
  for _, one in ipairs(out) do
    if one.n > 0 then
      one.humidity = one.humidity / one.n
      one.pressure = one.pressure / one.n
      one.clouds = one.clouds / one.n
    end
    if (one.n_feels or 0) > 0 then one.feels = one.feels / one.n_feels else one.feels = nil end
    one.n_feels = nil
    one.said = nil
  end
  return out
end

-- **The drawing is the file that the name of the icon says** (0.199.9): the answer carries `icon` —`01d`, `10n`…— and the eighteen
-- files with these names live in `res/` of the app, which is what `ui.image` and `cv:image` can read (docs/30, docs/70). Which
-- means that to paint the sky no table is needed: the table of the codes is to say it with words when the service does not.
local kSkins = '/apps/weather/res/'

local function skin_of(icon)
  if icon == nil or icon == '' then return nil end
  return kSkins .. icon .. '.png'
end

-- **What does not fit is not written halfway** (docs/30): the parts are added while they fit, and the line stops at a word and
-- not in the middle of a number.
local function joined(parts, scale, room)
  local out = ''
  for _, one in ipairs(parts) do
    if one ~= nil and one ~= '' then
      -- **The middle dot is one byte and not two** (0.200.38): the file is UTF-8 and the glass draws the Latin-1 set byte by byte,
      -- which means a `·` written here came out as two letters —`Â·`, an accent and a dot— in the pressure row.
      local next_one = (out == '') and one or (out .. '  ' .. kDot .. '  ' .. one)
      if ui.text_width(next_one, scale) > room then return out end
      out = next_one
    end
  end
  return out
end

-- A word that does not fit is carried to the next line and not cut in half (the house rule of a page that says things,
-- docs/30): the same shape every app of this system uses.
local function wrap_at(text, scale, room)
  local lines, line = {}, ''
  for word in tostring(text):gmatch('%S+') do
    local next_line = (line == '') and word or (line .. ' ' .. word)
    if line ~= '' and ui.text_width(next_line, scale) > room then
      lines[#lines + 1] = line
      line = word
    else
      line = next_line
    end
  end
  if line ~= '' then lines[#lines + 1] = line end
  return lines
end

--[[
THE PAGE OF WHAT IT DOES NOW (0.199.7): the place and since when it is at the top, the big degree, and **every figure of `now.json` in a
list of the system** —what the service has not sent is not invented and its row does not come out— (the owner: *«now.json does not have much meat... but
forecast.json has several days of information»*, and the list is what makes what is there be seen).
]]
--[[
**THE SUN THAT RISES AND THE ONE THAT SETS, IN A DRAWING AND NEXT TO THE DEGREE** (0.3.0, the owner: *«In the Weather app put the information of "sun rise" and
"sun set" in a more graphical way: next to where the location is in big text along with the weather icon and the temperature… on the right
there is room for the sunrise and sunset icon. Put the sunrise hour over the sunrise icon and the sunset hour under the sunset
icon. It will be easier to understand.»*). Before it was a row of the list —`Sun 07:14 / 17:52`— that had to be read to know what it said.

**The drawing is what he asked for** (0.3.0, second round: *«the two icons side by side. The sun is ridiculous, you should show a
sun cut by the ground and an arrow up and the other the same drawing with an arrow down»*): a **disc crossed by the line of the
ground** and, next to it, **the arrow that says which of the two things it is** —up the one that rises, down the one that sets—, with the **two
icons one next to the other**. The hour of the one that rises goes **over its icon** and the one of the set **under its own**, which
means that what is read is the path of the sun: it goes up on the left, down on the right (docs/30, docs/45).
]]
--[[
**A line with round ends** (1.9.5, the owner: *«the edges of the horizon rounded»*): the glass has no strokes with caps, which
means that what makes an end round is **taking its corners away** —the top and bottom rows come in two pixels and the middle ones
do not—. At four pixels of thickness a stick is seen and not a box, which is what makes the horizon look drawn and not a rectangle
(docs/30).
]]
local function a_rounded_bar(x, y, w, thick)
  for row = 0, thick - 1 do
    local inset = (row == 0 or row == thick - 1) and 2 or 0
    ui.rect(x + inset, y + row, w - 2 * inset, 1, INK, 'du')
  end
end

--[[
**A real arrow** (1.9.5, the owner: *«and make the arrow well. thicker»*): a shaft of four pixels and a **solid triangular head**,
which is what is read at this size. Before it was three thin lines —a shaft and two wings— and what was seen was a needle; now the
head grows row by row from the tip to the width of its column, with the shaft in the middle (docs/30).
]]
local function an_arrow(ax, top, bottom, half, thick, rising)
  local stem = thick
  local stem_from = rising and (top + half) or top
  local stem_to = rising and bottom or (bottom - half)
  if stem_to > stem_from then
    ui.rect(ax - math.floor(stem / 2), stem_from, stem, stem_to - stem_from + 1, INK, 'du')
  end
  for i = 0, half do
    local w = 2 * i + stem
    local row = rising and (top + i) or (bottom - i)
    ui.rect(ax - math.floor(w / 2), row, w, 1, INK, 'du')
  end
end

local function paint_sun(x, y, side, rising)
  -- **The sun, cut by the horizon** (1.9.4): the `sun` glyph of Font Awesome is painted whole, **everything that stays under the
  -- line is erased** and the line —four pixels thick and with round ends— passes over it. What is seen is half a sun, which is the drawing
  -- of the rise and of the set that everybody makes, and not a sun with a line on top (docs/45).
  local arrow_w = math.max(13, math.floor(side / 4))
  local sun_side = side - arrow_w - 2
  local ground = y + math.floor(sun_side * 13 / 20)
  local thick = 4
  if ui.image(x, y, skin_of('01d'), sun_side, sun_side, nil, true) then
    local below = (y + sun_side) - (ground + thick)
    if below > 0 then ui.rect(x - 3, ground + thick, sun_side + 7, below, PAPER, 'du') end
  end
  a_rounded_bar(x - 3, ground, sun_side + 7, thick)
  -- And the arrow, as thick as the horizon and in its lane on the right: up the one that rises, down the one that sets. It lives **in the sky**, which
  -- means it starts at the top and ends over the line.
  local ax = x + sun_side + 2 + math.floor(arrow_w / 2)
  local half = math.max(3, math.floor(arrow_w / 2) - 1)
  an_arrow(ax, y + 1, ground - 2, half, 4, rising)
end

-- **The two icons side by side, and each hour next to its own** (0.3.0): the one of the rise on top and the one of the set below, which
-- is what makes the block read as a day and not as two figures. What has not come is not drawn —the service does not send the sun of a
-- place where there is none— and the block keeps what there is (docs/30).
local function paint_the_sun(x, y, side, gap, rise_text, set_text)
  local small = ui.line_height(kSmall)
  -- **One icon or two, and each hour centred over its own**: with the two hours there are two columns and with just one the block
  -- keeps one icon in the middle (docs/30).
  local both = (rise_text ~= '' and set_text ~= '')
  local rise_x = x
  local set_x = both and (x + side + gap) or x
  local at = y
  if rise_text ~= '' then
    ui.text(rise_x + math.floor((side - ui.text_width(rise_text, kSmall)) / 2), at, rise_text, kSmall, INK)
    at = at + small + 2
  end
  if rise_text ~= '' then paint_sun(rise_x, at, side, true) end
  if set_text ~= '' then paint_sun(set_x, at, side, false) end
  at = at + side + 2
  if set_text ~= '' then
    ui.text(set_x + math.floor((side - ui.text_width(set_text, kSmall)) / 2), at, set_text, kSmall, INK)
    at = at + small
  end
  return at - y
end

local function paint_now()
  local y = page_top()
  local room = wid - 2 * Margin - GearW - 12

  local function say_lines(text, scale, gap)
    for _, line in ipairs(wrap_at(text, scale, room)) do
      if y + ui.line_height(scale) > hei - Margin then return false end
      ui.text(Margin, y, line, scale, INK)
      y = y + ui.line_height(scale) + gap
    end
    return true
  end

  -- **The title is the place**, and **below, smaller, since when what is read is**: an old figure said as old serves
  -- (docs/30, docs/70). With no file there is no place yet and what rules is the reason.
  --
  -- **And the notice of when the figure is goes down under the temperature, not under the title** (0.200.46, the owner: *«in Now "Data form X h ago" could
  -- be under the temperature and icon and over the Feels like»*): the title is the place and the big number is the figure of who speaks, which
  -- means that the age is of the number and goes under it —between the icon and the first row— and not in between the title and the degree, where what
  -- was left was a page with three things fitted in the same band.
  if place ~= '' then say_lines(place, kTitle, 4) end
  if place == '' and notice ~= '' then
    say_lines(notice, kBody, 6)
    notice = ''
  end

  local now = fs.read(NOW_JSON) or ''
  local main = box(now, 'main')
  local skyp = box(now, 'weather') or ''
  local windp = box(now, 'wind') or ''
  local cloudsp = box(now, 'clouds') or ''
  local sysp = box(now, 'sys') or ''
  local rainp = box(now, 'rain') or ''
  local snowp = box(now, 'snow') or ''
  local coordp = box(now, 'coord') or ''
  local temp = num(main, 'temp')

  if temp ~= nil then
    local big = degree(temp)
    -- **The sun block, on the right of the degree** (0.3.0): what it takes is a column of two hours and two drawings, and it goes **on the right
    -- of the temperature and before the gear**, which is the only thing the header had empty. What the sentence of the sky can
    -- use is what is left between the degree and this block, which means it is worked out here and not there (docs/30).
    local rise_at = num(sysp, 'sunrise')
    local set_at = num(sysp, 'sunset')
    local sun_side = math.max(34, ui.line_height(kBody) + 16)
    local rise_text = (rise_at ~= nil) and clock_of(rise_at) or ''
    local set_text = (set_at ~= nil) and clock_of(set_at) or ''
    local sun_gap = 24
    local sun_w, sun_h = 0, 0
    if rise_text ~= '' or set_text ~= '' then
      local both = (rise_text ~= '' and set_text ~= '')
      sun_w = both and (2 * sun_side + sun_gap) or sun_side
      sun_w = math.max(sun_w, ui.text_width(rise_text, kSmall), ui.text_width(set_text, kSmall))
      sun_h = 2 * ui.line_height(kSmall) + sun_side + 4
    end
    local sun_x = wid - Margin - GearW - 12 - sun_w
    -- **The sky is ink over the paper, like the letter** (1.0.12, the owner: *«The weather images on the left side of the
    -- temperature come out in inverted colour? can you make the icons yourself? use fontawesome for the icon base»*). The eighteen of the
    -- service arrived white-and-grey, which on this paper could not be seen, and the turn that was given (0.200.37) was
    -- to paint them over an **ink plate**: the drawing was there, but the other way round from what the whole page does. Now the file is
    -- **alpha**: ink where the glyph is and a hole where it is not, which means the paper of the page goes through the cloud and no plate is needed.
    -- They are made by `tools/make_weather_icons.py` with the glyphs of Font Awesome 5.15.4, which is what the rest of the icons of the house does
    -- (docs/40, docs/45).
    local left = Margin
    local skin = skin_of(word(skyp, 'icon'))
    local side = ui.line_height(kBig) + 6
    if skin ~= nil then
      -- **No plate and no frame**: what is there is the drawing, and the box it leaves is the same that the plate took so that
      -- the big degree does not move from its place between one answer and the next (docs/30).
      if ui.image(Margin, y + 4, skin, side - 10, side - 10, nil, true) then left = Margin + side + 6 end
    end

    ui.text(left, y, big, kBig, INK)
    local says = word(skyp, 'description') or ''
    local under_says = nil
    if says ~= '' then
      -- **The whole word or none** (0.200.38): what the service says about the sky was drawn next to the big degree with what
      -- fitted in the first line, and `broken clouds` arrived there as a lonely `broken`. Now, if it does not fit whole, the sentence goes under
      -- the number, where it has the whole width (docs/30).
      local room_says = sun_x - 12 - (left + ui.text_width(big, kBig) + 20)
      local lines_says = wrap_at(says, kBody, room_says)
      local whole = (#lines_says == 1)
      if whole then
        ui.text(left + ui.text_width(big, kBig) + 20, y + ui.line_height(kBig) - ui.line_height(kBody), lines_says[1], kBody, INK)
      end
      if not whole then under_says = wrap_at(says, kSmall, wid - 2 * Margin) end
    end
    -- **And the sun is painted here, with the height of the row already decided**: the block can be a little taller than the big degree, and what
    -- comes after it must not land on top (docs/30).
    if sun_w > 0 then
      paint_the_sun(sun_x, y, sun_side, sun_gap, rise_text, set_text)
    end
    y = y + math.max(ui.line_height(kBig), sun_h) + 4
    -- **And the sky that does not fit at the side goes UNDER the number and the icon** (0.200.46): before its lines were painted with the
    -- same `y` as the big degree —the `broken clouds` fell on the number and on the icon— and, on top of that, the `y` moved on again
    -- by the big line, which means an empty band was left before the first figure (the owner: *«the Weather app has many overlapping
    -- texts»*). One thing and not two: the number, and what does not fit, just under it.
    if under_says ~= nil then
      for _, line in ipairs(under_says) do
        if y + ui.line_height(kSmall) > hei - Margin then break end
        ui.text(Margin, y, line, kSmall, INK)
        y = y + ui.line_height(kSmall) + 2
      end
    end
  end

  -- **And since when, under the number** (0.200.46): the sentence that makes an old figure serve without lying.
  if notice ~= '' then
    y = y + 6
    say_lines(notice, kSmall, 4)
  end
  if problem ~= nil and #problem > 0 then
    if say_lines(problem, kSmall, 2) then y = y + 2 end
  end

  --[[
  **Every number the service has sent, with its name** (0.199.7): a row of the list has three places —the name, the number and
  a line below for what does not fit— and what the service has not sent is not invented: its row does not come out (docs/30).
  ]]
  local facts = {}
  local room_line = wid - 2 * Margin - 24
  local function fact(name, detail, extra)
    if (detail ~= nil and detail ~= '') or (extra ~= nil and extra ~= '') then
      facts[#facts + 1] = { title = name, detail = detail or '', subtitle = extra }
    end
  end

  if num(main, 'feels_like') ~= nil then fact('Feels like', degree(num(main, 'feels_like'))) end
  if num(main, 'temp_min') ~= nil then
    fact('Low and high', degree(num(main, 'temp_min')) .. ' / ' .. degree(num(main, 'temp_max')))
  end
  fact('Sky', word(skyp, 'main'), word(skyp, 'description'))
  if num(main, 'humidity') ~= nil then fact('Humidity', string.format('%d%%', math.floor(num(main, 'humidity') + 0.5))) end
  if num(main, 'pressure') ~= nil then
    local extra = nil
    if num(main, 'sea_level') ~= nil or num(main, 'grnd_level') ~= nil then
      local parts = {}
      if num(main, 'sea_level') ~= nil then parts[#parts + 1] = string.format('sea %d', math.floor(num(main, 'sea_level') + 0.5)) end
      if num(main, 'grnd_level') ~= nil then parts[#parts + 1] = string.format('ground %d', math.floor(num(main, 'grnd_level') + 0.5)) end
      extra = joined(parts, kSmall, room_line)
    end
    fact('Pressure', string.format('%d hPa', math.floor(num(main, 'pressure') + 0.5)), extra)
  end
  if num(windp, 'speed') ~= nil then
    local said = string.format('%.1f m/s', num(windp, 'speed'))
    if from_where(num(windp, 'deg')) ~= nil then said = said .. ' ' .. from_where(num(windp, 'deg')) end
    fact('Wind', said, (num(windp, 'gust') ~= nil) and string.format('gusts %.1f m/s', num(windp, 'gust')) or nil)
  end
  if num(cloudsp, 'all') ~= nil then fact('Clouds', string.format('%d%%', math.floor(num(cloudsp, 'all') + 0.5))) end
  if num(now, 'visibility') ~= nil then fact('Visibility', string.format('%.1f km', num(now, 'visibility') / 1000)) end
  if num(rainp, '1h') ~= nil then fact('Rain, an hour', string.format('%.1f mm', num(rainp, '1h'))) end
  if num(rainp, '3h') ~= nil then fact('Rain, 3 hours', string.format('%.1f mm', num(rainp, '3h'))) end
  if num(snowp, '1h') ~= nil then fact('Snow, an hour', string.format('%.1f mm', num(snowp, '1h'))) end
  if num(snowp, '3h') ~= nil then fact('Snow, 3 hours', string.format('%.1f mm', num(snowp, '3h'))) end
  -- **The sun is no longer a row** (0.3.0): what was `Sun 07:14 / 17:52` is read now in the drawing of the header, next to the
  -- temperature, and a figure twice on the same page is a page that has one too many (docs/30).
  if num(coordp, 'lat') ~= nil then
    fact('Coordinates', nil, string.format('%.4f, %.4f', num(coordp, 'lat'), num(coordp, 'lon')))
  end
  if word(now, 'name') ~= nil then
    local said = word(now, 'name')
    if word(sysp, 'country') ~= nil then said = said .. ', ' .. word(sysp, 'country') end
    fact('Where', said)
  end
  if num(now, 'dt') ~= nil then fact('The answer', clock_of(num(now, 'dt')), day_word(num(now, 'dt'))) end

  if #facts == 0 then
    ui.text(Margin, y, 'the file has nothing to say', kBody, INK)
    return
  end

  local list = a_list(y, facts, 2, true)
  if list ~= nil then list.on_focus = function(self, on) if on then focus_ = 'facts' end end end
end

--[[
**A GRAPH IS WHAT THIS PAGE KNOWS HOW TO DRAW** (0.200.37, the owner: *«Show "Days" with graphs, not as a list»* and
*«The "Hours" tab is horrible, a simple log, show it graphically»*). A graph is the title, the highest and the lowest
number of the scale on the left, the ground line, and each series as **a line with its points and its numbers**.

**No grid and no light grey** (0.199.6, the owner: *«DO NOT USE LIGHT GREY COLOUR»*): what makes a graph readable on this
glass is the shape of the line and the number over it, and a striped background of sixteen shades is a page that reads worse and that
wastes a clean pass for nothing (docs/30, docs/50). Two inks: the ink of what is read and the paper.

**The series does not invent a point**: what the service has not sent is not drawn and the line jumps the gap, because an invented
number in a graph is worse than a hole (docs/30).
]]
local function a_segment(xa, ya, xb, yb, level)
  if xa > xb then xa, xb, ya, yb = xb, xa, yb, ya end
  local span = xb - xa
  if span <= 0 then
    ui.rect(xa, math.min(ya, yb), 1, math.abs(yb - ya) + 1, level)
    return
  end
  -- **One column at a time** (docs/30): the glass has no lines, and a straight line that goes down three pixels in ten columns is ten
  -- short rectangles and not a pile of loose pixels.
  local last = ya
  for x = xa, xb do
    local t = (x - xa) / span
    local y = math.floor(ya + (yb - ya) * t + 0.5)
    ui.rect(x, math.min(last, y), 1, math.abs(y - last) + 1, level)
    last = y
  end
end

--[[
**A graph inside a box** (0.200.37). What it receives:

  - `top` and `h`: where it starts and how big it is, in pixels of the view;
  - `title`: the top line, which says what it is about;
  - `series`: a list of `{ values = {…}, where = 'above' | 'below', every = 1, format = '%d' }`;
  - `under`: a list of names for the horizontal axis, one per point (the one that is `nil` is not written);
  - `bands`: the pieces of the axis that are a day —a vertical line and its name at the top left— or `nil`.

What it returns is the height it has used, so that three graphs pile up without counting it twice.
]]
-- **A `%d` wants an integer** (0.200.37): the service sends `14.6`, and a format that asks for an integer raises and ends the app —
-- which is what happened the first time this page was drawn. What is drawn is round, and the number that is written is the same
-- as the one that has been scaled (docs/30).
local function label_of(fmt, v)
  if fmt:find('%d', 1, true) ~= nil then v = math.floor(v + 0.5) end
  return string.format(fmt, v)
end

local function a_graph(opt)
  local series = opt.series or {}
  local n = 0
  for _, one in ipairs(series) do
    local count = #one.values
    if count > n then n = count end
  end
  local line_h = ui.line_height(kSmall)
  if n == 0 or (opt.h or 0) < 4 * line_h then return 0 end

  local lo, hi = nil, nil
  for _, one in ipairs(series) do
    for _, v in ipairs(one.values) do
      if v ~= nil then
        if lo == nil or v < lo then lo = v end
        if hi == nil or v > hi then hi = v end
      end
    end
  end
  if lo == nil then return 0 end
  -- **A scale of a single value is not a scale** (docs/30): a day with the same humidity in every piece has to be able to be
  -- drawn, and without a couple of margin numbers the line would fall out of the box.
  if hi - lo < 0.51 then hi, lo = hi + 1, lo - 1 end

  local top, box_h = opt.top, opt.h
  local said_hi = label_of(opt.format or '%.0f', hi)
  local said_lo = label_of(opt.format or '%.0f', lo)
  -- **The scale and the first number do not touch** (0.200.46): the number of a point that falls on the edge sticks to `x0`, and with eight
  -- pixels of margin the `57%` of the scale and the `57%` of the first point were left one next to the other like a single word
  -- (the owner: *«many overlapping texts»*).
  local gutter = math.max(ui.text_width(said_hi, kSmall), ui.text_width(said_lo, kSmall)) + 14
  local x0 = Margin + gutter
  local x1 = wid - Margin - 6
  -- **The air of each thing is counted before drawing it** (docs/30): a line over the title for the number of the highest
  -- point, one under the ground for the numbers of the lower series —the minimum— and another one for the names of the axis. Without the
  -- count, the number of the first day fell on the scale number and the one of the last day on the name of the axis.
  local reserve_below = 0
  for _, one in ipairs(series) do
    if one.where == 'below' then reserve_below = line_h + 4 end
  end
  -- **The names of the axis are rows INSIDE the box of the graph** (0.200.46): before one was counted (`line_h + 6`) and they were
  -- painted a whole line below the edge (`y1 + line_h + 8`), which means they came out under the box and fell
  -- on the title of the graph below —the `THU SAT MON` of the humidity and the `Pressure, hPa` on the same row, and the names
  -- of the last graph cut by the edge of the glass— (the owner: *«the Weather app has many overlapping texts»*). What is counted and
  -- what is painted is now the same number, and the number of the lower series has its band counted (`reserve_below`), which
  -- is what makes the `9°` of the minimum not fall on the `THU`.
  local rows_under = (opt.under2 ~= nil) and 2 or 1
  local names_below = rows_under * (line_h + 3) + 8
  local y_title = top
  local y0 = top + line_h + 6 + line_h + 4
  local y1 = top + box_h - reserve_below - names_below
  local y_names = y1 + reserve_below + 4
  if y1 - y0 < 12 then return 0 end

  -- **How many numbers and how many names fit, counted and not written by hand** (0.200.38): the names under the axis and the numbers of
  -- the points were drawn for every point with a step the caller chose (`every = 8`, `every = 2`), and in a graph of eight
  -- points the first three words of the calendar were drawn one over the other —`THUFRISA`— and two two-digit
  -- numbers ended up touching (`57%57%`). The step is measured with the real letter and the widest one decides (docs/30, docs/90).
  local usable = x1 - x0
  if usable < 1 then usable = 1 end
  local function a_step_of(widest, pad)
    if widest <= 0 or n <= 1 then return 1 end
    local step = math.ceil((n * (widest + pad)) / usable)
    return (step < 1) and 1 or step
  end
  local function widest_of(list)
    local widest = 0
    for i = 1, n do
      local one = list[i]
      if one ~= nil and one ~= '' then
        local w = ui.text_width(one, kSmall)
        if w > widest then widest = w end
      end
    end
    return widest
  end

  local function at_x(i)
    if n <= 1 then return (x0 + x1) // 2 end
    return x0 + math.floor((x1 - x0) * (i - 1) / (n - 1) + 0.5)
  end
  local function at_y(v)
    return math.floor(y1 - (v - lo) / (hi - lo) * (y1 - y0) + 0.5)
  end

  -- **And the step of the names, counted over the names that are there** (0.200.46): a graph of forty points can carry ten names —one at the
  -- start of a day and one in its middle—, and counting the step over the forty (as `a_step_of` does) threw away four of the
  -- five days of the hours page. Here what is measured is the real air between two names in a row.
  local function a_step_over(at, widest, pad)
    local count = #at
    if count <= 1 or widest <= 0 then return 1 end
    local span = at_x(at[count]) - at_x(at[1])
    if span <= 0 then return 1 end
    local each = span / (count - 1)
    if widest + pad <= each then return 1 end
    return math.ceil((widest + pad) / each)
  end

  ui.text(Margin, y_title, opt.title or '', kSmall, INK)
  -- **A short graph does not say the same number twice** (0.200.46): the top of the scale is written at `y0` and the floor at
  -- `y1 - line_h`, and in a box of two lines the two of them land on the same row —`84%` over `35%`, `1016` over
  -- `1008`— (the owner: *«many overlapping texts»*). The floor of a short graph is not written: the floor line and the number at the top
  -- already say what is being looked at.
  local short = (y1 - y0) < 2 * line_h
  ui.text(Margin, y0, said_hi, kSmall, INK)
  -- **And the number at the floor only when it fits** (0.200.46): two lines of graph mean that the number at the top and the one at the floor
  -- fall on the same row. In a graph of two and a half lines the floor is still said.
  if (y1 - y0) >= 2 * line_h + 4 then ui.text(Margin, y1 - line_h, said_lo, kSmall, INK) end

  -- **The numbers of the points are counted BEFORE painting the bands** (0.200.46): the vertical line of a day crossed the number of
  -- a point that fell on it —the `13°` with the line of the day over it— and the only way not to cross it is to know where it goes before
  -- painting the line. They are kept, the bands are painted with the hole of each number and the number goes at the end, over the paper
  -- (the owner: *«the Weather app has many overlapping texts»*).
  local labels = {}
  for _, one in ipairs(series) do
    local values = one.values
    local said = {}
    for i = 1, n do
      if values[i] ~= nil then said[i] = label_of(one.format or opt.format or '%.0f', values[i]) end
    end
    local every = math.max(one.every or 1, a_step_of(widest_of(said), 10))
    -- **And in a short graph the numbers of the points do not fit** (0.200.46): with two lines of plot the number of a point is
    -- written over the curve and over the names, and what is seen is half a word. What rules is the curve and the scale.
    if short then every = n + 1 end
    for i = 1, n, every do
      local v = values[i]
      if v ~= nil then
        local text = label_of(one.format or opt.format or '%.0f', v)
        local room = ui.text_width(text, kSmall)
        local x = at_x(i) - room // 2
        -- **The first number is not painted if it falls over the scale** (0.200.46): the first point is at `x0`, so its
        -- number reaches the band of the scale and the `57%` of the low and the `57%` of the scale were read as a single word. What
        -- rules is the scale, which is what says what the graph is about, and what is skipped is the number of the point (docs/30).
        if x < x0 then x = nil end
        if x ~= nil then
          if x + room > wid - Margin then x = wid - Margin - room end
          local y = (one.where == 'below') and (at_y(v) + 6) or (at_y(v) - line_h - 3)
          labels[#labels + 1] = { x = x, y = y, w = room, text = text, level = one.level or INK }
        end
      end
    end
  end

  -- **The pieces of the axis that are a day**: a line from top to bottom and the name in the corner, which is what makes forty
  -- points still be five days and not a curve without a calendar (docs/30). The line stops where there is a number.
  for _, band in ipairs(opt.bands or {}) do
    local x = at_x(band.at)
    if band.at > 1 then
      local from = y0
      for _, mark in ipairs(labels) do
        if x >= mark.x - 2 and x <= mark.x + mark.w + 2 then
          if mark.y > from then ui.rect(x, from, 1, mark.y - from, INK) end
          if mark.y + line_h + 2 > from then from = mark.y + line_h + 2 end
        end
      end
      if from < y1 then ui.rect(x, from, 1, y1 - from, INK) end
    end
    if band.says ~= nil and band.says ~= '' then ui.text(x + 3, y0, band.says, kSmall, INK) end
  end

  -- The floor and the name of each point that has one.
  ui.rect(x0, y1, x1 - x0, 1, INK)
  -- **`ipairs` stops at the first hole** (0.200.37): with forty points the names of the axis are seventeen and not forty, and with
  -- `ipairs` only the first was written —the `WED` on the left and nothing else—. The walk is by index and the empty one is not written.
  local under = opt.under or {}
  local under2 = opt.under2 or {}
  -- **The names are counted over the ones that are there and not over the points** (0.200.46): the step was counted over the forty points of
  -- the graph and applied to their index, so a list that has five names —the days of the hours page— kept only the first one
  -- (`THU` and nothing else). And a name that would touch the one in front is not painted: two hours separated by a point of the series were
  -- read as a single word (`1001`).
  local function draw_under(list, row)
    local at = {}
    for i = 1, n do
      if list[i] ~= nil and list[i] ~= '' then at[#at + 1] = i end
    end
    local step = a_step_over(at, widest_of(list), 12)
    local last_right = nil
    for k = 1, #at, step do
      local i = at[k]
      local name = list[i]
      local room = ui.text_width(name, kSmall)
      local x = at_x(i) - room // 2
      if x < x0 then x = x0 end
      if x + room > wid - Margin then x = wid - Margin - room end
      if last_right == nil or x > last_right + 6 then
        ui.text(x, y_names + row * (line_h + 3), name, kSmall, INK)
        last_right = x + room
      end
    end
  end
  draw_under(under, 0)
  draw_under(under2, 1)

  for _, one in ipairs(series) do
    local level = one.level or INK
    local values = one.values
    local before = nil
    for i = 1, n do
      local v = values[i]
      if v ~= nil then
        local x, y = at_x(i), at_y(v)
        if before ~= nil then a_segment(before.x, before.y, x, y, level) end
        ui.rect(x - 2, y - 2, 5, 5, level)
        before = { x = x, y = y }
      else
        -- **A hole cuts the line** and does not cross it (docs/30).
        before = nil
      end
    end
  end

  -- **And the numbers, at the end and over the paper**: the one of a series below goes under its point and the one above goes over it (docs/30).
  for _, mark in ipairs(labels) do
    ui.text(mark.x, mark.y, mark.text, kSmall, mark.level)
  end

  return box_h
end

-- **The name of the day for the axis**, short and in capitals: five names of three letters fit in five hundred and sixteen columns and a
-- «Wednesday 2 December» no (docs/30, docs/90).
local function axis_day(epoch)
  local d = time.date(epoch or 0)
  return string.upper(weekday_word(d.wday))
end

--[[
THE DAYS (0.200.37): **three graphs and the days on the axis**, which is what the owner asked for with these words: the
temperature with two lines —the low and the high of each day—, the humidity and the pressure (the owner: *«Show "Days" with
graphs... With the temperature values (2 lines, min,max), humidity and atmospheric pressure. Three graphs in total, with the
days on the horizontal axis»*). The summary of each day still comes out of its pieces and is not invented (docs/30).
]]
local function paint_days()
  local y = page_top()
  local ds = days_of(pieces())

  if #ds == 0 then
    ui.text(Margin, y, 'the forecast file has no days in it', kBody, INK)
    return
  end
  if y >= hei - Margin then return end

  local names, mins, maxs, hum, press = {}, {}, {}, {}, {}
  for i, d in ipairs(ds) do
    names[i] = axis_day(d.when)
    mins[i] = d.min
    maxs[i] = d.max
    hum[i] = d.humidity
    if d.pressure ~= nil then press[i] = math.floor(d.pressure + 0.5) end
  end

  -- **The temperature rules and keeps two fifths of the page**: two lines with their numbers want more air than
  -- one alone, and the three graphs have to fit in there without a pager (docs/30, docs/50).
  local room = hei - Margin - y
  local gap = 16
  local temp_h = math.floor(room * 0.42)
  local other_h = (room - temp_h - 2 * gap) // 2
  if other_h < 4 * ui.line_height(kSmall) then return end

  a_graph({
    top = y, h = temp_h, title = 'Temperature, low and high', format = '%d' .. DEG,
    series = {
      { values = maxs, where = 'above', format = '%d' .. DEG },
      { values = mins, where = 'below', format = '%d' .. DEG },
    },
    under = names,
  })
  y = y + temp_h + gap

  a_graph({
    top = y, h = other_h, title = 'Humidity', format = '%d%%',
    series = { { values = hum, where = 'above', format = '%d%%' } },
    under = names,
  })
  y = y + other_h + gap

  -- **A number of four digits every ninety-two pixels touches the one next to it** (0.200.37): the pressure is written one day
  -- yes and another no, and the shape of the line says the rest (docs/30, docs/90).
  a_graph({
    top = y, h = other_h, title = 'Pressure, hPa', format = '%.0f',
    series = { { values = press, where = 'above', every = 2, format = '%.0f' } },
    under = names,
  })
end

--[[
THE HOURS (0.200.37): **the forty three-hour pieces, in graphs and not in a log** (the owner: *«The "Hours" tab is
horrible, a simple log, show it graphically. In an understandable way. Make graphs like you do with "Days"»*). The same three
data as the days —the temperature, the humidity and the pressure— but with each piece in its place, the days marked with a line and
their name at the top, and a number every four pieces (half a day) because forty numbers in five hundred columns are not read.
]]
local function paint_hours()
  local y = page_top()
  local ps = pieces()

  if #ps == 0 then
    ui.text(Margin, y, 'the forecast file has no hours in it', kBody, INK)
    return
  end
  if y >= hei - Margin then return end

  -- **The day under its line and the hour in the middle of the day** (0.200.37): forty points are five days and the reader has to
  -- see which day a bump belongs to. The name of the day goes on the axis and not at the top of the graph because at the top there are the numbers of the
  -- points (docs/30, docs/90).
  local temp, hum, press, under, bands = {}, {}, {}, {}, {}
  local counts, firsts, order = {}, {}, {}
  for i, p in ipairs(ps) do
    temp[i] = p.temp
    hum[i] = p.humidity
    if p.pressure ~= nil then press[i] = math.floor(p.pressure + 0.5) end
    local d = time.date(p.when or 0)
    local key = string.format('%d-%02d-%02d', d.year or 0, d.month or 0, d.day or 0)
    if counts[key] == nil then
      counts[key], firsts[key] = 0, i
      order[#order + 1] = key
    end
    counts[key] = counts[key] + 1
  end

  -- **The day that only has one piece is not written** (0.200.37): the forecast starts at the next three hours and the last day is
  -- cut the same way, so the first and the last band are a corner of a day. Its name, eleven pixels from the name of the real day,
  -- is two words written one over the other; what is drawn is the whole day, with its hour in the middle (docs/30, docs/90).
  local days_below = {}
  for _, key in ipairs(order) do
    local at = firsts[key]
    if counts[key] >= 5 then
      bands[#bands + 1] = { at = at }
      days_below[at] = axis_day(ps[at].when)
      under[at] = string.format('%02d', (time.date(ps[at].when or 0).hour or 0))
      local mid = at + 4
      if mid <= #ps then under[mid] = string.format('%02d', (time.date(ps[mid].when or 0).hour or 0)) end
    end
  end

  local room = hei - Margin - y
  local gap = 16
  local temp_h = math.floor(room * 0.42)
  local other_h = (room - temp_h - 2 * gap) // 2
  if other_h < 4 * ui.line_height(kSmall) then return end

  a_graph({
    top = y, h = temp_h, title = 'Temperature', format = '%d' .. DEG,
    series = { { values = temp, where = 'above', every = 8, format = '%d' .. DEG } },
    under = under, under2 = days_below, bands = bands,
  })
  y = y + temp_h + gap

  a_graph({
    top = y, h = other_h, title = 'Humidity', format = '%d%%',
    series = { { values = hum, where = 'above', every = 8, format = '%d%%' } },
    under = under, under2 = days_below, bands = bands,
  })
  y = y + other_h + gap

  a_graph({
    top = y, h = other_h, title = 'Pressure, hPa', format = '%.0f',
    series = { { values = press, where = 'above', every = 8, format = '%.0f' } },
    under = under, under2 = days_below, bands = bands,
  })
end

-- **The page where the key and the place are written** (0.199.4): three boxes, one per thing, and the button that keeps them. It is the only door
-- that a board without credentials has —or with a key that the service refuses— to stop having none, and it is the one that is missing when
-- the app complains and does not let anything else be done (the owner: *«When the app fails it does not let you into the app's Settings»*).
local function paint_settings()
  local room = wid - 2 * Margin - GearW - 12
  local y = page_top()

  ui.text(Margin, y, 'Settings', kTitle, INK)
  y = y + ui.line_height(kTitle) + 4
  for _, line in ipairs(wrap_at('The key and the place of the forecast, kept in ' .. CONFIG .. '.', kSmall, room)) do
    ui.text(Margin, y, line, kSmall, INK)
    y = y + ui.line_height(kSmall) + 2
  end
  y = y + 6

  for _, what in ipairs(kFields) do
    local caption = ui.label(room, ui.line_height(kSmall))
    if caption ~= nil then
      caption.text = what.says
      caption.scale = kSmall
      caption:place(Margin, y)
      captions[#captions + 1] = caption
    end
    y = y + ui.line_height(kSmall) + 4

    local field = ui.textbox(room, 60)
    if field ~= nil then
      local name = what.name
      field.text = value_of(name)
      field.scale = kBody
      field.on_change = function(self, text)
        typed = typed or {}
        typed[name] = tostring(text or '')
      end
      field.on_focus = function(self, on) if on then focus_ = name end end
      field:place(Margin, y)
      boxes[#boxes + 1] = { name = name, box = field }
    end
    y = y + 60 + 14
  end

  -- **The switch of the receiver** (27/12/2026, the owner: *«L'app Weather usa coordenades GPS per obtenir la previsió
  -- meteorològica. Afegeix una opció perqué usi les coordenades del GPS en un toggle a Settings de l'app Weather»*):
  -- nine millimetres with the word beside it, and only on a board that looks at the sky —the manifest says the table is
  -- not there on the others, and a switch that promises a receiver is a switch that lies (docs/30, docs/93).
  if caps.gps then
    local toggle = ui.checkbox(room, kKeyH)
    if toggle ~= nil then
      toggle.background = PAPER
      toggle.border = INK
      toggle.checked = (value_of('gps') == 'on')
      toggle.on_change = function(self, checked)
        typed = typed or {}
        typed.gps = checked and 'on' or 'off'
        focus_ = 'gps'
        save_state()
      end
      toggle.on_focus = function(self, on) if on then focus_ = 'gps' end end
      toggle:place(Margin, y)
      local mark = toggle:box()
      local word = ui.label(room - mark - 8, ui.line_height(kBody))
      if word ~= nil then
        word.text = 'Use the GPS of the board'
        word.scale = kBody
        word.align = 'left'
        word.valign = 'middle'
        word.color = INK
        word.background = PAPER
        word:place(mark + 8, (kKeyH - ui.line_height(kBody)) // 2)
        toggle:add(word)
        captions[#captions + 1] = word
      end
      toggles[#toggles + 1] = toggle
    end
    y = y + kKeyH + 14
  end

  save_button = ui.button(room, ui.line_height(kBody) + 20)
  if save_button ~= nil then
    save_button.title = 'Save'
    save_button.scale = kBody
    save_button.primary = true
    save_button.on_click = function()
      focus_ = 'save'
      asked = 'save'
      save_state()
    end
    save_button:place(Margin, y)
    y = y + ui.line_height(kBody) + 20 + 10
  end

  -- **What could not be kept is said here and not in the timeline**: the page that has to change something is the one that
  -- has to say the reason.
  if #note > 0 then
    for _, line in ipairs(wrap_at(note, kSmall, wid - 2 * Margin)) do
      if y + ui.line_height(kSmall) > hei - Margin then break end
      ui.text(Margin, y, line, kSmall, INK)
      y = y + ui.line_height(kSmall) + 2
    end
  end
end

local function paint()
  let_go()
  ui.clear(PAPER)
  build_gear()
  build_refresh()
  build_strip()

  if page == 'settings' then
    paint_settings()
  elseif page == 'days' then
    paint_days()
  elseif page == 'hours' then
    paint_hours()
  else
    paint_now()
  end

  -- The circle goes back where it was: the page is rebuilt on every key of the strip —which changes the height of the view— and the dial must not
  -- start its turn at the first control (docs/30, docs/45).
  local target = nil
  if focus_ == 'gear' then
    target = gear
  elseif focus_ == 'refresh' then
    target = refresh_button
  elseif focus_ == 'strip' then
    target = strip
  elseif focus_ == 'save' then
    target = save_button
  elseif focus_ == 'gps' and toggles[1] ~= nil then
    target = toggles[1]
  elseif focus_ == 'facts' or focus_ == 'days' or focus_ == 'hours' then
    target = lists[1]
  else
    for _, one in ipairs(boxes) do if one.name == focus_ then target = one.box end end
  end
  if target ~= nil then ui.focus(target) end

  -- **A new page is painted whole and the same one only with the quick pass**: changing tab leaves pixels of the other
  -- underneath, and a download that arrives must not cost a clean pass of three hundred milliseconds (docs/30, docs/50).
  ui.present((page ~= painted_) and 'gc16' or 'gld16')
  painted_ = page
  save_state()
end

function on_resize(w, h)
  wid, hei = w, h
  paint()
end

-- ---------------------------------------------------------------- 1. the credentials

-- **How old what is read is**, in the word that says it without making one think: the older of the two files is the one
-- that rules, because a page cannot be newer than its older half.
local function age_line(now_age, forecast_age)
  if now_age == nil or forecast_age == nil then return 'of an age this disk does not keep' end
  local older = math.max(now_age, forecast_age)
  if older < 120 then return 'from just now' end
  if older < 3600 then return string.format('from %d min ago', math.floor(older / 60)) end
  return string.format('from %d h ago', math.floor(older / 3600 + 0.5))
end

-- The age in seconds, or `nil` when it cannot be known: the file is not there, the disk keeps no hour for it, or the clock of the
-- board does not know yet what time it is. All three cases mean the same for this app: it cannot be proved that the
-- answer is from today.
local function age_of(path)
  local info = fs.stat(path)
  if info == nil or info.type ~= 'file' then return nil end
  local when = tonumber(info.mtime) or 0
  if when <= 0 then return nil end
  local now = time.now()
  if now == nil or now <= 0 then return nil end
  return now - when
end

-- **When the two answers were downloaded, said by the system** (0.200.73): `mono` is the clock that does not jump and `at` is the real
-- time when there was one. What is saved is what can be compared later: a `mono` bigger than the one of now means that the board has
-- restarted and that nothing can be known from this file (docs/30, docs/60).
local function read_kept()
  local text = fs.read(KEPT)
  if text == nil or text == '' then return nil end
  return {
    mono = tonumber(text:match('mono=(%d+)')),
    at = tonumber(text:match('at=(%d+)')),
    -- **Whether that attempt got through or not**: `ok=1` means that the answers of that moment are on the disk and can be dated; an
    -- `ok=0` is an attempt that failed and that says nothing about the age of anything (docs/30, docs/70).
    ok = tonumber(text:match('ok=(%d+)')),
  }
end

local function write_kept(got_through)
  local mono = time.mono_ms and time.mono_ms() or 0
  local at = time.now() or 0
  if mono <= 0 then return end
  fs.write(KEPT, string.format('mono=%d at=%d ok=%d\n', mono, at, got_through and 1 or 0))
end

-- **The age of the two answers, with the second question when the first cannot answer**: the disk's hour is the answer when the
-- board has one; when it does not —or when that disk keeps no hour— the mark of the download is, and it is exact while the board has
-- not been restarted. A `mono` that goes backwards is a new start and there nothing is known: it is downloaded again, which is what was always
-- done (docs/30, docs/70).
local function the_ages()
  local now_age, forecast_age = age_of(NOW_JSON), age_of(FORECAST_JSON)
  if now_age ~= nil and forecast_age ~= nil then return now_age, forecast_age end
  local kept = read_kept()
  local mono = time.mono_ms and time.mono_ms() or 0
  if kept == nil or kept.ok ~= 1 or kept.mono == nil or mono <= 0 or mono < kept.mono then return nil, nil end
  local age = math.floor((mono - kept.mono) / 1000)
  return age, age
end

-- ---------------------------------------------------------------- the history (docs/30, docs/70)
-- **What was there, before asking for it again** (0.200.53, the owner: *«it must keep the previous files before downloading the
-- new ones to make history»*): every pair of answers is a moment of the sky and the next moment does not replace it without leaving
-- a trace. What is moved is **the whole file** (`fs.rename`) and not a copy: sixteen kilobytes of the forecast copied inside a
-- Lua string would be sixteen kilobytes of the app's budget for a job that the disk knows how to do alone.
--
-- **The name says when the answer is and not when it was saved**: `now-20261203-2035.json` carries the `dt` of the answer —the hour of the sky—,
-- and when the file has none (or it cannot be read) what rules is the hour of the disk. So a page that guesses the name has
-- to know nothing more: the alphabetical order is the order of time.
local function history_dir()
  local folder = fs.data()
  if folder == nil then return nil end
  return folder .. '/' .. kHistoryDir
end

local function history_stamp(epoch)
  local d = (epoch ~= nil and epoch > 0) and time.date(epoch) or time.date(time.now() or 0)
  return string.format('%04d%02d%02d-%02d%02d', d.year or 1970, d.month or 1, d.day or 1, d.hour or 0, d.min or 0)
end

-- **The name of a moment of the sky**: what the answer says it is, or the hour of the disk when it does not say it.
local function history_name(what, path)
  local said = num(fs.read(path) or '', 'dt')
  if said == nil then
    local info = fs.stat(path)
    said = info ~= nil and tonumber(info.mtime) or nil
  end
  return string.format('%s-%s.json', what, history_stamp(said))
end

-- **An answer on the shelf** (docs/70): the answer of before is moved whole to `history/`, with the name of the moment it says, and
-- nothing more —what leaves when the shelf is full is decided by `trim_the_history`, and only when the new pair has stayed, because
-- a download that fails and gives back what was there must not age anyone's memory.
local function put_in_history(what, path)
  local folder = history_dir()
  if folder == nil then return nil end
  if fs.stat(path) == nil then return nil end
  if fs.stat(folder) == nil then fs.mkdir(folder) end
  local kept = folder .. '/' .. history_name(what, path)
  local moved = fs.rename(path, kept)
  if moved == nil then
    say(string.format('the %s of before could not be kept (%s)', what, tostring(kept)))
    return nil
  end
  say(string.format('%s is kept as %s', what, kept))
  return kept
end

-- **The shelf has `kHistory` places and no more**: the one that goes is the oldest by its name, which is the order of time. **And the one
-- that has just been saved never leaves**: a clock that goes backwards —or a file with no hour— must not make the moment of now erase the
-- one of another (docs/70).
local function trim_the_history(what, kept)
  local folder = history_dir()
  if folder == nil then return end
  local mine = kept and kept:match('[^/]+$') or nil
  local shelf = {}
  for _, one in ipairs(fs.list(folder) or {}) do
    if one.type == 'file' and one.name:sub(1, #what + 1) == what .. '-' then shelf[#shelf + 1] = one.name end
  end
  table.sort(shelf)
  while #shelf > kHistory do
    local gone = (shelf[1] ~= mine) and 1 or 2
    if gone > #shelf then break end
    fs.remove(folder .. '/' .. shelf[gone])
    table.remove(shelf, gone)
  end
end

-- **And if what arrives does not arrive, what was there comes back** (docs/30): the old answer was moved out of the way to make room, so
-- a download that fails cannot leave the page with nothing: it is put back where it was and what is lost is only the new moment.
local function put_it_back(kept, path)
  if kept == nil then return end
  fs.rename(kept, path)
end

-- **Where the sky says this board is** (27/12/2026): the degrees of the last position of the receiver, or nothing and
-- the reason —a board with no receiver, the key of the panel closed (the table answers nothing then), or a sky that has
-- not closed its circle yet— (docs/30, docs/50).
local function the_sky_position()
  if not caps.gps or gps == nil then return nil, nil, 'this board has no receiver' end
  local ok, info = pcall(gps.info)
  if not ok or type(info) ~= 'table' then return nil, nil, 'the receiver did not answer' end
  if not info.fix then return nil, nil, 'the sky has no position yet' end
  local lat, lon = tonumber(info.lat), tonumber(info.lon)
  if lat == nil or lon == nil then return nil, nil, 'the receiver gave no coordinates' end
  return lat, lon, nil
end

local function the_work(force)
  if CONFIG == nil then
    say('this app has no ground on this board')
    place = ''
    notice = 'Nowhere to keep it'
    problem = 'This app has no ground on this board, so there is nothing to download into.'
    paint()
    return
  end

  local text = fs.read(CONFIG)
  local cfg = {}
  if type(text) == 'string' then
    for line in text:gmatch('[^\r\n]+') do
      local k, v = line:match('^%s*([%w_]+)%s*=%s*(.-)%s*$')
      if k ~= nil then cfg[k:lower()] = v end
    end
  end
  -- What the file says stays in `current`: it is what the Settings page shows in its boxes when nothing has been
  -- written there yet.
  current = { appid = cfg.appid or '', lat = cfg.lat or '', lon = cfg.lon or '',
              gps = ((cfg.gps or ''):lower() == 'on') and 'on' or 'off' }
  local key, lat, lon = current.appid, tonumber(current.lat), tonumber(current.lon)
  -- **The place can be the one the sky says** (27/12/2026, the owner: *«L'app Weather usa coordenades GPS per obtenir la
  -- previsió meteorològica. Afegeix una opció perqué usi les coordenades del GPS en un toggle a Settings de l'app
  -- Weather»*): with the switch of the settings on, the two numbers come from the receiver of the board and the boxes
  -- of the page are not asked for —they stay in the file for the day the switch goes back— (docs/30, docs/50).
  local why_sky = nil
  if current.gps == 'on' then
    lat, lon, why_sky = the_sky_position()
  end
  if #key == 0 or lat == nil or lon == nil then
    place = ''
    if current.gps == 'on' and #key > 0 then
      -- **The receiver is on and has nothing to say yet**: that is not «no credentials», and the page says which of the
      -- two it is (docs/30, docs/50).
      local why = why_sky or 'the sky has no position yet'
      say('no position from the receiver: ' .. why)
      notice = 'No position'
      problem = 'The forecast is taken from the GPS of the board and ' .. why ..
                '. The switch of the gear goes back to the latitude and the longitude of the file.'
      paint()
      return
    end
    say(string.format('no credentials in %s: the gear is the way in', CONFIG))
    notice = 'No credentials'
    -- **The door is the gear** (0.199.4): the app does not ask for a text editor, it lets the key and the place be written here.
    problem = 'Tap the gear and type the appid, the latitude and the longitude. ' ..
              'Nothing is downloaded until the three are there.'
    paint()
    return
  end

  -- **An answer from another place is not a new answer** (0.200.52, the owner: *«it does not seem to take the data correctly»*): the age of
  -- the file says when it was asked and not what it answers, so a file of five minutes ago made for other
  -- coordinates is the time of another place put at the title of this one. The answer carries its coordinates (`coord`), and what is
  -- compared is that with what the key's file says now: two thousandths of a degree are two hundred metres, and the service rounds
  -- what you asked it to three decimals, so this margin is the one of the answer and not the one of the question (docs/30, docs/70).
  local function the_answers_are_of_this_place()
    local said = box(fs.read(NOW_JSON) or '', 'coord')
    local flat, flon = num(said, 'lat'), num(said, 'lon')
    if flat == nil or flon == nil then return true end
    return math.abs(flat - lat) <= 0.002 and math.abs(flon - lon) <= 0.002
  end

  local now_age, forecast_age = the_ages()
  local fresh = now_age ~= nil and forecast_age ~= nil and now_age < kFresh and forecast_age < kFresh
  if fresh and not the_answers_are_of_this_place() then
    say('the two answers are of another place: they are asked for again')
    fresh = false
  end
  local force_now = force == true
  if force_now then
    say('the refresh button asks for both answers again')
    fresh = false
  end
  local downloaded = false

  -- **And if the last attempt did not get through, it is not asked again within the same power-on** (0.200.73): what is on the disk is
  -- painted the same, and the page says when it will be tried again instead of repeating two downloads that do not fit (docs/30, docs/75).
  local kept = read_kept()
  local mono_now = time.mono_ms and time.mono_ms() or 0
  if not force_now and not fresh and kept ~= nil and kept.ok == 0 and kept.mono ~= nil and mono_now >= kept.mono then
    local since = math.floor((mono_now - kept.mono) / 1000)
    if since < kRetryAfterFailure then
      say(string.format('the last try did not get through %d s ago: it is not asked again yet', since))
      problem = string.format('The last download did not get through. It is tried again in %d min.',
                              math.ceil((kRetryAfterFailure - since) / 60))
      place = word(fs.read(NOW_JSON) or '', 'name') or ''
      notice = 'Data ' .. age_line(now_age, forecast_age)
      paint()
      return
    end
  end

  if fresh then
    say('the two answers are younger than 3 h: nothing is downloaded')
  else
    local why_now = (now_age == nil) and 'not there or undated' or 'older than 3 h'
    local why_forecast = (forecast_age == nil) and 'not there or undated' or 'older than 3 h'
    if force_now then why_now, why_forecast = 'asked by the refresh', 'asked by the refresh' end
    say(string.format('downloading the two answers (now.json %s, forecast.json %s)', why_now, why_forecast))
    -- The place that is already had stays up while it is downloaded: the page must not empty itself to go and fetch two answers.
    place = word(fs.read(NOW_JSON) or '', 'name') or ''
    notice = 'Downloading'
    problem = nil
    paint()

    -- **The coordinates with all the precision the file has** (0.200.52): the address was built with four decimals, and the file
    -- keeps seven —`41.4119996`, `2.1482719`—, so the service answered for a point ten metres from the one the person had
    -- asked for: the nearest city of that point is **Barcelona** on one side and **Las Tres Torres** on the other, and the name that comes out in
    -- the title is what the service says of that point. Six decimals are eleven centimetres and the same number of characters (docs/30, docs/50).
    local function an_address(base)
      return string.format('%s?lat=%.6f&lon=%.6f&units=metric&lang=en&appid=%s', base, lat, lon, key)
    end

    -- An answer that does not arrive whole is reported and is not taken as good. **And the lack of memory shouts**: it is what the owner
    -- asked for in so many words, and a line in capitals cannot be confused with a service that has said no
    -- (docs/30, docs/75).
    --
    -- **`E_BUSY` is not a no** (0.200.60): the system answers it when the radio is doing something else —a round of
    -- connection, a scan, another page—, and the same document says that it is a «later» and not a «no» (docs/30).
    -- Before, the app took it for lost at the first turn: two downloads in a row fell with this code and the page
    -- stayed saying `E_BUSY` without ever having tried again. Six attempts with a short wait, and then **the whole
    -- reason**: the code alone did not say whether the radio was busy at the moment of asking for the page —«the network is doing
    -- something else»— or whether it had been asked and was not arriving —«the page did not come»—, which are two different faults
    -- (docs/30, docs/50).
    local function fetch(base, path)
      local ok, answer = false, nil
      for attempt = 1, kBusyTries do
        ok, answer = pcall(function() return http.download(an_address(base), path, kTimeoutMs):await() end)
        local code = (not ok) and ((type(answer) == 'table') and answer.code or tostring(answer)) or nil
        if code ~= 'E_BUSY' or attempt == kBusyTries then break end
        say(string.format('%s: the radio is doing something else, waiting for it (%d of %d)', path, attempt, kBusyTries))
        sys.delay(kBusyWaitMs):await()
      end
      if not ok then
        local code = (type(answer) == 'table') and answer.code or tostring(answer)
        local why = (type(answer) == 'table') and answer.message or nil
        -- **The refusal of the killswitch has its own words** (1.0.19, the owner: *«Apps without admin can only query if they have
        -- permission and if they make any request the system lets them or not according to the state of the killswitch»*): the radio is not broken and the server
        -- is not down — the Wi-Fi key of the panel is off, and that is not cured by retrying (docs/30, docs/50).
        if tostring(code) == 'E_NORADIO' then
          local said = 'the Wi-Fi key of the panel is off: turn it on and ask again'
          say(said)
          if problem == nil or #problem == 0 then problem = said end
        elseif tostring(code):find('SPC') or tostring(code):find('MEM') then
          say('*** OUT OF MEMORY *** the board had no RAM downloading ' .. path ..
              ': close another app and open this one again')
          problem = 'OUT OF MEMORY while downloading: close another app and open this one again'
        else
          local said = tostring(code)
          if why ~= nil and tostring(why) ~= '' then said = said .. ': ' .. tostring(why) end
          say(path .. ': ' .. said)
          -- The first reason is the one that counts: two pages that fail give two reasons, and the second must not hide the
          -- first, which is what happened before (docs/30).
          if problem == nil or #problem == 0 then problem = said end
        end
        return false
      end
      local status = (type(answer) == 'table') and (answer.status or 0) or 0
      if status ~= 200 then
        say(string.format('%s: the service said %d', path, status))
        problem = string.format('the service said %d', status)
        return false
      end
      local bytes = (type(answer) == 'table') and (answer.bytes or 0) or 0
      say(string.format('%s: %d, %.1f KB', path, status, bytes / 1024))
      return true
    end

    -- **What was there is put aside before what comes arrives** (0.200.53): the two whole answers go to `history/` and,
    -- if the one that arrives does not arrive, they go back to their place; so a failed download does not eat what was already had.
    local kept_now = put_in_history('now', NOW_JSON)
    local kept_forecast = put_in_history('forecast', FORECAST_JSON)
    local now_ok = fetch('https://api.openweathermap.org/data/2.5/weather', NOW_JSON)
    local forecast_ok = fetch('https://api.openweathermap.org/data/2.5/forecast', FORECAST_JSON)
    if now_ok then trim_the_history('now', kept_now) else put_it_back(kept_now, NOW_JSON) end
    if forecast_ok then trim_the_history('forecast', kept_forecast) else put_it_back(kept_forecast, FORECAST_JSON) end
    downloaded = now_ok and forecast_ok
    -- **The mark, written whatever happens** (0.200.73): if the answers have arrived it says when and the age can be calculated; if they have
    -- not arrived it says when it was tried, and that is what makes a board short of memory not ask for two pages again at every
    -- opening (docs/30, docs/70, docs/75).
    write_kept(downloaded)
    if downloaded then say('both answers are here: the next one is in 3 h') end
    -- The ages are always asked again: what has arrived has the hour of now and what has failed is still the old one.
    now_age, forecast_age = the_ages()
  end

  -- **The title and the age, with the files that are on the disk right now**: the place comes out of the `name` of the answer of now and
  -- the notice from the hour of the oldest file of the two, whether it has just been downloaded or has been there twenty hours.
  place = word(fs.read(NOW_JSON) or '', 'name') or ''
  notice = 'Data ' .. age_line(now_age, forecast_age)
  paint()
end

--[[
**WHAT A HOOK HAS ASKED FOR IS DONE HERE** (0.199.4): an `on_click` runs with the app's coroutine parked, and moreover the button
that has been pressed is one of the controls that the new page has to give back —releasing it while the system holds it in its hand is asking
for the page to come apart under one's feet—. So the hook leaves a word and the coroutine, which is the one that can wait for the network and
the one that paints, does the job (docs/30).
]]
local function save_the_credentials()
  local function of(name)
    for _, one in ipairs(boxes) do
      if one.name == name and one.box ~= nil then
        return (tostring(one.box.text or ''):gsub('^%s+', ''):gsub('%s+$', ''))
      end
    end
    return tostring((typed and typed[name]) or '')
  end

  local appid, lat, lon = of('appid'), of('lat'), of('lon')
  -- **The switch of the receiver, as it is on the glass** (27/12/2026): with it on the two numbers are the sky's and the
  -- boxes of the place are kept for the day it goes off, so they are not checked (docs/30).
  local use_gps = (value_of('gps') == 'on')
  local alat, alon = tonumber(lat), tonumber(lon)

  local why = nil
  if #appid == 0 then
    why = 'The appid is empty: the key is the first thing the service asks for.'
  elseif not use_gps and (alat == nil or alat < -90 or alat > 90) then
    why = 'The latitude is not a number between -90 and 90.'
  elseif not use_gps and (alon == nil or alon < -180 or alon > 180) then
    why = 'The longitude is not a number between -180 and 180.'
  end
  if why ~= nil then
    note = why
    say(why)
    paint()
    return
  end

  local wrote = fs.write(CONFIG, string.format('appid=%s\nlat=%s\nlon=%s\ngps=%s\n', appid, lat, lon,
                                              use_gps and 'on' or 'off'))
  if wrote == nil then
    note = 'The file could not be written: is the card full?'
    say(note)
    paint()
    return
  end

  -- What has been written is what counts: the boxes start again from the file and the whole job is done once more (the new
  -- key can make the two answers that are there be of another place, and that is seen by downloading them). **And what the
  -- page of before said does not stay**: the reason of a failure that is no longer there would be a lie in a new place.
  -- **And the two old answers are of no use for the new place** (0.200.52): the two files were answers to another question, and
  -- what this comment said —that they would be downloaded again— did not happen: `the_work` looks at the hour of the files and, if they are newer than three
  -- hours, downloads nothing. So changing the place on the glass left the page with the time of the other place for up to three hours
  -- later, which is exactly what the owner saw as *«it does not seem to take the data correctly»* (docs/30, docs/70).
  -- **And the history is not touched at all** (0.200.53): what is on the shelf is what the sky said at that moment, with its
  -- own coordinates inside, and erasing it because the place has changed would be erasing the past because the present is another.
  pcall(fs.remove, NOW_JSON)
  pcall(fs.remove, FORECAST_JSON)
  -- **And the mark, which says when what has been erased was** (0.200.73): a `kept.txt` without its files would be the age of some
  -- answers that are not there (docs/30, docs/70).
  pcall(fs.remove, KEPT)
  typed, note, focus_ = nil, '', ''
  place, notice, problem = '', 'Downloading', nil
  page = 'main'
  again = true
  say(string.format('the credentials are written in %s: asking again', CONFIG))
  paint()
  save_state()
end

load_state()
the_work()

-- **The hooks of the app's life are defined before the loop** (0.199.4): the loop never ends, so a function
-- that is declared after never exists and the shape of the view would not be saved in any pause.
function on_pause() save_state() end
function on_save() save_state() end
function on_close() save_state() end

-- **The page is the app's, and an app that ends gives the glass back** (`ui::give_back_the_glass`): when the script ends, the page
-- is erased and what the person was reading is no longer there. That is why the coroutine stays alive doing nothing: `sys.delay` gives
-- the turn back, and the system goes on painting and receiving the finger. The page is closed by the system —the cross of the bar or the pinch—, which
-- ends the app whether it is here or not (docs/30, docs/80).
while true do
  sys.delay(500):await()

  if asked == 'gear' then
    asked = nil
    if page == 'settings' then
      page = (TabOf[gear_from_] ~= nil) and gear_from_ or 'main'
      note = ''
    else
      gear_from_ = page
      page = 'settings'
    end
    paint()
    save_state()
  elseif asked == 'refresh' then
    asked = nil
    again, forced = true, true
  elseif asked == 'tab' then
    asked = nil
    local which = Pages[asked_tab]
    if which ~= nil then
      page = which
      focus_ = 'strip'
      paint()
      save_state()
    end
  elseif asked == 'save' then
    asked = nil
    save_the_credentials()
  end

  if again then
    again = false
    local force = forced
    forced = false
    the_work(force)
  end
end
