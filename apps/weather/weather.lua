-- weather: **les dues respostes d'OpenWeatherMap al disc, i el que hi diu, amb l'edat ben visible** (0.199.0). Fa això:
--
--   1. Mira si la placa té credencials a `/data/weather/openweather.txt` (`appid=`, `lat=`, `lon=`). Si no les té, s'ha
--      acabat: no es baixa res i la pàgina diu que es deixa escriure amb l'engranatge.
--   2. Si les té, mira `now.json` i `forecast.json` de `/data/weather/`: **l'hora del fitxer** diu si són més vells de
--      **tres hores**. Si ho són —o si no hi són— es baixen de nou les dues respostes de la 2.5. Quan el disc no en sap l'hora,
--      mana la marca de `kept.txt`, que és la del rellotge que no salta (0.200.73).
--   3. I **ensenya el que hi ha als fitxers**, sigui d'ara o de fa hores. El títol de la pàgina és **el lloc** —el `name` de
--      la resposta d'ara— i sota, més petit, l'avís de quan és: `Data from 3 h ago` o `Data from just now`. Una dada vella
--      dita com a vella és una dada que serveix; la mateixa dada sense dir-ho és una mentida. **Els dies i les hores són
--      gràfiques** —tres per pàgina, amb els dies a l'eix de sota— i la pàgina es pinta amb dues tintes —tinta i paper— (0.200.37).
--
-- **L'edat és la del fitxer i no una marca a part** (0.199.0): littlefs desa l'hora de modificació i la targeta també, i
-- `fs.stat(...).mtime` la dona en segons de l'època. **Però això només és cert si la placa sap quina hora és**: `mtime` i
-- `time.now()` surten del mateix rellotge, i una placa que no ha estat mai posada a l'hora contesta zero a tots dos, o sigui que
-- l'edat no es pot calcular i l'app tornava a baixar **a cada obertura** —dues pàgines cada cop, fins que el munt no podia fer la
-- tasca de la descàrrega— (0.200.73). Des d'aleshores el que es pot provar és el que mana: si el disc no dona l'edat, mana la
-- marca de quan es va baixar amb el rellotge que no salta (`kept.txt`, `time.mono_ms()`), i allà on tampoc no se'n pot saber res
-- es baixa un cop per encesa i prou. **I un intent que no ha arribat es desa igualment**, i no es torna a provar fins passats deu
-- minuts dins de la mateixa encesa: una placa curta de memòria no ha de demanar dues pàgines cada cop que algú obre la pàgina
-- (docs/30, docs/70, docs/75).
--
-- **I la clau i el lloc s'escriuen a la pàgina** (0.199.4, l'amo: *«Quan l'app falla no deixa accedir a Settings de l'app»*):
-- el botó d'engranatge obre la pàgina de `appid`, `lat` i `lon` i desa **el mateix fitxer que llegeix l'app**, o sigui que una
-- placa sense credencials —o amb una clau que el servei refusa— es pot arreglar des del vidre i no demanant un editor de text.
-- Una app que diu «escriu-ho en un fitxer» i no deixa escriure'l no és una app acabada.
--
-- **I per això sí que té sessió `state`** (0.199.4): dues pàgines i tres caixes de text són una forma que ha de tornar com la
-- persona la va deixar —el text escrit i encara no desat també, perquè la banda del teclat canvia l'alçada de la vista i refà
-- la pàgina— (docs/30 § «La sessió `state`»). Es tanca amb el que tanca qualsevol pàgina d'aquesta casa: la creu de la targeta
-- de la barra i el pessic de gran a petit (docs/30, docs/45).

local function say(t) console.print('weather: ' .. t) end

local CONFIG = fs.data('openweather.txt')
local NOW_JSON = fs.data('now.json')
local FORECAST_JSON = fs.data('forecast.json')
-- **Quan es van baixar, per a les plaques que no saben quina hora és** (0.200.73): the age of the answers is read from the disk's
-- hour and that is the truth *only when the board has an hour*. A board whose clock was never set —no network time, no coin cell, a
-- cell that died— answers zero to `time.now()`, o sigui que `mtime` no es pot comparar amb res i l'app, abans, tornava a baixar
-- **a cada obertura**, que és el que l'amo veia com *«of an age this disk does not keep»* i, darrere, *«no room for download»*: dues
-- baixades per obertura fins que el munt es quedava sense lloc per a la tasca de la descàrrega. Aquest fitxer guarda dues coses en
-- una línia: `mono` (el rellotge que compta des que la placa s'ha encès, `time.mono_ms()`) i `at` (l'hora de debò, o zero si no n'hi
-- havia). Amb això l'edat es pot dir **dins d'una mateixa encesa** encara que la placa no sàpiga quina hora és (docs/30, docs/70).
local KEPT = fs.data('kept.txt')

-- **Cada quant es torna a preguntar el servei** (0.200.46, l'amo: *«canvia a 3h enlloc de 24h»*): the forecast of the service
-- is a piece every three hours and never a new one inside a piece, o sigui que demanar-lo més sovint és demanar el mateix —i
-- un `forecast.json` de fa un dia ja ha perdut vuit de les quaranta peces—. Tres hores és el pas del propi fitxer, i el que
-- mana segueix essent el `mtime` i no un comptador (docs/30, docs/70).
local kFresh = 3 * 60 * 60
local kTimeoutMs = 22000
-- El que s'espera una pàgina que el sistema ha contestat `E_BUSY`: la ràdio és fent una altra cosa i el document diu que
-- això és un «més tard» —sis intents són set segons i mig d'espera, que és la volta de connexió o la finestra dels tres
-- segons (docs/30).
local kBusyTries, kBusyWaitMs = 6, 1500
-- **I quan una descàrrega no ha arribat, no es torna a demanar de seguida** (0.200.73): a board that answered «no room for the download
-- task» answers the same a minute later, i el que l'amo veia era l'app demanant dues pàgines cada cop que l'obria fins que el munt no
-- en podia fer la tasca. Deu minuts és el que es pot provar un altre cop sense que la pàgina sembli trencada, i la marca es desa amb el
-- rellotge que no salta, o sigui que una placa reiniciada torna a provar-ho de seguida, que és el que ha de fer (docs/30, docs/75).
local kRetryAfterFailure = 10 * 60
-- **L'historial de les respostes** (0.200.53, l'amo: *«ha de guardar els arxius anteriors abans de descarregar els nous per fer
-- historial»*): every pair of answers that the service gives is a moment of the sky, i el moment següent no el substitueix sense
-- deixar rastre. Les vuit últimes parelles —un dia sencer de respostes de tres hores— viuen a `history/` del terreny de l'app, amb
-- el dia i l'hora de la resposta al nom, i la que marxa quan el prestatge és ple és la més vella (docs/30, docs/70).
local kHistory = 8
local kHistoryDir = 'history'

local DEG = string.char(176)
-- **Dues tintes i prou** (0.199.6, l'amo: *«NO USIS COLOR GRIS CLAR»*): la jerarquia d'aquesta pàgina la fa **la mida**, com a
-- `meteo` i a `agenda`, i un gris clar en aquest vidre no és un to més fluix sinó una lletra que es llegeix pitjor (docs/30).
local INK, PAPER = 0, 15
-- **El punt volat del joc Latin-1** (0xB7) i no el caràcter UTF-8: el que es dibuixa és un byte (0.200.38).
local kDot = string.char(0xB7)

-- The sizes of the paper project in pixels of line, asked of the face the system draws with: the same page at the same
-- physical size on both boards (docs/45 § 3).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end
  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end
  return scale
end

local kSmall = scale_for(33)
local kBody = scale_for(43)
local kTitle = scale_for(57)
local kBig = scale_for(96)

-- The margin, the gear and the strip are the house's numbers —the same as the Jellyfin—: a finger gets 48 px of gear and
-- 63 px of tab, and the page of the app starts under them (docs/30, docs/45).
local Margin = 12
local GearW, GearH = 56, 48
local TabH = 63
local Gap = 8

-- **No es pregunta si hi ha vidre**: el manifest diu `needs: display` i el sistema no deixa arrencar aquesta pàgina en una placa que
-- no en tingui (1.0.19, l'amo: *«ja que el manifest dona la llista de capacitats, no cal que les apps reguntin si hi ha vidre o no»*).
local wid, hei = 0, 0
do
  local c = ui.caps()
  wid, hei = c.width, c.height
end

-- ---------------------------------------------------------------- la forma que es recorda

-- **El text escrit i encara no desat és forma i no dada** (0.199.4): la banda del teclat canvia l'alçada de la vista i la
-- pàgina es torna a fer, i el que hi ha a les caixes ha de venir de l'app i no del control que se n'ha anat (docs/30).
local kLayout = 'v2'
local kStateBytes = 1024
local state_block = nil

local page = 'main'    -- 'main' (Now), 'days', 'hours' o 'settings'
local focus_ = ''      -- el nom del control on era el cercle
local typed = nil      -- el que s'està escrivint i no s'ha desat
local asked = nil      -- el que ha demanat un ganxo i fa el bucle: 'gear', 'save' o 'tab'
local asked_tab = 0    -- quina pestanya ha demanat el dit, quan `asked` és 'tab'
local again = false    -- la feina sencera s'ha de tornar a fer (les credencials han canviat)
local note = ''        -- l'única línia que la pàgina de Settings té per dir que una cosa no ha anat
local current = { appid = '', lat = '', lon = '' }   -- el que diu el fitxer ara mateix
local painted_ = ''    -- la pàgina que hi ha al vidre: canviar-la vol una passada neta
local gear_from_ = ''  -- la pàgina on era la persona quan va prémer l'engranatge

-- Una caixa diu el que s'està escrivint si n'hi ha, i el que diu el fitxer si no. I el que s'escriu es desa a l'app a cada
-- tecla, perquè la pàgina es tornarà a fer (la banda, un gir) i el control nou no en sap res del vell.
local function value_of(name)
  if typed ~= nil and typed[name] ~= nil then return typed[name] end
  return current[name] or ''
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

local function save_state()
  local block = the_state()
  if block == nil then return end
  block:clear()
  -- **El que hi ha a les caixes** i no el que s'ha escrit aquesta estona: una caixa que no s'ha tocat val el que diu el
  -- fitxer, i desar-la buida faria que la pàgina tornés amb un número esborrat que ningú no ha esborrat.
  block:write(0, string.format('layout=%s\npage=%s\nfocus=%s\nappid=%s\nlat=%s\nlon=%s\n', kLayout, page, focus_,
                               value_of('appid'), value_of('lat'), value_of('lon')))
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, block:size()) or ''
  local at = {}
  for line in text:gmatch('[^\r\n]+') do
    local k, v = line:match('^([%w_]+)=(.*)$')
    if k ~= nil then at[k] = v end
  end
  -- Una forma d'una altra versió es llença i la pàgina es fa com si fos el primer cop.
  if at.layout ~= kLayout then return end
  if at.page == 'days' or at.page == 'hours' or at.page == 'settings' then page = at.page end
  if at.focus ~= nil then focus_ = at.focus end
  if at.appid ~= nil or at.lat ~= nil or at.lon ~= nil then
    typed = { appid = at.appid or '', lat = at.lat or '', lon = at.lon or '' }
  end
end

-- ---------------------------------------------------------------- el que s'escriu a la pàgina de Settings

-- El que diu cada caixa i el que val ara: els tres números que l'app demana a la persona.
local kFields = {
  { name = 'appid', says = 'API key (appid) from OpenWeatherMap' },
  { name = 'lat', says = 'Latitude, for example 41.4120' },
  { name = 'lon', says = 'Longitude, for example 2.1483' },
}

local gear, strip, save_button = nil, nil, nil
local lists = {}          -- el que la pàgina del vidre té de llistes (una)
local boxes, captions = {}, {}

local Titles = { 'Now', 'Days', 'Hours' }
local TabOf = { main = 1, days = 2, hours = 3 }
local Pages = { 'main', 'days', 'hours' }

local function let_go()
  if gear ~= nil then gear:release() gear = nil end
  if strip ~= nil then strip:release() strip = nil end
  if save_button ~= nil then save_button:release() save_button = nil end
  for _, one in ipairs(lists) do one:release() end
  for _, one in ipairs(boxes) do if one.box ~= nil then one.box:release() end end
  for _, one in ipairs(captions) do one:release() end
  lists, boxes, captions = {}, {}, {}
end

local function build_gear()
  gear = ui.button(GearW, GearH)
  if gear == nil then return end
  gear.icon = 'settings'
  gear.on_click = function()
    focus_ = 'gear'
    asked = 'gear'
    save_state()
  end
  gear:place(wid - Margin - GearW, Margin)
end

-- **La tira de pestanyes és la del sistema** (0.199.7): tres pàgines —el que fa ara, els dies i les hores— i el dit i el dial
-- les giren com a qualsevol altra app d'aquesta casa (docs/30, docs/45).
local function build_strip()
  strip = ui.tabs(wid - 2 * Margin, TabH)
  if strip == nil then return end
  strip.items = Titles
  strip.index = TabOf[page] or TabOf[painted_] or 1
  strip.on_change = function(self, index)
    focus_ = 'strip'
    asked, asked_tab = 'tab', index
    save_state()
  end
  strip:place(Margin, Margin + GearH + Gap)
end

local function page_top() return Margin + GearH + Gap + TabH + Gap end

-- Una llista de la casa, amb les mides de la pàgina: el peu del paginador ve amb el control. **La lletra de les files és la
-- petita i no la del cos** (0.199.7): una fila té tres llocs d'una línia i el que no hi cap el control ho talla, o sigui que
-- com més petita és la lletra més dades hi entren (docs/30 § `ui.list`).
local function a_list(y, items, lines, separate)
  if y >= hei - Margin then return nil end
  local list = ui.list(wid - 2 * Margin, hei - Margin - y)
  if list == nil then return nil end
  list.items = items
  list.scale = kSmall
  if lines == 2 then
    list.row_height = 2 * ui.line_height(kSmall) + 10
  else
    list.row_height = ui.line_height(kSmall) + 8
  end
  list.separator = (separate == true)
  -- **El detall d'una fila, en tinta i no en gris** (0.200.38, i és la regla de la 0.199.6 que aquesta pàgina havia perdut): the
  -- list draws its `detail` —the number on the right— in `dim`, que neix en el vuit, i el vuit en aquest vidre no és un to més
  -- fluix sinó una lletra que es llegeix pitjor (l'amo: *«NO USIS COLOR GRIS CLAR»*). La jerarquia la fa la mida (docs/30).
  list.dim = INK
  list:place(Margin, y)
  lists[#lists + 1] = list
  return list
end

-- L'habitació d'una línia de fila: el títol i el subtítol comparteixen el que deixa el detall, i el sistema talla tots dos al
-- mateix lloc. El que es mesura aquí és el que hi cap de debò (docs/30 § `ui.list`).
local function row_room(detail, scale)
  local used = 0
  if detail ~= nil and detail ~= '' then used = ui.text_width(detail, scale) + 12 end
  local room = wid - 2 * Margin - 16 - used
  if room < 0 then room = 0 end
  return room
end

-- ---------------------------------------------------------------- la pàgina

local place, notice, problem = '', '', nil

-- **El JSON es llegeix sense arbre**: the two answers are small and the page wants six numbers and a list of days, and a
-- parser of the whole document would be memory nobody needs (docs/30, docs/75).
local function num(t, k)
  local v = t and t:match('"' .. k .. '"%s*:%s*(-?%d+%.?%d*)')
  return v and tonumber(v) or nil
end

local function word(t, k)
  return t and t:match('"' .. k .. '"%s*:%s*"(.-)"') or nil
end

local function box(t, k)
  -- **Una clau que és un array també es troba** (0.199.4): `"weather":[{"description":…}]` és el que el servei dona, i amb
  -- la clau demanada només com a objecte la descripció del cel no s'escrivia mai.
  local at = t and t:find('"' .. k .. '"%s*:%s*%[?%s*{')
  if at == nil then return nil end
  local from = t:find('{', at)
  local _, stop = t:find('^%b{}', from)
  return stop and t:sub(from, stop) or nil
end

local function degree(v)
  if v == nil then return '--' end
  return string.format('%d%s', math.floor(v + 0.5), DEG)
end

local Months = { 'Jan', 'Feb', 'Mar', 'Apr', 'May', 'Jun', 'Jul', 'Aug', 'Sep', 'Oct', 'Nov', 'Dec' }
local Weekdays = { 'Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat', 'Sun' }
local Where = { 'N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW' }

-- **El primer dia de la setmana és del sistema** (`time.week`): el nom d'un dia no pot dir una cosa i el calendari una altra.
local function weekday_word(wday)
  local first = 1
  if time.week ~= nil then
    local got = time.week()
    if got == 7 then first = 7 end
  end
  return Weekdays[((wday or 1) - first) % 7 + 1] or '?'
end

local function clock_of(epoch)
  if epoch == nil then return '--:--' end
  local d = time.date(epoch)
  return string.format('%02d:%02d', d.hour or 0, d.min or 0)
end

local function day_word(epoch)
  local d = time.date(epoch or 0)
  return string.format('%s %d %s', weekday_word(d.wday), d.day or 0, Months[d.month or 1] or '')
end

local function from_where(deg)
  if deg == nil then return nil end
  return Where[math.floor(((deg % 360) / 45) + 0.5) % 8 + 1]
end

--[[
**UNA PEÇA DE TRES HORES, AMB TOT EL QUE EL SERVEI EN DONA** (0.199.7, l'amo: *«forecast.json te varis dies d'informació, no em
crec que només es diguin els dies i la temperatura. Usa tota la informació»*). Es llegeix una vegada i el que la pàgina no ensenya
no és perquè no hi sigui (docs/30).
]]
local function a_piece(part)
  local mainp = box(part, 'main')
  local windp = box(part, 'wind')
  local cloudsp = box(part, 'clouds')
  local skyp = box(part, 'weather') or ''
  local rainp = box(part, 'rain') or ''
  local snowp = box(part, 'snow') or ''
  local sysp = box(part, 'sys') or ''
  return {
    when = num(part, 'dt'),
    temp = num(mainp, 'temp'), feels = num(mainp, 'feels_like'),
    min = num(mainp, 'temp_min'), max = num(mainp, 'temp_max'),
    humidity = num(mainp, 'humidity'), pressure = num(mainp, 'pressure'),
    sea = num(mainp, 'sea_level'), grnd = num(mainp, 'grnd_level'),
    says = word(skyp, 'description'), sky = word(skyp, 'main'), icon = word(skyp, 'icon'),
    wind = num(windp, 'speed'), deg = num(windp, 'deg'), gust = num(windp, 'gust'),
    clouds = num(cloudsp, 'all'), pop = num(part, 'pop'),
    rain = num(rainp, '3h') or num(rainp, '1h'),
    snow = num(snowp, '3h') or num(snowp, '1h'),
    vis = num(part, 'visibility'), pod = word(sysp, 'pod'),
  }
end

-- Les quaranta peces de tres hores del fitxer, de la primera a l'última.
local function pieces()
  local body = fs.read(FORECAST_JSON) or ''
  local out = {}
  local at = body:find('"list"%s*:%s*%[')
  if at == nil then return out end
  local i = body:find('{', at)
  while i ~= nil do
    local _, stop = body:find('^%b{}', i)
    if stop == nil then break end
    out[#out + 1] = a_piece(body:sub(i, stop))
    i = body:find('{', stop + 1)
  end
  return out
end

--[[
**Els dies surten de les seves peces** (0.199.7): el servei dona trenta-dues hores i mai un resum per dia, i el resum és el que
una persona llegeix. La mínima és la de les peces, la màxima també, la pluja s'hi suma i el cel és el que més s'ha dit —una
mitjana de paraules no vol dir res—, o sigui que cap número de la pàgina és inventat (docs/30).
]]
local function days_of(ps)
  local out, by_day = {}, {}
  for _, p in ipairs(ps) do
    if p.when ~= nil then
      local d = time.date(p.when)
      local key = string.format('%d-%02d-%02d', d.year or 0, d.month or 0, d.day or 0)
      local one = by_day[key]
      if one == nil then
        one = { when = p.when, n = 0, humidity = 0, pressure = 0, clouds = 0, rain = 0, snow = 0,
                feels = 0, n_feels = 0, says = '', said = {}, wind = 0, gust = 0, deg = nil, pop = 0, vis = nil }
        by_day[key] = one
        out[#out + 1] = one
      end
      one.n = one.n + 1
      if p.min ~= nil and (one.min == nil or p.min < one.min) then one.min = p.min end
      if p.max ~= nil and (one.max == nil or p.max > one.max) then one.max = p.max end
      if p.humidity ~= nil then one.humidity = one.humidity + p.humidity end
      if p.feels ~= nil then one.feels = one.feels + p.feels one.n_feels = one.n_feels + 1 end
      if p.pressure ~= nil then one.pressure = one.pressure + p.pressure end
      if p.clouds ~= nil then one.clouds = one.clouds + p.clouds end
      if p.rain ~= nil then one.rain = one.rain + p.rain end
      if p.snow ~= nil then one.snow = one.snow + p.snow end
      if p.pop ~= nil and p.pop > one.pop then one.pop = p.pop end
      if p.wind ~= nil and p.wind > one.wind then one.wind = p.wind one.deg = p.deg end
      if p.gust ~= nil and p.gust > one.gust then one.gust = p.gust end
      if p.vis ~= nil and (one.vis == nil or p.vis < one.vis) then one.vis = p.vis end
      if p.says ~= nil and p.says ~= '' then
        one.said[p.says] = (one.said[p.says] or 0) + 1
        if one.said[p.says] > (one.said[one.says] or 0) then one.says = p.says one.icon = p.icon end
      end
    end
  end
  for _, one in ipairs(out) do
    if one.n > 0 then
      one.humidity = one.humidity / one.n
      one.pressure = one.pressure / one.n
      one.clouds = one.clouds / one.n
    end
    if (one.n_feels or 0) > 0 then one.feels = one.feels / one.n_feels else one.feels = nil end
    one.n_feels = nil
    one.said = nil
  end
  return out
end

-- **El dibuix és el fitxer que el nom de la icona diu** (0.199.9): la resposta porta `icon` —`01d`, `10n`…— i els divuit
-- fitxers amb aquests noms viuen a `res/` de l'app, que és el que `ui.image` i `cv:image` poden llegir (docs/30, docs/70). O
-- sigui que per pintar el cel no cal cap taula: la taula dels codis és per dir-lo amb paraules quan el servei no ho diu.
local kSkins = '/apps/weather/res/'

local function skin_of(icon)
  if icon == nil or icon == '' then return nil end
  return kSkins .. icon .. '.png'
end

-- **El que no hi cap no s'escriu a mitges** (docs/30): the parts are added while they fit, and the line stops at a word and
-- not in the middle of a number.
local function joined(parts, scale, room)
  local out = ''
  for _, one in ipairs(parts) do
    if one ~= nil and one ~= '' then
      -- **El punt volat és un byte i no dos** (0.200.38): el fitxer és UTF-8 i el vidre dibuixa el joc Latin-1 byte a byte,
      -- o sigui que un `·` escrit aquí sortia com dues lletres —`Â·`, un accent i un punt— a la fila de la pressió.
      local next_one = (out == '') and one or (out .. '  ' .. kDot .. '  ' .. one)
      if ui.text_width(next_one, scale) > room then return out end
      out = next_one
    end
  end
  return out
end

-- A word that does not fit is carried to the next line and not cut in half (the house rule of a page that says things,
-- docs/30): the same shape every app of this system uses.
local function wrap_at(text, scale, room)
  local lines, line = {}, ''
  for word in tostring(text):gmatch('%S+') do
    local next_line = (line == '') and word or (line .. ' ' .. word)
    if line ~= '' and ui.text_width(next_line, scale) > room then
      lines[#lines + 1] = line
      line = word
    else
      line = next_line
    end
  end
  if line ~= '' then lines[#lines + 1] = line end
  return lines
end

--[[
LA PÀGINA DEL QUE FA ARA (0.199.7): el lloc i de quan és a dalt, el grau gran, i **totes les dades de `now.json` en una llista**
del sistema —el que el servei no ha enviat no s'inventa i la seva fila no surt— (l'amo: *«now.json no te gaire chicha... pero
forecast.json te varis dies d'informació»*, i la llista és el que fa que el que hi ha s'hi vegi).
]]
--[[
**EL SOL QUE SURT I EL QUE ES PON, EN DIBUIX I AL COSTAT DEL GRAU** (0.3.0, l'amo: *«A l'app Weather posa la informació de "sun rise" i el
"sun set" d'una manera més gràfica: al costat on posa la localització en text gran junt a la icona del temps i la temperatura… a la dreta
hi ha espai per l'icona de sunrise i sunset. Posa l'hora de sunrise sobre l'icona de sunrise i l'hora de sunset sota de l'icona de
sunset. Serà més entenedor.»*). Abans era una fila de la llista —`Sun 07:14 / 17:52`— que s'havia de llegir per saber què deia.

**El dibuix és el que ell va demanar** (0.3.0, segona volta: *«les dues icones costat a costat. El sol es ridícul, hauries de mostrar un
sol tallat per el terra i una fletxa amunt i l'altre el mateix dibuix amb una fletxa avall»*): un **disc travessat per la ratlla del
terra** i, al seu costat, **la fletxa que diu quina de les dues coses és** —amunt el que surt, avall el que es pon—, amb les **dues
icones una al costat de l'altra**. L'hora del que surt va **a sobre de la seva icona** i la del que es pon **a sota de la seva**, o
sigui que el que es llegeix és el camí del sol: puja per l'esquerra, baixa per la dreta (docs/30, docs/45).
]]
--[[
**Una ratlla amb les puntes rodones** (1.9.5, l'amo: *«les vores de l'horitzó arrodonides»*): el vidre no té traços amb caps, o
sigui que el que fa rodona una punta és **treure-li les cantonades** —les files de dalt i de baix entren dos píxels i les del mig
no—. A quatre píxels de gruix es veu un bastó i no una caixa, que és el que fa que l'horitzó sembli dibuixat i no un rectangle
(docs/30).
]]
local function a_rounded_bar(x, y, w, thick)
  for row = 0, thick - 1 do
    local inset = (row == 0 or row == thick - 1) and 2 or 0
    ui.rect(x + inset, y + row, w - 2 * inset, 1, INK, 'du')
  end
end

--[[
**Una fletxa de debò** (1.9.5, l'amo: *«i la fletxa fes-la bé. mes gruixuda»*): un pal de quatre píxels i un **cap triangular ple**,
que és el que es llegeix a aquesta mida. Abans eren tres línies primes —un pal i dues ales— i el que es veia era una agulla; ara el
cap creix fila a fila des de la punta fins a l'amplada de la seva columna, amb el pal al mig (docs/30).
]]
local function an_arrow(ax, top, bottom, half, thick, rising)
  local stem = thick
  local stem_from = rising and (top + half) or top
  local stem_to = rising and bottom or (bottom - half)
  if stem_to > stem_from then
    ui.rect(ax - math.floor(stem / 2), stem_from, stem, stem_to - stem_from + 1, INK, 'du')
  end
  for i = 0, half do
    local w = 2 * i + stem
    local row = rising and (top + i) or (bottom - i)
    ui.rect(ax - math.floor(w / 2), row, w, 1, INK, 'du')
  end
end

local function paint_sun(x, y, side, rising)
  -- **El sol, tallat per l'horitzó** (1.9.4): es pinta el glif `sun` de Font Awesome sencer, **se'n borra tot el que queda sota la
  -- ratlla** i la ratlla —de quatre píxels i amb les puntes rodones— passa pel damunt. El que es veu és mig sol, que és el dibuix
  -- de la sortida i de la posta que fa tothom, i no un sol amb una línia a sobre (docs/45).
  local arrow_w = math.max(13, math.floor(side / 4))
  local sun_side = side - arrow_w - 2
  local ground = y + math.floor(sun_side * 13 / 20)
  local thick = 4
  if ui.image(x, y, skin_of('01d'), sun_side, sun_side, nil, true) then
    local below = (y + sun_side) - (ground + thick)
    if below > 0 then ui.rect(x - 3, ground + thick, sun_side + 7, below, PAPER, 'du') end
  end
  a_rounded_bar(x - 3, ground, sun_side + 7, thick)
  -- I la fletxa, grassa com l'horitzó i al seu carril de la dreta: amunt el que surt, avall el que es pon. Viu **al cel**, o sigui
  -- que comença a dalt i s'acaba damunt de la ratlla.
  local ax = x + sun_side + 2 + math.floor(arrow_w / 2)
  local half = math.max(3, math.floor(arrow_w / 2) - 1)
  an_arrow(ax, y + 1, ground - 2, half, 4, rising)
end

-- **Les dues icones costat a costat, i cada hora al costat de la seva** (0.3.0): la del que surt a sobre i la del que es pon a sota, que
-- és el que fa que el bloc es llegeixi com un dia i no com dues dades. El que no ha vingut no es dibuixa —el servei no envia el sol d'un
-- lloc on no n'hi ha— i el bloc queda amb el que hi hagi (docs/30).
local function paint_the_sun(x, y, side, gap, rise_text, set_text)
  local small = ui.line_height(kSmall)
  -- **Una icona o dues, i cada hora centrada damunt de la seva**: amb les dues hores hi ha dues columnes i amb una de sola el bloc es
  -- queda amb una icona al mig (docs/30).
  local both = (rise_text ~= '' and set_text ~= '')
  local rise_x = x
  local set_x = both and (x + side + gap) or x
  local at = y
  if rise_text ~= '' then
    ui.text(rise_x + math.floor((side - ui.text_width(rise_text, kSmall)) / 2), at, rise_text, kSmall, INK)
    at = at + small + 2
  end
  if rise_text ~= '' then paint_sun(rise_x, at, side, true) end
  if set_text ~= '' then paint_sun(set_x, at, side, false) end
  at = at + side + 2
  if set_text ~= '' then
    ui.text(set_x + math.floor((side - ui.text_width(set_text, kSmall)) / 2), at, set_text, kSmall, INK)
    at = at + small
  end
  return at - y
end

local function paint_now()
  local y = page_top()
  local room = wid - 2 * Margin - GearW - 12

  local function say_lines(text, scale, gap)
    for _, line in ipairs(wrap_at(text, scale, room)) do
      if y + ui.line_height(scale) > hei - Margin then return false end
      ui.text(Margin, y, line, scale, INK)
      y = y + ui.line_height(scale) + gap
    end
    return true
  end

  -- **El títol és el lloc**, i **sota, més petit, de quan és el que es llegeix**: una dada vella dita com a vella serveix
  -- (docs/30, docs/70). Sense fitxer encara no hi ha cap lloc i el que mana és el motiu.
  --
  -- **I l'avís de quan és la dada baixa sota la temperatura, no sota el títol** (0.200.46, l'amo: *«a Now "Data form X h ago" podría
  -- estar sota de la temperatura i icona i sobre del Feels like»*): el títol és el lloc i el número gran és la dada de qui parla, o
  -- sigui que l'edat és del número i va a sota seu —entre la icona i la primera fila— i no entremig del títol i el grau, on el que
  -- quedava era una pàgina amb tres coses encaixades a la mateixa banda.
  if place ~= '' then say_lines(place, kTitle, 4) end
  if place == '' and notice ~= '' then
    say_lines(notice, kBody, 6)
    notice = ''
  end

  local now = fs.read(NOW_JSON) or ''
  local main = box(now, 'main')
  local skyp = box(now, 'weather') or ''
  local windp = box(now, 'wind') or ''
  local cloudsp = box(now, 'clouds') or ''
  local sysp = box(now, 'sys') or ''
  local rainp = box(now, 'rain') or ''
  local snowp = box(now, 'snow') or ''
  local coordp = box(now, 'coord') or ''
  local temp = num(main, 'temp')

  if temp ~= nil then
    local big = degree(temp)
    -- **El bloc del sol, a la dreta del grau** (0.3.0): el que ocupa és una columna de dues hores i dos dibuixos, i va **a la dreta
    -- de la temperatura i abans de l'engranatge**, que és l'única cosa que la capçalera tenia buida. El que la frase del cel pot
    -- fer servir és el que queda entre el grau i aquest bloc, o sigui que es calcula aquí i no allà (docs/30).
    local rise_at = num(sysp, 'sunrise')
    local set_at = num(sysp, 'sunset')
    local sun_side = math.max(34, ui.line_height(kBody) + 16)
    local rise_text = (rise_at ~= nil) and clock_of(rise_at) or ''
    local set_text = (set_at ~= nil) and clock_of(set_at) or ''
    local sun_gap = 24
    local sun_w, sun_h = 0, 0
    if rise_text ~= '' or set_text ~= '' then
      local both = (rise_text ~= '' and set_text ~= '')
      sun_w = both and (2 * sun_side + sun_gap) or sun_side
      sun_w = math.max(sun_w, ui.text_width(rise_text, kSmall), ui.text_width(set_text, kSmall))
      sun_h = 2 * ui.line_height(kSmall) + sun_side + 4
    end
    local sun_x = wid - Margin - GearW - 12 - sun_w
    -- **El cel és tinta sobre el paper, com la lletra** (1.0.12, l'amo: *«Les imatges de weather al costat esquerre de la
    -- temperatura surten invertits de color? pots fer les icones tu? usa fonawesome per la base d'icones»*). Les divuit del
    -- servei van arribar blanc-i-grisos, que sobre aquest paper no es veien, i la volta que es va donar (0.200.37) va ser
    -- pintar-los damunt d'una **placa de tinta**: el dibuix hi era, però al revés del que fa tota la pàgina. Ara el fitxer és
    -- **alfa**: tinta on el glif hi és i forat on no, o sigui que el paper de la pàgina passa pel núvol i no cal cap placa.
    -- Els fa `tools/make_weather_icons.py` amb els glifs de Font Awesome 5.15.4, que és el que fa la resta d'icones de la casa
    -- (docs/40, docs/45).
    local left = Margin
    local skin = skin_of(word(skyp, 'icon'))
    local side = ui.line_height(kBig) + 6
    if skin ~= nil then
      -- **Sense placa i sense marc**: el que hi ha és el dibuix, i la caixa que deixa és la mateixa que ocupava la placa perquè
      -- el grau gran no es mogui de lloc entre una resposta i la següent (docs/30).
      if ui.image(Margin, y + 4, skin, side - 10, side - 10, nil, true) then left = Margin + side + 6 end
    end

    ui.text(left, y, big, kBig, INK)
    local says = word(skyp, 'description') or ''
    local under_says = nil
    if says ~= '' then
      -- **La paraula sencera o cap** (0.200.38): el que el servei diu del cel es dibuixava al costat del grau gran amb el que hi
      -- cabés a la primera línia, i `broken clouds` hi arribava com un `broken` sol. Ara, si no hi cap sencer, la frase va sota
      -- el número, on té tota l'amplada (docs/30).
      local room_says = sun_x - 12 - (left + ui.text_width(big, kBig) + 20)
      local lines_says = wrap_at(says, kBody, room_says)
      local whole = (#lines_says == 1)
      if whole then
        ui.text(left + ui.text_width(big, kBig) + 20, y + ui.line_height(kBig) - ui.line_height(kBody), lines_says[1], kBody, INK)
      end
      if not whole then under_says = wrap_at(says, kSmall, wid - 2 * Margin) end
    end
    -- **I el sol es pinta aquí, amb l'alçada de la fila ja decidida**: el bloc pot ser una mica més alt que el grau gran, i el que
    -- ve darrere no s'hi ha de posar a sobre (docs/30).
    if sun_w > 0 then
      paint_the_sun(sun_x, y, sun_side, sun_gap, rise_text, set_text)
    end
    y = y + math.max(ui.line_height(kBig), sun_h) + 4
    -- **I el cel que no hi cap al costat va SOTA el número i la icona** (0.200.46): abans les seves línies es pintaven amb el
    -- mateix `y` que el grau gran —el `broken clouds` queia damunt del número i de la icona— i, a més, el `y` tornava a avançar
    -- per la línia gran, o sigui que quedava una banda buida abans de la primera dada (l'amo: *«l'app Weather te molts textos
    -- solapats»*). Una cosa i no dues: el número, i el que no hi cap, just a sota.
    if under_says ~= nil then
      for _, line in ipairs(under_says) do
        if y + ui.line_height(kSmall) > hei - Margin then break end
        ui.text(Margin, y, line, kSmall, INK)
        y = y + ui.line_height(kSmall) + 2
      end
    end
  end

  -- **I de quan és, sota el número** (0.200.46): la frase que fa que una dada vella serveixi sense mentir.
  if notice ~= '' then
    y = y + 6
    say_lines(notice, kSmall, 4)
  end
  if problem ~= nil and #problem > 0 then
    if say_lines(problem, kSmall, 2) then y = y + 2 end
  end

  --[[
  **Cada número que el servei ha enviat, amb el seu nom** (0.199.7): una fila de la llista té tres llocs —el nom, el número i
  una línia de sota per al que no hi cap— i el que el servei no ha enviat no s'inventa: la seva fila no surt (docs/30).
  ]]
  local facts = {}
  local room_line = wid - 2 * Margin - 24
  local function fact(name, detail, extra)
    if (detail ~= nil and detail ~= '') or (extra ~= nil and extra ~= '') then
      facts[#facts + 1] = { title = name, detail = detail or '', subtitle = extra }
    end
  end

  if num(main, 'feels_like') ~= nil then fact('Feels like', degree(num(main, 'feels_like'))) end
  if num(main, 'temp_min') ~= nil then
    fact('Low and high', degree(num(main, 'temp_min')) .. ' / ' .. degree(num(main, 'temp_max')))
  end
  fact('Sky', word(skyp, 'main'), word(skyp, 'description'))
  if num(main, 'humidity') ~= nil then fact('Humidity', string.format('%d%%', math.floor(num(main, 'humidity') + 0.5))) end
  if num(main, 'pressure') ~= nil then
    local extra = nil
    if num(main, 'sea_level') ~= nil or num(main, 'grnd_level') ~= nil then
      local parts = {}
      if num(main, 'sea_level') ~= nil then parts[#parts + 1] = string.format('sea %d', math.floor(num(main, 'sea_level') + 0.5)) end
      if num(main, 'grnd_level') ~= nil then parts[#parts + 1] = string.format('ground %d', math.floor(num(main, 'grnd_level') + 0.5)) end
      extra = joined(parts, kSmall, room_line)
    end
    fact('Pressure', string.format('%d hPa', math.floor(num(main, 'pressure') + 0.5)), extra)
  end
  if num(windp, 'speed') ~= nil then
    local said = string.format('%.1f m/s', num(windp, 'speed'))
    if from_where(num(windp, 'deg')) ~= nil then said = said .. ' ' .. from_where(num(windp, 'deg')) end
    fact('Wind', said, (num(windp, 'gust') ~= nil) and string.format('gusts %.1f m/s', num(windp, 'gust')) or nil)
  end
  if num(cloudsp, 'all') ~= nil then fact('Clouds', string.format('%d%%', math.floor(num(cloudsp, 'all') + 0.5))) end
  if num(now, 'visibility') ~= nil then fact('Visibility', string.format('%.1f km', num(now, 'visibility') / 1000)) end
  if num(rainp, '1h') ~= nil then fact('Rain, an hour', string.format('%.1f mm', num(rainp, '1h'))) end
  if num(rainp, '3h') ~= nil then fact('Rain, 3 hours', string.format('%.1f mm', num(rainp, '3h'))) end
  if num(snowp, '1h') ~= nil then fact('Snow, an hour', string.format('%.1f mm', num(snowp, '1h'))) end
  if num(snowp, '3h') ~= nil then fact('Snow, 3 hours', string.format('%.1f mm', num(snowp, '3h'))) end
  -- **El sol ja no és una fila** (0.3.0): el que era `Sun 07:14 / 17:52` es llegeix ara al dibuix de la capçalera, al costat de la
  -- temperatura, i una dada dues vegades a la mateixa pàgina és una pàgina que en té una de més (docs/30).
  if num(coordp, 'lat') ~= nil then
    fact('Coordinates', nil, string.format('%.4f, %.4f', num(coordp, 'lat'), num(coordp, 'lon')))
  end
  if word(now, 'name') ~= nil then
    local said = word(now, 'name')
    if word(sysp, 'country') ~= nil then said = said .. ', ' .. word(sysp, 'country') end
    fact('Where', said)
  end
  if num(now, 'dt') ~= nil then fact('The answer', clock_of(num(now, 'dt')), day_word(num(now, 'dt'))) end

  if #facts == 0 then
    ui.text(Margin, y, 'the file has nothing to say', kBody, INK)
    return
  end

  local list = a_list(y, facts, 2, true)
  if list ~= nil then list.on_focus = function(self, on) if on then focus_ = 'facts' end end end
end

--[[
**UNA GRÀFICA ÉS EL QUE AQUESTA PÀGINA SAP DIBUIXAR** (0.200.37, l'amo: *«Mostra "Days" amb gráfiques, no com una llista»* i
*«La pestanya "Hours" es horrible, un simple log, mostra-ho gràficament»*). Una gràfica és el títol, el número més alt i el més
baix de l'escala a l'esquerra, la ratlla del terra, i cada sèrie com **una línia amb els seus punts i els seus números**.

**Res de graella i res de gris clar** (0.199.6, l'amo: *«NO USIS COLOR GRIS CLAR»*): el que fa llegir una gràfica en aquest
vidre és la forma de la línia i el número de sobre, i un fons ratllat de setze tons és una pàgina que es llegeix pitjor i que
gasta una passada neta per res (docs/30, docs/50). Dues tintes: la tinta del que es llegeix i el paper.

**La sèrie no inventa cap punt**: el que el servei no ha enviat no es dibuixa i la línia salta la forquilla, perquè un número
inventat en una gràfica és pitjor que un forat (docs/30).
]]
local function a_segment(xa, ya, xb, yb, level)
  if xa > xb then xa, xb, ya, yb = xb, xa, yb, ya end
  local span = xb - xa
  if span <= 0 then
    ui.rect(xa, math.min(ya, yb), 1, math.abs(yb - ya) + 1, level)
    return
  end
  -- **Una columna cada vegada** (docs/30): el vidre no té línies, i una recta que baixa tres píxels en deu columnes és deu
  -- rectangles curts i no una pila de píxels solts.
  local last = ya
  for x = xa, xb do
    local t = (x - xa) / span
    local y = math.floor(ya + (yb - ya) * t + 0.5)
    ui.rect(x, math.min(last, y), 1, math.abs(y - last) + 1, level)
    last = y
  end
end

--[[
**Una gràfica dins una caixa** (0.200.37). El que rep:

  - `top` i `h`: on comença i quant fa, en píxels de la vista;
  - `title`: la línia de dalt, que diu de què és;
  - `series`: una llista de `{ values = {…}, where = 'above' | 'below', every = 1, format = '%d' }`;
  - `under`: una llista de noms per a l'eix horitzontal, un per punt (el que sigui `nil` no s'escriu);
  - `bands`: els trossos de l'eix que són un dia —una ratlla vertical i el seu nom a dalt a l'esquerra— o `nil`.

El que torna és l'alçada que ha fet servir, perquè tres gràfiques s'apilen sense comptar-ho dues vegades.
]]
-- **Un `%d` vol un enter** (0.200.37): the service sends `14.6`, and a format that asks for an integer raises and ends the app —
-- which is what happened the first time this page was drawn. El que es dibuixa és rodó, i el número que s'escriu és el mateix
-- que el que s'ha escalat (docs/30).
local function label_of(fmt, v)
  if fmt:find('%d', 1, true) ~= nil then v = math.floor(v + 0.5) end
  return string.format(fmt, v)
end

local function a_graph(opt)
  local series = opt.series or {}
  local n = 0
  for _, one in ipairs(series) do
    local count = #one.values
    if count > n then n = count end
  end
  local line_h = ui.line_height(kSmall)
  if n == 0 or (opt.h or 0) < 4 * line_h then return 0 end

  local lo, hi = nil, nil
  for _, one in ipairs(series) do
    for _, v in ipairs(one.values) do
      if v ~= nil then
        if lo == nil or v < lo then lo = v end
        if hi == nil or v > hi then hi = v end
      end
    end
  end
  if lo == nil then return 0 end
  -- **Una escala d'un sol valor no és una escala** (docs/30): un dia amb la mateixa humitat a totes les peces s'ha de poder
  -- dibuixar, i sense un parell de números de marge la línia cauria fora de la caixa.
  if hi - lo < 0.51 then hi, lo = hi + 1, lo - 1 end

  local top, box_h = opt.top, opt.h
  local said_hi = label_of(opt.format or '%.0f', hi)
  local said_lo = label_of(opt.format or '%.0f', lo)
  -- **L'escala i el primer número no es toquen** (0.200.46): el número d'un punt que cau a la vora s'enganxa a `x0`, i amb vuit
  -- píxels de marge el `57%` de l'escala i el `57%` del primer punt quedaven un al costat de l'altre com una sola paraula
  -- (l'amo: *«molts textos solapats»*).
  local gutter = math.max(ui.text_width(said_hi, kSmall), ui.text_width(said_lo, kSmall)) + 14
  local x0 = Margin + gutter
  local x1 = wid - Margin - 6
  -- **L'aire de cada cosa es compta abans de dibuixar-la** (docs/30): una línia a sobre del títol per al número del punt més
  -- alt, una a sota del terra per als números de la sèrie de baix —la mínima— i una altra per als noms de l'eix. Sense el
  -- compte, el número del primer dia queia damunt del número de l'escala i el de l'últim dia damunt del nom de l'eix.
  local reserve_below = 0
  for _, one in ipairs(series) do
    if one.where == 'below' then reserve_below = line_h + 4 end
  end
  -- **Els noms de l'eix són files DINS de la caixa de la gràfica** (0.200.46): abans se'n comptava una (`line_h + 6`) i es
  -- pintaven una línia sencera més avall de la vora (`y1 + line_h + 8`), o sigui que sortien per sota de la caixa i queien
  -- damunt del títol de la gràfica de sota —el `THU SAT MON` de la humitat i el `Pressure, hPa` al mateix rengle, i els noms
  -- de l'última gràfica tallats per la vora del vidre— (l'amo: *«l'app Weather te molts textos solapats»*). El que es compta i
  -- el que es pinta és ara el mateix número, i el número de la sèrie de baix té la seva banda comptada (`reserve_below`), que
  -- és el que fa que el `9°` del mínim no caigui damunt del `THU`.
  local rows_under = (opt.under2 ~= nil) and 2 or 1
  local names_below = rows_under * (line_h + 3) + 8
  local y_title = top
  local y0 = top + line_h + 6 + line_h + 4
  local y1 = top + box_h - reserve_below - names_below
  local y_names = y1 + reserve_below + 4
  if y1 - y0 < 12 then return 0 end

  -- **Quants números i quants noms hi caben, comptat i no escrit a mà** (0.200.38): the names under the axis and the numbers of
  -- the points were drawn for every point with a step the caller chose (`every = 8`, `every = 2`), i en una gràfica de vuit
  -- punts les tres primeres paraules del calendari es dibuixaven una damunt de l'altra —`THUFRISA`— i dos números de dues
  -- xifres quedaven tocant-se (`57%57%`). El pas es mesura amb la lletra de debò i el que mana el que és més ample (docs/30, docs/90).
  local usable = x1 - x0
  if usable < 1 then usable = 1 end
  local function a_step_of(widest, pad)
    if widest <= 0 or n <= 1 then return 1 end
    local step = math.ceil((n * (widest + pad)) / usable)
    return (step < 1) and 1 or step
  end
  local function widest_of(list)
    local widest = 0
    for i = 1, n do
      local one = list[i]
      if one ~= nil and one ~= '' then
        local w = ui.text_width(one, kSmall)
        if w > widest then widest = w end
      end
    end
    return widest
  end

  local function at_x(i)
    if n <= 1 then return (x0 + x1) // 2 end
    return x0 + math.floor((x1 - x0) * (i - 1) / (n - 1) + 0.5)
  end
  local function at_y(v)
    return math.floor(y1 - (v - lo) / (hi - lo) * (y1 - y0) + 0.5)
  end

  -- **I el pas dels noms, comptat sobre els noms que hi ha** (0.200.46): a graph of forty points can carry ten names —one at the
  -- start of a day and one in its middle—, and counting the step over the forty (as `a_step_of` does) threw away four of the
  -- five days of the hours page. Aquí el que es mesura és l'aire de debò entre dos noms seguits.
  local function a_step_over(at, widest, pad)
    local count = #at
    if count <= 1 or widest <= 0 then return 1 end
    local span = at_x(at[count]) - at_x(at[1])
    if span <= 0 then return 1 end
    local each = span / (count - 1)
    if widest + pad <= each then return 1 end
    return math.ceil((widest + pad) / each)
  end

  ui.text(Margin, y_title, opt.title or '', kSmall, INK)
  -- **Una gràfica curta no diu dues vegades el mateix número** (0.200.46): the top of the scale is written at `y0` and the floor at
  -- `y1 - line_h`, and in a box of two lines the two of them land on the same row —`84%` damunt de `35%`, `1016` damunt de
  -- `1008`— (l'amo: *«molts textos solapats»*). The floor of a short graph is not written: la línia del terra i el número de dalt
  -- ja diuen què és el que es mira.
  local short = (y1 - y0) < 2 * line_h
  ui.text(Margin, y0, said_hi, kSmall, INK)
  -- **I el número del terra només quan hi cap** (0.200.46): dues línies de gràfica volen dir que el número de dalt i el del terra
  -- cauen a la mateixa fila. En una gràfica de dues línies i mitja el terra encara s'hi diu.
  if (y1 - y0) >= 2 * line_h + 4 then ui.text(Margin, y1 - line_h, said_lo, kSmall, INK) end

  -- **Els números dels punts es compten ABANS de pintar les bandes** (0.200.46): the vertical line of a day crossed the number of
  -- a point that fell on it —el `13°` amb la ratlla del dia a sobre— i l'única manera de no creuar-lo és saber on va abans de
  -- pintar la ratlla. Es guarden, es pinten les bandes amb el forat de cada número i el número va al final, sobre el paper
  -- (l'amo: *«l'app Weather te molts textos solapats»*).
  local labels = {}
  for _, one in ipairs(series) do
    local values = one.values
    local said = {}
    for i = 1, n do
      if values[i] ~= nil then said[i] = label_of(one.format or opt.format or '%.0f', values[i]) end
    end
    local every = math.max(one.every or 1, a_step_of(widest_of(said), 10))
    -- **I en una gràfica curta no hi caben els números dels punts** (0.200.46): with two lines of plot the number of a point is
    -- written over the curve and over the names, i el que es veu és mitja paraula. El que mana és la corba i l'escala.
    if short then every = n + 1 end
    for i = 1, n, every do
      local v = values[i]
      if v ~= nil then
        local text = label_of(one.format or opt.format or '%.0f', v)
        local room = ui.text_width(text, kSmall)
        local x = at_x(i) - room // 2
        -- **El primer número no es pinta si cau damunt de l'escala** (0.200.46): el primer punt és a `x0`, o sigui que el seu
        -- número arriba a la banda de l'escala i el `57%` del mínim i el `57%` de l'escala es llegien com una sola paraula. El
        -- que mana és l'escala, que és qui diu de què va la gràfica, i el que se salta és el número del punt (docs/30).
        if x < x0 then x = nil end
        if x ~= nil then
          if x + room > wid - Margin then x = wid - Margin - room end
          local y = (one.where == 'below') and (at_y(v) + 6) or (at_y(v) - line_h - 3)
          labels[#labels + 1] = { x = x, y = y, w = room, text = text, level = one.level or INK }
        end
      end
    end
  end

  -- **Els trossos de l'eix que són un dia**: una ratlla de dalt a baix i el nom a la cantonada, que és el que fa que quaranta
  -- punts segueixin essent cinc dies i no una corba sense calendari (docs/30). La ratlla s'atura on hi ha un número.
  for _, band in ipairs(opt.bands or {}) do
    local x = at_x(band.at)
    if band.at > 1 then
      local from = y0
      for _, mark in ipairs(labels) do
        if x >= mark.x - 2 and x <= mark.x + mark.w + 2 then
          if mark.y > from then ui.rect(x, from, 1, mark.y - from, INK) end
          if mark.y + line_h + 2 > from then from = mark.y + line_h + 2 end
        end
      end
      if from < y1 then ui.rect(x, from, 1, y1 - from, INK) end
    end
    if band.says ~= nil and band.says ~= '' then ui.text(x + 3, y0, band.says, kSmall, INK) end
  end

  -- El terra i el nom de cada punt que en té.
  ui.rect(x0, y1, x1 - x0, 1, INK)
  -- **`ipairs` s'atura al primer forat** (0.200.37): a quaranta punts els noms de l'eix són disset i no quaranta, i amb
  -- `ipairs` només s'escrivia el primer —el `WED` de l'esquerra i res més—. El recorregut és per índex i el buit no s'escriu.
  local under = opt.under or {}
  local under2 = opt.under2 or {}
  -- **Els noms es compten sobre els que hi són i no sobre els punts** (0.200.46): the step was counted over the forty points of
  -- the graph and applied to their index, so a list that has five names —the days of the hours page— kept only the first one
  -- (`THU` and nothing else). I un nom que tocaria el de davant no es pinta: dues hores separades per un punt de la sèrie es
  -- llegien com una sola paraula (`1001`).
  local function draw_under(list, row)
    local at = {}
    for i = 1, n do
      if list[i] ~= nil and list[i] ~= '' then at[#at + 1] = i end
    end
    local step = a_step_over(at, widest_of(list), 12)
    local last_right = nil
    for k = 1, #at, step do
      local i = at[k]
      local name = list[i]
      local room = ui.text_width(name, kSmall)
      local x = at_x(i) - room // 2
      if x < x0 then x = x0 end
      if x + room > wid - Margin then x = wid - Margin - room end
      if last_right == nil or x > last_right + 6 then
        ui.text(x, y_names + row * (line_h + 3), name, kSmall, INK)
        last_right = x + room
      end
    end
  end
  draw_under(under, 0)
  draw_under(under2, 1)

  for _, one in ipairs(series) do
    local level = one.level or INK
    local values = one.values
    local before = nil
    for i = 1, n do
      local v = values[i]
      if v ~= nil then
        local x, y = at_x(i), at_y(v)
        if before ~= nil then a_segment(before.x, before.y, x, y, level) end
        ui.rect(x - 2, y - 2, 5, 5, level)
        before = { x = x, y = y }
      else
        -- **Un forat talla la línia** i no la travessa (docs/30).
        before = nil
      end
    end
  end

  -- **I els números, al final i sobre el paper**: el d'una sèrie de baix va sota el seu punt i el de dalt a sobre (docs/30).
  for _, mark in ipairs(labels) do
    ui.text(mark.x, mark.y, mark.text, kSmall, mark.level)
  end

  return box_h
end

-- **El nom del dia per a l'eix**, curt i en majúscules: cinc noms de tres lletres caben en cinc-centes setze columnes i un
-- «Wednesday 2 December» no (docs/30, docs/90).
local function axis_day(epoch)
  local d = time.date(epoch or 0)
  return string.upper(weekday_word(d.wday))
end

--[[
ELS DIES (0.200.37): **tres gràfiques i els dies a l'eix**, que és el que l'amo va demanar amb aquestes paraules: la
temperatura amb dues línies —la mínima i la màxima de cada dia—, la humitat i la pressió (l'amo: *«Mostra "Days" amb
gráfiques... Amb els valors de temperatura (2 linies, min,max), humitat i presió atmosférica. Tres gráfiques en total, amb els
dies a l'eix horitzontal»*). El resum de cada dia segueix sortint de les seves peces i no s'inventa (docs/30).
]]
local function paint_days()
  local y = page_top()
  local ds = days_of(pieces())

  if #ds == 0 then
    ui.text(Margin, y, 'the forecast file has no days in it', kBody, INK)
    return
  end
  if y >= hei - Margin then return end

  local names, mins, maxs, hum, press = {}, {}, {}, {}, {}
  for i, d in ipairs(ds) do
    names[i] = axis_day(d.when)
    mins[i] = d.min
    maxs[i] = d.max
    hum[i] = d.humidity
    if d.pressure ~= nil then press[i] = math.floor(d.pressure + 0.5) end
  end

  -- **La temperatura mana i es queda dues cinquenes parts de la pàgina**: dues línies amb els seus números volen més aire que
  -- una de sola, i les tres gràfiques han de capir-s'hi sense paginador (docs/30, docs/50).
  local room = hei - Margin - y
  local gap = 16
  local temp_h = math.floor(room * 0.42)
  local other_h = (room - temp_h - 2 * gap) // 2
  if other_h < 4 * ui.line_height(kSmall) then return end

  a_graph({
    top = y, h = temp_h, title = 'Temperature, low and high', format = '%d' .. DEG,
    series = {
      { values = maxs, where = 'above', format = '%d' .. DEG },
      { values = mins, where = 'below', format = '%d' .. DEG },
    },
    under = names,
  })
  y = y + temp_h + gap

  a_graph({
    top = y, h = other_h, title = 'Humidity', format = '%d%%',
    series = { { values = hum, where = 'above', format = '%d%%' } },
    under = names,
  })
  y = y + other_h + gap

  -- **Un número de quatre xifres cada noranta-dos píxels es toca amb el del costat** (0.200.37): la pressió s'escriu un dia
  -- sí i un altre no, i la forma de la línia diu la resta (docs/30, docs/90).
  a_graph({
    top = y, h = other_h, title = 'Pressure, hPa', format = '%.0f',
    series = { { values = press, where = 'above', every = 2, format = '%.0f' } },
    under = names,
  })
end

--[[
LES HORES (0.200.37): **les quaranta peces de tres hores, en gràfiques i no en un registre** (l'amo: *«La pestanya "Hours" es
horrible, un simple log, mostra-ho gràficament. De forma entenible. Fes gráfiques com fas amb "Days"»*). Les mateixes tres
dades que els dies —la temperatura, la humitat i la pressió— però amb cada peça al seu lloc, els dies marcats amb una ratlla i
el seu nom a dalt, i un número cada quatre peces (mig dia) perquè quaranta números en cinc-centes columnes no es llegeixen.
]]
local function paint_hours()
  local y = page_top()
  local ps = pieces()

  if #ps == 0 then
    ui.text(Margin, y, 'the forecast file has no hours in it', kBody, INK)
    return
  end
  if y >= hei - Margin then return end

  -- **El dia a sota de la seva ratlla i l'hora al mig del dia** (0.200.37): forty points are five days and the reader has to
  -- see which day a bump belongs to. El nom del dia va a l'eix i no a dalt de la gràfica perquè a dalt hi ha els números dels
  -- punts (docs/30, docs/90).
  local temp, hum, press, under, bands = {}, {}, {}, {}, {}
  local counts, firsts, order = {}, {}, {}
  for i, p in ipairs(ps) do
    temp[i] = p.temp
    hum[i] = p.humidity
    if p.pressure ~= nil then press[i] = math.floor(p.pressure + 0.5) end
    local d = time.date(p.when or 0)
    local key = string.format('%d-%02d-%02d', d.year or 0, d.month or 0, d.day or 0)
    if counts[key] == nil then
      counts[key], firsts[key] = 0, i
      order[#order + 1] = key
    end
    counts[key] = counts[key] + 1
  end

  -- **El dia que només té una peça no s'escriu** (0.200.37): the forecast starts at the next three hours and the last day is
  -- cut the same way, so the first and the last band are a corner of a day. El seu nom, a onze píxels del nom del dia de debò,
  -- és dues paraules escrites una sobre l'altra; el que es dibuixa és el dia sencer, amb la seva hora al mig (docs/30, docs/90).
  local days_below = {}
  for _, key in ipairs(order) do
    local at = firsts[key]
    if counts[key] >= 5 then
      bands[#bands + 1] = { at = at }
      days_below[at] = axis_day(ps[at].when)
      under[at] = string.format('%02d', (time.date(ps[at].when or 0).hour or 0))
      local mid = at + 4
      if mid <= #ps then under[mid] = string.format('%02d', (time.date(ps[mid].when or 0).hour or 0)) end
    end
  end

  local room = hei - Margin - y
  local gap = 16
  local temp_h = math.floor(room * 0.42)
  local other_h = (room - temp_h - 2 * gap) // 2
  if other_h < 4 * ui.line_height(kSmall) then return end

  a_graph({
    top = y, h = temp_h, title = 'Temperature', format = '%d' .. DEG,
    series = { { values = temp, where = 'above', every = 8, format = '%d' .. DEG } },
    under = under, under2 = days_below, bands = bands,
  })
  y = y + temp_h + gap

  a_graph({
    top = y, h = other_h, title = 'Humidity', format = '%d%%',
    series = { { values = hum, where = 'above', every = 8, format = '%d%%' } },
    under = under, under2 = days_below, bands = bands,
  })
  y = y + other_h + gap

  a_graph({
    top = y, h = other_h, title = 'Pressure, hPa', format = '%.0f',
    series = { { values = press, where = 'above', every = 8, format = '%.0f' } },
    under = under, under2 = days_below, bands = bands,
  })
end

-- **La pàgina on s'escriuen la clau i el lloc** (0.199.4): tres caixes, una per cosa, i el botó que les desa. És l'única porta
-- que té una placa sense credencials —o amb una clau que el servei refusa— per deixar de no tenir-ne, i és la que falta quan
-- l'app es queixa i no deixa fer res més (l'amo: *«Quan l'app falla no deixa accedir a Settings de l'app»*).
local function paint_settings()
  local room = wid - 2 * Margin - GearW - 12
  local y = page_top()

  ui.text(Margin, y, 'Settings', kTitle, INK)
  y = y + ui.line_height(kTitle) + 4
  for _, line in ipairs(wrap_at('The key and the place of the forecast, kept in ' .. CONFIG .. '.', kSmall, room)) do
    ui.text(Margin, y, line, kSmall, INK)
    y = y + ui.line_height(kSmall) + 2
  end
  y = y + 6

  for _, what in ipairs(kFields) do
    local caption = ui.label(room, ui.line_height(kSmall))
    if caption ~= nil then
      caption.text = what.says
      caption.scale = kSmall
      caption:place(Margin, y)
      captions[#captions + 1] = caption
    end
    y = y + ui.line_height(kSmall) + 4

    local field = ui.textbox(room, 60)
    if field ~= nil then
      local name = what.name
      field.text = value_of(name)
      field.scale = kBody
      field.on_change = function(self, text)
        typed = typed or {}
        typed[name] = tostring(text or '')
      end
      field.on_focus = function(self, on) if on then focus_ = name end end
      field:place(Margin, y)
      boxes[#boxes + 1] = { name = name, box = field }
    end
    y = y + 60 + 14
  end

  save_button = ui.button(room, ui.line_height(kBody) + 20)
  if save_button ~= nil then
    save_button.title = 'Save'
    save_button.scale = kBody
    save_button.primary = true
    save_button.on_click = function()
      focus_ = 'save'
      asked = 'save'
      save_state()
    end
    save_button:place(Margin, y)
    y = y + ui.line_height(kBody) + 20 + 10
  end

  -- **El que no s'ha pogut desar es diu aquí i no a la línia del temps**: la pàgina que ha de canviar alguna cosa és la que
  -- n'ha de dir el motiu.
  if #note > 0 then
    for _, line in ipairs(wrap_at(note, kSmall, wid - 2 * Margin)) do
      if y + ui.line_height(kSmall) > hei - Margin then break end
      ui.text(Margin, y, line, kSmall, INK)
      y = y + ui.line_height(kSmall) + 2
    end
  end
end

local function paint()
  let_go()
  ui.clear(PAPER)
  build_gear()
  build_strip()

  if page == 'settings' then
    paint_settings()
  elseif page == 'days' then
    paint_days()
  elseif page == 'hours' then
    paint_hours()
  else
    paint_now()
  end

  -- El cercle torna on era: la pàgina es torna a fer a cada tecla de la banda —que canvia l'alçada de la vista— i el dial no
  -- ha de començar la volta pel primer control (docs/30, docs/45).
  local target = nil
  if focus_ == 'gear' then
    target = gear
  elseif focus_ == 'strip' then
    target = strip
  elseif focus_ == 'save' then
    target = save_button
  elseif focus_ == 'facts' or focus_ == 'days' or focus_ == 'hours' then
    target = lists[1]
  else
    for _, one in ipairs(boxes) do if one.name == focus_ then target = one.box end end
  end
  if target ~= nil then ui.focus(target) end

  -- **Una pàgina nova es pinta sencera i la mateixa només amb la passada ràpida**: canviar de pestanya deixa píxels de l'altra
  -- a sota, i una descàrrega que arriba no ha de costar una passada neta de tres-cents mil·lisseconds (docs/30, docs/50).
  ui.present((page ~= painted_) and 'gc16' or 'gld16')
  painted_ = page
  save_state()
end

function on_resize(w, h)
  wid, hei = w, h
  paint()
end

-- ---------------------------------------------------------------- 1. les credencials

-- **De quan és el que es llegeix**, en la paraula que ho diu sense fer-hi pensar: el fitxer més vell dels dos és el que
-- mana, perquè una pàgina no pot ser més nova que la seva meitat més vella.
local function age_line(now_age, forecast_age)
  if now_age == nil or forecast_age == nil then return 'of an age this disk does not keep' end
  local older = math.max(now_age, forecast_age)
  if older < 120 then return 'from just now' end
  if older < 3600 then return string.format('from %d min ago', math.floor(older / 60)) end
  return string.format('from %d h ago', math.floor(older / 3600 + 0.5))
end

-- L'edat en segons, o `nil` quan no es pot saber: el fitxer no hi és, el disc no en guarda l'hora, o el rellotge de la
-- placa encara no sap quina hora és. Tots tres casos volen dir el mateix per a aquesta app: no es pot provar que la
-- resposta sigui d'avui.
local function age_of(path)
  local info = fs.stat(path)
  if info == nil or info.type ~= 'file' then return nil end
  local when = tonumber(info.mtime) or 0
  if when <= 0 then return nil end
  local now = time.now()
  if now == nil or now <= 0 then return nil end
  return now - when
end

-- **Quan es van baixar les dues respostes, dit pel sistema** (0.200.73): `mono` és el rellotge que no salta i `at` és l'hora de
-- debò quan n'hi havia. El que es desa és el que es pot comparar després: un `mono` més gran que el d'ara vol dir que la placa s'ha
-- reiniciat i que d'aquest fitxer no se'n pot saber res (docs/30, docs/60).
local function read_kept()
  local text = fs.read(KEPT)
  if text == nil or text == '' then return nil end
  return {
    mono = tonumber(text:match('mono=(%d+)')),
    at = tonumber(text:match('at=(%d+)')),
    -- **Si aquell intent va arribar o no**: `ok=1` vol dir que les respostes d'aquell moment són al disc i es poden datar; un
    -- `ok=0` és un intent que va fallar i que no diu res de l'edat de res (docs/30, docs/70).
    ok = tonumber(text:match('ok=(%d+)')),
  }
end

local function write_kept(got_through)
  local mono = time.mono_ms and time.mono_ms() or 0
  local at = time.now() or 0
  if mono <= 0 then return end
  fs.write(KEPT, string.format('mono=%d at=%d ok=%d\n', mono, at, got_through and 1 or 0))
end

-- **L'edat de les dues respostes, amb la segona pregunta quan la primera no pot contestar**: the disk's hour is the answer when the
-- board has one; when it does not —or when that disk keeps no hour— the mark of the download is, and it is exact while the board has
-- not been restarted. Un `mono` que va enrere és una arrencada nova i allà no se sap res: es torna a baixar, que és el que es feia
-- sempre (docs/30, docs/70).
local function the_ages()
  local now_age, forecast_age = age_of(NOW_JSON), age_of(FORECAST_JSON)
  if now_age ~= nil and forecast_age ~= nil then return now_age, forecast_age end
  local kept = read_kept()
  local mono = time.mono_ms and time.mono_ms() or 0
  if kept == nil or kept.ok ~= 1 or kept.mono == nil or mono <= 0 or mono < kept.mono then return nil, nil end
  local age = math.floor((mono - kept.mono) / 1000)
  return age, age
end

-- ---------------------------------------------------------------- l'historial (docs/30, docs/70)
-- **El que hi havia, abans de demanar-ho de nou** (0.200.53, l'amo: *«ha de guardar els arxius anteriors abans de descarregar els
-- nous per fer historial»*): cada parella de respostes és un moment del cel i el moment següent no el substitueix sense deixar
-- rastre. El que es mou és **el fitxer sencer** (`fs.rename`) i no una còpia: setze kilobytes del pronòstic copiats per dins d'una
-- cadena de Lua serien setze kilobytes del pressupost de l'app per a una feina que el disc sap fer sol.
--
-- **El nom diu quan és la resposta i no quan s'ha desat**: `now-20261203-2035.json` porta el `dt` de la resposta —l'hora del cel—,
-- i quan el fitxer no en té (o no es pot llegir) el que mana és l'hora del disc. O sigui que una pàgina que endevina el nom no ha
-- de saber res més: l'ordre alfabètic és l'ordre del temps.
local function history_dir()
  local folder = fs.data()
  if folder == nil then return nil end
  return folder .. '/' .. kHistoryDir
end

local function history_stamp(epoch)
  local d = (epoch ~= nil and epoch > 0) and time.date(epoch) or time.date(time.now() or 0)
  return string.format('%04d%02d%02d-%02d%02d', d.year or 1970, d.month or 1, d.day or 1, d.hour or 0, d.min or 0)
end

-- **El nom d'un moment del cel**: el que la resposta diu que és, o l'hora del disc quan no ho diu.
local function history_name(what, path)
  local said = num(fs.read(path) or '', 'dt')
  if said == nil then
    local info = fs.stat(path)
    said = info ~= nil and tonumber(info.mtime) or nil
  end
  return string.format('%s-%s.json', what, history_stamp(said))
end

-- **Una resposta al prestatge** (docs/70): the answer of before is moved whole to `history/`, amb el nom del moment que diu, i
-- res més —el que marxa quan el prestatge és ple ho decideix `trim_the_history`, i només quan la parella nova s'ha quedat, perquè
-- una descàrrega que falla i torna el que hi havia no ha de fer envellir el record de ningú.
local function put_in_history(what, path)
  local folder = history_dir()
  if folder == nil then return nil end
  if fs.stat(path) == nil then return nil end
  if fs.stat(folder) == nil then fs.mkdir(folder) end
  local kept = folder .. '/' .. history_name(what, path)
  local moved = fs.rename(path, kept)
  if moved == nil then
    say(string.format('the %s of before could not be kept (%s)', what, tostring(kept)))
    return nil
  end
  say(string.format('%s is kept as %s', what, kept))
  return kept
end

-- **El prestatge té `kHistory` lloc i prou**: the one that goes is the oldest by its name, que és l'ordre del temps. **I la que
-- s'acaba de desar no marxa mai**: un rellotge que va enrere —o un fitxer sense hora— no ha de fer que el moment d'ara esborri el
-- d'un altre (docs/70).
local function trim_the_history(what, kept)
  local folder = history_dir()
  if folder == nil then return end
  local mine = kept and kept:match('[^/]+$') or nil
  local shelf = {}
  for _, one in ipairs(fs.list(folder) or {}) do
    if one.type == 'file' and one.name:sub(1, #what + 1) == what .. '-' then shelf[#shelf + 1] = one.name end
  end
  table.sort(shelf)
  while #shelf > kHistory do
    local gone = (shelf[1] ~= mine) and 1 or 2
    if gone > #shelf then break end
    fs.remove(folder .. '/' .. shelf[gone])
    table.remove(shelf, gone)
  end
end

-- **I si el que arriba no arriba, el que hi havia torna** (docs/30): the old answer was moved out of the way to make room, o sigui
-- que una descàrrega que falla no pot deixar la pàgina sense res: es torna a posar on era i el que es perd és només el moment nou.
local function put_it_back(kept, path)
  if kept == nil then return end
  fs.rename(kept, path)
end

local function the_work()
  if CONFIG == nil then
    say('this app has no ground on this board')
    place = ''
    notice = 'Nowhere to keep it'
    problem = 'This app has no ground on this board, so there is nothing to download into.'
    paint()
    return
  end

  local text = fs.read(CONFIG)
  local cfg = {}
  if type(text) == 'string' then
    for line in text:gmatch('[^\r\n]+') do
      local k, v = line:match('^%s*([%w_]+)%s*=%s*(.-)%s*$')
      if k ~= nil then cfg[k:lower()] = v end
    end
  end
  -- El que diu el fitxer es queda a `current`: és el que la pàgina de Settings ensenya a les seves caixes quan no s'hi ha
  -- escrit res encara.
  current = { appid = cfg.appid or '', lat = cfg.lat or '', lon = cfg.lon or '' }
  local key, lat, lon = current.appid, tonumber(current.lat), tonumber(current.lon)
  if #key == 0 or lat == nil or lon == nil then
    say(string.format('no credentials in %s: the gear is the way in', CONFIG))
    place = ''
    notice = 'No credentials'
    -- **La porta és l'engranatge** (0.199.4): l'app no demana un editor de text, deixa escriure la clau i el lloc aquí.
    problem = 'Tap the gear and type the appid, the latitude and the longitude. ' ..
              'Nothing is downloaded until the three are there.'
    paint()
    return
  end

  -- **Una resposta d'un altre lloc no és una resposta nova** (0.200.52, l'amo: *«no sembla agafar correctament les dades»*): the age of
  -- the file says when it was asked and not what it answers, o sigui que un fitxer de fa cinc minuts fet per a unes altres
  -- coordenades és el temps d'un altre lloc posat al títol d'aquest. La resposta porta les seves coordenades (`coord`), i el que es
  -- compara és allò amb el que el fitxer de la clau diu ara: dos mil·lèsims de grau són dos-cents metres, i el servei arrodoneix el
  -- que li has demanat a tres decimals, o sigui que aquest marge és el de la resposta i no el de la pregunta (docs/30, docs/70).
  local function the_answers_are_of_this_place()
    local said = box(fs.read(NOW_JSON) or '', 'coord')
    local flat, flon = num(said, 'lat'), num(said, 'lon')
    if flat == nil or flon == nil then return true end
    return math.abs(flat - lat) <= 0.002 and math.abs(flon - lon) <= 0.002
  end

  local now_age, forecast_age = the_ages()
  local fresh = now_age ~= nil and forecast_age ~= nil and now_age < kFresh and forecast_age < kFresh
  if fresh and not the_answers_are_of_this_place() then
    say('the two answers are of another place: they are asked for again')
    fresh = false
  end
  local downloaded = false

  -- **I si l'últim intent no va arribar, no es torna a demanar dins de la mateixa encesa** (0.200.73): el que hi ha al disc es
  -- pinta igual, i la pàgina diu quan es tornarà a provar en lloc de repetir dues baixades que no hi caben (docs/30, docs/75).
  local kept = read_kept()
  local mono_now = time.mono_ms and time.mono_ms() or 0
  if not fresh and kept ~= nil and kept.ok == 0 and kept.mono ~= nil and mono_now >= kept.mono then
    local since = math.floor((mono_now - kept.mono) / 1000)
    if since < kRetryAfterFailure then
      say(string.format('the last try did not get through %d s ago: it is not asked again yet', since))
      problem = string.format('The last download did not get through. It is tried again in %d min.',
                              math.ceil((kRetryAfterFailure - since) / 60))
      place = word(fs.read(NOW_JSON) or '', 'name') or ''
      notice = 'Data ' .. age_line(now_age, forecast_age)
      paint()
      return
    end
  end

  if fresh then
    say('the two answers are younger than 3 h: nothing is downloaded')
  else
    say(string.format('downloading the two answers (now.json %s, forecast.json %s)',
                      now_age == nil and 'not there or undated' or 'older than 3 h',
                      forecast_age == nil and 'not there or undated' or 'older than 3 h'))
    -- El lloc que ja es té es queda a dalt mentre es baixa: la pàgina no s'ha de buidar per anar a buscar dues respostes.
    place = word(fs.read(NOW_JSON) or '', 'name') or ''
    notice = 'Downloading'
    problem = nil
    paint()

    -- **Les coordenades amb tota la precisió que el fitxer té** (0.200.52): the address was built with four decimals, i el fitxer en
    -- guarda set —`41.4119996`, `2.1482719`—, o sigui que el servei responia per un punt a deu metres del que la persona havia
    -- demanat: the nearest city of that point is **Barcelona** on one side and **Las Tres Torres** on the other, i el nom que surt al
    -- títol és el que el servei diu d'aquell punt. Sis decimals són onze centímetres i el mateix nombre de caràcters (docs/30, docs/50).
    local function an_address(base)
      return string.format('%s?lat=%.6f&lon=%.6f&units=metric&lang=en&appid=%s', base, lat, lon, key)
    end

    -- Una resposta que no arriba sencera es diu i no es dona per bona. **I la falta de memòria crida**: és el que l'amo va
    -- demanar amb totes les paraules, i una línia en majúscules no es pot confondre amb un servei que ha dit que no
    -- (docs/30, docs/75).
    --
    -- **`E_BUSY` no és un no** (0.200.60): el sistema el contesta quan la ràdio és fent una altra cosa —una volta de
    -- connexió, una exploració, una altra pàgina—, i el mateix document diu que és un «més tard» i no un «no» (docs/30).
    -- Abans l'app ho donava per perdut al primer torn: dues baixades seguides queien amb aquest codi i la pàgina es
    -- quedava dient `E_BUSY` sense haver-ho tornat a provar mai. Sis intents amb una espera curta, i després **el motiu
    -- sencer**: el codi sol no deia si la ràdio era ocupada en el moment de demanar la pàgina —«the network is doing
    -- something else»— o si s'havia demanat i no arribava —«the page did not come»—, que són dues avaries diferents
    -- (docs/30, docs/50).
    local function fetch(base, path)
      local ok, answer = false, nil
      for attempt = 1, kBusyTries do
        ok, answer = pcall(function() return http.download(an_address(base), path, kTimeoutMs):await() end)
        local code = (not ok) and ((type(answer) == 'table') and answer.code or tostring(answer)) or nil
        if code ~= 'E_BUSY' or attempt == kBusyTries then break end
        say(string.format('%s: the radio is doing something else, waiting for it (%d of %d)', path, attempt, kBusyTries))
        sys.delay(kBusyWaitMs):await()
      end
      if not ok then
        local code = (type(answer) == 'table') and answer.code or tostring(answer)
        local why = (type(answer) == 'table') and answer.message or nil
        -- **El refús del killswitch té les seves paraules** (1.0.19, l'amo: *«Les apps sense admin només poden consultar si tenen
        -- permis i si fan cap petició el sistema els deixa o no segons l'estat del killswitch»*): the radio is not broken and the server
        -- is not down — the Wi-Fi key of the panel is off, i això no es cura reintentant (docs/30, docs/50).
        if tostring(code) == 'E_NORADIO' then
          local said = 'the Wi-Fi key of the panel is off: turn it on and ask again'
          say(said)
          if problem == nil or #problem == 0 then problem = said end
        elseif tostring(code):find('SPC') or tostring(code):find('MEM') then
          say('*** OUT OF MEMORY *** the board had no RAM downloading ' .. path ..
              ': close another app and open this one again')
          problem = 'OUT OF MEMORY while downloading: close another app and open this one again'
        else
          local said = tostring(code)
          if why ~= nil and tostring(why) ~= '' then said = said .. ': ' .. tostring(why) end
          say(path .. ': ' .. said)
          -- El primer motiu és el que compta: dues pàgines que fallen donen dos motius, i el segon no ha d'amagar el
          -- primer, que és el que va passar abans (docs/30).
          if problem == nil or #problem == 0 then problem = said end
        end
        return false
      end
      local status = (type(answer) == 'table') and (answer.status or 0) or 0
      if status ~= 200 then
        say(string.format('%s: the service said %d', path, status))
        problem = string.format('the service said %d', status)
        return false
      end
      local bytes = (type(answer) == 'table') and (answer.bytes or 0) or 0
      say(string.format('%s: %d, %.1f KB', path, status, bytes / 1024))
      return true
    end

    -- **El que hi havia es fa a un costat abans que arribi el que ve** (0.200.53): les dues respostes senceres van a `history/` i,
    -- si la que arriba no arriba, tornen al seu lloc; o sigui que una descàrrega fallida no es menja el que ja es tenia.
    local kept_now = put_in_history('now', NOW_JSON)
    local kept_forecast = put_in_history('forecast', FORECAST_JSON)
    local now_ok = fetch('https://api.openweathermap.org/data/2.5/weather', NOW_JSON)
    local forecast_ok = fetch('https://api.openweathermap.org/data/2.5/forecast', FORECAST_JSON)
    if now_ok then trim_the_history('now', kept_now) else put_it_back(kept_now, NOW_JSON) end
    if forecast_ok then trim_the_history('forecast', kept_forecast) else put_it_back(kept_forecast, FORECAST_JSON) end
    downloaded = now_ok and forecast_ok
    -- **La marca, escrita passi el que passi** (0.200.73): si les respostes han arribat diu quan i l'edat es pot calcular; si no
    -- han arribat diu quan s'ha provat, i és el que fa que una placa curta de memòria no torni a demanar dues pàgines a cada
    -- obertura (docs/30, docs/70, docs/75).
    write_kept(downloaded)
    if downloaded then say('both answers are here: the next one is in 3 h') end
    -- Les edats es tornen a preguntar sempre: el que ha arribat té l'hora d'ara i el que ha fallat segueix essent el vell.
    now_age, forecast_age = the_ages()
  end

  -- **El títol i l'edat, amb els fitxers que hi ha al disc ara mateix**: el lloc surt del `name` de la resposta d'ara i
  -- l'avís de l'hora del fitxer més vell dels dos, tant si s'acaba de baixar com si fa vint hores que hi és.
  place = word(fs.read(NOW_JSON) or '', 'name') or ''
  notice = 'Data ' .. age_line(now_age, forecast_age)
  paint()
end

--[[
**EL QUE HA DEMANAT UN GANXO ES FA AQUÍ** (0.199.4): un `on_click` corre amb la coroutine de l'app aparcada, i a més el botó
que s'ha premut és un dels controls que la pàgina nova ha de tornar —alliberar-lo mentre el sistema el té a la mà és demanar
que la pàgina es desfaci sota els peus—. O sigui que el ganxo deixa un mot i la coroutine, que és qui pot esperar la xarxa i
qui pinta, fa la feina (docs/30).
]]
local function save_the_credentials()
  local function of(name)
    for _, one in ipairs(boxes) do
      if one.name == name and one.box ~= nil then
        return (tostring(one.box.text or ''):gsub('^%s+', ''):gsub('%s+$', ''))
      end
    end
    return tostring((typed and typed[name]) or '')
  end

  local appid, lat, lon = of('appid'), of('lat'), of('lon')
  local alat, alon = tonumber(lat), tonumber(lon)

  local why = nil
  if #appid == 0 then
    why = 'The appid is empty: the key is the first thing the service asks for.'
  elseif alat == nil or alat < -90 or alat > 90 then
    why = 'The latitude is not a number between -90 and 90.'
  elseif alon == nil or alon < -180 or alon > 180 then
    why = 'The longitude is not a number between -180 and 180.'
  end
  if why ~= nil then
    note = why
    say(why)
    paint()
    return
  end

  local wrote = fs.write(CONFIG, string.format('appid=%s\nlat=%s\nlon=%s\n', appid, lat, lon))
  if wrote == nil then
    note = 'The file could not be written: is the card full?'
    say(note)
    paint()
    return
  end

  -- El que s'ha escrit és el que val: les caixes tornen a començar del fitxer i la feina sencera es fa un altre cop (la clau
  -- nova pot fer que les dues respostes que hi ha siguin d'un altre lloc, i això es veu baixant-les). **I el que deia la
  -- pàgina d'abans no es queda**: el motiu d'una fallada que ja no hi és seria una mentida en un lloc nou.
  -- **I les dues respostes velles no serveixen per al lloc nou** (0.200.52): the two files were answers to another question, i el
  -- que deia aquest comentari —que es tornarien a baixar— no passava: `the_work` mira l'hora dels fitxers i, si són més nous de tres
  -- hores, no baixa res. O sigui que canviar el lloc al vidre deixava la pàgina amb el temps de l'altre lloc fins a tres hores
  -- després, que és exactament el que l'amo va veure com *«no sembla agafar correctament les dades»* (docs/30, docs/70).
  -- **I a l'historial no s'hi toca res** (0.200.53): el que hi ha al prestatge és el que el cel va dir en aquell moment, amb les
  -- seves coordenades a dins, i esborrar-lo perquè el lloc ha canviat seria esborrar el passat perquè el present és un altre.
  pcall(fs.remove, NOW_JSON)
  pcall(fs.remove, FORECAST_JSON)
  -- **I la marca, que diu quan era allò que s'ha esborrat** (0.200.73): un `kept.txt` sense els seus fitxers seria l'edat d'unes
  -- respostes que no hi són (docs/30, docs/70).
  pcall(fs.remove, KEPT)
  typed, note, focus_ = nil, '', ''
  place, notice, problem = '', 'Downloading', nil
  page = 'main'
  again = true
  say(string.format('the credentials are written in %s: asking again', CONFIG))
  paint()
  save_state()
end

load_state()
the_work()

-- **Els ganxos de la vida de l'app es defineixen abans del bucle** (0.199.4): el bucle no s'acaba mai, o sigui que una funció
-- que es declari després no existeix mai i la forma de la vista no es desaria en cap pausa.
function on_pause() save_state() end
function on_save() save_state() end
function on_close() save_state() end

-- **La pàgina és de l'app, i una app que s'acaba torna el vidre** (`ui::give_back_the_glass`): quan el guió s'acaba, la pàgina
-- s'esborra i el que la persona estava llegint ja no hi és. Per això la coroutine es queda viva sense fer res: `sys.delay` torna
-- el torn, i el sistema continua pintant i rebent el dit. La pàgina la tanca el sistema —la creu de la barra o el pessic—, que
-- acaba l'app tant si és aquí com si no (docs/30, docs/80).
while true do
  sys.delay(500):await()

  if asked == 'gear' then
    asked = nil
    if page == 'settings' then
      page = (TabOf[gear_from_] ~= nil) and gear_from_ or 'main'
      note = ''
    else
      gear_from_ = page
      page = 'settings'
    end
    paint()
    save_state()
  elseif asked == 'tab' then
    asked = nil
    local which = Pages[asked_tab]
    if which ~= nil then
      page = which
      focus_ = 'strip'
      paint()
      save_state()
    end
  elseif asked == 'save' then
    asked = nil
    save_the_credentials()
  end

  if again then
    again = false
    the_work()
  end
end
