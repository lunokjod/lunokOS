-- handwrite: the page that teaches the hand band how this person writes, and then tests it.
--   The long version is in README.md.

if hand == nil then
  console.print('handwrite: this build has no hand model')
  return
end

-- A page of training is only worth something with the band of the hand on the glass.
do
  local wanted = nil
  if sys ~= nil and sys.settings ~= nil then
    local settings = sys.settings()
    if settings ~= nil then wanted = settings.keyboard end
  end
  if wanted ~= nil and wanted ~= '' and wanted ~= 'handwrite' then
    console.print('handwrite: the keyboard of this system is ' .. wanted .. ', not handwrite: `cfg keyboard handwrite`')
    return
  end
end

local kMargin = 24
local kGap = 10
local kZone = 'letters'
local kGoal = 3   -- examples that make a letter learned
local kPass = 3   -- right answers that pass a letter

local LETTERS = 'abcdefghijklmnopqrstuvwxyz'
-- Accents written as their byte: the glass paints Latin-1 and this file is UTF-8 (see README.md).
local WORDS = {
  a = 'apple', b = 'ball', c = 'cat', d = 'dog', e = 'egg', f = 'fish', g = 'goat', h = 'hand',
  i = 'ice', j = 'jam', k = 'key', l = 'leg', m = 'moon', n = 'nut', o = 'owl', p = 'pig',
  q = 'queen', r = 'rain', s = 'sun', t = 'tree', u = 'umbrella', v = 'van', w = 'wall', x = 'box',
  y = 'yarn', z = 'zebra',
}

-- The shape of the view, in the session (docs/30).
local kLayout = 'v2'
local kStateBytes = 256
local state_block = nil
local mode = 'learn'
local at = 1
local points, streak, best, right = 0, 0, 0, 0
local tries = 0   -- attempts on the letter that is up: a page that never moves on is a page that looks broken
local touched = false  -- a key was pressed: the loop of the page paints, which is where the page is safe to paint
local kTries = 5  -- attempts before a letter is left for the next round
local queue = {}
local kb = ui.keyboard()
local letter, word, heard, bar, prize, target, discard, skip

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
  block:write(0, kLayout .. '\nat=' .. at .. '\nmode=' .. mode .. '\npoints=' .. points .. '\nbest=' .. best)
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first, now = true, {}
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  return now
end

local function the_letter() return string.sub(LETTERS, at, at) end
local function the_count() return hand.count(kZone, the_letter()) or 0 end

-- What the letter has done: examples while learning, right answers while testing. A model that already has more examples
-- than the goal is a bar that is full and not a bar past its end.
local function the_progress()
  if mode == 'learn' then return math.min(the_count(), kGoal), kGoal end
  return math.min(right, kPass), kPass
end

-- What the person has to do and where the letter is, in one line: the page said nothing about it and the drawing below was
-- the only way to guess.
local said = false   -- the line is a result and not the state of the letter
local function the_help()
  -- Four steps and no long word: twenty-four letters is all that fits a line of this glass at a size a person reads.
  local done, want = the_progress()
  return 'draw below: ' .. done .. ' of ' .. want
end

local function paint()
  letter.text = the_letter()
  letter.scale = 8
  letter.color = 0
  letter.background = 15
  letter.align = 'center'
  letter.valign = 'middle'
  word.text = (WORDS[the_letter()] or '') .. (mode == 'learn' and '  -  teach me' or '  -  which one?')
  word.scale = 4
  word.color = 0
  word.background = 15
  word.align = 'center'
  word.valign = 'middle'
  local done, want = the_progress()
  if not said then
    heard.text = the_help()
    heard.scale = 4
    heard.color = 0
    heard.background = 15
    heard.align = 'center'
    heard.valign = 'middle'
  end
  bar.value = math.max(0, math.min(100, math.floor(done * 100 / math.max(want, 1))))
  prize.text = points .. ' points  -  ' ..
               ((mode == 'learn') and ('15 a letter learned') or ('10 a right')) .. (streak >= 3 and ' (15 in a row)' or '')
  prize.scale = 4
  prize.color = 0
  prize.background = 15
  prize.align = 'center'
  prize.valign = 'middle'
  -- **El que es marca és la línia del resultat**: és l'única que canvia de text d'un traç a l'altre amb una mida distinta —`draw below:
  -- 0 of 3` i `a  again`—, i la seua passada és la que ha de netejar; la lletra i la paraula les pinta el canvi de text del sistema
  -- (docs/30).
  heard:invalidate()
end

-- **La lletra nova es pinta al seu lloc i no al bucle** (`go_on`), perquè el bucle pot arribar-hi un torn més tard; el que el bucle
-- pinta és el resultat d'un traç, que és l'única cosa que canvia mentre la banda té el dibuix.
local function ask_for_a_paint()
  touched = true
end

local function tell_the_band()
  -- The letter being asked for travels in both modes: while testing it is the context a drawing the model cannot read is
  -- kept with (see README.md).
  kb.teach = the_letter()
  kb.learning = (mode == 'learn')
  -- While testing the band recognises and says so; the page decides, so nothing is written anywhere.
  kb.write = (mode == 'learn')
end

local function fill_the_queue()
  queue = {}
  for i = 1, #LETTERS do queue[#queue + 1] = i end
end
fill_the_queue()

-- Learning or testing is the app's call: the examples a letter has decide it.
local function decide_the_mode()
  mode = (the_count() < kGoal) and 'learn' or 'test'
  right = 0
end

local function go_on()
  tries = 0
  if #queue == 0 then fill_the_queue() end
  at = table.remove(queue, 1)
  decide_the_mode()
  console.print('handwrite: ' .. mode .. ' ' .. the_letter() .. ' (' .. the_count() .. '/' .. kGoal .. ' learned)')
  tell_the_band()
  said = false
  -- **La pàgina es renta i es torna a dibuixar ací i no al bucle** (1.1.79): a new letter is a new word in the same box and the old
  -- one was wider, o sigui que el que hi havia sota s'ha de llevar amb el rentat complet; i el bucle del joc pot arribar a este
  -- punt un torn més tard, quan la marca de rentar ja no hi és (docs/30, docs/50).
  ui.clear(15)
  paint()
  ui.present('gc16')
  save_state()
end

-- A letter that costs goes back near the front, so the hard ones come round more often. The queue never holds the letter
-- that is up: a letter put back while it was still in there came out twice in a row.
local function leave_the_queue(one)
  for i = #queue, 1, -1 do
    if queue[i] == one then table.remove(queue, i) end
  end
end

local function bring_it_back()
  leave_the_queue(at)
  table.insert(queue, math.min(#queue + 1, 2), at)
end

local function say_heard(what, good)
  said = true
  heard.text = what .. (good and '  well done!' or '  again')
  heard.scale = 6
  heard.color = 0
  heard.background = 15
  heard.align = 'center'
  heard.valign = 'middle'
end

function layout()
  local now = ui.caps()
  local width = now.width
  local height = now.height
  local big = (height >= 340)
  local line = ui.line_height(1)
  local top = kMargin
  -- **Sis mil·límetres de caixa alta i la seua caixa una mica més alta** (1.1.79): at scale ten the letter filled her own box to the pixel
  -- and the pass that painted it after a letter changed cut it —the `b` of a new round never reached the glass—, o sigui que la
  -- lletra és de huit graons en una caixa de seixanta-quatre (docs/93).
  local letter_h = big and 64 or 40
  letter:resize(width - 2 * kMargin, letter_h)
  letter:place(kMargin, top)
  top = top + letter_h + kGap
  word:resize(width - 2 * kMargin, 4 * line)
  word:place(kMargin, top)
  top = top + 4 * line + kGap
  heard:resize(big and (width - 2 * kMargin) or 0, big and 6 * line or 0)
  heard:place(kMargin, top)
  if big then top = top + 6 * line + kGap end
  bar:resize(width - 2 * kMargin, 26)
  bar:place(kMargin, top)
  top = top + 26 + kGap
  -- Two keys of nine millimetres: a drawing that was not the letter has to be thrown away, and a letter that is not coming
  -- has to be left for the next one. In a view that is too short they take nothing, and the page is the drawing and the bar.
  local key_h = (height >= 480) and 83 or 65
  local key_w = math.floor((width - 2 * kMargin - kGap) / 2)
  if top + key_h > height - 4 * line - kMargin then key_h = 0 end
  if discard ~= nil then
    discard:resize(key_h > 0 and key_w or 0, key_h)
    discard:place(kMargin, top)
  end
  if skip ~= nil then
    skip:resize(key_h > 0 and key_w or 0, key_h)
    skip:place(kMargin + key_w + kGap, top)
  end
  if key_h > 0 then top = top + key_h + kGap end
  prize:resize(width - 2 * kMargin, 4 * line)
  prize:place(kMargin, math.max(top, height - 4 * line - kMargin))
  -- The field the band types into lives outside the page: nobody has to see it.
  target:resize(40, 40)
  target:place(width + 8, 0)
end

function on_resize(width, height)
  -- The band is this page's paper: if something took it down, the page puts it back before laying itself out, because the
  -- height it was given is the one without the band.
  if not kb:visible() then
    kb.target = target
    kb:show('alpha')
  end
  layout()
  ui.clear(15)
  paint()
  ui.present('gld16')
end

letter = ui.label(200, 64)
letter.text = 'a'
letter.scale = 8
letter.color = 0
letter.background = 15
letter.align = 'center'
letter.valign = 'middle'

word = ui.label(200, 40)
word.scale = 4
word.color = 0
word.background = 15
word.align = 'center'
word.valign = 'middle'

heard = ui.label(200, 60)
heard.scale = 6
heard.color = 0
heard.background = 15
heard.align = 'center'
heard.valign = 'middle'

bar = ui.progress(200, 26)
bar.value = 0

prize = ui.label(200, 40)
prize.text = '0 points'
prize.scale = 4
prize.color = 0
prize.background = 15
prize.align = 'center'
prize.valign = 'middle'

discard = ui.button(200, 83)
if discard ~= nil then
  discard.title = 'discard'
  discard.on_click = function()
    -- The drawing was not the letter: it leaves nothing to judge, so it does not cost an attempt.
    kb:clear()
    if tries > 0 then tries = tries - 1 end
    said = false
    ask_for_a_paint()
  end
end

skip = ui.button(200, 83)
if skip ~= nil then
  skip.title = 'next'
  skip.on_click = function()
    -- A letter that is not coming today goes back into the queue and the streak starts again.
    streak = 0
    bring_it_back()
    console.print('handwrite: ' .. the_letter() .. ' left for later')
    go_on()
  end
end

target = ui.textbox(40, 40)
if target == nil then
  console.print('handwrite: no room for the field of the band')
  return
end
target.framed = false
target.clear = false
target.scale = 4
-- The enter of a one-line box takes the band away unless the page says it keeps it: this page is never done with the
-- keyboard, so it says yes and does nothing with the key.
target.on_enter = function(self) return true end
-- The reading of the band: a glyph closed with the letter it read, or nothing at all.
local function a_glyph_was_closed(what)
  if mode ~= 'test' then return end
  tries = tries + 1
  if tries > kTries then
    console.print('handwrite: ' .. the_letter() .. ' needs more practice, next one')
    streak = 0
    go_on()
    tries = 0
    return
  end
  if what == '\0' or what == '' then
    -- The band kept the drawing as a sample of the letter being asked (see README.md): it is not a right answer, but it is
    -- not a loss either — the model has one more example of what the person meant.
    streak = 0
    say_heard('not read: kept it', false)
    ask_for_a_paint()
    return
  end
  if what == the_letter() then
    right = right + 1
    points = points + 10 + ((streak >= 3) and 5 or 0)
    streak = streak + 1
    if streak > best then best = streak end
    say_heard(what, true)
    console.print('handwrite: right ' .. what .. ', ' .. right .. '/' .. kPass)
    if right >= kPass then
      points = points + 25
      console.print('handwrite: ' .. the_letter() .. ' is passed, ' .. points .. ' points')
      go_on()
    else
      ask_for_a_paint()
    end
    return
  end
  streak = 0
  say_heard(what, false)
  bring_it_back()
  console.print('handwrite: ' .. what .. ' and it was ' .. the_letter() .. ': try again')
  ask_for_a_paint()
end

target.on_enter = function(self) return true end
kb.target = target
-- The band is where this page is played: a finger on `discard` or `next` must not take it down.
kb.keep = true
kb:show('alpha')

local was = load_state()
if was ~= nil then
  local row = tonumber(was.at)
  if row ~= nil and row >= 1 and row <= #LETTERS then at = row end
  local kept = tonumber(was.points)
  if kept ~= nil and kept >= 0 then points = math.floor(kept) end
  local record = tonumber(was.best)
  if record ~= nil and record >= 0 then best = math.floor(record) end
end
-- The letter the session left half done is not waiting in the queue as well.
leave_the_queue(at)
decide_the_mode()
layout()
paint()
tell_the_band()
ui.clear(15)
ui.present('gld16')

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  kb:hide()
end

console.print('handwrite: ' .. #LETTERS .. ' letters, ' .. kGoal .. ' examples to learn and ' .. kPass .. ' rights to pass')
console.print('handwrite: ' .. mode .. ', the letter is ' .. the_letter())

-- The bar follows the model while learning, and a letter with enough examples moves on by itself.
local shown = -1
local seen_seq = 0
while true do
  if touched then
    touched = false
    paint()
    -- **El resultat es pinta amb el rentat**: `draw below: 0 of 3` and `a  again` are the same box and the second is wider, o sigui que
    -- el que hi havia sota s'ha de llevar o es llig la suma de les dos (docs/30, docs/50).
    ui.present('gc16')
  end
  local ink = kb:ink()
  if ink ~= nil then
    if ink.any and ink.seq ~= seen_seq and ink.seq > 0 then
      seen_seq = ink.seq
      a_glyph_was_closed(ink.text)
    end
  end
  if mode == 'learn' then
    local now = the_count()
    if now ~= shown then
      shown = now
      if now >= kGoal then
        points = points + 15
        console.print('handwrite: ' .. the_letter() .. ' is learned, ' .. points .. ' points')
        go_on()
        shown = -1
      else
        ask_for_a_paint()
      end
    end
  else
    shown = -1
  end
  sys.delay(120):await()
end
