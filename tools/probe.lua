-- **La bateria de la porta d'automatització** (0.200.5): totes les proves del control remot, en dues passades, perquè una
-- gravació de la flash i dues comandes ho han de dir tot (docs/30, docs/70).
--
--   run moonlight          -- l'app que es vol mirar, sense `&` per provar la porta de dins
--   !!lua /sd/probe.lua    -- primera passada: l'arbre, els senyals, el gest, el dial
--   !!lua /sd/probe.lua    -- segona passada: la pàgina que el toc ha canviat, que passa un torn després
--
-- El veredicte queda a `/sd/probe.txt` i es diu per la consola de l'app.

local report = '/sd/probe.txt'
local say = {}
local failed = 0
local phase_two = nil

local before = fs.read(report)
if type(before) == 'string' then
  for line in before:gmatch('[^\r\n]+') do
    local one, two = line:match('^PHASE (%d+) n=(%d+)')
    if one == '1' then phase_two = 1 end
    if one == '2' then phase_two = tonumber(two) end
    if line:match('^FAIL ') then failed = failed + 1 end
    if line:match('^PASS ') or line:match('^FAIL ') then say[#say + 1] = line end
  end
end

local function check(name, ok, extra)
  local line = (ok and 'PASS ' or 'FAIL ') .. name .. (extra ~= nil and ('  ' .. tostring(extra)) or '')
  say[#say + 1] = line
  if not ok then failed = failed + 1 end
  print(line)
end

if phase_two ~= nil then
  -- **Les passades següents**: cada línia és un torn de veritat de l'app, i n'hi ha dos perquè dues coses passen «al torn
  -- següent»: el gest que la primera passada ha posat a la cua, i la pàgina que el toc de la segona demana.
  if phase_two == 1 then
    -- La segona passada prem la fila, i prou: **l'app ha de poder sentir-la al seu torn** (el gest de la primera encara és a
    -- la cua i el seu `asked = 'scroll'` s'emportaria el `'detail'`, que és una sola ranura).
    local row = nil
    for _, c in ipairs(ui.tree()) do
      if c.kind == 'entry' and c.control ~= nil and c.x ~= nil then row = c break end
    end
    if row == nil then
      check('a row to open', false, 'this page has no entry')
      say[#say + 1] = 'PHASE 2 n=0'
    else
      local opened = ui.tap(row.x + 8, row.y + 8)
      check('tap on a row', opened ~= nil, opened and opened.kind)
      say[#say + 1] = 'PHASE 2 n=' .. #ui.tree()
    end
    fs.write(report, table.concat(say, '\n') .. '\n')
    return
  end
  -- **La tercera**: el torn que el toc ha demanat.
  local now = #ui.tree()
  check('the card opened', now ~= phase_two, phase_two .. ' -> ' .. now)
  local verdict = (failed == 0) and 'ALL PASS' or (failed .. ' FAILED')
  print(verdict)
  say[#say + 1] = verdict
  fs.write(report, table.concat(say, '\n') .. '\n')
  return
end

-- **Primera passada.**
local tree = ui.tree()
check('tree is a table', type(tree) == 'table')
check('tree has controls', type(tree) == 'table' and #tree > 0, type(tree) == 'table' and #tree or 0)
local first = tree and tree[1]
check('the first is the view', first ~= nil and first.kind ~= nil and first.w ~= nil, first and first.kind)
local kinds, clickable = {}, {}
for _, c in ipairs(tree or {}) do
  kinds[c.kind] = (kinds[c.kind] or 0) + 1
  if c.control ~= nil and c.control.on_click ~= nil and c.x ~= nil then clickable[#clickable + 1] = c end
end
local how = {}
for k, n in pairs(kinds) do how[#how + 1] = k .. ' ' .. n end
check('kinds are named', true, table.concat(how, ', '))

local target = clickable[1]
if target == nil then
  check('a control that answers a click', false, 'this page has none')
else
  local n0 = #ui.tree()
  check('poke press', ui.poke(target.control, 'press') == true)
  check('poke release', ui.poke(target.control, 'release') == true)
  check('press changes nothing by itself', #ui.tree() == n0, n0)
  check('poke refuses a word it does not know', ui.poke(target.control, 'nonsense') == nil)
  local hit = ui.tap(target.x + 4, target.y + 4)
  check('tap found a control', hit ~= nil, hit and hit.kind)
end

-- El que no depèn de cap torn.
check('swipe walks', ui.swipe(0, -200) == true)
check('swipe back', ui.swipe(0, 200) == true)
local keys = button.list() or {}
check('this board has keys', #keys > 0, #keys)
if #keys > 0 then
  local some = nil
  for _, k in ipairs(keys) do
    if k.spot == 'down' or k.spot == 'centre' then some = k break end
  end
  check('a key of the dial', some ~= nil, some and (some.spot or some.face))
  if some ~= nil then check('pressing it', ui.key(some.spot) == true) end
end
local caps = ui.caps()
check('the view has a size', caps ~= nil and (caps.width or 0) > 0,
      caps and (tostring(caps.width) .. 'x' .. tostring(caps.height)))

-- **El toc de la fila no es fa aquí** (0.200.5, i era el que fallava): el gest que aquesta passada posa a la cua el llegeix
-- l'app **al seu torn**, i allà el seu `asked = 'scroll'` s'emporta el `'detail'` d'un toc fet en aquest mateix chunk. El toc va
-- a la passada següent, quan l'app ja ha digerit el gest (docs/30).
local row = nil
for _, c in ipairs(ui.tree()) do
  if c.kind == 'entry' and c.control ~= nil and c.x ~= nil then row = c break end
end
if row == nil then check('a row to open', false, 'this page has no entry') end
say[#say + 1] = 'PHASE 1 n=1'
say[#say + 1] = 'first pass done, run me again'
fs.write(report, table.concat(say, '\n') .. '\n')
