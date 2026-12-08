-- cameras: les càmeres d'aquesta casa i les seves fotos (1.1.7).
--
-- **Aquesta app no inventa cap protocol**: la càmera d'aquest sistema s'anuncia per mDNS com a `_lunokcam._tcp` i publica la
-- seva foto a `/take_picture/` amb la clau a la URL (docs/47). El que fa això és trobar-les, dir-ne els noms i **ensenyar el que
-- veuen**, que és l'única cosa que una persona vol fer amb una càmera.
--
-- **El certificat de la càmera és autosignat i la connexió va xifrada sense validar-lo** (1.2.5, docs/30, docs/47): la càmera es
-- fabrica el seu certificat al primer arrencada i cap autoritat l'avala, o sigui que el client **no en pot comprovar l'origen**. El
-- que sí que es pot fer, i és el que es fa, és **xifrar**: `insecure` deixa la sessió xifrada amb el certificat que el servidor
-- dona —la clau de la URL i la foto no viatgen en clar— i el que no es pot afirmar és que el servidor sigui qui diu ser. Fixar-lo
-- de debò demanaria tenir el PEM abans de parlar-hi, i això vol dir o una porta en clar a la càmera o acceptar-lo a cegues: cap
-- de les dues és millor que el xifrat sol. La petjada que la càmera anuncia per mDNS es continua mostrant, perquè una persona la
-- pugui comparar amb la del consola de la càmera.
--
--   run cameras        la llista de càmeres, i un toc per veure-hi
--
-- **La clau la dona la persona** (la càmera la treu pel consola quan arrenca): es demana una vegada per càmera, es desa a
-- `fs.data` i no torna a sortir. I la foto es **baixa a un fitxer** i es pinta des d'allà, que és el que fa que un JPEG de cent
-- kilobytes no passi pel heap de ningú (docs/30, docs/75).

local view = ui.caps()

-- A step of the face is eleven pixels of line with the bold face of the disk and seven with the table of the flash, so the
-- sizes are asked in pixels and the face answers with the steps it has (docs/30).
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
local kMargin = 20
local kRow = ui.line_height(kBody) + 20
local kButton = ui.line_height(kBody) + 20
local kGap = 12
local kNoteWidth = 240 -- the column of the right: the address of the camera, in the small face
-- **El mode de les pàgines és el barat i no el bonic** (0.3.5, i és el que va fer sortir el `Task watchdog` a la placa): una pàgina
-- sencera en setze grisos (`gl16`, el mode per defecte d'`ui.present()`) són segons de forma d'ona en aquest vidre —els dos fils
-- d'epdiy giren a la prioritat més alta i la tasca IDLE dels dos nuclis no corre mentre dura— i la llista i la pàgina d'una càmera
-- són lletra negra sobre blanc, que no necessiten cap gris. `du` és el mode que fan servir `settings`, `files` i el rellotge pel
-- mateix motiu: el que canvia és una fila i no una fotografia (docs/30, docs/50, docs/95).
local kCheapMode = 'du'
-- **La foto sí que vol els grisos, i `gl16` i prou**: `gc16` és la passada més neta i la més cara de totes, i el que guanya sobre
-- `gl16` en un JPEG no es veu a quinze centímetres (docs/30, docs/47).
local kPictureMode = 'gl16'

local function line(scale)
  return scale * ui.line_height(1)
end

-- ------------------------------------------------------------------ what the page has

local found = {}      -- the last find: {name, host, port, txt}
local manual = {}     -- les que s'han donat a mà: `run cameras 192.168.1.41`
local known = {}      -- la llibreta: les que ja s'han vist alguna vegada, amb el nom, l'adreça i (a part) la clau
local open_name = nil -- the camera on the glass, or nil for the list
local hint = ''       -- what just happened, on the line under the list
local hint_label = nil
local screen = nil
local pending = nil   -- the work a press leaves for the loop
local type_key = ''   -- the key being typed
local showing = nil   -- the path of the picture on the glass, or nil
local picture_box = {x = 0, y = 0, w = 0, h = 0}

-- ============================================================== the shape of the view (`state`, docs/30)

-- **Només quina càmera era al vidre** (docs/30, docs/45 § 5 bis): la llista és de la xarxa —una altra passada i pot ser una
-- altra— i el que la persona va deixar és **de quina càmera estava mirant la foto**. El nom i no l'índex: l'ordre de la xarxa
-- no és el de ningú.
local kStateBytes = 256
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
  block:write(0, kLayout .. '\nopen=' .. (open_name or ''))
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
      if key == 'open' and value ~= nil and value ~= '' then open_name = value end
    end
  end
  return not first
end

-- ------------------------------------------------------------------------ the house helpers

local build
local build_list
local build_camera
local look_around
local show_picture
local take_picture
local open_camera

local function say(text)
  hint = text or ''
  if hint_label ~= nil then hint_label.text = hint end
  if hint ~= '' then console.print('cameras: ' .. hint) end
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
  button.scale = kBody
  button.title = text or ''
  button.on_click = on_click
  parent:add(button)
  return button
end

local function a_page()
  ui.clear(15)
  local page = ui.panel(view.width, view.height, 'vertical')
  if page == nil then
    console.print('cameras: there is no room for the page')
    return nil
  end
  page.padding = kMargin
  page.gap = kGap
  page:place(0, 0)
  return page
end

local function give_back()
  if screen ~= nil then
    screen:release()
    screen = nil
  end
  hint_label = nil
end

-- ------------------------------------------------------------------------ the small data

-- **El que es desa de cada càmera, pel seu nom**: la clau que la persona ha escrit, el certificat que es va fixar i l'última
-- foto. Són tres fitxers d'aquesta app i viuen a `/data/cameras/` (docs/70).
local function data_file(name, ext)
  return fs.data(name .. '.' .. ext)
end

-- **Una porta que refusa torna una taula i no una excepció** (docs/30): `code` i `message` són el que una persona pot llegir,
-- i `tostring` d'una taula és una adreça de memòria que no diu res.
local function why_of(reason)
  if type(reason) == 'table' then
    local code = tostring(reason.code or 'E_?')
    if reason.message ~= nil and tostring(reason.message) ~= '' then return code .. ': ' .. tostring(reason.message) end
    return code
  end
  return tostring(reason)
end

local function read_text(path)
  local kept = fs.read(path)
  if type(kept) ~= 'string' or kept == '' then return nil end
  return (kept:gsub('%s+$', ''))
end

-- **`fs.write` torna el nombre de bytes i no `true`** (1.2.0, i era el forat pel qual les claus no es quedaven): comparar-ho amb
-- `true` feia que tota escriptura semblés fallida —el fitxer s'escrivia i l'app deia «it could not be kept» i s'aturava—, o sigui
-- que una clau escrita a mà no arribava mai al disc. El que compta és que el número sigui el de la cadena que s'ha donat (docs/30).
local function write_text(path, text)
  local wrote, why = fs.write(path, text)
  if type(wrote) ~= 'number' or wrote <= 0 then
    say('it could not be kept: ' .. why_of(why))
    return false
  end
  return true
end

-- El TXT d'una troballa és `kind=camera;name=…;cert=…`, i el que compta és el nom i no la posició (docs/30).
local function field_of(txt, wanted)
  if type(txt) ~= 'string' then return nil end
  for pair in txt:gmatch('[^;]+') do
    local key, value = pair:match('^([^=]+)=(.*)$')
    if key == wanted then return value end
  end
  return nil
end

-- **I la llibreta de les que ja s'han vist** (1.2.0, l'amo: *«guarda el nom mdns i la key, així la propera que veiem la càmera
-- no cal key»*): una línia per càmera amb `nom`, `host` i `port`, a `known.txt`. Serveix per a dues coses que el nom sol no fa:
--   · la càmera **apareix a la llista encara que l'mDNS no contesti** en aquell moment, que és el que passa el dia que el
--     multicast està tallat;
--   · i **el nom i l'adreça són la mateixa càmera**. Una càmera donada a mà es diu `192.168.1.41` i la mateixa, per mDNS, es diu
--     `lunokos-5346`: qui escriu la clau una vegada no l'ha d'escriure per cada nom amb què la càmera es presenti. La clau es busca
--     pel nom **i per l'adreça** (docs/47, docs/70).
local function known_file() return fs.data('known.txt') end

local function read_known()
  local kept = fs.read(known_file())
  known = {}
  if type(kept) ~= 'string' then return end
  for line in kept:gmatch('[^\n]+') do
    local name, host, port, tls = line:match('^([^\t]*)\t([^\t]*)\t(%d+)\t([01])$')
    if name ~= nil and name ~= '' and host ~= nil and host ~= '' then
      -- **Un nom sense domini es demana com a `.local`** (0.3.4): l'mDNS de la càmera dona el host **sense** el `.local`, i la
      -- llibreta d'una versió anterior va desar aquell nom tal qual. `getaddrinfo` amb `lunokos-5346` i prou torna `202` —no és
      -- cap nom que el resoledor sàpiga buscar— i la foto no arriba mai (`E_HTTP: could not open the page`): el que es pregunta
      -- és el nom mDNS sencer, que és el que la càmera anuncia (docs/47, docs/50).
      if not host:find('%.', 1) then host = host .. '.local' end
      known[#known + 1] = {
        name = name,
        host = host,
        port = tonumber(port) or 443,
        -- **El xifrat es desa amb la càmera** (1.2.0): una que no xifra ha de continuar sense xifrar quan torna de la llibreta, i
        -- abans s'hi escrivia sempre `tls=1`, o sigui que una donada amb `http://` es tornava a demanar per HTTPS i no hi havia
        -- manera d'encertar-la (docs/47).
        txt = 'kind=camera;tls=' .. tls .. ';path=/take_picture/;shot=vga',
      }
    end
  end
end

-- **Recordar-ne una** (i no repetir-la): s'escriu la llibreta sencera, que són vuit línies i no costa res.
-- **La llibreta desa on és la càmera i no com es diu** (0.3.4): `host` hi era el nom de l'mDNS, i un nom només es resol mentre
-- l'mDNS contesta —justament el dia que la llibreta serveix és el dia que no contesta—. El que s'hi escriu és l'adreça que ha vingut
-- amb la resposta quan n'hi ha, i el nom només quan no hi ha hagut cap adreça (docs/47, docs/70).
local function where_to_keep(one)
  if one.address ~= nil and one.address ~= '' then return one.address end
  return one.host
end

local function remember(one)
  if one == nil or one.name == nil or one.name == '' or one.host == nil or one.host == '' then return end
  one = { name = one.name, host = where_to_keep(one), port = one.port, txt = one.txt, address = one.address }
  local secure = (field_of(one.txt, 'tls') ~= '0') and '1' or '0'
  local function write_it()
    local out = {}
    for j = 1, #known do
      out[#out + 1] = string.format('%s\t%s\t%d\t%s', known[j].name, known[j].host, known[j].port,
                                    (field_of(known[j].txt, 'tls') ~= '0') and '1' or '0')
    end
    write_text(known_file(), table.concat(out, '\n') .. '\n')
  end
  for i = 1, #known do
    if known[i].name == one.name or known[i].host == one.host then
      -- **El nom no es canvia** (1.2.0): si la càmera ja era a la llibreta amb el nom de l'mDNS i ara arriba amb l'adreça, el
      -- que s'actualitza és on és i com hi parla, no com es diu. Canviar-lo deixaria la clau penjada d'un nom que ja no hi és.
      if known[i].name == nil or known[i].name == '' then known[i].name = one.name end
      known[i].host = one.host
      known[i].port = one.port or 443
      known[i].txt = 'kind=camera;tls=' .. secure .. ';path=/take_picture/;shot=' ..
                       (field_of(one.txt, 'shot') or 'vga')
      write_it()
      return
    end
  end
  known[#known + 1] = { name = one.name, host = one.host, port = one.port or 443,
                        txt = 'kind=camera;tls=' .. secure .. ';path=/take_picture/;shot=' ..
                              (field_of(one.txt, 'shot') or 'vga') }
  write_it()
end

-- **La clau d'una càmera, pel nom o per l'adreça**: la segona meitat del que fa que dos noms siguin una sola càmera.
local function the_key_for(one)
  if one == nil then return nil end
  local kept = read_text(data_file(one.name, 'key'))
  if kept ~= nil and kept ~= '' then return kept end
  -- **També pel nom de l'adreça**: una clau escrita mentre la càmera només era un número es diu `192.168.1.41.key`, i la mateixa
  -- càmera per mDNS es diu `lunokos-5346`. Sense aquesta línia, haver escrit la clau una vegada no servia per al nom bonic.
  if one.host ~= nil and one.host ~= one.name then
    local by_host = read_text(data_file(one.host, 'key'))
    if by_host ~= nil and by_host ~= '' then return by_host end
  end
  for i = 1, #known do
    if known[i].host == one.host or known[i].name == one.name then
      local other = read_text(data_file(known[i].name, 'key'))
      if other ~= nil and other ~= '' then return other end
      if known[i].host ~= nil then
        local twin = read_text(data_file(known[i].host, 'key'))
        if twin ~= nil and twin ~= '' then return twin end
      end
    end
  end
  return nil
end

-- **Una càmera donada a mà** (docs/47): l'mDNS és el camí bonic i no sempre arriba —una xarxa amb el multicast tallat, una
-- càmera en una altra subxarxa—, i una adreça que una persona escriu és una càmera que es pot mirar igualment.
local function the_camera(name)
  for i = 1, #found do
    if found[i].name == name then return found[i] end
  end
  for i = 1, #manual do
    if manual[i].name == name then return manual[i] end
  end
  for i = 1, #known do
    if known[i].name == name then return known[i] end
  end
  return nil
end

-- **Una càmera és una fila, no una per cada nom amb què s'ha presentat** (1.2.0): primer el que contesta l'mDNS —que és el nom
-- bo i fresc—, després el que s'ha donat a mà, i al final la llibreta. Una entrada de la llibreta amb la mateixa adreça que una de
-- trobada no es repeteix, i una donada a mà que l'mDNS també ha trobat tampoc.
local function every_camera()
  local all = {}
  local seen_name = {}
  local seen_host = {}
  local function add(one)
    if one == nil or one.name == nil then return end
    if seen_name[one.name] or (one.host ~= nil and seen_host[one.host]) then return end
    seen_name[one.name] = true
    if one.host ~= nil then seen_host[one.host] = true end
    all[#all + 1] = one
  end
  for i = 1, #found do add(found[i]) end
  for i = 1, #manual do add(manual[i]) end
  for i = 1, #known do add(known[i]) end
  return all
end

local function short_fingerprint(print)
  if type(print) ~= 'string' or print == '' then return '' end
  -- Les sis primeres parelles i les dues últimes: prou per veure que és una altra i no per comparar-la sencera, que és el que
  -- es fa amb la del consola de la càmera.
  local groups = {}
  for one in print:gmatch('[^:]+') do groups[#groups + 1] = one end
  if #groups <= 5 then return print end
  return table.concat(groups, ':', 1, 2) .. ':..:' .. groups[#groups]
end

-- ------------------------------------------------------------------------ the network

-- **La xarxa, la que la placa ja té** (docs/30, docs/50): la clau del wifi del panell s'obre si cal —una càmera es mira amb la
-- ràdio a la mà— i es connecta a la xarxa desada. El que es diu és el que la persona ha de saber si no puja.
local function the_network()
  if net.status() == 'up' then return true end
  if cfg.wifi() ~= true then
    local ok, why = cfg.wifi(true)
    if ok ~= true then
      say('the wifi key could not be opened: ' .. tostring(why))
      return false
    end
  end
  local ok, why = pcall(function() return net.connect_stored(25000):await() end)
  if not ok then
    say('the network did not come up: ' .. tostring(why))
    return false
  end
  if net.status() ~= 'up' then
    say('the network did not come up')
    return false
  end
  return true
end

-- **Oblidar la clau d'una càmera** (1.2.4): esborra el fitxer de la clau i prou — el certificat és públic i la foto és una foto; el
-- que s'oblida és el secret. **S'esborren els dos noms possibles** (el de la càmera i el de la seva adreça), perquè si no la clau
-- tornaria a aparèixer per la via de l'altre nom, que és exactament la meitat del que fa que una càmera sigui una sola càmera. La
-- càmera es queda a la llibreta: el que s'ha oblidat és la clau, no la càmera.
local function forget_the_key(one)
  if one == nil or one.name == nil then return false end
  local gone = false
  for _, name in ipairs({ one.name, one.host or '' }) do
    if name ~= '' then
      local where = data_file(name, 'key')
      if fs.stat(where) ~= nil then
        pcall(fs.remove, where)
        if fs.stat(where) == nil then
          gone = true
          console.print('cameras: the key is forgotten at ' .. where)
        else
          console.print('cameras: the key could not be removed at ' .. where)
        end
      end
    end
  end
  type_key = ''
  return gone
end

-- ------------------------------------------------------------------------ the picture

-- **On es parla amb la càmera**: l'adreça que ha vingut amb la resposta de l'mDNS, si n'hi ha, i el nom si no. El nom sol li falta
-- el `.local` que el resoledor necessita, i l'adreça sempre és una adreça (docs/30, docs/47).
local function where_it_is(one)
  if one == nil then return '' end
  if one.address ~= nil and one.address ~= '' then return one.address end
  return one.host or ''
end

-- **Una foto, a un fitxer** (docs/30, docs/47): la URL porta la clau, la resposta és un JPEG i el que la pinta és el nucli des
-- del disc. Res d'això passa pel heap de Lua.
local function fetch_picture(one)
  local key = the_key_for(one) or type_key
  if key == nil or key == '' then return nil, 'this camera needs its key' end

  -- **El contracte és el de `camera_on_demand` i no un altre** (1.2.5): la càmera escolta a la 443 amb `web.start` i la seva
  -- mateixa app imprimeix `https://<nom>.local/take_picture/?key=<clau>`. O sigui: **sempre HTTPS**, el camí del TXT (`path`) i la
  -- clau a la query. Res més.
  --
  -- **El certificat de la càmera és autosignat i el client no en pot comprovar l'origen** —el fabrica la pròpia placa al primer
  -- arrencada— o sigui que la connexió es fa **xifrada i sense validar el certificat** (`insecure`): la clau i la foto no viatgen
  -- en clar, que és el que aquest TLS ha de donar, i el que no es pot afirmar és que el servidor sigui qui diu ser. Per fixar-lo de
  -- debò caldria el PEM, i per tenir el PEM caldria una porta en clar o acceptar-lo a cegues: les dues coses són pitjors que el
  -- xifrat sol, i per això no hi són (docs/30, docs/47).
  -- **I res més que la clau** (0.3.2): la URL és la que la càmera imprimeix pel consola quan arrenca, `?key=<clau>` i prou. La
  -- mida **no es demana des d'aquí**: `size=` fa que el servidor tanqui el sensor i el torni a obrir a la mida demanada, o sigui
  -- que el client li canviava la mida a cada foto i la càmera podia quedar-se sense sensor a mig camí (500 `E_CAMERA`). La mida
  -- és de la càmera i ella la diu al TXT (`shot=svga`), que és el que la fila ensenya (docs/30, docs/47).
  local secure = field_of(one.txt, 'tls') ~= '0'
  local route = field_of(one.txt, 'path') or '/take_picture/'
  -- **El que es diu quan falla, sense la clau** (0.3.4): una foto que no arriba és `E_HTTP` i prou, i amb dues càmeres a la llibreta i
  -- una adreça vella —una càmera que ha canviat d'IP, o un mDNS que no ha contestat— el que falta és saber **on** s'ha trucat. La URL
  -- sencera porta la clau i no va al consola; el que hi va és l'esquema, l'adreça i el port (docs/30, docs/47).
  local where = (secure and 'https://' or 'http://') .. where_it_is(one) .. ':' .. tostring(one.port or 443)
  local url = where .. route .. '?key=' .. key
  local to = data_file(one.name, 'jpg')
  local ok, answer = pcall(function()
    return http.download(url, to, { ms = 30000, insecure = secure }):await()
  end)
  if not ok then return nil, 'the picture did not come from ' .. where .. ': ' .. why_of(answer) end
  if type(answer) ~= 'table' then return nil, 'the picture did not come from ' .. where end
  if answer.status == 401 then return nil, 'the camera says the key is not this one' end
  if answer.status ~= 200 then return nil, 'the camera at ' .. where .. ' answered ' .. tostring(answer.status) end
  return to, nil
end

-- ------------------------------------------------------------------------ the list

local function add_camera(the_list, one, index)
  local width = view.width - 2 * kMargin

  local row = ui.list_entry(width, kRow)
  if row == nil then return nil end

  local shot = field_of(one.txt, 'shot') or '?'
  -- El que la fila diu a la dreta: la mida de la foto i, si la càmera la publica, la seva petjada curta —que és el que permet
  -- comparar-la amb el que surt pel consola de la càmera quan algú vol comprovar que és la seva (docs/47).
  local note_text = shot
  local print = field_of(one.txt, 'cert')
  if print ~= nil and print ~= '' then note_text = shot .. '  ' .. short_fingerprint(print) end
  -- **La columna de la dreta és del que hi ha dins** (docs/30): una adreça com `192.168.1.41` no pot quedar tallada per una
  -- columna reservada a una petjada que aquesta càmera encara no té.
  local note_w = math.min(kNoteWidth, ui.text_width(note_text, kSmall) + 16)

  local shown = (one.name ~= nil and one.name ~= '') and one.name or '(no name)'
  local name = make_label(width - note_w - 24, shown, kBody, 'left', 'middle')
  if name ~= nil then
    name:place(12, 2)
    row:add(name)
  end

  -- El que la càmera diu de si mateixa: la mida de la foto i la petjada, curta. Una càmera sense certificat fixat no és un
  -- error: és una que encara no s'ha mirat.
  local note = make_label(note_w, note_text, kSmall, 'right', 'middle')
  if note ~= nil then
    note:place(width - note_w - 12, 2)
    row:add(note)
  end

  -- **La fila obre la pàgina de la càmera** (1.2.4, i és el que fa que el botó d'oblidar la clau es pugui prémer): abans, una
  -- càmera amb clau anava directa a la foto i la seva pàgina no s'arribava a veure mai, o sigui que tot el que hi ha a dins —fer
  -- una foto, oblidar la clau, tornar— era invisible. Un toc més i tot és on es veu (docs/30, docs/45).
  row.on_click = function()
    pending = function() open_camera(one.name) end
  end
  the_list:add(row)
  return row
end

build_list = function()
  give_back()
  open_name = nil
  showing = nil
  save_state()

  local page = a_page()
  if page == nil then return end

  local heading = make_label(view.width - 2 * kMargin, 'The cameras', kBody, 'left', 'top')
  if heading ~= nil then page:add(heading) end

  local said = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
  if said ~= nil then
    page:add(said)
    hint_label = said
  end

  a_button(page, view.width - 2 * kMargin, kButton, 'Look for cameras', function() pending = look_around end)

  local all = every_camera()
  if #all == 0 then
    local none = make_label(view.width - 2 * kMargin, 'Nobody yet: press Look.', kSmall, 'left', 'top')
    if none ~= nil then page:add(none) end
  else
    local the_list = ui.list(view.width - 2 * kMargin, kRow)
    if the_list == nil then
      console.print('cameras: there is no room for the list')
    else
      the_list.weight = 1
      the_list.row_height = kRow
      page:add(the_list)
      local first = nil
      for i = 1, #all do
        local row = add_camera(the_list, all[i], i)
        if row ~= nil and first == nil then first = row end
      end
      if first ~= nil then ui.focus(first) end
    end
  end

  screen = page
  ui.present(kCheapMode)
end

-- ------------------------------------------------------------------------ one camera

-- **La foto, sencera i escalada al que hi cap** (docs/30): el marc és el que deixa la pàgina a dalt i el peu a baix, i la imatge
-- hi entra sense deformar-se. El canvas és del sistema i la imatge es descodifica des del fitxer.
local function paint_picture()
  local info = ui.image_info(showing)
  if info == nil or info.width == nil or info.height == nil or info.width <= 0 or info.height <= 0 then
    say('the picture cannot be read')
    showing = nil
    build_camera()
    return
  end

  local box_w = view.width - 2 * kMargin
  local box_h = view.height - 3 * kRow - 2 * kGap
  if box_h < 64 then box_h = 64 end

  local scale = math.min(box_w / info.width, box_h / info.height)
  local draw_w = math.max(1, math.floor(info.width * scale))
  local draw_h = math.max(1, math.floor(info.height * scale))
  picture_box.w = draw_w
  picture_box.h = draw_h
  picture_box.x = math.floor((view.width - draw_w) / 2)
  picture_box.y = math.floor(kRow + 2 * kGap + (box_h - draw_h) / 2)

  -- **A la vista i no en un canvas** (docs/30): el visor d'imatges del sistema fa el mateix, i un canvas de la mida del vidre
  -- seria un altre bloc de píxels per a una imatge que ja en té els seus.
  local ok, why = ui.image(picture_box.x, picture_box.y, showing, draw_w, draw_h, kPictureMode)
  if ok ~= true then
    say('the picture cannot be painted: ' .. tostring(why))
  end
  console.print(string.format('cameras: %s is %dx%d, drawn %dx%d at %d,%d', showing, info.width, info.height, draw_w,
                              draw_h, picture_box.x, picture_box.y))
end

-- **Entrar-hi és empènyer una vista, i demanar la banda és una altra cosa** (docs/30, com el wifi): la banda del teclat canvia la
-- mida del vidre i el sistema torna a fer la pàgina; demanar-la en aquella reconstrucció seria dir-li que el vidre ha canviat una
-- altra vegada. `entering_camera` és cert només en la primera passada i `asking_band` governa el `band:show`.
local entering_camera = false
local asking_band = true

local function the_keyboard()
  local ok, band = pcall(ui.keyboard)
  if ok then return band end
  return nil
end

-- **Sortir de la pàgina d'una càmera és una sola cosa** (docs/30, i és el que fa el wifi): amagar la banda del teclat que la
-- pàgina havia demanat, baixar la vista que s'havia empès i deixar de dir que hi ha una càmera oberta.
local function leave_camera()
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  open_name = nil
  showing = nil
  type_key = ''
  save_state()
  app.view_pop()
  build_list()
end

build_camera = function()
  give_back()
  local one = the_camera(open_name)
  if one == nil then
    open_name = nil
    build_list()
    return
  end

  local page = a_page()
  if page == nil then return end

  -- **Amb el teclat a dalt el vidre és la meitat** (1.2.1, i és el que va deixar l'amo sense cap botó): la banda del teclat pren la
  -- meitat de baix, i una pàgina feta per al vidre sencer deixa el botó de fer la foto **a sota la banda**, o sigui que l'única
  -- cosa que es podia prémer era Tornar. El que es fa és mirar l'altura que hi ha i, si és curta, treure el títol i la línia del
  -- que ha passat —que en aquest moment no diuen res que la caixa no digui— i deixar la caixa i els dos botons (docs/30, docs/90).
  local compact = view.height < (kRow * 5)

  local key = the_key_for(one)
  if not compact then
    local heading = make_label(view.width - 2 * kMargin, one.name, kBody, 'left', 'top')
    if heading ~= nil then page:add(heading) end

    local said = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
    if said ~= nil then
      page:add(said)
      hint_label = said
    end
  end

  page.gap = kGap / 2

  -- **La clau, si no la té**: la càmera la treu pel consola quan arrenca i es demana una vegada. El quadre no l'amaga —una clau
  -- de quaranta-tres caràcters escrita malament es veu o no es veu mai— però tampoc no la crida: el que queda desat és el que
  -- hi ha quan es prem el botó (docs/30, docs/47).
  local box = nil
  if key == nil then
    if not compact then
      -- **La llegenda ha de capser-hi sencera** (0.3.1): «The key of this camera (it is on its console)» es tallava a mig mot, i
      -- una meitat de frase no diu res. El que es desa i com s'escriu ja ho diu el botó (docs/30).
      local caption = make_label(view.width - 2 * kMargin, 'The key of this camera', kSmall, 'left', 'top')
      if caption ~= nil then page:add(caption) end
    end
    box = ui.textbox(view.width - 2 * kMargin, kRow)
    if box ~= nil then
      box.text = type_key
      box.on_change = function(self) type_key = self.text or '' end
      page:add(box)
    end
  else
    -- **Res de caràcters que la font no tingui** (1.2.3, i és el que es veia com una clau esguerrada): els punts grossos `•` i
    -- els punts suspensius no són a la cara d'aquest sistema, i a la pàgina hi sortien com a caixes o gargots. El que es diu és una
    -- cosa que la font sap escriure: que la clau hi és i quantes lletres té, que és el que una persona necessita saber (docs/30).
    local kept = make_label(view.width - 2 * kMargin, string.format('the key is kept (%d characters)', #key), kSmall,
                             'left', 'top')
    if kept ~= nil then page:add(kept) end
  end

  -- **El botó diu què fa de debò** quan falta la clau: desar-la i fer la foto és una sola acció per a qui la té a la mà.
  -- **I el que s'ha escrit es llegeix de la caixa aquí i no de la còpia** (1.2.1, i és el que va fer que la clau no es desés):
  -- `on_change` no arriba a cada tecla —un quadre el dispara quan li sembla—, o sigui que la còpia podia ser buida amb quaranta-tres
  -- caràcters escrits a dins. El control és qui sap què hi ha; es pregunta ell (docs/30).
  -- **Amb el vidre baix els botons són més prims** (1.2.4): amb la banda del teclat a dalt hi ha tres botons per encabir-hi, i
  -- tres de gruixuts més el quadre no hi caben. La lletra és la mateixa; el que es retalla és el buit del voltant.
  local button_height = compact and (line(kBody) + 8) or kButton

  local word = (key == nil) and 'Save the key' or 'Take a picture'
  a_button(page, view.width - 2 * kMargin, button_height, word, function()
    if box ~= nil then type_key = box.text or type_key end
    pending = function() take_picture(one.name) end
  end)
  -- **El botó d'oblidar-la només hi és quan n'hi ha una**: un botó que no pot fer res és una cosa que es prem per veure què passa.
  if key ~= nil then
    a_button(page, view.width - 2 * kMargin, button_height, 'Forget the key', function()
      forget_the_key(one)
      -- **I la pàgina es torna a fer**: el quadre de la clau ha de tornar a ser-hi, que és el que diu que s'ha oblidat de debò.
      build_camera()
    end)
  end
  a_button(page, view.width - 2 * kMargin, button_height, 'Back to the cameras', leave_camera)

  screen = page

  -- **La caixa que s'escriu té el cercle i el teclat** (docs/30): la banda puja perquè hi ha una caixa que pren tecles, i se li diu
  -- a qui escriu. Sense això la pàgina demanava una clau que no hi havia manera d'escriure.
  if box ~= nil then
    ui.focus(box)
    local band = the_keyboard()
    if band ~= nil then
      band.target = box
      if asking_band then band:show('alpha') end
    end
  end

  if entering_camera then
    app.view_push()
    entering_camera = false
  end
  ui.present(kCheapMode)
end

-- **Obrir la pàgina d'una càmera**: el nom que s'obre, la vista empentada i la pàgina feta. És el camí del toc de la fila i el de
-- `show_picture` quan falta la clau.
open_camera = function(name)
  local one = the_camera(name)
  if one == nil then
    say('that camera is not on the list any more')
    build()
    return
  end
  open_name = name
  showing = nil
  type_key = ''
  save_state()
  entering_camera = true
  say('')
  build()
end

build = function()
  if open_name ~= nil and showing == nil then
    build_camera()
  elseif showing ~= nil then
    -- **La foto, sola al vidre** (docs/30, docs/50): el que es pinta és la imatge i una línia, i el toc torna a demanar-ne una.
    give_back()
    ui.clear(15)
    ui.title(open_name or 'Cameras')
    paint_picture()
    local foot = 'tap: another picture'
    local scale = kSmall
    local at = math.floor((view.width - ui.text_width(foot, scale)) / 2)
    ui.text(at, view.height - ui.line_height(scale) - 6, foot, scale, 0, 'gld16')
    ui.present(kPictureMode)
  else
    build_list()
  end
end

-- ------------------------------------------------------------------------ the work

look_around = function()
  say('looking for cameras')
  if hint_label ~= nil then ui.present(kCheapMode) end

  if not the_network() then
    build()
    return
  end

  -- **Una porta que diu que no torna `nil` i el motiu, no una excepció** (docs/30): `pcall` dona cert igualment i el que cal
  -- llegir és la segona resposta. Abans, un refús de l'mDNS es veia com una casa sense càmeres, que és una cosa molt diferent.
  local ok, list, refused = pcall(function() return mdns.find('_lunokcam', '_tcp', 2000) end)
  if not ok then
    say('the question did not go out: ' .. why_of(list))
    build()
    return
  end
  if type(list) ~= 'table' then
    say('the mDNS question was refused: ' .. why_of(refused))
    build()
    return
  end

  found = list
  for i = 1, #found do
    console.print(string.format('cameras: %s at %s:%d (%s)', tostring(found[i].name), tostring(found[i].host),
                                tonumber(found[i].port) or 0, tostring(found[i].txt)))
  end
  if #found == 0 then
    say('there is no camera answering (or give one: run cameras <ip>)')
  else
    say(tostring(#found) .. ' camera(s)')
  end
  build()
end

show_picture = function(name)
  local one = the_camera(name)
  if one == nil then
    say('that camera is not on the list any more')
    build()
    return
  end

  local key = the_key_for(one) or type_key
  if key == nil or key == '' then
    -- Sense clau no es demana res: el que es fa és demanar-la, que és una pàgina que la persona sap llegir.
    open_name = name
    type_key = ''
    save_state()
    say('this camera needs its key')
    entering_camera = true
    build()
    return
  end

  open_name = name
  say('taking a picture')
  if hint_label ~= nil then ui.present(kCheapMode) end

  local path, why = fetch_picture(one)
  if path == nil then
    showing = nil
    say(why or 'the picture did not come')
    save_state()
    build()
    return
  end

  showing = path
  remember(one)
  say('')
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  save_state()
  build()
end

take_picture = function(name)
  local one = the_camera(name)
  if one == nil then
    say('that camera is not on the list any more')
    build()
    return
  end

  -- **El que s'ha escrit es desa abans de res**: una clau que no es desa és una clau que s'ha de tornar a escriure (docs/47).
  local typed = (type_key:gsub('%s+$', ''))
  if typed ~= '' then
    local where = data_file(one.name, 'key')
    if not write_text(where, typed) then return end
    -- **Es diu on ha quedat, pel consola** (1.2.1): una clau que no se sap si s'ha desat és una clau que es torna a escriure, i
    -- aquesta línia és el que fa que es pugui comprovar amb `fs.read` en lloc d'endevinar-ho. Va al registre i no a la línia de
    -- la pàgina perquè aquella la substitueix de seguida el «taking a picture» (docs/30, docs/47).
    console.print('cameras: the key is kept at ' .. where)
    type_key = ''
  end
  -- **I la càmera es recorda amb el seu nom i la seva adreça** (1.2.0): és el que fa que la propera vegada que aparegui per mDNS
  -- amb un altre nom —o que no aparegui i la vulguis a la llista— la clau ja hi sigui (docs/47, docs/70).
  remember(one)

  say('taking a picture')
  if hint_label ~= nil then ui.present(kCheapMode) end

  local path, why = fetch_picture(one)
  if path == nil then
    showing = nil
    say(why or 'the picture did not come')
    build()
    return
  end

  showing = path
  say('')
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  save_state()
  build()
end

-- **Una vista que canvia de mida es torna a fer**: la banda del teclat pren la meitat de baix del vidre i en marxar la torna, i el
-- sistema ho diu aquí (docs/30, docs/90). Sense això la pàgina es quedava amb l'altura vella i els botons a sota la banda.
local resizing = false

function on_resize(width, height)
  if width == nil or height == nil then return end
  view = { width = width, height = height }
  if resizing then return end
  resizing = true
  asking_band = false
  entering_camera = false
  console.print(string.format('cameras: the glass is %dx%d, the page built again', width, height))
  if open_name ~= nil and showing == nil then
    build_camera()
  elseif showing ~= nil then
    build()
  else
    build_list()
  end
  asking_band = true
  resizing = false
end

-- **El pessic de gran a petit torna la llista** (docs/30): el sistema ja ha baixat la vista, o sigui que aquí només es torna a
-- posar la pàgina de sota.
function on_back(depth)
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  open_name = nil
  showing = nil
  type_key = ''
  console.print(string.format('cameras: back by the gesture, %d views left', depth or 0))
  build_list()
end

-- ------------------------------------------------------------------------ the start

-- **El terreny de l'app s'ha de fer abans d'escriure-hi** (docs/70): una placa que arrenca de nou no té el directori, i el
-- primer `fs.write` d'una clau cauria per una carpeta que no hi és.
do
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
end

-- **`run cameras <adreça>`**: una càmera que es dona a mà, amb la 443 i el camí de sempre (docs/47).
do
  local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
  if asked ~= '' and not asked:find('^/') then
    -- `https://` o `http://` al davant diuen si parla xifrat; sense esquema, la càmera d'aquesta casa és xifrada (docs/47).
    local scheme, rest = asked:match('^(https?)://(.+)$')
    local secure = (scheme == nil) or (scheme == 'https')
    if rest == nil then rest = asked end
    local host, port = rest:match('^([^:/]+):?(%d*)$')
    if host ~= nil and host ~= '' then
      manual[1] = {
        name = host,
        host = host,
        port = (port ~= nil and port ~= '') and tonumber(port) or (secure and 443 or 80),
        txt = 'kind=camera;tls=' .. (secure and '1' or '0') .. ';path=/take_picture/;shot=vga',
      }
      console.print('cameras: given by hand: ' .. host)
    end
  end
end

read_known()

local restored = load_state()
if restored and open_name ~= nil then
  -- La càmera que era al vidre torna si encara hi és; si no, la llista (docs/30).
  local path = data_file(open_name, 'jpg')
  if fs.stat(path) ~= nil then showing = path end
end

build()

function on_pause()
  save_state()
end
function on_save()
  save_state()
end
function on_close()
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  save_state()
end

-- **El bucle**: el torn de l'app és qui contesta els tocs. El que una premsa deixa fet és una feina llarga —una pàgina, una
-- foto— i es fa aquí perquè una pàgina que s'espera dins d'un `on_click` és una pàgina que no es pot pintar (docs/30).
while true do
  if pending ~= nil then
    local work = pending
    pending = nil
    local ok, why = pcall(work)
    if not ok then console.print('cameras: the work failed: ' .. tostring(why)) end
  end

  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'tap' or gesture.kind == 'long' then
      if showing ~= nil then
        -- El títol porta enrere i el resto de la foto en demana una altra.
        if gesture.y <= kRow then
          console.print('cameras: back to the list')
          showing = nil
          open_name = nil
          save_state()
          build_list()
        else
          console.print('cameras: another picture')
          pending = function() take_picture(open_name) end
        end
      end
    end
    gesture = touch.gesture()
  end

  ui.present(kCheapMode)
  sys.delay(60):await()
end
