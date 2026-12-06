-- tones: **fer sonar l'altaveu de l'altra banda de l'aire, des del prompt** (0.200.75).
--
-- L'amo: *«Crea unaltra app que generi tons, vull poder-los crear per linia de comandes, al parar l'app s'ha de deixar
-- d'enviar.»* O sigui que això és una eina de guió: la llista de tons és la línia del `run`, i el so s'atura sol quan l'app no
-- hi és. Com que no té pàgina, no demana sessió `state` (docs/30, docs/45).
--
--   run tones -440 2000           440 Hz durant dos segons, i l'app es queda escoltant
--   run tones -440 2000 660 200    una petita melodia
--   run tones -c5 200 e5 200 g5    els noms de les notes també hi entren (`c#5` sostingut, `eb5` bemoll)
--   run tones -440                 sona fins que una persona escrigui `stop`
--
-- **Es queda escoltant a propòsit**: la línia del `run` són quaranta-set caràcters i una melodia llarga no hi cap, o sigui que el
-- que no hi cap es diu després, una línia darrere l'altra, i `stop` o una línia buida acaben l'app. **I mentre no hi hagi cap
-- melodia sonant no envia res**: el buffer del so va en silenci (docs/30, docs/50).
--
-- **I el repòs no depèn d'aquesta app**: si l'app mor, si es mata o si se'n va la pàgina, el nucli calla el to (`kernel::a2dp`
-- `poll`). Aquesta app també el calla a `on_close`, però no és l'única xarxa (docs/30, docs/50).
local function say(text) console.print('tones: ' .. tostring(text)) end

local function why_of(reason)
  if type(reason) == 'table' then return reason.message or reason.code or 'it did not say why' end
  return tostring(reason)
end

-- **Una placa sense la font de so ho diu i s'ha acabat** (docs/30, docs/50).
if a2dp == nil then
  say('this board cannot send sound: it has no A2DP source')
  return
end

-- **El ganxo es declara abans del primer `await`**: un cop el cos de l'app s'atura a esperar un to o una línia, el final del
-- fitxer no s'executa mai més, i un `on_close` que no existeix és un to que sobreviu a l'app (docs/30, docs/45). És curt i no
-- pot esperar: es crida entre torns.
function on_close() a2dp.silence() end

-- **El forat entre dos tons**: dos tons iguals seguits sense forat són un de sol, i una melodia que no s'hi sent no és una
-- melodia (docs/30).
local kGap = 40
-- **Sense `ms` el to no s'acaba sol**, i qui el para és una persona (docs/30).
local kForever = 0

-- **El nom d'una nota, en hertzs**: `a4` és el 440 i d'aquí surten les dotze de l'escala. La xifra del darrere és l'octava, i
-- el sostingut o el bemoll van al mig —`c#5`, `eb5`—, que és com s'escriuen en un paper (docs/30).
local kSemitone = { c = 0, d = 2, e = 4, f = 5, g = 7, a = 9, b = 11 }
local function hertz_of_note(name)
  local letter, accidental, octave = name:match('^([a-gA-G])([#b]?)(%-?%d+)$')
  if letter == nil then return nil end
  local midi = 12 * (tonumber(octave) + 1) + kSemitone[letter:lower()]
  if accidental == '#' then midi = midi + 1 end
  if accidental == 'b' then midi = midi - 1 end
  return 440 * 2 ^ ((midi - 69) / 12)
end

-- **El que la persona ha escrit, en una llista de números**: hertzs o noms de nota, i el guió del davant no és un signe negatiu
-- (docs/30). **I cada número és enter**: un nom de nota dona hertzs amb decimals —`c5` són 523,25— i `a2dp.tone` demana un enter,
-- o sigui que s'arrodoneix aquí i no a cada crida (docs/30).
--
-- **I la línia es llegeix sencera o no es llegeix**: un mot que no és ni un número ni una nota fa que no es toqui res en lloc de
-- sonar el que s'hagi pogut entendre —`-xA 100` sonava un to de 100 Hz per sempre quan el 100 era un temps, i això és pitjor que
-- una negativa— (docs/30, docs/40 §1).
local function the_sequence_of(text)
  local out = {}
  for word in text:gmatch('%S+') do
    local bare = word:gsub('^%-', '')
    local hz = tonumber(bare)
    if hz == nil then hz = hertz_of_note(bare) end
    if hz == nil then return {} end
    out[#out + 1] = math.floor(hz + 0.5)
  end
  return out
end

-- **Una llista de tons, de dos en dos**: la freqüència i quant de temps. Torna **cert** si la llista s'ha acabat tota —i llavors
-- el so ja és en silenci— i **fals** si s'ha quedat sonant, que és el cas del to sense temps (docs/30).
local function play(items)
  local i = 1
  while i <= #items do
    local note = items[i]
    local ms = items[i + 1]
    if ms == nil then
      local ok, reason = a2dp.tone(note, kForever)
      if not ok then
        say('it did not sound: ' .. why_of(reason))
        return true
      end
      say(string.format('%d Hz, and it goes on: write stop to end it', note))
      return false
    end
    local ok, reason = a2dp.tone(note, ms)
    if not ok then
      say('it did not sound: ' .. why_of(reason))
      return true
    end
    sys.delay(ms + kGap):await()
    i = i + 2
  end
  -- **I el darrer to ja s'ha acabat sol**: el silenci explícit és el que fa que el forat del final no depengui d'un rellotge.
  a2dp.silence()
  return true
end

-- **La font, si encara no hi és, la demana l'app** (0.200.77): `bt on` del prompt deixa la pila encesa però una placa amb poca memòria
-- pot preferir que sigui l'app qui la demani, i obrir-la dues vegades no fa res (docs/30, docs/50).
if not a2dp.on() then
  local ok, reason = a2dp.start()
  if not ok then
    say('the source did not come up: ' .. why_of(reason))
    return
  end
end

-- **Sense altaveu no hi ha res a fer sonar**, i això no és un error de l'app: és el que la persona ha de saber abans de buscar
-- per què no se sent res (docs/30, docs/50).
if not a2dp.connected() then
  say('no speaker is with us: run speaker first, or speaker -aa:bb:cc:dd:ee:ff')
  return
end

-- **El que la persona ha escrit al `run`**, que és la resta de la línia i no es parteix: quaranta-set caràcters, o sigui que una
-- melodia llarga es diu en més d'una línia —i per això aquesta app **es queda escoltant** en lloc de marxar— (docs/30, docs/40).
local flags = (app.args ~= nil and app.args.flags ~= nil) and tostring(app.args.flags) or ''
local sequence = the_sequence_of(flags)
if #sequence == 0 then
  say('nothing to play: write hertzs and milliseconds, like -440 2000, or the name of a note, like -a4 500')
  return
end

-- **La següent melodia, o res**: `nil` vol dir que la persona ha dit que prou —una línia buida, `stop` o `quit`— i una línia que no
-- s'entén es diu i es torna a esperar, sense repetir el que ja sonava (0.200.75, trobat provant-ho amb un altaveu de mentida).
local function the_next_tune()
  while true do
    local line = console.read_line():await()
    if line == nil then return nil end
    local word = line:match('^%s*(.-)%s*$') or ''
    if word == '' or word == 'stop' or word == 'off' or word == 'quit' or word == 'q' then return nil end
    local next_sequence = the_sequence_of(word)
    if #next_sequence > 0 then return next_sequence end
    say('I did not understand "' .. word .. '": write hertzs and milliseconds, like 440 2000')
  end
end

-- **Cada línia és una melodia i la consola és de la persona** (l'amo: *«al parar l'app s'ha de deixar d'enviar»*): `stop`, una línia
-- buida o `quit` acaben l'app —i el so amb ella—, i qualsevol altra cosa que tingui números o noms de nota és el que sona després.
-- Els tres ESC del sistema també l'acaben, i `on_close` calla el to (docs/30, docs/50).
while true do
  if play(sequence) then say('write another tune, or stop') end
  local next_sequence = the_next_tune()
  if next_sequence == nil then break end
  sequence = next_sequence
end
a2dp.silence()
