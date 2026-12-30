-- android: **the phone as the tools of the agent of the chat** (27/12/2026): the tree of the window in front of Android,
-- the events that press its controls and the way back to the conversation, through the accessibility service
-- (docs/30, docs/85). **Why a file of its own**: `chat.lua` reached the ceiling of 98 304 B of an app file (docs/30,
-- docs/46 D6), and what has been split is what can be said in one sentence: the agent walks the phone (docs/46, D6).

local M = {}

-- **The letters of the glass**: the chat gives `to_the_glass`, because the service answers in UTF-8 (docs/30, docs/50).
local glass = function(text) return tostring(text or '') end
-- **Whether the person stopped the turn**: the chat gives its flag, so a wait of a tool ends on the next tick (docs/30).
local stopped = function() return false end
local tools = nil

local function a_cut(text, most)
  local s = tostring(text or '')
  if #s > most then return s:sub(1, most) .. '...' end
  return s
end

local function the_field(args, key)
  local value = json.get_string(args, key)
  if type(value) == 'string' then return value end
  return ''
end

-- **The phone the agent can drive** (27/12/2026): the same doorway phoneui proves —`access` reads the tree of the
-- window in front of Android and sends its events—, now as tools of the model (docs/30, docs/85).
local kOurPhone = 'org.lunokos.emulator'
local kAndroidSettle = 800
local kAndroidWaitMs = 8000
local kAndroidNodes = 60
local kAndroidNodesMax = 120
local kAndroidAppsMost = 40

local function the_phone_words(node)
  local function one(text)
    local s = glass(tostring(text or ''))
    s = s:gsub('[\r\n\t]+', ' ')
    s = s:gsub('%s%s+', ' ')
    return (s:gsub('^%s+', ''):gsub('%s+$', ''))
  end
  local words = one(node.text)
  if words == '' then words = one(node.desc) end
  return words
end

local function the_phone_class(name)
  local s = tostring(name or '')
  return s:match('.*%.(.*)') or s
end

local function the_phone_marks(node)
  local marks = {}
  if node.click == true then marks[#marks + 1] = 'click' end
  if node.long_click == true then marks[#marks + 1] = 'long_click' end
  if node.edit == true then marks[#marks + 1] = 'text' end
  if node.scroll == true then marks[#marks + 1] = 'scroll' end
  if node.focused == true then marks[#marks + 1] = 'focus' end
  if node.checkable == true then marks[#marks + 1] = (node.checked == true) and 'checked' or 'checkbox' end
  if node.selected == true then marks[#marks + 1] = 'selected' end
  if node.enabled == false then marks[#marks + 1] = 'off' end
  return table.concat(marks, ',')
end

-- **The reason a door of the phone gave**: the error is a table with `message` or `code`, or the words themselves.
local function the_phone_why(err, fallback)
  if type(err) == 'table' then return tostring(err.message or err.code or fallback) end
  if err == nil then return fallback end
  return tostring(err)
end

-- **The tree of the window in front**, or the reason there is none: the same three questions phoneui asks the service.
local function the_phone_tree()
  if access == nil then return nil, 'this board does not have the accessibility service of a phone' end
  local caps = access.caps()
  if caps == nil then return nil, 'this board does not have the accessibility service of a phone' end
  if caps.enabled ~= true then
    return nil, 'the accessibility service is off: the person has to turn it on in Settings (android_ask opens that page)'
  end
  if caps.bound ~= true then
    return nil, 'Android has not bound the accessibility service: turn it off and on in Accessibility (android_ask opens that page)'
  end
  if caps.tree ~= true then return nil, 'the service of the phone does not give the tree of its windows' end
  local t, why = access.tree()
  if t == nil then return nil, 'no tree of the phone: ' .. the_phone_why(why, 'the phone gave none') end
  return t
end

-- **The tree as lines of text for the model**: one line per control that says something or can be told to do something,
-- indented by its depth, with its rectangle on the screen of the phone (docs/30, docs/85).
local function the_phone_lines(t, most)
  local total = tonumber(t.count) or #t
  local out = { string.format('window %s (%d nodes)', tostring(t.window or ''), total) }
  local shown = 0
  for i = 1, #t do
    local node = t[i]
    if node.visible ~= false then
      local words = the_phone_words(node)
      local marks = the_phone_marks(node)
      if marks ~= '' or words ~= '' then
        if shown >= most then
          out[#out + 1] = string.format('... cut at %d of %d nodes: raise max', shown, total)
          break
        end
        local depth = tonumber(node.depth) or 0
        if depth > 8 then depth = 8 end
        local line = string.rep(' ', depth) .. '#' .. string.format('%d', tonumber(node.id) or i)
            .. ' ' .. the_phone_class(node.class)
        if words ~= '' then line = line .. ' "' .. a_cut(words, 60) .. '"' end
        if marks ~= '' then line = line .. ' [' .. marks .. ']' end
        line = line .. string.format(' @%d,%d %dx%d', tonumber(node.x) or 0, tonumber(node.y) or 0,
                                     tonumber(node.w) or 0, tonumber(node.h) or 0)
        out[#out + 1] = line
        shown = shown + 1
      end
    end
  end
  return table.concat(out, '\n')
end

-- **The way back to the conversation**: the system's back until lunokOS is the window in front again (docs/86).
local function back_to_lunokos()
  if access == nil then return 'this board does not have the accessibility service of a phone' end
  local caps = access.caps()
  if caps == nil or caps.enabled ~= true or caps.bound ~= true then
    return 'the accessibility service is off: the window of the phone cannot be read'
  end
  for attempt = 1, 6 do
    local t = access.tree()
    if t == nil then return 'no tree of the phone' end
    local window = tostring(t.window or '')
    if window == kOurPhone then return 'lunokOS is in front again' end
    if attempt == 6 then
      return string.format('still behind: the phone shows %s; from the home screen only the person can bring lunokOS back',
                           window)
    end
    access.global('back')
    sys.delay(600):await()
  end
  return 'still behind'
end

function M.back_to_lunokos()
  return back_to_lunokos()
end

-- **The tools of the phone**: what each one is worth to the model, the schema of its arguments, and what it does
-- (docs/30, docs/85).
function M.tools(glass_of, stopped_of)
  if glass_of ~= nil then glass = glass_of end
  if stopped_of ~= nil then stopped = stopped_of end
  if tools ~= nil then return tools end
  tools = {
  {
    name = 'android_caps',
    keywords = 'phone telefon accessibility accessibilitat accesibilidad service servei estado estat state permis permiso cap bound actiu activo enabled',
    description = 'Read the state of the accessibility service of the phone: present, enabled, bound, tree, screenshot.',
    parameters = '{"type":"object","properties":{},"required":[]}',
    run = function(args)
      if access == nil then return 'this board does not have the accessibility service of a phone' end
      local c = access.caps()
      if c == nil then return 'this board does not have the accessibility service of a phone' end
      local words = string.format('present=%s enabled=%s bound=%s tree=%s screenshot=%s', tostring(c.present),
          tostring(c.enabled), tostring(c.bound), tostring(c.tree), tostring(c.screenshot))
      if c.enabled ~= true then
        words = words .. '\nthe service is off: the person has to turn it on in Settings (android_ask opens that page)'
      elseif c.bound ~= true then
        words = words .. '\nAndroid has not bound the service: turn it off and on in Accessibility (android_ask opens that page)'
      end
      return words
    end,
  },
  {
    name = 'android_ask',
    keywords = 'accessibility ajustos ajustes configuracio configuracion settings servei service activar encendre turn permis permiso',
    description = 'Open the Android accessibility settings page where the person turns the service of this app on.',
    parameters = '{"type":"object","properties":{},"required":[]}',
    run = function(args)
      if access == nil then return 'this board does not have the accessibility service of a phone' end
      local ok, err = access.ask()
      if ok == nil then return 'the settings did not open: ' .. the_phone_why(err, 'the phone did not open its settings') end
      return 'opened the accessibility settings of Android'
    end,
  },
  {
    name = 'android_apps',
    keywords = 'apps aplicacions aplicaciones llistar listar llista list llistat buscant buscar trobar instalades instaladas packages paquets',
    description = 'List the apps installed on the phone (package and name), optionally filtered by a query.',
    parameters = '{"type":"object","properties":{"query":{"type":"string","description":"Words of the name or the package of the app"}},'
        .. '"required":[]}',
    run = function(args)
      if launcher == nil then return 'this board is not a phone with a launcher' end
      local list = launcher.apps()
      if type(list) ~= 'table' then return 'the phone gave no apps' end
      -- **The names come from Java in UTF-8** and every result of this file is glass: the label is turned to the glass
      -- and the query with it, so the search still meets the letters of the answer (docs/30, docs/50).
      local query = glass(the_field(args, 'query')):lower()
      local out, total = {}, 0
      for i = 1, #list do
        local one = list[i]
        local id = tostring(one.id or '')
        local label = glass(one.label or '')
        local hay = (id .. ' ' .. label):lower()
        if query == '' or hay:find(query, 1, true) ~= nil then
          total = total + 1
          if #out < kAndroidAppsMost then out[#out + 1] = id .. ': ' .. label end
        end
      end
      if total == 0 then return 'no app of the phone matches that' end
      if total > #out then out[#out + 1] = string.format('... %d apps match: narrow the query', total) end
      return table.concat(out, '\n')
    end,
  },
  {
    name = 'android_open',
    keywords = 'obr obre obrir open abre abrir arrencar arranca iniciar inicia run launch app aplicacio aplicacion programa',
    description = 'Start an app of the phone by its package name (from android_apps) and wait for its window to be in front. Call it while lunokOS is in front: Android blocks an app started from the background.',
    parameters = '{"type":"object","properties":{"package":{"type":"string","description":"Package of the app, as android_apps gives it"}},'
        .. '"required":["package"]}',
    run = function(args)
      if launcher == nil then return 'this board is not a phone with a launcher' end
      local id = tostring(the_field(args, 'package') or '')
      if id == '' then return 'a package of an app is needed' end
      local t = the_phone_tree()
      if t ~= nil and tostring(t.window or '') ~= kOurPhone then
        return string.format('lunokOS is behind (the phone shows %s): call android_return first — Android blocks starting an app from the background',
                             tostring(t.window or ''))
      end
      local ok, err = launcher.run(id)
      if ok == nil then return 'the phone did not start ' .. id .. ': ' .. the_phone_why(err, 'refused') end
      if access == nil then return 'started ' .. id end
      local caps = access.caps()
      if caps == nil or caps.enabled ~= true or caps.bound ~= true then
        return 'started ' .. id .. ' (the accessibility service is off: its window cannot be read)'
      end
      local waited = 0
      while waited < kAndroidWaitMs do
        sys.delay(400):await()
        waited = waited + 400
        local now = access.tree()
        if now ~= nil and tostring(now.window or '') == id then return 'opened ' .. id end
        if stopped() then return 'stopped' end
      end
      local now = access.tree()
      return string.format('started %s, but the phone shows %s', id,
                           (now ~= nil) and tostring(now.window or '') or 'nothing')
    end,
  },
  {
    name = 'android_tree',
    keywords = 'tree arbre pantalla screen ui controls estructura veure mira mostra window finestra nodes quins estat llegeix',
    description = 'Read the tree of controls of the window of Android in front: id, class, words, actions and rectangle. While lunokOS is in front the window is this app: call android_global home or android_open first.',
    parameters = '{"type":"object","properties":{"max":{"type":"integer","description":"How many controls to print (default 60, at most 120)"}},'
        .. '"required":[]}',
    run = function(args)
      local t, why = the_phone_tree()
      if t == nil then return why end
      if tostring(t.window or '') == kOurPhone then
        return 'lunokOS is in front: this window is this app and not the phone. Call android_global home or android_open to put lunokOS behind'
      end
      local most = json.get_int(args, 'max') or kAndroidNodes
      if most <= 0 then most = kAndroidNodes end
      if most > kAndroidNodesMax then most = kAndroidNodesMax end
      return the_phone_lines(t, most)
    end,
  },
  {
    name = 'android_act',
    keywords = 'click clic toca tocar prem premer pulsar boto boton button act accio accion action escriu escriure escribir type text scroll focus llarg long',
    description = 'Send an action to a control of the phone: click, long_click, set_text (with text), scroll_forward, scroll_backward or focus. Use the id android_tree gave while lunokOS is behind.',
    parameters = '{"type":"object","properties":{"id":{"type":"integer","description":"The id of the control in android_tree"},'
        .. '"what":{"type":"string","description":"click, long_click, set_text, scroll_forward, scroll_backward or focus"},'
        .. '"text":{"type":"string","description":"The words of set_text"}},"required":["id","what"]}',
    run = function(args)
      local t, why = the_phone_tree()
      if t == nil then return why end
      if tostring(t.window or '') == kOurPhone then
        return 'lunokOS is in front: that id belongs to this app and not to the phone. Call android_global home or android_open first'
      end
      local id = json.get_int(args, 'id')
      if id == nil or id < 0 then return 'the id of a control of android_tree is needed' end
      local what = tostring(the_field(args, 'what') or ''):lower()
      if what == '' then what = 'click' end
      local words = the_field(args, 'text')
      if words == '' then words = nil else words = glass(words) end
      local ok, err = access.act(id, what, words)
      if ok == nil then return 'refused: ' .. the_phone_why(err, 'the phone refused the action') end
      sys.delay(kAndroidSettle):await()
      return string.format('%s %d done', what, id)
    end,
  },
  {
    name = 'android_global',
    keywords = 'back enrere atras home inici recents recent notificacions notificaciones notifications sistema system tornar sortir',
    description = 'Send a system action to Android: back, home, recents or notifications. The action home leaves lunokOS behind, where only back to an app that was open can bring it back.',
    parameters = '{"type":"object","properties":{"what":{"type":"string","description":"back, home, recents or notifications"}},'
        .. '"required":["what"]}',
    run = function(args)
      if access == nil then return 'this board does not have the accessibility service of a phone' end
      local what = tostring(the_field(args, 'what') or ''):lower()
      if what == '' then return 'an action of the system is needed: back, home, recents or notifications' end
      local ok, err = access.global(what)
      if ok == nil then return 'refused: ' .. the_phone_why(err, 'the phone refused the action') end
      sys.delay(kAndroidSettle):await()
      local t = access.tree()
      if t ~= nil then return string.format('%s done: the window is %s', what, tostring(t.window or '')) end
      return what .. ' done'
    end,
  },
  {
    name = 'android_return',
    keywords = 'tornar torna return back enrere lunokos sortir tancar acabar finish chat xat conversa finestra',
    description = 'Send the system back until lunokOS is the window in front of the phone again, so the conversation is on the screen. Call it when the work on the phone is done.',
    parameters = '{"type":"object","properties":{},"required":[]}',
    run = function(args)
      return back_to_lunokos()
    end,
  },
  }
  return tools
end

return M
