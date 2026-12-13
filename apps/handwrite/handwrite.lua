-- handwrite: the page that teaches the hand band how this person writes, and then tests it.
--   The long version is in README.md.

if hand == nil then
  console.print('handwrite: this build has no hand model')
  return
end

-- A page of training is only worth something with the band of the hand on the glass, and **a page that closes itself is
-- a page that does not open** (1.1.82, the owner: *«the Handwrite app does not open on the board»*): with another keyboard what it does is say it on
-- paper, with the command that fixes it, and wait (docs/30, docs/93).
do
  local wanted = nil
  if sys ~= nil and sys.settings ~= nil then
    local settings = sys.settings()
    if settings ~= nil then wanted = settings.keyboard end
  end
  if wanted ~= nil and wanted ~= '' and wanted ~= 'handwrite' then
    console.print('handwrite: the keyboard of this system is ' .. wanted .. ', not handwrite: `cfg keyboard handwrite`')
    if ui ~= nil then
      -- **Five short lines and no cut**: a box of one line cuts what does not fit, so the warning is split by hand at twenty-four
      -- characters and it has to be seen whole (docs/30, docs/93).
      local width = ui.caps().width
      local margin = 24
      local line = ui.line_height(4)
      local said = {
        'the keyboard is ' .. string.sub(tostring(wanted), 1, 12),
        'this page needs the',
        'keyboard of the hand',
        'run in the console:',
        'cfg keyboard handwrite',
      }
      ui.clear(15)
      local head = ui.label(width - 2 * margin, 2 * line)
      if head ~= nil then
        head.text = 'Handwrite'
        head.scale = 5
        head.color = 0
        head.background = 15
        head:place(margin, margin)
      end
      local top = margin + 2 * line + 24
      for i = 1, #said do
        local one = ui.label(width - 2 * margin, line)
        if one ~= nil then
          one.text = said[i]
          one.scale = 4
          one.color = 0
          one.background = 15
          one.align = 'left'
          one:place(margin, top + (i - 1) * line)
        end
      end
      ui.present('gc16')
    end
    while true do sys.delay(500):await() end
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
-- **A page that is leaving asks for nothing** (1.1.83): the band goes down when the page closes and that is a resize for
-- this page, which puts its paper back; a band raised again by a page that is not there is a band over the next one
-- (docs/30, docs/90).
local leaving = false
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
  -- **What is marked is the result line**: it is the only one that changes its text from one stroke to the next with a different size —`draw below:
  -- 0 of 3` and `a  again`—, and its pass is the one that has to clean; the letter and the word are painted by the text change of the system
  -- (docs/30).
  heard:invalidate()
end

-- **The new letter is painted in its place and not in the loop** (`go_on`), because the loop can reach it a turn later; what the loop
-- paints is the result of a stroke, which is the only thing that changes while the band has the drawing.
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

-- **What a letter still needs** (1.1.84, the owner: *«the handwrite app always repeats from a to z; it should reinforce the ones
-- it does not detect well. Change the order of the letters by need of samples»*): the examples it is still missing and the times
-- it has been failed, which is the drawing the model has to be taught again (docs/30, docs/90).
local misses = {}
local function the_need(one)
  local count = hand.count(kZone, string.sub(LETTERS, one, one)) or 0
  local missing = kGoal - count
  if missing < 0 then missing = 0 end
  return missing + (misses[one] or 0)
end

-- **The alphabet ordered by need**: the letter with samples missing first, then the one that has failed most, and the alphabet
-- only decides a tie, so a page that is being learned does not walk from `a` to `z` because that is the order of the letters
-- (docs/30, docs/90).
local function the_need_first(a, b)
  local na, nb = the_need(a), the_need(b)
  if na ~= nb then return na > nb end
  return a < b
end

-- **The letter the page is showing now**, which the order may never put first again: a page that asks for the same letter twice
-- in a row does not practise, it stands still (docs/30, docs/90).
local on_the_page = 0

-- **The order is asked again every time a letter is taken** (1.1.84): the model changes while the page lives —the keyboard
-- learns with a tap, another page may teach it— and a queue ordered once is a queue that walks the alphabet to its end (docs/30).
local function order_the_queue()
  table.sort(queue, the_need_first)
  if #queue > 1 and queue[1] == on_the_page then
    queue[1], queue[2] = queue[2], queue[1]
  end
end

local function fill_the_queue()
  queue = {}
  for i = 1, #LETTERS do queue[#queue + 1] = i end
  order_the_queue()
end
fill_the_queue()

-- **What the page is going to ask for, said**: a person who sees the band learn a letter wants to know why the next one is that
-- one, and the number in brackets is the samples it still needs plus what it has failed (1.1.84, docs/30, docs/90).
local function the_queue_said()
  local parts = {}
  for i = 1, math.min(4, #queue) do
    local one = queue[i]
    parts[#parts + 1] = string.sub(LETTERS, one, one) .. '(' .. the_need(one) .. ')'
  end
  return table.concat(parts, ' ')
end

-- Learning or testing is the app's call: the examples a letter has decide it.
local function decide_the_mode()
  mode = (the_count() < kGoal) and 'learn' or 'test'
  right = 0
end

local function go_on()
  tries = 0
  if #queue == 0 then fill_the_queue() end
  order_the_queue()
  at = table.remove(queue, 1)
  on_the_page = at
  decide_the_mode()
  console.print('handwrite: ' .. mode .. ' ' .. the_letter() .. ' (' .. the_count() .. '/' .. kGoal .. ' learned)')
  console.print('handwrite: the order is ' .. the_queue_said())
  tell_the_band()
  said = false
  -- **The page is washed and drawn again here and not in the loop** (1.1.79): a new letter is a new word in the same box and the old
  -- one was wider, so what was under it has to go with the full wash; and the loop of the game can reach this
  -- point a turn later, when the mark of the wash is no longer there (docs/30, docs/50).
  ui.clear(15)
  paint()
  ui.present('gc16')
  save_state()
end

-- **A letter that costs comes back soon and not at once** (1.1.84): it is one more miss, the queue is put in the order of what
-- each letter needs —which puts it first— and then it steps back one place, because the letter that is about to be taken is the
-- one that comes now (docs/30, docs/90).
local function leave_the_queue(one)
  for i = #queue, 1, -1 do
    if queue[i] == one then table.remove(queue, i) end
  end
end

local function bring_it_back()
  misses[at] = (misses[at] or 0) + 1
  leave_the_queue(at)
  queue[#queue + 1] = at
  order_the_queue()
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
  -- **Six millimetres of cap height and its box a little higher** (1.1.79): at scale ten the letter filled her own box to the pixel
  -- and the pass that painted it after a letter changed cut it —the `b` of a new round never reached the glass—, so the
  -- letter is eight steps in a box of sixty-four (docs/93).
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
  -- **A page that is going does not put its band back** (1.1.83): the resize of the goodbye is the band leaving, and the band
  -- of a page that is not there is a keyboard over the page that comes next (docs/30, docs/90).
  if leaving then return end
  -- The band is this page's paper: if something took it down, the page puts it back before laying itself out, because the
  -- height it was given is the one without the band.
  if not kb:visible() then
    kb.target = target
    -- **And what this page wants of the band is said again** (1.1.83): the words of a page do not outlive the band, so a page
    -- that raises it again says again whether it learns and which letter it is teaching (docs/30, docs/90).
    tell_the_band()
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
    -- **And it goes back to the queue with its miss**: a letter that is left because it is not coming is the one that needs
    -- the most practice, and leaving it out of the round left it for ever (1.1.84, docs/30, docs/90).
    bring_it_back()
    go_on()
    tries = 0
    return
  end
  if what == '\0' or what == '' then
    -- The band kept the drawing as a sample of the letter being asked (see README.md): it is not a right answer, but it is
    -- not a loss either — the model has one more example of what the person meant. **And the letter counts as one that its
    -- model does not read**, so the queue brings it back sooner (1.1.84).
    misses[at] = (misses[at] or 0) + 1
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
local the_one_left = nil
if was ~= nil then
  local row = tonumber(was.at)
  if row ~= nil and row >= 1 and row <= #LETTERS then the_one_left = row end
  local kept = tonumber(was.points)
  if kept ~= nil and kept >= 0 then points = math.floor(kept) end
  local record = tonumber(was.best)
  if record ~= nil and record >= 0 then best = math.floor(record) end
end
-- **The letter the session left half done is not waiting in the queue as well**, and on a page that has none the first one is the
-- first of the queue —the letter that needs the samples most— and not `a` because it is the first of the alphabet (1.1.84,
-- docs/30, docs/90).
if the_one_left ~= nil then
  at = the_one_left
  leave_the_queue(at)
else
  order_the_queue()
  at = table.remove(queue, 1)
end
on_the_page = at
decide_the_mode()
layout()
paint()
tell_the_band()
ui.clear(15)
ui.present('gld16')

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  leaving = true
  save_state()
  kb:hide()
end

console.print('handwrite: ' .. #LETTERS .. ' letters, ' .. kGoal .. ' examples to learn and ' .. kPass .. ' rights to pass')
console.print('handwrite: the order is ' .. the_queue_said())
console.print('handwrite: ' .. mode .. ', the letter is ' .. the_letter())

-- The bar follows the model while learning, and a letter with enough examples moves on by itself.
local shown = -1
local seen_seq = 0
while true do
  if touched then
    touched = false
    paint()
    -- **The result is painted with the wash**: `draw below: 0 of 3` and `a  again` are the same box and the second is wider,
    -- so what was under it has to go or the sum of the two is read (docs/30, docs/50).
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
