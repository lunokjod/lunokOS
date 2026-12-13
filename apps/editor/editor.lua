-- editor: a page you type into, with the menu bar of the system over it.
--   run editor [path]
--
-- **File** makes a new page, saves it where it is, saves it somewhere else and closes it —**there is no `Open`**: a file is
-- opened from `Files`, which is the page that has the list and the permission to walk the tree (1.1.67, the owner: *«No
-- application may have "Open", it is always done through "Files"»*)—; **View** turns the page read-only and turns the
-- wrapping of long lines on and off. The two entries of View wear a **box**, which is how this system draws a checkbox inside a menu:
-- filled when the setting is on, because the glass has ink and paper and no third tone for "on", and empty when it is
-- off —an entry with a `checked` is a switch and an entry without one is a command— (docs/30).
--
-- **The document is the app's copy**: the box of lines keeps the text it was given and hands the new one over on
-- every key, so opening a file is a field written here and a `present`, and the page is never asked what it holds
-- (docs/30, docs/90).
--
-- **The bar is in front of the page, and it is as tall as its row while nothing hangs from it and as tall as the
-- page while a menu does**: a finger on an entry has to land on the bar and not on the text under it, and how tall
-- a menu comes out is the system's arithmetic —the app does not guess it, it gives the bar the room to cover it—
-- (docs/30, docs/90).
--
-- **Where a file is written is the filesystem's to say**: an app writes its own ground (`/data/editor`) and the
-- path the prompt named (`run editor /sd/notes.txt`). A save the kernel refused says which path it refused and
-- that starting the editor with that path is what grants it (docs/70).
--
-- **The page a person left is the page that comes back** (1.1.66): every document the editor has —named, new, saved
-- or not— is copied into `/data/editor/buffer` while it is open, and that copy is what the next run opens, so an
-- alarm, a dead battery or a Close with unsaved changes does not take the text away. Without a buffer the page is
-- **clean and nameless** and the first Save asks where it goes; there is no sample file opened by default.

-- The row of the bar: what the app asks the control for plus the line under it, which is what a finger presses. The
-- system never makes a row smaller than forty-four and this one is a comfortable fifty-two (docs/30, docs/90).
local kBarHeight = 52
local kBarRow = 54
-- **The two lines under the page are a caption and not a title** (0.108.0): they were at the size of the glass —nine
-- hundred and twelve pixels of page with a footer of a hundred and eight— and the owner read what it does on the
-- board: *«the lua editor app has a text too big at the foot»*. At two steps the same words take a line of fourteen pixels
-- and the page keeps the room (docs/30, docs/92).
local kSmall = 2
local kStatusH = 28
local kNoteH = 24
-- **One `du` per key and a single clean wash every four** (0.179.35): every key used to ask the glass for a `gld16` —four
-- hundred and fifty milliseconds of a page painted for one letter, which is what a person writing felt as *«it all goes very
-- slow»*—. The quick pass is a hundred and twenty and keeps five sixteenths of what it finds, so four of them cost less
-- than one clean pass and the fifth key pays it: a letter costs a hundred and sixty on average and the page is washed
-- clean often enough that the ghost of the letters before is not read (docs/50, docs/92).
local kWashEvery = 4
-- **THE BUFFER, WHICH IS WHAT KEEPS A PAGE FROM BEING LOST** (1.1.66, the owner: *«The editor app loses the context between
-- runs and with the interruption of an alarm, the buffer goes back to the default file… the buffer has to be saved somewhere
-- if it was not saved»*): the text a person is writing —saved or not, named or not— is copied into the ground of the
-- app, and that copy is what the next run opens. An app that cannot lose a person's work saves it itself,
-- because the kernel's `state` is not able to carry a document (docs/30, docs/70).
local kBufferName = 'buffer'
-- **Every two seconds while there are changes**: a write is a temporary file and a rename, so it cannot be paid at every
-- key; what cannot wait is a power-off, and that is covered by `on_pause`, `on_save` and `on_close`, which the kernel calls
-- before leaving the page (docs/30, docs/50).
local kBufferMs = 2000
-- **And a new page is not the example one**: opening `notes.txt` always was opening somebody else's document on top of
-- what the person had left half done (1.1.66, the owner: *«Do not use a default file if you start for the first time in the session, use
-- a clean buffer»*). The example document is still in `/res` for whoever wants to open it (docs/30, docs/70).
-- **A file the person has to name** starts in the app's own ground, which is the one place it may write without the
-- prompt having named a path (docs/70).
local kNewPath = '/data/editor/note.txt'

local box, status, note, bar, kb
local card, card_title, card_field, card_ok, card_cancel
local resume, layout, accept_card, ask_path
local write_buffer

local view = ui.caps()

-- **The document**: the text, where it came from, and the two switches of View. `dirty` is the `*` of the status
-- line, `readonly` is the absence of the keyboard, and `wrap` is the field of the box (docs/30, docs/90).
local doc = {
  path = nil,
  text = '',
  cursor = 0,
  dirty = false,
  pending = false,
  readonly = false,
  wrap = true,
  note = '',
  -- **The counts of keys since the last clean wash** (0.179.35): `on_change` pays a `du` and every `kWashEvery` keys
  -- the `gld16` that takes the ghost away (docs/50, docs/92).
  keys = 0,
}
local asking = nil   -- 'open' or 'save as' while the card is up
local quits = false  -- Close of the File menu
local bar_tall = false

local function code_of(err)
  if type(err) == 'table' then return tostring(err.code or err.message) end
  return tostring(err)
end

-- **Which row of the text the caret is on**, counted from one: the box says how many rows the whole text has
-- (`box:lines()`, 0.88.0) and this counts the breaks before the cursor, which is the only thing the box does not
-- say —it says where the window starts and not where the person is writing— (docs/30).
local function current_row()
  local _, breaks = string.gsub(string.sub(doc.text, 1, doc.cursor), '\n', '')
  return breaks + 1
end

-- **Two lines at the bottom of the page**: the state —the name of the file, its size and the row of the caret— and,
-- under it, the last thing that happened or, when nothing has, the two switches of View. One line for both is a line
-- that a path and a sentence do not fit in on this glass, and the note is the one place a person on the board reads
-- what a Save did (docs/30).
local function status_text()
  local total = 1
  if box ~= nil then total = box:lines() or 1 end
  local parts = {doc.dirty and '*' or ' ', doc.path or '(no file)', #doc.text .. ' B',
                 'row ' .. current_row() .. '/' .. total}
  return table.concat(parts, '  ')
end

local function flags_text()
  local parts = {}
  if doc.wrap then parts[#parts + 1] = 'wrap' end
  if doc.readonly then parts[#parts + 1] = 'read only' end
  if #parts == 0 then return '' end
  return table.concat(parts, '  ')
end

local function say()
  if status ~= nil then status.text = status_text() end
  -- **The note when there is one and the switches when there is not**: a line that says nothing is a line of the page
  -- spent, and the two ticks of View are what a person looks for when nothing just happened (docs/30).
  if note ~= nil then note.text = (doc.note ~= '') and doc.note or flags_text() end
end

-- **The whole page is painted again and clean**: opening a file, closing a card and unfolding a menu are moments
-- where the page changes all at once, and `gld16` is the wash that takes the old one away without a blink
-- (docs/50, docs/92).
local function redraw()
  -- **The text goes into the box with the page already measured**: a box that is told its text and then resized is a
  -- box that draws its rows at the size of before, and the rows of a long line move when the size changes (docs/30).
  if doc.pending then
    doc.pending = false
    box.text = doc.text
    box.cursor = doc.cursor
  end
  say()
  ui.present('gld16')
end

-- **Every control of the page owes its pixels again**, children included: a control that has already been composed
-- has nothing to compose, so wiping the canvas under it and presenting would leave its place empty (docs/30).
local function invalidate_all(control)
  control:invalidate()
  local kids = control.children
  if kids == nil then return end
  for i = 1, #kids do invalidate_all(kids[i]) end
end

-- **A menu is painted over the page and its card does not go away by itself** (0.86.2): the bar has no buffer of its
-- own —it paints the row and the card straight into the page—, so when the menu folds the pixels of the card are
-- still on the canvas under it. The page is painted again whole: the canvas is wiped, every control is asked for its
-- pixels again, and the bar draws its row (docs/30, docs/90).
local function repaint_page()
  ui.clear(15)
  invalidate_all(ui.root())
  redraw()
end

-- **Where the text goes when the file is not named**: the path of the open file, or the app's own ground. It is the
-- default the Save as card opens with, and the card shows it in full so nobody has to guess (docs/70).
local function path_or_new()
  return doc.path or kNewPath
end

local function load(path)
  local data, err = fs.read(path)
  if data == nil then
    doc.note = 'cannot open ' .. path .. ': ' .. code_of(err)
    return false
  end
  doc.text = data
  doc.cursor = 0
  doc.dirty = false
  doc.path = path
  doc.pending = true
  -- **A new file starts at the top**: the window a person had moved in the file before means nothing in this one,
  -- and the caret goes back to the first row (0.88.0, docs/30).
  box.top = -1
  doc.note = 'opened ' .. path
  console.print('editor: opened ' .. path .. ', ' .. #data .. ' bytes')
  write_buffer()
  return true
end

local function save(path)
  local written, err = fs.write(path, doc.text)
  if written == nil then
    local why = code_of(err)
    doc.note = 'cannot write ' .. path .. ': ' .. why
    -- **A refusal with a reason is a refusal somebody can act on**: the app's own ground and the path the prompt
    -- named are the two places it may write, and saying so costs one sentence (docs/70).
    if why == 'E_INVAL' then
      doc.note = doc.note .. ' (an app writes its own ground or the path the prompt named)'
    end
    console.print('editor: ' .. doc.note)
    return false
  end
  doc.path = path
  doc.dirty = false
  doc.note = 'saved ' .. path
  console.print('editor: saved ' .. path .. ', ' .. written .. ' bytes')
  -- **The buffer keeps what has been saved**: the page is no longer unsaved, and the copy in the ground of the app says
  -- so, that is, the next start opens this document clean and not a version of today (docs/30).
  write_buffer()
  return true
end

-- **The menus, built once and handed over**: an entry is a word, `{label=, checked=, enabled=}` or a dash, and the
-- tick of View is written here because the state of the document is the app's (docs/30, docs/90).
local menus = {
  {title = 'File', items = {
    -- **`New` is the first, as everywhere** (0.192.84, the owner: *«The editor has no File -> New ????»*): a page with nothing in it
    -- and no name, and the first `Save` asks where it goes (the field of the card) instead of inventing a file (docs/30, docs/45).
    {label = 'New'},
    '-',
    {label = 'Save'},
    {label = 'Save as'},
    '-',
    {label = 'Close'},
  }},
  {title = 'View', items = {
    {label = 'Read Only', checked = false},
    {label = 'Word wrap', checked = true},
  }},
}

-- ---- the card that asks for the path (docs/30, docs/93) ----

-- **THE SIZES OF THE CARD, IN MILLIMETRES** (1.1.67, the owner: *«the modals of "New" and the one of "Save as" are small, horrible and
-- badly drawn»*): the card was two hundred and eight pixels tall, its title at scale 2 —which docs/93 says is a stain and not
-- a word— and two keys of fifty-six, that is six millimetres, below the minimum of seven that this glass asks for. What a
-- card has to have is what the table says: **title at scale 5** (35 px, 3.8 mm), **field and buttons of nine millimetres** (81
-- px), **margin of four** and **one pixel of line** for the frame. And none of these figures is a pixel of the screen: what is
-- chosen is the millimetre and what is painted is the conversion (docs/93 §2 and §3).
local kPxMm = 9
local kTouchPx = 9 * kPxMm   -- what a finger finds without looking
local kLeastPx = 7 * kPxMm   -- and what it can never go below
local kCardGap = 16          -- two millimetres of air between two things
local kCardMaxW = 480        -- five hundred and forty less forty of margin, or the maximum of reading of a line

local card_w, card_h = 0, 0
local card_title_h, card_field_h, card_key_h = 0, 0, 0
local card_margin, card_gap = 24, kCardGap
local card_cancel_label, card_ok_label

-- **The space there really is** (docs/30, docs/93): `ui.caps()` is the app's view, which no longer has the band of the keyboard inside it, so
-- these numbers are what is left between the bar and the foot of the glass. With the keyboard of the hand band on the T5S3 there are
-- **one hundred and thirty-six pixels**, and that is the reason the card has steps instead of a fixed height: what cannot happen is
-- that the field or the buttons are left outside the glass.
local function measure_card()
  local now = ui.caps()
  local title = ui.line_height(5)
  local field, key = kTouchPx, kTouchPx
  local margin, gap = 24, kCardGap
  local room = now.height - 16
  local function total(t, m, g)
    return m + t + ((t > 0) and g or 0) + field + g + key + m
  end
  -- **The four steps**: the whole card; the buttons at the minimum of seven; without a title; and the margins of two pixels, which is
  -- what makes a card fit in a view of one hundred and thirty-six pixels (docs/93 §3).
  if total(title, margin, gap) > room then field, key = kLeastPx, kLeastPx end
  if total(title, margin, gap) > room then title = 0 end
  if total(title, margin, gap) > room then margin, gap = 8, 8 end
  if total(title, margin, gap) > room then gap = 2 end
  card_w = math.min(now.width - 40, kCardMaxW)
  card_h = total(title, margin, gap)
  card_title_h, card_field_h, card_key_h = title, field, key
  card_margin, card_gap = margin, gap
end

-- The children of the card are in the card's own pixels, so they are placed in one place and the card only moves and grows
-- (docs/30): a card that is told a size and then placed is a card whose box is the size of before.
local function place_card()
  if card == nil then return end
  measure_card()
  local now = ui.caps()
  card:resize(card_w, card_h)
  card:place(math.max(8, (now.width - card_w) // 2), math.max(8, (now.height - card_h) // 2))
  local inner = card_w - 2 * card_margin
  local at = card_margin
  if card_title_h > 0 then
    card_title:resize(inner, card_title_h)
    card_title:place(card_margin, card_margin)
    at = card_margin + card_title_h + card_gap
  else
    card_title:resize(0, 0)
  end
  card_field:resize(inner, card_field_h)
  card_field:place(card_margin, at)
  at = at + card_field_h + card_gap
  -- **The two buttons share the width and neither goes below the minimum**: a card where `Cancel` is a slip of forty pixels
  -- is a card a finger cannot cancel (docs/93 §3).
  local half = (inner - card_gap) // 2
  card_cancel:resize(half, card_key_h)
  card_cancel:place(card_margin, at)
  card_cancel_label:resize(half - 16, card_key_h - 16)
  card_cancel_label:place(8, 8)
  card_ok:resize(half, card_key_h)
  card_ok:place(card_margin + half + card_gap, at)
  card_ok_label:resize(half - 16, card_key_h - 16)
  card_ok_label:place(8, 8)
end

-- The page, as the app has it now: the bar on top, the box of lines under it and the status at the bottom. Every
-- control is placed and sized here, which is what an `on_resize` needs (0.84.0, docs/30).
function layout()
  local now = ui.caps()
  -- **The text takes the glass** (0.108.0): the box goes from under the bar to the footer and from edge to edge, and
  -- the frame of the box is the only inset —an app that leaves twelve pixels of its own on each side is a page that
  -- gives away two hundred and forty pixels of a line of code— (docs/30, docs/92).
  local top = kBarRow
  local bottom = now.height - kStatusH - kNoteH
  box:resize(now.width, bottom - top)
  box:place(0, top)
  note:resize(now.width - 12, kNoteH)
  note:place(6, now.height - kStatusH - kNoteH)
  status:resize(now.width - 12, kStatusH)
  status:place(6, now.height - kStatusH)
  bar:resize(now.width, bar_tall and now.height or kBarRow)
  bar:place(0, 0)
  -- **And the card is measured again with the new page**: a keyboard that goes up takes hundreds of pixels from the view, and a
  -- card that is not placed again is left half outside (docs/30, docs/93).
  place_card()
end

local function close_card()
  if card == nil then return end
  -- **The children go with it**: `release` marks the control and its fills, and the system frees the slots after the
  -- page has been painted over them (docs/30).
  card:release()
  card = nil
  card_title = nil
  card_field = nil
  card_cancel = nil
  card_ok = nil
  card_cancel_label = nil
  card_ok_label = nil
  asking = nil
end

-- **A button with its word at scale 4**: the label of a key is centred in it and reads at the size docs/93 asks for —the
-- text of a page at scale 3 and a stain at 2—, and what is touched is the whole button and not the word (docs/30, docs/93).
local function a_buttons_word(parent, text)
  local label = ui.label(10, 10)
  label.text = text
  label.scale = 4
  label.align = 'center'
  label.valign = 'middle'
  parent:add(label)
  return label
end

-- **The card of the path, and only that one** (1.1.67): the app used to have two cards behind the same function —one for `Open` and
-- one for `Save as`—, and opening a file is the work of `Files`; what is left is **where the page goes** when it has no name or when
-- another place is wanted, and the field arrives with the path already in it so that the normal case is pressing one key (docs/40, docs/93).
function ask_path()
  close_card()
  asking = 'save as'
  -- **The path of the card is measured before it is made**: a canvas is born with its size and after that it can only grow with
  -- `resize`, so what is done is measure, make it and place it (docs/30).
  measure_card()
  card = ui.canvas(card_w, card_h)
  if card == nil then
    doc.note = 'no room for the card'
    redraw()
    return
  end
  -- **The paper of the card and its frame of one pixel**: the card is the two tones of this glass —ink around, paper inside—
  -- and the frame is one line of the thickness docs/93 gives a decorative line, that is two pixels and not four (docs/93 §3).
  card.on_draw = function(self)
    -- **The size is asked for and not remembered**: the card grows and shrinks with the room of the page —the keyboard takes the
    -- bottom away and the card goes down a step—, so the frame has to be painted with the box the control has now
    -- (docs/30, docs/93).
    local at = self:box()
    local w, h = card_w, card_h
    if at ~= nil then w, h = at.width, at.height end
    self:rect(0, 0, w, h, 0)
    self:rect(2, 2, w - 4, h - 4, 15)
  end

  -- **`Save as` and not a sentence**: a card that says `Save the page as` at scale 5 is a title of sixteen letters in a line of
  -- four hundred and thirty pixels, so the glass cuts it with ellipsis —seen on the emulator, 12/12—; the
  -- word of the menu is the same one and fits in a title of 3.8 mm (docs/93 §3).
  card_title = ui.label(card_w, ui.line_height(5))
  card_title.text = 'Save as'
  card_title.scale = 5
  card:add(card_title)

  -- **The path is typed with the keyboard of the system**: the card says where it will write and the person edits that line, and the
  -- text goes at scale 4 so that it can be read (docs/30, docs/93).
  card_field = ui.textbox(card_w - 48, card_field_h)
  card_field.scale = 4
  card_field.text = path_or_new()
  card_field.cursor = #card_field.text
  card_field.on_enter = function(self) accept_card() end
  card:add(card_field)

  card_cancel = ui.button(10, 10)
  card_cancel.on_click = function(self)
    close_card()
    resume()
  end
  -- **Cancel is the left and Save the right**, which is the order of the house: what does nothing, far from the thumb that comes from the edge.
  card_cancel_label = a_buttons_word(card_cancel, 'Cancel')
  card:add(card_cancel)

  card_ok = ui.button(10, 10)
  card_ok.on_click = function(self) accept_card() end
  card_ok_label = a_buttons_word(card_ok, 'Save')
  card:add(card_ok)

  -- **The keyboard types into the field and not into the page** while the card is up: one band, one target
  -- (docs/30, docs/90).
  kb.target = card_field
  kb:show('alpha')
  place_card()
  say()
  -- **The paper behind the card is cleaned by the control and not by the app** (docs/93 §4.1): the canvas has a view of its own and it is
  -- composed over the page, so the rectangle of paper that this app painted behind it was a second truth that the
  -- control already says.
  ui.present('gl16')
  -- **The sizes of the card in the log**: the sizes are the ones docs/93 asks for —nine millimetres of field and of key, a title
  -- at scale 5 and a margin of four— and a case of the suite reads them instead of guessing them from the picture (docs/93 §6).
  console.print('editor: the card is ' .. card_w .. 'x' .. card_h .. ', field ' .. card_field_h .. ', keys ' ..
                card_key_h .. ', title ' .. card_title_h)
  console.print('editor: save as with ' .. card_field.text)
end

-- **Taking the card's answer**: the path is read before the card goes, because the field goes with it (docs/30).
function accept_card()
  if asking == nil or card_field == nil then return end
  local path = card_field.text
  close_card()
  if path == '' then
    doc.note = 'a path is needed'
    resume()
    return
  end
  save(path)
  resume()
end

-- ============================================================== the shape of the view (`state`, docs/30)

-- **THE PLACE WHERE THE PERSON WAS IN THE DOCUMENT COMES BACK WITH THE APP** (0.189.52, the rule of the `state` session of docs/30 and
-- docs/45 §5 bis): `scroll` is the first visible row of the box of lines and `focus` which of the two controls had the ring,
-- by the name of the control. **The document is not in it**: it is the app's data and it has its file —`/data/editor/notes.txt` or the path that
-- the prompt gave—, and a box of one thousand and twenty-four bytes is not a book (docs/30).
--
-- **The code is the same in every app and is copied whole** (docs/30): a format that only this file reads is a
-- format that nobody reads.
local kStateBytes = 1024
local kLayout = 'v1'       -- bumped when a control is renamed or the page changes shape
local state_block = nil    -- the block: asked once and kept for the life of the app

local function the_state()
  -- **A block that the system has taken back cannot be used** (0.192.55): the session blocks are the first thing the allocator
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
  for _, key in ipairs({ 'focus', 'page', 'tab', 'scroll', 'marked' }) do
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
  -- **The block is one thousand and twenty-four bytes and what is written into it is shorter**: what is behind it is the zero
  -- with which the kernel made the block, and a line with zeros behind it is not a value —`tonumber` takes `nil` out of it and
  -- a name stops being the name—, so the text ends at the first zero mark (docs/30).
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

-- ---- the buffer: the page a person left, saved or not (`/data/editor/buffer`, docs/30, docs/70) ----

local function the_buffer_path()
  return fs.data(kBufferName)
end

-- **The whole document fits in a file and not in a block of memory**: four lines of head and the text after them, so
-- what cannot be done is to look for a mark inside the text —a document can contain anything— and that is why the
-- head is counted in lines and what comes after is the document as it is (docs/30, docs/70).
write_buffer = function()
  local path = the_buffer_path()
  if path == nil then return false end
  -- **The ground of the app has to exist before writing into it**: a write is a temporary file and a rename in the folder that
  -- holds it, and the folder of an app that has never written is not made by itself (docs/70).
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
  local head = table.concat({
    'editor-buffer v1',
    'path=' .. escape(doc.path or ''),
    'dirty=' .. (doc.dirty and '1' or '0'),
    'cursor=' .. tostring(math.floor(doc.cursor or 0)),
  }, '\n') .. '\n'
  local written = fs.write(path, head .. doc.text)
  if written == nil then
    console.print('editor: the buffer could not be written in ' .. path)
    return false
  end
  return true
end

-- **The page the person left**: `nil` when there is none (the first time), and if the file is of another shape
-- —an old version or a piece cut by a power-off— it is not a page either and it starts clean again (docs/30).
local function read_buffer()
  local path = the_buffer_path()
  if path == nil then return nil end
  local data = fs.read(path)
  if data == nil then return nil end
  local kept, dirty, cursor, text =
    data:match('^editor%-buffer v1\npath=([^\n]*)\ndirty=([01])\ncursor=(%d+)\n(.*)$')
  if kept == nil then return nil end
  return {
    path = (kept ~= '') and unescape(kept) or nil,
    dirty = (dirty == '1'),
    cursor = tonumber(cursor) or 0,
    text = text,
  }
end

-- **What opens when the board starts** (1.1.66): the path the prompt has named rules, unless the buffer is of that same path
-- and has changes not saved —which is the case of an alarm or of a sudden close: the person came back and the document was
-- theirs, not the one of the disk—. Without a path and without a buffer, **a clean page with no name**, and the first `Save` asks where it goes
-- (the owner: *«Do not use a default file… use a clean buffer»*, docs/30, docs/70).
local function open_what_was_left()
  local asked = nil
  if app.args ~= nil and app.args.path ~= nil and app.args.path ~= '' then asked = app.args.path end
  local kept = read_buffer()
  if kept ~= nil and (asked == nil or (kept.dirty and kept.path == asked)) then
    doc.text = kept.text
    doc.path = kept.path
    doc.cursor = kept.cursor
    doc.dirty = kept.dirty
    doc.pending = true
    box.top = -1
    doc.note = kept.dirty and 'the page you left unsaved' or ('opened ' .. (kept.path or 'a page with no name'))
    console.print('editor: the buffer is ' .. (kept.path or 'a page with no name') .. ', ' .. #kept.text ..
                  ' bytes' .. (kept.dirty and ', unsaved' or ''))
    return true
  end
  if asked ~= nil then return load(asked) end
  doc.text, doc.path, doc.cursor, doc.dirty = '', nil, 0, false
  doc.pending = true
  doc.note = 'a clean page: Save asks where it goes'
  console.print('editor: a clean page, no file and nothing to recover')
  return true
end

-- ---- the page ----

-- **The shape of this sheet**: the first visible row and the control with the ring (docs/30).
local shape = { focus = nil, scroll = 0 }

local function keep_the_place()
  if box ~= nil then
    local top = tonumber(box.top)
    -- **`-1` is «follows the caret»** (0.88.0): it is not a row and it is not what the person left, so it is not saved.
    if top ~= nil and top >= 0 then shape.scroll = math.floor(top) end
  end
  save_state(shape)
end

box = ui.textbox_multiline(view.width, view.height - kBarRow - kStatusH - kNoteH)
box.wrap = doc.wrap
-- **Three steps of the system's body**: the glass holds a document and not a page of a book, so the text is smaller
-- than the title of a page on purpose —twenty-seven pixels a row is twenty-nine rows of a code file where the size of
-- the glass would show twenty-two— (docs/30, docs/92).
box.scale = 3
-- **The document fills the page and has nothing to be framed by** (0.116.0): the frame of a box is for a field that is a
-- piece of a page, and this one is the page (docs/30, docs/92).
box.framed = false
box:place(0, kBarRow)
-- **The finger that walks the box moves the window and the bar on the right**: the app registers the gesture with
-- `on_swipe` and the system does the arithmetic —it writes the `top` of the box and presents the page—, and all that is
-- left here is saying where the person is inside the file, which is what the line under the page can do
-- (0.88.0, docs/30, docs/90). Without this function a box has no gesture: the finger puts the caret there and nothing
-- more, and a swipe moves nothing.
box.on_focus = function(self, on)
  if not on then return end
  shape.focus = 'box'
  save_state(shape)
end
box.on_swipe = function(self, rows)
  if rows == nil or rows == 0 then return end
  -- **The row the window is on, with the two numbers the bar shows**: the system has already written `top`, so the
  -- person can read where they are inside the file without counting the pixels of the thumb (docs/90).
  local total = self:lines()
  if total ~= nil and total > 0 and self.top ~= nil and self.top >= 0 then
    doc.note = 'row ' .. (self.top + 1) .. ' of ' .. total
    console.print('editor: ' .. doc.note)
  end
  say()
  -- **The row where the person is is shape and it is saved** (0.189.52, docs/30): a swipe is a kilobyte copied to the PSRAM.
  keep_the_place()
end
-- **The keys of the board move the caret once the box has been entered** (0.116.0): the centre enters the field and then
-- the two keys walk it, a row at a time; the app hears where the caret is so the line under the page says the row. It
-- does not present: the system paints the caret and this page in the same wash (docs/30, docs/90).
box.on_move = function(self, cursor)
  doc.cursor = cursor
  say()
end
box.on_change = function(self, text)
  doc.text = text
  doc.cursor = self.cursor
  doc.dirty = true
  doc.note = ''
  -- **Writing takes the window back to the caret**: the box follows the caret while nobody has moved it, and whoever has
  -- moved the bar and then writes wants to see what they write (0.88.0, docs/30).
  self.top = -1
  say()
  -- **The letters of the page go to the glass with a wash that cleans and does not blink**: a `du` keeps five sixteenths of
  -- the ink it finds and the text of the key before stays under the new one (docs/50, docs/92). The clean one comes every
  -- `kWashEvery` keys and not on each of them, which is the difference between a letter that costs four hundred and fifty
  -- milliseconds and one that costs a hundred and sixty (0.179.35).
  doc.keys = (doc.keys or 0) + 1
  if doc.keys % kWashEvery ~= 0 then
    ui.present('du')
    return
  end
  ui.present('gld16')
end

-- **The caption under the page, at two steps** (0.108.0): the note in the dim tone of a secondary word and the state in
-- the ink, both of them centred in their line (docs/30, docs/92).
note = ui.label(view.width - 12, kNoteH)
note.text = ''
note.scale = kSmall
note.color = 8
note.valign = 'middle'
note:place(6, view.height - kStatusH - kNoteH)

status = ui.label(view.width - 12, kStatusH)
status.text = status_text()
status.scale = kSmall
status.valign = 'middle'
status:place(6, view.height - kStatusH)

bar = ui.menu_bar(view.width, kBarRow)
bar.bar_height = kBarHeight
bar:place(0, 0)
bar.items = menus

kb = ui.keyboard()

-- **The band comes or goes and the page is another one**: the system says so and the page takes the room it has, which
-- is the whole of what an app has to say about the keyboard (0.84.0, docs/30, docs/90).
function on_resize(width, height)
  if quits then return end
  layout()
  -- **A page that moved is a page painted again**: a control that changes its place leaves the ink of where it was,
  -- and its damage is the box of where it is now, so a present alone keeps the old words on the glass (docs/30, docs/90).
  repaint_page()
end

-- **The page the editor has when no card is up**: the keyboard types into the box of lines, unless the document is
-- read-only —and then there is no keyboard, because a read-only page has nothing to type into— (docs/30, docs/90).
function resume()
  -- **The box is a page to read or a page to write** (0.116.0): `readonly` is the field the system asks before it puts a
  -- band up, and it keeps the caret —a page nobody types into is still a place a person is at—. Before it, the app had to
  -- say `keyboard = false` and it lost the block with it.
  box.readonly = doc.readonly
  if doc.readonly then
    kb:hide()
  else
    kb.target = box
    kb:show('alpha')
  end
  layout()
  repaint_page()
end

-- **A choice of the bar**: the system has already folded the menu, so this reads the action and then runs it
-- (docs/30, docs/90). The numbers are the entries of the menu, dashes included.
local function on_choice(title, entry)
  if title == 1 then
    if entry == 1 then
      -- **A new page**: the text goes, the name goes with it, and the page is written again with the keyboard on top. A
      -- page that opens to be written is not read only, so the switch of `View` goes off too and its
      -- tick says so (docs/30, docs/45).
      doc.path, doc.text, doc.cursor = nil, '', 0
      doc.dirty, doc.pending, doc.keys = false, true, 0
      doc.readonly = false
      menus[2].items[1].checked = false
      bar.items = menus
      doc.note = 'a new page: Save asks where it goes'
      console.print('editor: a new page')
      -- **The old page does not stay in the buffer**: what is recovered the next time is this one, and the document from before is
      -- no longer what the person has in front (1.1.66, docs/30).
      write_buffer()
      resume()
      return
    elseif entry == 3 then
      -- **`Save` with a path saves and that is it** (1.1.67, the owner: *«Save shows nothing, saves and that is it»*): the page is written where it
      -- came from and the line under it says so; only the page that has no name asks where it goes, because there is no place where
      -- to write it (docs/30, docs/93).
      if doc.path == nil then
        ask_path()
      else
        save(doc.path)
        redraw()
      end
    elseif entry == 4 then
      ask_path()
    elseif entry == 6 then
      quits = true
    end
  elseif title == 2 then
    if entry == 1 then
      doc.readonly = not doc.readonly
      menus[2].items[1].checked = doc.readonly
      bar.items = menus
      console.print('editor: read only ' .. tostring(doc.readonly))
      resume()
    elseif entry == 2 then
      doc.wrap = not doc.wrap
      menus[2].items[2].checked = doc.wrap
      bar.items = menus
      box.wrap = doc.wrap
      console.print('editor: wrap ' .. tostring(doc.wrap))
      -- **The page is painted again whole**: the rows of the box move when the wrapping changes, and a row that was
      -- there and is not any more leaves its ink if only the box is composed again (docs/30, docs/90).
      repaint_page()
    end
  end
end

bar.on_pick = function(self, title, entry) on_choice(title, entry) end

-- **The page as it starts**: what the buffer holds, or the path the prompt named. `app.args.path` is the only path the
-- prompt has granted and the one Save writes without asking (docs/30, docs/70).
open_what_was_left()

-- **The switches the manifest asks for when it hands this app a file** (0.120.0): `opensArgs` is `-ro`, so a page the
-- system opens for somebody is a page to read —no keyboard, and Save says so— until View turns it off. The system
-- hands the line over and reads nothing of it: which switches exist is this app's business (docs/30, docs/40).
local flags = (app.args ~= nil and app.args.flags) or ''
for word in flags:gmatch('%S+') do
  if word == '-ro' then
    doc.readonly = true
    doc.note = 'opened to read: View turns read only off'
    console.print('editor: -ro, the page is read only')
  end
end

layout()
resume()

-- **The place the person had in the document, read before the first paint** (0.189.52, docs/30): a row that is not a
-- row of this document is not a place —the box clamps what it is given— and a focus that names no control is no focus.
local was = load_state()
if was ~= nil then
  local row = tonumber(was.scroll)
  if row ~= nil and row >= 1 then shape.scroll = math.floor(row) end
  if was.focus ~= nil and was.focus ~= '' then shape.focus = was.focus end
end
if box ~= nil and shape.scroll > 0 then box.top = shape.scroll end

-- **The three doors of goodbye** (docs/30, docs/40): the row the window is on is read from the box at the end, because the
-- box is the one that knows it —a swipe writes `top` and the app is told nothing else—.
-- **The goodbye saves the document and not only the row** (1.1.66): `on_pause` is what the kernel calls before switching the board off or
-- leaving the page for an alarm, so it is the last moment in which the text is still in memory (docs/30, docs/50).
local function keep_the_page()
  keep_the_place()
  if doc.dirty then write_buffer() end
end
function on_pause() keep_the_page() end
function on_save() keep_the_page() end
function on_close() keep_the_page() end

console.print('editor: File makes a new page, saves it, saves it as and closes it; View is read only and wrapping')

-- The loop of the page: **a menu that changed is a page painted again**. The bar has no canvas of its own —it paints
-- its card straight into the page—, so the card of the menu before is still on the glass under the one that took its
-- place; a finger that goes from File to View folds one menu and unfolds another, and the page is the only thing that
-- takes the first card away. The room the bar needs is the other thing this loop keeps: as tall as the page while
-- something hangs from it, a row while nothing does (docs/30, docs/90).
local open_was = bar.open or 0
-- **The clock of the buffer**: a page that is being written cannot wait for the person to save, and what two seconds of
-- text costs is a file of a few kilobytes (1.1.66, docs/30, docs/50).
local buffer_was = sys.time_ms()
while not quits do
  -- **The text that is written goes to the buffer every two seconds**: an alarm or a dead battery does not say goodbye, so what
  -- the person has written has a copy on the disk and not only in the memory (docs/30, docs/70).
  if doc.dirty then
    local now_ms = sys.time_ms()
    if now_ms - buffer_was >= kBufferMs then
      buffer_was = now_ms
      write_buffer()
    end
  else
    buffer_was = sys.time_ms()
  end
  local open = bar.open or 0
  if open ~= open_was then
    open_was = open
    local tall = open > 0
    if tall ~= bar_tall then
      bar_tall = tall
      layout()
    end
    repaint_page()
  end
  sys.delay(50):await()
end

console.print('editor: closed' .. (doc.dirty and ' with unsaved changes' or ''))
close_card()
kb:hide()
-- **A page that is over leaves paper, and paper with nothing on it**: the glass is the app's while it lives and the
-- next page is not this one's to paint, so the last thing the editor does is clean it. The controls are let go first,
-- because a bar that still owes pixels paints itself again over the wiped page —its damage is its own and the wipe of
-- the canvas does not take it away— and the shell would be looking at the menu of an app that is gone (docs/30, docs/90).
local kids = ui.root().children
for i = #kids, 1, -1 do kids[i]:release() end
ui.clear(15)
ui.present('gld16')
