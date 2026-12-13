-- speaker: **finding a speaker and linking to it, from the prompt and with no page** (0.200.75).
--
-- This app is the half that uses the A2DP API that only this side has: the radio of this chip with Bluedroid instead of
-- NimBLE. It draws nothing —the ATOM Lite has no glass and what a person reads is the port— and, since it has no page, it has no
-- shape to remember: it does not ask for a `state` session (docs/30, docs/45).
--
-- **The grammar is a script's** (the owner: *«in this shell app (no UI) we have to be able to pair the speaker/headphones»*):
--
--   run speaker                       looks at who is there and shows it, without linking to anything
--   run speaker -2                    links to the second of the list
--   run speaker -saló                 links to the device whose name is that
--   run speaker -aa:bb:cc:dd:ee:ff    links to that address, without scanning
--
-- And what every call returns when it cannot is a `{ code, message }` table: what a person has to read is the `message`, and the
-- `code` is what a script looks at (docs/30, docs/40 §1).
local function say(text) console.print('speaker: ' .. tostring(text)) end

local function why_of(reason)
  if type(reason) == 'table' then return reason.message or reason.code or 'it did not say why' end
  return tostring(reason)
end

-- **A board with no sound source says so and that is that**: the `a2dp` table does not exist on the other sides, and that is what this
-- check looks at —not a call that fails— (docs/30, docs/50).
if a2dp == nil then
  say('this board cannot send sound: it has no A2DP source')
  return
end

-- **What the person has written**, which arrives as `app.args.flags`: the rest of the `run` line, with the dash in front
-- (docs/30, docs/40).
local flags = (app.args ~= nil and app.args.flags ~= nil) and tostring(app.args.flags) or ''
local wanted = flags:match('^%s*%-%s*(.-)%s*$') or ''

-- **Turn the source on first**: scanning on a stack that is off is a call that cannot work. And if it is already on it is not turned
-- on again, because turning on what already runs is not what anybody wants (docs/30, docs/50).
if not a2dp.on() then
  local ok, reason = a2dp.start()
  if not ok then
    say('the source did not come up: ' .. why_of(reason))
    return
  end
  say('the source is up')
end

-- **One address, without scanning**: what a script repeats when it already knows where it is going, and it saves the five seconds of the air (docs/30).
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

-- **The scan lasts and has to be waited for**: `a2dp.scan` comes back at once because the turn cannot stay five seconds, and what this
-- app does is wait looking at the state —which is what a page with a turning drawing would do— (docs/30, docs/50).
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

-- **The number of the list** —what a person has counted in the port— **or the name**, which is what they remember and not the address: both
-- things go through the same door, and which one it is is said by what has been written (docs/30).
local index = tonumber(wanted)
link_to(index ~= nil and index or wanted)
