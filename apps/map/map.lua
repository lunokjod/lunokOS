-- map: **el mapa per navegar, a la tinta** (1.0.10, l'amo: *«Fes una app que obtingui els tiles de OpenStreetMap, vull una app completa
-- de GPS. Els tiles es guarden a l'SD i si cal, converteix-les al format mes adequat per carregar ràpid de l'SD»*, i després *«quan he dit
-- "vull una app completa de GPS" volia dir de navegació. L'app pot usar GPS, pero es opcional, per defecte, posa la posició a plaça
-- catalunya»*).
--
-- Quatre coses, i en aquest ordre:
--
--   · **on ets** —un tros de mapa centrat al receptor, amb l'escala del costat, el rumb i la posició als números de sota—;
--   · **on vas** —un doble toc fixa una destinació (i un altre damunt seu la treu), la marca es gira cap allà i sota hi ha la distància i
--     el rumb que falta—;
--   · **què hi ha a la vora** —el dit arrossega el mapa, la pinça i els dos quadres del cantó el fan més gran o més petit, i el quadre de
--     dalt a l'esquerra (o un toc enlloc) torna a posar la persona al mig—;
--   · **què hi ha a la targeta** —cada tros que arriba es converteix **una vegada** al format d'aquest sistema (`ICS1`, quatre bits per
--     píxel, que és exactament el que el vidre pren) i el PNG s'esborra: el que es llegeix després és una còpia i no una descompressió,
--     i el mapa es pinta sense pagar cap inflat (docs/46, docs/70, docs/75)—.
--
-- **El receptor és opcional** (1.0.10): la pàgina s'obre a la plaça de Catalunya de Barcelona i es deixa portar amb el dit quan la placa no
-- mira el cel o quan el cel encara no ha contestat, i el rumb i la distància a la destinació es compten des del mig del mapa. Amb posició,
-- el mig és la persona.
--
-- **Els trossos només es demanen quan es veuen, i el disc és la primera resposta.** No hi ha cap baixada per endavant ni cap cua que
-- segueixi el dit, i un tros que ja és a la targeta no es demana a ningú; el que el servidor de l'OpenStreetMap demana a qui el fa servir
-- és exactament això (docs/40).
--
-- **El que aquesta pàgina no fa**: no és la del cel. L'app `gps` diu la qualitat de la posició, els satèl·lits i l'hora del receptor; aquí
-- el cel només es pregunta per saber on ets (docs/30, docs/50).

local caps = sys.caps()

-- **`v1`**: la primera forma d'aquesta pàgina; una forma d'una altra versió es llença (docs/30, docs/45).
local kLayout = 'v2'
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
local kStripMs = 2000
local kFollowPx = 28

-- **Una baixada és una pàgina d'una cua** (docs/30): `E_BUSY` vol dir «més tard» i no «no», i el que no s'ha de fer és donar el tros per
-- perdut al primer torn.
local kBusyTries = 4
local kBusyWaitMs = 350
local kDownloadMs = 12000
local kNetworkRetryMs = 30000
local kBusyRetryMs = 3000

-- **L'espai**: per començar a baixar cal un megabyte lliure i per seguir mig. Un tros convertit són trenta-dos kilobytes, o sigui que el
-- terra és el que deixa acabar el que s'està escrivint i aturar-se abans de deixar la targeta plena (docs/70).
local kFreeToStart = 1024 * 1024
local kFreeFloor = 512 * 1024

-- **El cau de la memòria** (1.0.10, l'amo: *«hem d'aprofitar tots els recursos que tenim perqué el mapa es vegi el mes rápid
-- possible»*): els trossos que s'han pintat es queden **descodificats** en un bloc de sessió, i tornar a pintar el mapa és una
-- còpia de la PSRAM i no una lectura de la targeta més una descodificació. Mesurat a l'emulador amb la targeta: **~30 ms per tros**
-- llegit del disc, o sigui 330 ms per una vista de dotze; amb el cau, el mateix dibuix són desenes de mil·lisegons.
--
-- **La targeta no es toca mai**: això és un cau *damunt* del disc i no en lloc seu —el que s'ha baixat es queda a la targeta per
-- sempre, i el que es descarta d'aquí es torna a llegir d'allà si cal— (docs/30, docs/70, docs/75).
local kTilePixels = (kTile // 2) * kTile       -- 32 768: the pixels of a tile, four bits each
-- **Trenta forats**: els dotze del vidre i la tira que els envolta, que és tota la vista més el seu anell. I són trenta i no més perquè
-- un bloc de sessió és **d'un byte a un megabyte** (`sys.session`, docs/30): 30 × 32 776 són 983 280 B i 32 no hi caben.
local kSlots = 30

local kTileServer = 'https://tile.openstreetmap.org/%d/%d/%d.png'

-- **El to del dibuix** (1.0.12, l'amo: *«L'app Maps mostra els tiles molt clarets i poc definits... es pot demanar al servidor de
-- tiles que mostri altres colors?»*). **El servidor no té colors a demanar**: `tile.openstreetmap.org` serveix un sol estil
-- raster, sense cap paràmetre de paleta, i els altres que es podrien demanar o són igual de pàl·lids a setze nivells (HOT), o són
-- un mapa topogràfic gairebé negre (OpenTopoMap), o volen una clau d'API (Toner de Stamen i els de CARTO) —provat amb el mateix
-- tros de la plaça de Catalunya, 7/12—. El que sí que és a les nostres mans és **la corba amb què el dibuix es torna setze
-- nivells**: el paper d'OpenStreetMap és 242 de 255 i un edifici 213, o sigui **catorze i tretze de setze**, i per això el mapa
-- és un rentat. Amb `gamma` 3 els tons mitjans baixen (l'edifici a nou, l'aigua a vuit) i el paper i la tinta es queden on eren.
-- **La mirada és una carpeta i no un número al fitxer** (1.0.12): el tros que ja hi ha a la targeta es queda com va arribar —no
-- s'esborra mai el que s'ha baixat— i el dibuix nou es desa a `tiles/ink/…`, o sigui que els dos no es barregen i tornar enrere és
-- tornar a canviar el nom d'aquesta línia (docs/30, docs/40, docs/70).
local kLook = 'ink'
local kTileGamma = 3.0
-- **El crèdit és de la llicència i no de la pàgina** (l'OpenStreetMap és ODbL i els seus trossos demanen el nom de qui els ha fets): es
-- pinta al mapa, que és on és el dibuix, i també als números, que és on el llegeix una persona sense mirar-s'hi (docs/40).
local kCredit = '(c) OpenStreetMap contributors'

-- **El lloc on s'obre la pàgina quan no hi ha res** (1.0.10, l'amo: *«per defecte, posa la posició a plaça catalunya»*): the square of
-- Barcelona —41,387 °N i 2,170 °E— that the emulator walks on, which is a place that exists and is next door (docs/85).
local kHomeLat, kHomeLon = 41.3874, 2.17005

-- **La franja de sota**: quatre línies com a molt —on ets, com vas, on vas i què hi ha a la targeta—, i la del mig de les quatre només hi
-- és quan hi ha una destinació (docs/30).
local kNoteH = 104
local kMargin = 6
local kBoxSide = 56

local wid, hei = 540, 892
local map_canvas, strip_canvas
local state_block = nil

-- ------------------------------------------------------------------ el que la pàgina sap ara

local view = {
  zoom = kStartZoom,
  lat = nil,     -- the centre of the map, in degrees, when the person has moved it
  lon = nil,
  follow = true, -- whether the centre is the receiver
  goal_lat = nil, -- where the person is going, in degrees, or nil for no destination
  goal_lon = nil,
  dirty = true,  -- whether the map has to be painted again
}

local the_fix = nil          -- the table `gps.info()` gave, or nil
local said = ''              -- the line that says what is happening with the tiles
local missing = {}           -- the tiles the last paint wanted and did not find, the nearest first
local have, needed = 0, 0    -- how many of the tiles of the view are on the disk
local failed = {}            -- the tiles the server (or the card) refused in this run, so they are not asked again and again
local network_until = 0      -- while the clock is before this, the page does not ask the network again
local the_disk = nil         -- "sd", "littlefs" or nil: where `/data` is
local where_said = false     -- whether the log has been told where the tiles live
local last_fix_ms, last_strip_ms = 0, 0
local last_words = nil       -- the three lines that are on the strip, so a page that says the same thing is not repainted
local staging = nil         -- a canvas off the page that decodes one tile at a time
local tiles_block = nil      -- the session block with the decoded tiles
local tiles_at = {}          -- path -> the offset of its pixels inside the block
local tiles_used = {}        -- path -> the tick of the last time it was drawn (the one to give back)
local tiles_tick = 0
local absent = {}            -- path -> true when the card said it is not there: asking again is a syscall for nothing
local cache_said = false     -- whether the log has been told that the cache of tiles could not have a block

local space_free = nil       -- the bytes the volume behind `/data` had the last time it was asked
local last_space_ms = 0      -- and when that was, because walking a FAT is not a free question (docs/70)
local last_ring_ms = 0       -- and when the ring around the view was last looked at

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
    console.print(string.format('map: the tiles live in %s, look %s, tone %.1f (%s)', fs.data('tiles'), kLook, kTileGamma,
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

-- **La projecció de l'OpenStreetMap**, que és la del web sencer: les xifres de dalt de tot són les del servidor i no una invenció d'aquesta
-- pàgina —un tros del `z` és el mateix tros que obre un navegador— (docs/40).
local function k_clamp(value, low, high)
  if value < low then return low end
  if value > high then return high end
  return value
end

local function project(lat, lon, zoom)
  local n = 2 ^ zoom
  local x = (lon + 180) / 360 * n
  local s = math.sin(math.rad(k_clamp(lat, -85.05112878, 85.05112878)))
  local y = (0.5 - math.log((1 + s) / (1 - s)) / (4 * math.pi)) * n
  return x, y, n
end

local function unproject(x, y, zoom)
  local n = 2 ^ zoom
  local lon = x / n * 360 - 180
  -- **`math.sinh` no hi és en aquest Lua** (es va quedar fora a la 5.4): `sinh(k) = (e^k - e^-k) / 2`, i és el que fa que aquesta pàgina
  -- no depengui d'una funció que no existeix (docs/20).
  local e = math.exp(math.pi * (1 - 2 * y / n))
  local lat = math.deg(math.atan((e - 1 / e) / 2))
  return lat, lon
end

-- **Quants metres té un píxel** a aquesta latitud i aquest zoom: és el número del requadre d'escala i el que fa que el mapa sigui honest
-- amb el que mesura.
local function metres_per_pixel(lat, zoom)
  return 156543.033928041 * math.cos(math.rad(k_clamp(lat, -85, 85))) / (2 ^ zoom)
end

local function tile_folder(z, x)
  return fs.data(string.format('tiles/%s/%d/%d', kLook, z, x))
end

local function tile_path(z, x, y)
  return string.format('%s/%d.ics', tile_folder(z, x), y)
end

-- ------------------------------------------------------------------ el cau de la memòria: els trossos ja descodificats

-- **El bloc, demanat una vegada i guardat**: like the `state` block, a block the allocator has given back is not ours any more and its
-- calls raise, so the question is asked next to the use and not once at the top of the page (docs/30, docs/75).
local function the_tiles()
  if tiles_block ~= nil and not tiles_block:alive() then
    tiles_block = nil
    tiles_at, tiles_used = {}, {}
  end
  if tiles_block == nil then
    local block, why = sys.session('tiles', kSlots * kTilePixels)
    if block == nil then
      -- **Sense bloc el mapa es pinta igual i més lent**, i això s'ha de dir una vegada: una pàgina que calla i va lenta és pitjor que una
      -- que diu per què (docs/30, docs/75).
      if not cache_said then
        cache_said = true
        local reason = (type(why) == 'table') and tostring(why.code) or tostring(why)
        console.print('map: no block for the cache of tiles (' .. reason .. '): the map reads the card each time')
      end
      return nil
    end
    tiles_block = block
    tiles_at, tiles_used = {}, {}
  end
  return tiles_block
end

-- **Un forat buit primer, i el més vell després**: els primers trenta trossos d'una encesa no fan fora cap dels que ja hi són, i quan el
-- cau és ple el que marxa és el que fa més estona que no es pinta. El que hi ha al vidre s'ha pintat fa un moment, o sigui que el cau no
-- es pot menjar el que la persona està mirant (docs/30).
local function a_free_offset()
  for i = 0, kSlots - 1 do
    local at = i * kTilePixels
    local taken = false
    for _, offset in pairs(tiles_at) do
      if offset == at then
        taken = true
        break
      end
    end
    if not taken then return at end
  end
  local oldest_path, oldest_at, oldest_when = nil, nil, 0
  for path, at in pairs(tiles_at) do
    local when = tiles_used[path] or 0
    if oldest_path == nil or when < oldest_when then oldest_path, oldest_at, oldest_when = path, at, when end
  end
  if oldest_path ~= nil then
    tiles_at[oldest_path] = nil
    tiles_used[oldest_path] = nil
    return oldest_at
  end
  return 0
end

-- **Un tros a la memòria**: el descodifica una vegada i el deixa al bloc. Torna `'cached'` quan ja hi és, `'absent'` quan la targeta diu
-- que no hi ha el fitxer —i es queda dit per no tornar-ho a preguntar a cada pintada—, `'broken'` quan el que hi ha **no és un tros**, i
-- `'nocache'` quan no hi ha bloc o el descodificador no ha pogut: llavors el tros es pinta directament del fitxer, que és el camí de
-- sempre (docs/30, docs/46, docs/75).
--
-- **El que s'ha baixat i s'ha guardat bé no s'esborra mai** (1.0.10, l'amo: *«mai esborris de l'SD el que s'ha descarregat... sempre que
-- el tile s'hagi descarregat i guardat sense incidents»*): un cau que no ha pogut agafar un tros no és cap motiu per llençar-lo, i l'únic
-- fitxer que marxa d'aquesta pàgina és un que no té la mida d'un tros, o sigui una descàrrega que va quedar a mitges (docs/46, docs/70).
local function warm(path)
  if tiles_at[path] ~= nil then return 'cached' end
  if absent[path] then return 'absent' end
  local block = the_tiles()
  if block == nil then return 'nocache' end
  if staging == nil then return 'nocache' end
  -- **El tros es descodifica una vegada a un canvas fora de la pàgina i d'allà al bloc**: `fs.read` no serveix per a això —llegeix en
  -- finestres de 512 B i un tros de 32 KB li costa noranta-vuit mil·lisegons, mesurats—, mentre que la imatge d'un fitxer és una sola
  -- lectura i el canvas ja queda amb els píxels que el vidre pren (docs/30, docs/70, docs/75).
  if staging:image(0, 0, path, kTile, kTile) ~= true then
    local there = fs.stat(path)
    if there == nil then
      absent[path] = true
      return 'absent'
    end
    if there.size ~= kTileBytes then
      console.print(string.format('map: %s is %d B and a tile is %d: it goes', path, there.size, kTileBytes))
      pcall(fs.remove, path)
      absent[path] = true
      return 'broken'
    end
    return 'nocache'
  end
  local at = a_free_offset()
  local put = staging:capture(block, at)
  if put ~= kTilePixels then return 'nocache' end
  tiles_at[path] = at
  -- **El que encara no s'ha pintat és el primer que marxa**: the ring is kept for what the finger is about to show, and a tile of the
  -- glass, which is being drawn now, is never the one given back (docs/30).
  tiles_used[path] = 0
  return 'cached'
end

-- **Un tros a la pàgina**: de la PSRAM si ja hi és, i de la targeta una sola vegada si no. Torna si s'ha pintat i si el fitxer hi era,
-- que són dues coses diferents: un tros que hi és i no es pot pintar s'ha de dir i tornar a demanar (docs/30, docs/46).
local function draw_the_tile(cv, path, px, py)
  local state = warm(path)
  if state == 'cached' then
    local at = tiles_at[path]
    tiles_tick = tiles_tick + 1
    tiles_used[path] = tiles_tick
    if cv:blit(tiles_block, at, px, py, kTile, kTile) == true then return true, true end
    tiles_at[path] = nil
    tiles_used[path] = nil
    return false, true
  end
  if state == 'nocache' then
    -- **Sense bloc el mapa s'ha de pintar igual**: the file is decoded into the page as it was before the cache, which is slower and is
    -- still a map. **I el que no hi és no s'ha de dir trencat**: sense el bloc `warm` no ha pogut mirar el fitxer, o sigui que la
    -- pregunta es fa aquí abans de pintar-lo (docs/30, docs/75).
    if fs.stat(path) == nil then
      absent[path] = true
      return false, false
    end
    if cv:image(px, py, path, kTile, kTile) == true then return true, true end
    return false, true
  end
  return false, state == 'broken'
end

-- ------------------------------------------------------------------ pintar el mapa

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

-- **On són els tres quadres del cantó**: es calculen del mapa i no es guarden, perquè el mapa canvia de mida amb la placa i amb el teclat
-- (docs/30). El de dalt a l'esquerra diu si el mapa segueix el receptor.
local function the_boxes()
  local room = map_canvas and map_canvas:caps() or { width = wid, height = hei - kNoteH }
  return {
    follow = { x = kMargin, y = kMargin, w = kBoxSide, h = kBoxSide },
    plus = { x = room.width - kMargin - kBoxSide, y = kMargin, w = kBoxSide, h = kBoxSide },
    minus = { x = room.width - kMargin - kBoxSide, y = kMargin + kBoxSide + 8, w = kBoxSide, h = kBoxSide },
  }
end

local function inside(box, x, y)
  return box ~= nil and x >= box.x and x < box.x + box.w and y >= box.y and y < box.y + box.h
end

local function paint_a_button(cv, box, level, glyph)
  -- **El quadre és blanc i la vora negra**: sobre un mapa de grisos un quadre negre es confon amb un edifici i un de gris amb una carretera
  -- (docs/30, docs/90).
  cv:rect(box.x, box.y, box.w, box.h, level)
  cv:frame(box.x, box.y, box.w, box.h, 0)
  local scale = 4
  local w = ui.text_width(glyph, scale)
  local h = ui.line_height(scale)
  cv:text(box.x + (box.w - w) // 2, box.y + (box.h - h) // 2, glyph, scale, 0)
end

-- **L'escala gràfica**: la barra que diu quants metres són els píxels que hi ha al costat. Les mides són les d'una persona i no les d'un
-- número rodó de píxels —deu metres, cent, un quilòmetre— (docs/30).
local kBarres = { 5, 10, 20, 50, 100, 200, 500, 1000, 2000, 5000, 10000, 20000, 50000, 100000, 200000 }

local function paint_the_scale(cv, box, lat, zoom)
  local mpp = metres_per_pixel(lat, zoom)
  local metres, pixels = kBarres[1], 1
  for i = 1, #kBarres do
    local px = math.floor(kBarres[i] / mpp + 0.5)
    if px > box.width // 3 then break end
    metres, pixels = kBarres[i], px
  end
  if pixels < 2 then pixels = 2 end
  local words = (metres >= 1000) and string.format('%d km', metres // 1000) or string.format('%d m', metres)
  local y = box.height - 20
  local x = 10
  cv:rect(x - 3, y - ui.line_height(2) - 4, ui.text_width(words, 2) + 8, ui.line_height(2) + 18, 15)
  cv:text(x, y - ui.line_height(2) - 2, words, 2, 0)
  cv:rect(x, y, pixels, 2, 0)
  cv:rect(x, y - 4, 2, 6, 0)
  cv:rect(x + pixels - 2, y - 4, 2, 6, 0)
end

-- **El crèdit**, que és de la llicència: un requadre blanc al cantó del dibuix, que és on el mapa és (docs/40).
local function paint_the_credit(cv, box)
  local scale = a_scale_that_fits({ kCredit }, box.width - 16, 2)
  local w = ui.text_width(kCredit, scale)
  local h = ui.line_height(scale)
  local x = box.width - w - 6
  local y = box.height - h - 4
  cv:rect(x - 3, y - 2, w + 6, h + 4, 15)
  cv:text(x, y, kCredit, scale, 4)
end

-- ------------------------------------------------------------------ navegar: on ets, on vas i quant falta

-- **Quants metres hi ha entre dos punts del món**: la fórmula de la semiesfera —la de tots els navegadors— i no una recta en graus, que a
-- la latitud de casa es queda curta (docs/30).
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

-- **La línia de punts i el cercle de la destinació**: el que fa que el mapa digui on vas i no només on ets. Un doble toc la fixa i un altre
-- damunt seu la treu (docs/30, docs/90).
local function paint_the_goal(cv, box, left, top, zoom)
  local gx, gy = project(view.goal_lat, view.goal_lon, zoom)
  local x = math.floor((gx - left) * kTile + 0.5)
  local y = math.floor((gy - top) * kTile + 0.5)
  if x < -40 or x > box.width + 40 or y < -40 or y > box.height + 40 then return end

  -- **Des d'on es compta**: la persona si la hi ha, i el mig del mapa si no (el receptor és opcional).
  local from_x, from_y = box.width // 2, box.height // 2
  if the_fix ~= nil and not view.follow then
    local fx, fy = project(the_fix.lat, the_fix.lon, zoom)
    from_x = math.floor((fx - left) * kTile + 0.5)
    from_y = math.floor((fy - top) * kTile + 0.5)
  end
  local dx, dy = x - from_x, y - from_y
  local long = math.sqrt(dx * dx + dy * dy)
  -- **La ratlla va a punts i no sencera**: una línia de debò es confondria amb un carrer, i el que aquesta pàgina diu és «en línia recta i
  -- sense carretera» (docs/30, docs/90).
  local dash, gap = 7, 7
  local at = 0
  while at < long do
    local a = at / long
    local b = math.min((at + dash) / long, 1)
    cv:line(math.floor(from_x + dx * a), math.floor(from_y + dy * a),
            math.floor(from_x + dx * b), math.floor(from_y + dy * b), 4)
    at = at + dash + gap
  end
  cv:circle(x, y, 11, 15)
  cv:circle(x, y, 10, 0)
  cv:disc(x, y, 3, 0)
end

-- **La persona**: un punt negre amb un anell blanc, perquè sobre una carretera negra el punt no desaparegui, i una ratlla que, si hi ha
-- destinació, assenyala cap allà i, si no, cap a on camina. És l'única cosa d'aquesta pàgina que no és del mapa (docs/30).
local function paint_the_mark(cv, x, y, fix)
  cv:circle(x, y, 9, 15)
  cv:disc(x, y, 6, 0)
  local angle = nil
  if fix ~= nil and view.goal_lat ~= nil then
    angle = math.rad(the_bearing(fix.lat, fix.lon, view.goal_lat, view.goal_lon) - 90)
  elseif fix ~= nil and fix.course ~= nil and (fix.speed or 0) > 0.5 then
    angle = math.rad((fix.course or 0) - 90)
  end
  if angle ~= nil then
    local long = 24
    cv:line(x, y, x + math.floor(math.cos(angle) * long), y + math.floor(math.sin(angle) * long), 0)
  end
end

-- **Els tres quadres del cantó**, que són l'única cosa que aquesta pàgina té de botó: el zoom més gran, el més petit, i la diana que diu si el
-- mapa va amb la persona (plena) o se n'ha anat (buida i amb un toc torna) (docs/30, docs/90).
local function paint_the_boxes(cv)
  local boxes = the_boxes()
  paint_a_button(cv, boxes.plus, 15, '+')
  paint_a_button(cv, boxes.minus, 15, '-')
  paint_a_button(cv, boxes.follow, view.follow and 0 or 15, '')
  local c = boxes.follow
  local mx, my = c.x + c.w // 2, c.y + c.h // 2
  cv:circle(mx, my, 13, view.follow and 15 or 0)
  cv:disc(mx, my, 4, view.follow and 15 or 0)
end

local function paint_the_map()
  local cv = map_canvas
  if cv == nil then return end
  local box = cv:caps()
  cv:clear(15)
  missing, have, needed = {}, 0, 0

  -- **Sempre hi ha un mig** (1.0.10): el receptor, el lloc on la persona va deixar el mapa, o la plaça de Catalunya (docs/30, docs/40).
  local lat, lon = the_centre()
  local zoom = view.zoom
  local cx, cy, n = project(lat, lon, zoom)
  local left = cx - (box.width / 2) / kTile
  local top = cy - (box.height / 2) / kTile
  local first_x = math.floor(left)
  local last_x = math.floor(left + box.width / kTile)
  local first_y = math.floor(top)
  local last_y = math.floor(top + box.height / kTile)

  for ty = first_y, last_y do
    for tx = first_x, last_x do
      if ty >= 0 and ty < n then
        local col = tx % n
        local px = math.floor((tx - left) * kTile + 0.5)
        -- **Un tros comença en un píxel parell**: the painter copies a picture that lands on an even pixel as whole rows and not pixel by
        -- pixel, and one pixel of difference in a map nobody measures is nothing (docs/30, docs/75).
        px = px - px % 2
        local py = math.floor((ty - top) * kTile + 0.5)
        local path = tile_path(zoom, col, ty)
        local slot = string.format('%d/%d@%d', col, ty, zoom)
        needed = needed + 1
        -- **Un tros que ja és a la targeta no es demana a ningú** (1.0.10): the disk is the first answer and the network is only for what
        -- is missing, so a view that has been seen before is drawn without asking for a single page (the owner: *«Evidentment, si estàn a
        -- disc, no es demanen a xarxa»*). The queue below is filled with the ones that are **not** there and with nothing else.
        local painted, on_disk = draw_the_tile(cv, path, px, py)
        if painted then
          have = have + 1
        elseif on_disk then
          -- **I un tros que hi és i no es pot pintar no és un tros**: the disk said it is there and the painter said no, so it has been
          -- thrown away and it is asked for once more —`failed` keeps that from becoming a loop— (docs/46, docs/70).
          said = string.format('tile %s cannot be drawn: it is thrown away', slot)
          console.print('map: ' .. said)
          failed[slot] = true
          cv:rect(px + 1, py + 1, kTile - 2, kTile - 2, 13)
        else
          -- **Un tros que ve es veu com un tros que ve** i no com un forat: un requadre clar i prou, sense el nom del tros a sobre, perquè
          -- el que la persona ha de saber és que el mapa s'està omplint i no quins números té el servidor (docs/30).
          cv:rect(px + 1, py + 1, kTile - 2, kTile - 2, 13)
          missing[#missing + 1] = {
            z = zoom, x = col, y = ty,
            d = (tx + 0.5 - cx) ^ 2 + (ty + 0.5 - cy) ^ 2,
          }
        end
      end
    end
  end
  table.sort(missing, function(a, b) return a.d < b.d end)
  if needed == have then said = '' end

  if view.goal_lat ~= nil then paint_the_goal(cv, box, left, top, zoom) end

  -- **La marca**: al mig quan el mapa segueix el receptor, i al seu lloc quan la persona se n'ha anat (docs/30).
  if the_fix ~= nil then
    local mx, my
    if view.follow then
      mx, my = box.width // 2, box.height // 2
    else
      local fx, fy = project(the_fix.lat, the_fix.lon, zoom)
      mx = math.floor((fx - left) * kTile + 0.5)
      my = math.floor((fy - top) * kTile + 0.5)
    end
    if mx >= -20 and mx <= box.width + 20 and my >= -20 and my <= box.height + 20 then paint_the_mark(cv, mx, my, the_fix) end
  end

  paint_the_scale(cv, box, lat, zoom)
  paint_the_boxes(cv)
  paint_the_credit(cv, box)
end

-- ------------------------------------------------------------------ els números de sota

local function lat_lon(value, positive, negative)
  local number = value or 0
  local side = (number < 0) and negative or positive
  if number < 0 then number = -number end
  return string.format('%.7f %s', number, side)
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
  if last == '' then
    local where = (the_disk == 'sd') and 'the card' or 'the flash'
    if needed > 0 then
      last = string.format('%d of %d tiles on %s', have, needed, where)
    else
      last = string.format('the view is whole, %d tiles on %s', have, where)
    end
  end
  lines[#lines + 1] = { text = last, level = 6, most = 2 }
  return lines
end

local function paint_the_strip()
  local cv = strip_canvas
  if cv == nil then return false end
  local words = the_words()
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
  local y = 6
  for i = 1, #words do
    local one = words[i]
    local scale = a_scale_that_fits({ one.text }, box.width - 20, one.most)
    cv:text(10, y, one.text, scale, one.level)
    y = y + ui.line_height(scale) + 4
  end
  return true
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

-- **Un tros es converteix una vegada i prou** (1.0.10, i és el que l'amo demana amb «converteix-les al format més adequat»): el sistema
-- descodifica, encaixa i empaqueta el dibuix (`fs.pack`) i el PNG que ha servit per fer-ho s'esborra, perquè el que es vol llegir després de
-- la targeta és una còpia de quatre bits i no una imatge comprimida (docs/30, docs/46, docs/75).
local function fetch(one)
  local folder = tile_folder(one.z, one.x)
  pcall(fs.mkdir, fs.data('tiles'))
  pcall(fs.mkdir, fs.data('tiles/' .. kLook))
  pcall(fs.mkdir, fs.data(string.format('tiles/%s/%d', kLook, one.z)))
  pcall(fs.mkdir, folder)
  local png = string.format('%s/%d.png', folder, one.y)
  local ics = string.format('%s/%d.ics', folder, one.y)
  local slot = string.format('%d/%d', one.x, one.y)
  local key = string.format('%d/%d@%d', one.x, one.y, one.z)

  local space = fs.space(fs.data())
  local free_bytes = (type(space) == 'table') and (space.free or 0) or 0
  if type(space) == 'table' and free_bytes < kFreeFloor then
    said = string.format('the disk is full: %d KB free, the tiles stop coming', free_bytes // 1024)
    return false
  end

  pcall(fs.remove, png)
  said = 'getting ' .. slot
  local address = string.format(kTileServer, one.z, one.x, one.y)
  local ok, answer = false, nil
  for attempt = 1, kBusyTries do
    ok, answer = pcall(function() return http.download(address, png, kDownloadMs):await() end)
    local code = (not ok) and ((type(answer) == 'table') and answer.code or tostring(answer)) or nil
    if code ~= 'E_BUSY' or attempt == kBusyTries then break end
    sys.delay(kBusyWaitMs):await()
  end
  if not ok then
    local code = (type(answer) == 'table') and tostring(answer.code) or tostring(answer)
    local why = (type(answer) == 'table') and answer.message or nil
    pcall(fs.remove, png)
    -- **Un «més tard» no és un «no»** (docs/30): the radio can come up while the page is open, a busy radio is busy for a moment and a
    -- full disk can be emptied — none of the three is a tile that will never arrive, and none of them is written into `failed`.
    network_until = (sys.time_ms() or 0) + kNetworkRetryMs
    if code == 'E_BUSY' then
      network_until = (sys.time_ms() or 0) + kBusyRetryMs
      said = 'the radio is busy: the tile comes back in a moment'
    elseif code == 'E_NOSPC' then
      said = 'there is no room for the tile: the disk is full'
    elseif code == 'E_NORADIO' then
      -- **La clau del panell i no una ràdio espatllada** (1.0.19): the killswitch of the Wi-Fi is the person's, i el que la pàgina ha
      -- de dir és quina clau falta i no el nom d'un error (docs/30, docs/50).
      said = 'the Wi-Fi key of the panel is off: the map is the one on the disk'
    elseif code == 'E_NONET' or code == 'E_TIMEOUT' or code == 'E_TLS' then
      said = string.format('no network (%s): the map is the one on the disk', code)
    else
      -- **A «no» that will not change**: the server refused the tile or the card refused the file, and asking again in this run would be
      -- the same answer (docs/30, docs/70).
      failed[key] = true
      said = string.format('tile %s: %s', slot, code)
      if why ~= nil and tostring(why) ~= '' then said = said .. ': ' .. tostring(why) end
    end
    console.print('map: ' .. said)
    return false
  end

  local status = (type(answer) == 'table') and (answer.status or 0) or 0
  if status == 403 or status == 429 then
    -- **El servidor que diu «prou» es creu**: el que fa servir els trossos de l'OpenStreetMap té un tracte i el que no el respecta es queda
    -- sense mapa per a tothom (docs/40).
    network_until = (sys.time_ms() or 0) + kNetworkRetryMs
    said = string.format('the tile server said %d: waiting before asking again', status)
    console.print('map: ' .. said)
    pcall(fs.remove, png)
    return false
  end
  if status ~= 200 then
    failed[key] = true
    said = string.format('tile %s: the server said %d', slot, status)
    pcall(fs.remove, png)
    console.print('map: ' .. said)
    return false
  end

  -- **El sistema el converteix i l'app no el toca** (`fs.pack`, 1.0.10): la foto surt de la targeta com el dibuix que el vidre ja pren i el
  -- PNG se'n va, perquè el que s'ha de quedar al disc és el que es llegeix per pintar (docs/30, docs/46, docs/75).
  local packed, why = fs.pack(png, ics, kTile, kTileGamma)
  pcall(fs.remove, png)
  if packed == nil then
    failed[key] = true
    said = string.format('tile %s did not convert: %s', slot, the_reason(why))
    console.print('map: ' .. said)
    return false
  end
  -- **El tros que acaba d'arribar ja és a la targeta**: the memo that says it is not there has to go, or the paint would keep drawing a
  -- hole where the file is (docs/30).
  absent[ics] = nil
  said = ''
  return true
end

-- **El següent tros que cal**: el més a prop del mig dels que falten i que ningú no ha refusat encara. El que falla no s'insisteix dins
-- d'aquesta encesa, perquè un error de la targeta no s'ha de convertir en cent peticions.
local function the_next_tile()
  for i = 1, #missing do
    local one = missing[i]
    if not failed[string.format('%d/%d@%d', one.x, one.y, one.z)] then return one end
  end
  return nil
end

-- **La tira de trossos que envolta la vista, a la memòria abans que el dit hi arribi**: one per turn, from the card and never from the
-- network, and only when there is nothing to download —the card is the slow thing here, and reading it while the radio works is a moment
-- the person is not waiting for anything— (docs/30, docs/70).
local function keep_the_ring()
  local lat, lon = the_centre()
  local zoom = view.zoom
  local cx, cy, n = project(lat, lon, zoom)
  local wide = wid / kTile
  local tall = (hei - kNoteH) / kTile
  local left = cx - wide / 2
  local top = cy - tall / 2
  local first_x = math.floor(left)
  local last_x = math.floor(left + wide)
  local first_y = math.floor(top)
  local last_y = math.floor(top + tall)
  local best, best_d = nil, nil
  for ty = first_y - 1, last_y + 1 do
    for tx = first_x - 1, last_x + 1 do
      local on_the_edge = (tx < first_x) or (tx > last_x) or (ty < first_y) or (ty > last_y)
      if on_the_edge and ty >= 0 and ty < n then
        local path = tile_path(zoom, tx % n, ty)
        if tiles_at[path] == nil and not absent[path] then
          local d = (tx + 0.5 - cx) ^ 2 + (ty + 0.5 - cy) ^ 2
          if best_d == nil or d < best_d then best, best_d = path, d end
        end
      end
    end
  end
  if best == nil then return false end
  return warm(best) == 'cached'
end

-- ------------------------------------------------------------------ moure el mapa

local function set_zoom(zoom)
  zoom = math.max(kMinZoom, math.min(kMaxZoom, math.floor(zoom)))
  if zoom == view.zoom then return end
  -- **El punt del mig es queda al mig**: el zoom és una lupa sobre el que la persona mira i no un salt a un altre lloc (docs/30).
  local lat, lon = the_centre()
  view.zoom = zoom
  if lat ~= nil then
    local x, y = project(lat, lon, zoom)
    view.lat, view.lon = unproject(x, y, zoom)
  end
  view.dirty = true
end

local function pan(dx, dy)
  local lat, lon = the_centre()
  if lat == nil then return end
  local x, y, n = project(lat, lon, view.zoom)
  -- **El dit empeny el paper**: arrossegar cap a la dreta ensenya el que hi ha a l'esquerra, o sigui que el mig se'n va cap a l'esquerra.
  local nx = x - (dx or 0) / kTile
  local ny = k_clamp(y - (dy or 0) / kTile, 0, n)
  nx = nx % n
  view.lat, view.lon = unproject(nx, ny, view.zoom)
  view.follow = false
  view.dirty = true
end

local function follow_the_sky()
  view.follow = true
  view.dirty = true
end

-- **Els tocs**: els dos quadres del zoom, el de seguir, i qualsevol altre lloc del mapa que torna a posar la persona al mig —que és el que
-- fa un mapa quan el mous i et perds— (docs/30, docs/90).
local function tap_at(x, y)
  local boxes = the_boxes()
  if inside(boxes.plus, x, y) then
    set_zoom(view.zoom + 1)
  elseif inside(boxes.minus, x, y) then
    set_zoom(view.zoom - 1)
  else
    follow_the_sky()
  end
end

-- **Un doble toc és un destí** (1.0.10, i és el que l'amo vol dir amb «una app de navegació»): the point under the finger becomes the place
-- the person is going to, and a second double tap on that same mark lifts it. It is the gesture and not a menu because a map is a
-- surface: what you touch is where you go (docs/30, docs/90).
local function goal_at(x, y)
  local boxes = the_boxes()
  if inside(boxes.plus, x, y) or inside(boxes.minus, x, y) or inside(boxes.follow, x, y) then return end
  local lat, lon = the_centre()
  local cx, cy = project(lat, lon, view.zoom)
  local left = cx - (wid / 2) / kTile
  local top = cy - ((hei - kNoteH) / 2) / kTile
  -- **On és la destinació que ja hi ha, si n'hi ha**: tocar-la vol dir treure-la, i tocar a qualsevol altre lloc vol dir canviar-la.
  if view.goal_lat ~= nil then
    local gx, gy = project(view.goal_lat, view.goal_lon, view.zoom)
    local mark_x = math.floor((gx - left) * kTile + 0.5)
    local mark_y = math.floor((gy - top) * kTile + 0.5)
    local dx, dy = x - mark_x, y - mark_y
    if dx * dx + dy * dy <= 40 * 40 then
      view.goal_lat, view.goal_lon = nil, nil
      view.dirty = true
      return
    end
  end
  local tile_x = left + x / kTile
  local tile_y = top + y / kTile
  local n = 2 ^ view.zoom
  view.goal_lat, view.goal_lon = unproject((tile_x % n + n) % n, k_clamp(tile_y, 0, n), view.zoom)
  view.dirty = true
end

local function read_the_gestures()
  if not caps.touch or touch == nil then return end
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'drag' then
      pan(gesture.dx, gesture.dy)
    elseif gesture.kind == 'tap' then
      tap_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'double' then
      goal_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'pinch' then
      local spread = gesture.spread or 0
      if spread > 40 then
        set_zoom(view.zoom + 1)
      elseif spread < -40 then
        set_zoom(view.zoom - 1)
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

local function layout()
  local map_h = hei - kNoteH
  if map_canvas ~= nil then map_canvas:place(0, 0) end
  if strip_canvas ~= nil then strip_canvas:place(0, map_h) end
end

local function build()
  local c = ui.caps()
  wid, hei = c.width, c.height
  ui.clear(15)
  last_words = nil
  map_canvas = ui.canvas(wid, hei - kNoteH)
  strip_canvas = ui.canvas(wid, kNoteH)
  -- **El canvas d'estadi, fora de la pàgina**: un control neix fill de la vista, o sigui que se'l col·loca **sota** el vidre —on el
  -- sistema no el pinta perquè és fora de la vista— i només serveix per descodificar-hi un tros abans de capturar-lo (docs/30, docs/75).
  staging = ui.canvas(kTile, kTile)
  if staging ~= nil then
    staging:place(0, hei + 8)
    staging:clear(15)
  end
  layout()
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

while true do
  sys.delay(60):await()
  local now = sys.time_ms() or 0

  read_the_gestures()

  if now - last_fix_ms >= kFixMs then
    last_fix_ms = now
    local was = the_fix
    read_the_sky()
    -- **El mapa segueix la persona però no a cada pas**: vint-i-vuit píxels és el que fa que caminar no repinti el paper cada segon i que
    -- el mapa no es quedi enrere en un cotxe (docs/30, docs/85).
    if view.follow and the_fix ~= nil then
      local lat, lon = the_centre()
      local x1, y1 = project(lat, lon, view.zoom)
      local x2, y2 = project(the_fix.lat, the_fix.lon, view.zoom)
      if math.sqrt((x2 - x1) ^ 2 + (y2 - y1) ^ 2) * kTile >= kFollowPx then view.dirty = true end
      -- **I el mig es queda on era**: si el cel marxa, el mapa no ha de saltar a la plaça de Catalunya; es queda on la persona era (docs/30).
      view.lat, view.lon = the_fix.lat, the_fix.lon
    end
    -- **Una posició que arriba per primer cop és un mapa que s'ha de fer**: sense això la pàgina es quedaria dient «esperant el cel» amb el
    -- cel ja a sobre (docs/30).
    if was == nil and the_fix ~= nil and view.follow then view.dirty = true end
  end

  if view.dirty then
    view.dirty = false
    paint_the_map()
    local words_changed = paint_the_strip()
    map_canvas:invalidate()
    if words_changed then strip_canvas:invalidate() end
    ui.present('gl16')
    save_state()
  elseif now - last_strip_ms >= kStripMs then
    last_strip_ms = now
    if paint_the_strip() then
      strip_canvas:invalidate()
      ui.present('gl16')
    end
  end

  -- **Un tros per torn** i només quan el mapa ja és a la tinta: el que es baixa no ha de fer esperar el dibuix que la persona mira
  -- (docs/30, docs/75). **L'espai es pregunta cada cinc segons i no a cada torn**: passejar per un FAT costa més que dibuixar el tros que
  -- s'està decidint si hi cap (docs/70).
  if now >= network_until then
    local one = the_next_tile()
    if one ~= nil then
      if now - last_space_ms >= 5000 then
        last_space_ms = now
        local space = fs.space(fs.data())
        space_free = (type(space) == 'table') and (space.free or 0) or nil
      end
      if space_free ~= nil and space_free < kFreeToStart then
        said = string.format('the disk has %d KB free: the tiles are not kept', space_free // 1024)
      elseif fetch(one) then
        view.dirty = true
        last_space_ms = 0
      end
    elseif now - last_ring_ms >= 500 then
      -- **El que ja és a la targeta s'endú a la memòria de poc a poc**: a tile every half second, which is a read of the card in a moment
      -- nobody is waiting and what makes a pan a copy of the PSRAM instead of twelve reads (docs/30, docs/75).
      last_ring_ms = now
      keep_the_ring()
    end
  end

  -- **Un pas de col·lector per torn**: every tile that arrives leaves ten kilobytes of answer and strings behind, and a step per turn
  -- keeps the peak flat instead of letting it climb until the collector has to take a big bite (docs/30, docs/75).
  if sys.gc ~= nil then sys.gc('step') end
end

function on_resize(w, h)
  wid, hei = w, h
  ui.clear(15)
  if map_canvas ~= nil then map_canvas:release() end
  if strip_canvas ~= nil then strip_canvas:release() end
  if staging ~= nil then staging:release() end
  map_canvas, strip_canvas, staging = nil, nil, nil
  build()
  read_the_sky()
  paint_the_map()
  paint_the_strip()
  ui.present('gl16')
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
