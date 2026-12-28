-- notifications: **the notifications of the phone, in a list and one by one** (26/12/2026, 0.2.0).
--
-- The owner: *«Fes una app lua que obtingui les notificacions d'android i les mostri en una llista (amb tots els
-- detalls útils)»*, and later *«Amplia l'app de Notifications, vull tota l'informació que té la notificació»*.
--
-- **The list is the shade** (`notif.list()`): the notifications the phone has right now, newest first, which is a state
-- and not a stream —a page that opens when the phone has been quiet for an hour has to show what is there—. It is asked
-- again every second and painted only when something has moved (docs/30, docs/50).
--
-- **Every row says what a person needs to know of a notification**: the app that posted it and the hour it did (scale
-- 3, the secondary line), the title (scale 4) and the text, in two lines and broken at the spaces (scale 3). A row is a
-- stop of the dial and a finger opens it.
--
-- **The page of one notification** (0.2.0) is the whole record: the message —the short line, the whole body of a
-- big text, the lines of an inbox, the subtext— and everything the phone says about it —the package, the channel, the
-- category, the buttons it offers, the group, the badge, the bar of progress, the importance, the colour, the flags and
-- the moment it was posted—. It is a sheet of text that a finger scrolls (`ui.textbox_multiline` read-only), and the
-- back key of the system is at the top left, nine millimetres high (docs/93 §5).
--
-- **Without the access there is nothing to read** and the page says it: the person grants it in a page of Android, and
-- the key that takes them there is the system's `ui.button` of nine millimetres (docs/93, docs/85).

local kLayout = 'v2'
local kStateBytes = 384

local view = ui.caps()

-- **Every size is a millimetre first** (docs/93): the page of the phone keeps the 9.2 pixels a millimetre of the system,
-- so the margin of two millimetres is twenty pixels, the title is scale 5 and the key of the page nine millimetres, which
-- is eighty-four pixels.
local kMargin = 20
local kTop = 12
local kTitleH = 56
local kKeyH = 84
-- **What the head of a page that opens from another one takes**: twelve pixels of air under the bar, the key of nine
-- millimetres and eight of gap, which is a hundred and four (docs/93 §5).
local kHead = 104
-- **How often the shade is asked again**: the call crosses to Android and the paper is ink, so a second is what a page
-- of news needs and not a turn of the kernel (docs/30, docs/50).
local kReadMs = 1000
-- **How many notifications the page keeps**: the shade of a phone is a dozen, and a list that grows without a ceiling is
-- a page nobody can walk. The binding of `notif.list()` carries this many.
local kMost = 24
local kNameScale = 3
local kTitleScale = 4
local kTextScale = 3
local kDetailScale = 4
local kTextLines = 2
local kGap = 12
-- **The finger that opened the page does not press its key** (docs/30, docs/90): the tap that opened the app is still
-- in the air, and its lift lands over the key of the settings when the access is not granted.
local kSettle = 1000
local built_at = 0

local function fresh()
  return (sys.time_ms() or 0) < built_at + kSettle
end

local title, count_label, list, note, key, head_back, head_title, sheet
local shade = {}
local mark = ''
local enabled = false
local state_block = nil
local page_now = 1
-- **The notification whose page is open**, by the name of what it is, and what that page holds.
local open_id = nil
local open_text = ''
local open_top = 0
local wanted_open = nil
local wanted_back = false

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
  local lines = { kLayout, string.format('page=%d', page_now) }
  if open_id ~= nil then lines[#lines + 1] = 'open=' .. open_id end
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
  local page = tonumber(text:match('\npage=(%-?%d+)') or '')
  if page ~= nil and page >= 1 and page <= 1024 then page_now = page end
  open_id = text:match('\nopen=([^\n]+)')
end

-- ---------------------------------------------------------------- what a notification is

-- **One line of text is one line**: a notification with a return in its text is not a paragraph for this widget, which
-- breaks the lines by their width and not by the ones the phone wrote (docs/30).
local function one_line(text)
  local s = tostring(text or '')
  s = s:gsub('[\r\n\t]+', ' ')
  s = s:gsub('%s%s+', ' ')
  return s
end

local function the_name(one)
  local label = one.label
  if label == nil or label == '' then label = one.app or '' end
  return one_line(label)
end

-- **The name of a notification**: what it is and not where it is in the list, because a list that is read again every
-- second moves its rows and a page has to stay on the one the person opened (docs/30, docs/45 §5 bis).
local function id_of(one)
  return one_line(one.app) .. '\1' .. one_line(one.title) .. '\1' .. tostring(one.when_ms or 0)
end

local function find_in_shade(id)
  for i = 1, #shade do
    if id_of(shade[i]) == id then return shade[i] end
  end
  return nil
end

-- **The hour it arrived, or the day when it is not today**: a notification of yesterday that says `18:32` is a lie of
-- twelve hours, and the two forms are short enough for the corner of a row (docs/93).
local function when_text(when_ms)
  if when_ms == nil or when_ms <= 0 then return '' end
  -- **A board that has not been told the hour says none**: the moment of the phone brought to a clock of 1970 is a day
  -- of January of 1970 and not an hour anybody read (docs/60).
  if (time.now() or 0) <= 0 then return '' end
  local that = time.date(when_ms // 1000)
  local now = time.date()
  if that ~= nil and now ~= nil and that.year == now.year and that.month == now.month and that.day == now.day then
    return string.format('%02d:%02d', that.hour or 0, that.min or 0)
  end
  if that == nil then return '' end
  return string.format('%02d/%02d', that.day or 0, that.month or 0)
end

-- **The whole moment**, for the page of one notification, which has the room a row has not.
local function when_full(when_ms)
  if when_ms == nil or when_ms <= 0 then return '' end
  if (time.now() or 0) <= 0 then return '' end
  local that = time.date(when_ms // 1000)
  if that == nil then return '' end
  return string.format('%02d/%02d/%04d %02d:%02d', that.day or 0, that.month or 0, that.year or 0, that.hour or 0,
                       that.min or 0)
end

local function importance_word(n)
  if n == nil or n < 0 or n > 5 then return '' end
  return ({ 'none', 'min', 'low', 'default', 'high', 'max' })[n + 1]
end

local function progress_text(one)
  if one.indeterminate == true then return 'no number' end
  local done = tonumber(one.progress) or -1
  if done < 0 then return '' end
  local most = tonumber(one.progress_max) or -1
  if most > 0 then return string.format('%d of %d', done, most) end
  return tostring(done)
end

local function colour_text(n)
  n = tonumber(n) or 0
  if n == 0 then return '' end
  return string.format('#%06X', n % 0x1000000)
end

local function flags_text(one)
  local words = {}
  if one.ongoing == true then words[#words + 1] = 'ongoing' end
  if one.foreground == true then words[#words + 1] = 'foreground' end
  if one.silent == true then words[#words + 1] = 'silent' end
  if one.clearable == true then words[#words + 1] = 'clearable' end
  if one.summary == true then words[#words + 1] = 'summary' end
  return table.concat(words, ', ')
end

-- **Everything the phone says about one notification** (0.2.0): the message first —the short line, the whole body of a
-- big text, the lines of an inbox, the subtext— and then one line per piece of what the phone knows about it.
local function detail_text(one)
  local rows = {}
  local function add(words)
    if words == nil or words == '' then return end
    rows[#rows + 1] = words
  end
  local function pair(name, value)
    local said = one_line(value)
    if said == '' then return end
    add(name .. ': ' .. said)
  end
  add(the_name(one))
  add(one_line(one.title))
  local short = one_line(one.text)
  local whole = one_line(one.big_text)
  add(short)
  if whole ~= '' and whole ~= short then
    add('')
    add(whole)
  end
  local lines = one_line(one.lines)
  if lines ~= '' and lines ~= short and lines ~= whole then
    add('')
    add(lines)
  end
  if one_line(one.subtext) ~= '' then add(one_line(one.subtext)) end
  add('')
  pair('app', one.app)
  pair('channel', one.channel)
  pair('category', one.category)
  pair('actions', one.actions)
  pair('group', one.group)
  if (tonumber(one.number) or 0) > 0 then add('badge: ' .. tostring(one.number)) end
  local bar = progress_text(one)
  if bar ~= '' then add('progress: ' .. bar) end
  local importance = importance_word(tonumber(one.importance) or -1)
  if importance ~= '' then add('importance: ' .. importance) end
  local colour = colour_text(one.color)
  if colour ~= '' then add('colour: ' .. colour) end
  local flags = flags_text(one)
  if flags ~= '' then add('flags: ' .. flags) end
  local posted = when_full(one.when_ms)
  if posted ~= '' then add('posted: ' .. posted) end
  return table.concat(rows, '\n')
end

-- **The same shade twice is not a page to paint**: the signature of what the rows say, so a second that changed nothing
-- costs no ink at all (docs/50, docs/93).
local function signature_of(what)
  local parts = {}
  for i = 1, #what do
    local one = what[i]
    parts[#parts + 1] = tostring(one.app) .. '\1' .. tostring(one.title) .. '\1' .. tostring(one.text) ..
                           '\1' .. tostring(one.when_ms) .. '\1' .. tostring(one.label)
  end
  return table.concat(parts, '\2')
end

-- ---------------------------------------------------------------- the list

local function give_back()
  if list ~= nil then
    list:release()
    list = nil
  end
  if note ~= nil then
    note:release()
    note = nil
  end
  if key ~= nil then
    key:release()
    key = nil
  end
  if head_back ~= nil then
    head_back:release()
    head_back = nil
  end
  if head_title ~= nil then
    head_title:release()
    head_title = nil
  end
  if sheet ~= nil then
    sheet:release()
    sheet = nil
  end
  if title ~= nil then
    title:release()
    title = nil
  end
  if count_label ~= nil then
    count_label:release()
    count_label = nil
  end
end

-- **A row of the list**: the app and the hour, the title and the text. Each one is a `ui.label` inside a `ui.list_entry`,
-- which is the row that paints the paper, the separator and the inverted face of the cell the dial is on (docs/30,
-- docs/90).
local function add_row(wide, row_h, one)
  local entry = ui.list_entry(wide, row_h)
  if entry == nil then return end
  entry.background = 15
  entry.separator = true

  local line3 = ui.line_height(kNameScale)
  local line4 = ui.line_height(kTitleScale)
  -- **Two pixels of air between the lines**: the table of the flash has no leading of its own —its line is exactly its
  -- letters— and three lines stuck one on the other read as a single blot (seen in the emulator, docs/93).
  local hour_w = ui.text_width('00/00', kNameScale) + 6
  local hour = ui.label(hour_w, line3)
  if hour ~= nil then
    hour:place(wide - kGap - hour_w, 6)
    hour.text = when_text(one.when_ms)
    hour.scale = kNameScale
    hour.align = 'right'
    hour.color = 0
    hour.background = 15
    entry:add(hour)
  end
  local name_w = wide - 2 * kGap - hour_w
  local name = ui.label(name_w, line3)
  if name ~= nil then
    name:place(kGap, 6)
    name.text = the_name(one)
    name.scale = kNameScale
    name.color = 0
    name.background = 15
    entry:add(name)
  end

  local body_w = wide - 2 * kGap
  local head = ui.label(body_w, line4)
  if head ~= nil then
    head:place(kGap, 6 + line3 + 2)
    head.text = one_line(one.title)
    head.scale = kTitleScale
    head.color = 0
    head.background = 15
    entry:add(head)
  end

  local words = ui.label(body_w, kTextLines * line3)
  if words ~= nil then
    words:place(kGap, 6 + line3 + 2 + line4 + 2)
    words.text = one_line(one.text)
    words.scale = kTextScale
    words.lines = kTextLines
    words.color = 0
    words.background = 15
    entry:add(words)
  end

  -- **The finger or the middle key opens the whole record**: the hook only says which one, because a page is built in the
  -- turn of the app and not inside a hook (docs/30, docs/90).
  entry.on_click = function()
    if fresh() then return end
    wanted_open = id_of(one)
  end
  list:add(entry)
end

local function build()
  give_back()
  ui.clear(15)

  -- **The two words of the header do not step on each other**: a label paints its own box, so the count of the right
  -- takes the width it needs and the title is given the rest (seen in the emulator: the number over the title).
  local count_text = (#shade > 0 and enabled) and tostring(#shade) or ''
  local count_w = (count_text ~= '') and (ui.text_width(count_text, 4) + 8) or 0
  -- **The place before the words**: a label paints its text where it is at the moment the words arrive, and one that is
  -- given its text while it is still at (0, 0) leaves that ink on the page for ever (seen on the phone with the drawer).
  title = ui.label(view.width - 2 * kMargin - count_w, kTitleH)
  if title ~= nil then
    title:place(kMargin, kTop + 8)
    title.text = 'Notifications'
    title.scale = 5
    title.align = 'left'
    title.color = 0
    title.background = 15
  end
  count_label = ui.label(count_w, kTitleH)
  if count_label ~= nil then
    count_label:place(view.width - kMargin - count_w, kTop + 8)
    count_label.scale = 4
    count_label.align = 'right'
    count_label.valign = 'middle'
    count_label.color = 0
    count_label.background = 15
    count_label.text = count_text
  end

  local top = kTop + kTitleH
  local wide = view.width - 2 * kMargin
  local room = view.height - top - kMargin

  if notif == nil or sys.caps().notifications ~= true then
    note = ui.label(wide, 2 * ui.line_height(4))
    if note ~= nil then
      note.text = 'This board does not read the notifications of a phone.'
      note.scale = 4
      note.lines = 0
      note.color = 0
      note.background = 15
      note:place(kMargin, top + kGap)
    end
    console.print('notifications: this board does not read the notifications of a phone')
    return
  end

  if not enabled then
    -- **The access is the person's** (docs/30, docs/85): the page says it and takes them to the switch of Android,
    -- because a page of an empty list would say that nobody has written anything, which is not what has happened.
    local said = 'The app has not been given the notifications of the phone.'
    local body_h = math.max(ui.line_height(4), ui.wrap_height(said, wide, 4, 0))
    note = ui.label(wide, body_h)
    if note ~= nil then
      note.text = said
      note.scale = 4
      note.lines = 0
      note.color = 0
      note.background = 15
      note:place(kMargin, top + kGap)
    end
    key = ui.button(wide, kKeyH)
    if key ~= nil then
      key.title = 'Open the settings'
      key.scale = 4
      key.background = 15
      key.border = 0
      key.color = 0
      key:place(kMargin, top + kGap + body_h + kGap)
      key.on_click = function()
        if fresh() then return end
        local ok, err = notif.ask()
        if ok == nil then
          console.print('notifications: the settings did not open: ' .. tostring(err and err.message or err))
        end
      end
    end
    console.print('notifications: the access to the notifications is not granted')
    return
  end

  if #shade == 0 then
    note = ui.label(wide, ui.line_height(4))
    if note ~= nil then
      note.text = 'No notifications'
      note.scale = 4
      note.color = 0
      note.background = 15
      note:place(kMargin, top + kGap)
    end
    console.print('notifications: none')
    return
  end

  local row_h = 6 + ui.line_height(kNameScale) + 2 + ui.line_height(kTitleScale) + 2 +
                    kTextLines * ui.line_height(kTextScale) + 6
  list = ui.list(wide, room)
  if list == nil then
    console.print('notifications: there is no room for the list')
    return
  end
  list.row_height = row_h
  list.separator = true
  list.background = 15
  list.text = 0
  list.dim = 8
  list:place(kMargin, top)
  -- **The page the person was reading** comes back: the widget clamps it to the pages there are now (docs/30).
  list.page = page_now
  list.on_page = function(self, page)
    if page ~= nil and page >= 1 then
      page_now = page
      save_state()
    end
  end

  for i = 1, #shade do
    add_row(wide, row_h, shade[i])
  end
  console.print(string.format('notifications: %d on the shade', #shade))
end

-- ---------------------------------------------------------------- one of them, whole

local function build_detail(one)
  give_back()
  ui.clear(15)

  -- **The head of a page that opens from another one**: the system's back key of nine millimetres at the top left and
  -- the word next to it, sixteen pixels off the edge and twelve under the bar (docs/93 §5).
  head_back = ui.button(kKeyH, kKeyH)
  if head_back ~= nil then
    head_back.icon = 'back'
    head_back:place(16, kTop)
    head_back.on_click = function()
      if fresh() then return end
      wanted_back = true
    end
  end
  head_title = ui.label(view.width - 32 - kKeyH - kGap, kKeyH)
  if head_title ~= nil then
    head_title:place(16 + kKeyH + kGap, kTop)
    head_title.text = the_name(one)
    head_title.scale = kTitleScale
    head_title.align = 'left'
    head_title.valign = 'middle'
    head_title.color = 0
    head_title.background = 15
  end

  -- **A sheet of text that is read and scrolled** (docs/30): with no keyboard, no block of a cursor and no frame, the
  -- paper of the page reaches its border, and a finger walks it.
  local wide = view.width - 2 * kMargin
  local room = view.height - kHead - kMargin
  sheet = ui.textbox_multiline(wide, room)
  if sheet ~= nil then
    sheet:place(kMargin, kHead)
    sheet.scale = kDetailScale
    sheet.color = 0
    sheet.background = 15
    sheet.border = 0
    sheet.framed = false
    sheet.readonly = true
    sheet.caret = false
    sheet.wrap = true
    sheet.text = open_text
    sheet.top = open_top
    sheet.on_swipe = function(self, rows) end
  end
  console.print(string.format('notifications: open %s %s', tostring(one.app), one_line(one.title)))
end

-- ---------------------------------------------------------------- the app

local function read_the_shade()
  local found = {}
  if notif ~= nil then
    local on_the_shade = notif.list()
    if on_the_shade ~= nil then
      for i = 1, #on_the_shade do
        if #found >= kMost then break end
        found[#found + 1] = on_the_shade[i]
      end
    end
  end
  shade = found
end

local function read_the_access()
  local c = (notif ~= nil) and notif.caps() or nil
  enabled = (c ~= nil) and (c.enabled == true) or false
end

local function show_the_list(force)
  local now_mark = (enabled and 'on' or 'off') .. '\3' .. signature_of(shade)
  if not force and now_mark == mark then return false end
  mark = now_mark
  build()
  return true
end

-- **A page that goes by itself gives the view back** (28/12/2026): the detail was pushed when it opened, so closing it
-- without the gesture of the system has to pop the same view or the next one pushes a second depth (docs/30).
local function close_the_detail(pop)
  if pop then app.view_pop() end
  open_id = nil
  open_text = ''
  open_top = 0
  save_state()
  mark = ''
  build()
  ui.present()
end

local function open_the_detail(id, one)
  open_id = id
  open_text = detail_text(one)
  open_top = 0
  save_state()
  build_detail(one)
  ui.present()
  -- **The page of one notification is a view on top of the list** (docs/30): a pinch that comes from big to small goes
  -- back to it and the app hears `on_back`.
  app.view_push()
end

local function refresh(force)
  read_the_access()
  read_the_shade()
  if open_id ~= nil then
    -- **Without the access the shade is not readable**, and a page of one notification built from it would be a page of a
    -- phone that has stopped talking: the list says that instead (docs/30, docs/85).
    local one = enabled and find_in_shade(open_id) or nil
    if one == nil then
      close_the_detail(true)
      return true
    end
    -- **The page is painted again only when the notification says something else**: a second that changed nothing costs
    -- no ink, and the row the person is reading stays where it is.
    local text = detail_text(one)
    if text ~= open_text then
      open_text = text
      if sheet ~= nil then
        open_top = sheet.top or 0
        sheet.text = text
        sheet.top = open_top
      end
      return true
    end
    return false
  end
  return show_the_list(force)
end

load_state()
built_at = sys.time_ms() or 0
read_the_access()
read_the_shade()
if open_id ~= nil then
  local one = enabled and find_in_shade(open_id) or nil
  if one == nil then
    open_id = nil
    show_the_list(true)
  else
    open_text = detail_text(one)
    build_detail(one)
    app.view_push()
  end
else
  show_the_list(true)
end
ui.present()
save_state()

function on_resize(w, h)
  view = ui.caps()
  ui.clear(15)
  built_at = sys.time_ms() or 0
  if open_id ~= nil then
    local one = enabled and find_in_shade(open_id) or nil
    if one ~= nil then
      open_text = detail_text(one)
      build_detail(one)
    else
      open_id = nil
      app.view_pop()
      show_the_list(true)
    end
  else
    show_the_list(true)
  end
  ui.present()
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  give_back()
end

-- **A pinch took the page of the notification away**: the system has already given the view back, so this only puts the
-- list on the glass again (docs/30).
function on_back(depth)
  give_back()
  open_id = nil
  open_text = ''
  open_top = 0
  save_state()
  mark = ''
  console.print(string.format('notifications: back by the gesture, %d views left', depth))
  build()
  ui.present()
end

local last_read = sys.time_ms() or 0
while true do
  sys.delay(250):await()
  if wanted_back then
    wanted_back = false
    app.view_pop()
    close_the_detail()
  end
  if wanted_open ~= nil then
    local id = wanted_open
    wanted_open = nil
    local one = find_in_shade(id)
    if one ~= nil and open_id == nil then open_the_detail(id, one) end
  end
  local now = sys.time_ms() or 0
  if now - last_read >= kReadMs then
    last_read = now
    if notif ~= nil and refresh(false) then ui.present() end
  end
end
