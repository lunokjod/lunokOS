-- map: **el mapa per navegar, a la tinta** (1.0.10, l'amo: *«Fes una app que obtingui els tiles de OpenStreetMap, vull una app completa
-- de GPS...»*, i després *«...volia dir de navegació. L'app pot usar GPS, pero es opcional, per defecte, posa la posició a plaça
-- catalunya»*).
--
-- **On ets** (el tros centrat al receptor, amb l'escala i la posició), **on vas** (un doble toc fixa una destinació), **la vora** (el dit
-- arrossega, la pinça i els dos quadres fan zoom) i **la targeta** (cada tros es converteix una vegada a `ICS1` i el PNG s'esborra). **I el
-- receptor és opcional** (1.0.10): sense cel, s'obre a la plaça de Catalunya i es deixa portar amb el dit.
--
-- **Els trossos, la cua i la xarxa són del control** (12/12, l'amo: *«això ho ha de fer el control, no lua, lua només mostra un mapa i
-- la barra d'abaix. La resta es tot el controlUI map (les dades de la barra d'abaix s'obtenen del control)»*): aquesta pàgina diu quina
-- vista mira i pinta la franja amb els números que el control li torna (`map:pump()`), i res més (docs/40, docs/46, docs/70).
--
-- **El que aquesta pàgina no fa**: no és la del cel; l'app `gps` diu la qualitat de la posició (docs/30, docs/50).

local caps = sys.caps()

-- **El pessic és del mapa i no del sistema** (1.1.28, l'amo: *«pots afegir dos gestos al mapa? pinch in i out, per fer zoom in zoom
-- out»*): the system takes a pinch from big to small as «close the app» and the page never saw one, o sigui que el mapa es tancava
-- en comptes d'allunyar-se. Es demana la porta en obrir-se i el vidre la torna quan l'app s'acaba (docs/30, docs/50).
if caps.touch then
  local ok, closes = pcall(touch.pinch_close, false)
  if not ok then console.print('map: this build does not give the pinch away: ' .. tostring(closes)) end
end

-- **`v1`**: la primera forma d'aquesta pàgina; una forma d'una altra versió es llença (docs/30, docs/45). **`v3`** porta el nom que
-- la persona havia escrit a la caixa de la cerca, que és forma de la vista com el zoom i el mig (1.1.22), i **`v4`** el lloc que la
-- cerca va trobar i que el mapa assenyala amb la gota (1.1.27).
local kLayout = 'v4'
local kStateBytes = 512

-- **Un tros és el que el servidor dona i el que el vidre pinta, píxel per píxel**: el servidor els fa de 256 i el vidre no ha d'escalar res,
-- que és el que fa que una còpia de la targeta sigui el dibuix i no una ampliació (docs/30, docs/75).
local kTile = 256
local kMinZoom = 3
local kMaxZoom = 18
local kStartZoom = 15

-- **Els números del temps**: el receptor es llegeix un cop per segon —el nucli ja el llegeix a cada volta—, els números de sota es repinten
-- cada dos, i el mapa només quan la persona el mou o quan la posició se n'ha anat més de vint-i-vuit píxels (docs/30, docs/85).
local kFixMs = 1000
-- **Cinc segons i no dos, i amb una passada que no fa cap flaix** (1.1.22): `gld16` neta, aterra al nivell i no espitlla, que és el
-- mateix motiu que la franja del teclat el fa servir (docs/30, docs/50, docs/90).
local kStripMs = 5000
local kFollowPx = 28

-- **El mapa no segueix el dit, i és el bus** (l'amo: *«el drag es un error no havía pensat que el panell eink i el panell tàctil
-- comparteixen bus... posa'l deshabilitat per defecte»*): el GT911 i la tinta pengen del mateix bus, i amb això a `false` el dit camina
-- sense pintar i el mapa es mou amb el `drag`, amb una sola passada neta (docs/30, docs/40).
local kFollowTheFinger = false

-- **El to del dibuix** (1.0.12): el paper de l'OSM és 242 de 255 i un edifici 213 —catorze i tretze—, i `gamma` 3 baixa els tons
-- mitjans. **I la mirada és una carpeta** (1.1.31): el que ja hi ha no s'esborra mai i cada capa té la seua (docs/30, docs/45, docs/70).
local kDefaultLook = 'ink'
local the_look = kDefaultLook

-- **Les capes són del control** (11/12, l'amo: *«et vaig demanar que posessis les capes del servidor»*): el nom, l'adreça, el to i el
-- crèdit dels estils **sense cap clau** els diu `map:layers()`, i ací només es fa el menú amb els noms. Una capa que el control no
-- coneix és una carpeta que algú ha deixat a la targeta (docs/30, docs/40).
local the_styles = {}       -- les capes que el control sap, omplertes en obrir la pàgina

-- **El lloc on s'obre la pàgina quan no hi ha res** (1.0.10, l'amo: *«per defecte, posa la posició a plaça catalunya»*): the square of
-- Barcelona —41,387 °N i 2,170 °E— that the emulator walks on, which is a place that exists and is next door (docs/85).
local kHomeLat, kHomeLon = 41.3874, 2.17005

-- **La franja de sota**: quatre línies com a molt —on ets, com vas, on vas i què hi ha a la targeta—, i la del mig de les quatre només hi
-- és quan hi ha una destinació (docs/30).
local kNoteH = 104
local kMargin = 6
local kBoxSide = 56

local wid, hei = 540, 892
local the_map = nil          -- **el mapa, que és un control del sistema** (1.1.30)
local strip_canvas = nil
local state_block = nil

-- ------------------------------------------------------------------ el que la pàgina sap ara

local view = {
  zoom = kStartZoom,
  lat = nil,     -- the centre of the map, in degrees, when the person has moved it
  lon = nil,
  follow = true, -- whether the centre is the receiver
  goal_lat = nil, -- where the person is going, in degrees, or nil for no destination
  goal_lon = nil,
  pin_lat = nil, -- the place a search found, which the map marks with the drop of a map, or nil
  pin_lon = nil,
  dirty = true,  -- whether the map has to be painted again
}

local the_fix = nil          -- the table `gps.info()` gave, or nil
local said = ''              -- the line that says what is happening with the tiles, i la diu el control
local said_word = ''         -- l'última frase del control, que és la que es mostra una estona
local said_until = 0         -- i fins quan: una frase no ha de tapar el compte de la cua per sempre
local map_pending = 0        -- els trossos que la cua del control encara deu a aquesta vista
local have, needed = 0, 0    -- how many of the tiles of the view are on the disk
local the_disk = nil         -- "sd", "littlefs" or nil: where `/data` is
local where_said = false     -- whether the log has been told where the tiles live
local last_fix_ms, last_strip_ms = 0, 0
local last_words = nil       -- the three lines that are on the strip, so a page that says the same thing is not repainted
-- **Els trossos són del sistema** (1.1.30): el cau, la descodificació i el dibuix viuen a `kernel/mapview.cpp` i el comparteixen tots
-- els mapes de totes les apps; a aquesta pàgina no li queda cap tros a la memòria ni cap bloc de sessió (docs/30, docs/75).

local tiles_arrived = false  -- whether a tile has arrived since the last paint of the map
local last_tile_paint_ms = 0 -- and when that paint was, so twelve tiles are not twelve flashes (1.1.27)
-- **El dit que arrossega** (1.1.30): mentre camina el mapa es pinta amb la passada ràpida (`du`) i quan el dit s'aturen mig segon la
-- passada neta (`gld16`) torna el dibuix al seu to; sense això cada pas del dit pagava la passada d'una pàgina (docs/30, docs/50).
local dragging_until = 0
local draft_on = false

-- ------------------------------------------------------------------ el que la cerca sap ara

-- **La cerca pel nom** (1.1.22, l'amo: *«L'api de OpenStreetMap permet cerques per nom de carrer?...»*): el Nominatim torna una llista de
-- llocs amb les coordenades i el poble de cada un. **Qui el fa servir es presenta i no corre**: la placa envia el seu nom a cada petició
-- (`hal::kWhoAsks`), **una petició per segon com a molt** i res a sac, i `kSearchWaitMs` és el rellotge que ho guarda (docs/40, docs/70).
local kSearchServer = 'https://nominatim.openstreetmap.org/search?format=jsonv2&addressdetails=1&limit=%d&q=%s'
local kSearchResults = 5
local kSearchMs = 9000
local kSearchWaitMs = 1200
local kSearchZoom = 16      -- un carrer es llegeix a setze, i un poble buscat pel nom s'obre a la mateixa mida
local kTilesPaintMs = 1000  -- el mapa es repinta una vegada per segon com a molt mentre els trossos arriben (1.1.27)
local kPinchPx = 40         -- el que els dos dits han d'obrir-se o tancar-se per un pas de zoom (1.1.28)
local kResultGap = 6        -- l'aire entre la càpsula i la llista que en surt
local kLensSide = 44        -- l'habitació de la lupa dins de la càpsula, que és el botó de demanar la cerca
-- **Una cantonada rodona i no un tub** (1.1.22, l'amo: *«la cápsula ha de ser mes llarga que la caixa de text, es veu solapat. pots fer
-- les vores menys rodones?»*): el radi és un terç de l'alçada i no la meitat, i la caixa de dins s'hi acosta prou poc perquè les seves
-- cantonades no arribin mai a l'arc.
local kCapsuleRadius = 12
local kCapsuleAir = 8       -- l'aire de dalt i de baix entre la caixa i la vora de la càpsula
local kCapsuleSide = 10     -- i el de la dreta, que és el que fa que la càpsula sigui més llarga que la caixa
local kSaidMs = 8000        -- quant de temps la franja diu què ha fet la cerca
-- **El dibuix del carrer** (1.1.27, l'amo: *«pot senyalar el carrer amb una linia que el recorri quan es busca un… OpenStreetMaps ens
-- pot fer el servei?»*): **sí**, el Nominatim dona la forma d'un lloc amb `polygon_geojson=1` (docs/40, docs/70).
local kShapeServer = 'https://nominatim.openstreetmap.org/search?format=jsonv2&limit=%d&polygon_geojson=1&q=%s'
local kShapeResults = 40    -- trossos que es demanen: vint són els de Balmes a Barcelona, i el servei no en dona més
local kShapeBytes = 16384   -- el que `http.get` guarda: un carrer hi cap i una ciutat no, i el que no hi cap no es dibuixa
local kShapeMost = 256      -- punts d'una línia: un tros de carrer de debò en té dotze i una frontera molts més
local kShapeMs = 9000

local search_box = nil      -- la caixa de la capçalera
local results_list = nil    -- la llista de respostes, quan n'hi ha
local search_text = ''      -- el que ha escrit la persona, que és forma de la vista i no dades (docs/30, docs/45)
local results = nil         -- les respostes de l'última cerca, cada una { name, where, lat, lon }
local search_wanted = nil   -- el nom que un ganxo ha demanat i el bucle encara no ha preguntat a la xarxa
local pick_wanted = nil     -- la resposta que un dit ha triat i el bucle encara no ha obert
local the_ways = nil        -- els trossos del carrer que la cerca ha trobat, cada un amb els seus punts, o nil
local way_started_ms = 0    -- quan es va demanar la forma, per no repetir-la abans d'un segon
local search_said = ''      -- el que la cerca diu a la franja durant una estona
local paint_now = false     -- una acció de la persona: es pinta encara que el teclat sigui a sobre
local last_search_ms = 0
local result_h = 0          -- l'alçada d'una resposta, mesurada una vegada quan el vidre ja hi és
local the_keys = nil        -- la banda del teclat del sistema
local was_typing = false    -- si el torn anterior va trobar la banda a sobre
local pinch_left = 0        -- el tros de pessic que encara no ha fet un pas de zoom
local moved_on_the_map = false -- si el contacte d'ara mateix ha mogut el mapa amb un `move` (1.1.30)
local cache_wanted = false  -- la roda dentada s'ha premut i el bucle encara no ha obert la vista del cau
local purge_wanted = false  -- la fila de purgar s'ha premut i el bucle de la vista encara no ha esborrat res
local close_wanted = false  -- la fila de tornar s'ha premut i el bucle de la vista encara no ha tornat el mapa
local cache_tiles = 0       -- els trossos que hi ha a la targeta, comptats en obrir la vista del cau
local cache_slots = 0       -- i els que té el cau de la memòria en aquell moment
local cache_said = ''       -- el que la vista del cau diu del que s'acaba de fer

-- **El mig del mapa, i mai `nil`** (1.0.10): the receiver when the page follows it, the place the person left otherwise, and the square when
-- there is neither —a page with no centre is a page with no map, and the receiver is optional (docs/30, docs/40).
local function the_centre()
  if view.follow and the_fix ~= nil then return the_fix.lat, the_fix.lon end
  if view.lat ~= nil and view.lon ~= nil then return view.lat, view.lon end
  if the_fix ~= nil then return the_fix.lat, the_fix.lon end
  return kHomeLat, kHomeLon
end

-- **Si el mig és la plaça i no hi ha posició**: el peu ho diu amb el nom del lloc i no amb un número sol (docs/30).
local function at_the_home()
  if the_fix ~= nil then return false end
  local lat, lon = the_centre()
  return math.abs(lat - kHomeLat) < 0.0001 and math.abs(lon - kHomeLon) < 0.0001
end

local function read_the_sky()
  if not caps.gps then
    the_fix = nil
    return
  end
  local ok, info = pcall(gps.info)
  the_fix = (ok and type(info) == 'table') and info or nil
  if the_fix ~= nil and not the_fix.fix then the_fix = nil end
end

-- **On viuen els trossos**: `/data` segueix el disc preferit, i la targeta és el que vol dir «a l'SD» (docs/70). Es pregunta una vegada i es
-- diu al registre, perquè una targeta que no hi és i un flaix petit no s'assemblen i la persona ho ha de poder llegir.
local function read_the_disk()
  if the_disk ~= nil then return the_disk end
  local ok, list = pcall(fs.mounts)
  if ok and type(list) == 'table' then
    for i = 1, #list do
      local one = list[i]
      if type(one) == 'table' and one.path == '/data' then
        the_disk = tostring(one.type or '')
        break
      end
    end
  end
  if the_disk == nil then the_disk = '' end
  if not where_said then
    where_said = true
    console.print(string.format('map: the tiles live in %s, look %s (%s)', fs.data('tiles'), the_look,
                                the_disk == 'sd' and 'the card' or 'the flash'))
  end
  return the_disk
end

-- ------------------------------------------------------------------ la sessió `state`: on era el mapa i com de gran

local function the_state()
  -- **Un bloc que el sistema s'ha quedat no es pot fer servir** (0.192.55, docs/30): és el primer que l'allocator dona quan la memòria va
  -- curta, i una crida sobre un bloc que ja no és seu aixeca i s'endú l'app.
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
  local lat, lon = the_centre()
  local lines = { kLayout, string.format('zoom=%d', view.zoom), string.format('follow=%d', view.follow and 1 or 0) }
  if lat ~= nil then
    lines[#lines + 1] = string.format('lat=%.7f', lat)
    lines[#lines + 1] = string.format('lon=%.7f', lon)
  end
  -- **La destinació és forma de la vista** (docs/30): on anava la persona es perd en reiniciar la placa, com la pàgina on era, i el que ha
  -- de durar més que una encesa no és això.
  if view.goal_lat ~= nil and view.goal_lon ~= nil then
    lines[#lines + 1] = string.format('goal=%.7f,%.7f', view.goal_lat, view.goal_lon)
  end
  -- **El que hi ha escrit a la caixa de la cerca és forma de la vista** (1.1.22, docs/30, docs/45): la pàgina torna com la persona la va
  -- deixar, i una cerca a mig escriure no es perd en canviar de zoom. Les línies són el format del bloc, o sigui que no hi pot haver salts.
  if search_text ~= '' then
    lines[#lines + 1] = 'search=' .. (search_text:gsub('[\n\r]', ' '))
  end
  -- **I el lloc que la cerca va trobar** (1.1.27): the drop is part of the shape of the page like the destination is, i el carrer
  -- dibuixat no —una forma de dos-cents punts no cap en aquest bloc i el que es perd en reiniciar és el dibuix i no el lloc— (docs/30).
  if view.pin_lat ~= nil and view.pin_lon ~= nil then
    lines[#lines + 1] = string.format('pin=%.7f,%.7f', view.pin_lat, view.pin_lon)
  end
  -- **La capa és forma de la vista com el zoom** (1.1.31, docs/30, docs/45).
  if the_look ~= kDefaultLook then
    lines[#lines + 1] = 'look=' .. the_look
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local body = block:read(0, kStateBytes) or ''
  -- **El bloc és més llarg que el que s'hi ha escrit** (0.189.52): el que hi ha darrere és el zero de la creació, i una línia amb zeros al
  -- darrere no és cap valor.
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key == 'zoom' then
        -- **El que torna és text i s'acota**: dos números que eren bons ahir poden no ser-ho avui (docs/30).
        local zoom = tonumber(value)
        if zoom ~= nil then view.zoom = math.max(kMinZoom, math.min(kMaxZoom, math.floor(zoom))) end
      elseif key == 'follow' then
        view.follow = (value == '1')
      elseif key == 'lat' then
        local lat = tonumber(value)
        if lat ~= nil and lat >= -85 and lat <= 85 then view.lat = lat end
      elseif key == 'lon' then
        local lon = tonumber(value)
        if lon ~= nil and lon >= -180 and lon <= 180 then view.lon = lon end
      elseif key == 'search' then
        search_text = value
      elseif key == 'look' then
        -- **Un nom de carpeta i prou**: el que no ho és no es carrega (docs/30, docs/70).
        if value:match('^[%w_%-]+$') ~= nil then the_look = value end
      elseif key == 'pin' then
        local lat, lon = value:match('^([^,]+),([^,]+)$')
        lat, lon = tonumber(lat), tonumber(lon)
        if lat ~= nil and lon ~= nil and lat >= -85 and lat <= 85 and lon >= -180 and lon <= 180 then
          view.pin_lat, view.pin_lon = lat, lon
        end
      elseif key == 'goal' then
        local lat, lon = value:match('^([^,]+),([^,]+)$')
        lat, lon = tonumber(lat), tonumber(lon)
        if lat ~= nil and lon ~= nil and lat >= -85 and lat <= 85 and lon >= -180 and lon <= 180 then
          view.goal_lat, view.goal_lon = lat, lon
        end
      end
    end
  end
end

-- ------------------------------------------------------------------ el mapa: les coordenades i els trossos

-- ------------------------------------------------------------------ el cau de la memòria: els trossos ja descodificats

-- **La lletra que hi cap**: la línia més llarga mana i la mida baixa fins que hi cau tota, que és el que fa que un número no es quedi mig
-- fora de la pàgina en una placa d'una altra mida (docs/30, docs/90).
local function a_scale_that_fits(words, wide, most)
  local scale = most
  while scale > 1 do
    local fits = true
    for i = 1, #words do
      if words[i] ~= nil and ui.text_width(words[i], scale) > wide then
        fits = false
        break
      end
    end
    if fits then return scale end
    scale = scale - 1
  end
  return 1
end

-- **L'alçada d'una resposta**, mesurada una vegada (docs/30, docs/75).
local function a_result_height()
  if result_h == 0 then result_h = ui.line_height(2) + ui.line_height(1) + 16 end
  return result_h
end

-- **On són el quadres del cantó, la càpsula i la llista**: es calculen del mapa perquè canvia de mida amb la placa i el teclat (docs/30).
local function the_boxes()
  local room = the_map and the_map:caps() or { width = wid, height = hei - kNoteH }
  local left = kMargin + kBoxSide + 8
  local wide = math.max(80, room.width - kMargin - kBoxSide - 8 - left)
  local capsule = { x = left, y = kMargin, w = wide, h = kBoxSide }
  -- **La caixa va dins la càpsula i sense vora pròpia** (1.1.22).
  return {
    follow = { x = kMargin, y = kMargin, w = kBoxSide, h = kBoxSide },
    plus = { x = room.width - kMargin - kBoxSide, y = kMargin, w = kBoxSide, h = kBoxSide },
    minus = { x = room.width - kMargin - kBoxSide, y = kMargin + kBoxSide + 8, w = kBoxSide, h = kBoxSide },
    capsule = capsule,
    mark = { x = capsule.x, y = capsule.y, w = kLensSide, h = capsule.h },
    search = { x = capsule.x + kLensSide, y = capsule.y + kCapsuleAir,
               w = capsule.w - kLensSide - kCapsuleSide, h = capsule.h - 2 * kCapsuleAir },
    results = { x = capsule.x, y = capsule.y + capsule.h + kResultGap, w = capsule.w,
                h = (results ~= nil) and (#results * a_result_height()) or 0 },
    -- **Els dos quadres nous, als mateixos números que el motor** (1.1.31).
    gear = { x = kMargin, y = room.height - kMargin - kBoxSide, w = kBoxSide, h = kBoxSide },
    layers = { x = room.width - kMargin - kBoxSide, y = kMargin + 2 * (kBoxSide + 8), w = kBoxSide, h = kBoxSide },
  }
end

local function inside(box, x, y)
  return box ~= nil and x >= box.x and x < box.x + box.w and y >= box.y and y < box.y + box.h
end

local function the_metres(lat1, lon1, lat2, lon2)
  local earth = 6371000.0
  local dlat = math.rad(lat2 - lat1)
  local dlon = math.rad(lon2 - lon1)
  local a = math.sin(dlat / 2) ^ 2 + math.cos(math.rad(lat1)) * math.cos(math.rad(lat2)) * math.sin(dlon / 2) ^ 2
  if a < 0 then a = 0 end
  if a > 1 then a = 1 end
  return 2 * earth * math.atan(math.sqrt(a), math.sqrt(1 - a))
end

-- **Cap a on és, en graus des del nord i girant com les agulles**: el rumb inicial de la loxodromia, que és el que una persona segueix amb
-- una brúixola i no el que fa un avió (docs/30).
local function the_bearing(lat1, lon1, lat2, lon2)
  local p1 = math.rad(lat1)
  local p2 = math.rad(lat2)
  local dl = math.rad(lon2 - lon1)
  local y = math.sin(dl) * math.cos(p2)
  local x = math.cos(p1) * math.sin(p2) - math.sin(p1) * math.cos(p2) * math.cos(dl)
  local degrees = math.deg(math.atan(y, x))
  return (degrees + 360) % 360
end

-- **La distància com la llegeix una persona**: metres quan és a prop i quilòmetres quan no (docs/30, docs/90).
local function a_distance(metres)
  if metres >= 10000 then return string.format('%d km', math.floor(metres / 1000 + 0.5)) end
  if metres >= 1000 then return string.format('%.1f km', metres / 1000) end
  return string.format('%d m', math.floor(metres + 0.5))
end

-- **El mapa del sistema** (1.1.30, l'amo: *«Converteix el mapa en un control UI...»*): els trossos, el carrer, la gota, la destinació, la
-- persona, l'escala, els quadres i el crèdit els dibuixa `kernel/mapview.cpp`. Aquesta pàgina diu **què** és el mapa i el control no
-- guarda res (docs/30, docs/90).
local function sync_the_map()
  if the_map == nil then return end
  local lat, lon = the_centre()
  the_map.lat, the_map.lon = lat, lon
  the_map.zoom = view.zoom
  the_map.follow = view.follow
  the_map.look = the_look
  the_map.pin_lat, the_map.pin_lon = view.pin_lat, view.pin_lon
  the_map.goal_lat, the_map.goal_lon = view.goal_lat, view.goal_lon
  if the_fix ~= nil then
    the_map.mark_lat, the_map.mark_lon = the_fix.lat, the_fix.lon
    the_map.mark_course = the_fix.course or 0
    the_map.mark_moves = (the_fix.speed or 0) > 0.5
  else
    the_map.mark_lat, the_map.mark_lon = nil, nil
  end
  the_map.way = the_ways
  the_map.results_h = (results ~= nil) and (#results * a_result_height()) or 0
end

-- **Pintar el mapa és dir-li el que és i deixar-lo dibuixar**: `draw` corre el dibuix del sistema en aquest mateix torn, i és el que fa
-- que la franja de sota pugui dir quants trossos hi ha *ara* i no els del torn passat (docs/30, docs/90).
local function paint_the_map()
  if the_map == nil then return end
  sync_the_map()
  the_map:draw()
  -- **El que va damunt del mapa es compon una altra vegada** (1.1.42): the map is a control with a buffer of its own, i dibuixar-lo el
  -- compon sobre la pàgina, que vol dir que el paper de la càpsula tapa el que hi havia a sobre: la caixa de la cerca i la llista de
  -- respostes només es componen quan tenen càrrega pròpia, o sigui que després del mapa s'han de tornar a demanar o el nom que la
  -- persona ha escrit s'esborra del vidre (l'amo: *«la caixa de text del mapa no es pot utilitzar»*, amb la caixa buida i el nom dins
  -- —`self.text` el té i la cerca el fa servir—, docs/30, docs/90).
  if search_box ~= nil then search_box:invalidate() end
  if results_list ~= nil then results_list:invalidate() end
  have, needed = the_map.have or 0, the_map.needed or 0
end

-- ------------------------------------------------------------------ els números de sota

-- **Cinc decimals i no set** (1.1.22, l'amo: *«al emulador es un desastre!»*): el seté és una xifra que es mou amb el receptor quiet
-- (docs/30, docs/90).
local function lat_lon(value, positive, negative)
  local number = value or 0
  local side = (number < 0) and negative or positive
  if number < 0 then number = -number end
  return string.format('%.5f %s', number, side)
end

local kPoints = { 'N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW' }

local function course_name(degrees)
  local point = (math.floor((degrees or 0) / 45 + 0.5)) % 8
  return kPoints[point + 1]
end

-- **Què diu la línia de sota** (1.0.10): els números de la persona, el que el mapa fa i què hi ha a la targeta. Tres línies i prou, perquè
-- el que aquesta pàgina ha de dir cap no és una fitxa tècnica del receptor —això és l'app `gps`— sinó on ets i si el mapa és sencer
-- (docs/30, docs/90).
local function the_words()
  local fix = the_fix
  local lines = {}

  -- **On ets**: la posició del receptor, o el mig del mapa quan no n'hi ha —amb el nom de la plaça si és la d'inici— (docs/30).
  if fix ~= nil then
    lines[#lines + 1] = { text = string.format('%s   %s', lat_lon(fix.lat, 'N', 'S'), lat_lon(fix.lon, 'E', 'W')), level = 0, most = 4 }
  elseif at_the_home() then
    lines[#lines + 1] = { text = 'Pla\xE7a de Catalunya, Barcelona', level = 0, most = 4 }
  else
    local lat, lon = the_centre()
    lines[#lines + 1] = { text = string.format('%s   %s', lat_lon(lat, 'N', 'S'), lat_lon(lon, 'E', 'W')), level = 0, most = 4 }
  end

  -- **Com vas**: la velocitat i el rumb quan el receptor els dona, i el zoom i el seguiment sempre.
  if fix ~= nil then
    lines[#lines + 1] = {
      text = string.format('%s %s   alt %d m   %d sats   z%d',
        string.format('%.1f', (fix.speed or 0) * 3.6), course_name(fix.course), math.floor(fix.altitude or 0),
        math.floor(fix.satellites_used or 0), view.zoom),
      level = 0,
      most = 3,
    }
  else
    local reason = caps.gps and 'no position from the sky' or 'this board has no receiver'
    lines[#lines + 1] = { text = string.format('%s   z%d', reason, view.zoom), level = 0, most = 3 }
  end
  if fix ~= nil and view.follow then
    lines[#lines].text = lines[#lines].text .. '   following'
  end

  -- **On vas**: la distància i el rumb a la destinació, i el que en queda quan hi ets (docs/30).
  if view.goal_lat ~= nil then
    local from_lat, from_lon = the_centre()
    local metres = the_metres(from_lat, from_lon, view.goal_lat, view.goal_lon)
    local bearing = the_bearing(from_lat, from_lon, view.goal_lat, view.goal_lon)
    local words
    if metres < 25 then
      words = '> you are there'
    else
      words = string.format('> %s %s', a_distance(metres), course_name(bearing))
      if fix == nil then words = words .. '   (from the middle)' end
    end
    lines[#lines + 1] = { text = words, level = 0, most = 3 }
  end

  -- **I què hi ha a la targeta**, que és l'última i la petita.
  local last = said
  -- **El que la cerca ha dit** hi és una estona i després la franja torna al que diu del mapa (1.1.22, docs/30, docs/85).
  if search_said ~= '' then last = search_said end
  if last == '' then
    local where = (the_disk == 'sd') and 'the card' or 'the flash'
    -- **I el que espera a la cua, que és el que diu si el mapa s'està omplint o ja està** (12/12, l'amo: *«a la barra d'abaix on posa
    -- X of 12 tiles on the card que posi també (X pending)»*): the queue is the work that is owed, i una franja que només diu què hi ha
    -- a la targeta no diu si el que falta està demanat o no (docs/30, docs/40).
    local queued = (map_pending > 0) and string.format(' (%d pending)', map_pending) or ''
    if needed > 0 then
      last = string.format('%d of %d tiles on %s%s', have, needed, where, queued)
    else
      last = string.format('the view is whole, %d tiles on %s%s', have, where, queued)
    end
  end
  lines[#lines + 1] = { text = last, level = 6, most = 2 }
  return lines
end

local function paint_the_strip()
  local cv = strip_canvas
  if cv == nil then return false end
  local words = the_words()
  local was_long = #(last_words or '')
  -- **El que diu el mateix no es torna a pintar** (docs/30, docs/85): el paper és de tinta i una franja que es repinta cada dos segons amb
  -- els mateixos números deixa un fantasma i gasta el panell per res. Les línies són quatre o tres segons si hi ha destinació, i la firma
  -- les compara totes.
  local signature = {}
  for i = 1, #words do signature[i] = words[i].text end
  signature = table.concat(signature, '|')
  if last_words == signature then return false end
  last_words = signature
  local box = cv:caps()
  cv:clear(15)
  -- **Una línia de dos píxels a dalt**, que és l'aresta que comparteix amb el mapa (docs/30, docs/90).
  cv:rect(0, 0, box.width, 2, 0)
  -- **Les línies han de cabre-hi totes, i la que sobra s'escurça** (1.1.27, i es va veure amb el nom d'un carrer sencer): a strip of a
  -- hundred and four rows with a long sentence at the bottom used to draw the last line out of its own canvas —half a name under the
  -- edge—, which is a line that is not there. Every line asks for the size that fits it, and then the biggest ones go down a step
  -- until the whole strip fits, without ever going under one (docs/30, docs/90).
  local scales = {}
  local room = box.height - 8
  local needed = 0
  for i = 1, #words do
    scales[i] = a_scale_that_fits({ words[i].text }, box.width - 20, words[i].most)
    needed = needed + ui.line_height(scales[i]) + 4
  end
  while needed > room do
    local biggest, at = 0, nil
    for i = 1, #words do
      if scales[i] > 1 and ui.line_height(scales[i]) > biggest then biggest, at = ui.line_height(scales[i]), i end
    end
    if at == nil then break end
    scales[at] = scales[at] - 1
    needed = 0
    for i = 1, #words do needed = needed + ui.line_height(scales[i]) + 4 end
  end
  local y = 6
  for i = 1, #words do
    cv:text(10, y, words[i].text, scales[i], words[i].level)
    y = y + ui.line_height(scales[i]) + 4
  end
  -- **Una franja que ara diu menys que abans es pinta neta** (1.1.27, i es va veure amb el nom d'un carrer: `16 of 16 tiles on the
  -- card` sobre el fantasma de `…, España`): `gld16` deixa dos setzens del que hi havia, o sigui que la cua d'una frase curta s'hi
  -- queda i el que cal és una passada que esborri. El segon valor diu al torn que aquesta vol `gl16` (docs/30, docs/50).
  return true, #signature < was_long
end

-- ------------------------------------------------------------------ la cua dels trossos

-- **El que el sistema diu quan diu que no** (docs/30): an error of the kernel is a table with a code and a sentence, and a page that
-- prints the table prints an address.
local function the_reason(why)
  if type(why) == 'table' then
    local code = tostring(why.code or '')
    local words = why.message
    if words ~= nil and tostring(words) ~= '' then return code .. ': ' .. tostring(words) end
    return code
  end
  return tostring(why)
end

-- **La cua és del control** (12/12, l'amo: *«això ho ha de fer el control, no lua... les dades de la barra d'abaix s'obtenen del
-- control»*): `map:pump()` fa un torn sencer —el que la vista troba a faltar, la corona del look-ahead quan la vista ja està servida,
-- un tros de la xarxa com a molt i, quan no hi ha res a baixar, una lectura de la targeta— i torna els números de la franja. Aquesta
-- pàgina no teixeix cap ordre ni demana res a ningú: diu quina vista mira i llig la resposta (docs/30, docs/40, docs/70).
local function pump_the_tiles()
  if the_map == nil then return end
  -- **I el mapa no es sincronitza a cada torn** (12/12, i és el que feia que la pàgina es repintara sencera cada cinc segons):
  -- writing a field of a control is invalidating it, i `sync_the_map()` escriu la marca de la persona, que es mou cada segon —o
  -- siga que el control quedava brut a cada torn i la primera pintada que arribava després (la de la franja, cada cinc segons)
  -- s'emportava la pàgina sencera amb ella: `paint 0,0 540x892 ... gld16`, un segon i mig de panell per una línia de text. Els
  -- camps ja són els de la vista quan el mapa s'ha pintat, que és quan canvien (`paint_the_map` s'executa abans, en aquest mateix
  -- torn), i el pump només llig quina vista mira (docs/30, docs/50, docs/85).
  local progress = the_map:pump()
  if progress == nil then return end
  map_pending = progress.pending or 0
  -- **El control diu què passa i la pàgina ho ensenya vuit segons**: a message that never goes away hides the count of the queue,
  -- que és el que la franja ha de dir; una frase nova torna a comptar (docs/30, docs/40).
  local words = progress.said or ''
  local now = sys.time_ms() or 0
  if words ~= said_word then
    said_word = words
    said_until = (words ~= '') and (now + kSaidMs) or 0
  end
  said = (now < said_until) and said_word or ''
  if progress.arrived then tiles_arrived = true end
end

-- ------------------------------------------------------------------ moure el mapa
-- **El zoom i el dit són del control i el mig es queda on la persona mira** (1.1.30): la pàgina només diu el número que vol.
local function set_zoom(zoom)
  zoom = math.max(kMinZoom, math.min(kMaxZoom, math.floor(zoom)))
  if zoom == view.zoom then return end
  -- **El punt del mig es queda al mig**: el zoom és una lupa sobre el que la persona mira i no un salt a un altre lloc (docs/30).
  view.zoom = zoom
  view.dirty = true
end

-- **El dit empeny el paper i l'aritmètica és del control** (1.1.30): the page says how far the finger walked and the map says where the
-- middle is now; el que queda aquí és el desament i la franja (docs/30).
local function pan(dx, dy)
  if the_map == nil then return end
  local lat, lon = the_map:pan(dx or 0, dy or 0)
  if lat == nil then return end
  view.lat, view.lon = lat, lon
  view.follow = false
  view.dirty = true
  -- **El dit és a sobre**: amb `kFollowTheFinger` el mapa es pinta amb la passada ràpida fins mig segon després de l'últim pas (docs/50).
  if kFollowTheFinger then dragging_until = (sys.time_ms() or 0) + 500 end
end

local function follow_the_sky()
  view.follow = true
  view.dirty = true
end

-- ------------------------------------------------------------------ la cerca: un nom, una llista i un lloc

-- **Un nom ha d'anar dins d'una adreça i no dins d'una altra**: el que no és lletra, número ni un dels quatre signes que l'adreça deixa
-- passar-hi s'escriu amb el seu byte en hexadecimal (docs/40, docs/45).
local function enc(text)
  return (tostring(text or ''):gsub('[^%w%-%._~]', function(c) return string.format('%%%02X', string.byte(c)) end))
end

-- **El que ocupa un lloc** (1.1.31): el `jsonv2` dona `boundingbox` (sud, nord, oest, est), que és el que diu si un resultat és un
-- carrer o una ciutat de deu quilòmetres (l'amo: *«ha d'anar a la posició del que he seleccionat del desplegable»*).
local function the_bounding_box(text)
  local inside = tostring(text or ''):match('"boundingbox"%s*:%s*%[([^%]]*)%]')
  if inside == nil then return nil end
  local numbers = {}
  for one in inside:gmatch('(%-?%d+%.?%d*)') do
    numbers[#numbers + 1] = tonumber(one)
    if #numbers == 4 then break end
  end
  if #numbers < 4 then return nil end
  return { south = numbers[1], north = numbers[2], west = numbers[3], east = numbers[4] }
end

-- **El que la cerca ha trobat** (1.1.22): cada resposta porta l'adreça a dins i es camina amb `%b{}` (no hi ha arbre de JSON), camp a camp
-- amb `json.get_string`; el poble és la línia petita de sota el nom, perquè dos llocs de dos pobles es poden dir igual (docs/30, docs/40).
local function read_the_answers(body)
  local found = {}
  for one in tostring(body or ''):gmatch('(%b{})') do
    local lat = tonumber(json.get_string(one, 'lat'))
    local lon = tonumber(json.get_string(one, 'lon'))
    if lat ~= nil and lon ~= nil then
      local full = json.get_string(one, 'display_name') or ''
      local name = json.get_string(one, 'name')
      if name == nil or name == '' then name = full:match('^[^,]+') or '?' end
      local where = json.get_string(one, 'city') or json.get_string(one, 'town') or json.get_string(one, 'village')
        or json.get_string(one, 'municipality') or json.get_string(one, 'county')
      local country = json.get_string(one, 'country')
      if where == nil then
        -- Sense ciutat a l'adreça —una costa, un país sencer— el poble és el que ve darrere del nom.
        where = full:match('^[^,]+,%s*([^,]+)')
      end
      if where ~= nil and country ~= nil and where ~= country then
        where = where .. ', ' .. country
      elseif where == nil then
        where = country
      end
      found[#found + 1] = { name = name, where = where or '', lat = lat, lon = lon, box = the_bounding_box(one) }
    end
    if #found >= kSearchResults then break end
  end
  return found
end

-- **La llista del que ha trobat**: una fila per resposta amb el nom gran i el lloc petit a sota, i el dit en tria una. Les files són
-- entrades i no dades perquè una entrada és un control i el toc li arriba amb la fila que toca, que és el que una llista de dades no té
-- (docs/30, docs/90).
local function a_line(width, height, text, scale, level)
  local label = ui.label(width, height)
  if label == nil then return nil end
  label.text = text or ''
  label.scale = scale
  label.align = 'left'
  label.color = level
  label.background = 15
  return label
end

-- **Els dits que eren del teclat no són del mapa** (1.1.22): el 13 de la banda és una tecla **i** un `tap` a la pàgina, que tancava la
-- llista que acabava d'arribar (l'amo: *«polsar intro al teclat o picar a la lupa no mostra resultats»*; docs/30, docs/90).
local function forget_the_taps()
  if not caps.touch or touch == nil then return end
  while touch.gesture() do end
end

local function hide_the_results()
  results = nil
  if results_list ~= nil then
    results_list:release()
    results_list = nil
  end
  view.dirty = true
end

-- **El que el dit ha triat es fa al torn del bucle i no dins del ganxo** (1.1.22, docs/30, docs/45): la llista que ha rebut el toc és
-- la que es tanca, i tancar un control des del seu propi ganxo és desfer la pàgina a mig gest.
-- **Els punts d'una `coordinates`** (1.1.27): GeoJSON els dona `[longitud, latitud]` (docs/40).
local function the_points_of(text, from)
  local open = text:find('%[', from)
  if open == nil then return nil end
  local depth, ends = 0, #text
  for i = open, #text do
    local c = text:sub(i, i)
    if c == '[' then
      depth = depth + 1
    elseif c == ']' then
      depth = depth - 1
      if depth == 0 then
        ends = i
        break
      end
    end
  end
  local points = {}
  for lon, lat in text:sub(open, ends):gmatch('(%-?%d+%.?%d*),%s*(%-?%d+%.?%d*)') do
    local a, b = tonumber(lat), tonumber(lon)
    if a ~= nil and b ~= nil and a >= -85 and a <= 85 and b >= -180 and b <= 180 then
      points[#points + 1] = { lat = a, lon = b }
      if #points >= 4096 then break end
    end
  end
  if #points < 2 then return nil end
  -- **Una línia llarga s'aprima sencera i no es talla** (docs/40, docs/90).
  if #points > kShapeMost then
    local step = math.ceil(#points / kShapeMost)
    local kept = {}
    for i = 1, #points, step do kept[#kept + 1] = points[i] end
    if kept[#kept] ~= points[#points] then kept[#kept + 1] = points[#points] end
    points = kept
  end
  return points
end

-- **Tots els trossos d'una resposta** (1.1.27): un carrer de l'OpenStreetMap no és un sol camí, sinó molts `way` amb el mateix nom
-- (docs/40).
local function read_the_shapes(body)
  local text = tostring(body or '')
  local lines = {}
  for one in text:gmatch('(%b{})') do
    local at = one:find('"geojson"', 1, true)
    if at ~= nil then
      local kind = one:match('"type"%s*:%s*"([%a]+)"', at)
      -- **Una `Point` no és cap línia i un `Polygon` no és un carrer**: el que es dibuixa és la línia d'un camí (docs/40).
      if kind == 'LineString' or kind == 'MultiLineString' then
        local from = one:find('"coordinates"%s*:%s*%[', at)
        if from ~= nil then
          local points = the_points_of(one, from)
          if points ~= nil then lines[#lines + 1] = points end
        end
      end
    end
  end
  return lines
end

-- **Els trossos són un sol carrer i s'han de llegir seguits** (1.1.27, l'amo: *«les linies no recorren tot el carrer...»*): el Nominatim
-- torna una part dels `way` i les que falten són al mig. S'enganxen dos trossos quan les puntes són a prop i el forat va en la mateixa
-- direcció que els dos (250 m i 45 graus): al forat es dibuixa el carrer que hi ha sota (docs/30, docs/40).
local kJoinMetres = 250
local kJoinDegrees = 45

local function the_bearing(a, b)
  local dlat = b.lat - a.lat
  local dlon = (b.lon - a.lon) * math.cos(math.rad(a.lat))
  if dlat == 0 and dlon == 0 then return nil end
  return (math.deg(math.atan(dlon, dlat)) + 360) % 360
end

local function the_turn(one, other)
  local d = math.abs(one - other) % 360
  return (d > 180) and (360 - d) or d
end

local function the_metres(a, b)
  local dlat = (a.lat - b.lat) * 111320
  local dlon = (a.lon - b.lon) * 111320 * math.cos(math.rad(a.lat))
  return math.sqrt(dlat * dlat + dlon * dlon)
end

-- **La punta d'un amb el principi de l'altre, i el forat seguint el camí** (docs/30, docs/90).
local function joins(a, b)
  if the_metres(a[#a], b[1]) > kJoinMetres then return false end
  local gap = the_bearing(a[#a], b[1])
  if gap == nil then return true end
  if #a >= 2 then
    local run = the_bearing(a[#a - 1], a[#a])
    if run ~= nil and the_turn(run, gap) > kJoinDegrees then return false end
  end
  if #b >= 2 then
    local run = the_bearing(b[1], b[2])
    if run ~= nil and the_turn(gap, run) > kJoinDegrees then return false end
  end
  return true
end

local function join_the_lines(lines)
  local out = {}
  for i = 1, #lines do out[i] = lines[i] end
  local joined = true
  while joined do
    joined = false
    for i = 1, #out do
      for j = 1, #out do
        if i ~= j then
          local a, b = out[i], out[j]
          if joins(a, b) then
            for k = 1, #b do a[#a + 1] = b[k] end
            table.remove(out, j)
            joined = true
            break
          end
          local back = {}
          for k = #b, 1, -1 do back[#back + 1] = b[k] end
          if joins(a, back) then
            for k = 1, #back do a[#a + 1] = back[k] end
            table.remove(out, j)
            joined = true
            break
          end
        end
      end
      if joined then break end
    end
  end
  return out
end

-- **I demanar la forma del carrer**, al torn del bucle i amb el rellotge del servei (docs/40, docs/70). Es demana pel nom i amb
-- quinze resultats —els trossos del carrer, un per illa de cases— i el que no hi cap en setze kilobytes no es dibuixa.
local function ask_for_the_shape(one)
  the_ways = nil
  local name = tostring(one.name or '')
  if name == '' then return end
  local now = sys.time_ms() or 0
  if last_search_ms ~= 0 then
    local wait = kSearchWaitMs - (now - last_search_ms)
    if wait > 0 then sys.delay(wait):await() end
  end
  local asked = name
  if one.where ~= nil and one.where ~= '' then asked = name .. ', ' .. one.where end
  local url = string.format(kShapeServer, kShapeResults, enc(asked))
  local ok, answer = pcall(function() return http.get(url, kShapeBytes, kShapeMs):await() end)
  last_search_ms = sys.time_ms() or 0
  if not ok or type(answer) ~= 'table' or (answer.status or 0) ~= 200 then return end
  -- **Una resposta que no hi ha cabut no és una forma** (docs/40, docs/70).
  if (answer.bytes or 0) >= kShapeBytes then
    console.print(string.format('map: the shape of %s does not fit in %d B: the map marks the point and no street', name,
                                kShapeBytes))
    return
  end
  local lines = read_the_shapes(answer.body)
  if #lines == 0 then return end
  the_ways = join_the_lines(lines)
  local points = 0
  for i = 1, #the_ways do points = points + #the_ways[i] end
  console.print(string.format('map: the map has the shape of %s: %d of %d line(s), %d point(s)', name, #the_ways,
                              #lines, points))
end

local function a_zoom_for(lines, room_w, room_h)
  if lines == nil or #lines == 0 then return kSearchZoom end
  for zoom = kMaxZoom, kMinZoom, -1 do
    local min_x, max_x, min_y, max_y = nil, nil, nil, nil
    for n = 1, #lines do
      local points = lines[n]
      for i = 1, #points do
        local x, y = the_map:proj(points[i].lat, points[i].lon, zoom)
        if min_x == nil or x < min_x then min_x = x end
        if max_x == nil or x > max_x then max_x = x end
        if min_y == nil or y < min_y then min_y = y end
        if max_y == nil or y > max_y then max_y = y end
      end
    end
    local wide = (max_x - min_x) * kTile
    local tall = (max_y - min_y) * kTile
    if wide <= room_w * 80 // 100 and tall <= room_h * 80 // 100 then return zoom end
  end
  return kMinZoom
end

-- **El zoom del que el lloc ocupa** (1.1.31): les quatre cantonades del `boundingbox`, o sigui que una població s'obre sencera i un
-- carrer a la mida d'un carrer (docs/30, docs/40).
local function a_zoom_for_box(box, room_w, room_h)
  if box == nil or room_w <= 0 or room_h <= 0 then return kSearchZoom end
  for zoom = kMaxZoom, kMinZoom, -1 do
    local x1, y1 = the_map:proj(box.north, box.west, zoom)
    local x2, y2 = the_map:proj(box.south, box.east, zoom)
    local wide = math.abs(x2 - x1) * kTile
    local tall = math.abs(y2 - y1) * kTile
    if wide <= room_w * 80 // 100 and tall <= room_h * 80 // 100 then return zoom end
  end
  return kMinZoom
end

-- **La forma ha de ser del lloc triat** (1.1.31): the service answers with the `way`s of the first street with that name **anywhere**
-- —triar «Girona» portava el mapa al Carrer de Girona de Barcelona—, i una forma a més d'un quilòmetre del punt no és aquest lloc
-- (docs/30, docs/40).
local kShapeNear = 1000

local function a_shape_of_the_place(lines, lat, lon)
  local at = { lat = lat, lon = lon }
  for n = 1, #lines do
    local points = lines[n]
    for i = 1, #points do
      if the_metres(points[i], at) <= kShapeNear then return true end
    end
  end
  return false
end

local function pick_result(one)
  if one == nil or one.lat == nil or one.lon == nil then return end
  hide_the_results()
  search_text = one.name
  if search_box ~= nil then
    search_box.text = search_text
    search_box.cursor = #search_text
  end
  view.follow = false
  view.lat, view.lon = one.lat, one.lon
  -- **La gota, al lloc exacte que la cerca ha trobat** (1.1.27): the drop of a map with its point on the place, so the person sees
  -- which corner of the street is the answer and not only a piece of paper that moved (l'amo: *«marcar la posició exacta quan
  -- demanin una adreça concreta… la gota aquella al revés típica de mapes»*).
  view.pin_lat, view.pin_lon = one.lat, one.lon
  -- **El primer zoom és el del que el resultat ocupa, i el de la forma el corregeix després** (1.1.31, docs/30, docs/40).
  local room = the_map and the_map:caps() or { width = wid, height = hei - kNoteH }
  set_zoom(a_zoom_for_box(one.box, room.width, room.height))
  -- **I la línia del carrer, demanada ara i pintada quan arriba** (docs/40): the zoom is then the one that fits the shape, because a
  -- street of four hundred metres does not fit at sixteen and a house does not need eighteen.
  ask_for_the_shape(one)
  if the_ways ~= nil and not a_shape_of_the_place(the_ways, one.lat, one.lon) then
    console.print(string.format('map: the shape the service gave for %s is somewhere else: the map marks the point and no street',
                                tostring(one.name)))
    the_ways = nil
  end
  if the_ways ~= nil then
    set_zoom(a_zoom_for(the_ways, room.width, room.height))
    local lat, lon, count = 0, 0, 0
    for n = 1, #the_ways do
      for i = 1, #the_ways[n] do
        lat = lat + the_ways[n][i].lat
        lon = lon + the_ways[n][i].lon
        count = count + 1
      end
    end
    if count > 0 then view.lat, view.lon = lat / count, lon / count end
  end
  view.dirty = true
  paint_now = true
  search_said = (one.where ~= '') and (one.name .. ', ' .. one.where) or one.name
  console.print('map: the map is at ' .. search_said)
  forget_the_taps()
  save_state()
end

-- **La forma d'un lloc, demanada pel seu `osm_id`** (1.1.27): el `lookup` del Nominatim torna un sol objecte amb el seu `geojson`, i el
-- que es vol és la línia d'un carrer i el punt d'una adreça. **El que no hi cap no es dibuixa**: un `MultiPolygon` de quaranta-set
-- kilobytes (una ciutat) no entra en vuit i el que arriba tallat no és cap forma (docs/40, docs/70).
local function build_the_results()
  if results_list ~= nil then
    results_list:release()
    results_list = nil
  end
  if results == nil or #results == 0 then return end
  local boxes = the_boxes()
  local row = a_result_height()
  local list = ui.list(boxes.results.w, row * #results)
  if list == nil then return end
  list.row_height = row
  for i = 1, #results do
    local one = results[i]
    local entry = ui.list_entry(boxes.results.w, row)
    if entry ~= nil then
      entry.background = 15
      entry.separator = (i < #results)
      -- **Una fila que és una frase i no un lloc** (1.1.22): el que no ha trobat res ho diu aquí, i no té dit.
      if one.note ~= nil then
        local words = a_line(boxes.results.w - 20, ui.line_height(1) + 4, one.note, 2, 0)
        if words ~= nil then
          words:place(10, (row - ui.line_height(2)) // 2)
          entry:add(words)
        end
      else
        local name = a_line(boxes.results.w - 20, ui.line_height(2) + 4, one.name, 2, 0)
        if name ~= nil then
          name:place(10, 4)
          entry:add(name)
        end
        local where = a_line(boxes.results.w - 20, ui.line_height(1) + 4, one.where, 1, 4)
        if where ~= nil then
          where:place(10, 4 + ui.line_height(2) + 2)
          entry:add(where)
        end
        entry.on_click = function() pick_wanted = one end
      end
      list:add(entry)
    end
  end
  list:place(boxes.results.x, boxes.results.y)
  results_list = list
end

-- ------------------------------------------------------------------ les capes: el menú del quadre de la dreta

-- **Un menú de text amb les capes que hi ha** (1.1.31, l'amo: *«amb aquest botó surt un menú contextual de text amb la llista de layers
-- disponibles»*): la capa és la carpeta dels trossos, o sigui que el menú llista el que hi ha a la targeta (docs/30, docs/40).
local kLooksWide = 168

local looks_box = nil       -- on és el menú, perquè el dit que hi cau no mogui el mapa
local looks_list = nil      -- els controls del menú oberts
local the_looks = nil       -- els noms de les carpetes, quan el menú és obert

-- **Les capes del servidor i les carpetes de `tiles/`, que és el que el menú ha d'ensenyar** (11/12): the styles of `map:layers()`
-- are always there —they have an address and a folder is made for them the first time one is chosen— i les carpetes que hi ha a la
-- targeta són les que van deixar versions anteriors, amb el seu to i el seu nom (docs/30, docs/40, docs/70).
local function read_the_looks()
  local out, seen = {}, {}
  for i = 1, #the_styles do
    out[#out + 1] = the_styles[i].name
    seen[the_styles[i].name] = true
  end
  local root = fs.list(fs.data('tiles'))
  if root ~= nil then
    for i = 1, #root do
      local one = root[i]
      -- **Una capa és un nom i no un número**: les carpetes són una mirada (`ink`) o la forma vella sense mirada (`15`, un zoom).
      if one.type == 'dir' and one.name ~= nil and one.name:match('^%a[%w_%-]*$') ~= nil and not seen[one.name] then
        out[#out + 1] = one.name
        seen[one.name] = true
      end
    end
  end
  if not seen[the_look] then out[#out + 1] = the_look end
  table.sort(out)
  return out
end

local function hide_the_looks()
  if looks_list ~= nil then
    looks_list:release()
    looks_list = nil
  end
  looks_box = nil
  the_looks = nil
  view.dirty = true
end

-- **Triar una capa és canviar de carpeta i prou**: el mig i el zoom no es mouen (docs/30, docs/45).
local function pick_the_look(name)
  if name == nil or name == '' then return end
  the_look = name
  hide_the_looks()
  view.dirty = true
  paint_now = true
  console.print('map: the tiles are read from the layer ' .. name)
  forget_the_taps()
  save_state()
end

local function show_the_looks()
  if looks_list ~= nil then
    hide_the_looks()
    return
  end
  local names = read_the_looks()
  -- **El que el menú ofereix es diu al registre** (11/12): a list of layers that a person cannot see and a page that says nothing
  -- about it are the same picture, i aquesta línia és el que fa que una prova ho puga llegir sense un dit (docs/30, docs/85).
  console.print('map: the layers are ' .. table.concat(names, ', '))
  local boxes = the_boxes()
  local row = a_result_height()
  if row <= 0 then return end
  local list = ui.list(kLooksWide, row * #names)
  if list == nil then return end
  list.row_height = row
  for i = 1, #names do
    local name = names[i]
    local entry = ui.list_entry(kLooksWide, row)
    if entry ~= nil then
      entry.background = 15
      entry.separator = (i < #names)
      local words = a_line(kLooksWide - 20, ui.line_height(2) + 4, (name == the_look) and (name .. '  *') or name, 2, 0)
      if words ~= nil then
        words:place(10, (row - ui.line_height(2)) // 2)
        entry:add(words)
      end
      entry.on_click = function() pick_the_look(name) end
      list:add(entry)
    end
  end
  local x = boxes.layers.x + boxes.layers.w - kLooksWide
  if x < kMargin then x = kMargin end
  local y = boxes.layers.y + boxes.layers.h + 4
  list:place(x, y)
  looks_box = { x = x, y = y, w = kLooksWide, h = row * #names }
  looks_list = list
  the_looks = names
  view.dirty = true
end

-- **Demanar-ho al Nominatim** (1.1.22): one request and the page waits for it —a map held by a search for a moment is the price of
-- asking somebody else, and the strip says what is happening— (docs/30, docs/40, docs/70). **The clock of the service is kept here**:
-- two searches closer than a second are one search that waits, and a page that asked twice would be a page that the service refuses.
local function look_for(name)
  name = tostring(name or ''):match('^%s*(.-)%s*$') or ''
  if name == '' then
    hide_the_results()
    return
  end
  local now = sys.time_ms() or 0
  if last_search_ms ~= 0 then
    local wait = kSearchWaitMs - (now - last_search_ms)
    if wait > 0 then sys.delay(wait):await() end
  end
  last_search_ms = sys.time_ms() or 0
  -- **Una cerca nova esborra el carrer i la gota de l'anterior**: the mark answers the question that was asked, i una línia de dues
  -- cerques enrere és una línia que diu una cosa que ningú no ha preguntat (1.1.27, docs/30).
  the_ways = nil
  view.pin_lat, view.pin_lon = nil, nil
  search_said = string.format('looking for "%s"', name)
  console.print('map: ' .. search_said)
  local url = string.format(kSearchServer, kSearchResults, enc(name))
  local ok, answer = pcall(function() return http.get(url, 16384, kSearchMs):await() end)
  local status = (ok and type(answer) == 'table') and (answer.status or 0) or 0
  if not ok then
    search_said = 'the search did not answer: ' .. the_reason(answer)
    results = { { note = 'the search did not answer: ' .. the_reason(answer) } }
  elseif status ~= 200 then
    search_said = string.format('the search said %d', status)
    results = { { note = string.format('the search said %d and no places', status) } }
  else
    results = read_the_answers(answer.body)
    if #results == 0 then
      search_said = string.format('no place is called "%s"', name)
      results = { { note = search_said } }
    else
      search_said = string.format('%d places for "%s"', #results, name)
    end
  end
  last_search_ms = sys.time_ms() or 0
  console.print('map: ' .. search_said)
  build_the_results()
  view.dirty = true
  -- **La resposta es pinta encara que el teclat sigui a sobre** (1.1.22): the pause of the page is for the idle refreshes —the strip,
  -- the tiles, the receiver— and not for what a person asked: without this the list arrived and nobody saw it, and a name that finds
  -- nothing said nothing at all (l'amo: *«polsar intro al teclat o picar a la lupa no mostra resultats... si no hi ha resultats ha de
  -- dir-ho»*).
  paint_now = true
  forget_the_taps()
end

-- **La caixa de la cerca, feta una vegada per pàgina**: el text és de la persona i torna d'on era, i el 13 del teclat demana la cerca al
-- bucle i no dins del ganxo (docs/30, docs/45).
local function build_the_search()
  local boxes = the_boxes()
  if search_box ~= nil then
    search_box:place(boxes.search.x, boxes.search.y)
    return
  end
  local box = ui.textbox(boxes.search.w, boxes.search.h)
  if box == nil then return end
  box.scale = 2
  -- **La vora és la de la càpsula i no la de la caixa** (1.1.22): `framed = false` deixa la vora del color del paper, o sigui que la
  -- caixa és el paper de dins la càpsula i el que es veu és una sola forma (docs/30, docs/92).
  box.framed = false
  -- **El text abans del ganxo**: el que l'app hi posa no és cap tecla, i una pàgina que es torna a fer no ha de presentar-se a mig fer.
  box.text = search_text
  box.cursor = #search_text
  box.on_change = function(self, text)
    search_text = text or ''
    -- **La pàgina ha de dir el que s'ha tecleat i net** (docs/30): a box that does not present keeps the letters to itself.
    ui.present('gl16')
  end
  box.on_enter = function(self) search_wanted = self.text or '' end
  box:place(boxes.search.x, boxes.search.y)
  box.text = search_text
  box.cursor = #search_text
  box:invalidate()
  search_box = box
end

-- **Els tocs**: els quadres del zoom i de seguir, i qualsevol altre lloc del mapa que torna a posar la persona al mig (docs/30, docs/90).
-- **I la capçalera de la cerca no és del mapa** (1.1.22): el toc de la caixa és del sistema, el de la llista tria una resposta, i el que
-- tanca el desplegable no prem el que hi havia davall (docs/30, docs/90).
local function over_the_search(x, y)
  local boxes = the_boxes()
  return inside(boxes.mark, x, y) or inside(boxes.search, x, y) or (results ~= nil and inside(boxes.results, x, y))
    -- **I el menú de les capes és de la pàgina**: un dit que hi camina no arrossega el mapa (docs/30).
    or (looks_box ~= nil and inside(looks_box, x, y))
end

-- **El que hi ha sota el dit ho diu el control** (1.1.30): the boxes of the corner, the lens, the capsule and the list are the map's
-- own geometry, o sigui que la pàgina no torna a mesurar-los; el que és d'aquesta pàgina és què vol dir cada un (docs/30, docs/90).
local function tap_at(x, y)
  if the_map == nil then return end
  -- **El menú de les capes es mira abans que el mapa** (1.1.31): dins el menú hi ha una fila i fora el tanca, i res d'això no arriba al
  -- mapa (docs/30, docs/90).
  if looks_box ~= nil then
    if inside(looks_box, x, y) then
      local row = a_result_height()
      if row > 0 and the_looks ~= nil then
        local n = math.floor((y - looks_box.y) / row) + 1
        if n >= 1 and n <= #the_looks then pick_the_look(the_looks[n]) end
      end
    else
      hide_the_looks()
    end
    return
  end
  local what = the_map:hit(x, y)
  if what == 'plus' then
    set_zoom(view.zoom + 1)
  elseif what == 'minus' then
    set_zoom(view.zoom - 1)
  elseif what == 'follow' then
    follow_the_sky()
  elseif what == 'gear' then
    -- **La roda dentada obre la vista del cau**, i l'obre el bucle i no el gest (1.1.31, docs/90).
    cache_wanted = true
  elseif what == 'layers' then
    show_the_looks()
  elseif what == 'lens' then
    -- **La lupa demana el que hi ha escrit a la caixa**: amb la caixa buida el dit hi entra, que és el que fa un mapa quan la lupa no té res a
    -- buscar (1.1.22).
    if search_text == '' then
      if search_box ~= nil then pcall(ui.focus, search_box) end
    else
      search_wanted = search_text
    end
  elseif what == 'search' then
    return
  elseif what == 'results' then
    -- **La fila la tria també la pàgina** (1.1.31): el dit que cau dins la llista diu quina fila vol, i el que se'n fa és el que fa el
    -- clic del control (docs/30, docs/90).
    local row = a_result_height()
    local boxes = the_boxes()
    if results ~= nil and row > 0 then
      local n = math.floor((y - boxes.results.y) / row) + 1
      if n >= 1 and n <= #results and results[n].note == nil then pick_wanted = results[n] end
    end
  elseif results ~= nil then
    hide_the_results()
  else
    follow_the_sky()
  end
end

-- **Un doble toc és un destí** (1.0.10, i és el que l'amo vol dir amb «una app de navegació»): the point under the finger becomes the place
-- the person is going to, and a second double tap on that same mark lifts it. It is the gesture and not a menu because a map is a
-- surface: what you touch is where you go (docs/30, docs/90). **El lloc el diu el control** (1.1.30).
local function goal_at(x, y)
  if the_map == nil then return end
  local what, lat, lon = the_map:hit(x, y)
  if what ~= 'map' or lat == nil then return end
  -- **On és la destinació que ja hi ha, si n'hi ha**: tocar-la vol dir treure-la, i tocar a qualsevol altre lloc vol dir canviar-la.
  if view.goal_lat ~= nil then
    local lat_now, lon_now = the_centre()
    local cx, cy = the_map:proj(lat_now, lon_now, view.zoom)
    local gx, gy = the_map:proj(view.goal_lat, view.goal_lon, view.zoom)
    local mark_x = math.floor((gx - cx) * kTile + (wid / 2) + 0.5)
    local mark_y = math.floor((gy - cy) * kTile + ((hei - kNoteH) / 2) + 0.5)
    local dx, dy = x - mark_x, y - mark_y
    if dx * dx + dy * dy <= 40 * 40 then
      view.goal_lat, view.goal_lon = nil, nil
      view.dirty = true
      return
    end
  end
  view.goal_lat, view.goal_lon = lat, lon
  view.dirty = true
end

local function read_the_gestures()
  if not caps.touch or touch == nil then return end
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'move' then
      -- **El camí del dit, frame a frame** (1.1.30), que aquesta pàgina no llegeix pel bus compartit (`kFollowTheFinger`): el mapa es
      -- mou amb el `drag`, quan el dit marxa (l'amo: *«l'usuari no te feedback fins que treu el dit»*, docs/30).
      if kFollowTheFinger and not over_the_search(gesture.x or 0, gesture.y or 0) then
        pan(gesture.dx, gesture.dy)
        moved_on_the_map = true
      end
    elseif gesture.kind == 'drag' then
      -- **El final del contacte, que porta tot el camí**: a pàgina que ja ha seguit cada `move` no l'ha de tornar a aplicar, i una que
      -- no n'ha rebut cap —un vidre que només diu el drag— el mou aquí (docs/30, docs/90).
      if not moved_on_the_map and not over_the_search(gesture.x or 0, gesture.y or 0) then
        pan(gesture.dx, gesture.dy)
      end
      moved_on_the_map = false
      if kFollowTheFinger then dragging_until = (sys.time_ms() or 0) + 300 end
    elseif gesture.kind == 'tap' then
      tap_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'double' then
      goal_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'pinch' then
      -- **Els dos dits fan el zoom, i quan l'han fet es tornen a comptar** (1.1.28): `spread` és el que els dits s'han obert o
      -- tancat des de l'última lectura, i el gest arriba cada volta: se'n descompta el que s'ha gastat perquè els mateixos
      -- quaranta píxels no pugin el mapa dos cops (docs/30, docs/90).
      local spread = (gesture.spread or 0) + pinch_left
      local step = 0
      while spread >= kPinchPx do
        step = step + 1
        spread = spread - kPinchPx
      end
      while spread <= -kPinchPx do
        step = step - 1
        spread = spread + kPinchPx
      end
      pinch_left = spread
      if step ~= 0 then
        set_zoom(view.zoom + step)
        -- **El que fa el pessic surt al registre** (1.1.28): a gesture that nobody can see in a log is a gesture nobody can
        -- debug on a board, i una línia per pas de zoom és el que una prova pot llegir (docs/30, docs/85).
        console.print(string.format('map: pinch %+d, zoom %d', step, view.zoom))
      end
    end
    gesture = touch.gesture()
  end
end

-- **La tecla de la placa**: un toc torna a posar la persona al mig i una premuda llarga fa el mapa més gran, que és el que una placa amb un
-- sol botó pot oferir (docs/30, docs/50).
function on_button(kind, held_ms, key)
  if kind == 'long' then
    set_zoom(view.zoom + 1)
  else
    follow_the_sky()
  end
end

-- ------------------------------------------------------------------ la pàgina

-- **Amb el teclat a sobre la pàgina espera** (1.1.22, l'amo: *«La barra de baix de l'app map es refresca massa sovint i MOLESTA mentre
-- s'usa el teclat»*): el sistema no atura l'app amb la banda, o sigui que s'atura ella: ni franja ni mapa mentre s'escriu.
local function the_band_is_up()
  if the_keys == nil then the_keys = ui.keyboard() end
  return the_keys ~= nil and the_keys:visible() == true
end

local function layout()
  local map_h = hei - kNoteH
  if the_map ~= nil then the_map:place(0, 0) end
  if strip_canvas ~= nil then strip_canvas:place(0, map_h) end
end

local function build()
  local c = ui.caps()
  wid, hei = c.width, c.height
  -- **La pàgina diu la seva mida** (1.1.22): és la primera cosa que es pregunta quan una pàgina no s'encongeix amb el teclat, i una
  -- línia al registre és el que fa que una prova ho pugui mesurar sense endevinar el dibuix (docs/30, docs/85).
  console.print(string.format('map: the page is %dx%d', wid, hei))
  ui.clear(15)
  last_words = nil
  -- **El mapa és un control del sistema** (1.1.30): abans era un canvas que aquesta pàgina omplia de trossos des de Lua, i ara el dibuix
  -- —els trossos i tot el que hi va a sobre— és una crida de C++ (`kernel/mapview.cpp`, docs/30, docs/40, docs/90).
  the_map = ui.map(wid, hei - kNoteH)
  -- **Les capes les sap el control** (12/12): el nom, l'adreça, el to i el crèdit dels estils del servidor surten de `map:layers()`, i
  -- la pàgina només en fa el menú (docs/30, docs/40).
  if the_map ~= nil then the_styles = the_map:layers() or {} end
  strip_canvas = ui.canvas(wid, kNoteH)
  layout()
  -- **La capçalera i el desplegable van al damunt del mapa**: es fan després dels canvases perquè un control es compon en l'ordre en
  -- què s'ha fet, i el que ha de tapar el dibuix es fa l'últim (1.1.22, docs/30).
  build_the_search()
  build_the_results()
end

-- ------------------------------------------------------------------ la vista del cau: la roda dentada

-- **Què hi ha a la targeta i com es buida** (1.1.31, l'amo: *«un botó amb roda dentada que porta a una nova vista amb l'opció de purgar
-- tot el caché del mapa»*): comptar i esborrar és la mateixa passejada pels quatre nivells de `tiles/<capa>/<z>/<x>/` (docs/30, docs/70).
local in_the_cache = false
local cache_controls = nil
-- **L'àncora del mapa que hi havia**: el cau de la memòria es buida per la porta del control, que sobreviu al `release` (docs/70).
local the_cache_map = nil

-- **Una passejada pels trossos**: el compte és el que la pàgina diu i l'esborrat el que fa la fila (docs/70).
local function walk_the_tiles(purge)
  local seen, removed = 0, 0
  local root = fs.list(fs.data('tiles'))
  if root == nil then return seen, removed end
  for i = 1, #root do
    local look = root[i]
    if look.type == 'dir' then
      local look_path = fs.data('tiles/' .. look.name)
      local zs = fs.list(look_path)
      if zs ~= nil then
        for j = 1, #zs do
          if zs[j].type == 'dir' then
            local z_path = look_path .. '/' .. zs[j].name
            local xs = fs.list(z_path)
            if xs ~= nil then
              for k = 1, #xs do
                if xs[k].type == 'dir' then
                  local x_path = z_path .. '/' .. xs[k].name
                  local files = fs.list(x_path)
                  if files ~= nil then
                    for n = 1, #files do
                      if files[n].type == 'file' then
                        seen = seen + 1
                        if purge and pcall(fs.remove, x_path .. '/' .. files[n].name) then removed = removed + 1 end
                      end
                    end
                  end
                end
              end
            end
          end
        end
      end
    end
  end
  return seen, removed
end

-- **El cau de la memòria el diu el mapa que hi havia** (docs/30, docs/70).
local function the_memory_cache(forget)
  if the_cache_map == nil then return 0 end
  return the_cache_map:cache(forget) or 0
end

local function drop_the_cache_page()
  if cache_controls ~= nil then
    for i = 1, #cache_controls do cache_controls[i]:release() end
  end
  cache_controls = {}
end

-- **El que la vista diu**: els trossos de la targeta, els del cau, la fila que esborra i el que s'ha fet (docs/30, docs/90).
local function build_the_cache_page()
  drop_the_cache_page()
  ui.clear(15)
  local room = wid - 24
  local function a_row(text, scale, level, y)
    local one = a_line(room, ui.line_height(scale) + 6, text, scale, level)
    if one ~= nil then
      one:place(12, y)
      cache_controls[#cache_controls + 1] = one
    end
    return ui.line_height(scale) + 8
  end
  local y = 14
  -- **Una cosa que un dit tria és una llista d'una entrada** (docs/30, docs/90): la fila que purga i la que torna són la mateixa peça
  -- i el que les distingeix és què fa el clic.
  local function a_door(text, press)
    local row = a_result_height()
    if row <= 0 then return end
    local list = ui.list(room, row)
    if list == nil then return end
    list.row_height = row
    local entry = ui.list_entry(room, row)
    if entry ~= nil then
      entry.background = 15
      local words = a_line(room - 20, ui.line_height(2) + 4, text, 2, 0)
      if words ~= nil then
        words:place(10, (row - ui.line_height(2)) // 2)
        entry:add(words)
      end
      entry.on_click = press
      list:add(entry)
    end
    list:place(12, y)
    cache_controls[#cache_controls + 1] = list
    y = y + row + 8
  end
  y = y + a_row('The cache of the map', 2, 0, y)
  y = y + a_row(string.format('%d tile(s) on the card, %d of %d in the memory', cache_tiles, cache_slots, 30), 1, 0, y)
  y = y + 8
  a_door('Purge every tile on the card', function() purge_wanted = true end)
  if cache_said ~= '' then
    y = y + a_row(cache_said, 1, 0, y)
  end
  a_door('Back to the map', function() close_wanted = true end)
  a_row('A pinch or three taps also take you back.', 1, 4, hei - kNoteH)
end

-- **Una vista i no una altra pàgina del mapa** (docs/30): el mapa torna com era, i mentre dura la vista no dibuixa ni baixa res.
local function open_the_cache_page()
  cache_said = ''
  the_cache_map = the_map
  cache_tiles = walk_the_tiles(false)
  cache_slots = the_memory_cache(false)
  app.view_push()
  in_the_cache = true
  -- **El pessic torna a ser del sistema**: aquí no hi ha res a fer més gran, i el gest que tanca una pàgina és el que ha de tornar (docs/30).
  if caps.touch then pcall(touch.pinch_close, true) end
  -- **El mapa se'n va del vidre i la seva àncora es queda**, que és la porta del cau de la memòria (docs/30, docs/70).
  if the_map ~= nil then the_map:release() end
  if strip_canvas ~= nil then strip_canvas:release() end
  if search_box ~= nil then search_box:release() end
  if results_list ~= nil then results_list:release() end
  hide_the_looks()
  the_map, strip_canvas, search_box, results_list = nil, nil, nil, nil
  build_the_cache_page()
  ui.present('gc16')
  forget_the_taps()
  console.print(string.format('map: the cache page, %d tile(s) on the card', cache_tiles))
  while in_the_cache do
    sys.delay(80):await()
    if purge_wanted then
      purge_wanted = false
      cache_said = 'purging the tiles of the card...'
      build_the_cache_page()
      ui.present('gl16')
      local seen, removed = walk_the_tiles(true)
      cache_tiles = seen - removed
      cache_slots = the_memory_cache(true)
      cache_said = string.format('%d tile(s) removed from the card, %d left', removed, cache_tiles)
      build_the_cache_page()
      ui.present('gl16')
      console.print(string.format('map: %d tile(s) purged, %d left on the card', removed, cache_tiles))
    end
    if close_wanted then
      close_wanted = false
      in_the_cache = false
    end
    -- **Els gestos d'aquesta vista no són del mapa**: el que el dit fa aquí és el clic d'una fila, que és del control.
    if caps.touch and touch ~= nil then
      while touch.gesture() do end
    end
  end
  if caps.touch then pcall(touch.pinch_close, false) end
  drop_the_cache_page()
  ui.clear(15)
  the_cache_map = nil
  build()
  read_the_sky()
  paint_the_map()
  paint_the_strip()
  ui.present('gl16')
  was_typing = the_band_is_up()
  view.dirty = false
  console.print('map: back from the cache page')
end

-- **Els gestos del sistema ja han baixat la vista quan arriba `on_back`**: aquí només es diu que s'ha acabat (docs/30, docs/90).
function on_back(depth)
  if in_the_cache then
    console.print(string.format('map: the cache page is left, %d views left', depth))
    in_the_cache = false
  end
end

-- **El receptor s'encén quan la pàgina s'obre**: un mapa que ha d'esperar que una persona obri una altra app no és un mapa (docs/30,
-- docs/50). Si la placa no en té, la pàgina ho diu i el mapa es mou amb el dit.
if caps.gps then
  local ok, why = pcall(gps.on)
  if not ok then console.print('map: the receiver does not answer: ' .. tostring(why)) end
end

read_the_disk()
load_state()
build()
read_the_sky()
paint_the_map()
paint_the_strip()
ui.present('gl16')
save_state()

last_fix_ms = sys.time_ms() or 0
last_strip_ms = last_fix_ms

-- **Els ganxos es defineixen ABANS del bucle** (1.1.22): a `function on_resize` written after an endless loop is never defined, i una
-- pàgina que no contesta la mida es queda amb l'alçada del vidre i les files de baix sota la banda del teclat (l'amo: *«el teclat està
-- fora de la vista de l'app. No pot quedar solapat!!»*) (docs/30, docs/45, docs/90).
function on_resize(w, h)
  wid, hei = w, h
  -- **Amb la vista del cau oberta el que es torna a fer és el cau** (1.1.31): the map is not on the glass, and a `build` here would put
  -- it back on top of a page that is not the map (docs/30, docs/90).
  if in_the_cache then
    ui.clear(15)
    build_the_cache_page()
    ui.present('gl16')
    return
  end
  ui.clear(15)
  if the_map ~= nil then the_map:release() end
  if strip_canvas ~= nil then strip_canvas:release() end
  if search_box ~= nil then search_box:release() end
  if results_list ~= nil then results_list:release() end
  the_map, strip_canvas = nil, nil
  search_box, results_list = nil, nil
  build()
  read_the_sky()
  paint_the_map()
  paint_the_strip()
  ui.present('gl16')
  -- **I la pàgina acaba de ser pintada sencera** (1.1.22): el bucle mirava si la banda acabava de marxar i, creient-se que encara hi
  -- era, demanava **una segona passada sencera** just darrere d'aquesta —dos flaixos seguits per haver tocat una tecla—. El que hi havia
  -- pendent ja és en aquesta passada i el torn següent no hi torna.
  was_typing = the_band_is_up()
  view.dirty = false
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  -- **Una placa sense receptor no té res a apagar** (1.0.10): the table does not exist on a board that does not look at the sky, and
  -- `gps.off` there is an index of a nil and not a call that refuses.
  if not caps.gps then return end
  -- **El mòdul no s'apaga si el sistema el necessita**: amb el commutador de Settings encès el rellotge es creu el cel i el receptor ha de
  -- seguir engegat encara que aquesta pàgina se'n vagi (docs/30, docs/50).
  local ok, sync = pcall(cfg.gps_sync)
  if ok and sync == true then return end
  pcall(gps.off)
end

while true do
  sys.delay(60):await()
  local now = sys.time_ms() or 0

  -- **La cerca es fa al seu torn i no dins del ganxo de la caixa** (1.1.22): el ganxo només diu quin nom s'ha demanat, i la xarxa es
  -- pregunta des del bucle, que és el lloc on una pàgina pot esperar (docs/30, docs/45).
  if search_wanted ~= nil then
    local asked = search_wanted
    search_wanted = nil
    look_for(asked)
    last_strip_ms = 0
  end

  if pick_wanted ~= nil then
    local one = pick_wanted
    pick_wanted = nil
    pick_result(one)
  end

  -- **I el que la cerca havia dit no es queda a la franja per sempre** (docs/30, docs/85).
  if search_said ~= '' and now - last_search_ms > kSaidMs then search_said = '' end


  read_the_gestures()

  -- **La roda dentada deixa el mapa i el bucle se'n va amb la vista** (1.1.31): es fa aquí, quan el mapa ja ha rebut el dit, i la
  -- vista té el seu propi bucle fins que la persona en torna (docs/30, docs/90).
  if cache_wanted then
    cache_wanted = false
    open_the_cache_page()
  end

  if now - last_fix_ms >= kFixMs then
    last_fix_ms = now
    local was = the_fix
    read_the_sky()
    -- **El mapa segueix la persona però no a cada pas**: vint-i-vuit píxels és el que fa que caminar no repinti el paper cada segon i que
    -- el mapa no es quedi enrere en un cotxe (docs/30, docs/85).
    if view.follow and the_fix ~= nil then
      local lat, lon = the_centre()
      local x1, y1 = the_map:proj(lat, lon, view.zoom)
      local x2, y2 = the_map:proj(the_fix.lat, the_fix.lon, view.zoom)
      if math.sqrt((x2 - x1) ^ 2 + (y2 - y1) ^ 2) * kTile >= kFollowPx then view.dirty = true end
      -- **I el mig es queda on era**: si el cel marxa, el mapa no ha de saltar a la plaça de Catalunya; es queda on la persona era (docs/30).
      view.lat, view.lon = the_fix.lat, the_fix.lon
    end
    -- **Una posició que arriba per primer cop és un mapa que s'ha de fer**: sense això la pàgina es quedaria dient «esperant el cel» amb el
    -- cel ja a sobre (docs/30).
    if was == nil and the_fix ~= nil and view.follow then view.dirty = true end
  end

  -- **I mentrestant no es pinta res**: el que s'ha demanat mentre la banda era a sobre queda apuntat a `view.dirty` i surt al primer
  -- torn després, amb una sola passada (1.1.22).
  local typing = the_band_is_up()
  if was_typing and not typing then view.dirty = true end
  was_typing = typing
  local may_paint = (not typing) or paint_now
  paint_now = false
  -- **El dit s'ha aturat**: el que hi ha al vidre és la passada ràpida i el dibuix ha de tornar al seu to una vegada (1.1.30, docs/50).
  if draft_on and now >= dragging_until then
    draft_on = false
    view.dirty = true
  end

  if view.dirty and may_paint then
    view.dirty = false
    -- **El dit que arrossega paga la passada ràpida i el que mira en rep una de neta** (1.1.30): la passada d'una pàgina (`gld16`) és la
    -- que deixa el dibuix al seu to, i mentre el mapa es mou no hi ha to a què arribar —el que la persona vol veure és que el paper es mou—.
    -- **I la franja de sota no es toca mentre el dit camina**: dues caixes que es toquen són una de sola, i la pàgina sencera amb la passada
    -- ràpida puja com una de neta (el nucli no gosa una `du` de tot el vidre): la franja es pinta quan el dit s'atura (docs/30, docs/50).
    -- **Amb `kFollowTheFinger` això no passa mai**: sense el dit a sobre no hi ha res a mig fer, i la pàgina es pinta sencera i neta.
    local dragging = kFollowTheFinger and now < dragging_until
    paint_the_map()
    if not dragging then
      local words_changed = paint_the_strip()
      if words_changed then strip_canvas:invalidate() end
    end
    -- **La passada neta del final és `gl16` i no `gld16`** (1.1.30): el mapa que ha seguit el dit porta el fantasma de les passades
    -- ràpides, i `gld16` deixa dos setzens del que hi havia —el dibuix quedava amb un rastreix de quadres—, o sigui que el que el
    -- neteja és la passada sencera, com feia aquesta pàgina abans del control (docs/30, docs/50).
    ui.present(dragging and 'du' or 'gl16')
    draft_on = dragging
    -- **El mapa no es desa a cada pas del dit**: una escriptura a la targeta per cada frame d'un dit és el disc treballant per res, i el
    -- que s'ha de recordar és on la persona va deixar el mapa i no on era a mig camí (docs/30, docs/70).
    if not dragging then save_state() end
  elseif not typing and now - last_strip_ms >= kStripMs then
    last_strip_ms = now
    local painted, clean = paint_the_strip()
    if painted then
      strip_canvas:invalidate()
      ui.present(clean and 'gl16' or 'gld16')
    end
  end

  -- **Un torn de la cua, i el fa el control** (12/12): the page says its view and reads the numbers of the band; the order, the ring,
  -- the disk and one tile of the network are the control's, o siga que el que es baixa no ha de fer esperar el dibuix que la persona
  -- mira (docs/30, docs/40, docs/75).
  pump_the_tiles()

  -- **Un tros que arriba no repinta la pàgina a cada tros** (1.1.27, i es va veure amb la cerca: una vista nova són dotze trossos i cada
  -- un era un flaix de tot el vidre). El mapa es repinta **una vegada per segon com a molt**, i sempre quan ja no en queda cap per
  -- baixar: la persona veu el mapa omplir-se, i el panell pateix tres o quatre passades en comptes de dotze (docs/30, docs/50, docs/90).
  -- **I el tros sol no es pot pintar encara** (12/12, l'amo: *«no redibuixis mai de més… els altres dos tiles també parpellegen»*):
  -- el control composa el canvas sencer —la línia del carrer, la gota i la marca van per damunt de les costures— i el dany que en
  -- deixa és el mapa sencer, o sigui que aquesta pintada arrossega els trossos que ja hi eren. El que cal és que el control deixe com
  -- a dany només la caixa de cada tros que ha arribat **més les caixes dels elements que es mouen** (la marca, la gota, el carrer i el
  -- pin), que és el que no s'ha fet encara: pintar només el tros deixava la línia a punts i la marca vella al vidre (mesurat a
  -- l'emulador) (docs/30, docs/50, docs/85).
  if tiles_arrived and (now - last_tile_paint_ms >= kTilesPaintMs or map_pending == 0) then
    tiles_arrived = false
    last_tile_paint_ms = now
    -- **El control ja ha pintat el tros quan ha arribat** (1.1.64, l'amo: *«continuo veient redibuixats estranys»*): it painted that
    -- tile and the layers over it and left the box it owes as the damage, o sigui que el que la pàgina ha de fer és dir al vidre que
    -- es pinte —i no demanar el mapa sencer, que era el que tornava a pintar els onze trossos que ja hi eren— (docs/30, docs/85).
    if not view.dirty then ui.present('gl16') end
  end

  -- **Un pas de col·lector per torn**: every tile that arrives leaves ten kilobytes of answer and strings behind, and a step per turn
  -- keeps the peak flat instead of letting it climb until the collector has to take a big bite (docs/30, docs/75).
  if sys.gc ~= nil then sys.gc('step') end
end
