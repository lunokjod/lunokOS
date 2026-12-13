-- wifi: the networks this board knows and the ones around it — the app that manages the radio (0.200.56).
--
-- **The switch at the top is the same lock as the Wi-Fi key of the drop-down panel of the bar** (the owner: *«On/off is
-- a lock in software, the radio always off and it only opens when it is necessary. and this lock is the same as the one of the drop-down
-- panel of the bar»*). Which means this page **invents no switch**: it calls `cfg.wifi(on)`, which is
-- `cfg::set_wifi_on`, the same one the key of the card of the system presses and the same one `cfg wifi on|off` at the prompt. What
-- this lock says is «the radio may work»: the radio does not stay on, it rises for the work that asks for it and it closes again
-- three seconds after the last one (docs/30, docs/75).
--
-- **What the page does**:
--   · **the networks the board knows**, one row per network, with the one that worked last marked —`net.known()`—; a row
--     opens with the finger or with the ring and leads to its page, which is where it can be joined or taken out of the list;
--   · **the ones that are near**, with `net.scan()`, and the row of one that is not in the list leads to the page to write the key;
--   · **a network can be taken out** with the trash of its row, and the trash asks before: a key erased by a finger that
--     was going somewhere else is a network that has to be written again (docs/30).
--
-- **Why it is an app and not a row of Settings**: the same reasoning as the clock or the faces —a page that grows so much that
-- it is no longer a row of anything— and, above all, that **a list of networks is something looked at standing up and not a setting** (docs/45).

local view = ui.caps()

-- **The sizes of the house, in pixels of line** (docs/45): the step of the face is asked once and every size is a number of
-- steps, which means the page looks the same with the face of the disk and with the table of the flash.
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end

  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end

  return scale
end

local kSmall = scale_for(30)
local kBody = scale_for(40)
-- **A list is not read as a paragraph** (1.0.4): a row of names is the size the house gives a list —`scale_for(33)`, the
-- same one the About and the App info use— and not the body of reading. With the body, a network name of thirty-two characters did not fit
-- and the row was so tall that the list showed four names where ten fit (the owner: *«the text is too big for the size of
-- the cells»*, docs/30, docs/45).
local kList = scale_for(33)

local function line(scale)
  return scale * ui.line_height(1)
end

local kMargin = 20
local kRow = line(kBody) + 20       -- the height of a row of this paper project, which is a button's
local kButton = line(kBody) + 20
local kListRow = line(kList) + 14   -- and the height of a **row of the list**, which is the paper project's for a name
local kGap = 12

-- ------------------------------------------------------------------ what the page has

local saved = {}      -- `net.known()`: {ssid, pass, last}
local found = {}      -- the last scan: {ssid, rssi}
local mode = 'saved'  -- 'saved' or 'found': which of the two lists is on the glass
local hint = ''       -- the line under the lock, which is what just happened
local hint_label = nil -- **the line where it is said, always on the page** (0.200.59), so that a scan of twenty seconds can say it
local screen = nil    -- the control of the page that is up
local card = nil      -- the question of an erase, when there is one
local pending = nil   -- what a card's answer asked for, done in the next turn (docs/30)
local kb = nil        -- the band of the system, asked once

-- **What is being written to join a network** (the join screen): the name and the key are in the RAM of this run and
-- **not** in the session block: the shape of a page is one thing and the key of a network is a secret that does not go to the
-- card (docs/30, docs/70).
local joining = nil
local joining_where = 'new'
local type_ssid = ''
local type_pass = ''
local type_focus = 'ssid'

-- ============================================================== the shape of the view (`state`, docs/30)

-- **THE ROW I WAS LOOKING AT, THE PAGE OF THE LIST AND WHICH LIST WAS ON THE GLASS COME BACK AS THE PERSON LEFT THEM** (the rule of the
-- `state` session of docs/30 and docs/45 §5 bis): the row with the ring (`focus`, **by the name of the network** and not by the row number, which
-- moves when a network enters or leaves the list), the page of the list (`page`, which the control clamps to the ones there are today) and
-- which of the two lists was on the glass (`mode`). The networks are not there: they are of the board, and a
-- page that remembered them would have a second truth (docs/30). **The key that is being written is not there either**: a secret does
-- not go into a block the kernel writes to the card (docs/30, docs/70).
local kStateBytes = 1024
local kLayout = 'v2'
local state_block = nil

local function the_state()
  -- **A block the system has taken cannot be used** (0.192.55): it is the first thing the allocator gives back when
  -- the memory is short, and every call on one that is gone raises `the session memory was given back`, which ends the app.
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
  for _, key in ipairs({ 'focus', 'mode', 'page' }) do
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
  -- The block is a kilobyte and what is written is shorter: what comes after is the zero the kernel filled it with.
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now = {}
  local first = true
  for one in body:gmatch('[^\n]+') do
    if first then
      first = false
      if one ~= kLayout then return nil end
    else
      local key, value = one:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end
  return now
end

local shape = { focus = nil, mode = 'saved', page = 1 }

-- ------------------------------------------------------------------------ the doors

local build_list    -- the page of the two lists
local open_network  -- one network, where it is joined or forgotten
local leave_network -- the page of a network, given back
local scan_the_air  -- the air, when a person asks for it
local join_now      -- the promise of a network, which is awaited in the loop

local function the_keyboard()
  if kb == nil then
    local ok, band = pcall(ui.keyboard)
    if ok then kb = band end
  end
  return kb
end

-- **What has happened, said on the page and in the log**: a page that only says it on the console says it to nobody, and a line of
-- the log is what a person reading a bug report has (docs/30, docs/75).
-- **And what is said reaches the glass before the wait** (0.200.59): the line used to be built only by `build_list`, so a `say` just
-- before a scan of twenty seconds —or a join of twenty— was a message nobody saw while the page stood still. The label is on every
-- page and this writes into it, and the caller's `ui.present()` is what paints it (docs/30, docs/90).
local function say(text)
  hint = text or ''
  if hint_label ~= nil then hint_label.text = hint end
  if hint ~= '' then console.print('wifi: ' .. hint) end
end

local function give_back()
  if card ~= nil then
    card:release()
    card = nil
  end
  if screen ~= nil then
    screen:release()
    screen = nil
  end
  -- **A label that has been released is not touched** (0.200.59): the page that held it is gone, which means the line is asked again from
  -- `build_list` and until then a `say` only goes to the log (docs/30, docs/90).
  hint_label = nil
end

local function close_card()
  if card ~= nil then
    card:release()
    card = nil
  end
  if screen ~= nil then ui.focus(screen) end
end

-- **A key is not seen until the person wants to see it**: `net.known()` carries it —it is what the `wifi` command already shows— and
-- the page covers it, which is what makes a page shown to somebody else not show the keys of the house (docs/30, docs/50).
local function a_key(pass)
  if pass == nil or pass == '' then return 'open: no key' end
  return string.format('a key of %d letters', #pass)
end

local function refresh_saved()
  saved = {}
  local ok, list = pcall(net.known)
  if ok and type(list) == 'table' then
    for i = 1, #list do
      local one = list[i]
      if one ~= nil and one.ssid ~= nil then
        saved[#saved + 1] = { ssid = one.ssid, pass = one.pass or '', last = one.last == true }
      end
    end
  end
end

-- --------------------------------------------------------------------- the two screens

local function make_label(width, text, scale, align, valign)
  local label = ui.label(width, line(scale) + 6)
  if label == nil then return nil end

  label.text = text or ''
  label.scale = scale
  label.align = align or 'left'
  label.valign = valign or 'middle'
  label.color = 0
  label.background = 15
  return label
end

-- **A button of the house**: paper, no edge, the word of the button and the finger or the ring that presses it (docs/30, docs/45).
--
-- **The word is painted by the button and not by a child label** (0.200.59): a `ui.button` is in charge of its word —`title`— and it draws it
-- itself with the ink that corresponds to each state, paper over ink when it has the ring or the finger. With a label inside,
-- the button that repaints itself (the ring that arrives, the finger that presses it) covers the pixels of the child and, if the child is not drawn
-- again in that same pass, what stays on the glass is **a bar of ink with no word at all** (seen in the emulator pressing
-- `Scan`: 32 000 dark pixels and not one light). It is the path the control itself has since 0.97.0 (docs/30, docs/92).
local function a_button(parent, width, height, text, on_click, mark)
  local button = ui.button(width, height)
  if button == nil then return nil end

  button.background = 15
  button.border = 0
  button.scale = kBody
  button.title = text or ''
  button.on_click = on_click
  if mark ~= nil then button.icon = mark end

  parent:add(button)
  return button
end

-- **The question of an erase is a card of the system** (docs/30): `ui.dialog` with its title, its text and the two
-- buttons, and the real work is done in the next turn (`pending`), because a control cannot be released inside its own
-- resposta (docs/90).
local function forget(ssid)
  local question = ui.dialog(math.min(view.width - 2 * kMargin, 460), 260)
  if question == nil then
    console.print('wifi: no card for the question (' .. ssid .. ')')
    return
  end
  question.title = 'Forget this network?'
  question.text = ssid
  question.accept = 'Forget'
  question.cancel = 'Keep'
  question.on_accept = function()
    pending = function()
      close_card()
      local gone, why = pcall(net.forget, ssid)
      if gone then
        say('Forgot ' .. ssid)
        refresh_saved()
      else
        say('Could not forget ' .. ssid .. ': ' .. tostring(type(why) == 'table' and why.message or why))
      end
      build_list()
    end
  end
  question.on_cancel = function()
    pending = function() close_card() end
  end
  question:place(kMargin, kMargin)
  card = question
  ui.focus(question)
  ui.present()
end

-- **A row of the list is a control of the app and not a drawing of data** (docs/30 § «`ui.list` with entries»): the row paints its
-- paper, its separator and the ring, the finger presses it where it is and the list turns the pages with the foot of the system (the owner: *«scan
-- wifi with buttons? MAKE A UI LIST»*). **And not a list of data** (`items`): a row of data does not take the touch —the dispatch of
-- the activation has no branch for it—, and that is what made the first version of this page a lock of buttons
-- with the face of a list (docs/30, docs/90).
local function add_network(the_list, one, where)
  local width = view.width - 2 * kMargin
  -- **The width of the note is the one of the longest text that goes there** (seen in the emulator: `-50 d…`): «-50 dBm» in the list of the air and
  -- «last» in the one of the board, which means the right column has to fit it whole (docs/30, docs/85). **Eighty is what
  -- is asked at the size of the list** (1.0.4): one hundred and forty was the width of when the name went with the body, and it ate a piece of
  -- name for a word of four letters (docs/30).
  local note_w = 80

  local row = ui.list_entry(width, kListRow)
  if row == nil then return nil end

  local name = make_label(width - note_w - 24, one.ssid, kList, 'left', 'middle')
  if name ~= nil then
    name:place(12, 2)
    row:add(name)
  end

  -- **The two notes of the right**: the strength of the signal in the list of the air and the mark of the one that worked in the one of the board.
  local note_text = ''
  if where == 'found' then
    note_text = string.format('%d dBm', one.rssi or 0)
  elseif one.last then
    note_text = 'last'
  end
  local note = make_label(note_w, note_text, kSmall, 'right', 'middle')
  if note ~= nil then
    note:place(width - note_w - 12, 2)
    row:add(note)
  end

  row.on_click = function() open_network(one, where) end
  -- **The ring says which network the person is looking at and the block keeps its name** (docs/30): a name and not a number, because a network that
  -- enters or leaves the list moves every row below.
  row.on_focus = function(self, on)
    if not on then return end
    shape.focus = one.ssid
    save_state(shape)
  end

  the_list:add(row)
  return row
end

-- **The page of the switch and the two lists.** The lock is the first control of the page because it is what the page is
-- about: a list of networks that cannot be joined because the radio is off is a list a person reads as broken (docs/30).
build_list = function()
  give_back()

  ui.clear(15)

  local page = ui.panel(view.width, view.height, 'vertical')
  if page == nil then
    console.print('wifi: there is no room for the page')
    return
  end
  page.padding = kMargin
  page.gap = kGap
  page:place(0, 0)

  -- ---- the lock: the same one as the key of the bar's drop-down
  local lock = ui.checkbox(view.width - 2 * kMargin, kRow)
  if lock ~= nil then
    local ok, on = pcall(cfg.wifi)
    lock.checked = ok and on == true
    local words = make_label(view.width - 2 * kMargin - 120, lock.checked and 'Wi-Fi on' or 'Wi-Fi off', kBody, 'left', 'middle')
    if words ~= nil then
      words:place(104, 2)
      lock:add(words)
    end
    lock.on_change = function(self, checked)
      local asked, kept = pcall(cfg.wifi, checked)
      -- **What stays and not what has been asked**: a radio that does not come up undoes the switch, and the page says the same
      -- thing the key of the bar says (docs/30, docs/50).
      local now = (asked and kept == true)
      self.checked = now
      if words ~= nil then words.text = now and 'Wi-Fi on' or 'Wi-Fi off' end
      -- **A line of the page and not a phrase of the log** (0.200.59): the message of a `say` is read on the glass, so it fits
      -- the width of the page —`ui.label` shortens a long text with `...` and a sentence that ends in `f...` says less than a short
      -- one—; what is lost of detail is already said by the log (docs/30, docs/90).
      say(now and 'The radio may work' or 'The radio is off again')
      ui.present()
    end
    page:add(lock)
  end

  -- **The line of what has happened is always there, even if it says nothing** (0.200.59): with the box reserved, a message does not move
  -- the whole page down —which is a pass of ink for one line— and, above all, there is where to write before waiting for the radio
  -- (docs/30, docs/90).
  do
    local words = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
    if words ~= nil then
      page:add(words)
      hint_label = words
    end
  end

  -- ---- which of the two lists
  local title = (mode == 'found') and string.format('%d network(s) around', #found)
                              or string.format('%d saved network(s)', #saved)
  local heading = make_label(view.width - 2 * kMargin, title, kBody, 'left', 'top')
  if heading ~= nil then page:add(heading) end

  -- ---- what the page does
  --
  -- **The two buttons are buttons and the rows are rows** (0.200.58): the list below is a `ui.list` of entries and what is pressed
  -- here is what does something to the whole list —scan, add, go back to the one of the board— (docs/30, docs/90).
  local primary = nil
  -- **The ring the page wants** (docs/30): the row with the ring, or the button the page offers when there is no row. It is
  -- put on the glass **after the page is composed**, because a row that has no box yet is not a stop of the dial.
  local ring = nil
  if mode == 'saved' then
    primary = a_button(page, view.width - 2 * kMargin, kButton, 'Scan', function() pending = scan_the_air end)
    a_button(page, view.width - 2 * kMargin, kButton, 'Add a network', function()
      open_network({ ssid = '', pass = '' }, 'new')
    end)
  else
    a_button(page, view.width - 2 * kMargin, kButton, 'Saved networks', function()
      mode = 'saved'
      shape.mode = 'saved'
      -- **The page of the other list does not fly**: two lists are two sets of rows, and the page of the ones around is not a page of
      -- the saved ones (docs/30).
      shape.page = 1
      save_state(shape)
      build_list()
    end)
    primary = a_button(page, view.width - 2 * kMargin, kButton, 'Scan again', function() pending = scan_the_air end)
  end

  -- ---- the list: one row per network, and the pages are the list's own
  local around = (mode == 'found') and found or saved
  local the_list = nil
  if #around == 0 then
    -- **An empty list says it with a word and not with a list of no rows** (docs/30).
    local words = make_label(view.width - 2 * kMargin, (mode == 'found') and 'Nothing around' or 'No network saved',
                             kBody, 'left', 'top')
    if words ~= nil then page:add(words) end
    ring = primary
  else
    the_list = ui.list(view.width - 2 * kMargin, kListRow)
    if the_list == nil then
      console.print('wifi: there is no room for the list of networks')
    else
      -- **What is left over of the page is the list's** (docs/30): `weight` gives it the room the lock, the title and the
      -- buttons leave, and the foot of the system keeps its band under the last row.
      the_list.weight = 1
      the_list.row_height = kListRow
      page:add(the_list)

      local rows = {}
      for i = 1, #around do
        rows[i] = add_network(the_list, around[i], mode)
      end

      -- **The page is the control's and the block keeps it** (0.179.4, docs/30): a page that is not there any more —a forgotten network
      -- is one row less— the list clamps it on its own, and what has stayed is what is written to the block.
      if shape.page > 1 then the_list.page = shape.page end
      local wanted = nil
      for i = 1, #around do
        if shape.focus ~= nil and around[i].ssid == shape.focus then wanted = rows[i] end
      end
      ring = wanted or rows[1]
      shape.page = the_list.page
      save_state(shape)
      -- **Turning the page is a change of shape** (docs/30): the list says so and this file does not read a gesture to know it.
      the_list.on_page = function(self, now_page)
        shape.page = now_page
        save_state(shape)
      end
    end
  end

  -- **The ring is the house's** (docs/30, and the About does the same): the row with the ring or the button the page offers when
  -- there is no row, asked before the `present` as in every other page —the dial moves it from there on and the first
  -- turn of page puts it on the top row, which is what a list with entries does.
  if ring ~= nil then ui.focus(ring) end

  screen = page
  ui.present()

  -- **The room is the one the panel has given and not the one asked for** (docs/85): the line is said with the page already placed
  -- —before the `present` the box of the list is still zero— and it is what a test reads to know that the page was made
  -- whole and where the finger has to fall.
  if the_list ~= nil then
    local box = the_list:caps()
    console.print(string.format('wifi: list %d,%d %dx%d, row %d, %d row(s)', box.x, box.y, box.width, box.height,
                                kListRow, #around))
  end
end

-- **The page of a network** (0.200.56): its name, its key, and the two buttons that do something there. **It is a view of its own**
-- over the list (`app.view_push`), like the detail of the About: a card over a page is a card the page under it can paint over,
-- and the keyboard band changes the size of the view while the question is up (docs/30, docs/90).
-- **`ask_the_band`** (1.0.4): building this page is one thing and asking the system for the band of the keyboard is another, and the
-- new size of the glass makes the page again **without** asking for the band —asking for it would make the system say that the glass has changed,
-- which is another page and another band, and that is the loop of rebuilds with the glass blank of 0.200.56 (docs/30).
open_network = function(one, where, ask_the_band)
  give_back()

  -- **Going in is pushing a view** (docs/30): the pinch from big to small gives the list back and the app hears `on_back`;
  -- a page that the system does not know is on top is a pinch that closes the app. **And a page that is made again —the turn,
  -- the return of the keyboard— pushes none**: it is looked at whether we were already there before touching the counter of the window.
  local entering = (joining == nil)
  joining, joining_where = one, where
  type_ssid = one.ssid or ''
  type_pass = one.pass or ''
  type_focus = (type_ssid == '') and 'ssid' or 'pass'

  ui.clear(15)

  local page = ui.panel(view.width, view.height, 'vertical')
  if page == nil then
    console.print('wifi: there is no room for the page')
    return
  end
  page.padding = kMargin
  page.gap = kGap
  page:place(0, 0)

  local title = (where == 'saved') and 'This network' or 'Join a network'
  local heading = make_label(view.width - 2 * kMargin, title, kBody, 'left', 'top')
  if heading ~= nil then page:add(heading) end

  local name_caption = make_label(view.width - 2 * kMargin, 'Name', kSmall, 'left', 'top')
  if name_caption ~= nil then page:add(name_caption) end
  local name_box = ui.textbox(view.width - 2 * kMargin, kRow)
  if name_box ~= nil then
    name_box.text = type_ssid
    name_box.readonly = (where == 'saved' or where == 'found')
    name_box.on_change = function(self)
      type_ssid = self.text or ''
    end
    page:add(name_box)
  end

  local pass_caption = make_label(view.width - 2 * kMargin, 'Key', kSmall, 'left', 'top')
  if pass_caption ~= nil then page:add(pass_caption) end
  local pass_box = ui.textbox(view.width - 2 * kMargin, kRow)
  if pass_box ~= nil then
    pass_box.text = type_pass
    pass_box.mask = true
    pass_box.on_change = function(self)
      type_pass = self.text or ''
    end
    page:add(pass_box)
  end

  -- **What the saved network already has is said, and not hidden**: a person who wrote a key wrong wants to see it; the box is a mask
  -- and the line under it says how many characters there are (docs/30).
  if where == 'saved' then
    local known = make_label(view.width - 2 * kMargin, a_key(type_pass), kSmall, 'left', 'top')
    if known ~= nil then page:add(known) end
  end

  local spring = ui.panel(10, 10, 'vertical')
  if spring ~= nil then
    spring.weight = 1
    page:add(spring)
  end

  -- **The two buttons are two controls and not a panel**: the same reason as the page of the list —a panel after a weighted
  -- child is left at the origin— and, moreover, here what has the weight is the spring that pushes the foot down, which is what
  -- the About does with its `Back` (docs/30, docs/90).
  do
    -- **And joining is also done in the turn of the loop**: a promise awaited inside the click is `E_NOTASK`, and what the button leaves is
    -- the work (docs/30, docs/90).
    a_button(page, view.width - 2 * kMargin, kButton, (where == 'saved') and 'Join' or 'Save and join', function()
      local ssid, key = type_ssid, type_pass
      pending = function() join_now(ssid, key, where) end
    end)
    if where == 'saved' then
      -- **And a network is taken out from its page and not with a trash in the row** (0.200.56): a trash inside a row is one
      -- finger away from the row it was meant for, and a key that goes is a key somebody has to type again. The question is the
      -- same card the panel uses (docs/30).
      a_button(page, view.width - 2 * kMargin, kButton, 'Forget this network', function()
        local ssid = type_ssid
        pending = function()
          leave_network()
          mode = 'saved'
          shape.mode = 'saved'
          shape.page = 1
          save_state(shape)
          build_list()
          forget(ssid)
        end
      end)
    end
    a_button(page, view.width - 2 * kMargin, kButton, 'Back', function()
      leave_network()
      build_list()
    end)
  end

  screen = page
  ui.present()

  -- **The box that is written first has the ring and the keyboard**: a person who opens this page wants to type, and the system's band
  -- goes up when a box that takes keys has the focus (docs/30).
  local first = (type_focus == 'ssid') and name_box or pass_box
  if first ~= nil then
    ui.focus(first)
    local band = the_keyboard()
    if band ~= nil then
      -- **The box is new and the band has to know who it writes to**; if the band is already up it stays as it is, and if this page
      -- is made again because the glass has changed size it is not asked again (1.0.4, docs/30).
      band.target = first
      if ask_the_band ~= false then band:show('alpha') end
    end
  end

  if entering then app.view_push() end

  -- **Which network and from which list is on the glass, and how many pages the app has over the first one** (docs/30, docs/85): the page
  -- has no other line to say it, and it is what a test reads to know that the finger opened the row it had to open and that the
  -- page of a network is a view the pinch can bring back.
  console.print(string.format('wifi: page of %s, %s, %d view(s)',
                              (type_ssid == '') and '(a new one)' or type_ssid, where, app.view()))
end

-- **Leaving the page of a network is a single thing** (docs/30): lowering the view that had been pushed, hiding the band of the keyboard that
-- the page had asked for and stopping saying that there is a network open. What is put on the glass after is said by whoever calls it.
leave_network = function()
  give_back()
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  joining = nil
  app.view_pop()
end

-- **A pinch from big to small brings the list back** (docs/30): the system has already lowered the view, which means that this only puts the
-- page below back on the glass and stops saying that there is a network open.
function on_back(depth)
  give_back()
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  joining = nil
  console.print(string.format('wifi: back by the gesture, %d views left', depth or 0))
  build_list()
end

-- **The air, when the person asks for it**: the scan goes through the queue like every job of the radio, and what comes back is a
-- number —how many access points there are to read— and not a list (docs/30).
scan_the_air = function()
  say('Looking around...')
  ui.present()
  found = {}
  local asked, answer = pcall(function() return net.scan(20000):await() end)
  local count = (asked and type(answer) == 'number') and answer or 0
  if not asked then
    local code = (type(answer) == 'table') and answer.code or nil
    -- **The key of the panel and not an error** (1.0.19, the owner: *«if they make any request the system lets them or not according to the state of the
    -- killswitch»*): with the Wi-Fi key off the radio does not work for anybody, and what the page has to say is which key has to be
    -- obrir (docs/30, docs/50).
    if code == 'E_NORADIO' then
      say('The Wi-Fi key of the panel is off: turn it on above and look again.')
    else
      say(string.format('No scan: %s', (code == 'E_BUSY') and 'the radio is doing something else' or tostring(code or answer)))
    end
  else
    for i = 1, count do
      local ok, one = pcall(net.scan_record, i)
      if ok and one ~= nil and one.ssid ~= nil and one.ssid ~= '' then
        found[#found + 1] = { ssid = one.ssid, rssi = one.rssi }
      end
    end
    -- **The number is said by the title of the list and not by the line below**, or the page would say the same twice (seen in the emulator).
    hint = ''
    console.print(string.format('wifi: %d networks around', #found))
  end
  mode = 'found'
  shape.mode = 'found'
  -- **The air is another list and it begins with the first page** (docs/30): what has been scanned has nothing to do with the page
  -- the list of the board was on.
  shape.page = 1
  save_state(shape)
  build_list()
end

-- **Joining a network is a promise awaited in the turn of the loop** (docs/30): `net.add` keeps the network and joins it in a single
-- promise and one that is already in the list is only joined, which is what `net.connect` does. The deadline is the one of the house —twenty seconds—
-- and what cannot happen is that the app stays without an answer without saying so (docs/30, docs/50).
join_now = function(ssid, key, where)
  if ssid == nil or ssid == '' then
    say('A network needs a name')
    ui.present()
    return
  end
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  -- **A key that has been written is the one that counts, and it has to be kept** (0.200.59): `net.connect` associates with the key you give it and **does not
  -- touch the list**, which means a key corrected on this page worked and the next turn began again with the
  -- bad one —what the person had just seen was a network that went and came back—. `net.add` keeps the pair and begins the turn
  -- for that one, which is exactly «join this one»; and when the key is the one that is already there, `net.connect` saves the write to
  -- the store (docs/30, docs/50).
  local stored = (joining ~= nil) and (joining.pass or '') or ''
  local door = net.add
  if where == 'saved' and key == stored then door = net.connect end
  say('Joining ' .. ssid .. '...')
  ui.present()
  local asked, answer = pcall(function() return door(ssid, key, 20000):await() end)
  if asked and answer == true then
    say('Joined ' .. ssid)
    refresh_saved()
  else
    local code = (type(answer) == 'table') and answer.code or nil
    local why = 'the network did not take it'
    if code == 'E_TIMEOUT' then why = 'no answer in twenty seconds'
    elseif code == 'E_NORADIO' then why = 'the Wi-Fi key of the panel is off'
    elseif code == 'E_NONET' then why = 'the network refused the key'
    elseif code == 'E_BUSY' then why = 'the radio is doing something else'
    elseif code == 'E_UNSUPPORTED' then why = 'this board has no radio'
    elseif not asked and type(answer) == 'string' then why = answer end
    say('No ' .. ssid .. ': ' .. why)
  end
  leave_network()
  mode = 'saved'
  shape.mode = 'saved'
  save_state(shape)
  build_list()
end

-- **A view that changes size is made again**: the keyboard's band takes the bottom of the glass and the system says so
-- with `on_resize`; the page that is there is the one that is built again with the new size (docs/30).
local resizing = false  -- the page is being built again right now: a second size in the same breath is the same page

function on_resize(width, height)
  if width == nil or height == nil then return end
  view = { width = width, height = height }
  -- **A size inside another size is the same page** (1.0.4): `band:show` is called while the page is being made and the system
  -- answers right here, which means this path meets itself inside. What is done is the page **once** with the
  -- right size —which is already in `view`— and not a page inside a page (docs/30, docs/90).
  if resizing then return end
  resizing = true
  -- **A new size is a page that is made again** (1.0.4, the owner: *«It does not refresh well either if I close the keyboard»*): `kb:show` takes
  -- the bottom half of the glass and gives it back when it goes, and the system says so here. Resizing the control and that is all left
  -- the half the band covered **as it was** —white, or with the shadow of the boxes of the key—, because what has not changed is not
  -- painted again; what this does is the page with the room it has now (docs/30, docs/90).
  --
  -- **And the band is not asked for here**: that is what made the loop of 0.200.56, and the third argument is exactly that. What
  -- is said again is who it writes to, because the text boxes are new controls.
  console.print(string.format('wifi: the glass is %dx%d, the page built again', width, height))
  if joining ~= nil then
    open_network({ ssid = type_ssid, pass = type_pass }, joining_where, false)
  else
    build_list()
  end
  resizing = false
end

-- **A question that has been answered is done in the next turn**: releasing the card and building the page inside the callback of a
-- control of that page is a control freeing itself, which is what this system does not let happen (docs/30, docs/90).
function settle()
  if pending == nil then return end
  local work = pending
  pending = nil
  work()
end

-- ------------------------------------------------------------------------ the start

refresh_saved()

-- **The shape the person left, read before placing anything** (docs/30): the page, the row with the ring and which of
-- the two lists. A number that is not a number and a name that is not in the list are dropped here.
local was = load_state()
if was ~= nil then
  if was.focus ~= nil and was.focus ~= '' then shape.focus = was.focus end
  if was.mode == 'found' or was.mode == 'saved' then shape.mode = was.mode end
  -- **The page is judged before it is used** (docs/30): a number that is not a number is the first page, and one that is not
  -- there any more the list itself clamps when the rows are in.
  local page_number = tonumber(was.page)
  if page_number ~= nil and page_number >= 1 and page_number <= 512 then shape.page = math.floor(page_number) end
end
mode = shape.mode

console.print(string.format('wifi: %d saved, the switch is %s, radio %s',
                            #saved, (cfg.wifi() and 'on' or 'off'), net.status()))

build_list()

function on_pause() save_state(shape) end
function on_save() save_state(shape) end
function on_close() save_state(shape) end

-- The loop keeps the kernel turning and offers the page again: a present with nothing new draws nothing (docs/30, docs/90).
while true do
  settle()
  ui.present()
  sys.delay(50):await()
end
