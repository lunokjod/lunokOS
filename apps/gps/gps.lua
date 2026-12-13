-- gps: **the sky, as the receiver sees it** (0.192.63, the owner: *«Make a GPS app … Show all the info that this MIA-M10Q GNSS
-- can give us. And show it on the screen, visually better if possible.»*).
--
-- Two things and in this order, because they are the two questions of a person who turns a receiver on:
--
--   · **where it is** —the latitude and the longitude, the altitude, the speed and the course, with the quality of the position—, drawn big and with the
--     decimals the receiver gives, which are centimetres;
--   · **why it has none, if it has none** —the **sky map**: a circle with the satellites of the last GSV placed where they are (the azimuth
--     is the angle, the elevation is the distance to the centre) and the strength of each one. A receiver that complains without saying what it sees is a receiver
--     that leaves the person looking at an empty page; a sky map says at once whether the problem is the covered sky or the antenna.
--
-- **And the hour**: the one of the sky (UTC), the one the system believes and whether it has believed it —when and how much the clock has moved—, because the
-- synchronisation is something that can be seen and not a promise of a switch (docs/30, docs/60).
--
-- **What this page does not do**: it does not turn the receiver on or off, because the system needs it. It turns it on when it opens —a page of the sky
-- without a sky shows nothing— and **it does not turn it off when it closes when the switch of Settings says that the clock believes the GPS**: the module is
-- the system's and not this page's (docs/30, docs/50).

-- **`v2`** (1.0.12): the shape of this page, which was born at `v1` (0.192.63) and grows with **the switch of the receiver** —one
-- more control means a new shape, and a shape of another version is thrown away— (docs/30, docs/45).
local kLayout = 'v2'
local kStateBytes = 256

-- **The sizes are chosen in millimetres and then made into pixels** (docs/93, and the owner: *«make the letter of the GPS app bigger, the buttons
-- are ridiculously small and there is text in grey and SMALL»*): this page had a margin of 1,5 mm, the subtitle and the foot at **scale 2**
-- (a blot) in grey, the numbers at scale 3 in grey and a switch of **4,8 mm**, which is not even the minimum of 7 mm. The three sizes that
-- rule: **28 px of margin** (3 mm), **scale 4** for any word that is read (28 px of cap height, 3 mm) and **84 px of button**
-- (9 mm, which is what a finger finds without looking) (docs/30, docs/90, docs/93).
local MARGIN = 28
local TITLE_H = 56             -- the title at scale 5 (35 px) and its air
local SUB_H = 40               -- the subtitle at scale 4
local GAP = 14                 -- 1,5 mm between two blocks
local NOTE_H = 40              -- the foot at scale 4
-- **The switch of the receiver** (1.0.12): a row of button above the foot, because it is something that is pressed and not a reading
-- (docs/30, docs/45). **9 mm**: 84 px and the word at scale 4 (docs/93).
local RECEIVER_H = 84

-- **How often the sky is read again and how often it is repainted** (0.192.63): the kernel reads the receiver at every turn —it has no
-- interrupt to do it better—, so this page only has to decide when it draws. **A second for the numbers and six for the
-- map**: the paper is ink and every pass leaves the ghost of the previous one, and a clock of seconds that is repainted every second says
-- nothing that the one of two seconds ago did not say (docs/30, docs/85).
local kReadMs = 1000
local kNumbersMs = 2000
local kSkyMs = 6000

-- **Where the `dop` starts**: the title is `GPS` and its letters end a hundred and twenty pixels in, so what is left on the right
-- is three hundred and seventy-six and `dop 0.9/1.2/1.5` asks for three hundred and sixty (docs/93).
local kDopX = 136

local wid, hei = 540, 892
local title, dop_label, subtitle, sky_canvas, info_canvas, footer, receiver

local state_block = nil

local function the_state()
  -- **A block the system has taken back cannot be used** (0.192.55, docs/30): the session blocks are the first thing the
  -- allocator gives back when the memory is short, and every call on one that is gone raises and ends the app.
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
  block:write(0, string.format('%s\n', kLayout))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, kStateBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  if (text:match('^([^\n]*)') or '') ~= kLayout then return end
end

-- ------------------------------------------------------------------ what the receiver says, said the way a person says it

-- **The degrees with seven decimals and the side of the world**: 10⁻⁷ of a degree is a centimetre on the ground, so the decimals of the receiver
-- are all visible and none is decorative (docs/50).
local function lat_lon(value_e7, positive, negative)
  local value = value_e7 or 0
  local side = (value < 0) and negative or positive
  if value < 0 then value = -value end
  return string.format('%.7f %s', value / 10000000, side)
end

-- **The distance as a person reads it**: metres when it is near and kilometres when it is not (the receiver gives it in centimetres).
local function metres(value)
  local m = value or 0
  if m >= 1000 or m <= -1000 then return string.format('%.2f km', m / 1000) end
  return string.format('%.1f m', m)
end

-- **The speed of the bridge is in metres per second** and not in centimetres: `gps.info()` gives the distances in metres and what a person
-- reads is km/h, so the factor is 3,6 and that is it (docs/30).
-- **And without a decimal when it is already three figures** (docs/93): `1500.0 m - 120.0 km/h` are twenty-one letters and the line has
-- twenty; `1.50 km - 120 km/h` says the same and it fits.
local function kmh_short(m_s)
  local v = (m_s or 0) * 3.6
  if v >= 100 or v <= -100 then return string.format('%.0f km/h', v) end
  return string.format('%.1f km/h', v)
end

-- **The hour of the sky, which is UTC**: it is said like this and it is not converted, because a page that shows the hour of the satellite as if it were the one of
-- the person would not let one see whether the clock of the board is right (docs/30, docs/60).
local function sky_time(time)
  if time == nil or not time.valid then return 'no date from the sky' end
  -- **The short date, which at scale 4 is what fits** (docs/93): `2026-11-26 13:30:08 UTC` are twenty-three letters and the page has
  -- twenty; the day and the month and the whole hour say the same and they fall inside.
  return string.format('%02d/%02d %02d:%02d:%02d UTC', time.day or 0, time.month or 0, time.hour or 0, time.minute or 0,
                       time.second or 0)
end

-- **The quality of the position, with the name the receiver gives**: 0 is none, 1 GPS, 2 differential, 4 RTK fix, 5 RTK float and 6
-- estimated. A number alone does not say whether a position is of centimetres or of ten metres (docs/50).
local kQuality = {
  [0] = 'no fix',
  [1] = 'GPS',
  [2] = 'DGPS',
  [3] = 'PPS',
  [4] = 'RTK fixed',
  [5] = 'RTK float',
  [6] = 'estimated',
}

-- The eight points of the course, because a number of degrees does not say where anybody is going.
local kPoints = { 'N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW' }

local function course_name(deg10)
  local point = (math.floor((deg10 or 0) / 10) + 22) // 45
  if point < 0 then point = 0 end
  if point > 7 then point = 7 end
  return kPoints[point + 1]
end

-- ------------------------------------------------------------------ the state that is read

local the_fix = nil
-- **The reason that has already been said to the log** (0.1.11): what is repeated at every paint is not said there again, and what changes is said
-- (docs/30, docs/50).
local said_headline = nil

local function read_the_sky()
  local ok, info = pcall(gps.info)
  if ok and type(info) == 'table' then
    the_fix = info
  else
    the_fix = nil
  end
  return the_fix
end

local function powered()
  local ok, about = pcall(gps.caps)
  return ok and type(about) == 'table' and about.powered == true
end

-- **What the module says of itself** (0.1.19): if the wire did not come up, at how many bauds it has answered or why it has not answered, which
-- is what the driver knows and what a page has to show when there is nothing to show (docs/30, docs/50).
local function the_reason()
  local ok, about = pcall(gps.caps)
  if ok and type(about) == 'table' and type(about.last_error) == 'string' then return about.last_error end
  return ''
end

-- ------------------------------------------------------------------ the sky map

-- **The circle of the sky**: the centre is the zenith and the edge the horizon, so a satellite at 90° of elevation falls in the middle and one at 0° at
-- the edge —which is exactly how a sky map of all one's life is drawn, and what makes it seen at once if what is missing is low
-- sky or high sky—. The azimuth is the angle: the north at the top, the east on the right (docs/30, docs/50).
local kSkyRings = { 30, 60 }

local function paint_the_sky(canvas)
  local box = canvas:caps()
  canvas:clear(15)
  -- **The cardinal points are text and they are read** (docs/93): they were at scale 3 and in grey, so they were neither seen nor read.
  local scale = 4
  local lh = ui.line_height(scale)
  -- **The letters go outside and the circle leaves a line of air on every side**: inside the ring the letters ate the satellites
  -- of the horizon —on the glass, the `N` on top of 29 and the `E` on top of 31—, and what has to be clear is where the sky is empty, not where the
  -- north is (docs/30, docs/93).
  local radius = math.min(box.width, box.height) // 2 - lh - 6
  if radius < 40 then radius = 40 end
  local cx = box.width // 2
  local cy = box.height // 2

  -- The rings of 30 and 60 degrees of elevation, and the cross of the cardinal points: the frame of the map.
  local ring_level = 11
  canvas:circle(cx, cy, radius, ring_level)
  for i = 1, #kSkyRings do
    local r = radius * (90 - kSkyRings[i]) // 90
    if r > 6 then canvas:circle(cx, cy, r, ring_level) end
  end
  canvas:line(cx - radius, cy, cx + radius, cy, ring_level)
  canvas:line(cx, cy - radius, cx, cy + radius, ring_level)
  canvas:text(cx - ui.text_width('N', scale) // 2, cy - radius - lh - 2, 'N', scale, 0)
  canvas:text(cx + radius + 8, cy - lh // 2, 'E', scale, 0)
  canvas:text(cx - ui.text_width('S', scale) // 2, cy + radius + 2, 'S', scale, 0)
  canvas:text(cx - radius - ui.text_width('W', scale) - 8, cy - lh // 2, 'W', scale, 0)

  -- **And the satellites**: the dot is the number of the satellite, the size says whether the receiver counts it for the position and the tone the
  -- strength of the signal —black is the one that arrives strong and grey the one that is barely seen— (docs/30).
  local sky = {}
  local ok, list = pcall(gps.sky)
  if ok and type(list) == 'table' then sky = list end
  for i = 1, #sky do
    local one = sky[i]
    local elevation = one.elevation or 0
    local azimuth = one.azimuth or 0
    if elevation > 90 then elevation = 90 end
    local r = radius * (90 - elevation) // 90
    local angle = math.rad((azimuth or 0) - 90)
    local x = cx + math.floor(math.cos(angle) * r)
    local y = cy + math.floor(math.sin(angle) * r)
    local snr = one.snr or 0
    local level = 0
    if snr > 0 and snr < 20 then
      level = 6
    elseif snr >= 20 and snr < 35 then
      level = 3
    end
    -- **The number of the satellite is not there, and it is a decision** (docs/93): it was at scale 2 in grey —the owner's «text en gris i PETIT»—
    -- and at the size a person can read, ten of them on a nineteen-millimetre circle are one blot on another. What this map has to
    -- say is **where the sky is empty**, and that the disc says: what counts for the position is full with a ring and what does not, small, and the
    -- tone is the strength of the signal. The numbers upside down and ten pieces of letter say nothing that the line `GPS 6/10` does not say.
    local size = one.used and 9 or 6
    canvas:disc(x, y, size, level)
    if one.used then canvas:circle(x, y, size + 2, 0) end
  end

  if #sky == 0 then
    local words = powered() and 'no satellite' or 'receiver off'
    canvas:text(cx - ui.text_width(words, scale) // 2, cy - lh // 2, words, scale, 0)
  end
end

-- ------------------------------------------------------------------ the numbers

-- **The size of the letter that fits** (0.1.19): the canvas of the numbers is five hundred and twelve pixels and a line of three was a bit
-- over, so the last number of the row —the `pdop`, the last of the date— stayed outside the canvas and the page said
-- something that it was not. The size is chosen looking at **the longest line of this drawing** and going down until they all fit (docs/30, docs/90).
local function a_scale_that_fits(lines, wide, most)
  local scale = most
  while scale > 1 do
    local fits = true
    for i = 1, #lines do
      if lines[i] ~= nil and ui.text_width(lines[i], scale) > wide then
        fits = false
        break
      end
    end
    if fits then return scale end
    scale = scale - 1
  end
  return 1
end

-- **The separator is ASCII** (0.1.19): the middle dot of this page was written as UTF-8 and this system's face is Latin-1, so
-- every separator came out as two broken letters (`Â·`) —what the owner saw on the line below the app of the letter by hand and that
-- here was in every sentence— (docs/30, docs/90).
local kSplit = ' - '

-- **A sentence that does not fit is split by words and is not made small** (docs/93): at scale 4 this glass holds twenty letters, so a
-- long text —the reason for having no position, which is what a person has to read— is spread in lines of the size that is read in
-- stead of going down the scale to the blot the owner complained about.
local function a_lines(text, wide)
  local out, line = {}, ''
  for word in tostring(text or ''):gmatch('%S+') do
    local try = (line == '') and word or (line .. ' ' .. word)
    if line ~= '' and ui.text_width(try, 4) > wide then
      out[#out + 1] = line
      line = word
    else
      line = try
    end
  end
  if line ~= '' then out[#out + 1] = line end
  return out
end

local function paint_the_numbers(canvas)
  local box = canvas:caps()
  canvas:clear(15)
  -- **The letter, as big as fits on the page** (0.192.63, the owner: *«Make the letter bigger, you still have sight»*): the position is
  -- the biggest thing on the page and the rest goes below it, and the size of each half is **the one that fits** (0.1.19, docs/30, docs/90).
  local y = 2
  local fix = the_fix

  if fix == nil then
    canvas:text(0, y, 'the receiver is off', a_scale_that_fits({ 'the receiver is off' }, box.width, 6), 0)
    return
  end

  if not fix.fix then
    -- **Why there is no position, and not a «not yet» that covers it all** (0.1.10, the owner: *«I never get the position»*): there are
    -- **four** ways of having none and each one is mended in a different way —the switch, the wire, the antenna or the sky—, so
    -- the first line says which one it is. Before, the box said «no position yet» in the four cases, and whoever looked at the page with the
    -- receiver off read the zero satellites as an antenna problem (docs/30, docs/50).
    local headline = 'no position yet'
    local hint = 'the sky has not closed the circle'
    if not powered() then
      headline = 'the receiver is off'
      hint = 'the switch below opens the service'
    elseif (fix.sentences or 0) == 0 then
      headline = 'the module is silent'
      -- **And what the module has said of itself** (0.1.19): the driver knows whether the wire came up, at which rate the module
      -- answered and why it did not, and a page that only says «wait» makes one guess what the system already knows. The watchdog of the
      -- kernel tries it again by itself every half minute, so this line also changes on its own (0.192.90, docs/30, docs/50).
      hint = 'check the wire and the bauds'
      local why = the_reason()
      if why ~= '' then hint = hint .. ': ' .. why end
    elseif (fix.satellites_seen or 0) == 0 then
      headline = 'no satellite in view'
      hint = 'the antenna sees nothing: the sky, the cable, or the rail'
    end
    -- **The reason, also to the log** (0.1.11): the line is what a person with a cable reads and what a test can read, and a
    -- line per change and not one per paint —the box is painted again every few seconds and what has not changed is not said (docs/30,
    -- docs/50).
    if said_headline ~= headline then
      said_headline = headline
      console.print('gps: ' .. headline)
    end
    local head = a_scale_that_fits({ headline }, box.width, 6)
    canvas:text(0, y, headline, head, 0)
    y = y + ui.line_height(head) + 8
    -- **Never below scale 4 and never in grey** (docs/93): the reason for having no position is the one line a person has to
    -- read, and the one that was there was scale 3 and level 8 — «text en gris i PETIT». What does not fit in a line is split by words.
    local words = a_lines(hint, box.width)
    if powered() then
      local more = a_lines(string.format('%d sats in view, %d sent', fix.satellites_seen or 0, fix.sentences or 0), box.width)
      for i = 1, #more do words[#words + 1] = more[i] end
    end
    for i = 1, #words do
      canvas:text(0, y, words[i], 4, 0)
      y = y + ui.line_height(4) + 4
    end
    return
  end
  -- **With a position there is no reason to say** (0.1.11): and the next one that comes is said again, which is what makes the log
  -- always say what the glass says now (docs/30).
  said_headline = nil

  -- **The position, big**: it is what a person has come to see and what can be dictated over the telephone (docs/30).
  local lat = lat_lon(fix.lat_e7, 'N', 'S')
  local lon = lat_lon(fix.lon_e7, 'E', 'W')
  local head = a_scale_that_fits({ lat, lon }, box.width, 6)
  canvas:text(0, y, lat, head, 0)
  y = y + ui.line_height(head) + 4
  canvas:text(0, y, lon, head, 0)
  y = y + ui.line_height(head) + 8

  -- **One thing per line** (0.192.63): at the scale that is read from afar, a line only fits if it says three or four things, and what
  -- is cut is not a detail but the last number of the row. Every line is a question —how much, how, with what, when— and so none is lost
  -- (docs/30, docs/90).
  -- **Three lines and short, because at scale 4 only about twenty letters fit** (docs/93): a page read on a 4,7" glass holds twenty
  -- characters at the size a person can read, so what is said is chosen —the short hour and not the `AAAA-MM-DD`— and what does not fit
  -- (the `dop`, the age of the position) goes to the subtitle, which is wide, or outside.
  local lines = {
    string.format('%s%s%s', metres(fix.altitude), kSplit, kmh_short(fix.speed)),
    string.format('%s %0.1f deg', course_name(fix.course), fix.course or 0),
    string.format('%s %d/%d', kQuality[fix.quality or 0] or 'quality ?', fix.satellites_used or 0,
                  fix.satellites_seen or 0),
  }
  -- **All the lines at the same size and in ink, and the one that does not fit shortened and not in grey** (docs/93).
  local small = a_scale_that_fits(lines, box.width, 4)
  local lh = ui.line_height(small)
  for i = 1, #lines do
    canvas:text(0, y, lines[i], small, 0)
    y = y + lh + 4
  end
end

-- ------------------------------------------------------------------ the page

local function the_subtitle()
  local fix = the_fix
  if fix == nil or not powered() then return 'the receiver is off' end
  if fix.fix then
    -- **The hour of the sky in the subtitle** (0.1.19): it is a wide line and the glass has twenty letters at the size a person reads, so
    -- the date and the hour fall whole and the canvas of the numbers stays for the position (docs/30, docs/60, docs/93).
    return sky_time(fix.time)
  end
  if (fix.sentences or 0) == 0 then return 'the module is silent' end
  -- **That it does not say the same as the line below** (docs/93): the count of satellites is one line below, in the numbers, and a page
  -- that says it twice spends half of the little that fits.
  return 'waiting for a fix'
end

local function the_footer()
  local fix = the_fix
  local said
  if fix ~= nil and fix.synced_ms ~= nil then
    said = string.format('%d s', (fix.synced_ms or 0) // 1000)
  elseif fix ~= nil and fix.fix then
    said = 'not yet'
  else
    said = 'no position'
  end
  local ok, sync = pcall(cfg.gps_sync)
  -- **Twenty letters at scale 4 and no more** (docs/93): the foot said forty-two and the system cut it with a `…` — «sky clock 2 s ago,
  -- syn…» was seen on the glass.
  if ok and sync == true then return 'clock ' .. said .. ', sync on' end
  return 'clock ' .. said .. ', sync off'
end

-- **The sizes are computed once and both halves use them** (0.192.63): a canvas with a buffer **cannot be
-- resized** —its pixels are a block asked for with one size and another size is another canvas—, so the size that is
-- given to `ui.canvas` has to be the definitive one and not the one of a trial. With the sizes half done the canvas kept the height of the
-- trial and the last lines of the numbers fell outside, which is what was seen in the first capture (docs/30, docs/90).
local function sizes()
  local top = MARGIN + TITLE_H + SUB_H + GAP
  local switch_h = RECEIVER_H + GAP
  local room = hei - top - MARGIN - NOTE_H - GAP - switch_h
  -- **The height of the numbers is not chosen: it is the one its lines ask for** (docs/30, docs/93): the position at scale 6, the four
  -- lines below at scale 4 and the air of each one. A canvas with a buffer cannot be resized, so what is given to it has to
  -- be the definitive one; and what the sky map gets is what is left.
  local head = 2 * ui.line_height(6) + 8     -- the position, at scale 6
  local rows = 3 * (ui.line_height(4) + 4)   -- and the three lines that accompany the position, at scale 4
  local info_h = head + rows + 4
  -- **The air between the sky and the numbers is counted** (docs/93): before, the canvas of the numbers ate the `GAP` and its last line
  -- stayed under the switch — it was seen on the glass with `143 sent, 0 bad` touching the button.
  local sky_h = room - GAP - info_h
  if sky_h < 200 then
    sky_h = 200
    info_h = room - GAP - sky_h
  end
  return sky_h, info_h
end

local function layout()
  local y = MARGIN
  if title ~= nil then
    title:resize(wid - 2 * MARGIN, TITLE_H)
    title:place(MARGIN, y)
  end
  y = y + TITLE_H
  if dop_label ~= nil then
    -- **The `dop` on the right of the title**: the three dilutions are the number a person compares with another receiver, and the title row
    -- has the half page empty; the canvas of the numbers, with the position this big, holds three lines and no more (docs/30, docs/93).
    dop_label:resize(wid - MARGIN - kDopX, SUB_H)
    dop_label:place(kDopX, MARGIN + 8)
  end
  if subtitle ~= nil then
    subtitle:resize(wid - 2 * MARGIN, SUB_H)
    subtitle:place(MARGIN, y)
  end
  y = y + SUB_H + GAP
  local sky_h = sizes()
  if sky_canvas ~= nil then
    sky_canvas:place(MARGIN, y)
  end
  y = y + sky_h + GAP
  if info_canvas ~= nil then
    info_canvas:place(MARGIN, y)
  end
  if receiver ~= nil then
    receiver:resize(wid - 2 * MARGIN, RECEIVER_H)
    receiver:place(MARGIN, hei - MARGIN - NOTE_H - GAP - RECEIVER_H)
  end
  if footer ~= nil then
    footer:resize(wid - 2 * MARGIN, NOTE_H)
    footer:place(MARGIN, hei - MARGIN - NOTE_H)
  end
end

-- **A word that is shortened leaves the tail of the previous one on the glass** (0.1.10, the owner: *«I never get the position»* and the
-- capture that showed it: `the sky: 6 of 10 sats, dop 0.9/1.2/1.5in view`, with the piece of the old sentence behind). This
-- panel does not erase by itself: a fast pass leaves five sixteenths of what was there, and what is needed is **to say it when the text changes** and
-- to paint it with `gld16`, which cleans, lands at the level and makes no flash —the same lesson as the strip of the map (docs/30, docs/50, docs/90).
local words_changed = false

local function refresh_the_words()
  if dop_label ~= nil then
    local fix = the_fix
    local said = ''
    if fix ~= nil and fix.fix then
      said = string.format('dop %.1f/%.1f/%.1f', fix.hdop or 0, fix.vdop or 0, fix.pdop or 0)
    end
    if said ~= dop_label.text then
      dop_label.text = said
      words_changed = true
    end
  end
  if subtitle ~= nil then
    local said = the_subtitle()
    if said ~= subtitle.text then
      subtitle.text = said
      words_changed = true
    end
  end
  if footer ~= nil then
    local said = the_footer()
    if said ~= footer.text then
      footer.text = said
      words_changed = true
    end
  end
end

-- **`cfg.gps()` is the fence** (1.0.12, and since 1.0.16 it is what decides whether this page reads the sky): the saved word of the
-- key of the panel, which is the same one that answers `gps.caps().powered`; the page has no other (docs/30, docs/50).
local function the_switch()
  local ok, on = pcall(cfg.gps)
  return ok and on == true
end

-- **The button says two things and nothing else** (1.0.12, and two since 1.0.16): the switch is **the service** —the same one as the key of the panel and
-- as `cfg gps on|off`—, so either the receiver works or it does not work, and there is no third thing that is «on while this
-- page is here»: with the key closed this page cannot read the sky (docs/30, docs/50).
local function name_the_switch()
  if receiver == nil then return end
  receiver.title = the_switch() and 'Receiver: on' or 'Receiver: off'
end

local function build()
  local c = ui.caps()
  wid, hei = c.width, c.height
  ui.clear(15)
  title = ui.label(wid - 2 * MARGIN, TITLE_H)
  if title ~= nil then
    title.text = 'GPS'
    title.scale = 5
    title.align = 'left'
  end
  dop_label = ui.label(wid - MARGIN - kDopX, SUB_H)
  if dop_label ~= nil then
    dop_label.scale = 4
    dop_label.align = 'right'
    dop_label.color = 0
    dop_label.background = 15
  end
  subtitle = ui.label(wid - 2 * MARGIN, SUB_H)
  if subtitle ~= nil then
    -- **Scale 4 and ink** (docs/93): the subtitle was a scale-2 grey blot — 1,5 mm and a mid level, which is the «text en gris i
    -- PETIT» the owner named. A word that is read is ink on paper and never below 2,5 mm of cap height.
    subtitle.scale = 4
    subtitle.align = 'left'
    subtitle.color = 0
    -- **The paper is opaque**: a label that does not paint its background leaves the old text under the new one (docs/30, docs/90).
    subtitle.background = 15
  end
  local sky_h, info_h = sizes()
  sky_canvas = ui.canvas(wid - 2 * MARGIN, sky_h)
  info_canvas = ui.canvas(wid - 2 * MARGIN, info_h)
  footer = ui.label(wid - 2 * MARGIN, NOTE_H)
  if footer ~= nil then
    footer.scale = 4
    footer.align = 'left'
    footer.color = 0
    footer.background = 15
  end
  -- **The switch of the receiver** (1.0.12, the owner: *«Make the GPS keep working in the background … a button like the one of
  -- bluetooth and wifi is the way»*): it is the same saved switch as `cfg gps on|off` and the one the icon of the bar reads, so
  -- turning it on here means that the system goes on writing the position to the card when this page has closed
  -- (docs/30, docs/50).
  receiver = ui.button(wid - 2 * MARGIN, RECEIVER_H)
  if receiver ~= nil then
    receiver.background = 15
    receiver.border = 0
    -- **The word of the button at scale 4** and the button of 9 mm (docs/93): it was a button of 4,8 mm with the letter of 1,5 mm, so neither the
    -- finger found it nor could one read what it does.
    receiver.scale = 4
    receiver.on_click = function()
      local want = not the_switch()
      local ok = pcall(cfg.gps, want)
      if not ok then
        console.print('gps: the switch does not answer')
      end
      -- **And nothing else** (1.0.16): the button opens or closes the service, which is the same as the key of the panel and `cfg gps on|off`; with the key
      -- closed this page is left without a sky and it says so, which is what has to happen in a fence (docs/30, docs/50).
      read_the_sky()
      name_the_switch()
      refresh_the_words()
      if info_canvas ~= nil then
        paint_the_numbers(info_canvas)
        info_canvas:invalidate()
      end
      ui.present('gl16')
    end
    name_the_switch()
  end
end

-- ------------------------------------------------------------------ the app

load_state()
build()
layout()

-- **The page does not turn anything on** (1.0.16, the owner: *«These buttons are circuit breakers, if these are not ON, no app can use the services»*):
-- the receiver's key of the panel is the switch, and a page that opened it by itself would be a page that goes round the fence —and it
-- was: opening the GPS turned the module on and closing it turned it off, so the switch said one thing and the glass did another. What
-- this page does is **read** what the service gives it, and the button below is the one that opens the service when the person wants it (docs/30, docs/50).
read_the_sky()
refresh_the_words()
if sky_canvas ~= nil then paint_the_sky(sky_canvas) end
if info_canvas ~= nil then paint_the_numbers(info_canvas) end
ui.present()
save_state()

local last_read = sys.time_ms() or 0
local last_numbers = last_read
local last_sky = last_read

-- **The loop reads and repaints when it is time** (docs/30): the kernel already reads the receiver at every turn, so here it is only decided
-- how often it is drawn again. A clock of seconds does not ask for a repaint every second and a page of ink even less.

-- **The hooks are defined BEFORE the loop** (1.1.22): a `function on_resize` written after an endless loop is never defined, because
-- the chunk never gets there, and a page that does not answer the resize keeps the height of the glass: its bottom rows go under the
-- band of the keyboard, which the system draws **outside** the view (the owner: *«the keyboard is outside the view of the app. It cannot
-- overlap!!»*). The `map` had the same hole and it was found there (docs/30, docs/45, docs/90).
function on_resize(w, h)
  wid, hei = w, h
  ui.clear(15)
  if sky_canvas ~= nil then sky_canvas:release() end
  if info_canvas ~= nil then info_canvas:release() end
  sky_canvas, info_canvas = nil, nil
  build()
  layout()
  read_the_sky()
  refresh_the_words()
  if sky_canvas ~= nil then paint_the_sky(sky_canvas) end
  if info_canvas ~= nil then paint_the_numbers(info_canvas) end
  ui.present()
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  -- **And nothing is turned off** (1.0.16): the receiver is not this page's. The switch of the panel rules whether the service is open, and closing a
  -- page is not closing a service —if it were, opening the GPS and closing it would turn off the logging that the person turned on by hand (docs/30, docs/50).
end

while true do
  sys.delay(250):await()
  local now = sys.time_ms() or 0
  if now - last_read >= kReadMs then
    last_read = now
    read_the_sky()
    refresh_the_words()
    -- **And the word that has changed is painted clean** (0.1.10): `gld16` erases what was there and makes no flash (docs/30, docs/50).
    if words_changed then
      words_changed = false
      if subtitle ~= nil then subtitle:invalidate() end
      if footer ~= nil then footer:invalidate() end
      ui.present('gld16')
    end
  end
  if now - last_numbers >= kNumbersMs then
    last_numbers = now
    if info_canvas ~= nil then
      paint_the_numbers(info_canvas)
      info_canvas:invalidate()
    end
    -- **The foot goes with the numbers**: it says when the sky has been believed, and it is a number that changes on its own (docs/30, docs/60).
    if footer ~= nil then footer.text = the_footer() end
    ui.present('gl16')
  end
  if now - last_sky >= kSkyMs then
    last_sky = now
    if sky_canvas ~= nil then
      paint_the_sky(sky_canvas)
      sky_canvas:invalidate()
    end
    ui.present('gl16')
  end
  ui.present()
end
