-- tones: **making the speaker on the other side of the air sound, from the prompt** (0.200.75).
--
-- The owner: *«Make another app that generates tones, I want to be able to create them from the command line, when the app stops
-- it has to stop sending.»* So this is a script tool: the list of tones is the line of the `run`, and the sound stops by itself when the app is not
-- there. Since it has no page, it does not ask for a `state` session (docs/30, docs/45).
--
--   run tones -440 2000           440 Hz for two seconds, and the app stays listening
--   run tones -440 2000 660 200    a small tune
--   run tones -c5 200 e5 200 g5    the names of the notes also go in (`c#5` sharp, `eb5` flat)
--   run tones -440                 sounds until a person writes `stop`
--
-- **It stays listening on purpose**: the line of the `run` is forty-seven characters and a long tune does not fit, so what
-- does not fit is said afterwards, one line after the other, and `stop` or an empty line end the app. **And while there is no
-- tune sounding it sends nothing**: the sound buffer goes in silence (docs/30, docs/50).
--
-- **And the rest does not depend on this app**: if the app dies, if it is killed or if the page goes away, the kernel silences the tone (`kernel::a2dp`
-- `poll`). This app also silences it at `on_close`, but it is not the only net (docs/30, docs/50).
local function say(text) console.print('tones: ' .. tostring(text)) end

local function why_of(reason)
  if type(reason) == 'table' then return reason.message or reason.code or 'it did not say why' end
  return tostring(reason)
end

-- **A board with no sound source says so and that is that** (docs/30, docs/50).
if a2dp == nil then
  say('this board cannot send sound: it has no A2DP source')
  return
end

-- **The hook is declared before the first `await`**: once the body of the app stops to wait for a tone or a line, the end of the
-- file never runs again, and an `on_close` that does not exist is a tone that survives the app (docs/30, docs/45). It is short and it
-- cannot wait: it is called between turns.
function on_close() a2dp.silence() end

-- **The gap between two tones**: two equal tones one after the other with no gap are one, and a tune that cannot be heard in it is not a
-- tune (docs/30).
local kGap = 40
-- **With no `ms` the tone does not end by itself**, and who stops it is a person (docs/30).
local kForever = 0

-- **The name of a note, in hertzs**: `a4` is 440 and from there come the twelve of the scale. The figure at the back is the octave, and
-- the sharp or the flat go in the middle —`c#5`, `eb5`—, which is how they are written on paper (docs/30).
local kSemitone = { c = 0, d = 2, e = 4, f = 5, g = 7, a = 9, b = 11 }
local function hertz_of_note(name)
  local letter, accidental, octave = name:match('^([a-gA-G])([#b]?)(%-?%d+)$')
  if letter == nil then return nil end
  local midi = 12 * (tonumber(octave) + 1) + kSemitone[letter:lower()]
  if accidental == '#' then midi = midi + 1 end
  if accidental == 'b' then midi = midi - 1 end
  return 440 * 2 ^ ((midi - 69) / 12)
end

-- **What the person has written, in a list of numbers**: hertzs or note names, and the dash in front is not a negative sign
-- (docs/30). **And every number is whole**: a note name gives hertzs with decimals —`c5` is 523,25— and `a2dp.tone` asks for a whole number,
-- so it is rounded here and not at every call (docs/30).
--
-- **And the line is read whole or it is not read**: a word that is neither a number nor a note makes nothing sound instead of
-- playing what could be understood —`-xA 100` sounded a 100 Hz tone for ever when the 100 was a time, and that is worse than
-- a refusal— (docs/30, docs/40 §1).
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

-- **A list of tones, two by two**: the frequency and how long. It returns **true** if the list has finished whole —and then
-- the sound is already in silence— and **false** if it has stayed sounding, which is the case of the tone with no time (docs/30).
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
  -- **And the last tone has already ended by itself**: the explicit silence is what makes the gap at the end not depend on a clock.
  a2dp.silence()
  return true
end

-- **The source, if it is not there yet, is asked for by the app** (0.200.77): `bt on` of the prompt leaves the stack on but a board with little memory
-- may prefer that the app be the one to ask for it, and opening it twice does nothing (docs/30, docs/50).
if not a2dp.on() then
  local ok, reason = a2dp.start()
  if not ok then
    say('the source did not come up: ' .. why_of(reason))
    return
  end
end

-- **With no speaker there is nothing to sound**, and that is not an error of the app: it is what the person has to know before looking
-- for why nothing is heard (docs/30, docs/50).
if not a2dp.connected() then
  say('no speaker is with us: run speaker first, or speaker -aa:bb:cc:dd:ee:ff')
  return
end

-- **What the person has written at the `run`**, which is the rest of the line and is not split: forty-seven characters, so a
-- long tune is said in more than one line —and that is why this app **stays listening** instead of leaving— (docs/30, docs/40).
local flags = (app.args ~= nil and app.args.flags ~= nil) and tostring(app.args.flags) or ''
local sequence = the_sequence_of(flags)
if #sequence == 0 then
  say('nothing to play: write hertzs and milliseconds, like -440 2000, or the name of a note, like -a4 500')
  return
end

-- **The next tune, or nothing**: `nil` means the person has said enough —an empty line, `stop` or `quit`— and a line that is not
-- understood is said and waited for again, without repeating what was already sounding (0.200.75, found trying it with a fake speaker).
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

-- **Every line is a tune and the console is the person's** (the owner: *«when the app stops it has to stop sending»*): `stop`, an empty
-- line or `quit` end the app —and the sound with it—, and anything else that has numbers or note names is what sounds next.
-- The system's three ESCs also end it, and `on_close` silences the tone (docs/30, docs/50).
while true do
  if play(sequence) then say('write another tune, or stop') end
  local next_sequence = the_next_tune()
  if next_sequence == nil then break end
  sequence = next_sequence
end
a2dp.silence()
