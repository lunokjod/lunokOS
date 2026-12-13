-- elise: **Für Elise, with tones** (0.200.77).
--
-- The owner: *«make an app that plays Für Elise with tones... there was an old QBasic example years ago that did it»*. The theme of the piece
-- —Beethoven, 1810, and therefore public domain— is a melody of a single voice with the left hand interleaved, which is exactly what
-- those QBasic programs did with one `PLAY` after another: **one note at a time and that is it**. Here the list is mine, written from
-- the score, and what makes it sound is `a2dp.tone`.
--
--   run elise          plays it once and stays listening (Enter or `p` plays it again)
--   run elise -2       plays it twice in a row and ends
--   run elise -f       a little faster, `-s` a little slower
--
-- **It stays listening after playing it** because what a person wants to hear when it ends is whether it plays it again, and what stops it is an
-- empty line or `stop`, as in `tones` (docs/30, docs/40).
local function say(text) console.print('elise: ' .. tostring(text)) end

local function why_of(reason)
  if type(reason) == 'table' then return reason.message or reason.code or 'it did not say why' end
  return tostring(reason)
end

-- **A board with no sound source says so and that is the end** (docs/30, docs/50).
if a2dp == nil then
  say('this board cannot send sound: it has no A2DP source')
  return
end

-- **The hook before the first `await`**: once the body stops to wait, the end of the file never runs again (docs/30, docs/45).
function on_close() a2dp.silence() end

-- **A sixteenth at 150 ms** is the pulse of the piece at a comfortable «poco moto»; the times of each note go in this unit and the tempo moves
-- with `-f` and `-s` (docs/30).
local kSixteenthMs = 150
-- **The gap between two notes**: a note that lasts its whole time and the next one that comes over it sound like a single one (docs/30).
local kSounded = 0.9

-- **The name of a note, in hertz**: `a4` is 440 and from there come the twelve of the scale (docs/30).
local kSemitone = { c = 0, d = 2, e = 4, f = 5, g = 7, a = 9, b = 11 }
local function hertz_of_note(name)
  local letter, accidental, octave = name:match('^([a-gA-G])([#b]?)(%-?%d+)$')
  if letter == nil then return nil end
  local midi = 12 * (tonumber(octave) + 1) + kSemitone[letter:lower()]
  if accidental == '#' then midi = midi + 1 end
  if accidental == 'b' then midi = midi - 1 end
  return 440 * 2 ^ ((midi - 69) / 12)
end

-- **The melody lives in a file and not here** (0.200.77): `res/tune.txt` is the same data that `bt play elise` from the prompt reads, that is
-- there is a single copy and the two doors cannot get out of sync. Each row is `<note> <sixteenths>`, and the left hand is there
-- interleaved as in the reduction everybody remembers —the one of the beginning, the one that can be played with a single finger— (docs/30, docs/50).
local kTuneFile = '/apps/elise/res/tune.txt'

-- **What cannot be read says so** and the app ends: a melody that is not there is not a melody in silence (docs/30, docs/40).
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


-- **What the person has written**, which is the rest of the `run` line (docs/30, docs/40).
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

-- **The source, if it is not there yet, is asked for by the app** (0.200.77): `bt on` from the prompt leaves the stack on but a board with little memory
-- may prefer that the app asks for it, and opening it twice does nothing (docs/30, docs/50).
if not a2dp.on() then
  local ok, reason = a2dp.start()
  if not ok then
    say('the source did not come up: ' .. why_of(reason))
    return
  end
end

-- **Without a speaker there is nothing to play** (docs/30, docs/50).
if not a2dp.connected() then
  say('no speaker is with us: run speaker first, or speaker -aa:bb:cc:dd:ee:ff')
  return
end

-- **One pass of the melody**, and it returns true if it has finished whole: a tone that the stack refuses is a refusal with its reason and not a
-- note to be skipped in silence (docs/30, docs/50).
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

-- **The melody, read from the file once**: the same one that `bt play elise` plays (docs/30, docs/50).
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

-- **And if it was not said how many times, the person has the console**: Enter or `p` plays it again, and anything else ends the app —and the
-- sound with it, because whoever makes it play is no longer there— (docs/30, docs/50).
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
