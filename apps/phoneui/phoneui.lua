-- phoneui: **the structure of the app the phone has in front** (27/12/2026, 0.1.0).
--
-- The owner: *«Usem les funcions d'asistencia d'android per obtenir l'estructura de les apps i poder interactuar amb els
-- controls UI enviant-los events. També servirà perqué un LLM gstioni el teléfono. Crea una app Lua per provar que
-- funciona»*.
--
-- `access.tree()` gives one record per control of the window in front —its identifier, the words it says, the
-- description it carries, the class it is, its rectangle on the screen of the phone and what it can be told to do—, and
-- `access.act(id, 'click')` sends the event of a press to one of them. **This is the app that proves that door**: the
-- list of the tree, a finger on a row that presses it, and the four keys of the system at the bottom (docs/30, docs/85).
--
-- **The tree is asked again every second** and painted only when it says something else: a list that is read again
-- every turn of the kernel would spend a second crossing to Java for nothing (docs/30, docs/50).
--
-- **While this board is in front the window is ours** and the tree is the one of this very page, which says nothing of
-- the phone: the page says so and the key `Home` of the bottom sends lunokOS behind, which is when what is read is the
-- home screen of the phone and not a picture of itself (docs/30, docs/86).

local kLayout = 'v1'
local kStateBytes = 256

local view = ui.caps()

-- **Every size is a millimetre first** (docs/93): the margin of two millimetres is twenty pixels, the title is scale 5,
-- a key that is touched is nine millimetres (eighty-four pixels) and a text that is read is scale 4.
local kMargin = 20
local kTop = 12
local kTitleH = 56
local kKeyH = 84
local kGap = 8
-- **How many lines the words of the page have**: a sentence of one line is cut with three dots (docs/93).
local kSaidLines = 3
local kNameScale = 3
local kTitleScale = 4
-- **How often the phone is asked for its tree**: a second, which is what a page of the phone's screen needs (docs/30).
local kReadMs = 1000
local kLines = 1
-- **The package of this board on the phone** (docs/86): a tree that is its own window is a tree of this page, and a page
-- that said «3 nodes» without saying whose would be a picture of itself.
local kOurPackage = 'org.lunokos.emulator'
-- **The middle dot of the details**: the glass is one byte a character and a source that says `·` in UTF-8 paints two
-- (docs/30, docs/92). It is the byte of Latin-1 that the face carries.
local kDot = '\183'
-- **What the agent of the bottom does on the phone** (27/12/2026): the app it starts (`launcher.run`), the words of the
-- control it presses there and how long the phone is given to settle after each step. **The settings of Android and not
-- the launcher of MIUI**: `performAction(CLICK)` on a cell of MIUI's home answered «done» and the phone did nothing —
-- that launcher draws its own screen and takes the press itself (measured on the phone, 27/12/2026, docs/30, docs/85).
-- They are constants of this page because it is the proof of the door and not an agent with a model of its own: what a
-- language model would say comes in this place.
local kAgentApp = 'com.android.settings'
local kAgentWants = 'Wi-Fi'
local kAgentWaitMs = 1800

local title, window_label, said_label, list, keys
local nodes = {}
local window_now = ''
-- **What was read while this board was behind** (27/12/2026): the tree of the phone can only be read while lunokOS is
-- not the window in front, so the list of the last one of those is kept and shown when the person comes back —with the
-- window it belonged to in the label— instead of the two nodes of this page (docs/30, docs/85).
local kept_nodes = nil
local kept_window = ''
local said = ''
local mark = ''
local enabled = false
local bound = false
local has_tree = false
local settings_key = nil
local page_now = 1
local state_block = nil
local wanted_act = nil
local build
-- **The last reason the phone gave for not handing its tree**, so a page that reads it every second says it once.
local last_failure = ''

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
  block:write(0, string.format('%s\npage=%d', kLayout, page_now))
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
end

-- ---------------------------------------------------------------- what a node of the tree says

-- **The short name of a class**: `android.widget.Button` is a button, and what a person reads in a row is that.
local function short_class(name)
  local s = tostring(name or '')
  local dot = s:match('.*%.(.*)') or s
  return dot:gsub('(%l)(%u)', '%1 %2')
end

local function one_line(text)
  local s = tostring(text or '')
  s = s:gsub('[\r\n\t]+', ' ')
  s = s:gsub('%s%s+', ' ')
  return s
end

-- **The words of a node**: what it says, and when it says nothing, what it is described as —which is what reads a screen
-- out loud and what an icon of the phone carries—, and when it has neither, the class (docs/30).
local function the_words(node)
  local text = one_line(node.text)
  if text ~= '' then return text end
  local desc = one_line(node.desc)
  if desc ~= '' then return desc end
  return short_class(node.class)
end

-- **What a node is and what it can be told to do**, in the line of below: the class and the marks of the actions.
local function the_detail(node)
  local words = { short_class(node.class) }
  local res = one_line(node.res)
  -- **A resource that is only a number says nothing**: a view that Android made in code has an identifier of the
  -- `generateViewId` of its framework and the name of the resource is that number (seen on the phone, 27/12/2026).
  if res ~= '' and not res:match('^%d+$') then
    words[#words + 1] = res:match('/([^/]*)$') or res
  end
  local can = {}
  if node.click == true then can[#can + 1] = 'click' end
  if node.long_click == true then can[#can + 1] = 'long' end
  if node.edit == true then can[#can + 1] = 'text' end
  if node.scroll == true then can[#can + 1] = 'scroll' end
  if node.focused == true then can[#can + 1] = 'focus' end
  if #can > 0 then words[#words + 1] = table.concat(can, ' ') end
  return table.concat(words, ' ' .. kDot .. ' ')
end

-- **The list the page shows and the window it belongs to**: when this board is the window in front, the last tree of
-- the phone is the one worth reading (docs/30, docs/85).
local function the_shown()
  if window_now ~= kOurPackage then return nodes, window_now end
  if kept_nodes ~= nil then return kept_nodes, kept_window .. ' (last seen)' end
  return nodes, window_now
end

local function signature_of(list_now)
  local pieces = { window_now, kept_window }
  for i = 1, #list_now do
    local one = list_now[i]
    pieces[#pieces + 1] = string.format('%d:%s:%s:%s', one.id, tostring(one.text), tostring(one.desc), tostring(one.click))
  end
  return table.concat(pieces, '\1')
end

-- ---------------------------------------------------------------- the page

local function give_back()
  if keys ~= nil then
    for i = 1, #keys do keys[i]:release() end
    keys = {}
  end
  if settings_key ~= nil then
    settings_key:release()
    settings_key = nil
  end
  if list ~= nil then
    list:release()
    list = nil
  end
  if title ~= nil then
    title:release()
    title = nil
  end
  if window_label ~= nil then
    window_label:release()
    window_label = nil
  end
  if said_label ~= nil then
    said_label:release()
    said_label = nil
  end
end

local function a_key(what, wide)
  local key = ui.button(wide, kKeyH)
  if key == nil then return nil end
  key.title = what
  key.scale = kTitleScale
  key.background = 15
  key.border = 0
  key.color = 0
  key.on_click = function() wanted_act = what end
  return key
end

-- **The four keys of the bottom, two rows of two**: a key of nine millimetres that says `Recents` needs the half of the
-- page, and four of them in one row cut every word with three dots (seen on the phone, 27/12/2026) (docs/93).
local function place_keys()
  keys = {}
  local rows = { { 'Back', 'Home' }, { 'Recents', 'Read' }, { 'Agent' } }
  local wide = (view.width - 2 * kMargin - kGap) // 2
  local top = view.height - kMargin - 3 * kKeyH - 2 * kGap
  for r = 1, #rows do
    local span = (#rows[r] == 1) and (view.width - 2 * kMargin) or wide
    for c = 1, #rows[r] do
      local key = a_key(rows[r][c], span)
      if key ~= nil then
        key:place(kMargin + (c - 1) * (wide + kGap), top + (r - 1) * (kKeyH + kGap))
        keys[#keys + 1] = key
      end
    end
  end
end

-- **What the keys take of the bottom of the page** (docs/93).
local function keys_room()
  return 3 * kKeyH + 2 * kGap
end

local kept_now = false

local function add_row(wide, row_h, node)
  local entry = ui.list_entry(wide, row_h)
  if entry == nil then return end
  entry.background = 15
  entry.separator = true
  local line3 = ui.line_height(kNameScale)
  local line4 = ui.line_height(kTitleScale)
  local head = ui.label(wide - 2 * kGap, line4)
  if head ~= nil then
    head:place(kGap, 5)
    head.text = the_words(node)
    head.scale = kTitleScale
    head.lines = kLines
    head.color = 0
    head.background = 15
    entry:add(head)
  end
  local detail = ui.label(wide - 2 * kGap, line3)
  if detail ~= nil then
    detail:place(kGap, 5 + line4 + 2)
    detail.text = the_detail(node)
    detail.scale = kNameScale
    detail.color = 0
    detail.background = 15
    entry:add(detail)
  end
  -- **A finger on a row presses the control**: the event leaves the board for the phone in the turn of the page and not
  -- inside the hook (docs/30, docs/90). **And a row of the tree that was read while lunokOS was behind presses nothing**:
  -- the identifier is the place of the node in *that* walk, and the window in front of the phone is this board now
  -- (seen on the phone, 27/12/2026: the click of the first node went to a node of this page) (docs/30, docs/85).
  entry.on_click = function()
    if kept_now then
      said = 'that tree was read while lunokOS was behind: press Home to read the phone again'
      build()
      ui.present()
      return
    end
    if node.click == true then
      wanted_act = { node = node.id }
    else
      said = 'that node is not clickable'
      build()
      ui.present()
    end
  end
  list:add(entry)
end

build = function()
  give_back()
  ui.clear(15)
  local wide = view.width - 2 * kMargin

  title = ui.label(wide, kTitleH)
  if title ~= nil then
    title:place(kMargin, kTop + 8)
    title.text = 'Phone UI'
    title.scale = 5
    title.align = 'left'
    title.color = 0
    title.background = 15
  end
  local shown, shown_window = the_shown()
  kept_now = (window_now == kOurPackage and kept_nodes ~= nil)
  window_label = ui.label(wide, ui.line_height(kNameScale))
  if window_label ~= nil then
    window_label:place(kMargin, kTop + 8 + kTitleH - 4)
    window_label.text = (window_now == kOurPackage and kept_nodes == nil) and (window_now .. ' (this board)') or shown_window
    window_label.scale = kNameScale
    window_label.color = 0
    window_label.background = 15
  end
  local top = kTop + kTitleH + ui.line_height(kNameScale) + 4

  -- **Three lines for what the page says**: «this window is lunokOS: press Home to read the phone» is a sentence and a
  -- label of one line cuts it with three dots, and the words of a service that Android has not bound are a little longer
  -- still (seen on the phone, 27/12/2026) (docs/93).
  said_label = ui.label(wide, kSaidLines * ui.line_height(kTitleScale))
  if said_label ~= nil then
    said_label:place(kMargin, top)
    said_label.text = said
    said_label.scale = kTitleScale
    said_label.lines = kSaidLines
    said_label.color = 0
    said_label.background = 15
  end
  top = top + kSaidLines * ui.line_height(kTitleScale) + kGap

  place_keys()

  if not enabled or not bound or not has_tree then
    if said_label ~= nil then
      said_label.text = said
      said_label.lines = 0
    end
    -- **A service that says «on» and that Android has not bound is turned off and on in the settings of the system**
    -- (27/12/2026, found on the phone as *«l'app phoneui funcionava ahir, ara no»*): the page takes the person there
    -- instead of saying only that the phone gave no tree (docs/30, docs/85).
    if access ~= nil and (not enabled or not bound) then
      settings_key = ui.button(wide, kKeyH)
      if settings_key ~= nil then
        settings_key.title = 'Open the settings'
        settings_key.scale = kTitleScale
        settings_key.background = 15
        settings_key.border = 0
        settings_key.color = 0
        settings_key:place(kMargin, top)
        settings_key.on_click = function()
          local ok, err = access.ask()
          if ok == nil then
            console.print('phoneui: the settings did not open: ' .. tostring(err and err.message or err))
          end
        end
      end
    end
    console.print('phoneui: ' .. said)
    return
  end

  local room = view.height - kMargin - keys_room() - kGap - top
  if #shown == 0 or room <= 0 then
    console.print('phoneui: the tree of the phone is empty')
    return
  end
  local row_h = 5 + ui.line_height(kTitleScale) * kLines + 2 + ui.line_height(kNameScale) + 5
  list = ui.list(wide, room)
  if list == nil then
    console.print('phoneui: there is no room for the list')
    return
  end
  list.row_height = row_h
  list.separator = true
  list.background = 15
  list.text = 0
  list.dim = 8
  list:place(kMargin, top)
  list.page = page_now
  list.on_page = function(self, page)
    if page ~= nil and page >= 1 then
      page_now = page
      save_state()
    end
  end
  for i = 1, #shown do
    add_row(wide, row_h, shown[i])
  end
  console.print(string.format('phoneui: %d nodes of %s', #nodes, window_now))
end

-- ---------------------------------------------------------------- the door of the phone

local function read_the_caps()
  local c = (access ~= nil) and access.caps() or nil
  enabled = (c ~= nil) and (c.enabled == true) or false
  bound = (c ~= nil) and (c.bound == true) or false
  has_tree = (c ~= nil) and (c.tree == true) or false
end

local function read_the_tree()
  if not enabled or not bound or not has_tree or access == nil then return end
  local found, why = access.tree()
  if found == nil then
    -- **Why the tree did not come**: the page says it and the log keeps it, because a page that only says «nothing»
    -- hides the difference between a service that is off and a tree that does not fit (docs/30, docs/50).
    said = tostring(type(why) == 'table' and (why.message or why.code) or why or 'the phone gave no tree of its windows')
    if said ~= last_failure then
      last_failure = said
      console.print('phoneui: no tree: ' .. said)
    end
    return
  end
  last_failure = ''

  local list_now = {}
  for i = 1, #found do list_now[#list_now + 1] = found[i] end
  nodes = list_now
  window_now = tostring(found.window or '')
  if window_now == kOurPackage then
    if kept_nodes ~= nil then
      said = string.format('last read %d nodes of %s: lunokOS is in front', #kept_nodes, kept_window)
    else
      said = 'this window is lunokOS: press Home to read the phone'
    end
  else
    said = string.format('%d nodes', #nodes)
    kept_nodes = list_now
    kept_window = window_now
  end
end

local function show(force)
  local now_mark = (enabled and 'on' or 'off') .. '\3' .. (bound and 'b' or '-') .. '\3' ..
                    (has_tree and 'tree' or 'none') .. '\3' .. signature_of(nodes)
  if not force and now_mark == mark then return false end
  mark = now_mark
  build()
  return true
end

local function start_up()
  read_the_caps()
  if enabled and bound and has_tree then
    read_the_tree()
  elseif access == nil then
    said = 'This board does not have the accessibility service of a phone.'
    console.print('phoneui: ' .. said)
  elseif not enabled then
    said = 'The app has not been given the accessibility service of the phone. Open the settings and turn it on.'
    console.print('phoneui: the accessibility service is not on')
  elseif not bound then
    said = 'The service is on and Android has not bound it: turn it off and on.'
    console.print('phoneui: the accessibility service is on and Android has not bound it')
  else
    said = 'The service of the phone does not give the tree of its windows.'
    console.print('phoneui: ' .. said)
  end
end

load_state()
start_up()
-- **Without the service there is nothing to walk**: the page says it and takes the person to the switch of Android,
-- which is `access.ask()` and the settings of the system (docs/30, docs/85).
if not enabled or not bound or not has_tree then
  build()
else
  show(true)
end
ui.present()
save_state()

function on_resize(w, h)
  view = ui.caps()
  ui.clear(15)
  show(true)
  ui.present()
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  give_back()
end

-- ---------------------------------------------------------------- the agent

-- **The three steps of the agent** (27/12/2026): lunokOS goes behind, the phone's own window is read, the control whose
-- words are `kAgentWants` is pressed with `access.act`, and the tree is read again to see which window answered. **The
-- last step brings this board back**, which is the whole reason it has to be an agent and not a person pressing rows:
-- while lunokOS is in front the window of the phone is lunokOS, and an `id` is the place of a node in the walk of the
-- moment (docs/30, docs/50, docs/85).
local agent_step = 0
local agent_at = 0
local agent_before = ''
-- **The agent does not wait for ever**: after this long without the window it asked for, it says what it saw and goes
-- back to this board, because a button that leaves the phone somewhere unknown is worse than one that says no.
local kAgentMostMs = 12000
local agent_started = 0

-- **The node of a tree that says something**: the first one that can be clicked and whose text or description carries
-- the words (docs/30).
local function the_node_named(list_now, words)
  local want = tostring(words):lower()
  local without_click = nil
  for i = 1, #list_now do
    local one = list_now[i]
    local text = (tostring(one.text or '') .. ' ' .. tostring(one.desc or '')):lower()
    if text:find(want, 1, true) ~= nil then
      if one.click == true then return one end
      -- **A row whose words are in a child that is not clickable**: the father is the control, and the door of the phone
      -- lends the click to the first ancestor that can take it (docs/30, docs/85).
      if without_click == nil then without_click = one end
    end
  end
  return without_click
end

local function agent_say(words)
  said = words
  mark = ''
  build()
  ui.present()
end

local function the_agent()
  if agent_step == 0 then return end
  local now = sys.time_ms() or 0
  if now < agent_at then return end
  read_the_tree()
  if agent_step == 1 then
    -- **The app asked for has to be the window in front**: the agent waits for it instead of pressing the controls of
    -- whatever was there before (docs/30, docs/85).
    if window_now ~= kAgentApp then
      if now - agent_started > kAgentMostMs then
        console.print(string.format('phoneui: agent gave up waiting for %s: the phone shows %s', kAgentApp, window_now))
        agent_say(string.format('the agent gave up: the phone shows %s', window_now))
        agent_step = 3
        agent_at = now + 300
        return
      end
      agent_at = now + 300
      return
    end
    local one = the_node_named(nodes, kAgentWants)
    if one == nil then
      -- **What the tree said**, once: a page that only says «not found» cannot be told from a tree that arrived empty.
      local seen = {}
      for i = 1, #nodes do seen[#seen + 1] = '[' .. tostring(nodes[i].text or nodes[i].desc or '') .. ']' end
      console.print(string.format('phoneui: agent found no %s in %s; the tree says: %s', kAgentWants, window_now,
                                  table.concat(seen, ' ')))
      agent_say(string.format('the agent found no %s in %s', kAgentWants, window_now))
      agent_step = 3
      agent_at = now + 300
      return
    end
    agent_before = signature_of(nodes)
    local ok, err = access.act(one.id, 'click')
    console.print(string.format('phoneui: agent clicked %d %s of %s -> %s', one.id, the_words(one), window_now,
                                ok and 'done' or tostring(err and err.message or err)))
    agent_say(string.format('clicked %d %s', one.id, the_words(one)))
    agent_step = 2
    agent_at = now + kAgentWaitMs
  elseif agent_step == 2 then
    -- **The screen is the witness**: an event that reached the app of the phone changes what is on it, and a tree that
    -- is the very same one means the press went nowhere (docs/30, docs/85).
    local changed = (signature_of(nodes) ~= agent_before)
    console.print(string.format('phoneui: agent the phone shows %s (%d nodes) and the screen %s', window_now, #nodes,
                                changed and 'changed' or 'did not change'))
    agent_say(string.format('%s responded: the screen %s', window_now, changed and 'changed' or 'did not change'))
    agent_step = 3
    agent_at = now + 800
  elseif agent_step == 3 then
    -- **I tornar**: the way back of the phone is the system's `back`, and not `launcher.run` — a page that is behind
    -- cannot start an activity of its own: Android aborts the launch of an app in the background (seen on the phone,
    -- 27/12/2026: `Abort TransitionRecord ... of invisible launch`). It goes back until the settings are closed and
    -- this board is the window in front again (docs/30, docs/85).
    if window_now ~= kAgentApp then
      console.print('phoneui: agent is back in lunokOS')
      agent_say('the agent is back in lunokOS')
      agent_step = 0
      return
    end
    if now - agent_started > kAgentMostMs then
      console.print('phoneui: agent could not come back: the phone still shows ' .. window_now)
      agent_say('the agent could not come back to lunokOS')
      agent_step = 0
      return
    end
    local ok, err = access.global('back')
    console.print('phoneui: agent back -> ' .. (ok and 'done' or tostring(err and err.message or err)))
    agent_at = now + kAgentWaitMs
  end
end

local last_read = sys.time_ms() or 0
while true do
  sys.delay(250):await()
  if wanted_act ~= nil then
    local what = wanted_act
    wanted_act = nil
    if what == 'Back' or what == 'Home' or what == 'Recents' then
      local ok, err = access.global(what:lower())
      console.print(string.format('phoneui: global %s -> %s', what:lower(),
                                  ok and 'done' or tostring(err and err.message or err)))
    elseif what == 'Agent' then
      local ok, err = launcher.run(kAgentApp)
      console.print('phoneui: agent opens ' .. kAgentApp .. ' -> ' .. (ok and 'done' or tostring(err and err.message or err)))
      agent_step = 1
      agent_started = sys.time_ms() or 0
      agent_at = agent_started + kAgentWaitMs
      said = string.format('the agent is looking for %s in %s', kAgentWants, kAgentApp)
      mark = ''
      build()
      ui.present()
      last_read = sys.time_ms() or 0
    elseif type(what) == 'table' and what.node ~= nil then
      local ok, err = access.act(what.node, 'click')
      console.print(string.format('phoneui: click %d -> %s', what.node, ok and 'done' or tostring(err and err.message or err)))
    end
    last_read = sys.time_ms() or 0
    if wanted_act == nil and agent_step == 0 and enabled and bound and has_tree then
      read_the_tree()
      mark = ''
      show(true)
      ui.present()
    end
  end
  the_agent()
  local now = sys.time_ms() or 0
  if agent_step == 0 and now - last_read >= kReadMs then
    last_read = now
    local was_on = enabled and bound and has_tree
    read_the_caps()
    local is_on = enabled and bound and has_tree
    if was_on ~= is_on then
      -- **The service of the phone is turned on or off while the page is up**: the page follows the switch and its words
      -- are the ones of what it has just found, so the person does not have to close the app (docs/30, docs/85).
      mark = ''
      start_up()
      show(true)
      ui.present()
    elseif is_on then
      read_the_tree()
      if show(false) then ui.present() end
    end
  end
end
