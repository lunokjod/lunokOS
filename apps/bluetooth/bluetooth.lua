-- bluetooth: what this board offers and what it listens to — the page of the radio (0.200.57).
--
-- **El commutador del capdamunt és el mateix pany que la clau del Bluetooth del panell desplegable de la barra** (l'amo:
-- *«ara fes el mateix per a bluetooth, On/off activar i desactivar devs, i posar-se en mode host»*): aquesta pàgina no inventa cap
-- commutador, crida `cfg.bt(on)`, que és `cfg::set_bt_on`, el mateix que prem la clau de la targeta i el mateix que `cfg bt on|off`.
--
-- **Què fa la pàgina**:
--   · **el costat dispositiu**: la placa s'ofereix com a teclat i ratolí (`cfg.bt`), i a més pot oferir el **nivell de la bateria**
--     (Battery Service) i la **consola del sistema** per BLE (Nordic UART Service), que són els dos serveis que `bt dev battery` i
--     `bt dev console` encenen al prompt;
--   · **el costat amfitrió** (l'amo: *«posar-se en mode host»*): la placa deixa de ser un teclat per als altres i es posa a
--     buscar-ne un —`bt.host_scan`, `bt.host_pair`, `bt.host_reconnect`, `bt.host_forget`—, i el que el teclat de l'altre escriu
--     entra al prompt com si vingués del cable (docs/50).
--
-- **Per què és una app i no una fila de Settings**: el mateix que el wifi —una llista d'aparells es mira dempeus i amb la ràdio a la
-- mà, i una fila que ha d'ensenyar un exploració no és una fila— (docs/45).

local caps = sys.caps()
if not caps.display then
  console.print('bluetooth: this board has no glass')
  return
end

local view = ui.caps()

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

local function line(scale)
  return scale * ui.line_height(1)
end

local kMargin = 20
local kRow = line(kBody) + 20
local kButton = line(kBody) + 20
local kGap = 12

-- ------------------------------------------------------------------ what the page has

local peers = {}      -- the last scan: {name, rssi, hid}
local hint = ''       -- what just happened, on the line under the switch
local host_view = false  -- which of the two pages is on the glass
local screen = nil
local pending = nil   -- the work a press leaves for the loop (the scan and the pair block)

-- ============================================================== the shape of the view (`state`, docs/30)

-- **QUINA DE LES DUES PÀGINES ERA AL VIDRE TORNA COM LA VA DEIXAR LA PERSONA** (la norma de la sessió `state` de docs/30 i
-- docs/45 §5 bis). Res més no hi va: els aparells i les exploracions són de la ràdio, i una pàgina que els recordés tindria una
-- segona veritat (docs/30).
local kStateBytes = 1024
local kLayout = 'v1'
local state_block = nil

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
  if block == nil then return false end
  block:clear()
  block:write(0, kLayout .. '\nhost=' .. (host_view and '1' or '0'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return false end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first = true
  for one in body:gmatch('[^\n]+') do
    if first then
      first = false
      if one ~= kLayout then return false end
    else
      local key, value = one:match('^([%w_]+)=(.*)$')
      if key == 'host' then host_view = (value == '1') end
    end
  end
  return not first
end

-- ------------------------------------------------------------------------ the doors

local build_device
local build_host
local scan_the_air
local pair_with

local function say(text)
  hint = text or ''
  if hint ~= '' then console.print('bluetooth: ' .. hint) end
end

local function give_back()
  if screen ~= nil then
    screen:release()
    screen = nil
  end
end

-- **El que arriba de fora és UTF-8 i la cara d'aquest sistema és Latin-1** (docs/46 D3): the name of a device is not ours —a phone
-- writes «Ratolí»— and a page that draws its bytes as they come says `RatolÃ-`. The two prefixes that carry U+0080 to U+00FF are
-- 0xC2 and 0xC3, o sigui que el que no és ASCII es pot tornar un byte i prou; el que no cap a la cara queda com una interrogació,
-- que és el que aquest sistema fa amb un glif que no té (docs/30, docs/46).
local function on_the_page(text)
  local out = {}
  local i = 1
  while i <= #text do
    local b = text:byte(i)
    if b == nil then break end
    if b < 0x80 then
      out[#out + 1] = string.char(b)
      i = i + 1
    elseif b == 0xC2 or b == 0xC3 then
      local next_byte = text:byte(i + 1) or 0x80
      out[#out + 1] = string.char((b - 0xC0) * 64 + (next_byte - 0x80))
      i = i + 2
    else
      out[#out + 1] = '?'
      i = i + 1
    end
  end
  return table.concat(out)
end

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

local function a_button(parent, width, height, text, on_click)
  local button = ui.button(width, height)
  if button == nil then return nil end

  button.background = 15
  button.border = 0
  button.on_click = on_click
  if text ~= nil and text ~= '' then
    local words = make_label(width - 16, text, kBody, 'center', 'middle')
    if words ~= nil then
      words:place(8, 4)
      button:add(words)
    end
  end
  parent:add(button)
  return button
end

-- **Una fila de casella**: el control del sistema amb la paraula a dins, que és com el Settings i el `life` el fan servir (docs/45).
local function a_switch(parent, word, state, on_change)
  local box = ui.checkbox(view.width - 2 * kMargin, kRow)
  if box == nil then return nil end

  box.checked = state == true
  local words = make_label(view.width - 2 * kMargin - 120, word, kBody, 'left', 'middle')
  if words ~= nil then
    words:place(104, 2)
    box:add(words)
  end
  box.on_change = function(self, checked)
    local kept = on_change(checked)
    self.checked = kept == true
    if words ~= nil then words.text = word end
    ui.present()
  end
  parent:add(box)
  return box
end

local function a_page()
  ui.clear(15)
  local page = ui.panel(view.width, view.height, 'vertical')
  if page == nil then
    console.print('bluetooth: there is no room for the page')
    return nil
  end
  page.padding = kMargin
  page.gap = kGap
  page:place(0, 0)
  return page
end

-- ============================================================== the device side

build_device = function()
  give_back()
  local page = a_page()
  if page == nil then return end

  local heading = make_label(view.width - 2 * kMargin, 'What this board offers', kBody, 'left', 'top')
  if heading ~= nil then page:add(heading) end

  -- **El pany de la ràdio: el mateix que la clau de la barra** (docs/30, docs/50).
  local ok, on = pcall(cfg.bt)
  a_switch(page, 'Bluetooth on', ok and on == true, function(checked)
    local asked, kept = pcall(cfg.bt, checked)
    local now = (asked and kept == true)
    say(now and 'The board offers itself as a keyboard and a mouse'
              or 'The board offers nothing, and the radio is off')
    return now
  end)

  -- **El teclat i el ratolí, un a un** (l'amo: *«i activar/desactivar teclat i mouse en mode dev»*): el mapa de reports que la placa
  -- anuncia porta els dos i no canvia, o sigui que el commutador diu **si aquesta placa escriu per aquell costat** (docs/30, docs/50).
  local ok_k, keyboard = pcall(bt.keyboard)
  a_switch(page, 'Keyboard', ok_k and keyboard == true, function(checked)
    local asked, kept = pcall(bt.keyboard, checked)
    say(asked and (kept == true and 'A keystroke goes to the other side' or 'Keystrokes stay here')
               or 'This build keeps no keyboard')
    return asked and kept == true
  end)

  local ok_m, mouse = pcall(bt.mouse)
  a_switch(page, 'Mouse', ok_m and mouse == true, function(checked)
    local asked, kept = pcall(bt.mouse, checked)
    say(asked and (kept == true and 'The pointer moves the other side' or 'The pointer stays here')
               or 'This build keeps no pointer')
    return asked and kept == true
  end)

  -- **Els dos serveis de dalt**: el que torna és el que queda, i encendre'ls encén el dispositiu si cal (docs/30, docs/50).
  local ok_b, battery = pcall(bt.battery)
  a_switch(page, 'Battery level', ok_b and battery == true, function(checked)
    local asked, kept = pcall(bt.battery, checked)
    say(asked and (kept == true and 'The battery level is readable over BLE' or 'The battery level is off the air')
               or 'The battery service did not come up')
    return asked and kept == true
  end)

  local ok_c, console_service = pcall(bt.console)
  a_switch(page, 'Console over BLE', ok_c and console_service == true, function(checked)
    local asked, kept = pcall(bt.console, checked)
    say(asked and (kept == true and 'The prompt is on the air: pair it and write into it' or 'The console is off the air')
               or 'The console did not come up')
    return asked and kept == true
  end)

  -- **L'estat d'aquest costat, en una línia**: connectat no és escoltat, i una persona que escriu al buit ha de poder saber-ho.
  local ok_c2, connected = pcall(bt.connected)
  local ok_r, ready = pcall(bt.ready)
  local state = 'nothing is connected'
  if ok_c2 and connected == true then
    state = (ok_r and ready == true) and 'a device is connected and listening' or 'a device is connected and not listening yet'
  end
  local status = make_label(view.width - 2 * kMargin, state, kSmall, 'left', 'top')
  if status ~= nil then page:add(status) end

  if hint ~= '' then
    local words = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
    if words ~= nil then page:add(words) end
  end

  a_button(page, view.width - 2 * kMargin, kButton, 'Host mode', function()
    host_view = true
    peers = {}
    save_state()
    build_host()
    -- **La pàgina de l'amfitrió és una vista a sobre de la del dispositiu** (docs/30): the pinch from big to small gives the
    -- device page back and the app hears `on_back`; a page the system does not know is on top is a pinch that closes the app.
    app.view_push()
  end)

  screen = page
  ui.present()
end

-- ============================================================== the host side

-- **Una fila de la llista d'aparells és un control de l'app** (docs/30 § «`ui.list` amb entrades»): el nom a l'esquerra i el que
-- l'aire ha dit a la dreta, dins del paper, el separador i el cercle de la fila, i el dit la prem allà on és. **El vincle el fa el
-- toc de la fila** (docs/30, docs/90).
local function add_peer(the_list, one, index)
  local width = view.width - 2 * kMargin
  -- **La nota cap sencera**: «-50 dBm  HID» és el text més llarg que aquesta columna ha de dir (docs/30, docs/85).
  local note_w = 205

  local row = ui.list_entry(width, kRow)
  if row == nil then return nil end

  local shown = (one.name ~= nil and one.name ~= '') and on_the_page(one.name) or '(no name)'
  local name = make_label(width - note_w - 24, shown, kBody, 'left', 'middle')
  if name ~= nil then
    name:place(12, 2)
    row:add(name)
  end

  local note = make_label(note_w, string.format('%d dBm%s', one.rssi or 0, one.hid and '  HID' or ''), kSmall, 'right', 'middle')
  if note ~= nil then
    note:place(width - note_w - 12, 2)
    row:add(note)
  end

  row.on_click = function() pending = function() pair_with(index) end end
  the_list:add(row)
  return row
end

build_host = function()
  give_back()
  local page = a_page()
  if page == nil then return end

  local heading = make_label(view.width - 2 * kMargin, 'Keyboards around', kBody, 'left', 'top')
  if heading ~= nil then page:add(heading) end

  local ok_s, status = pcall(bt.host_status)
  local state = ok_s and tostring(status) or 'no central role in this build'
  a_switch(page, 'Host on', ok_s and (status ~= 'off'), function(checked)
    local asked, kept = pcall(bt.host, checked)
    say(asked and (kept == true and 'The board listens for a keyboard of the others' or 'The host side is down')
               or 'The radio did not come up')
    return asked and kept == true
  end)

  local words = make_label(view.width - 2 * kMargin, 'the host is ' .. state, kSmall, 'left', 'top')
  if words ~= nil then page:add(words) end
  if hint ~= '' then
    local said = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
    if said ~= nil then page:add(said) end
  end

  a_button(page, view.width - 2 * kMargin, kButton, 'Scan for keyboards', function() pending = scan_the_air end)
  a_button(page, view.width - 2 * kMargin, kButton, 'Back', function()
    host_view = false
    peers = {}
    save_state()
    app.view_pop()
    build_device()
  end)

  -- **Els aparells de l'última exploració, en una llista de debò** (l'amo: *«scan wifi amb botons? FES UNA LLISTA UI»*, i aquesta
  -- pàgina és la mateixa): a row is a `ui.list_entry` —paper, separador i cercle—, el dit el prem on és i la llista gira les pàgines
  -- amb el peu del sistema. **El que fa el vincle és el toc de la fila** i no un botó amb cara de fila (docs/30 § «`ui.list` amb
  -- entrades», docs/90).
  if #peers == 0 then
    local none = make_label(view.width - 2 * kMargin, 'Nobody yet: press Scan', kSmall, 'left', 'top')
    if none ~= nil then page:add(none) end
  else
    local the_list = ui.list(view.width - 2 * kMargin, kRow)
    if the_list == nil then
      console.print('bluetooth: there is no room for the list of devices')
    else
      the_list.weight = 1
      the_list.row_height = kRow
      page:add(the_list)
      local first = nil
      for i = 1, #peers do
        local row = add_peer(the_list, peers[i], i)
        if row ~= nil and first == nil then first = row end
      end
      -- **El cercle comença a la primera fila del que s'ha explorat**: els aparells no es desen al bloc —una exploració és de la
      -- ràdio i no una forma que la persona deixi enrere—, o sigui que la fila on era el cercle tampoc no torna (docs/30).
      if first ~= nil then ui.focus(first) end
      local box = the_list:caps()
      console.print(string.format('bluetooth: list %d,%d %dx%d, row %d, %d row(s)', box.x, box.y, box.width, box.height,
                                  kRow, #peers))
    end
  end

  screen = page
  ui.present()
end

-- **L'exploració i el vincle bloquegen la ràdio**: es fan al torn del bucle i amb la pàgina ja dita, o sigui que el que la persona
-- llegeix mentre la ràdio escolta és «listening...» i no un vidre congelat (docs/30, docs/50).
scan_the_air = function()
  say('Listening for five seconds...')
  ui.present()
  local asked, found = pcall(bt.host_scan, 5000)
  peers = {}
  if not asked or type(found) ~= 'table' then
    say('The scan did not go: this build has no central role')
  else
    for i = 1, #found do
      local one = found[i]
      peers[#peers + 1] = { name = tostring(one.name or ''), rssi = tonumber(one.rssi) or 0, hid = one.hid == true }
    end
    say(string.format('%d device(s) around', #peers))
  end
  build_host()
end

pair_with = function(index)
  local one = peers[index]
  if one == nil then return end
  say('Pairing with ' .. ((one.name ~= nil and one.name ~= '') and on_the_page(one.name) or 'the device') .. '...')
  ui.present()
  local asked, kept = pcall(bt.host_pair, index)
  if asked and kept == true then
    say('Paired: what it writes comes to this console')
  else
    say('The device did not take the bond; the reason is in the log')
  end
  build_host()
end

-- **Un pessic de gran a petit torna la pàgina del dispositiu** (docs/30): the system has already given the view back, so this only
-- puts the device page on the glass again and stops saying the host side is the page.
function on_back(depth)
  give_back()
  host_view = false
  peers = {}
  save_state()
  console.print(string.format('bluetooth: back by the gesture, %d views left', depth or 0))
  build_device()
end

-- **Una vista que canvia de mida es redimensiona i no es torna a fer** (0.200.56): this page has no keyboard band, but a turned
-- board is a view of another width, i llavors sí que es torna a fer (docs/30).
function on_resize(width, height)
  if width == nil or height == nil then return end
  local turned = (width ~= view.width)
  view = { width = width, height = height }
  if turned then
    if host_view then build_host() else build_device() end
    return
  end
  if screen ~= nil then screen:resize(width, height) end
  ui.present()
end

-- **Una feina que ha deixat un botó es fa al torn següent**, fora del callback del control (docs/30, docs/90).
local function settle()
  if pending == nil then return end
  local work = pending
  pending = nil
  work()
end

-- ------------------------------------------------------------------------ the start

if not bt.available() then
  -- **Una placa sense ràdio ho diu i no ensenya una pàgina buida** (0.179.25, docs/30, docs/50).
  ui.clear(15)
  local page = ui.panel(view.width, view.height, 'vertical')
  if page ~= nil then
    page.padding = kMargin
    page:place(0, 0)
    local words = make_label(view.width - 2 * kMargin, 'This board has no Bluetooth', kBody, 'left', 'top')
    if words ~= nil then page:add(words) end
    screen = page
  end
  ui.present()
  console.print('bluetooth: this build carries no radio')
  while true do
    ui.present()
    sys.delay(50):await()
  end
end

load_state()

local ok_on, on = pcall(cfg.bt)
console.print(string.format('bluetooth: the switch is %s, %s, the host is %s',
                            (ok_on and on == true) and 'on' or 'off',
                            tostring(bt.connected() and 'connected' or 'nothing connected'),
                            tostring(bt.host_status())))

if host_view then build_host() else build_device() end

function on_pause() save_state() end
function on_save() save_state() end
function on_close() save_state() end

while true do
  settle()
  ui.present()
  sys.delay(50):await()
end
