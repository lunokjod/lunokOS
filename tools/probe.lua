-- **The battery of the automation door** (0.200.5): all the tests of the remote control, in two passes, because one
-- recording of the flash and two commands have to say everything (docs/30, docs/70).
--
--   run moonlight          -- the app to look at, without `&` to try the inner door
--   !!lua /sd/probe.lua    -- first pass: the tree, the signals, the gesture, the dial
--   !!lua /sd/probe.lua    -- second pass: the page the touch has changed, which happens one turn later
--
-- The verdict stays in `/sd/probe.txt` and is said on the console of the app.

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
  -- **The following passes**: every line is a real turn of the app, and there are two because two things happen «on the next
  -- turn»: the gesture the first pass has put in the queue, and the page the touch of the second one asks for.
  if phase_two == 1 then
    -- The second pass presses the row, and that is it: **the app has to be able to hear it on its turn** (the gesture of the first one is still in
    -- the queue and its `asked = 'scroll'` would take away the `'detail'`, which is a single slot).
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
  -- **The third one**: the turn the touch has asked for.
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

-- What does not depend on any turn.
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

-- **The touch of the row is not done here** (0.200.5, and it was what failed): the gesture this pass puts in the queue is read by
-- the app **on its turn**, and there its `asked = 'scroll'` takes away the `'detail'` of a touch made in this same chunk. The touch goes
-- to the next pass, when the app has digested the gesture (docs/30).
local row = nil
for _, c in ipairs(ui.tree()) do
  if c.kind == 'entry' and c.control ~= nil and c.x ~= nil then row = c break end
end
if row == nil then check('a row to open', false, 'this page has no entry') end
say[#say + 1] = 'PHASE 1 n=1'
say[#say + 1] = 'first pass done, run me again'
fs.write(report, table.concat(say, '\n') .. '\n')
