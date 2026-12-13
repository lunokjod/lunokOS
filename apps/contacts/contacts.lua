-- contacts: the people of this board, one file per person, and the tags are the folders of the list.
--
-- **WHAT THE OWNER ASKED FOR, IN HIS OWN WORDS** (10/12): *«Make an app to keep contacts: Name, phone (with a
-- selector to say whether the number is Work or Home etc... every time one phone is filled it puts another empty one in
-- case another is to be added), email, address, town and tags, the tags are a list separated by commas, each element creates a
-- folder in the list of contacts»*; and *«The data has to be saved in the data of the app (which ends up on the SD) in json format. One
-- file per contact and the name of the file has to be the "[full_name]" + "_" + "[phone]"+".json" (replace special
-- characters in the name of the file so there are no problems with the encoding)»*; and *«When the app starts it reads all the
-- contacts and organises them in folders in the view of the app. Use a loading screen.»*
--
-- **ONE SHEET PER PERSON AND THE NAME OF THE SHEET IS THE PERSON**: the `data/` of the app (which the system puts on the card when there
-- is one, docs/70) and inside, one `name_phone.json` per contact. The name is cleaned of everything a file system does not want —the
-- letters and the digits stay, the rest becomes a `_`— because a name with accents, slashes or two slashes is a path that
-- does not exist or is another path, and what is inside the file already carries the real name.
--
-- **THE TAGS ARE FOLDERS AND NOT A SECOND LIST**: a tag is a folder in the view and the contact is there because
-- it carries the tag in its file, that is to say that **the disk is the only truth**: deleting a tag from a contact takes it out of
-- the folder because the file no longer says it, and a folder that empties stops existing on its own. **A contact with two
-- tags is in two folders** and is a single file read once; and **a contact with no tag is at the root**,
-- which is what the owner asked for (*«If there are no tags, it is shown at the root of the list»*).
--
-- **THE LOADING SCREEN IS A PAGE AND NOT A SECOND ROAD**: it reads a couple of files per turn and says it with the bar and
-- with the number, and the list is made when the last one has come in. A disk with forty contacts and a slow card are forty
-- reads, and an app that did them all inside the first turn would be an app that has painted nothing until the end (docs/30,
-- docs/45).
--
-- **THE FORM IS A PAGE AND ITS TURN IS THE SYSTEM'S**: seven rows —the name, the phones, the email, the street, the
-- town and the tags— with the label at the left and the box at the right, that is to say that with the band of the keyboard on top
-- they still fit. **The phone that is filled asks for another empty one** (the owner), and the empty ones are not saved.
--
-- **AND WHAT IS SAVED IS JSON**, with the keys in a fixed order and one line per thing: this app reads it again with the
-- same reader as Moonlight and Jellyfin (`json.lua`, and the copy says so), because the `json` of the system reads two
-- fields of a text and is not a reader (docs/30).

local json = require('json')

-- ---------------------------------------------------------------- the numbers of the page

local kMargin = 12

-- **The body of a letter is asked in pixels and not in steps** (docs/30, docs/45): the face of the disk is not the five by seven
-- of the flash, and a step of this face is not the same as one of the other.
local function scale_for(px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end
  local scale = math.floor(px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end
  return scale
end

local kSmall = scale_for(24)
local kBody = scale_for(34)

local function line(scale)
  return scale * ui.line_height(1)
end

-- **A row is the name and, below it, the phone or the town**: the two lines are their own steps and the row is the two of
-- them plus the air of the top and the bottom — two labels that touch leave a mark at the end of the row (seen in
-- the emulator, 10/12: a label that overlaps the one below leaves half a line of ink at the right edge).
local kRowH = line(kBody) + line(kSmall) + 8
local kFieldH = line(kSmall) + 26   -- a row of the form: the label at the left and the box at the right
local kButtonH = line(kBody) + 20
local kNameW = 108                  -- the column of the labels of the form
local kNoteW = 96                   -- the column of the number of a folder, at the right of its row
local kPageMode = 'gc16'            -- a page that arrives: sixteen tones and one pass that cleans
local kCheapMode = 'du'             -- two tones: what moves inside a page
local kLayout = 'contacts v1'
local kStateBytes = 1024
local kReadPerTurn = 2              -- how many files the loading page reads in one turn
local kPhoneRows = 4                -- the rows of phones a form draws at most, one of them always empty

-- **The names of the phones are what the owner said** (`Work`, `Home`...) and the list is a single one: the box of the form and
-- the drop-down that chooses it read from here, that is to say that they cannot say different things (docs/30).
local kPhoneTypes = { 'Work', 'Home', 'Mobile', 'Other' }

-- ---------------------------------------------------------------- what the page has

-- **The doors that are called before being written** (a local function that is not in reach compiles as a global and what
-- it finds is `nil`): the list opens the form, the form goes back to the list and the loading page builds the list, and the three
-- are called in an order Lua does not have.
local build_list, go_to, open_form, ask_the_kind, save_form, ask_delete, load_all, index_of_type, read_a_few

local mode = 'loading'          -- 'loading' | 'list' | 'form'
local folder = ''               -- the tag that is open; '' is the root of the list
local contacts = {}             -- every contact of the disk: { file, name, phones, email, address, town, tags }
local progress = nil            -- the loading page: { names, at, total, label, bar }
local form = nil                -- the form: { file, panel, phones, boxes, tags, save, wipe }
local picker = nil              -- the card of a phone's kind, while it is on the glass
local saving_next = false       -- the verb of a case asked for `Save` and the turn has not come yet
local asking = nil              -- what a card asked for, done in the next turn (docs/30)
local taking = nil              -- what an answer of a card asked for, done in the next turn
local status = ''               -- the line at the foot: what just happened
local view = ui.caps()
local screen = nil              -- the panel of the page that is up
local the_list = nil            -- the list of the page, when the page has one
local status_label = nil
local ring = nil                -- the control that has the ring, before the page was built again
local shape = { folder = '', page = 1, focus = nil }

-- ================================================================ the shape of the view (`state`, docs/30)

-- **THE OPEN FOLDER, THE PAGE AND THE ROW OF THE RING COME BACK AS THE PERSON LEFT THEM** (docs/30 § the `state` session and
-- docs/45 §5 bis): `folder` is the open tag (`''` is the root), `page` the one of the list and `focus` the **name** of the row with
-- the ring and not its number, because a contact that is added moves every row below. **The contacts are not in it**:
-- they are on the disk and the disk is the only truth.
local state_block = nil

-- **`run contacts keys` says where each thing is** (docs/30, docs/45, docs/85): a case of the suite presses a box and a row with a
-- finger, and a case that guessed a corner would be measuring the page of the day it was written.
local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
local want_keys = (asked:find('keys') ~= nil)
-- **`run contacts "keys form=Pere save"` opens the sheet of somebody and saves it** (docs/45, and it is the verb that lets a case see
-- the road of `Save`): the same body the button runs, and what the case reads is the file that is left on the disk.
local want_form = asked:match('form=([^ ]+)')
local want_save = (asked:find('save') ~= nil)

-- **The `caps()` of a control is its place inside its father and not inside the glass** (found on 10/12 with this case): the boxes
-- of the form live in a row that the panel arranges, so the place of the row is added here —a row hung from another one is
-- a number that means nothing on its own— (docs/30, docs/45).
local function say_a_box(what, control, parent)
  if not want_keys or control == nil then return end
  local box = control:caps()
  if box == nil then return end
  local x = box.x or 0
  local y = box.y or 0
  if parent ~= nil then
    local around = parent:caps()
    if around ~= nil then
      x = x + (around.x or 0)
      y = y + (around.y or 0)
    end
  end
  console.print(string.format('[CONTACTS] keys %s %d,%d %dx%d', what, x, y, box.width, box.height))
end

-- **The geometry is said in the next turn**, when the panel has already placed its children: a control that has not been
-- arranged yet answers `0,0`, and a case that pressed there would be pressing the corner of the glass (docs/30, docs/45).
local want_said = nil

local function say_what_was_asked()
  if want_said == nil then return end
  local list = want_said
  want_said = nil
  for i = 1, #list do say_a_box(list[i][1], list[i][2], list[i][3]) end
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

local function escape(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\n', '\\n'))
end

-- **A Lua pattern does not escape with a backslash** —`%` is its escape— that is to say that a `\\` in the literal is a slash in the text.
local function unescape(text)
  return (text:gsub('\\(.)', function(c) return (c == 'n') and '\n' or c end))
end

local function save_state()
  local block = the_state()
  if block == nil then return false end
  if the_list ~= nil then shape.page = the_list.page end
  local lines = { kLayout, 'folder=' .. escape(folder), 'page=' .. tostring(shape.page) }
  if shape.focus ~= nil then lines[#lines + 1] = 'focus=' .. escape(shape.focus) end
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
  local now, first = {}, true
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

-- ================================================================ the disk: one json per person

local function the_dir()
  return fs.data()
end

-- **The folder of the app is made if it is not there**, and one that is already there is not an error: `fs.data()` is an address and not a promise.
local function ensure_dir()
  local dir = fs.data()
  fs.mkdir(dir)
  return dir
end

local function quote(text)
  local out = tostring(text or '')
  out = out:gsub('\\', '\\\\'):gsub('"', '\\"'):gsub('\n', '\\n'):gsub('\r', '\\r'):gsub('\t', '\\t')
  return '"' .. out .. '"'
end

-- **The file says the same as the page, with the keys in a fixed order and one line per thing**: an order that does not
-- depend on `pairs` is a file that a person can read and a diff that means something (docs/45).
local function contact_json(c)
  local phones = {}
  for i = 1, #c.phones do
    phones[i] = '{"type": ' .. quote(c.phones[i].type) .. ', "number": ' .. quote(c.phones[i].number) .. '}'
  end
  local tags = {}
  for i = 1, #c.tags do tags[i] = quote(c.tags[i]) end
  return '{\n' ..
      '  "name": ' .. quote(c.name) .. ',\n' ..
      '  "email": ' .. quote(c.email) .. ',\n' ..
      '  "address": ' .. quote(c.address) .. ',\n' ..
      '  "town": ' .. quote(c.town) .. ',\n' ..
      '  "tags": [' .. table.concat(tags, ', ') .. '],\n' ..
      '  "phones": [' .. table.concat(phones, ', ') .. ']\n' ..
      '}\n'
end

-- **A name that a file system does not argue with** (the owner: *«replace special characters in the name of the file»*): the
-- letters and the digits stay, everything that is not —accents, slashes, quotes, spaces— becomes a `_`, and two `_` in a row
-- are one. What is inside the file already carries the real name, that is to say that the name of the file only has to serve not to
-- crash (docs/70).
local function safe_name(text)
  local out = tostring(text or ''):gsub('[^%w%-%.]', '_')
  out = out:gsub('_+', '_'):gsub('^_', ''):gsub('_$', '')
  if out == '' then out = 'contact' end
  if #out > 48 then out = out:sub(1, 48) end
  return out
end

local function file_for(c)
  local name = safe_name(c.name)
  local phone = ''
  if c.phones[1] ~= nil then phone = safe_name(c.phones[1].number) end
  if phone == '' then return name .. '.json' end
  return name .. '_' .. phone .. '.json'
end

local function split_tags(text)
  local out, seen = {}, {}
  for one in tostring(text or ''):gmatch('[^,]+') do
    local word = one:gsub('^%s+', ''):gsub('%s+$', '')
    if word ~= '' then
      local key = word:lower()
      if not seen[key] then
        seen[key] = true
        out[#out + 1] = word
      end
    end
  end
  return out
end

local function from_json(text, file)
  local one = json.decode(text)
  if type(one) ~= 'table' then return nil end
  local c = {
    file = file,
    name = tostring(one.name or ''),
    email = tostring(one.email or ''),
    address = tostring(one.address or ''),
    town = tostring(one.town or ''),
    phones = {},
    tags = {},
  }
  if c.name == '' then return nil end
  if type(one.phones) == 'table' then
    for i = 1, #one.phones do
      local phone = one.phones[i]
      if type(phone) == 'table' and tostring(phone.number or '') ~= '' then
        c.phones[#c.phones + 1] = { type = tostring(phone.type or kPhoneTypes[1]), number = tostring(phone.number) }
      end
    end
  end
  if type(one.tags) == 'table' then
    for i = 1, #one.tags do
      local tag = tostring(one.tags[i] or '')
      if tag ~= '' then c.tags[#c.tags + 1] = tag end
    end
  end
  return c
end

-- **Write a contact and, if the name of the file has changed, throw out the old one**: the file is named after the person, so a
-- person whose number is corrected is another file, and two files for the same person are two people (docs/70).
local function save_one(c)
  local dir = ensure_dir()
  local name = file_for(c)
  if c.file ~= nil and c.file ~= name then fs.remove(dir .. '/' .. c.file) end
  local written = fs.write(dir .. '/' .. name, contact_json(c))
  -- **`fs.write` returns the bytes and not a `true`** (the hole of the camera client, 1.2.0): a file that has been written is
  -- a number, and what is not one is the reason of the disk.
  if type(written) ~= 'number' then return nil, written end
  c.file = name
  return name
end

local function sort_contacts()
  table.sort(contacts, function(a, b) return a.name:lower() < b.name:lower() end)
end

local function all_tags()
  local out, seen = {}, {}
  for i = 1, #contacts do
    for j = 1, #contacts[i].tags do
      local tag = contacts[i].tags[j]
      if not seen[tag:lower()] then
        seen[tag:lower()] = true
        out[#out + 1] = tag
      end
    end
  end
  table.sort(out, function(a, b) return a:lower() < b:lower() end)
  return out
end

local function count_with(tag)
  local n = 0
  for i = 1, #contacts do
    for j = 1, #contacts[i].tags do
      if contacts[i].tags[j]:lower() == tag:lower() then
        n = n + 1
        break
      end
    end
  end
  return n
end

local function has_tag(c, tag)
  for j = 1, #c.tags do
    if c.tags[j]:lower() == tag:lower() then return true end
  end
  return false
end

-- **What the second line of a row says**: the first phone with its kind (`Work 555 1234`) or the email, and nothing when there is no
-- one of the two —a row of a contact that only has a name is a correct row— (docs/30, docs/45).
local function sub_text(c)
  if c.phones[1] ~= nil then return c.phones[1].type .. ' ' .. c.phones[1].number end
  if c.email ~= '' then return c.email end
  return ''
end

-- ================================================================ the words and the controls of the page

local function make_label(parent, width, text, scale, align, valign)
  -- **The height of a label is its step and nothing more**: the extra air of a label is the panel's gap, and a label taller
  -- than its line is a label that eats the one under it (docs/30, docs/90).
  local label = ui.label(width, line(scale))
  if label == nil then return nil end
  label.text = text or ''
  label.scale = scale
  label.align = align or 'left'
  label.valign = valign or 'middle'
  label.color = 0
  label.background = 15
  if parent ~= nil then parent:add(label) end
  return label
end

-- **A button of the house**: paper, no border, and the word is painted by the button (docs/30, docs/92).
local function a_button(parent, width, text, on_click, primary)
  -- **The local name is not `button`**: `tools/check_permissions.py` reads `button.something` as the use of the table of the system and
  -- the app would have to declare a permission that does not belong to it (docs/40).
  local key = ui.button(width, kButtonH)
  if key == nil then return nil end
  key.background = 15
  key.border = 0
  key.scale = kBody
  key.title = text or ''
  key.primary = primary or false
  key.on_click = on_click
  if parent ~= nil then parent:add(key) end
  return key
end

-- **A key that is a mark of the system and not a word** (1.1.46, the owner: *«the Contacts app also needs to be given
-- style»*): the same key of the house with `ui.button.icon`, that is to say what the system already uses at the corners of
-- its pages —the chevron that goes back and the plus that adds— and not two words in one language (docs/30, docs/92).
local function a_mark(parent, width, name, on_click, primary)
  local key = ui.button(width, kButtonH)
  if key == nil then return nil end
  key.background = 15
  key.border = 0
  key.primary = primary or false
  key.icon = name
  key.on_click = on_click
  if parent ~= nil then parent:add(key) end
  return key
end

local function say(text)
  status = tostring(text or '')
  if status_label ~= nil then status_label.text = status end
end

local function give_back()
  if screen ~= nil then screen:release() end
  screen, the_list, status_label, ring = nil, nil, nil, nil
end

-- ================================================================ the list

local function open_row(row)
  if row.kind == 'tag' then
    console.print('contacts: folder ' .. row.name)
    folder = row.name
    shape.folder, shape.focus = folder, nil
    save_state()
    build_list()
    ui.present(kPageMode)
    return
  end
  open_form(row.c)
end

local function add_row(list, row)
  local width = view.width - 2 * kMargin
  local entry = ui.list_entry(width, kRowH)
  if entry == nil then return nil end
  local name_w = width - 24
  local name = make_label(entry, name_w, row.name, kBody, 'left', 'top')
  if name ~= nil then name:place(12, 4) end
  -- **A row without a second line draws none**: an empty label must not paint anything, and the line below starts
  -- where the one of the name ends (docs/30).
  if row.note ~= nil and row.note ~= '' then
    local sub = make_label(entry, name_w, row.note, kSmall, 'left', 'top')
    if sub ~= nil then sub:place(12, 4 + line(kBody)) end
  end
  entry.on_click = function() open_row(row) end
  entry.on_focus = function(self, on)
    if not on then return end
    shape.focus = row.name
    save_state()
  end
  list:add(entry)
  return entry
end

local function rows_of_the_view()
  local out = {}
  if folder == '' then
    local tags = all_tags()
    for i = 1, #tags do
      local n = count_with(tags[i])
      out[#out + 1] = { kind = 'tag', name = tags[i], note = (n == 1) and '1 contact' or (n .. ' contacts') }
    end
    for i = 1, #contacts do
      if #contacts[i].tags == 0 then
        out[#out + 1] = { kind = 'contact', c = contacts[i], name = contacts[i].name, note = sub_text(contacts[i]) }
      end
    end
  else
    for i = 1, #contacts do
      if has_tag(contacts[i], folder) then
        out[#out + 1] = { kind = 'contact', c = contacts[i], name = contacts[i].name, note = sub_text(contacts[i]) }
      end
    end
  end
  return out
end

-- **The page of the list**: the header (the name of the open folder, the way-back button and the new-one button), the
-- line of the foot and the list, which is what takes what is left of the view (docs/30).
build_list = function()
  give_back()
  mode = 'list'
  ui.clear(15)

  local width = view.width - 2 * kMargin
  local frame = ui.panel(view.width, view.height, 'vertical')
  if frame == nil then return end
  frame.padding = kMargin
  frame.gap = 8
  screen = frame

  -- **The header: the way-back arrow at the left, the name of the folder and the plus at the right** (1.1.46): the way out of a
  -- folder is the chevron of the system and not a word, and what adds a card is the plus, which is the mark the agenda
  -- has just lit —two pages of the same system with the same two keys at the corners— (docs/30, docs/92). The
  -- arrow is only there when there is a folder to come out of, which is when the `Back` was there.
  local head = ui.panel(width, kButtonH, 'horizontal')
  local new_one, back_one = nil, nil
  if head ~= nil then
    head.gap = 8
    frame:add(head)
    local room = width
    if folder ~= '' then
      back_one = a_mark(head, kButtonH, 'back', function() go_to('') end)
      if back_one ~= nil then room = room - kButtonH - 8 end
    end
    -- **The title in the middle and the door at the right**: what is read is the name of the page and the button is what is done there, so
    -- the title goes after the arrow and the `+` at the right (docs/30, docs/92).
    make_label(head, room - kButtonH - 8, (folder == '') and 'Contacts' or folder, kBody, 'left', 'middle')
    -- **A new card from a folder already carries the tag of the folder**: it is the way a person adds the
    -- second contact of a tag, and making them write the name of the folder would be making them repeat what they have already said (docs/30).
    new_one = a_mark(head, kButtonH, 'plus', function() open_form(nil, (folder ~= '') and folder or nil) end, true)
  end

  status_label = make_label(frame, width, status, kSmall, 'left', 'middle')
  if status_label ~= nil then status_label.color = 8 end

  local rows = rows_of_the_view()
  if #rows == 0 then
    -- **The word says the mark**: the button of the new one no longer says `New`, so the line that names it says
    -- what is drawn (`+`) and not a word that is not on the page (docs/30, docs/92).
    local words = (folder == '') and 'No contacts yet. The + puts the first one.' or 'Nobody with this tag.'
    local empty = make_label(frame, width, words, kBody, 'left', 'top')
    ring = new_one
    if empty ~= nil then empty.weight = 1 end
  else
    the_list = ui.list(width, kRowH)
    if the_list == nil then
      console.print('contacts: there is no room for the list')
    else
      the_list.weight = 1
      the_list.row_height = kRowH
      frame:add(the_list)
      local controls = {}
      for i = 1, #rows do controls[i] = add_row(the_list, rows[i]) end
      -- **The page and the ring the block remembers** (docs/30): a page that no longer exists is lowered by the list itself, and
      -- a row that is no longer there is not a focus.
      if shape.page > 1 then the_list.page = shape.page end
      local wanted = nil
      for i = 1, #rows do
        if shape.focus ~= nil and rows[i].name == shape.focus then wanted = controls[i] end
      end
      ring = wanted or controls[1]
      shape.page = the_list.page
      the_list.on_page = function(self, now)
        shape.page = now
        save_state()
      end
      save_state()
    end
  end

  ui.root():add(frame)
  want_said = { { 'list', the_list }, { 'new', new_one, head }, { 'back', back_one, head } }
  if ring ~= nil then ui.focus(ring) end
end

go_to = function(where)
  folder = where
  shape.folder, shape.focus, shape.page = folder, nil, 1
  save_state()
  build_list()
  ui.present(kPageMode)
end

-- ================================================================ the form

local function add_phone_row(number)
  if form == nil or form.panel == nil then return nil end
  local width = view.width - 2 * kMargin
  local selector_w = 176
  local row = ui.panel(width, kFieldH, 'horizontal')
  if row == nil then return nil end
  row.gap = 8
  form.panel:add(row)

  local box = ui.textbox(width - kNameW - selector_w - 16, kFieldH)
  local sel = nil
  local one = { box = box, sel = sel, row = row }
  if box ~= nil then
    box.text = number or ''
    row:add(box)
    sel = ui.selector(selector_w, kFieldH)
    if sel ~= nil then
      sel.label = 'Kind'
      sel.items = kPhoneTypes
      sel.index = 1
      sel.empty = '-'
      row:add(sel)
      sel.on_open = function(self) ask_the_kind(self) end
    end
    one.sel = sel
    -- **A phone that is filled asks for another empty one** (the owner): the new row is made here and not in the loop because the band
    -- of the keyboard has the app in pause, so a wish that waited for the turn would not arrive until the person closed the
    -- keyboard (docs/30, docs/90).
    box.on_change = function(self, text)
      if form == nil then return end
      if text:match('%S') == nil then return end
      if one ~= form.phones[#form.phones] then return end
      if #form.phones >= kPhoneRows then return end
      local made = add_phone_row('')
      -- **The new row is said when the panel has placed it** (docs/45): the loop of the app is in pause while the band is
      -- up, so the number of rows is said when the person closes the keyboard and the turn comes back.
      want_said = { { 'phone' .. #form.phones, made.box, made.row } }
      ui.present(kCheapMode)
    end
  end
  form.phones[#form.phones + 1] = one
  return one
end

-- **The drop-down of the kind of a phone**: the field is a door and the card is the system's (`ui.picker`), and the card
-- opens in the next turn because the system has just written the field after the hook (docs/30).
ask_the_kind = function(sel)
  asking = function()
    local width = view.width - 2 * kMargin
    local height = math.min(line(kBody) * 9, view.height - 2 * kMargin)
    local card = ui.picker(width, height)
    if card == nil then return end
    card.title = 'Kind'
    card.items = kPhoneTypes
    card.index = sel.index
    card.on_pick = function(self, index)
      taking = function()
        card:release()
        picker = nil
        sel.index = index
        sel.choosing = false
        ui.focus(sel)
        ui.present(kCheapMode)
        -- **And the touch that has chosen must not close anything else**: the queue of gestures is emptied or the first gesture after it would close
        -- a card that is no longer there (docs/30).
        while touch.gesture() do end
      end
    end
    card:place(kMargin, (view.height - height) // 2)
    ui.focus(card)
    picker = card
    ui.present(kPageMode)
    while touch.gesture() do end
  end
end

local function a_field(parent, width, text, value)
  local row = ui.panel(width, kFieldH, 'horizontal')
  if row == nil then return nil end
  row.gap = 8
  parent:add(row)
  make_label(row, kNameW, text, kSmall, 'left', 'middle')
  local box = ui.textbox(width - kNameW - 8, kFieldH)
  if box == nil then return nil end
  box.text = value or ''
  row:add(box)
  return box, row
end

open_form = function(c, prefill_tag)
  console.print('contacts: form ' .. ((c ~= nil) and c.name or 'new'))
  give_back()
  mode = 'form'
  ui.clear(15)

  local width = view.width - 2 * kMargin
  -- **What is written lives in the form and not on the disk until `Save` is pressed**: a page that saved at every letter would be a
  -- card that is written forty times for one name (docs/30, docs/70).
  form = { file = (c ~= nil) and c.file or nil, phones = {} }

  local frame = ui.panel(view.width, view.height, 'vertical')
  if frame == nil then return end
  frame.padding = kMargin
  frame.gap = 8
  screen = frame
  form.panel = frame

  -- **The card also goes back through the top corner** (1.1.46): the `Back` key of the foot of this page was one more word
  -- under the fields, and the way back is the arrow of the system at the left of the title, as in the list and as in the agenda
  -- (docs/30, docs/92).
  local head = ui.panel(width, kButtonH, 'horizontal')
  if head ~= nil then
    head.gap = 8
    frame:add(head)
    local room = width
    local back = a_mark(head, kButtonH, 'back', function() go_to(folder) end)
    if back ~= nil then room = room - kButtonH - 8 end
    make_label(head, room, (c == nil) and 'New contact' or c.name, kBody, 'left', 'middle')
  else
    make_label(frame, width, (c == nil) and 'New contact' or c.name, kBody, 'left', 'middle')
  end

  form.name, form.name_row = a_field(frame, width, 'Name', (c ~= nil) and c.name or '')
  local first = (c ~= nil and c.phones[1] ~= nil) and c.phones[1].number or ''
  add_phone_row(first)
  local rows_of_phones = (c ~= nil) and #c.phones or 0
  if rows_of_phones >= 1 and form.phones[1] ~= nil and form.phones[1].sel ~= nil then
    form.phones[1].sel.index = index_of_type(c.phones[1].type)
  end
  for i = 2, math.min(rows_of_phones, kPhoneRows - 1) do
    add_phone_row(c.phones[i].number)
    local one = form.phones[#form.phones]
    if one ~= nil and one.sel ~= nil then one.sel.index = index_of_type(c.phones[i].type) end
  end
  -- **There is always an empty row below the last one that has a number**: it is what makes a person see where to write the
  -- second phone without asking for it (the owner: *«every time a phone is filled it puts another empty one»*).
  if #form.phones < kPhoneRows then add_phone_row('') end

  form.email, form.email_row = a_field(frame, width, 'Email', (c ~= nil) and c.email or '')
  form.address, form.address_row = a_field(frame, width, 'Address', (c ~= nil) and c.address or '')
  form.town, form.town_row = a_field(frame, width, 'Town', (c ~= nil) and c.town or '')
  local tags = ''
  if c ~= nil then tags = table.concat(c.tags, ', ') end
  if (tags == '') and prefill_tag ~= nil then tags = prefill_tag end
  form.tags, form.tags_row = a_field(frame, width, 'Tags', tags)

  local buttons = ui.panel(width, kButtonH, 'horizontal')
  form.buttons = buttons
  if buttons ~= nil then
    buttons.gap = 8
    frame:add(buttons)
    -- **The foot keeps what is done with the card**: `Delete` when there is a card on the disk and `Save`, which is the door the
    -- page expects; the return is already above (docs/30, docs/92).
    local room = width
    if c ~= nil then
      local wipe = a_button(buttons, 104, 'Delete', function() ask_delete() end)
      if wipe ~= nil then room = room - 112 end
    end
    form.save = a_button(buttons, room, 'Save', function() save_form() end, true)
  end

  status_label = make_label(frame, width, status, kSmall, 'left', 'middle')
  if status_label ~= nil then status_label.color = 8 end

  ui.root():add(frame)
  local said = { { 'name', form.name, form.name_row } }
  for i = 1, #form.phones do
    local one = form.phones[i]
    said[#said + 1] = { 'phone' .. i, one.box, one.row }
    said[#said + 1] = { 'kind' .. i, one.sel, one.row }
  end
  said[#said + 1] = { 'email', form.email, form.email_row }
  said[#said + 1] = { 'address', form.address, form.address_row }
  said[#said + 1] = { 'town', form.town, form.town_row }
  said[#said + 1] = { 'tags', form.tags, form.tags_row }
  said[#said + 1] = { 'save', form.save, form.buttons }
  want_said = said
  if want_save then
    -- **In the next turn**, when the page has already been drawn and the geometry has been said: the same order as a finger that presses.
    want_save = false
    saving_next = true
  end
  if form.name ~= nil then ui.focus(form.name) end
end

-- **The name of a kind of phone is in the list and in the file**, and the number of the field is the position: a kind the file
-- said and the list did not have cannot be chosen and the field must say the first one.
index_of_type = function(kind)
  for i = 1, #kPhoneTypes do
    if kPhoneTypes[i]:lower() == tostring(kind):lower() then return i end
  end
  return 1
end

save_form = function()
  if form == nil then return end
  local name = (form.name ~= nil) and (form.name.text or '') or ''
  name = name:gsub('^%s+', ''):gsub('%s+$', '')
  if name == '' then
    say('A contact needs a name.')
    ui.present(kCheapMode)
    return
  end
  local c = {
    file = form.file,
    name = name,
    email = (form.email ~= nil) and (form.email.text or '') or '',
    address = (form.address ~= nil) and (form.address.text or '') or '',
    town = (form.town ~= nil) and (form.town.text or '') or '',
    phones = {},
    tags = split_tags((form.tags ~= nil) and (form.tags.text or '') or ''),
  }
  for i = 1, #form.phones do
    local one = form.phones[i]
    local number = (one.box ~= nil) and (one.box.text or '') or ''
    number = number:gsub('^%s+', ''):gsub('%s+$', '')
    if number ~= '' then
      local kind = kPhoneTypes[1]
      if one.sel ~= nil and one.sel.index > 0 then kind = kPhoneTypes[one.sel.index] end
      c.phones[#c.phones + 1] = { type = kind, number = number }
    end
  end
  local file, why = save_one(c)
  if file == nil then
    console.print('contacts: the disk did not take it: ' .. tostring(why))
    say('The disk did not take it: ' .. tostring(why))
    ui.present(kCheapMode)
    return
  end
  load_all()
  console.print('contacts: saved ' .. file)
  say('Saved ' .. c.name)
  form = nil
  go_to(folder)
end

ask_delete = function()
  if form == nil or form.file == nil then return end
  local who = form.file
  local name = (form.name ~= nil) and (form.name.text or '') or who
  local card = ui.dialog(math.min(view.width - 2 * kMargin, 460), 260)
  if card == nil then return end
  card.title = 'Delete ' .. name .. '?'
  card.text = 'The file ' .. who .. ' goes, and it cannot be undone.'
  card.accept = 'Delete'
  card.cancel = 'Keep'
  card.emphasis = 1
  card:place(kMargin, (view.height - 260) // 2)
  card.on_accept = function(self)
    taking = function()
      self:release()
      local gone = fs.remove(the_dir() .. '/' .. who)
      if gone then
        console.print('contacts: deleted ' .. who)
        load_all()
        say('Deleted ' .. name)
        form = nil
        go_to(folder)
      else
        say('The disk did not let ' .. who .. ' go')
        ui.present(kCheapMode)
      end
    end
  end
  card.on_cancel = function(self)
    taking = function()
      self:release()
      ui.present(kCheapMode)
    end
  end
  ui.root():add(card)
  ui.focus(card)
  ui.present(kPageMode)
end

-- ================================================================ the loading page

local function build_loading()
  give_back()
  mode = 'loading'
  ui.clear(15)
  local width = view.width - 2 * kMargin
  local frame = ui.panel(view.width, view.height, 'vertical')
  if frame == nil then return end
  frame.padding = kMargin
  frame.gap = 12
  screen = frame
  make_label(frame, width, 'Contacts', kBody, 'left', 'middle')
  progress = { names = {}, at = 1, total = 0 }
  progress.label = make_label(frame, width, 'Reading the contacts...', kBody, 'left', 'middle')
  progress.bar = ui.progress(width, 20)
  if progress.bar ~= nil then
    progress.bar.value = -1
    frame:add(progress.bar)
  end
  ui.root():add(frame)
end

-- **The files are read two by two per turn**: forty files inside the first turn would be an app that has not drawn
-- anything until the end, and the loading page is precisely what says the work is being done (docs/30, docs/45).
read_a_few = function()
  if progress == nil then return end
  local last = math.min(progress.at + kReadPerTurn - 1, progress.total)
  for i = progress.at, last do
    local name = progress.names[i]
    local text = fs.read(the_dir() .. '/' .. name)
    local one = (text ~= nil) and from_json(text, name) or nil
    if one ~= nil then contacts[#contacts + 1] = one end
  end
  progress.at = last + 1
  if progress.label ~= nil then
    progress.label.text = string.format('Reading the contacts... %d/%d', math.min(progress.at - 1, progress.total),
                                        progress.total)
  end
  if progress.bar ~= nil and progress.total > 0 then
    progress.bar.value = math.floor((progress.at - 1) * 100 / progress.total)
  end
  ui.present(kCheapMode)
  if progress.at > progress.total then
    sort_contacts()
    progress = nil
    build_list()
    ui.present(kPageMode)
  end
end

-- **Reading the whole disk again**, which is what `Save` and a deletion do: the list is always what is on the disk.
load_all = function()
  contacts = {}
  local dir = ensure_dir()
  local names = {}
  local list = fs.list(dir)
  if list ~= nil then
    for i = 1, #list do
      local one = list[i]
      if one.type == 'file' and tostring(one.name):sub(-5) == '.json' then names[#names + 1] = one.name end
    end
  end
  for i = 1, #names do
    local text = fs.read(dir .. '/' .. names[i])
    local one = (text ~= nil) and from_json(text, names[i]) or nil
    if one ~= nil then contacts[#contacts + 1] = one end
  end
  sort_contacts()
end

-- ================================================================ the app

-- **What the system says when the view changes size** (a rotation, or the band of the keyboard coming in): the list is
-- made again and the form **is not** —the fields are in the hands of a person and turning them over in the middle of a word is losing
-- what has been written— (docs/30, docs/90).
function on_resize(width, height)
  view = { width = width, height = height }
  if mode == 'list' then
    build_list()
    ui.present(kPageMode)
  elseif mode == 'loading' then
    build_loading()
    ui.present(kPageMode)
  end
end

-- **The view where the person was** (docs/30): the folder and the page, and a folder that is no longer there goes back to the root.
do
  local was = load_state()
  if was ~= nil then
    if was.folder ~= nil then shape.folder = unescape(was.folder) end
    if was.focus ~= nil and was.focus ~= '' then shape.focus = unescape(was.focus) end
    local saved_page = tonumber(was.page)
    if saved_page ~= nil then shape.page = math.max(1, math.floor(saved_page)) end
    folder = shape.folder or ''
  end
end

build_loading()
ui.present(kPageMode)
do
  local dir = ensure_dir()
  local list = fs.list(dir)
  if list ~= nil then
    for i = 1, #list do
      local one = list[i]
      if one.type == 'file' and tostring(one.name):sub(-5) == '.json' then
        progress.names[#progress.names + 1] = one.name
      end
    end
  end
  progress.total = #progress.names
end
console.print(string.format('contacts: %d file(s) in %s', progress.total, the_dir()))

-- **The verb of a test opens a card by its name** (`form=Pere`): the list is built and the page the case wants is the one
-- a finger would open, so what is tested is the same path and not a second way of saving (docs/45, docs/85).
if want_form ~= nil then
  while progress ~= nil do
    read_a_few()
    sys.delay(10):await()
  end
  for i = 1, #contacts do
    if contacts[i].name:lower():sub(1, #want_form) == want_form:lower() then
      open_form(contacts[i])
      break
    end
  end
end

while true do
  -- **What a card has asked for, in the next turn** (docs/30): read, close and then do.
  if taking ~= nil then
    local doing = taking
    taking = nil
    doing()
  end
  if asking ~= nil then
    local doing = asking
    asking = nil
    sys.delay(300):await()
    doing()
  end

  local now = ui.caps()
  if now.width ~= view.width or now.height ~= view.height then
    view = now
    if mode == 'list' then
      build_list()
      ui.present(kPageMode)
    elseif mode == 'loading' then
      build_loading()
      ui.present(kPageMode)
    end
  end

  say_what_was_asked()

  if saving_next and form ~= nil then
    saving_next = false
    save_form()
  end

  if progress ~= nil then
    read_a_few()
  else
    -- **A touch outside the card of the drop-down is its way out without choosing** (docs/30): the card is the system's and
    -- the fingers that fall outside it are read here.
    local gesture = touch.gesture()
    while gesture do
      if picker ~= nil then
        picker:release()
        picker = nil
        ui.present(kCheapMode)
      end
      gesture = touch.gesture()
    end
  end

  sys.delay(20):await()
end
