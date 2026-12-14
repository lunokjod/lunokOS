-- card_kingdom: a king, four bars and a card that is swiped left or right (0.3.2).
--
-- The cards, their options, their effects and the endings are two text files beside this one
-- (`res/cards.txt` and `res/endings.txt`), and this page is what reads them, holds the four bars and puts the
-- card on the glass. README.md has the format, the rules and the controls.

local kStateBytes = 1024
local kLayout = 'v2'          -- the shape of the page: a card in the middle and four marks above it
local kSaveFormat = 'card_kingdom 1'
local kGame = 'game.txt'
local kStart = 50             -- every bar begins in the middle
local kBarMin, kBarMax = 0, 100
local kMargin = 16
local kPageMode = 'gl16'

local kBarNames = { 'church', 'people', 'army', 'treasury' }
local kBarTitle = { church = 'Church', people = 'People', army = 'Army', treasury = 'Treasury' }
local kBarOf = { church = true, people = true, army = true, treasury = true }

local kProbe = false
local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
kProbe = asked:find('probe', 1, true) ~= nil

local function clamp(value, low, high)
  if value < low then return low end
  if value > high then return high end
  return value
end

local function trim(text)
  return (text:gsub('^%s+', ''):gsub('%s+$', ''))
end

-- ------------------------------------------------------------------ the state session

local state_block = nil

local function the_state()
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

-- **The page has no widget that takes the ring**: the card is the whole view and the dial has nothing to choose,
-- so the state names the layout and the reign itself lives in `/data/card_kingdom/game.txt` (docs/30).
local function save_shape()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, kLayout .. '\n')
  return true
end

local function load_shape()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first = body:match('^([^\n]*)')
  if first ~= kLayout then return nil end
  return { layout = kLayout }
end

-- ------------------------------------------------------------------ the cards and the endings

local cards = {}
local order = {}
local endings = {}
local ending_of = {}

-- A condition is a list of tests that all have to hold: `army<30`, `church>70`, `+flag` and `-flag`.
local function parse_cond(text)
  local test = {}
  local from = 1
  local rest = trim(text)
  while true do
    local at = rest:find(' and ', from, true)
    local part = trim((at ~= nil) and rest:sub(from, at - 1) or rest:sub(from))
    if part ~= '' then
      local bar, value = part:match('^(%a+)%s*<%s*(%d+)$')
      if bar ~= nil and kBarOf[bar] then
        test[#test + 1] = { op = 'lt', bar = bar, n = tonumber(value) }
      else
        bar, value = part:match('^(%a+)%s*>%s*(%d+)$')
        if bar ~= nil and kBarOf[bar] then
          test[#test + 1] = { op = 'gt', bar = bar, n = tonumber(value) }
        elseif part:sub(1, 1) == '+' then
          test[#test + 1] = { op = 'set', flag = trim(part:sub(2)) }
        elseif part:sub(1, 1) == '-' then
          test[#test + 1] = { op = 'clear', flag = trim(part:sub(2)) }
        end
      end
    end
    if at == nil then break end
    from = at + 5
    if from > #rest then break end
  end
  if #test == 0 then return nil end
  return test
end

local function skip_blanks(text, at)
  while at <= #text and text:sub(at, at):match('%s') do at = at + 1 end
  return at
end

local function word_at(text, at)
  local stop = at
  while stop <= #text and not text:sub(stop, stop):match('[%s{},]') do stop = stop + 1 end
  return text:sub(at, stop - 1), stop
end

local the_effects  -- `if` calls it again, so the name is declared before the body

-- An effect list: `church+10, people-6, set:crusade, if army<30 { church+5 } else { people-4 }`.
the_effects = function(text, at)
  local list = {}
  while at <= #text do
    at = skip_blanks(text, at)
    local c = text:sub(at, at)
    if c == '' or c == '}' then break end
    if c == ',' then
      at = at + 1
    else
      local word, after = word_at(text, at)
      if word == 'if' then
        local open = text:find('{', after, true)
        if open == nil then break end
        local cond = parse_cond(text:sub(after, open - 1))
        local yes, closed = the_effects(text, open + 1)
        at = closed + 1
        local no = nil
        local next_at = skip_blanks(text, at)
        local more, after_more = word_at(text, next_at)
        if more == 'else' then
          local open_no = text:find('{', after_more, true)
          if open_no ~= nil then
            no, closed = the_effects(text, open_no + 1)
            at = closed + 1
          end
        end
        list[#list + 1] = { kind = 'if', cond = cond, yes = yes, no = no }
      elseif word ~= '' then
        at = after
        local bar, sign, value = word:match('^(%a+)([+%-])(%d+)$')
        if bar ~= nil and kBarOf[bar] then
          list[#list + 1] = { kind = 'delta', bar = bar, n = (sign == '+') and tonumber(value) or -tonumber(value) }
        elseif word:sub(1, 4) == 'set:' then
          list[#list + 1] = { kind = 'set', flag = word:sub(5) }
        elseif word:sub(1, 6) == 'clear:' then
          list[#list + 1] = { kind = 'clear', flag = word:sub(7) }
        end
      else
        at = at + 1
      end
    end
  end
  return list, at
end

local function parse_effects(text)
  local list = the_effects(trim(text), 1)
  if #list == 0 then return nil end
  return list
end

-- `left <option> | <effects> | <what happens>` — a bar never appears in a word of a card.
local function parse_option(text)
  local parts = {}
  local from = 1
  while true do
    local at = text:find('|', from, true)
    if at == nil then
      parts[#parts + 1] = trim(text:sub(from))
      break
    end
    parts[#parts + 1] = trim(text:sub(from, at - 1))
    from = at + 1
  end
  local option = { text = parts[1] or '', say = parts[3] or '', effects = parse_effects(parts[2] or '') }
  return option
end

local function parse_deck(text)
  local block = nil
  for raw in text:gmatch('[^\n]+') do
    local at = raw:find('#', 1, true)
    local line = trim((at ~= nil) and raw:sub(1, at - 1) or raw)
    if line ~= '' then
      local key, rest = line:match('^(%S+)%s*(.*)$')
      rest = rest or ''
      if block == nil then
        if key == 'card' then
          local id, kind, who = rest:match('^(%S+)%s*(%S*)%s*(%S*)$')
          if id ~= nil and cards[id] == nil then
            block = { what = 'card', id = id, kind = kind, who = who, text = '', img = 'CARD: ' .. id:upper():gsub('_', ' ') }
          end
        elseif key == 'ending' then
          local id, bar, edge = rest:match('^(%S+)%s*(%S+)%s*(%S+)$')
          if id ~= nil and ending_of[id] == nil then
            block = { what = 'ending', id = id, bar = bar, edge = edge, text = '', img = 'CARD: ' .. id:upper():gsub('_', ' ') }
          end
        end
      elseif key == 'end' then
        if block.what == 'card' then
          if block.kind == nil or block.kind == '' then block.kind = 'normal' end
          if block.kind == 'death' then block.kind = 'normal' end
          if block.left ~= nil and block.right ~= nil and block.text ~= '' then
            cards[block.id] = block
            order[#order + 1] = block.id
          end
        elseif kBarOf[block.bar] and (block.edge == 'low' or block.edge == 'high') and block.text ~= '' then
          endings[#endings + 1] = block
          ending_of[block.id] = block
        end
        block = nil
      elseif block ~= nil then
        if key == 'img' then
          if rest ~= '' then block.img = rest end
        elseif key == 'text' then
          block.text = (block.text == '') and rest or (block.text .. ' ' .. rest)
        elseif key == 'need' then
          block.need = parse_cond(rest)
        elseif key == 'effect' then
          block.effect = parse_effects(rest)
        elseif key == 'left' or key == 'right' then
          block[key] = parse_option(rest)
        end
      end
    end
  end
end

local function load_deck()
  local deck = fs.read('/res/cards.txt')
  local ends = fs.read('/res/endings.txt')
  if deck == nil or ends == nil then
    console.print('[card_kingdom] the deck is not on the disk: /res/cards.txt and /res/endings.txt')
    return
  end
  parse_deck(deck)
  parse_deck(ends)
  if kProbe then console.print(string.format('[card_kingdom] deck cards=%d endings=%d', #order, #endings)) end
end

-- ------------------------------------------------------------------ the game

local bars = { church = kStart, people = kStart, army = kStart, treasury = kStart }
local was = { kStart, kStart, kStart, kStart }   -- the bars before the choice that is on the card
local flags = {}
local seen = {}
local king, turns, best = 1, 0, 0
local phase = 'choosing'                        -- choosing | outcome | dead | broken
local card_of = nil                             -- the card id on the table
local choice = nil                              -- left | right, the option that was taken
local ending = nil

local function holds(cond)
  if cond == nil then return true end
  for _, t in ipairs(cond) do
    if t.op == 'lt' then
      if not (bars[t.bar] < t.n) then return false end
    elseif t.op == 'gt' then
      if not (bars[t.bar] > t.n) then return false end
    elseif t.op == 'set' then
      if not flags[t.flag] then return false end
    elseif t.op == 'clear' then
      if flags[t.flag] then return false end
    end
  end
  return true
end

local function apply_effects(list)
  for _, e in ipairs(list or {}) do
    if e.kind == 'delta' then
      local before = bars[e.bar]
      bars[e.bar] = clamp(before + e.n, kBarMin, kBarMax)
    elseif e.kind == 'set' then
      flags[e.flag] = true
    elseif e.kind == 'clear' then
      flags[e.flag] = nil
    elseif e.kind == 'if' then
      apply_effects(holds(e.cond) and e.yes or e.no)
    end
  end
end

local function the_edge()
  for _, name in ipairs(kBarNames) do
    if bars[name] <= kBarMin then return name, 'low' end
    if bars[name] >= kBarMax then return name, 'high' end
  end
  return nil, nil
end

local function the_ending(bar, edge)
  for _, e in ipairs(endings) do
    if e.bar == bar and e.edge == edge and holds(e.need) then return e end
  end
  for _, e in ipairs(endings) do
    if e.bar == bar and e.edge == edge then return e end
  end
  return endings[1]
end

-- **A card that has been drawn is not drawn again while another one is waiting**: the flags unlock
-- cards and the deck comes round again when everything it holds has been seen.
local function next_card_id()
  local pool = {}
  for _, id in ipairs(order) do
    if holds(cards[id].need) and not seen[id] then pool[#pool + 1] = id end
  end
  if #pool == 0 then
    seen = {}
    for _, id in ipairs(order) do
      if holds(cards[id].need) then pool[#pool + 1] = id end
    end
  end
  if #pool == 0 then return nil end
  local id = pool[math.random(#pool)]
  seen[id] = true
  return id
end

local function the_option()
  if card_of == nil then return nil end
  return (choice == 'left') and cards[card_of].left or cards[card_of].right
end

local function save_game()
  local lines = { kSaveFormat }
  local function add(key, value) lines[#lines + 1] = key .. '=' .. tostring(value) end
  add('king', king)
  add('turns', turns)
  add('best', best)
  for _, name in ipairs(kBarNames) do add(name, bars[name]) end
  add('was', string.format('%d %d %d %d', was[1], was[2], was[3], was[4]))
  add('phase', phase)
  add('card', card_of or '')
  add('choice', choice or '')
  add('ending', (ending ~= nil) and ending.id or '')
  local names = {}
  for name in pairs(flags) do names[#names + 1] = name end
  table.sort(names)
  add('flags', table.concat(names, ' '))
  names = {}
  for name in pairs(seen) do names[#names + 1] = name end
  table.sort(names)
  add('seen', table.concat(names, ' '))
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
  local written, why = fs.write(fs.data(kGame), table.concat(lines, '\n') .. '\n')
  if written == nil then
    local said = (type(why) == 'table') and (why.code or why.message) or why
    console.print('[card_kingdom] the game was not saved: ' .. tostring(said))
    return false
  end
  return true
end

local function load_game()
  local text = fs.read(fs.data(kGame))
  if text == nil then return false end
  local first, rest = text:match('^([^\n]*)\n?(.*)$')
  if first ~= kSaveFormat then return false end
  local v = {}
  for line in rest:gmatch('[^\n]+') do
    local key, value = line:match('^([%a_]+)=(.*)$')
    if key ~= nil then v[key] = value end
  end
  local k = tonumber(v.king)
  if k == nil or k < 1 then return false end
  for _, name in ipairs(kBarNames) do
    local n = tonumber(v[name])
    if n == nil then return false end
  end
  king = k
  turns = tonumber(v.turns) or 0
  best = tonumber(v.best) or 0
  for _, name in ipairs(kBarNames) do bars[name] = clamp(tonumber(v[name]), kBarMin, kBarMax) end
  was = { bars.church, bars.people, bars.army, bars.treasury }
  local a, b, c, d = (v.was or ''):match('^(%-?%d+)%s+(%-?%d+)%s+(%-?%d+)%s+(%-?%d+)$')
  if a ~= nil then
    was = { clamp(tonumber(a), 0, 100), clamp(tonumber(b), 0, 100), clamp(tonumber(c), 0, 100),
            clamp(tonumber(d), 0, 100) }
  end
  flags, seen, ending, choice, card_of = {}, {}, nil, nil, nil
  for name in (v.flags or ''):gmatch('%S+') do flags[name] = true end
  for name in (v.seen or ''):gmatch('%S+') do
    if cards[name] ~= nil then seen[name] = true end
  end
  local said = v.phase
  if said == 'dead' then
    ending = ending_of[v.ending or '']
    if ending == nil then return false end
    phase = 'dead'
  elseif said == 'outcome' then
    card_of = v.card
    choice = v.choice
    if cards[card_of or ''] == nil or (choice ~= 'left' and choice ~= 'right') then return false end
    phase = 'outcome'
  elseif said == 'choosing' then
    phase = 'choosing'
    card_of = v.card
    if cards[card_of or ''] == nil then card_of = nil end
  else
    return false
  end
  return true
end

-- The card that is put on the table, and the screen it leaves: an event's effect falls as the card comes out.
local function deal()
  card_of, choice = nil, nil
  local id = next_card_id()
  if id == nil then
    local bar, edge = the_edge()
    ending = the_ending(bar or 'people', edge or 'low')
    phase = 'dead'
    return
  end
  card_of = id
  was = { bars.church, bars.people, bars.army, bars.treasury }
  apply_effects(cards[card_of].effect)
  phase = 'choosing'
  local bar, edge = the_edge()
  if bar ~= nil then
    ending = the_ending(bar, edge)
    if turns > best then best = turns end
    phase = 'dead'
  end
end

local function new_game()
  king, turns, best = 1, 0, 0
  for _, name in ipairs(kBarNames) do bars[name] = kStart end
  flags, seen, ending, choice = {}, {}, nil, nil
  deal()
  save_game()
end

-- ------------------------------------------------------------------ the page

local W, H = 540, 892
local l4 = 44
local kCardRatio = 0.70        -- 7 by 10: a card of a board game and not a banner of a page
local kTiltMax = 4             -- degrees the card turns while the finger drags it
local kSlip = 10               -- the card walks with the finger this many pixels at the most
local kIcon = 28               -- 3 mm: the mark of a bar
local kIconGap = 5
local kMeterGap = 12
local kCommitPx = 90           -- 10 mm: a finger that walks less than this has not chosen
local kPreviewPx = 40          -- 4 mm: from here the option of that side is said under the card
local kBandLines = 3           -- two for the words and one for the line that says what to do
local kPanelX1, kPanelX2 = 0.06, 0.94   -- the blank box of the card's face (res/image-prompt.md)
local kPanelY1, kPanelY2 = 0.68, 0.96
local kPictures = '/res/cards/'
local kFace = 'face'           -- the model and its texture, in the app's own ground
local kFaceStep = 8192         -- bytes of the capture read and written at a time

local widgets = {}
local view, stage = nil, nil       -- the card is a 3D view; a canvas when the view cannot be made
local words_label, hint_label = nil, nil
local card_x, card_y, card_w, card_h, stage_y, stage_h = 0, 0, 0, 0, 0, 0
local band_y, meters_x, meters_w, meters_h = 0, 0, 0, 0
local turn = { 1, 0, 0, 0, 1, 0, 0, 0, 1 }
local face_shift, face_zoom = 0, 1
local drag_dx, on_the_card, leaning, dirty, restoring = 0, nil, false, false, false

local function keep(widget)
  if widget ~= nil then widgets[#widgets + 1] = widget end
  return widget
end

local function release_page()
  if view ~= nil then view:forget() end
  for _, widget in ipairs(widgets) do widget:release() end
  widgets = {}
  view, stage, words_label, hint_label = nil, nil, nil, nil
end

local function even(value)
  local n = math.floor(value)
  if n % 2 ~= 0 then n = n - 1 end
  return n
end

-- The card is the body of the page, and it is a little smaller than the room it has: a card that turns needs the paper
-- its corners sweep over, above and below.
local function measure(w, h)
  local line = ui.line_height(4)
  if line == nil or line <= 0 then line = 28 end
  l4 = line
  meters_h = math.max(kIcon, l4)
  band_y = h - 12 - kBandLines * l4
  stage_y = 12 + meters_h + 12
  stage_h = even(band_y - 12 - stage_y)
  if stage_h < 160 then stage_h = 160 end
  local sweep = kCardRatio * math.sin(kTiltMax * math.pi / 180)
  card_h = even(stage_h / (1 + sweep))
  card_w = even(card_h * kCardRatio)
  if card_w < 120 then card_w = 120 end
  card_x = (w - card_w) // 2
  card_y = stage_y + (stage_h - card_h) // 2
end

local function add_label(x, y, w, h, lines)
  local label = ui.label(w, h)
  if label == nil then return nil end
  label.text = ''
  label.scale = 4
  label.align = 'center'
  label.valign = 'middle'
  label.lines = lines or 1
  label.color = 0
  label.background = 15
  label:place(x, y)
  keep(label)
  return label
end

-- ------------------------------------------------------------------ the card's face

local function the_deltas()
  local parts = {}
  for i, name in ipairs(kBarNames) do
    local d = bars[name] - was[i]
    if d ~= 0 then parts[#parts + 1] = string.format('%s %s%d', kBarTitle[name], (d > 0) and '+' or '', d) end
  end
  if #parts == 0 then return 'Nothing changes.' end
  return table.concat(parts, ', ') .. '.'
end

local function the_score()
  return string.format('King %d, %d turns. Best: %d.', king, turns, best)
end

-- `img` is the name of the card in words of capitals; the face of a card prints it as a title.
local function the_title(img)
  local words = trim(tostring(img or '')):gsub('^[Cc][Aa][Rr][Dd]:%s*', '')
  local out = {}
  for word in words:gmatch('%S+') do out[#out + 1] = word:sub(1, 1):upper() .. word:sub(2):lower() end
  return table.concat(out, ' ')
end

-- A break of `text` in lines of `width` pixels: the last space that fits, as a label with lines does.
local function wrap_words(text, width, scale)
  local lines = {}
  for para in (tostring(text or '') .. '\n'):gmatch('([^\n]*)\n') do
    local line = ''
    for word in para:gmatch('%S+') do
      local trial = (line == '') and word or (line .. ' ' .. word)
      if line == '' or (ui.text_width(trial, scale) or 0) <= width then
        line = trial
      else
        lines[#lines + 1] = line
        line = word
      end
    end
    if line ~= '' then lines[#lines + 1] = line end
  end
  return lines
end

local function draw_lines(c, x, y, w, lines, scale, lh)
  for i, line in ipairs(lines) do
    local tw = ui.text_width(line, scale) or 0
    c:text(x + (w - tw) // 2, y + (i - 1) * lh, line, scale, 0)
  end
end

local function the_panel(ox, oy)
  local x = ox + math.floor(card_w * kPanelX1)
  local y = oy + math.floor(card_h * kPanelY1)
  local w = math.floor(card_w * (kPanelX2 - kPanelX1))
  local h = math.floor(card_h * (kPanelY2 - kPanelY1))
  return x, y, w, h
end

-- **The panel is the app's and not the picture's**: whatever the image leaves below 68% of its height —the box it drew
-- there, or the bottom of its illustration— a white box with the double frame of the card covers it, and the words go
-- inside. A picture that leaves the bottom third empty, as res/image-prompt.md asks, is covered by nothing.
local function draw_the_panel(c, ox, oy)
  local x, y, w, h = the_panel(ox, oy)
  -- The white goes six pixels past the frame: the box the picture drew there is a line or two thick and of its own
  -- placing, and a line of it left outside the frame is a second frame that is not the card's.
  c:rect(x - 6, y - 6, w + 12, h + 12, 15)
  c:frame(x, y, w, h, 0)
  c:frame(x + 4, y + 4, w - 8, h - 8, 0)
end

-- The words of the card go in the blank panel of its face.
local function draw_the_words(c, ox, oy, words)
  if words == nil or words == '' then return end
  local x, y, w, h = the_panel(ox, oy)
  local scale = 4
  local lh = ui.line_height(scale) or 44
  local lines = wrap_words(words, w - 16, scale)
  while #lines * lh > h - 8 and scale > 2 do
    scale = scale - 1
    lh = ui.line_height(scale) or lh
    lines = wrap_words(words, w - 16, scale)
  end
  local top = y + (h - #lines * lh) // 2
  if top < y then top = y end
  draw_lines(c, x + 8, top, w - 16, lines, scale, lh)
end

-- **The picture of a card is `res/cards/<id>.png`** (res/image-prompt.md). An app without it draws the placeholder
-- face: the same border, the name at the top and the box of the picture, with no illustration in it.
local function the_face()
  if phase == 'dead' and ending ~= nil then return ending.id, ending.img, ending.text end
  if card_of ~= nil and cards[card_of] ~= nil then
    local card = cards[card_of]
    if phase == 'outcome' and the_option() ~= nil then return card.id, card.img, the_option().say end
    return card.id, card.img, card.text
  end
  return nil, nil, ''
end

local function draw_the_card(c, ox, oy)
  local id, img, words = the_face()
  local path = (id ~= nil) and (kPictures .. id .. '.png') or nil
  local painted = false
  if path ~= nil and fs.stat(path) ~= nil then
    -- **A picture the system cannot draw is said, and the card is the placeholder**: a file of another size than
    -- the one it decodes in, or one the glass has no room for, would otherwise leave a blank card with no reason
    -- (docs/70). The answer of the call carries the reason.
    local ok, why = c:image(ox, oy, path, card_w, card_h)
    painted = (ok ~= nil)
    if not painted then
      local said = (type(why) == 'table') and (why.message or why.code) or why
      console.print('[card_kingdom] the picture was not drawn: ' .. tostring(said))
    end
  end
  if not painted then
    for _, inset in ipairs({ 4, 6, 8 }) do
      c:frame(ox + inset, oy + inset, card_w - 2 * inset, card_h - 2 * inset, 0)
    end
    c:frame(ox + 18, oy + 18, card_w - 36, card_h - 36, 0)
    local title = the_title(img)
    if title ~= '' then
      -- The header is the band over the picture (4% to 13.5% of the card): the title goes down a step of size until it
      -- fits there and is centred in it.
      local band_top, band_h = math.floor(card_h * 0.04), math.floor(card_h * 0.095)
      local scale = 5
      local lines = wrap_words(title, card_w - 64, scale)
      local lh = ui.line_height(scale) or 44
      while #lines * lh > band_h and scale > 3 do
        scale = scale - 1
        lh = ui.line_height(scale) or lh
        lines = wrap_words(title, card_w - 64, scale)
      end
      draw_lines(c, ox + 32, oy + band_top + math.max(0, (band_h - #lines * lh) // 2), card_w - 64, lines, scale, lh)
    end
    local art_y, art_h = math.floor(card_h * 0.14), math.floor(card_h * 0.50)
    c:frame(ox + 26, oy + art_y, card_w - 52, art_h, 0)
    local box = tostring(img or '')
    if box ~= '' then
      local lines = wrap_words(box, card_w - 100, 4)
      local lh = ui.line_height(4) or 44
      draw_lines(c, ox + 50, oy + art_y + (art_h - #lines * lh) // 2, card_w - 100, lines, 4, lh)
    end
  end
  draw_the_panel(c, ox, oy)
  draw_the_words(c, ox, oy, words)
end

-- ------------------------------------------------------------------ the card that turns

-- **The card of the glass is the texture of a 3D view** (0.3.0): the system has no rotated drawing, and a card that turns
-- with the finger needs one. The face is drawn on a canvas of its own, its capture goes to a file as the `ICS1` of the
-- system (the eight bytes of the head and the rows, as `img::ics_header` writes them) beside a `V3D1` model of one quad,
-- and `ui.view3d` is what turns it: the whole card, picture and words, with the corners it sweeps.
local function write_the_face()
  if card_w <= 0 or card_h <= 0 or card_w % 2 ~= 0 then return -1 end
  local began = sys.time_ms()
  local face = ui.canvas(card_w, card_h)
  if face == nil then return -1 end
  face:clear(15)
  draw_the_card(face, 0, 0)
  local need = (card_w // 2) * card_h
  local block = sys.session('card', need)
  local wrote = false
  if block ~= nil and block:size() >= need and face:capture(block, 0) ~= nil then
    local path = fs.data(kFace)
    local file = fs.open(path .. '.ics.tmp', 'w')
    if file ~= nil then
      file:write('ICS1' .. string.char(card_w % 256, card_w // 256, card_h % 256, card_h // 256))
      local at, whole = 0, true
      while at < need do
        local chunk = block:read(at, math.min(kFaceStep, need - at))
        if chunk == nil or #chunk == 0 then
          whole = false
          break
        end
        if file:write(chunk) == nil then
          whole = false
          break
        end
        at = at + #chunk
      end
      file:close()
      wrote = whole and (fs.rename(path .. '.ics.tmp', path .. '.ics') ~= nil)
    end
  end
  face:release()
  sys.session_destroy('card')
  if not wrote then return -1 end
  local half_w, half_h = card_w // 2, card_h // 2
  local model = string.format('V3D1\nv %d %d 0\nv %d %d 0\nv %d %d 0\nv %d %d 0\n'
                                   .. 't 0 0\nt 1 0\nt 1 1\nt 0 1\nf %s.ics 1/1 2/2 3/3 4/4\n', -half_w, half_h,
                              half_w, half_h, half_w, -half_h, -half_w, -half_h, kFace)
  if fs.write(fs.data(kFace .. '.mesh'), model) == nil then return -1 end
  return sys.time_ms() - began
end

local function build_the_card()
  local sw = W - (W % 2)
  local made = write_the_face()
  view = ui.view3d(sw, stage_h)
  if view ~= nil then
    local radius = math.sqrt((card_w / 2) ^ 2 + (card_h / 2) ^ 2)
    face_zoom = radius / (0.4 * math.min(sw, stage_h))
    face_shift = card_x + card_w // 2 - sw // 2
    view.model = fs.data(kFace .. '.mesh')
    view.camera = 0
    view.paper = 15
    view.ink = 0
    view.edges = false
    -- **A pixel a sample in every pose**: the turn of a card crosses the lines of its border and its letters, and a
    -- coarser sample of the texture breaks both (the frames of this page are the ink's own, 223 ms with the finger down).
    view.block = 1
    view.zoom = face_zoom
    view.shift_x = face_shift
    view.rotation = turn
    view:place(0, stage_y)
    if not view:load() then
      console.print('[card_kingdom] the card is not a view: ' .. tostring(view.error))
      view:release()
      view = nil
    end
  end
  if view == nil then
    -- **A card that cannot turn is a card on a canvas**: no file of the face, no view, and the finger does not lean it.
    stage = ui.canvas(sw, stage_h)
    if stage ~= nil then
      stage:place(0, stage_y)
      stage:clear(15)
      draw_the_card(stage, card_x, card_y - stage_y)
    end
  end
  keep(view)
  keep(stage)
  if kProbe then
    console.print(string.format('[card_kingdom] face w=%d h=%d zoom=%.3f ms=%d view=%s', card_w, card_h, face_zoom,
                                made, (view ~= nil) and 'yes' or 'no'))
  end
end

local function pose(push)
  if view == nil then return end
  local a = -(push or 0) * kTiltMax * math.pi / 180
  local c, s = math.cos(a), math.sin(a)
  turn[1], turn[2], turn[3] = c, -s, 0
  turn[4], turn[5], turn[6] = s, c, 0
  turn[7], turn[8], turn[9] = 0, 0, 1
  view.rotation = turn
  view.shift_x = face_shift + math.floor((push or 0) * kSlip + 0.5)
  view:invalidate()
end

-- ------------------------------------------------------------------ the four marks and the words under the card

local function draw_a_mark(c, name, x, y, s)
  local mid = x + s // 2
  if name == 'church' then
    c:rect(mid - 3, y, 6, s, 0)
    c:rect(x, y + s // 4, s, 6, 0)
  elseif name == 'people' then
    c:disc(mid, y + 7, 6, 0)
    c:rect(x + 5, y + 15, s - 10, 5, 0)
    c:rect(x, y + 20, s, s - 20, 0)
  elseif name == 'army' then
    c:rect(x + 2, y, s - 4, 15, 0)
    c:rect(x + 4, y + 15, s - 8, 5, 0)
    c:rect(x + 7, y + 20, s - 14, 5, 0)
    c:rect(x + 11, y + 25, s - 22, 3, 0)
  else
    local half = s // 2
    local hole = s - 19
    c:disc(mid, y + half, half, 0)
    c:rect(mid - hole // 2, y + half - hole // 2, hole, hole, 15)
  end
end

local function build_meters()
  local widths = {}
  local total = 0
  for i, name in ipairs(kBarNames) do
    widths[i] = kIcon + kIconGap + (ui.text_width(tostring(bars[name]), 4) or 0)
    total = total + widths[i] + ((i > 1) and kMeterGap or 0)
  end
  total = total + (total % 2)
  meters_w = total
  meters_x = W - kMargin - total
  local meters = ui.canvas(total, meters_h)
  if meters == nil then return end
  meters:place(meters_x, 12)
  meters:clear(15)
  local x = 0
  for i, name in ipairs(kBarNames) do
    if i > 1 then x = x + kMeterGap end
    draw_a_mark(meters, name, x, (meters_h - kIcon) // 2, kIcon)
    meters:text(x + kIcon + kIconGap, (meters_h - l4) // 2, tostring(bars[name]), 4, 0)
    x = x + widths[i]
  end
  keep(meters)
end

local function the_band()
  if phase == 'outcome' then return the_deltas(), 'Tap or swipe to go on' end
  if phase == 'dead' then return the_score(), 'Tap for a new king' end
  return '', 'Swipe left or right'
end

local function show_band(words, hint)
  if words_label ~= nil then words_label.text = words or '' end
  if hint_label ~= nil then hint_label.text = hint or '' end
end

-- From four millimetres of walk the option of that side is said under the card: the action the finger is holding. The card
-- of a result and the card of a death go on either way, so they say what the letting go does.
local function show_the_preview()
  if phase ~= 'choosing' or card_of == nil then
    if phase == 'outcome' then
      show_band(the_deltas(), 'Release to go on')
    elseif phase == 'dead' then
      show_band(the_score(), 'Release for a new king')
    end
    if kProbe then console.print('[card_kingdom] preview -') end
    return
  end
  local side = nil
  if drag_dx <= -kPreviewPx then side = 'left' elseif drag_dx >= kPreviewPx then side = 'right' end
  local option = (side ~= nil) and ((side == 'left') and cards[card_of].left or cards[card_of].right) or nil
  if option == nil then
    show_band('', 'Swipe left or right')
    if kProbe then console.print('[card_kingdom] preview -') end
    return
  end
  show_band(option.text, 'Release to choose')
  if kProbe then console.print(string.format('[card_kingdom] preview %s %s', side, option.text)) end
end

local function report()
  if not kProbe then return end
  if phase == 'broken' then
    console.print('[card_kingdom] broken: the deck is not on the disk')
    return
  end
  console.print(string.format('[card_kingdom] page card x=%d y=%d w=%d h=%d band y=%d marks x=%d y=%d w=%d h=%d',
                              card_x, card_y, card_w, card_h, band_y, meters_x, 12, meters_w, meters_h))
  console.print(string.format('[card_kingdom] bars church=%d people=%d army=%d treasury=%d', bars.church, bars.people,
                              bars.army, bars.treasury))
  console.print(string.format('[card_kingdom] phase %s king=%d turns=%d best=%d choice=%s', phase, king, turns, best,
                              choice or '-'))
  if card_of ~= nil then
    console.print(string.format('[card_kingdom] card id=%s kind=%s', cards[card_of].id, cards[card_of].kind))
  end
  if ending ~= nil then
    console.print(string.format('[card_kingdom] ending id=%s bar=%s edge=%s', ending.id, ending.bar, ending.edge))
  end
end

local function build_page()
  release_page()
  local caps = ui.caps()
  if caps == nil then return end
  W, H = caps.width, caps.height
  measure(W, H)
  ui.clear(15)
  drag_dx, on_the_card, leaning, dirty, restoring = 0, nil, false, false, false

  if phase == 'broken' then
    local label = add_label(kMargin, 40, W - 2 * kMargin, H - 64, 0)
    if label ~= nil then
      label.align, label.valign = 'left', 'top'
      label.text = 'The cards are not on the disk: /res/cards.txt and /res/endings.txt.'
    end
    report()
    return
  end

  build_the_card()
  build_meters()
  words_label = add_label(kMargin, band_y, W - 2 * kMargin, 2 * l4, 2)
  hint_label = add_label(kMargin, band_y + 2 * l4, W - 2 * kMargin, l4, 1)
  pose(0)
  local words, hint = the_band()
  show_band(words, hint)
  report()
end

local function wait_for_ink()
  for _ = 1, 200 do
    if ui.idle() then return end
    sys.delay(20):await()
  end
end

local function show(first)
  build_page()
  ui.present(first and 'gc16' or kPageMode)
  wait_for_ink()
end

-- ------------------------------------------------------------------ the play

function on_resize()
  show(false)
end

go_on = function()
  if phase ~= 'outcome' then return end
  local bar, edge = the_edge()
  if bar ~= nil then
    ending = the_ending(bar, edge)
    if turns > best then best = turns end
    phase = 'dead'
  else
    deal()
  end
  save_game()
  show(false)
end

choose = function(side)
  if phase ~= 'choosing' or card_of == nil then return end
  local option = (side == 'left') and cards[card_of].left or cards[card_of].right
  if option == nil then return end
  was = { bars.church, bars.people, bars.army, bars.treasury }
  apply_effects(option.effects)
  choice = side
  turns = turns + 1
  phase = 'outcome'
  save_game()
  show(false)
end

-- The cards seen stay seen and the flags of the king who is dead go: the deck is the realm's and goes on, and the
-- friends of one king are not the friends of the next.
new_reign = function()
  king = king + 1
  turns = 0
  for _, name in ipairs(kBarNames) do bars[name] = kStart end
  flags, ending, choice = {}, nil, nil
  deal()
  save_game()
  show(false)
end

function on_pause()
  save_game()
  save_shape()
end

function on_save()
  save_game()
  save_shape()
end

-- **The face of the card is thrown away with the page**: it is a picture the page builds again, and the session it is read
-- from is not kept, because a block that lives is written to the card at every pause (docs/75).
function on_close()
  if view ~= nil then view:forget() end
  save_game()
  save_shape()
  sys.session_destroy('card')
end

local function inside(x, y, bx, by, bw, bh)
  return x >= bx and x < bx + bw and y >= by and y < by + bh
end

-- ------------------------------------------------------------------ the app

load_shape()

load_deck()
if #order == 0 or #endings == 0 then
  phase = 'broken'
  console.print('[card_kingdom] the deck is empty: ' .. tostring(#order) .. ' cards, ' .. tostring(#endings) .. ' endings')
elseif not load_game() then
  new_game()
elseif phase == 'choosing' and card_of == nil then
  deal()
  save_game()
end

show(true)

while true do
  local gesture = touch.gesture()
  while gesture ~= nil do
    local kind = gesture.kind
    local gx, gy = gesture.x or 0, gesture.y or 0
    if kind == 'move' then
      local dx = gesture.dx or 0
      if on_the_card == nil then
        -- A frame of a walk carries the step it has just made, so the place of the landing is this one minus the step.
        on_the_card = inside(gx - dx, gy - (gesture.dy or 0), card_x, card_y, card_w, card_h)
      end
      if on_the_card then
        drag_dx = drag_dx + dx
        leaning, dirty = true, true
      end
    elseif kind == 'drag' then
      -- The `drag` says the landing and carries the whole travel; the `move`s have already pulled the card. A card of a
      -- choice takes the option of the side, and the card of a result or of a death goes on either way.
      local dx, dy = gesture.dx or 0, gesture.dy or 0
      local landed = inside(gx, gy, card_x, card_y, card_w, card_h)
      local leaned = leaning
      drag_dx, on_the_card, dirty, leaning = 0, nil, false, false
      local walked = landed and math.abs(dx) >= kCommitPx and math.abs(dx) > math.abs(dy)
      if walked and phase == 'choosing' then
        restoring = false
        choose((dx < 0) and 'left' or 'right')
      elseif walked and phase == 'outcome' then
        restoring = false
        go_on()
      elseif walked and phase == 'dead' then
        restoring = false
        new_reign()
      elseif leaned then
        restoring = true
      end
    elseif kind == 'tap' then
      on_the_card = nil
      if phase == 'outcome' then
        go_on()
      elseif phase == 'dead' then
        new_reign()
      end
    else
      on_the_card = nil
    end
    gesture = touch.gesture()
  end

  if leaning and dirty and ui.idle() then
    dirty = false
    local push = clamp(drag_dx / kCommitPx, -1, 1)
    show_the_preview()
    if view ~= nil then
      if kProbe then console.print(string.format('[card_kingdom] lean push=%.2f', push)) end
      pose(push)
      ui.present('du')
    end
  elseif restoring and ui.idle() then
    -- **The card that goes back leaves a clean page**: the frames of the turn are `du` and their ghost would stay on the
    -- glass until something else painted, so the way back is the pass that puts every level where it belongs.
    restoring = false
    drag_dx, dirty = 0, false
    local words, hint = the_band()
    show_band(words, hint)
    pose(0)
    ui.present(kPageMode)
  end
  sys.delay(20):await()
end
