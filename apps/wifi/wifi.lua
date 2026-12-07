-- wifi: the networks this board knows and the ones around it — the app that manages the radio (0.200.56).
--
-- **El commutador del capdamunt és el mateix pany que la clau del Wi-Fi del panell desplegable de la barra** (l'amo: *«L'on/off es
-- un candau per software, la radio sempre apagada i només s'obre quan es necessari. i aquest candau es el mateix que el del panell
-- desplegable superor de la barra»*). O sigui que aquesta pàgina **no inventa cap commutador**: crida `cfg.wifi(on)`, que és
-- `cfg::set_wifi_on`, el mateix que prem la clau de la targeta del sistema i el mateix que `cfg wifi on|off` al prompt. El que diu
-- aquest pany és «la ràdio pot treballar»: la ràdio no es queda encesa, s'aixeca per a la feina que la demana i es torna a tancar
-- tres segons després de l'última (docs/30, docs/75).
--
-- **Què fa la pàgina**:
--   · **les xarxes que la placa sap**, una fila per xarxa, amb la que va funcionar l'última marcada —`net.known()`—; una fila
--     s'obre amb el dit o amb el cercle i porta a la seva pàgina, que és on es pot unir o treure de la llista;
--   · **les que hi ha a prop**, amb `net.scan()`, i la fila d'una que no és a la llista porta a la pàgina d'escriure la clau;
--   · **una xarxa es pot treure** amb la paperera de la seva fila, i la paperera pregunta abans: una clau esborrada per un dit que
--     anava a una altra banda és una xarxa que s'ha de tornar a escriure (docs/30).
--
-- **Per què és una app i no una fila de Settings**: el mateix raonament que el rellotge o les cares —una pàgina que creix tant que
-- ja no és una fila de res— i, sobretot, que **una llista de xarxes és una cosa que es mira dempeus i no un ajust** (docs/45).

local caps = sys.caps()
if not caps.display then
  console.print('wifi: this board has no glass')
  return
end

local view = ui.caps()

-- **Els tamanys de la casa, en píxels de línia** (docs/45): the step of the face is asked once and every size is a number of
-- steps, o sigui que la pàgina es veu igual amb la cara del disc i amb la taula del flaix.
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
-- **Una llista no es llegeix com un paràgraf** (1.0.4): a row of names is the size the house gives a list —`scale_for(33)`, the
-- same one the About and the App info use— i no el cos de llegir. Amb el cos, un nom de xarxa de trenta-dos caràcters no hi cabia
-- i la fila era tan alta que la llista ensenyava quatre noms on n'hi caben deu (l'amo: *«el text es massa gran per el tamany de
-- les cel.les»*, docs/30, docs/45).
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
local hint_label = nil -- **la línia on es diu, sempre a la pàgina** (0.200.59), perquè una exploració de vint segons ho pugui dir
local screen = nil    -- the control of the page that is up
local card = nil      -- the question of an erase, when there is one
local pending = nil   -- what a card's answer asked for, done in the next turn (docs/30)
local kb = nil        -- the band of the system, asked once

-- **El que s'està escrivint per unir-se a una xarxa** (the join screen): the name and the key are in the RAM of this run and
-- **not** in the session block: the shape of a page is one thing and the key of a network is a secret that does not go to the
-- card (docs/30, docs/70).
local joining = nil
local joining_where = 'new'
local type_ssid = ''
local type_pass = ''
local type_focus = 'ssid'

-- ============================================================== the shape of the view (`state`, docs/30)

-- **LA FILA QUE MIRAVA, LA PÀGINA DE LA LLISTA I QUINA LLISTA ERA AL VIDRE TORNEN COM LES VA DEIXAR LA PERSONA** (la norma de la
-- sessió `state` de docs/30 i docs/45 §5 bis): the row with the ring (`focus`, **pel nom de la xarxa** i no pel número de fila, que
-- es mou quan una xarxa entra o surt de la llista), the page of the list (`page`, que el control acota a les que hi ha avui) i
-- quina de les dues llistes era al vidre (`mode`). Les xarxes no hi són: són de la placa, i una
-- pàgina que les recordés en tindria una segona veritat (docs/30). **La clau que s'està escrivint tampoc no hi és**: a secret does
-- not go into a block the kernel writes to the card (docs/30, docs/70).
local kStateBytes = 1024
local kLayout = 'v2'
local state_block = nil

local function the_state()
  -- **Un bloc que el sistema s'ha quedat no es pot fer servir** (0.192.55): it is the first thing the allocator gives back when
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

-- **El que ha passat, dit a la pàgina i al registre**: a page that only says it on the console says it to nobody, and a line of
-- the log is what a person reading a bug report has (docs/30, docs/75).
-- **I el que es diu arriba al vidre abans de l'espera** (0.200.59): the line used to be built only by `build_list`, so a `say` just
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
  -- **Una etiqueta alliberada no es toca** (0.200.59): the page that held it is gone, o sigui que la línia es torna a demanar a
  -- `build_list` i fins llavors un `say` només va al registre (docs/30, docs/90).
  hint_label = nil
end

local function close_card()
  if card ~= nil then
    card:release()
    card = nil
  end
  if screen ~= nil then ui.focus(screen) end
end

-- **Una clau no es veu fins que la persona la vol veure**: `net.known()` la porta —és el que la comanda `wifi` ja ensenya— i
-- la pàgina la tapa, que és el que fa que una pàgina que s'ensenya a algú altre no ensenyi les claus de casa (docs/30, docs/50).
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

-- **Un botó de la casa**: paper, cap vora, la paraula del botó i el dit o el cercle que el prem (docs/30, docs/45).
--
-- **La paraula la pinta el botó i no una etiqueta filla** (0.200.59): a `ui.button` li toca el seu mot —`title`— i el dibuixa
-- ell mateix amb la tinta que li correspon a cada estat, paper sobre tinta quan té el cercle o el dit. Amb una etiqueta a dins,
-- el botó que es repinta (el cercle que hi arriba, el dit que el prem) cobreix els píxels de la filla i, si la filla no torna a
-- dibuixar-se en aquell mateix pass, el que queda al vidre és **una barra de tinta amb cap paraula** (vist a l'emulador prement
-- `Scan`: 32 000 píxels foscos i cap de clar). És el camí que el propi control té des de la 0.97.0 (docs/30, docs/92).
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

-- **La pregunta d'una esborrada és una targeta del sistema** (docs/30): `ui.dialog` amb el seu títol, el seu text i els dos
-- botons, i la feina de debò es fa al torn següent (`pending`), perquè un control no es pot alliberar dins de la seva pròpia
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

-- **Una fila de la llista és un control de l'app i no un dibuix de dades** (docs/30 § «`ui.list` amb entrades»): la fila pinta el
-- seu paper, el seu separador i el cercle, el dit la prem on és i la llista gira les pàgines amb el peu del sistema (l'amo: *«scan
-- wifi amb botons? FES UNA LLISTA UI»*). **I no una llista de dades** (`items`): una fila de dades no rep el toc —el despatx de
-- l'activació no té cap branca per a ella—, i això és el que va fer que la primera versió d'aquesta pàgina fos un pany de botons
-- amb cara de llista (docs/30, docs/90).
local function add_network(the_list, one, where)
  local width = view.width - 2 * kMargin
  -- **L'amplada de la nota és la del text més llarg que hi va** (vist a l'emulador: `-50 d…`): «-50 dBm» a la llista de l'aire i
  -- «last» a la de la placa, o sigui que la columna de la dreta ha de cabre-hi sencera (docs/30, docs/85). **Vuitanta és el que
  -- demana a la mida de la llista** (1.0.4): cent quaranta era l'amplada de quan el nom anava amb el cos, i es menjava un tros de
  -- nom per una paraula de quatre lletres (docs/30).
  local note_w = 80

  local row = ui.list_entry(width, kListRow)
  if row == nil then return nil end

  local name = make_label(width - note_w - 24, one.ssid, kList, 'left', 'middle')
  if name ~= nil then
    name:place(12, 2)
    row:add(name)
  end

  -- **Les dues notes de la dreta**: la força del senyal a la llista de l'aire i la marca de la que va funcionar a la de la placa.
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
  -- **El cercle diu quina xarxa mira la persona i el bloc en desa el nom** (docs/30): a name and not a number, perquè una xarxa que
  -- entra o surt de la llista mou totes les files de sota.
  row.on_focus = function(self, on)
    if not on then return end
    shape.focus = one.ssid
    save_state(shape)
  end

  the_list:add(row)
  return row
end

-- **La pàgina del commutador i les dues llistes.** The lock is the first control of the page because it is what the page is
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
      -- **El que queda i no el que s'ha demanat**: a radio that does not come up undoes the switch, and the page says the same
      -- thing the key of the bar says (docs/30, docs/50).
      local now = (asked and kept == true)
      self.checked = now
      if words ~= nil then words.text = now and 'Wi-Fi on' or 'Wi-Fi off' end
      -- **Una línia de la pàgina i no una frase de registre** (0.200.59): the message of a `say` is read on the glass, so it fits
      -- the width of the page —`ui.label` shortens a long text with `...` and a sentence that ends in `f...` says less than a short
      -- one—; el que es perd de detall ja el diu el registre (docs/30, docs/90).
      say(now and 'The radio may work' or 'The radio is off again')
      ui.present()
    end
    page:add(lock)
  end

  -- **La línia del que ha passat hi és sempre, encara que no digui res** (0.200.59): amb la caixa reservada, un missatge no mou
  -- la pàgina sencera cap avall —que és una passada de tinta per una línia— i, sobretot, hi ha on escriure abans d'esperar la ràdio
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
  -- **Els dos botons són botons i les files són files** (0.200.58): la llista de sota és una `ui.list` d'entrades i el que es prem
  -- aquí és el que fa alguna cosa a la llista sencera —explorar, afegir, tornar a la de la placa— (docs/30, docs/90).
  local primary = nil
  -- **El cercle que la pàgina vol** (docs/30): the row with the ring, or the button the page offers when there is no row. It is
  -- put on the glass **after the page is composed**, perquè una fila que encara no té caixa no és una parada del dial.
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
      -- **La pàgina de l'altra llista no vola**: two lists are two sets of rows, and the page of the ones around is not a page of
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
    -- **Una llista buida ho diu amb una paraula i no amb una llista de cap fila** (docs/30).
    local words = make_label(view.width - 2 * kMargin, (mode == 'found') and 'Nothing around' or 'No network saved',
                             kBody, 'left', 'top')
    if words ~= nil then page:add(words) end
    ring = primary
  else
    the_list = ui.list(view.width - 2 * kMargin, kListRow)
    if the_list == nil then
      console.print('wifi: there is no room for the list of networks')
    else
      -- **El que sobra de la pàgina és de la llista** (docs/30): `weight` li dona la cambra que deixen el pany, el títol i els
      -- botons, i el peu del sistema es queda la seva banda per sota de l'última fila.
      the_list.weight = 1
      the_list.row_height = kListRow
      page:add(the_list)

      local rows = {}
      for i = 1, #around do
        rows[i] = add_network(the_list, around[i], mode)
      end

      -- **La pàgina és del control i el bloc la desa** (0.179.4, docs/30): a page that is not there any more —una xarxa oblidada
      -- és una fila menys— la llista l'acota ella sola, i el que ha quedat és el que s'escriu al bloc.
      if shape.page > 1 then the_list.page = shape.page end
      local wanted = nil
      for i = 1, #around do
        if shape.focus ~= nil and around[i].ssid == shape.focus then wanted = rows[i] end
      end
      ring = wanted or rows[1]
      shape.page = the_list.page
      save_state(shape)
      -- **Girar la pàgina és un canvi de forma** (docs/30): the list says so and this file does not read a gesture to know it.
      the_list.on_page = function(self, now_page)
        shape.page = now_page
        save_state(shape)
      end
    end
  end

  -- **El cercle és el de la casa** (docs/30, i ho fa igual l'About): la fila amb el cercle o el botó que la pàgina ofereix quan no
  -- hi ha cap fila, demanat abans del `present` com a tota la resta de pàgines —el dial el mou d'allà en endavant i el primer
  -- gir de pàgina el posa a la fila de dalt, que és el que fa una llista amb entrades.
  if ring ~= nil then ui.focus(ring) end

  screen = page
  ui.present()

  -- **La cambra és la que el panell ha donat i no la que s'ha demanat** (docs/85): la línia es diu amb la pàgina ja col·locada
  -- —abans del `present` la caixa de la llista encara és zero— i és el que una prova llegeix per saber que la pàgina es va fer
  -- sencera i on ha de caure el dit.
  if the_list ~= nil then
    local box = the_list:caps()
    console.print(string.format('wifi: list %d,%d %dx%d, row %d, %d row(s)', box.x, box.y, box.width, box.height,
                                kListRow, #around))
  end
end

-- **La pàgina d'una xarxa** (0.200.56): el seu nom, la seva clau, i els dos botons que hi fan una cosa. **És una vista pròpia**
-- damunt la llista (`app.view_push`), com el detall de l'About: a card over a page is a card the page under it can paint over,
-- and the keyboard band changes the size of the view while the question is up (docs/30, docs/90).
-- **`ask_the_band`** (1.0.4): building this page is one thing and asking the system for the band of the keyboard is another, i la
-- mida nova del vidre torna a fer la pàgina **sense** demanar la banda —demanar-la faria dir al sistema que el vidre ha canviat,
-- que és una altra pàgina i una altra banda, i això és el bucle de reconstruccions amb el vidre en blanc de la 0.200.56 (docs/30).
open_network = function(one, where, ask_the_band)
  give_back()

  -- **Entrar-hi és empènyer una vista** (docs/30): the pinch from big to small gives the list back and the app hears `on_back`;
  -- a page that the system does not know is on top is a pinch that closes the app. **I una pàgina que es torna a fer —el gir, la
  -- tornada del teclat— no n'empeny cap**: es mira si ja hi érem abans de tocar el comptador de la finestra.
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

  -- **El que la xarxa desada ja té es diu, i no s'amaga**: a person who wrote a key wrong wants to see it; the box is a mask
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

  -- **Els dos botons són dos controls i no un panell**: el mateix motiu que la pàgina de la llista —a panel after a weighted
  -- child is left at the origin— i, a més, aquí el que té el pes és la molla que empeny el peu cap avall, que és el que fa
  -- l'About amb el seu `Back` (docs/30, docs/90).
  do
    -- **I unir-se també es fa al torn del bucle**: a promise awaited inside the click is `E_NOTASK`, i el que el botó deixa és
    -- la feina (docs/30, docs/90).
    a_button(page, view.width - 2 * kMargin, kButton, (where == 'saved') and 'Join' or 'Save and join', function()
      local ssid, key = type_ssid, type_pass
      pending = function() join_now(ssid, key, where) end
    end)
    if where == 'saved' then
      -- **I una xarxa es treu des de la seva pàgina i no amb una paperera a la fila** (0.200.56): a trash inside a row is one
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

  -- **La caixa que s'escriu primer té el cercle i el teclat**: a person who opens this page wants to type, and the system's band
  -- goes up when a box that takes keys has the focus (docs/30).
  local first = (type_focus == 'ssid') and name_box or pass_box
  if first ~= nil then
    ui.focus(first)
    local band = the_keyboard()
    if band ~= nil then
      -- **La caixa és nova i la banda ha de saber a qui escriu**; si la banda ja és a dalt es queda com és, i si aquesta pàgina
      -- torna a fer-se perquè el vidre ha canviat de mida no es torna a demanar (1.0.4, docs/30).
      band.target = first
      if ask_the_band ~= false then band:show('alpha') end
    end
  end

  if entering then app.view_push() end

  -- **Quina xarxa i de quina llista és al vidre, i quantes pàgines té l'app a sobre de la primera** (docs/30, docs/85): the page
  -- has no other line to say it, i és el que una prova llegeix per saber que el dit va obrir la fila que havia d'obrir i que la
  -- pàgina d'una xarxa és una vista que el pessic pot tornar.
  console.print(string.format('wifi: page of %s, %s, %d view(s)',
                              (type_ssid == '') and '(a new one)' or type_ssid, where, app.view()))
end

-- **Sortir de la pàgina d'una xarxa és una sola cosa** (docs/30): baixar la vista que s'havia empès, amagar la banda del teclat que
-- la pàgina havia demanat i deixar de dir que hi ha una xarxa oberta. El que es posa al vidre després ho diu qui la crida.
leave_network = function()
  give_back()
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  joining = nil
  app.view_pop()
end

-- **Un pessic de gran a petit torna la llista** (docs/30): el sistema ja ha baixat la vista, o sigui que això només torna a posar la
-- pàgina de sota al vidre i deixa de dir que hi ha una xarxa oberta.
function on_back(depth)
  give_back()
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  joining = nil
  console.print(string.format('wifi: back by the gesture, %d views left', depth or 0))
  build_list()
end

-- **L'aire, quan la persona ho demana**: the scan goes through the queue like every job of the radio, i el que torna és un
-- número —quants punts d'accés hi ha per llegir— i no una llista (docs/30).
scan_the_air = function()
  say('Looking around...')
  ui.present()
  found = {}
  local asked, answer = pcall(function() return net.scan(20000):await() end)
  local count = (asked and type(answer) == 'number') and answer or 0
  if not asked then
    local code = (type(answer) == 'table') and answer.code or nil
    say(string.format('No scan: %s', (code == 'E_BUSY') and 'the radio is doing something else' or tostring(code or answer)))
  else
    for i = 1, count do
      local ok, one = pcall(net.scan_record, i)
      if ok and one ~= nil and one.ssid ~= nil and one.ssid ~= '' then
        found[#found + 1] = { ssid = one.ssid, rssi = one.rssi }
      end
    end
    -- **El número el diu el títol de la llista i no la línia de sota**, o la pàgina diria el mateix dues vegades (vist a l'emulador).
    hint = ''
    console.print(string.format('wifi: %d networks around', #found))
  end
  mode = 'found'
  shape.mode = 'found'
  -- **L'aire és una altra llista i comença per la primera pàgina** (docs/30): el que s'ha explorat no té res a veure amb la pàgina
  -- on era la llista de la placa.
  shape.page = 1
  save_state(shape)
  build_list()
end

-- **Unir-se a una xarxa és una promesa esperada al torn del bucle** (docs/30): `net.add` desa la xarxa i s'hi uneix en una sola
-- promesa i una que ja és a la llista només s'hi uneix, que és el que fa `net.connect`. El termini és el de la casa —vint segons—
-- i el que no pot passar és que l'app es quedi sense resposta sense dir-ho (docs/30, docs/50).
join_now = function(ssid, key, where)
  if ssid == nil or ssid == '' then
    say('A network needs a name')
    ui.present()
    return
  end
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  -- **Una clau que s'ha escrit és la que val, i s'ha de desar** (0.200.59): `net.connect` associa amb la clau que li dones i **no
  -- toca la llista**, o sigui que una clau corregida en aquesta pàgina funcionava i la volta següent tornava a començar amb la
  -- dolenta —el que la persona acabava de veure era una xarxa que anava i tornava—. `net.add` desa la parella i comença la volta
  -- per aquella, que és exactament «uneix-te a aquesta»; i quan la clau és la que ja hi ha, `net.connect` s'estalvia l'escriptura a
  -- la botiga (docs/30, docs/50).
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

-- **Una vista que canvia de mida es torna a fer**: the keyboard's band takes the bottom of the glass and the system says so
-- with `on_resize`; la pàgina que hi ha és la que es torna a construir amb la mida nova (docs/30).
local resizing = false  -- the page is being built again right now: a second size in the same breath is the same page

function on_resize(width, height)
  if width == nil or height == nil then return end
  view = { width = width, height = height }
  -- **Una mida dins d'una altra mida és la mateixa pàgina** (1.0.4): `band:show` es crida mentre la pàgina s'està fent i el sistema
  -- contesta aquí mateix, o sigui que aquest camí es torna a trobar dins seu. El que es fa és la pàgina **una vegada** amb la mida
  -- bona —que ja és a `view`— i no una pàgina dins d'una pàgina (docs/30, docs/90).
  if resizing then return end
  resizing = true
  -- **Una mida nova és una pàgina que es torna a fer** (1.0.4, l'amo: *«Tampoc refresca bé si tanco el teclat»*): `kb:show` li
  -- pren la meitat de baix al vidre i en marxar la hi torna, i el sistema ho diu aquí. Redimensionar el control i prou deixava
  -- la meitat que la banda tapava **com estava** —blanca, o amb l'ombra de les caixes de la clau—, perquè el que no ha canviat no
  -- es torna a pintar; el que fa això és la pàgina amb la cambra que té ara (docs/30, docs/90).
  --
  -- **I la banda no es demana aquí**: això és el que va fer el bucle de la 0.200.56, i el tercer argument és exactament això. El
  -- que sí que es torna a dir és a qui escriu, perquè les caixes de text són controls nous.
  console.print(string.format('wifi: the glass is %dx%d, the page built again', width, height))
  if joining ~= nil then
    open_network({ ssid = type_ssid, pass = type_pass }, joining_where, false)
  else
    build_list()
  end
  resizing = false
end

-- **Una pregunta que s'ha contestat es fa al torn següent**: releasing the card and building the page inside the callback of a
-- control of that page is a control freeing itself, which is what this system does not let happen (docs/30, docs/90).
function settle()
  if pending == nil then return end
  local work = pending
  pending = nil
  work()
end

-- ------------------------------------------------------------------------ the start

if not caps.net_wifi then
  -- **Una placa sense ràdio ho diu i no ensenya una llista buida** (0.179.25): a page of a radio that is not there is a page
  -- that lies about what it can do (docs/30, docs/50).
  ui.clear(15)
  local page = ui.panel(view.width, view.height, 'vertical')
  if page ~= nil then
    page.padding = kMargin
    page:place(0, 0)
    local words = make_label(view.width - 2 * kMargin, 'This board has no radio', kBody, 'left', 'top')
    if words ~= nil then page:add(words) end
    local under = make_label(view.width - 2 * kMargin, 'The networks are the system\'s, and this build does not carry a Wi-Fi driver.',
                             kSmall, 'left', 'top')
    if under ~= nil then page:add(under) end
    screen = page
  end
  ui.present()
  console.print('wifi: this build carries no radio')
  while true do
    ui.present()
    sys.delay(50):await()
  end
end

refresh_saved()

-- **La forma que la persona va deixar, llegida abans de col·locar res** (docs/30): the page, the row with the ring and which of
-- the two lists. A number that is not a number and a name that is not in the list are dropped here.
local was = load_state()
if was ~= nil then
  if was.focus ~= nil and was.focus ~= '' then shape.focus = was.focus end
  if was.mode == 'found' or was.mode == 'saved' then shape.mode = was.mode end
  -- **La pàgina es valora abans de fer-la servir** (docs/30): a number that is not a number is the first page, and one that is not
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
