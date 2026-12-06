-- elise: **Para Elisa, amb tons** (0.200.77).
--
-- L'amo: *«fes una app que toqui Para elisa amb tons... hi havía un exemple antic en QBasic fa anys que ho feia»*. The theme of the piece
-- —Beethoven, 1810, i per tant de domini públic— és una melodia d'una sola veu amb la mà esquerra intercalada, que és exactament el que
-- aquells programes de QBasic feien amb un `PLAY` darrere l'altre: **una nota alhora i prou**. Aquí la llista és meva, escrita a partir de
-- la partitura, i el que la fa sonar és `a2dp.tone`.
--
--   run elise          la toca una vegada i es queda escoltant (Enter o `p` la torna a tocar)
--   run elise -2       la toca dues vegades seguides i s'acaba
--   run elise -f       una mica més de pressa, `-s` una mica més a poc a poc
--
-- **Es queda escoltant després de tocar-la** perquè el que una persona vol sentir quan acaba és si la torna a fer, i el que la para és una
-- línia buida o `stop`, com a `tones` (docs/30, docs/40).
local function say(text) console.print('elise: ' .. tostring(text)) end

local function why_of(reason)
  if type(reason) == 'table' then return reason.message or reason.code or 'it did not say why' end
  return tostring(reason)
end

-- **Una placa sense font de so ho diu i s'ha acabat** (docs/30, docs/50).
if a2dp == nil then
  say('this board cannot send sound: it has no A2DP source')
  return
end

-- **El ganxo abans del primer `await`**: un cop el cos s'atura a esperar, el final del fitxer no s'executa mai més (docs/30, docs/45).
function on_close() a2dp.silence() end

-- **Un setzè a 150 ms** és el pols de la peça a un «poco moto» còmode; els temps de cada nota van en aquesta unitat i el tempo es mou
-- amb `-f` i `-s` (docs/30).
local kSixteenthMs = 150
-- **El forat entre dues notes**: una nota que dura tot el seu temps i la següent que hi entra a sobre sonen com una de sola (docs/30).
local kSounded = 0.9

-- **El nom d'una nota, en hertzs**: `a4` és el 440 i d'aquí surten les dotze de l'escala (docs/30).
local kSemitone = { c = 0, d = 2, e = 4, f = 5, g = 7, a = 9, b = 11 }
local function hertz_of_note(name)
  local letter, accidental, octave = name:match('^([a-gA-G])([#b]?)(%-?%d+)$')
  if letter == nil then return nil end
  local midi = 12 * (tonumber(octave) + 1) + kSemitone[letter:lower()]
  if accidental == '#' then midi = midi + 1 end
  if accidental == 'b' then midi = midi - 1 end
  return 440 * 2 ^ ((midi - 69) / 12)
end

-- **La melodia viu en un fitxer i no aquí** (0.200.77): `res/tune.txt` és la mateixa dada que llegeix `bt play elise` del prompt, o sigui
-- que hi ha una sola còpia i les dues portes no es poden desincronitzar. Cada fila és `<nota> <setzens>`, i la mà esquerra hi és
-- intercalada com en la reducció que tothom recorda —la de l'inici, la que es pot tocar amb un sol dit— (docs/30, docs/50).
local kTuneFile = '/apps/elise/res/tune.txt'

-- **El que no es pot llegir ho diu** i l'app s'acaba: una melodia que no hi és no és una melodia en silenci (docs/30, docs/40).
local function read_the_tune()
  local text, why = fs.read(kTuneFile)
  if text == nil then
    say('there is no tune at ' .. kTuneFile .. ': ' .. why_of(why))
    return nil
  end
  local tune = {}
  for line in text:gmatch('[^\r\n]+') do
    if line:sub(1, 1) ~= '#' then
      local name, sixteenths = line:match('^%s*(%S+)%s+(%d+)')
      if name ~= nil then tune[#tune + 1] = { name, tonumber(sixteenths) } end
    end
  end
  if #tune == 0 then
    say('the tune at ' .. kTuneFile .. ' has no note this app can read')
    return nil
  end
  return tune
end


-- **El que la persona ha escrit**, que és la resta de la línia del `run` (docs/30, docs/40).
local flags = (app.args ~= nil and app.args.flags ~= nil) and tostring(app.args.flags) or ''
local times = 0
local tempo = 1.0
for word in flags:gmatch('%S+') do
  local bare = word:gsub('^%-', '')
  local n = tonumber(bare)
  if n ~= nil and n > 0 then
    times = math.floor(n)
  elseif bare == 'f' then
    tempo = 0.75
  elseif bare == 's' then
    tempo = 1.3
  end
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

-- **Sense altaveu no hi ha res a fer sonar** (docs/30, docs/50).
if not a2dp.connected() then
  say('no speaker is with us: run speaker first, or speaker -aa:bb:cc:dd:ee:ff')
  return
end

-- **Una passada de la melodia**, i torna cert si s'ha acabat sencera: un to que la pila refusa és una negativa amb el seu motiu i no una
-- nota que s'ha de saltar en silenci (docs/30, docs/50).
local function play(the_tune)
  for _, one in ipairs(the_tune) do
    local name, sixteenths = one[1], one[2]
    local hz = hertz_of_note(name)
    if hz ~= nil then
      local ms = math.floor(sixteenths * kSixteenthMs * tempo)
      local ok, reason = a2dp.tone(math.floor(hz + 0.5), math.floor(ms * kSounded))
      if not ok then
        say('it stopped: ' .. why_of(reason))
        return false
      end
      sys.delay(ms):await()
    end
  end
  a2dp.silence()
  return true
end

-- **La melodia, llegida del fitxer una vegada**: la mateixa que toca `bt play elise` (docs/30, docs/50).
local kTune = read_the_tune()
if kTune == nil then return end

local plays = (times > 0) and times or 1
for i = 1, plays do
  if not play(kTune) then return end
  if i < plays then sys.delay(400):await() end
end
if times > 0 then
  say('that was it')
  return
end

-- **I si no s'ha dit quantes vegades, la persona té la consola**: Enter o `p` la torna a tocar, i qualsevol altra cosa acaba l'app —i el
-- so amb ella, perquè qui el fa sonar ja no hi és— (docs/30, docs/50).
say('write p to play it again, or stop')
while true do
  local line = console.read_line():await()
  if line == nil then break end
  local word = (line:match('^%s*(.-)%s*$') or ''):lower()
  if word == 'stop' or word == 'quit' or word == 'q' then break end
  if word ~= '' and word ~= 'p' and word ~= 'play' and word ~= 'again' then break end
  if not play(kTune) then break end
end
a2dp.silence()
