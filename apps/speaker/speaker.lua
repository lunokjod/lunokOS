-- speaker: **trobar un altaveu i lligar-s'hi, des del prompt i sense pàgina** (0.200.75).
--
-- Aquesta app és la meitat que fa servir l'API d'A2DP que només té aquesta banda: la ràdio d'aquest xip amb Bluedroid en lloc de
-- NimBLE. No dibuixa res —l'ATOM Lite no té vidre i el que una persona llegeix és el port— i, com que no té pàgina, no té cap
-- forma a recordar: no demana sessió `state` (docs/30, docs/45).
--
-- **La gramàtica és la d'un guió** (l'amo: *«en aquesta app per shell (sense UI) hem de poder emparellar l'altaveu/cascs»*):
--
--   run speaker                       mira qui hi ha i ho ensenya, sense lligar-se a res
--   run speaker -2                    es lliga al segon de la llista
--   run speaker -saló                 es lliga a l'aparell que es diu així
--   run speaker -aa:bb:cc:dd:ee:ff    es lliga a aquesta adreça, sense explorar
--
-- I el que torna cada crida quan no pot és una taula `{ code, message }`: el que una persona ha de llegir és el `message`, i el
-- `code` és el que un guió mira (docs/30, docs/40 §1).
local function say(text) console.print('speaker: ' .. tostring(text)) end

local function why_of(reason)
  if type(reason) == 'table' then return reason.message or reason.code or 'it did not say why' end
  return tostring(reason)
end

-- **Una placa sense la font de so ho diu i s'ha acabat**: la taula `a2dp` no existeix a les altres bandes, i això és el que aquesta
-- comprovació mira —no una crida que falla— (docs/30, docs/50).
if a2dp == nil then
  say('this board cannot send sound: it has no A2DP source')
  return
end

-- **El que la persona ha escrit**, que arriba com `app.args.flags`: la resta de la línia del `run`, amb el guió al davant
-- (docs/30, docs/40).
local flags = (app.args ~= nil and app.args.flags ~= nil) and tostring(app.args.flags) or ''
local wanted = flags:match('^%s*%-%s*(.-)%s*$') or ''

-- **Encendre la font primer**: explorar en una pila apagada és una crida que no pot funcionar. I si ja és encesa no es torna a
-- encendre, perquè encendre el que ja corre no és el que ningú vol (docs/30, docs/50).
if not a2dp.on() then
  local ok, reason = a2dp.start()
  if not ok then
    say('the source did not come up: ' .. why_of(reason))
    return
  end
  say('the source is up')
end

-- **Una adreça, sense explorar**: el que un guió repeteix quan ja sap on va, i estalvia els cinc segons de l'aire (docs/30).
local function looks_like_an_address(text)
  local digits = 0
  for _ in text:gmatch('%x') do digits = digits + 1 end
  return digits == 12 and text:find('^[%x:%-%.]+$') ~= nil
end

local function link_to(what)
  local ok, reason = a2dp.connect(what)
  if not ok then
    say('it did not answer: ' .. why_of(reason))
    return false
  end
  say('linking to ' .. tostring(what))
  return true
end

if wanted ~= '' and looks_like_an_address(wanted) then
  link_to(wanted)
  return
end

-- **L'exploració dura i s'ha d'esperar**: `a2dp.scan` torna de seguida perquè el torn no es pot quedar cinc segons, i el que fa
-- aquesta app és esperar mirant l'estat —que és el que faria una pàgina amb un dibuix que gira— (docs/30, docs/50).
say('looking around for five seconds...')
local started, reason = a2dp.scan(5000)
if not started then
  say('the inquiry did not start: ' .. why_of(reason))
  return
end
for _ = 1, 60 do
  if a2dp.state() ~= 'searching' then break end
  sys.delay(200):await()
end

local found = a2dp.devices()
if #found == 0 then
  say('nothing answered (the speaker has to be on, and not linked to something else)')
  return
end
say(#found .. ' device(s):')
for i, one in ipairs(found) do
  say(string.format('  %d. %-24s %s  %d dBm', i, (one.name ~= '' and one.name or '(no name)'), one.address,
                    one.rssi))
end

if wanted == '' then
  say('run speaker -<n> or run speaker -<address> to link to one')
  return
end

-- **El número de la llista** —el que una persona ha comptat al port— **o el nom**, que és el que recorda i no l'adreça: les dues
-- coses passen per la mateixa porta, i quina és ho diu el que s'ha escrit (docs/30).
local index = tonumber(wanted)
link_to(index ~= nil and index or wanted)
