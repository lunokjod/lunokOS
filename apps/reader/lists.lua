-- lists: **the lists of the reader** (1.1.48, docs/46 C14, C15, C18 and C21) —the index of the book, the pages of the chapter, the
-- words of the foot and the settings of the book— and the function that paints all four, because they are the same screen with
-- different rows.
--
-- **This file is a part of the app and not another app**: the reader gives it the rows and a door for what a row does, and what it
-- returns is a list on the glass with the dial and the finger on it (docs/30, docs/90).
--
-- **Why it is a file of its own**: `reader.lua` reached the ceiling of 98 304 B of an app file (docs/30, docs/46 D6), and what
-- has been split is what can be said in one sentence: the screens of a list. The reader only asks it for four things (docs/46, D6).
--
-- **A hook does not do the work** (docs/30, docs/90): the hook of a row runs with the app's coroutine parked and with the list in
-- the system's hands, so a row only says what has been picked and what has to be done is done in the app's turn (`M.wanted`).

local M = {}

-- **A row is touched and therefore is 9 mm** (docs/93): the row of a list of this system was 56 px —six millimetres, so a finger
-- hit it by luck— and the text of the row was in scale 3 (21 px, 2.3 mm), which is below what this design sheet lets
-- be read. 84 px of row and scale 4 for the text: 9 mm of finger and 3 mm of letter (docs/93).
local kRow = 84
local kHead = 104        -- the head (12 + 84 + 8): the back key of nine millimetres and the air under it
local kText = 4
local kKey = 84          -- 9 mm: the key of a page of this system (docs/93)

local ctx = nil        -- what the reader lets it use
local head = nil       -- the title of the list, when there is one
local list = nil       -- the list that is on the glass
local asked = nil      -- what a row has asked, done in the turn
local built_at = 0     -- when the page that is on the glass was made, in ms
-- **What the page of the settings has, and up here and not in the section below** (1.1.50, the owner: *«continuen sortint els desplegables»*):
-- `M.release` is defined a few lines below and a `local` declared **after** it is a global to it —Lua's rule— so the
-- page of the settings was assigned to a local of the section below and `release` read a global that was always `nil`: it
-- released nothing ever and the fields and the buttons came out again at every pass of the drawer over the book (seen in the emulator).
local layout_fields = nil   -- the three fields of the page of the settings
local layout_buttons = nil  -- and the two buttons of the same page

-- **The finger that opened the page is not a finger that touches it** (1.1.50, the owner: *«back and touching the page, the drop-downs keep
-- coming out... they should not exist»*): the page is built inside the hook of the tap that chose it —the entry of the menu— and
-- the finger is still on the glass, so the system hands its **lift** to the first control of the new page, which is
-- the back key: the page closed itself and the fields and the buttons stayed alive over the book. `kSettle` is the
-- same silence the reader already keeps with the gestures (`swallow_tap`), but for the controls (docs/30, docs/90).
--
-- **And the silence is only for the back key** (11/12, found by the suite): the same silence was worth for the rows and for the
-- fields, and a key of the dial pressed just after opening the page —the path of the keys, which has no finger in the air— fell inside
-- the window and did nothing: `test_the_reader_turns_its_page_with_a_finger_and_with_the_keys` opened the list and did not move. What
-- has to be silent is the lift of a finger, and that is drained from the queue of gestures (`drain_the_gestures`), which does not touch the keys (the reader already has its `swallow_the_tap` for its own gestures).
local kSettle = 1200

local function fresh()
  return sys.time_ms() < built_at + kSettle
end

-- **The lift of the finger that opened the page is thrown away** (11/12): the queue of gestures is the finger's, and what there is
-- when a page opens is the tap that asked for it. It is drained once, when building it, and the dial is free from the first turn (docs/30, docs/90).
local function drain_the_gestures()
  if touch == nil or touch.gesture == nil then return end
  for _ = 1, 8 do
    if touch.gesture() == nil then break end
  end
end

-- **What the reader has to give**: the view, its doors and what the list needs to know about the book. A table and not a
-- global because the module can be tested alone (docs/46, D6).
function M.connect(what)
  ctx = what
  return M
end

-- **Whether a list is on the glass**: the keys and the gestures are the list's while it is, so the reader asks it and does not
-- guess it with a copy of its state (docs/30).
-- **A page of this module is on the glass** (1.1.50): the four lists and the page of the layout, so the reader does not turn the
-- sheet when the back arrow is there. Before, only the list counted and the foot of the book was painted **over** the page of the
-- settings (seen in the emulator: a separator line and the page number under the buttons).
function M.up() return list ~= nil or layout_fields ~= nil end

function M.release()
  if list ~= nil then list:release() end
  list = nil
  -- **The controls of the page are all let go, and the tables are declared above** (1.1.50): the locals of this module live
  -- here, above, because `release` has to see them; when they were at the end of the file, `release` read a global `nil` and
  -- released nothing (docs/30).
  if layout_fields ~= nil then
    for i = 1, #layout_fields do layout_fields[i]:release() end
  end
  layout_fields = nil
  if layout_buttons ~= nil then
    for i = 1, #layout_buttons do layout_buttons[i]:release() end
  end
  layout_buttons = nil
  if the_picker ~= nil then the_picker:release() end
  the_picker = nil
  chosen = nil
  if head ~= nil then head:release() end
  head = nil
  asked = nil
end

-- **What a row has asked, done in the turn**: true when there was something to do, so the reader calls it every turn
-- (docs/30, docs/90).
function M.do_the_pick()
  local want = asked
  if want == nil then return false end
  asked = nil
  if type(want) == 'function' then
    want()
    return true
  end
  return false
end

-- **The head of every page of this module: the back arrow and the title** (1.1.50, docs/93, the owner: *«why is there no standard
-- back button?»*): the `back` mark of the system inside a key of nine millimetres at the top left —the same shape the agenda's day and
-- Handwrite have—, and the title next to it. The screens of this module had no way back but a long press, which is something a
-- person does not guess; now the key this system uses for that is there (docs/30, docs/45).
local function open_a_head(what)
  local head = ui.panel(ctx.view().w - 32, kKey, 'horizontal')
  if head == nil then return nil end
  head.gap = 12
  -- **The key does not touch the edge of the glass nor the bar of the system** (docs/93 §5): the head was at `(0, 8)` —the key stuck
  -- to the left edge and eight pixels from the bar—, so a finger that pointed at the arrow and fell a little high entered the
  -- bar of the system and the page was made again under the controls. Sixteen pixels of margin and twelve of air, like the head of
  -- the Agenda (docs/30, docs/46 C21).
  head:place(16, 12)

  local back = ui.button(kKey, kKey)
  if back ~= nil then
    back.icon = 'back'
    -- **The hook only says what has been asked** (docs/30, docs/90): back is closing the list, and that is done in the turn. **And
    -- the finger that had just opened the page does not count**: its lift arrives here and closed the page that was just opening.
    back.on_click = function()
      if fresh() then return end
      asked = M.close
    end
    head:add(back)
  end

  local words = ui.label(ctx.view().w - 32 - kKey - 12, kKey)
  if words ~= nil then
    words.text = what
    words.scale = kText
    words.align = 'left'
    words.valign = 'middle'
    words.color = 0
    words.background = 15
    head:add(words)
  end
  return head
end

-- **A list on the glass** (docs/46, C14 and C15): the rows in a `ui.list` that pages itself, each row a control of its own —the
-- dial walks them and the centre opens one, and a finger opens the row it presses—. The row that is marked is the one the reader
-- is on and the list opens on its page. It is one function because the index of a book, the pages of a chapter, the words of the
-- foot and the settings of the book are the same screen with different rows.
function M.open(what, rows, marked, pick)
  ctx.release_the_page()
  M.release()
  ctx.leave_the_page()

  head = open_a_head(what)

  local height = ctx.view().h - kHead - 24
  list = ui.list(ctx.view().w - 40, height)
  if list == nil then
    ctx.build()
    return
  end

  list.row_height = kRow
  list.separator = true
  list.scale = kText
  list.background = 15
  list.text = 0
  list.dim = 8

  -- **The list opens on the page of the row that is marked**, which is the one a person wants to see.
  local per_page = height // kRow
  if per_page > 0 and marked > 0 then list.page = ((marked - 1) // per_page) + 1 end

  local wide = ctx.view().w - 40
  -- **And the finger that was opening the list does not open a row either** (1.1.50): the same lifted finger of the menu entry
  -- arrives at the row under it, and opening a chapter without wanting to is the worst this page can do (docs/30, docs/46 C14).
  local function row_pick(at) pick(at) end
  for i, one in ipairs(rows) do
    local entry = ui.list_entry(wide, kRow)
    if entry ~= nil then
      entry.background = 15
      entry.border = 0
      entry.separator = true
      entry.marked = (i == marked)
      local at = i

      -- **A row that is a switch is the `ui.checkbox` of the system** (docs/93, docs/30): the words of the foot are five switches
      -- and the page drew them as a `[x]` in front of a word, which is a switch drawn by hand and not the control this system has
      -- for that —the band of the clipart picture, which is seen at a glance and which the dial can also touch— (the owner: *«uses toggles
      -- manual ones when the UI has them? Move all the standard controls to UI controls.»*).
      if one.check ~= nil then
        local switch = ui.checkbox(wide - 24, kRow - 16)
        if switch ~= nil then
          -- **The band of the switch is drawn with the ink of the border** (docs/30): the picture of a checkbox is painted in
          -- `border` —the on state fills the capsule with it—, so `border = 0` is the black switch and `background = 15`
          -- the paper of the row. Painting it with `border = 15` is a white band over white paper (seen in the emulator).
          switch.checked = one.check
          switch.background = 15
          switch.border = 0
          local words = ui.label(wide - 100, kRow - 20)
          if words ~= nil then
            words.text = one.title
            words.scale = kText
            words.align = 'left'
            words.color = 0
            words.background = 15
            words:place(76, 2)
            switch:add(words)
          end
          switch.on_change = function(self) row_pick(at) end
          switch:place(12, 8)
          entry:add(switch)
          -- **And the whole row is also the switch** (docs/93, docs/30): the row of a list is what takes the finger —it was built
          -- with its own click— so a switch that only answered its own sixty pixels was a switch that answered nothing (seen in
          -- the emulator: the row was marked and the switch did not move). The width of a row is the target and the capsule is what
          -- says the state, which is what every row of settings of this system does.
          entry.on_click = function() row_pick(at) end
        end
      else
        local words = ui.label(wide - 24, kRow - 8)
        if words ~= nil then
          words.text = one.title
          words.scale = kText
          words.align = 'left'
          words.color = 0
          words.background = 15
          words:place(12, 5)
          entry:add(words)
        end
        entry.on_click = function() row_pick(at) end
      end

      list:add(entry)
    end
  end

  list:place(20, kHead)
  -- **The dial falls on the list and then on its rows** (docs/30): the ring is not put on a row here, because a swipe over the
  -- rows turns the page of the list on its own —the gesture goes to the control the finger began on— and a ring that starts on a
  -- row would move every walk of the keys one stop (found by the suite, 0.200.43).
  -- **The index is a box over the page of the book**: a pass that cleans without a flash is what putting a list of rows down on
  -- paper needs, and the system chooses it from what changed (0.179.5, docs/50).
  built_at = sys.time_ms()
  drain_the_gestures()
  ui.present()
end

-- **The index of the book** (docs/46, C14): the rows of the book's own index, with the chapter that is open marked, and the depth
-- of each entry as two letters of air —**the level is a space and not a box**, because the list is a row of words and a
-- margin that is counted from afar is what a person reads (docs/46).
function M.open_the_index()
  local toc = ctx.toc()
  if ctx.book() == nil then return end
  if #toc == 0 then
    -- **A book of one chapter has no index and none is invented** (docs/46, C14): the glass goes back to the book and a notice
    -- says why nothing happened.
    ctx.build()
    ctx.say('This book has no index', 'it has one chapter, so there is nothing to choose')
    return
  end

  local marked = 0
  for i = 1, #toc do
    if toc[i].chapter == ctx.chapter() then
      marked = i
      break
    end
  end

  local rows = {}
  for i = 1, #toc do
    local one = toc[i]
    local air = string.rep('  ', math.max(0, (one.depth or 1) - 1))
    rows[i] = { title = air .. one.title, chapter = one.chapter, at = i }
  end

  M.open('Contents', rows, marked, function(at) M.go_to_the_entry(at) end)
end

-- **A row of the index is a chapter, and perhaps a place inside the chapter** (1.1.48, docs/46 C14): `epub.anchor` is the byte of the
-- `id` the index names, so a section inside a chapter no longer leads to the beginning. A name the chapter does not carry —or a
-- chapter the book does not have— leaves the jump at the beginning, which is what it did until now (docs/46, C14 and C17).
function M.go_to_the_entry(at)
  local one = ctx.toc()[at]
  if one == nil then return end

  ctx.swallow_the_tap()
  M.release()

  local byte = 0
  if one.anchor ~= nil and one.anchor ~= '' then
    local where = ctx.anchor(one.chapter, one.anchor)
    if type(where) == 'number' and where > 0 then byte = where end
  end
  if ctx.open_chapter(one.chapter, byte) then return end

  ctx.shelf('the chapter "' .. one.title .. '" cannot be read')
end

-- **And the pages of the chapter, to go to one by number** (0.145.0, docs/46 C15): a row for each page the count of the chapter
-- knows, opened at the page on the glass. **The number is walked and not typed**: a field that takes a number brings the keyboard
-- band, which is 581 rows of this glass, and walking a list with the two keys is quicker and does not take the page away.
function M.open_the_pages()
  if ctx.book() == nil then return end
  if ctx.walked() < 2 then
    ctx.build()
    ctx.say('There is no page to choose', 'this chapter has one page, or its count has not landed')
    return
  end

  local rows = {}
  for k = 1, ctx.walked() do rows[k] = { title = 'Page ' .. k, at = k } end

  M.open('Pages', rows, ctx.here(), function(at) M.go_to_the_page(at) end)
end

-- **A row of the pages is a page** (0.145.0, docs/46 C15): the reader goes to the byte that page starts at, which is the table of
-- the count of the chapter (C5), and it takes the wash because a jump of ten pages is not a turn.
function M.go_to_the_page(at)
  local byte = ctx.pages()[at]
  if byte == nil then return end

  ctx.swallow_the_tap()
  M.release()
  ctx.go_to_the_byte(byte)
end

-- **And it goes back with a long press or a swipe**, the two fingers a menu also answers (docs/90): a tap is the list's, and
-- choosing a row is the other way out.
-- ---------------------------------------------------------------- the settings of the book

-- **The page of the settings is ONE control** (1.1.50, the owner: *«the drop-downs keep coming out... they should not exist»*): the paper
-- and everything over it —the head, the three fields and the two buttons— in one canvas, so closing it is **a single thing**
-- that cannot stay half done. With a table of loose controls, a closing that arrives while the page is being made leaves alive
-- everything that had not been saved yet, and the drawer paints it again over the book at every pass (seen in the emulator).
local the_picker = nil      -- the card of one of the three, when it is open
local chosen = nil          -- what the card has picked, done in the turn

-- **A page of settings with the controls of the system, and not a list of titles** (1.1.50, docs/93, the owner: *«and the Layout view ?
-- why are they not UI controls ??»*): the layout of a book were five rows of a list —`Margin 4`, so a title with a number and nothing
-- that looks like a control, and the tap opened a card without saying it—. Now it is what this system uses for a number: three
-- `ui.selector`, with the name on the left and the value with the arrow on the right, which open the card of the system (`ui.picker`), and two
-- `ui.button` of truth for where what has been picked is saved. The sizes are those of the norm: row and key of 84 px (9 mm), letter scale 4
-- (2.5 mm of cap height).
-- **A row of the dropdown is shorter than the one of a list of a page** (docs/93: 9 mm for a finger, but here the choices are a
-- number and the whole list has to fit under the field): 56 px and letter in scale 4, which is what the list of pages does.
local kPickRow = 56

-- **Where the field `i` is**: the list of the dropdown is put just under it.
local function field_y(i)
  return kHead + 4 + (i - 1) * (kRow + 8) + kRow
end

function M.open_the_layout()
  ctx.release_the_page()
  M.release()
  ctx.leave_the_page()

  local view = ctx.view()
  local wide = view.w - 32

  -- **The page is made like the one of the system settings and not in another way** (1.1.50, the owner: *«why DO YOU DO DIFFERENT THINGS WITH
  -- THE UI CONTROLS?»*): the paper is washed whole and the controls are placed on the page —the head, the three fields, the two
  -- buttons— **at the root, as `settings.lua` does**, and the card of a field is put there too, the last one, which is what makes it
  -- stay in front of everything. No canvas of its own: a parent that only has this page is a way of doing things no other
  -- app has (docs/30, docs/90).
  ui.clear(15)

  head = open_a_head('Layout')
  if head ~= nil then head:place(16, 12) end

  local rows = ctx.layout_rows()
  layout_fields = {}
  local top = kHead + 4
  for i = 1, #rows do
    local one = ui.selector(2, 2)
    if one == nil then break end
    one.label = rows[i].label
    one.items = rows[i].items
    one.index = rows[i].index
    one.empty = '-'
    one:resize(wide, kRow)
    one:place(16, top + (i - 1) * (kRow + 8))
    -- **The field only says which one has been opened**: opening the card here would be opening it inside the tap that asks for it (docs/30, docs/90).
    one.on_open = function() asked = function() M.pick_for(i) end end
    layout_fields[i] = one
  end

  local y = top + #layout_fields * (kRow + 8) + 8
  local where = { { title = 'For every book', every = true }, { title = 'This book only', every = false } }
  layout_buttons = {}
  for i = 1, #where do
    local one = ui.button(2, 2)
    if one == nil then break end
    one.title = where[i].title
    one:resize(wide, kKey)
    one:place(16, y + (i - 1) * (kKey + 8))
    local every = where[i].every
    one.on_click = function() asked = function() ctx.layout_save(every) end end
    layout_buttons[i] = one
  end

  built_at = sys.time_ms()
  drain_the_gestures()
  ui.present()
end

-- **The card of one of the three numbers**: the title of that number, the steps it can have and the one it has now, which is the card
-- the system already has for choosing a value (docs/30, docs/45).
function M.pick_for(i)
  local rows = ctx.layout_rows()
  if rows[i] == nil then return false end
  local field = layout_fields[i]
  if field == nil then return false end
  -- **The value is picked with the `ui.picker` of the system and not with a menu** (11/12): a menu of this system marks the row the dial
  -- is on and only while the ring is on the glass, so the card of a number did not say which number the book has and the
  -- next person read three values and chose blind. The `picker` is the control of «pick a value from a list»: it says the name of the
  -- field at the top, marks the one picked with a band of ink always and, if they do not fit, pages them with its two keys — and it is
  -- the same as what the system settings do for their hour (docs/30, docs/90).
  local view = ctx.view()
  local x, y = 16, field_y(i)
  local wide = view.w - 32
  -- **The box has to fit one row per choice and the band of the title**: `picker_grid` shares out in columns **only** when the
  -- choices do not fit upright, so the shape of the dropdown is decided by this height (docs/30, docs/90).
  local tall = #rows[i].items * (kPickRow + 8) + 96
  if tall > view.h - y - 10 then tall = view.h - y - 10 end
  if y + tall > view.h then y = view.h - tall end
  local menu = ui.picker(wide, tall)
  if menu == nil then return false end
  menu.title = rows[i].label
  menu.items = rows[i].items
  menu.index = rows[i].index
  menu.scale = kText
  menu:place(x, y)
  menu.on_pick = function(self, which) chosen = { at = i, which = which } end
  menu.on_cancel = function() chosen = { at = i, which = nil } end
  the_picker = menu
  field.choosing = true
  if ui.focus ~= nil then ui.focus(menu) end
  ui.present('gc16')
  return true
end

-- **What the card has picked, done in the turn**: the number goes to this book's file, the card goes and the page is put up again with
-- the value it has now, which is what makes a tap be seen (docs/46, C21).
function M.do_the_layout_choice()
  local what = chosen
  if what == nil then return false end
  chosen = nil
  if the_picker ~= nil then
    the_picker:release()
    the_picker = nil
  end
  if what.which ~= nil then ctx.layout_took(what.at, what.which) end
  -- **The page is made again always** (1.1.50): a card that was closed by a finger outside of it leaves the field it opened as it
  -- was, and the page that comes back is the one that says the value it has (docs/46, C21).
  M.open_the_layout()
  return true
end

function M.close()
  if list == nil and layout_fields == nil then return end
  M.release()
  ctx.build()
end

return M
