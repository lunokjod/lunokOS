-- camera_on_demand: **la TimerCamera-F, que fa fotos a qui li demani i ho diu a la xarxa** (1.1.0).
--
-- L'amo: *«una app lua que connecti al wifi, munti un AP amb un webserver i mdns anunciant que es una camera (que altres
-- dispositius lunokOS podràn capturar i catalogar) amb el mateix nom que s'usa al bluetooth. No afegeixis suport per bluetooth
-- en aquesta placa.»* I després: *«quan deia WiFI AP volia dir wifi STA (connectat a una wifi)»* i *«farem l'ap també.... pero
-- no ara»*. O sigui que això és **una estació**: la placa entra a la xarxa de casa, hi escolta a la 443 i s'anuncia com la
-- càmera que és (docs/47).
--
-- **La feina grossa no és aquí**: el servidor web, la clau, els set camins de dins (`/take_picture/`, `/status/`, `/stream/`,
-- `/control/`…), el mDNS i el sensor els porta el nucli, i aquesta app és qui decideix **amb quin nom, amb quina clau i cap a
-- quina xarxa**. Un JPEG de cent kilobytes no passa per aquest fitxer ni un sol cop (docs/47, docs/75).
--
-- **Sense pàgina i sense sessió `state`, i és una decisió** (docs/45 § 5 bis): aquesta placa no té vidre, o sigui que no hi ha
-- cap control, cap pestanya ni cap lloc on una persona hagi deixat el cercle. El que **sí** que ha de sobreviure a un reinici és
-- la clau, i per això viu a `fs.data` i no a `state` (docs/30, docs/70).
--
--   run camera_on_demand          la càmera, amb la clau que ja té (o una de nova el primer cop)
--   la URL i la clau surten pel consola a l'arrencar
local function say(text) console.print('camera: ' .. tostring(text)) end

local function why_of(reason)
  if type(reason) == 'table' then return reason.message or reason.code or 'it did not say why' end
  return tostring(reason)
end

-- **El codi és el que diu què ha passat** (0.1.3): les promeses de xarxa arriben amb un `message` que sempre és el mateix
-- («the network did not come up»), i el que distingeix una clau dolenta d'un termini esgotat és el `code` (`E_NONET`,
-- `E_TIMEOUT`). El que es llegeix al consola és el codi, amb el missatge al costat (docs/30, docs/50).
local function code_of(reason)
  if type(reason) == 'table' then
    if reason.code ~= nil and reason.message ~= nil then return reason.code .. ' (' .. reason.message .. ')' end
    return reason.code or reason.message or 'it did not say why'
  end
  return tostring(reason)
end

-- **Una placa sense càmera ho diu i s'ha acabat**: no hi ha res a publicar, i el `needs` del manifest ja la refusa abans
-- d'arribar aquí en una placa que no la té (docs/30, docs/47).
if sys.caps().camera ~= true or camera == nil then
  say('this board has no camera')
  return
end
if web == nil or mdns == nil then
  say('this build serves no pages or announces nothing: it needs net_web and net_mdns')
  return
end

-- **El nom és el de la placa i no s'inventa**: `sys.name()` és el mateix que fa servir el teclat de Bluetooth (`lunokOS-A1B2`,
-- dels dos darrers bytes de l'eFuse), i per això aquesta placa i el seu teclat es diuen igual encara que aquesta no en tingui
-- (docs/47).
local the_name = sys.name()

-- **La clau**: trenta-dos bytes del generador del xip en base64url —quaranta-tres caràcters—, desada a `fs.data` perquè la URL
-- que una altra placa ha apuntat segueixi servint després d'un reinici (docs/47, docs/70).
local kKeyFile = 'key'
local kKeyBytes = 32

local function the_key()
  -- El terreny de l'app s'ha de fer abans d'escriure-hi: una placa que arrenca de nou no té el directori (docs/70).
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
  local path = fs.data(kKeyFile)
  local kept = fs.read(path)
  if type(kept) == 'string' then
    -- El fitxer pot acabar amb un salt de línia de quan una persona el va escriure a mà; el que compta són els caràcters.
    kept = kept:gsub('%s+$', '')
    if #kept >= 40 then return kept end
  end
  local fresh = crypto.b64(crypto.random(kKeyBytes), { url = true, pad = false })
  -- **`fs.write` torna el nombre de bytes i no `true`** (1.2.0, i era el forat pel qual la clau no es quedava): comparar-ho
  -- amb `true` era dir «no s'ha pogut desar» amb els quaranta-tres caràcters ja al disc, que és el que va veure l'amo a
  -- l'emulador. La comprovació és la mateixa que la del client de la càmera (`cameras`, docs/47), i no una segona manera de
  -- dir el mateix (docs/30, docs/70).
  local written, why = fs.write(path, fresh)
  if type(written) ~= 'number' or written <= 0 then
    say('the key could not be kept: ' .. why_of(why) .. ' (it will be a new one next time)')
  else
    say('a new key was made and kept')
  end
  return fresh
end

-- **El port 443**, que és el del HTTPS: el certificat és de la placa —autosignat i fet al primer arrencada— i la seva petjada
-- surt aquí perquè una persona la pugui comparar la primera vegada (docs/47).
local kPort = 443
-- **El servei amb què s'anuncia**: el mateix nom que es diu a la xarxa i el que una altra placa busca per catalogar-la. La
-- clau **no hi és i no hi serà** (docs/47).
local kService = '_lunokcam'

local key = the_key()

-- **La xarxa**: la que la placa ja té desada (la de la provisió o la que l'app `wifi` va apuntar). Si no puja, es torna a
-- provar amb espera creixent, perquè una càmera endollada en un racó ha d'acabar dient on és ella sola (docs/47).
local function connect()
  -- **La clau de la wifi del panell** (1.0.19): els botons de la barra són tallafocs i una app sense administrador només
  -- pregunta; aquesta en demana l'administrador perquè **una càmera endollada en un racó no té ningú que li obri la porta**, i
  -- el que fa és obrir-la ella i dir-ho pel consola (docs/30, docs/40, docs/47).
  if cfg.wifi() ~= true then
    local ok, why = cfg.wifi(true)
    if ok ~= true then
      say('the wifi key could not be opened: ' .. why_of(why))
      return false
    end
    say('the wifi key was off and it is on now')
  end
  local wait = 5000
  -- **Una placa sense cap xarxa desada ho diu abans de gastar dos minuts i mig** (0.1.3): la volta per la llista d'una placa que
  -- no en té cap no pot acabar bé, i el que necessita la persona és la comanda, no cinc intents. És el cas d'una placa a la qual
  -- s'ha esborrat la memòria en gravar-la (docs/47, docs/50).
  if net.provisioned() ~= true then
    say('this board has no network stored: give it one with `wifi add <name> <key>` (or the wifi app) and it will come up by itself')
  end
  for attempt = 1, 5 do
    if net.status() ~= 'up' then
      -- **`connect_stored` torna una promesa i s'ha d'esperar** (0.1.3, i és el que deixava aquesta placa sense xarxa): aquí hi
      -- havia `local ok, why = net.connect_stored(wait)`, que no espera res —`ok` era la promesa i no el resultat, o sigui que la
      -- comparació amb `true` sempre fallava i el motiu sempre era `nil`—, i a sobre deixava una promesa penjada al lloc de la
      -- xarxa de l'app, que és un sol lloc (docs/30 §promeses). Amb `await` dins del `pcall`, com a `cameras`: un error arriba com
      -- a llançament i la segona resposta és el motiu de debò (`E_NONET`, `E_TIMEOUT`, `E_UNSUPPORTED`…) (docs/30, docs/50).
      local ok, why = pcall(function() return net.connect_stored(wait):await() end)
      if ok ~= true then
        say('the network did not come up (' .. tostring(attempt) .. '): ' .. code_of(why))
        sys.delay(wait):await()
        wait = wait * 2
      end
    end
    if net.status() == 'up' then return true end
    sys.delay(200):await()
  end
  return net.status() == 'up'
end

if not connect() then
  say('there is no network: nothing to announce and nobody to answer')
  return
end

-- **El servidor, després de la xarxa i no abans** (1.1.3): el certificat es fa al primer arrencada i porta **l'adreça de la
-- placa** a la llista de noms; si el servidor arrenca abans que la wifi estigui dreta, el certificat es fa sense adreça i
-- `https://192.168.x.y/` queda com un desajust de nom per sempre més. A més, una 443 que escolta sense xarxa no serveix a ningú.
-- I on es desa la clau: si una persona fa `/rotate_key/`, el nucli ha d'escriure la clau nova al mateix fitxer d'on aquesta app
-- la llegeix, o el reinici següent tornaria la vella (docs/47).
-- **El sensor, obert d'hora i abans que res** (1.1.6, docs/47): el driver li demana a la RAM interna un coixí de DMA contigu, i
-- el TLS d'una visita el deixa el heap a trossos. Obrir-lo aquí, amb el heap sencer, és el que fa el fabricant a la seva pròpia
-- firmware (obre la càmera abans de la wifi). Si falla es diu i es segueix: el servei respon `/status/` i ho tornarà a provar.
local opened, why_not = camera.begin({})
if opened then
  say('the sensor is open at ' .. tostring(camera.status().size) .. ', quality ' .. tostring(camera.status().quality))
else
  say('the sensor does not open: ' .. why_of(why_not))
end

local server, refused = web.start({ port = kPort, key = key, path = fs.data(kKeyFile) })
if server == nil then
  say('the server did not start: ' .. why_of(refused))
  return
end

local address = net.ip() or '?'
mdns.start(the_name)
-- **I la petjada del certificat, que és el que deixa fixar-lo** (1.1.7, docs/47): el que viatja en un TXT ho llegeix tota la
-- xarxa, i una petjada és pública —el que no hi pot anar mai és la clau—. Amb això, una altra placa que trobi aquesta càmera pot
-- comparar el certificat que li donen amb el que aquesta diu que és, i fixar-lo, en lloc de saltar-se'n la comprovació.
mdns.service(kService, '_tcp', kPort, {
  kind = 'camera',
  name = the_name,
  board = sys.board,
  ver = sys.version,
  tls = '1',
  path = '/take_picture/',
  shot = tostring(camera.status().size),
  cert = server.fingerprint or '',
})

-- **La clau i la URL, pel consola** (l'amo: *«Al iniciar l'app s'ha de mostrar la key que s'ha d'usar a la url»*): aquesta placa
-- no té cap pantalla i el consola és l'única manera de llegir-les (docs/47).
say('name   ' .. the_name .. '.local')
say('ip     ' .. tostring(address))
say('key    ' .. key)
say('url    https://' .. the_name .. '.local/take_picture/?key=' .. key)
if server.fingerprint ~= nil and server.fingerprint ~= '' then say('cert   ' .. server.fingerprint) end
say('the camera sleeps after ' .. tostring(camera.status().idle_ms // 1000) ..
    ' s without being asked (change it with `cfg camera idle [0|30|60|120|300]`, 0 is never)')

-- **El final, quan l'app se'n va**: el servidor, l'anunci i el sensor. Una placa que marxa amb la càmera encesa és una cel·la de
-- 270 mAh buidant-se en un calaix (docs/47, docs/75).
function on_close()
  web.stop()
  mdns.stop()
  camera.sleep()
end

-- **El bucle**: el torn de l'app és qui contesta les rutes que l'app mateixa hagi pres (`web.route`), i el sensor s'adorm sol
-- quan fa estona que no el demana ningú. Cent mil·lisegons és prou fi per a una pàgina i no costa res a la cel·la (docs/47).
while true do
  web.poll()
  sys.delay(100):await()
end
