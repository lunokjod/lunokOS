--  lunokOS :: apps/shell/shell.lua
--
--  The shell of the system in the glass, with tabs.
--
--  **The page is a terminal and its menus are the system's** (0.189.29, the owner: *«The lua Shell app has no
--  contextual menus, and it has to be with contextual menus like the editor. You have made a mess with buttons and extra views. Always
--  use UIControls when you can»*): a `ui.menu_bar` on top with **File** and **Commands**, a `ui.tabs` under it, the terminal in
--  the rest of the page and a card of the system when a name is asked for. **There is no page of the app behind a button
--  any more**: what a menu of the system can do, a menu of the system does (docs/30, docs/90).
--
--  **And the list of commands goes by themes** (the owner: *«The contextual menu: File and Commands, if the list of commands does not
--  fit, organise it by themes in submenus»*): `sys.commands()` answers **fifty** words and a menu of this system holds
--  twelve, so `Commands` offers the themes —Files, Disk, Apps, System, Power, Time, Network, Hardware— and a finger on one
--  of them opens a `ui.menu` with the words of that theme. A word is **put on the line of the prompt and not sent**: the
--  person still presses Enter, which is what makes the list a help and not a launcher (docs/30).
--
--  **Every tab is a session of the shell and nothing else** (docs/30, "A session of the shell"): this app never reads a line
--  of its own, it writes what a person types on the last line of the box to `session.stdin` and prints what the session
--  answers from `session.stdout` and `session.stderr`.
--
--  **And the box is a page you write on, not a page you read** (0.189.29, the owner: *«The keyboard does not work on it
--  either, I press on the cursor and it does not unfold»*): the box used to be `readonly` while the caret was not on the line of
--  the prompt, and the system asks that field **at the moment of the tap** —so the tap that moved the caret into the line
--  was a tap on a box that took no keys, and the band never came up—. The box takes keys always and a key that lands
--  before the prompt is put back by `on_the_line`, which is the same rule said where it can be obeyed (docs/30, docs/90).
--
--  **And the ink is the right one** (the owner: *«The app has to refresh as little as possible. Only the affected areas and with
--  the right ink quality (the one that is right and necessary to cover what is there)»*): the controls are made **once** and moved
--  when the view changes, so nothing is released and painted again on a turn; a line that arrives is a `du` of the box —
--  the pass that writes over what is there without flashing— and a page that has not changed pays no ink at all
--  (docs/30, docs/50).
--
--  **And the sessions can be named and the last one cannot be closed** (the owner: *«The Shell app can open new sessions and
--  give a name (long tap on the tab) to the session. It can close them all but the last one»*): a long press on a tab asks
--  the name with a card, `File -> Close session` and `Close others` are there, and with one tab the strip carries **no
--  cross at all** (`closeable` is false) because a page with no session is a page with nowhere to write (docs/30).

local view = ui.caps()

--  The sizes of the paper: the line of a face of `line_px` pixels, as every app of this system does it, because the step of
--  the face is not 1.
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step < 1 then step = 1 end
  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end
  return scale
end

local kBody = scale_for(43)
--  **The small face of the notes**: the reason a system door gave is a sentence of one line and the face of the body cuts it in
--  the middle (0.192.41, docs/92).
local kSmall = scale_for(26)

local function line(scale)
  local step = ui.line_height(1)
  --  **A step of zero is not a page of zero pixels** (0.189.9): Eleven is the step of the bold face of the disk, and it
  --  is only the floor for an answer that has not arrived (docs/30, docs/92).
  if step < 1 then step = 11 end
  return scale * step
end

--  **The letters of a terminal are a fixed size and a small one** (0.164.1, the owner: *«put a fixed and smaller
--  type»*): a page of sixty columns is a page of sixty columns, and this one is dense on purpose (docs/30, docs/92).
local kTerminal = 3

--  **The prompt is the app's and not the session's** (0.164.1): a session of the shell has no prompt and no echo —a pipe is not a
--  terminal— so the page writes both (docs/30).
local kPrompt = '> '

local kMargin = 12
--  **Eight tabs is what the control knows how to draw** (`ui.tabs`, docs/30): a ninth one would be a tab nobody can read.
local kTabCap = 8
--  **A tap is long from half a second on**: the press that a finger makes to type is not a press to name a tab.

--  The tabs of the page: each one keeps the session and the text it has printed.
local tabs = {}
local current = 0
local opened = 0

--  **The block of `state`** (0.189.12, and this app is the second one that has it): what is kept is the shape of the view —
--  the titles, the tab in front and **the last lines of each terminal**— because the owner asked for exactly that: *«it has
--  to use the "state" session to save the logs of the open terminals (last lines), the titles, which tab
--  was active… to recover the state when the app starts again»*. **The session itself does not come back** —a session
--  of the shell is a pipe and a pipe of a dead app is a pipe of nobody— so the page comes back with new sessions and the
--  lines of before as their history, which is what a person reads (docs/30, docs/45).
local kStateBytes = 4096   -- this page's view **is** text, so it is the one app whose block is bigger than a kilobyte
local kLayout = 'v1'       -- v1: the tab in front, how many there are, and a title and a tail per tab
local kTailBytes = 900     -- the last lines of a terminal that come back: fourteen lines of a shell of this face

local state = nil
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
  --  **A Lua pattern does not escape with a backslash** —`%` is its escape— so one `\\` in the literal is one backslash in
  --  the text, and `\\(.)` would be asking for two of them (docs/30).
  return (text:gsub('\\(.)', function(c) return (c == 'n') and '\n' or c end))
end

local function save_state(now)
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'focus', 'page', 'tab', 'scroll', 'marked', 'tabs' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. tostring(now[key]) end
  end
  for name, value in pairs(now.text or {}) do
    lines[#lines + 1] = 'text:' .. name .. '=' .. escape(value)
  end
  local body = table.concat(lines, '\n')
  if #body > kStateBytes then return false end
  block:clear()
  block:write(0, body)
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  -- **The block is one thousand and twenty-four bytes and what is written into it is shorter** (0.189.52): what is behind it is
  -- the zero with which the kernel made the block, and a line with zeros behind it is not a value —`tonumber` takes
  -- `nil` out of it and a name stops being the name—, so the text ends at the first zero mark (docs/30).
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now = { text = {} }
  local first = true
  for one in body:gmatch('[^\n]+') do
    if first then
      first = false
      if one ~= kLayout then return nil end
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

--  **The last lines of a terminal**, which is what comes back: the tail is counted in bytes from the end and cut at the
--  first newline, so a history is whole lines and never half a word (docs/30).
local function tail_of(text, budget)
  if text == nil or text == '' or budget == nil or budget <= 0 then return '' end
  if #text <= budget then return text end
  local cut = #text - budget
  local start = text:find('\n', cut, true)
  if start == nil then return text:sub(cut + 1) end
  return text:sub(start + 1)
end

--  **What the page is now**, said in the block: the tab in front, how many there are, and the title and the tail of every terminal.
--  **The tail is shared out among the tabs**: the block is four kilobytes and a page of eight sessions is eight tails, so
--  a tail is shorter when there are more of them and no tab is left out of the state (docs/30, docs/75).
local function keep_the_shape()
  local text = {}
  local budget = (kStateBytes - 200) // math.max(1, #tabs)
  if budget > kTailBytes then budget = kTailBytes end
  for i = 1, #tabs do
    text['t' .. i] = tabs[i].title
    text['l' .. i] = tail_of(tabs[i].text, budget)
  end
  save_state({ tab = current, tabs = #tabs, text = text })
end

local function labels()
  local out = {}
  for i = 1, #tabs do out[i] = tabs[i].title end
  return out
end

--  The controls of the page, made once (see the header): the bar, the strip, the terminal and the card of a name.
local bar, strip, box
local create, layout         -- the page and where its controls are, made below and asked for by the question of a name
local bar_tall = false       -- the bar takes the page's height while a menu hangs from it (docs/30)
local theme, theme_at          -- the menu of a theme, while it is open and where it is
local card, card_sheet, card_title, card_note, card_field, card_ok, card_cancel
local asking = 0               -- the tab a name is being asked for, or 0
local want_the_name = 0        -- the tab the loop has to open the question for, and 0 when there is none
local kb = nil                 -- the band of the system, asked for when the card needs it
--  The hook of the line: written below, and called by the box that `create()` makes.
local on_the_line
--  The value the line writes while the box's text is being put back, so a change the page made is not read as a change of
--  the person (docs/30).
local writing = false
--  **The menus of the bar, made when the page asks for them**: the bar knows how many closes can be offered, and what
--  depends on the page is said again when the page changes (docs/30).
local the_menus
--  **The card of a theme** is closed from inside its own `on_pick`, so it is said before opening it (docs/30).
local close_the_theme

--  What the box says for a tab: its text, the prompt and the line a person is writing.
local function the_page_of(tab)
  return (tab.text or '') .. kPrompt .. (tab.typed or '')
end

local function show(index)
  if #tabs == 0 then
    current = 0
    if strip ~= nil then strip.index = 0 end
    if box ~= nil then
      box.text = kPrompt
      box.cursor = #box.text
    end
    return
  end
  if index < 1 then index = 1 end
  if index > #tabs then index = #tabs end
  current = index
  if strip ~= nil then strip.index = index end
  --  **What is being written belongs to the tab and not to the box** (0.189.9): the box is one control and the tabs are
  --  several sessions, so the line a person is writing lives in the tab and the box is composed from it (docs/30).
  if box ~= nil then
    box.text = the_page_of(tabs[index])
    box.cursor = #box.text
    box.top = -1
  end
  keep_the_shape()
end

--  **The last one cannot be closed** (the owner: *«It can close them all but the last one»*): a page with no session has nowhere
--  to write, and the strip says so before the finger: `closeable` is false while there is one tab and the cross is not
--  drawn at all (docs/30).
local function keep_the_strip()
  if strip == nil then return end
  strip.closeable = (#tabs > 1)
  strip.items = labels()
  --  **And the bar knows whether the doors of closing can be made**: a `File` with `Close session` on a page of one session is a
  --  menu that offers what the page refuses (docs/30).
  if bar ~= nil then bar.items = the_menus() end
end

--  **A session more, on the page and in the strip** (0.189.29): a tab carries a name from the moment it is born —`Shell 3`
--  and not a number nobody reads— and the name is the person's to change with a long press (docs/30).
local function new_tab(title, history)
  if #tabs >= kTabCap then
    console.print('shell: the strip holds ' .. kTabCap .. ' sessions')
    return
  end
  local session, why = sys.shell()
  if session == nil then
    --  **The reason and not the table** (0.192.41): the system says what went wrong with a table `{code, message}` and `tostring` of
    --  it is `table: 0x…`, which says nothing to the person reading it. This board holds three sessions at a time
    --  (`kMaxSessions` of the kernel), and that is the answer the fourth one gets (docs/30, docs/70).
    local said = (type(why) == 'table') and tostring(why.message or why.code or '') or tostring(why)
    console.print('shell: no session: ' .. said)
    return false, said
  end
  opened = opened + 1
  tabs[#tabs + 1] = {
    session = session,
    text = history or '',
    typed = '',
    title = (title ~= nil and title ~= '') and title or ('Shell ' .. opened),
  }
  keep_the_strip()
  show(#tabs)
  ui.present()
  return true
end

local function drop(index)
  local tab = tabs[index]
  if tab == nil then return end
  if #tabs <= 1 then
    console.print('shell: the last session stays')
    return
  end
  --  **The app frees what the tab held**: the cross is a promise to the session, and a tab that goes away with the session
  --  open leaves it for nobody (docs/30).
  if tab.session ~= nil then tab.session:close() end
  table.remove(tabs, index)
  keep_the_strip()
  show(math.min(index, #tabs))
  ui.present()
end

local function drop_others()
  if #tabs <= 1 then return end
  local kept = tabs[current]
  for i = #tabs, 1, -1 do
    if tabs[i] ~= kept then
      if tabs[i].session ~= nil then tabs[i].session:close() end
      table.remove(tabs, i)
    end
  end
  keep_the_strip()
  show(1)
  ui.present()
end

-- ------------------------------------------------------------------ the menus

--  **The commands by themes** (the owner: *«if the list of commands does not fit, organise it by themes in submenus»*): the
--  bar holds five titles and sixteen entries and a `ui.menu` holds twelve, so the list of the prompt is offered as
--  **themes in the bar** and the words of a theme in a card under it. A word the table does not know is not lost: it goes
--  to `Other`, which is the theme of what this page has not been told about yet (docs/30).
-- **The themes, and every command of the prompt in one** (0.192.91, the owner: *«Information is missing in this help… go over all the commands
-- in case you have left something out»*): the menu was built with words that no hand of the shell answers —`cd`, `pwd`, `rm`, `mkdir`,
-- `free`, `fonts`, `keys`, `battery`, `tz`, `date`, `imu`, `touch`…, which are apps— and the ones that are (`bt`, `gps`,
-- `http`, `screenshot`, `rotate`, `power`, `load`, `heapguard`, `open`…) were missing, so half a menu opened a command that does not exist and
-- the other half fell to `Other`. The list above —`sys.commands()`, the one of `help`— is the one that rules: **every name of it is in a theme and no
-- theme has a name that is not in it** (docs/30, docs/45).
local themes = {
  { title = 'Files', words = { 'cat', 'ls', 'hexdump', 'open' } },
  { title = 'Disk', words = { 'mounts', 'mem', 'sessions', 'stats', 'clear' } },
  { title = 'Apps', words = { 'apps', 'run', 'kill', 'home', 'repo', 'lua', 'version' } },
  { title = 'Screen', words = { 'panel', 'rotate', 'screenshot', 'splash', 'ansi', 'terminal', 'verbose' } },
  { title = 'System', words = { 'caps', 'cfg', 'log', 'help', '?', 'button', 'heapguard', 'load', 'exit', 'logout' } },
  { title = 'Power', words = { 'poweroff', 'deepsleep', 'reboot', 'sleep', 'power', 'led' } },
  { title = 'Time', words = { 'alarm', 'ntp' } },
  { title = 'Network', words = { 'wifi', 'provision', 'http' } },
  { title = 'Radio', words = { 'bt', 'gps', 'serial' } },
}

--  **The theme of a word**, and the words no theme names: a command the kernel adds tomorrow is in the list of the door
--  and not in this table, and hiding it would be the one way a person cannot find it (docs/30).
local function theme_of(word)
  for i = 1, #themes do
    for j = 1, #themes[i].words do
      if themes[i].words[j] == word then return i end
    end
  end
  return 0
end

local function the_orphans()
  local names = sys.commands()
  local out = {}
  if names == nil then return out end
  for i = 1, #names do
    if theme_of(names[i]) == 0 then out[#out + 1] = names[i] end
  end
  return out
end

--  **The bar**: `File` are the doors of a session and `Commands` the themes of the prompt (docs/30, docs/90).
the_menus = function()
  local words = {}
  for i = 1, #themes do words[#words + 1] = { label = themes[i].title } end
  local orphans = the_orphans()
  if #orphans > 0 then words[#words + 1] = { label = 'Other' } end
  return {
    { title = 'File', items = {
      { label = 'New session' },
      { label = 'Rename session' },
      '-',
      { label = 'Close session', enabled = (#tabs > 1) },
      { label = 'Close others', enabled = (#tabs > 1) },
    } },
    { title = 'Commands', items = words },
  }
end

--  **What the bar chooses**: the system has already folded the menu, so this reads the numbers and does the thing in the
--  same turn —a menu of the system is not a page of the app and there is nothing to release (docs/30, docs/90).
local function open_theme(index)
  local words
  if index <= #themes then
    words = themes[index].words
  else
    words = the_orphans()
  end
  if #words == 0 then return end
  -- **The card is measured with the words it has to carry and not with a number written here** (11/12, found on the glass): the card
  -- of a theme showed `cat h… C…` because the app asked for a height of its own arithmetic —a line of text plus ten— and the
  -- system puts a floor of fifty-two pixels on a row and a band of title on top, so two rows fitted and
  -- the control shared out five words in three columns and cut them. The height is the one of the rows the control will draw and
  -- the width the one of the longest word, which is what makes a word never be cut (docs/30, docs/90).
  local widest = ui.text_width('Cancel', kBody)
  for i = 1, #words do
    local one = ui.text_width(words[i], kBody)
    if one > widest then widest = one end
  end
  local w = math.min(view.width - 2 * kMargin, widest + 2 * 16 + 2 * 3 + 16)
  -- **The row of a card is the system's type plus twenty, and never less than fifty-two** (docs/90): the number is asked
  -- and not written here, because the face of the disk makes a line of eleven pixels per step and the five by seven one makes seven, so
  -- the same app wants a different card on each band if the size is copied by hand.
  local row = math.max(ui.line_height(kBody) + 20, 52)
  local h = (#words + 1) * row + 2 * 16 + 4 + ui.line_height(kBody) + 12 + 16
  if h > view.height - 2 * kMargin then h = view.height - 2 * kMargin end
  theme = ui.menu(w, h)
  if theme == nil then return end
  local items = {}
  for i = 1, #words do items[#items + 1] = words[i] end
  items[#items + 1] = 'Cancel'
  theme.items = items
  theme.title = (index <= #themes) and themes[index].title or 'Other'
  theme.scale = kBody
  theme_at = { x = (view.width - w) // 2, y = kMargin + line(kBody) + 12 }
  theme:place(theme_at.x, theme_at.y)
  theme.on_pick = function(self, picked)
    local word = words[picked]
    close_the_theme()
    if word ~= nil then insert_command(word) end
  end
  -- **The menu of the bar is folded by the system when the finger falls outside** (0.192.39), and here the app forgets what it had in its hand (docs/90).
  theme.on_cancel = function() close_the_theme() end
  ui.present()
end

close_the_theme = function()
  if theme == nil then return end
  theme:release()
  theme, theme_at = nil, nil
  ui.present()
end

--  **The word goes to the line of the prompt** and the caret stays behind it: exactly what a person would have typed, with the
--  Enter still to be pressed (docs/30).
function insert_command(word)
  local tab = tabs[current]
  if tab == nil or word == nil then return end
  tab.typed = (tab.typed or '') .. word
  show(current)
  if box ~= nil then
    box.text = the_page_of(tab)
    box.cursor = #box.text
    box.top = -1
  end
  ui.present('du')
end

--  **The question of the name is a whole view** (0.192.41, the owner: *«The session name modal when doing File->New session in
--  the Shell app is very small and the controls inside cannot be seen. It cannot be used. Make it in a new view, as we did with
--  Files»*): a card of four controls in the middle of the glass was a card with one line of title, one box of one line and two
--  buttons that did not fit —and the band of the keyboard took the bottom where it was sitting—, so the question is a page of
--  its own now: the terminal, the tabs and the bar are given back, a sheet of paper covers the glass, and the name is asked
--  with the room of the whole page (docs/30, docs/90).
local function place_the_card()
  if card == nil then return end
  if card_sheet ~= nil then
    card_sheet:resize(view.width, view.height)
    card_sheet:place(0, 0)
  end
  card:resize(view.width - 2 * kMargin, view.height - 2 * kMargin)
  card:place(kMargin, kMargin)
end

--  **The controls of the page are given back to the system while the question is open**: a page under a question is a page that the
--  terminal paints over it (its paper is black) and a finger that lands on the rows of the question can reach it. Nothing of
--  it is lost —the tabs hold their text and `create()` builds it again— and the view the question takes is the whole glass
--  (docs/30, docs/90).
local function hide_the_page()
  --  **The drop-down of a theme goes too**: it is a `ui.menu` over this page and it would be a menu over the question
  --  (docs/30, docs/90).
  if theme ~= nil then theme:release() end
  theme, theme_at = nil, nil
  if bar ~= nil then bar:release() end
  if strip ~= nil then strip:release() end
  if box ~= nil then box:release() end
  bar, strip, box = nil, nil, nil
  bar_tall = false
end

local function show_the_page()
  if not create() then return end
  --  **The text of the tab goes back to the new box**: `create()` makes an empty box and the lines a session printed live in
  --  the tab, so the page is written again from it —the same call the start of the app makes— (docs/30, docs/90).
  show(current)
  layout()
  --  **The ring goes back to the line**: the box takes the ring and asks for the band the way it does on every tap, because a
  --  person who has just answered a question about this session is a person about to write in it (docs/30, docs/90).
  if box ~= nil then ui.focus(box) end
  ui.present()
end

local function close_the_card()
  if card == nil then return end
  if kb ~= nil then kb:hide() end
  card:release()
  if card_sheet ~= nil then card_sheet:release() end
  card, card_sheet, card_title, card_note, card_field, card_ok, card_cancel = nil, nil, nil, nil, nil, nil, nil
  show_the_page()
  asking = 0
end

--  **The view of the question**: the sheet of paper, the title, the field of the name as long as the page and the two doors. The
--  sheet is a `ui.label` and not the `background` of the panel, because a panel does not paint its background —it is the room
--  that arranges what it holds— (docs/92, docs/30).
local function open_the_name_card(index)
  --  **`index < 0` means a new session** (0.192.41): the question is the same —a name and two doors— and what changes is
  --  where the answer goes: the title of a tab that is already there, or the tab that is made when the name arrives (docs/30).
  local tab = (index > 0) and tabs[index] or nil
  if index > 0 and tab == nil then return end
  asking = index
  hide_the_page()
  view = ui.caps()
  local width = view.width - 2 * kMargin
  card_sheet = ui.label(view.width, view.height)
  if card_sheet == nil then
    asking = 0
    show_the_page()
    return
  end
  card_sheet.background = 15
  card_sheet.color = 15
  card_sheet.text = ''
  card = ui.panel(width, view.height - 2 * kMargin)
  if card == nil then
    asking = 0
    close_the_card()
    return
  end
  card.padding = 24
  card.gap = 18
  --  **The question is a card for the system**: the finger only sees it while it is up, and the box of the page under it
  --  keeps its cursor quiet (docs/30, docs/90).
  card.modal = true

  card_title = ui.label(width - 48, ui.line_height(kBody) + 6)
  if card_title ~= nil then
    card_title.text = 'Name of the session'
    card_title.scale = kBody
    card_title.align = 'left'
    card:add(card_title)
  end
  card_field = ui.textbox(width - 48, ui.line_height(kBody) + 16)
  if card_field ~= nil then
    card_field.text = (tab ~= nil) and tab.title or ('Shell ' .. (opened + 1))
    card_field.cursor = #card_field.text
    card_field.scale = kBody
    card_field.keyboard = 'alpha'
    card:add(card_field)
  end
  --  **What the system answers is said here and not in the title** (0.192.41): the title is the question and it stays where it is; a
  --  reason of one line said in the title was a sentence cut in the middle (*«there is already a se…»*), and the small face is
  --  what makes a whole reason fit (docs/30, docs/92).
  card_note = ui.label(width - 48, ui.line_height(kSmall) + 6)
  if card_note ~= nil then
    card_note.text = ''
    card_note.scale = kSmall
    card_note.align = 'left'
    card_note.background = 15
    card:add(card_note)
  end
  local buttons = ui.panel(width - 48, line(kBody) + 24, 'horizontal')
  if buttons ~= nil then
    buttons.gap = 24
    card:add(buttons)
    local half = (width - 48 - 24) // 2
    card_cancel = ui.button(half, line(kBody) + 12)
    if card_cancel ~= nil then
      card_cancel.title = 'Cancel'
      card_cancel.scale = kBody
      card_cancel.on_click = function() close_the_card() end
      buttons:add(card_cancel)
    end
    card_ok = ui.button(half, line(kBody) + 12)
    if card_ok ~= nil then
      card_ok.title = (index > 0) and 'Name it' or 'Create'
      card_ok.scale = kBody
      card_ok.on_click = function()
        local name = (card_field ~= nil) and card_field.text or ''
        if asking < 0 then
          --  **The new session is made with the name put in**, and the answer of the system is said on this page: a board that holds
          --  three sessions (`kMaxSessions`) refuse the fourth, and a question that closes without a word would look like a
          --  name that was accepted (docs/30, docs/70).
          local made, why = new_tab(name, nil)
          if not made then
            if card_note ~= nil then card_note.text = tostring(why or 'the session did not open') end
            ui.present('du')
            return
          end
          close_the_card()
          return
        end
        local tab_now = tabs[asking]
        if tab_now ~= nil and name ~= '' then
          tab_now.title = name
          keep_the_strip()
          keep_the_shape()
        end
        close_the_card()
      end
      buttons:add(card_ok)
    end
  end
  place_the_card()
  if kb ~= nil and card_field ~= nil then
    kb.target = card_field
    kb:show('alpha')
  end
  ui.focus(card_field)
  ui.present('gc16')
end

--  **The question opens in the turn of the loop and not inside the control that asked for it** (0.192.41): the bar of menus and the strip
--  of tabs are two controls this page gives back to make room for the question, and giving back the control that is running
--  its own callback is a door the system asks for afterwards. The name asked for is left here for the loop to take (docs/30,
--  docs/90).
local function ask_the_name(index)
  if index > 0 and tabs[index] == nil then return end
  want_the_name = index
end

-- ------------------------------------------------------------------ the page

--  **The controls are made once and moved** (the owner: *«The app has to refresh as little as possible»*): a control that
--  is released and made again on every change is a slot of the glass that goes and comes, and the ink of the page before
--  is what a person sees in the corners. The bar, the strip and the box live as long as the app; `layout()` is what
--  follows a view that changed (docs/30, docs/50).
create = function()
  view = ui.caps()
  local width = view.width - 2 * kMargin
  local bar_h = line(kBody) + 12
  local tabs_h = line(kBody) + 10

  --  The paper, once: a page of letters over the white the system left, and the pass is the system's (docs/30, docs/50).
  ui.clear(15)

  --  The tabs: `closeable` is the system's cross on the right of each one and it is false while there is one session, so
  --  the last one cannot be given back by a finger either (docs/30).
  strip = ui.tabs(width, tabs_h)
  if strip ~= nil then
    strip.scale = kBody
    strip.items = labels()
    --  **A tap changes the tab and that is it** (0.192.43, the owner: *«When touching the shell tab the view to rename it comes up and
    --  it cannot be selected (change the tab)»*): the long press that used to ask for the name was measured with this loop's
    --  clock, and a turn of this loop is a `sys.delay` of a hundred and fifty milliseconds **plus** whatever the session had to
    --  say: a quick tap could land two turns apart and read as six hundred milliseconds, and every tap on a tab opened the
    --  question instead of changing the tab. The name is changed from `File` → `Rename session`, which is one door and opens on
    --  the tab in front, and a tab is now a tab: one tap, one change (docs/30, docs/90).
    strip.on_change = function(self, index)
      if index == nil then return end
      if index ~= current then
        show(index)
        ui.present()
      end
    end
    strip.on_close = function(self, index)
      drop(index)
    end
  end

  --  The terminal: black page, white letters and the fixed face of a terminal. **The box takes keys always**: a tap on it
  --  is a tap on a page a person writes on, and a key that lands before the prompt is put back by `on_the_line` (0.189.29).
  local box_y = kMargin + bar_h + tabs_h + kMargin
  local box_h = view.height - box_y - kMargin
  if box_h < line(kTerminal) * 3 then box_h = line(kTerminal) * 3 end
  box = ui.textbox_multiline(width, box_h)
  if box ~= nil then
    box:place(kMargin, box_y)
    box.scale = kTerminal
    box.color = 15
    box.background = 0
    box.wrap = true
    box.readonly = false
    box.keyboard = 'alpha'
    --  **The caret of a terminal is there without a keyboard** (0.189.9): a box that says `blink` keeps its block with the band
    --  away: one cell of ink every `cfg cursor delay` milliseconds, which is what a terminal does (docs/30, docs/90).
    box.blink = true
    box.text = ''
    box.cursor = 0
    box.on_change = on_the_line
    --  **AND THE BAND COMES UP WHEN THE BOX TAKES THE FOCUS** (0.189.34, the owner: *«the keyboard still does not come out»*): a tap on
    --  the terminal is a tap to type, and the road the system takes —the ring lands, the control is activated, the band
    --  comes— left this page with a cursor and no keyboard. Asking for the band from the focus is the same call the card of
    --  a name makes, it is answered whether the finger or the dial brought the ring, and it does not depend on that road
    --  (docs/30, docs/90). **`kb` is nil while this page is being made** —the band is asked for at the end of the start—
    --  so a focus given during the build brings nothing, which is what a page that opens should do.
    box.on_focus = function(self, on)
      --  **While the card of a name is open, the keyboard is its own** (docs/30): the card has a field of its own and its own
      --  band, and the ring going back to the terminal when the card closes must not raise one over the page.
      if kb == nil or asking ~= 0 then return end
      if on then
        kb.target = box
        kb:show('alpha')
      else
        --  **And the band goes with the ring** (docs/30): a band over a page nobody is writing into is a third of the glass
        --  given away.
        kb:hide()
      end
    end
  end

  --  **THE BAR, AND AFTER EVERYTHING** (0.189.34, the owner: *«The contextual menus do not open»*): the bar is the **last** control of
  --  this page and not the first. The unfolded menu is a card the bar paints **into the page** under its own row, and the
  --  controls of a page are composed in the order they were made —the last one in front—, so a bar made first painted its
  --  card and the terminal painted its black paper over it: the menu was there and nobody could see a pixel of it. It is the
  --  same order the editor has, and its `File` has always opened (docs/30, docs/90).
  --  **And while a menu hangs the bar is as tall as the page**: the card is drawn inside the control's own frame and a bar
  --  given the height of one row has nowhere to put it; the frame is the page's while nothing is open (`bar_tall`), and the
  --  space the bar does not paint is the page's (docs/30, docs/90).
  bar = ui.menu_bar(width, bar_h)
  if bar ~= nil then
    bar.bar_height = bar_h
    bar.scale = kBody
    bar.items = the_menus()
    bar.on_pick = function(self, title, entry)
      --  **File** is the first title and **Commands** the second, in the order `the_menus` writes them (docs/30).
      if title == 1 then
        if entry == 1 then
          --  **A new session starts with the name**: the question is the page of a name with a blank word to fill, and the tab is
          --  made when the answer arrives (0.192.41, docs/30).
          want_the_name = -1
        elseif entry == 2 then
          ask_the_name(current)
        elseif entry == 4 then
          drop(current)
        elseif entry == 5 then
          drop_others()
        end
      elseif title == 2 then
        open_theme(entry)
      end
    end
  end

  if bar == nil or strip == nil or box == nil then
    console.print('shell: the page has no room for a terminal')
    return false
  end
  return true
end

--  **Where the controls are**, which is the whole of what a view that changed needs (the keyboard takes a band, the bar
--  goes away for a full screen page): nothing is made and nothing is released, and the present that follows paints the
--  boxes that moved and no more (docs/30, docs/90).
layout = function()
  view = ui.caps()
  local width = view.width - 2 * kMargin
  local bar_h = line(kBody) + 12
  local tabs_h = line(kBody) + 10
  if bar ~= nil then
    --  **The bar is as tall as the page while a menu is open** (0.189.34): `bar_tall` is the flag the editor learned
    --  the same way, and the frame the bar does not paint is the page's (docs/30, docs/90).
    bar:resize(width, bar_tall and (view.height - kMargin) or bar_h)
    bar.bar_height = bar_h
    bar:place(kMargin, kMargin)
  end
  if strip ~= nil then
    strip:resize(width, tabs_h)
    strip:place(kMargin, kMargin + bar_h)
  end
  local box_y = kMargin + bar_h + tabs_h + kMargin
  local box_h = view.height - box_y - kMargin
  if box_h < line(kTerminal) * 3 then box_h = line(kTerminal) * 3 end
  if box ~= nil then
    box:resize(width, box_h)
    box:place(kMargin, box_y)
  end
  if card ~= nil then place_the_card() end
end

-- ------------------------------------------------------------------ the line

--  **A line that ends in a newline is a command** (0.164.1): the prompt says where the line a person wrote begins, the
--  line goes to the session without it, and **the terminal echoes the line** because the session does not, and then waits
--  for the answer, which comes back through `stdout` on the same page.
on_the_line = function(self, text)
  if writing then return end
  local tab = tabs[current]
  if tab == nil then return end

  local head = (tab.text or '') .. kPrompt
  if text:sub(1, #head) ~= head then
    --  **A key that falls before the prompt is put back** (0.189.29): the box takes keys everywhere so the band comes
    --  up on a tap, and a page of a terminal is written on its last line and everywhere else is read —so what the key did
    --  to the text of before is undone here, which is the rule the `readonly` field could not keep and still open the band
    --  (the owner: *«I press on the cursor and it does not unfold»*)— (docs/30, docs/90).
    writing = true
    box.text = the_page_of(tab)
    box.cursor = #box.text
    box.top = -1
    writing = false
    ui.present('du')
    return
  end
  if text:sub(-1) ~= '\n' then
    tab.typed = text:sub(#head + 1)
    return
  end
  local asked = text:sub(#head + 1, #text - 1)

  writing = true
  tab.typed = ''
  tab.text = head .. asked .. '\n'
  local went = (tab.session ~= nil) and tab.session.stdin:write(asked .. '\n')
  box.text = tab.text .. kPrompt
  box.cursor = #box.text
  box.top = -1
  writing = false
  if not went then
    tab.text = tab.text .. 'shell: the line did not go\n'
    box.text = tab.text .. kPrompt
    box.cursor = #box.text
  end
  keep_the_shape()
  --  **The ink of the line is the one of the text and not a wash** (0.189.29): a `du` writes over what is there, which is what a
  --  terminal needs —a line of letters over a black page does not ghost— and a `gc16` of the whole page for every Enter
  --  would be four flashes for one line (docs/30, docs/50).
  ui.present('du')
end

--  What a session has printed since the last turn, put on the page of its tab. **A tab that is not in front keeps its
--  lines and paints nothing**: the text of a session that is behind is not on the glass (docs/30).
local function pump()
  local tab = tabs[current]
  if tab == nil or tab.session == nil then return end

  local said = tab.session.stdout:read()
  local why = tab.session.stderr:read()
  if (said == nil or said == '') and (why == nil or why == '') then return end

  if said ~= nil and said ~= '' then tab.text = tab.text .. said end
  if why ~= nil and why ~= '' then tab.text = tab.text .. why end
  writing = true
  box.text = the_page_of(tab)
  box.cursor = #box.text
  box.top = -1
  writing = false
  keep_the_shape()
  ui.present('du')
end

-- ------------------------------------------------------------------ the turn

--  The page, then the sessions: the ones the block remembers —with their names and the last lines of each— or one new.
if not create() then return end
local was = load_state()
if was ~= nil then
  local count = tonumber(was.tabs) or 1
  if count < 1 then count = 1 end
  if count > kTabCap then count = kTabCap end
  for i = 1, count do
    new_tab(was.text['t' .. i], was.text['l' .. i])
  end
  local at = tonumber(was.tab) or 1
  show(at)
  console.print(string.format('shell: %d session(s) from the state, on %d', #tabs, current))
else
  new_tab(nil, nil)
end
layout()
--  **The focus goes to the box when the page is already placed** (0.189.34): a box that is placed after it took the dial was a
--  dial the walk had to find again; the call is made here, with the page in its final size, which is what the editor does
--  by giving the box the focus from the moment it appears (docs/30, docs/90).
if box ~= nil then ui.focus(box) end
ui.present()

--  **The system gives another view to the app** —the keyboard takes a band of the glass and gives it back, the bar goes away
--  for a page in full screen— and the page only puts its controls where they fit (0.164.1, 0.189.29).
function on_resize(width, height)
  layout()
  ui.present()
end

--  The three doors of the farewell: the shape is kept, because a page that is only written when it changes is a page that
--  loses the last line of a person who left in a hurry (docs/30).
kb = ui.keyboard()
function on_pause() keep_the_shape() end
function on_save() keep_the_shape() end
function on_close() keep_the_shape() end

--  **The finger**: a tap is the strip's, a long press is a name asked for, and the rest of the gestures are the controls' (the
--  box scrolls itself). The press is remembered where it began and the tap is delivered when the finger lifts, which is
--  what a tap is —the page before this delivered one on every frame the finger was down— (docs/30, docs/90).
local press_at = nil
local last_x, last_y = 0, 0
--  **The menu that was open in the turn before** (0.189.34): the bar paints its card into the page, so a menu that folds leaves
--  the card of before on the glass and the page is the only thing that takes it away. One number and one compare per turn,
--  the same loop the editor has (docs/30, docs/90).
local open_was = 0

while true do
  --  **And the question of the name opens here and not inside the control that asked for it** (0.192.41): it is the page of the terminal
  --  that is given back, and the bar and the strip are the controls that ask for it (docs/30, docs/90).
  if want_the_name ~= 0 then
    local which = want_the_name
    want_the_name = 0
    open_the_name_card(which)
  end

  --  **A menu that opens or folds changes the height of the bar and asks for the page**: without it the card of a menu has
  --  nowhere to be drawn and the one of the menu before stays under the new one (docs/30, docs/90).
  local open = (bar ~= nil and bar.open) or 0
  if open ~= open_was then
    open_was = open
    local tall = open > 0
    if tall ~= bar_tall then
      bar_tall = tall
      layout()
    end
    ui.present()
  end

  local fingers = touch.read()
  if fingers ~= nil and #fingers > 0 then
    local f = fingers[1]
    last_x, last_y = f.x, f.y
    press_at = true
  elseif press_at ~= nil then
    if strip ~= nil then
      --  **The strip is the only control this page delivers a tap to by hand**: the others are the system's own and they
      --  hear the finger where they are. The numbers are the view's, which is what `tabs_tap` takes —it takes its own place
      --  off them (docs/30, docs/90).
      if strip:tap(last_x, last_y) then ui.present('du') end
    end
    press_at = nil
  end

  if box ~= nil and tabs[current] ~= nil then
    --  **The box is never read only** (0.189.29, the owner: *«I press on the cursor and it does not unfold»*): the system
    --  asks `readonly` and `keyboard` **at the moment of the tap**, so a box whose answer depends on where the caret is was
    --  a box that refused the tap that was going to move the caret. It takes keys everywhere and `on_the_line` puts back
    --  what landed before the prompt (docs/30, docs/90).
    pump()
  end

  --  The gestures of the page are the controls' (the box scrolls itself, the menu is the system's); this app takes none of
  --  them and empties the queue anyway.
  while touch.gesture() do end

  --  **And the present only when there is something** (the owner: *«The app has to refresh as little as possible»*): a present with
  --  nothing damaged draws nothing, and this line is the one that lets a control of the system that changed by itself —the
  --  bar that unfolds— reach the glass in the turn it changed (docs/30, docs/50).
  ui.present()

  sys.delay(150):await()
end
