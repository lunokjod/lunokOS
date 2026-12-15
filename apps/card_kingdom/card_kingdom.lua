-- card_kingdom: a king, four bars and a card that is dragged left or right (0.8.0).
--
-- Every deck is a folder on the card in `/sd/decks/` (or in `res/decks/` for development) with its `deck.json`,
-- its `cards.txt`, its `endings.txt`, its cover and its faces; this page chooses one, reads it, holds the four
-- bars and puts the card on the glass. README.md has the format, the rules and the controls.

local kStateBytes = 1024
local kLayout = 'v3'          -- the shape of the page: the decks grid and the game with its back key
local kSaveFormat = 'card_kingdom 1'
local kLegacyGame = 'game.txt'
-- The card holds the decks; res/decks is the repository copy for development and tests, and the card wins.
local kDeckRoots = { '/res/decks', '/sd/decks' }
local kDeckJson = 'deck.json'
local kCardsFile = 'cards.txt'
local kEndingsFile = 'endings.txt'
local kCoverFile = 'cover.png'
local kAppTitle = 'Card Kingdom'
local kStart = 50             -- every bar begins in the middle
local kBarMin, kBarMax = 0, 100
local kMargin = 16
local kPageMode = 'gl16'

local kBarNames = { 'church', 'people', 'army', 'treasury' }
local kBarOf = { church = true, people = true, army = true, treasury = true }
local kDefaultDeck = 'Medieval Times'
local kDefaultYear = 1000
local deck_id = nil
local deck_base = nil
local deck_name = kDefaultDeck
local deck_start_year = kDefaultYear
local deck_loaded = false
local bar_title = {}
local screen = 'decks'
local selected_deck = nil
local want_deck, want_play, want_back = nil, false, false
local fresh_until = 0
local restore_side = nil
local phase = 'choosing'       -- choosing | outcome | dead | broken
local slide_side = nil         -- left | right while the card waits at an edge
local paint_the_stage = nil    -- the stage's own painter, kept for a quiet return

local kProbe = false
local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
kProbe = asked:find('probe', 1, true) ~= nil
local quiet_return = (app.args ~= nil) and (app.args.restore == true) and (app.args.quiet == true)

-- **The clock is the `time` glyph of FontAwesome** (U+F017), cut into a face of one mark by `tools/make_keys.py`.
local clock_face, clock_why = ui.load_font('/res/clock.ttf')
local kClock = string.char(1)
if clock_face == nil then
  console.print('[card_kingdom] the clock face was not read: ' .. tostring(clock_why))
end

local D = {}  -- helpers of this page, one local instead of forty in the main chunk
D.icon_paths = {}
D.icon_failed = {}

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

-- **The screen and the deck the grid has chosen are shape**; the open game is data of the app and lives in its own
-- file, and the open deck is remembered in the `status` session (docs/30, docs/45).
local function save_shape()
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout, 'screen=' .. screen }
  if selected_deck ~= nil then lines[#lines + 1] = 'focus=' .. selected_deck end
  if screen == 'game' and phase == 'choosing' and (slide_side == 'left' or slide_side == 'right') then
    lines[#lines + 1] = 'side=' .. slide_side
  end
  block:clear()
  block:write(0, table.concat(lines, '\n') .. '\n')
  return true
end

function D.load_shape()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local lines = {}
  for line in body:gmatch('[^\n]+') do lines[#lines + 1] = line end
  if lines[1] ~= kLayout then return nil end
  local now = {}
  for i = 2, #lines do
    local key, value = lines[i]:match('^([%w_]+)=(.*)$')
    if key ~= nil then now[key] = value end
  end
  if now.screen ~= 'decks' and now.screen ~= 'game' then now.screen = 'decks' end
  return now
end

local kStatusBytes = 128
local status_block = nil

local function the_status()
  if status_block ~= nil and not status_block:alive() then status_block = nil end
  if status_block == nil then
    local block = sys.session('status', kStatusBytes)
    if block == nil then return nil end
    status_block = block
  end
  return status_block
end

function D.save_status(id)
  local block = the_status()
  if block == nil then return false end
  block:clear()
  block:write(0, tostring(id or ''))
  return true
end

function D.load_status()
  local block = the_status()
  if block == nil then return nil end
  local body = block:read(0, kStatusBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local id = trim(body)
  if id == '' then return nil end
  return id
end

-- ------------------------------------------------------------------ the cards and the endings

local cards = {}
local order = {}
local endings = {}
local ending_of = {}

-- A condition is a list of tests that all have to hold: `army<30`, `church>70`, `+flag` and `-flag`.
-- An absent condition is `nil` (true); a malformed one is `false` (never true).
local function parse_cond(text)
  local rest = trim(text)
  if rest == '' then return false end
  local test = {}
  local from = 1
  while true do
    local at = rest:find(' and ', from, true)
    local part = trim((at ~= nil) and rest:sub(from, at - 1) or rest:sub(from))
    if part == '' then return false end
    local bar, value = part:match('^(%a+)%s*<%s*(%d+)$')
    if bar ~= nil and kBarOf[bar] then
      test[#test + 1] = { op = 'lt', bar = bar, n = tonumber(value) }
    else
      bar, value = part:match('^(%a+)%s*>%s*(%d+)$')
      if bar ~= nil and kBarOf[bar] then
        test[#test + 1] = { op = 'gt', bar = bar, n = tonumber(value) }
      elseif part:sub(1, 1) == '+' then
        local flag = trim(part:sub(2))
        if not flag:match('^[%w_]+$') then return false end
        test[#test + 1] = { op = 'set', flag = flag }
      elseif part:sub(1, 1) == '-' then
        local flag = trim(part:sub(2))
        if not flag:match('^[%w_]+$') then return false end
        test[#test + 1] = { op = 'clear', flag = flag }
      else
        return false
      end
    end
    if at == nil then break end
    from = at + 5
    if from > #rest then return false end
  end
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
function D.parse_option(text)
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
          block[key] = D.parse_option(rest)
        end
      end
    end
  end
end

local decks = {}

function D.read_deck_meta(root, id)
  local base = root .. '/' .. id
  local text = fs.read(base .. '/' .. kDeckJson)
  if text == nil then return nil end
  local name = json.get_string(text, 'name')
  if name == nil or name == '' then return nil end
  return {
    id = id,
    base = base,
    name = name,
    theme = json.get_string(text, 'theme') or '',
    description = json.get_string(text, 'description') or '',
    version = json.get_string(text, 'version') or '',
    start_year = json.get_int(text, 'start_year') or kDefaultYear,
    cards = json.get_int(text, 'cards') or 0,
    endings = json.get_int(text, 'endings') or 0,
    size = json.get_int(text, 'size') or 0,
  }
end

function D.load_deck_catalog()
  decks = {}
  local seen = {}
  for _, root in ipairs(kDeckRoots) do
    local entries = fs.list(root)
    if entries == nil then entries = {} end
    for _, entry in ipairs(entries) do
      if entry.type == 'dir' and tostring(entry.name):match('^[%w_%-]+$') then
        local meta = D.read_deck_meta(root, entry.name)
        if meta ~= nil then
          local at = seen[meta.id]
          if at ~= nil then
            decks[at] = meta
          else
            decks[#decks + 1] = meta
            seen[meta.id] = #decks
          end
        end
      end
    end
  end
  table.sort(decks, function(a, b)
    if a.name == b.name then return a.id < b.id end
    return a.name < b.name
  end)
  if kProbe then
    console.print(string.format('[card_kingdom] decks=%d', #decks))
    for _, d in ipairs(decks) do
      console.print(string.format('[card_kingdom] deck id=%s name=%s theme=%s version=%s start_year=%d cards=%d endings=%d size=%d base=%s',
                                  d.id, d.name, d.theme, d.version, d.start_year, d.cards, d.endings, d.size,
                                  d.base or ''))
    end
  end
end

local function find_deck(id)
  for i, d in ipairs(decks) do
    if d.id == id then return i, d end
  end
  return nil, nil
end

function D.reset_deck()
  cards = {}
  order = {}
  endings = {}
  ending_of = {}
  bar_title = {}
  D.icon_paths = {}
  D.icon_failed = {}
  deck_name = kDefaultDeck
  deck_start_year = kDefaultYear
  deck_id = nil
  deck_base = nil
  deck_loaded = false
end

function D.load_deck_config(text)
  local name = json.get_string(text, 'name')
  if name ~= nil and name ~= '' then deck_name = name end
  local y = json.get_int(text, 'start_year')
  if y ~= nil and y >= 1 then deck_start_year = math.floor(y) end
  for _, name in ipairs(kBarNames) do
    local title = json.get_string(text, name)
    if title ~= nil and title ~= '' then bar_title[name] = title end
  end
end

local function load_deck(id)
  local _, meta = find_deck(id)
  local base = (meta ~= nil and meta.base ~= nil) and meta.base or (kDeckRoots[1] .. '/' .. id)
  D.reset_deck()
  deck_id = id
  deck_base = base
  local config = fs.read(base .. '/' .. kDeckJson)
  local deck = fs.read(base .. '/' .. kCardsFile)
  local ends = fs.read(base .. '/' .. kEndingsFile)
  if config == nil or deck == nil or ends == nil then
    console.print('[card_kingdom] the deck is not on the disk: ' .. base .. '/deck.json, cards.txt and endings.txt')
    return false
  end
  D.load_deck_config(config)
  parse_deck(deck)
  parse_deck(ends)
  if #order == 0 or #endings == 0 then
    console.print('[card_kingdom] the deck is empty: ' .. tostring(#order) .. ' cards, ' .. tostring(#endings) .. ' endings')
    return false
  end
  deck_loaded = true
  if kProbe then
    console.print(string.format('[card_kingdom] deck id=%s name=%s start_year=%d cards=%d endings=%d base=%s', id,
                                deck_name, deck_start_year, #order, #endings, base))
  end
  return true
end

-- ------------------------------------------------------------------ the game

local bars = { church = kStart, people = kStart, army = kStart, treasury = kStart }
local was = { kStart, kStart, kStart, kStart }   -- the bars before the choice that is on the card
local flags = {}
local seen = {}
local king, turns, best = 1, 0, 0
local start_year, year = deck_start_year, deck_start_year
local card_of = nil                             -- the card id on the table
local choice = nil                              -- left | right, the option that was taken
local ending = nil

local function holds(cond)
  if cond == nil then return true end
  if cond == false then return false end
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
function D.next_card_id()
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

local function game_path()
  return fs.data((deck_id or 'medieval_times') .. '.txt')
end

local function save_game()
  if not deck_loaded or deck_id == nil then return false end
  local lines = { kSaveFormat }
  local function add(key, value) lines[#lines + 1] = key .. '=' .. tostring(value) end
  add('king', king)
  add('turns', turns)
  add('best', best)
  add('start_year', start_year)
  add('year', year)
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
  local written, why = fs.write(game_path(), table.concat(lines, '\n') .. '\n')
  if written == nil then
    local said = (type(why) == 'table') and (why.code or why.message) or why
    console.print('[card_kingdom] the game was not saved: ' .. tostring(said))
    return false
  end
  return true
end

local function load_game()
  local text = fs.read(game_path())
  -- The game before decks were folders is the one of Medieval Times.
  if text == nil and deck_id == 'medieval_times' then text = fs.read(fs.data(kLegacyGame)) end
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
  start_year = tonumber(v.start_year) or deck_start_year
  if start_year < 1 then start_year = deck_start_year end
  year = tonumber(v.year) or (start_year + turns)
  if year < start_year then year = start_year end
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
  local id = D.next_card_id()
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
  start_year, year = deck_start_year, deck_start_year
  for _, name in ipairs(kBarNames) do bars[name] = kStart end
  flags, seen, ending, choice = {}, {}, nil, nil
  deal()
  save_game()
end

-- ------------------------------------------------------------------ the page

local W, H = 540, 892
local l4, l3 = 44, 33
local kCardRatio = 0.70        -- 7 by 10: a card of a board game and not a banner of a page
local kIcon = 28               -- 3 mm: the mark of a bar
local kIconGap = 4
local kMeterGap = 8
local kPreviewPx = 40          -- 4 mm: from here the card takes its one step to that edge
local kMetersY = 8
local kYearGap = 4
local kStageGap = 8
local kBandGap = 2
local kBottomGap = 8
local kSideMargin = 4
local kSideIcon = 34
local kSideIconGap = 8
local kSideRowGap = 6
local kPanelX1, kPanelX2 = 0.06, 0.94   -- the blank box of the card's face (the deck README)
local kPanelY1, kPanelY2 = 0.68, 0.96
local kKey = 84                -- 9 mm: the back key and the play key
local kBackX, kBackY = 16, 12
local kHeaderBottom = kBackY + kKey + 8
local kDeckCellH = 84          -- 9 mm: the cell of the decks grid
local kDeckColumns = 2
local kDeckPad = 4
local kPlayW, kPlayH = 220, 84

local widgets = {}
local stage_canvas, band_canvas, card_block, meters_canvas = nil, nil, nil, nil
local deck_grid, cover_canvas = nil, nil
local card_x, card_y, card_w, card_h, stage_y, stage_h = 0, 0, 0, 0, 0, 0
local side_w, band_y, band_h, meters_x, meters_y, meters_w, meters_h = 0, 0, 0, 0, 0, 0, 0
local year_h, top_h, years_x, years_w, meters_left = 0, 0, 0, 0, 0
local stage_w = 0
local drag_dx, on_the_card, leaning, dirty = 0, nil, false, false
local slide_px = 0
local preview_side = nil
local arrow_pressed = false
local face_cached_id, face_cached_geometry, face_cached_block = nil, nil, nil

local function keep(widget)
  if widget ~= nil then widgets[#widgets + 1] = widget end
  return widget
end

local function release_page()
  for _, widget in ipairs(widgets) do widget:release() end
  widgets = {}
  stage_canvas, band_canvas, card_block, meters_canvas = nil, nil, nil, nil
  deck_grid, cover_canvas = nil, nil
  paint_the_stage = nil
  slide_px, slide_side = 0, nil
  preview_side = nil
  arrow_pressed = false
end

local function even(value)
  local n = math.floor(value)
  if n % 2 ~= 0 then n = n - 1 end
  return n
end

-- The card is the body of the page: it does not turn, so it takes the room its full 7 by 10 asks for.
function D.measure(w, h)
  local line = ui.line_height(4)
  if line == nil or line <= 0 then line = 28 end
  l4 = line
  l3 = ui.line_height(3) or 33
  year_h = l3
  meters_h = math.max(kIcon, l4)
  meters_y = kMetersY + year_h + kYearGap
  top_h = meters_y - kMetersY + meters_h
  -- **The band has the words (two lines, big) and the hint (small)**; the years live above the counters.
  band_h = 2 * l4 + l3
  band_y = h - kBottomGap - band_h
  stage_y = meters_y + meters_h + kStageGap
  if stage_y < kHeaderBottom then stage_y = kHeaderBottom end
  stage_h = even(band_y - kBandGap - stage_y)
  if stage_h < 160 then stage_h = 160 end
  side_w = even(math.min(160, math.max(120, w * 0.30)))
  card_w = even(w - side_w)
  card_h = even(card_w / kCardRatio)
  if card_h > stage_h - 10 then
    card_h = even(stage_h - 10)
    card_w = even(card_h * kCardRatio)
    side_w = even(w - card_w)
  end
  if card_w < 120 then card_w = 120 end
  card_x = (w - card_w) // 2
  card_y = stage_y + (stage_h - card_h) // 2
end

local function slide_for(side)
  if side == 'left' then return -card_x end
  if side == 'right' then return (W - card_w) - card_x end
  return 0
end

function D.add_label(x, y, w, h, lines)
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

function D.the_deltas()
  local parts = {}
  for i, name in ipairs(kBarNames) do
    local d = bars[name] - was[i]
    if d ~= 0 then
      parts[#parts + 1] = string.format('%s %s%d', bar_title[name] or name, (d > 0) and '+' or '', d)
    end
  end
  if #parts == 0 then return 'Nothing changes.' end
  return table.concat(parts, ', ') .. '.'
end

function D.the_score()
  return string.format('King %d, %d turns. Best: %d.', king, turns, best)
end

function D.the_year()
  local elapsed = year - start_year
  return string.format('Year %d %s %d year%s', year, string.char(183), elapsed, (elapsed == 1) and '' or 's')
end

-- `img` is the name of the card in words of capitals; the face of a card prints it as a title.
function D.the_title(img)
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
-- inside. A picture that leaves the bottom third empty, as the deck's README asks, is covered by nothing.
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

-- **The picture of a card is `cards/<card>.png` in the deck's folder** (the deck's README). A deck without it draws the placeholder
-- face: the same border, the name at the top and the box of the picture, with no illustration in it.
function D.the_face()
  if phase == 'dead' and ending ~= nil then return ending.id, ending.img, ending.text end
  if card_of ~= nil and cards[card_of] ~= nil then
    local card = cards[card_of]
    if phase == 'outcome' and the_option() ~= nil then return card.id, card.img, the_option().say end
    return card.id, card.img, card.text
  end
  return nil, nil, ''
end

local function draw_the_card(c, ox, oy, id, img, words)
  local path = nil
  if id ~= nil and deck_id ~= nil and deck_base ~= nil then path = deck_base .. '/cards/' .. id .. '.png' end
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
    local title = D.the_title(img)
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

-- ------------------------------------------------------------------ the card that slides

local draw_the_side = nil

function D.draw_the_arrow(c, side, pressed)
  local cx = clamp(card_x + card_w // 2 + slide_px, 80, W - 80)
  local cy = card_y - stage_y + card_h // 2
  local radius = 60
  c:disc(cx, cy, radius, pressed and 0 or 15)
  if not pressed then
    c:circle(cx, cy, radius, 0)
    c:circle(cx, cy, radius - 1, 0)
    c:circle(cx, cy, radius - 2, 0)
  end
  local mark = pressed and 15 or 0
  local dir = (side == 'left') and -1 or 1
  local x0, x1 = cx - 48, cx + 10
  if dir < 0 then x0, x1 = 2 * cx - x1, 2 * cx - x0 end
  c:rect(x0, cy - 12, x1 - x0, 24, mark)
  local base_x = cx + dir * 8
  local head_len, head_half = 40, 42
  for dy = -head_half, head_half, 2 do
    local width = math.floor(head_len * (1 - math.abs(dy) / head_half) + 0.5)
    if width > 0 then
      local left = (dir > 0) and base_x or (base_x - width)
      c:rect(left, cy + dy, width, 2, mark)
    end
  end
end

function D.build_the_stage()
  stage_w = W - (W % 2)
  stage_canvas = ui.canvas(stage_w, stage_h)
  if stage_canvas == nil then return end
  stage_canvas:place(0, stage_y)
  stage_canvas:clear(15)
  local face_id, face_img, face_words = D.the_face()
  local face_key = (face_id ~= nil and deck_id ~= nil) and (deck_id .. ':' .. face_id) or nil
  local geometry = string.format('%d,%d,%d,%d,%d,%d,%d,%d', W, H, stage_w, stage_h, card_w, card_h, card_x,
                                 card_y - stage_y)
  local need = (stage_w // 2) * stage_h
  card_block = sys.session('card', need)
  local has_block = card_block ~= nil and card_block:alive() and card_block:size() >= need
  -- **A face that is the same is not read again**: the result of a choice is the same card, so the capture is
  -- blitted back and only the panel is painted again, without decoding the picture.
  local reused = false
  if has_block and face_key ~= nil and face_cached_id == face_key and face_cached_geometry == geometry and
      face_cached_block ~= nil and face_cached_block:alive() then
    reused = stage_canvas:blit(card_block, 0, 0, 0, stage_w, stage_h) ~= nil
  end
  if reused then
    draw_the_panel(stage_canvas, card_x, card_y - stage_y)
    draw_the_words(stage_canvas, card_x, card_y - stage_y, face_words)
  else
    stage_canvas:clear(15)
    draw_the_card(stage_canvas, card_x, card_y - stage_y, face_id, face_img, face_words)
  end
  if not (has_block and stage_canvas:capture(card_block, 0) ~= nil) then
    card_block = nil
    face_cached_id, face_cached_geometry, face_cached_block = nil, nil, nil
    console.print('[card_kingdom] the stage has no capture: the card slides without a cached page')
  else
    face_cached_id, face_cached_geometry, face_cached_block = face_key, geometry, card_block
  end
  -- **The still page is put back shifted**: the capture has paper around the card, so a blit at the slide offset
  -- moves the card and leaves the uncovered side white; the arrow is drawn over it and is not in the capture.
  paint_the_stage = function(c)
    c:clear(15)
    if card_block ~= nil and card_block:alive() then
      c:blit(card_block, 0, slide_px, 0, stage_w, stage_h)
    else
      draw_the_card(c, card_x + slide_px, card_y - stage_y, face_id, face_img, face_words)
    end
    if slide_side ~= nil then
      D.draw_the_arrow(c, slide_side, arrow_pressed)
      if draw_the_side ~= nil then draw_the_side(c, slide_side) end
    end
  end
  stage_canvas.on_draw = paint_the_stage
  stage_canvas:invalidate()
  keep(stage_canvas)
  if kProbe then
    console.print(string.format('[card_kingdom] stage w=%d h=%d capture=%s face=%s', stage_w, stage_h,
                                (card_block ~= nil) and 'yes' or 'no', reused and 'reused' or 'read'))
  end
end

-- ------------------------------------------------------------------ the four marks and the words under the card

local function scaled(s, n)
  local v = math.floor(s * n + 0.5)
  if v < 1 then v = 1 end
  return v
end

local function value_slug(text)
  local slug = tostring(text or ''):lower():gsub('[^%w]+', '_'):gsub('^_+', ''):gsub('_+$', '')
  return slug
end

local function value_icon_path(name)
  if deck_id == nil or deck_base == nil then return nil end
  local key = deck_base .. ':' .. name
  local cached = D.icon_paths[key]
  if cached ~= nil then return cached or nil end
  local base = deck_base .. '/icons/'
  local label = value_slug(bar_title[name])
  local path = nil
  if label ~= '' and fs.stat(base .. label .. '.png') ~= nil then
    path = base .. label .. '.png'
  elseif fs.stat(base .. name .. '.png') ~= nil then
    path = base .. name .. '.png'
  end
  D.icon_paths[key] = path or false
  if path ~= nil and kProbe then
    console.print(string.format('[card_kingdom] value icon %s=%s', name, path))
  end
  return path
end

local function draw_a_mark(c, name, x, y, s)
  local path = value_icon_path(name)
  if path ~= nil then
    local ok, why = c:image(x, y, path, s, s)
    if ok ~= nil then return end
    if not D.icon_failed[path] then
      D.icon_failed[path] = true
      local said = (type(why) == 'table') and (why.message or why.code) or why
      console.print('[card_kingdom] the value icon was not drawn: ' .. tostring(said))
    end
  end
  local mid = x + s // 2
  if name == 'church' then
    local bar = scaled(s, 0.14)
    local arm = scaled(s, 0.16)
    c:rect(mid - bar // 2, y, bar, s, 0)
    c:rect(x, y + scaled(s, 0.24), s, arm, 0)
  elseif name == 'people' then
    local head = scaled(s, 0.36)
    c:disc(mid, y + scaled(s, 0.22), head // 2, 0)
    c:rect(x + scaled(s, 0.18), y + scaled(s, 0.43), s - scaled(s, 0.36), scaled(s, 0.16), 0)
    c:rect(x + scaled(s, 0.04), y + scaled(s, 0.59), s - scaled(s, 0.08), scaled(s, 0.41), 0)
  elseif name == 'army' then
    c:rect(x + scaled(s, 0.06), y, s - scaled(s, 0.12), scaled(s, 0.42), 0)
    c:rect(x + scaled(s, 0.16), y + scaled(s, 0.42), s - scaled(s, 0.32), scaled(s, 0.28), 0)
    c:rect(x + scaled(s, 0.30), y + scaled(s, 0.70), s - scaled(s, 0.60), scaled(s, 0.20), 0)
    c:rect(x + scaled(s, 0.42), y + scaled(s, 0.90), s - scaled(s, 0.84), scaled(s, 0.10), 0)
  else
    local half = s // 2
    local hole = scaled(s, 0.32)
    c:disc(mid, y + half, half, 0)
    c:rect(mid - hole // 2, y + half - hole // 2, hole, hole, 15)
  end
end

local function meter_row(value_scale, icon_gap, meter_gap)
  local widths, total = {}, 0
  for i, name in ipairs(kBarNames) do
    local value = tostring(bars[name])
    local w = kIcon + icon_gap + (ui.text_width(value, value_scale) or 0)
    widths[i] = w
    total = total + w + ((i > 1) and meter_gap or 0)
  end
  total = total + (total % 2)
  return widths, total
end

function D.draw_the_years(canvas_w)
  local scale = 3
  local text = D.the_year()
  local tw = ui.text_width(text, scale) or 0
  local icon_w = 0
  if clock_face ~= nil then
    local gw = clock_face:text_width(kClock, scale) or 0
    if gw > 0 then icon_w = gw + 6 end
  end
  years_w = icon_w + tw
  local rel_x = math.max(kMargin, canvas_w - kMargin - years_w)
  years_x = meters_left + rel_x
  if icon_w > 0 then
    meters_canvas:font(clock_face)
    meters_canvas:text(rel_x, 0, kClock, scale, 0)
    meters_canvas:font(nil)
  end
  meters_canvas:text(rel_x + icon_w, 0, text, scale, 0)
end

function D.draw_meters()
  if meters_canvas == nil then return end
  meters_canvas:clear(15)
  local canvas_w = W - meters_left
  canvas_w = canvas_w - (canvas_w % 2)
  D.draw_the_years(canvas_w)
  local chosen = nil
  local tries = {
    { value_scale = 4, icon_gap = kIconGap, meter_gap = kMeterGap, margin = kMargin },
    { value_scale = 4, icon_gap = 2, meter_gap = 6, margin = 8 },
    { value_scale = 3, icon_gap = 2, meter_gap = 6, margin = 8 },
    { value_scale = 3, icon_gap = 0, meter_gap = 2, margin = 2 },
  }
  for _, plan in ipairs(tries) do
    local widths, total = meter_row(plan.value_scale, plan.icon_gap, plan.meter_gap)
    if total <= canvas_w - 2 * plan.margin then
      chosen = { plan = plan, widths = widths, total = total }
      break
    end
  end
  if chosen == nil then
    local plan = tries[#tries]
    local widths, total = meter_row(plan.value_scale, plan.icon_gap, plan.meter_gap)
    chosen = { plan = plan, widths = widths, total = total }
  end
  local plan = chosen.plan
  meters_w = chosen.total
  local rel_x = math.max(0, canvas_w - plan.margin - meters_w)
  meters_x = meters_left + rel_x
  local x = rel_x
  local row_y = year_h + kYearGap
  for i, name in ipairs(kBarNames) do
    if i > 1 then x = x + plan.meter_gap end
    draw_a_mark(meters_canvas, name, x, row_y + (meters_h - kIcon) // 2, kIcon)
    local vx = x + kIcon + plan.icon_gap
    local value = tostring(bars[name])
    local value_h = (plan.value_scale == 4) and l4 or l3
    meters_canvas:text(vx, row_y + (meters_h - value_h) // 2, value, plan.value_scale, 0)
    x = x + chosen.widths[i]
  end
end

function D.build_meters()
  -- **The counters stay right of the back key**: the canvas starts after the header's key so its wash does not erase it.
  meters_left = kBackX + kKey + 8
  local canvas_w = W - meters_left
  if canvas_w < 160 then
    meters_left = 0
    canvas_w = W
  end
  canvas_w = canvas_w - (canvas_w % 2)
  meters_canvas = ui.canvas(canvas_w, top_h)
  if meters_canvas == nil then return end
  meters_canvas:place(meters_left, kMetersY)
  keep(meters_canvas)
  D.draw_meters()
end

function D.holds_on(cond, b, f)
  if cond == nil then return true end
  if cond == false then return false end
  for _, t in ipairs(cond) do
    if t.op == 'lt' then
      if not (b[t.bar] < t.n) then return false end
    elseif t.op == 'gt' then
      if not (b[t.bar] > t.n) then return false end
    elseif t.op == 'set' then
      if not f[t.flag] then return false end
    elseif t.op == 'clear' then
      if f[t.flag] then return false end
    end
  end
  return true
end

local function effects_on(list, b, f)
  for _, e in ipairs(list or {}) do
    if e.kind == 'delta' then
      b[e.bar] = clamp(b[e.bar] + e.n, kBarMin, kBarMax)
    elseif e.kind == 'set' then
      f[e.flag] = true
    elseif e.kind == 'clear' then
      f[e.flag] = nil
    elseif e.kind == 'if' then
      effects_on(D.holds_on(e.cond, b, f) and e.yes or e.no, b, f)
    end
  end
end

-- **The consequences of an option are the movement of the four bars it would cause now**: the condition of an `if` is
-- read on the board of this turn and the edge clamps the result, as the real choice does.
local function changes_of(list)
  local b, f = {}, {}
  for _, name in ipairs(kBarNames) do b[name] = bars[name] end
  for key, value in pairs(flags) do f[key] = value end
  effects_on(list, b, f)
  local changes = {}
  for _, name in ipairs(kBarNames) do
    local delta = b[name] - bars[name]
    if delta ~= 0 then changes[#changes + 1] = { bar = name, n = delta } end
  end
  return changes
end

function D.changes_words(changes)
  if #changes == 0 then return 'nothing' end
  local parts = {}
  for _, change in ipairs(changes) do
    parts[#parts + 1] = string.format('%s%s%d', bar_title[change.bar] or change.bar,
                                      (change.n > 0) and '+' or '', change.n)
  end
  return table.concat(parts, ', ')
end

function D.changes_marks(changes)
  if #changes == 0 then return 'nothing' end
  local parts = {}
  for _, change in ipairs(changes) do
    parts[#parts + 1] = string.format('%s%s%d', change.bar, (change.n > 0) and '+' or '', change.n)
  end
  return table.concat(parts, ', ')
end

function D.words_fit(text, width, scale)
  for word in tostring(text or ''):gmatch('%S+') do
    if (ui.text_width(word, scale) or 0) > width then return false end
  end
  return true
end

local function wrap_side(text, width, scale)
  local out = {}
  for _, line in ipairs(wrap_words(text, width, scale)) do
    if (ui.text_width(line, scale) or 0) <= width then
      out[#out + 1] = line
    else
      local part = ''
      for ch in line:gmatch('.') do
        local trial = part .. ch
        if part ~= '' and (ui.text_width(trial, scale) or 0) > width then
          out[#out + 1] = part
          part = ch
        else
          part = trial
        end
      end
      if part ~= '' then out[#out + 1] = part end
    end
  end
  return out
end

function D.draw_the_side_panel(c, x, y, w, h, option)
  local changes = changes_of(option.effects)
  local inner = w - 2 * kSideMargin
  local scale, lh = 4, l4
  local lines = wrap_side(option.text, inner, scale)
  if ((not D.words_fit(option.text, inner, scale)) or #lines * lh > h // 2) and scale > 3 then
    scale, lh = 3, l3
    lines = wrap_side(option.text, inner, scale)
  end
  local marks = {}
  for i, change in ipairs(changes) do
    marks[i] = { name = change.bar, label = string.format('%s%d', (change.n > 0) and '+' or '', change.n) }
  end
  local text_h = #lines * lh
  local marks_h = (#marks > 0) and (#marks * l4 + (#marks - 1) * kSideRowGap) or l3
  local total = text_h + 2 * l3 + marks_h
  local top = y + math.max(0, (h - total) // 2)
  draw_lines(c, x + kSideMargin, top, inner, lines, scale, lh)
  if #marks == 0 then
    local text = 'No values change.'
    local tw = ui.text_width(text, 3) or 0
    c:text(x + (w - tw) // 2, top + text_h + 2 * l3, text, 3, 0)
    return
  end
  c:rect(x + kSideMargin, top + text_h + l3 - 1, inner, 2, 0)
  local my = top + text_h + 2 * l3
  for _, mark in ipairs(marks) do
    local lw = ui.text_width(mark.label, 4) or 0
    local row_w = kSideIcon + kSideIconGap + lw
    local rx = x + (w - row_w) // 2
    draw_a_mark(c, mark.name, rx, my + (l4 - kSideIcon) // 2, kSideIcon)
    c:text(rx + kSideIcon + kSideIconGap, my, mark.label, 4, 0)
    my = my + l4 + kSideRowGap
  end
end

draw_the_side = function(c, side)
  if phase ~= 'choosing' or card_of == nil or cards[card_of] == nil then return end
  local option = (side == 'left') and cards[card_of].left or cards[card_of].right
  if option == nil then return end
  local x = (side == 'left') and (W - side_w) or 0
  D.draw_the_side_panel(c, x, card_y - stage_y, side_w, card_h, option)
end

function D.draw_the_band(c, words, hint)
  if c == nil then return end
  c:clear(15)
  local w = W - 2 * kMargin
  local lines = wrap_words(words or '', w, 4)
  if #lines > 2 then lines = { lines[1], lines[2] } end
  local top = math.max(0, (2 * l4 - #lines * l4) // 2)
  draw_lines(c, kMargin, top, w, lines, 4, l4)
  local text = hint or ''
  local tw = ui.text_width(text, 3) or 0
  c:text((W - tw) // 2, 2 * l4, text, 3, 0)
end

function D.the_band()
  if phase == 'outcome' then return D.the_deltas(), 'Tap to go on' end
  if phase == 'dead' then return D.the_score(), 'Tap for a new king' end
  return '', 'Drag left or right, then tap'
end

function D.show_band(words, hint)
  D.draw_the_band(band_canvas, words, hint)
end

local function note_the_preview(side)
  if not kProbe then return end
  if phase ~= 'choosing' or card_of == nil or cards[card_of] == nil or side == nil then
    if preview_side ~= nil then console.print('[card_kingdom] preview -') end
    preview_side = nil
    return
  end
  if side == preview_side then return end
  preview_side = side
  local option = (side == 'left') and cards[card_of].left or cards[card_of].right
  local changes = changes_of(option.effects)
  console.print(string.format('[card_kingdom] preview %s %s: %s', side, option.text, D.changes_words(changes)))
  console.print(string.format('[card_kingdom] side %s marks %s', side, D.changes_marks(changes)))
end

local function report()
  if not kProbe then return end
  console.print(string.format('[card_kingdom] back x=%d y=%d w=%d h=%d', kBackX, kBackY, kKey, kKey))
  if phase == 'broken' then
    console.print('[card_kingdom] broken: the deck is not on the disk')
    return
  end
  console.print(string.format('[card_kingdom] page card x=%d y=%d w=%d h=%d band y=%d marks x=%d y=%d w=%d h=%d',
                              card_x, card_y, card_w, card_h, band_y, meters_x, meters_y, meters_w, meters_h))
  console.print(string.format('[card_kingdom] years x=%d y=%d w=%d h=%d clock=%s', years_x, kMetersY, years_w, year_h,
                              (clock_face ~= nil) and 'yes' or 'no'))
  console.print(string.format('[card_kingdom] side band w=%d h=%d', side_w, card_h))
  console.print(string.format('[card_kingdom] bars church=%d people=%d army=%d treasury=%d', bars.church, bars.people,
                              bars.army, bars.treasury))
  console.print(string.format('[card_kingdom] phase %s king=%d turns=%d best=%d choice=%s', phase, king, turns, best,
                              choice or '-'))
  console.print(string.format('[card_kingdom] time year=%d start_year=%d', year, start_year))
  if card_of ~= nil then
    console.print(string.format('[card_kingdom] card id=%s kind=%s', cards[card_of].id, cards[card_of].kind))
  end
  if ending ~= nil then
    console.print(string.format('[card_kingdom] ending id=%s bar=%s edge=%s', ending.id, ending.bar, ending.edge))
  end
end

function D.build_page()
  release_page()
  local caps = ui.caps()
  if caps == nil then return end
  W, H = caps.width, caps.height
  D.measure(W, H)
  if ui.title ~= nil and deck_name ~= '' then ui.title(deck_name) end
  ui.clear(15)
  drag_dx, on_the_card, leaning, dirty = 0, nil, false, false
  slide_px, slide_side = 0, nil
  preview_side = nil

  local back = ui.button(kKey, kKey)
  if back ~= nil then
    back.icon = 'back'
    back.on_click = function() want_back = true end
    back:place(kBackX, kBackY)
    keep(back)
  end

  if phase == 'broken' then
    local label = D.add_label(kMargin, kHeaderBottom, W - 2 * kMargin, H - kHeaderBottom - kMargin, 0)
    if label ~= nil then
      label.align, label.valign = 'left', 'top'
      label.lines = 0
      label.text = 'The deck is not on the disk: cards.txt and endings.txt are missing.'
    end
    report()
    return
  end

  D.build_the_stage()
  D.build_meters()
  band_canvas = ui.canvas(W - (W % 2), band_h)
  if band_canvas ~= nil then
    band_canvas:place(0, band_y)
    keep(band_canvas)
  end
  local words, hint = D.the_band()
  D.show_band(words, hint)
  report()
end

local function wait_for_ink()
  for _ = 1, 200 do
    if ui.idle() then return end
    sys.delay(20):await()
  end
end

local function show_game(first)
  D.build_page()
  if restore_side ~= nil and phase == 'choosing' and card_of ~= nil then
    local side = restore_side
    if side == 'left' or side == 'right' then
      slide_side = side
      slide_px = slide_for(side)
      note_the_preview(side)
      if stage_canvas ~= nil and paint_the_stage ~= nil then paint_the_stage(stage_canvas) end
    end
  end
  restore_side = nil
  if quiet_return then
    quiet_return = false
    ui.forget_damage()
    if kProbe then console.print('[card_kingdom] quiet return: the page is composed and not presented') end
  else
    ui.present(first and 'gc16' or kPageMode)
    wait_for_ink()
  end
end

function D.the_deck()
  local _, d = find_deck(selected_deck)
  if d ~= nil then return d end
  for _, one in ipairs(decks) do return one end
  return nil
end

function D.format_size(bytes)
  if bytes >= 1000000 then return string.format('%.1f MB', bytes / 1000000) end
  if bytes >= 1000 then return string.format('%d KB', math.floor(bytes / 1000 + 0.5)) end
  return string.format('%d B', bytes)
end

-- The cover is the whole picture: the deck's name is a label beside the card, not drawn over it.
function D.draw_deck_cover(c, w, h, deck)
  c:clear(15)
  local path = (deck.base ~= nil) and (deck.base .. '/' .. kCoverFile) or nil
  local painted = false
  if path ~= nil and fs.stat(path) ~= nil then
    local ok, why = c:image(0, 0, path, w, h)
    painted = (ok ~= nil)
    if not painted then
      local said = (type(why) == 'table') and (why.message or why.code) or why
      console.print('[card_kingdom] the cover was not drawn: ' .. tostring(said))
    end
  end
  if not painted then
    for _, inset in ipairs({ 4, 6, 8 }) do
      c:frame(inset, inset, w - 2 * inset, h - 2 * inset, 0)
    end
    c:frame(18, 18, w - 36, h - 36, 0)
  end
end

function D.build_decks_page()
  release_page()
  local caps = ui.caps()
  if caps == nil then return end
  W, H = caps.width, caps.height
  if ui.title ~= nil then ui.title(kAppTitle) end
  ui.clear(15)
  local step = ui.line_height(1) or 7
  local l3c = ui.line_height(3) or (3 * step)
  local l4c = ui.line_height(4) or (4 * step)
  local deck = D.the_deck()
  if deck == nil then
    local empty = ui.label(W - 2 * kMargin, l4c * 2)
    if empty ~= nil then
      empty.text = 'No decks in /sd/decks.'
      empty.scale = 4
      empty.lines = 0
      empty.align, empty.valign = 'left', 'top'
      empty.color, empty.background = 0, 15
      empty:place(kMargin, 12)
      keep(empty)
    end
    if kProbe then console.print('[card_kingdom] decks page empty') end
    return
  end
  selected_deck = deck.id
  local selected_index = 1
  for i, d in ipairs(decks) do
    if d.id == deck.id then selected_index = i end
  end
  local title = ui.label(W - 2 * kMargin, l4c)
  if title ~= nil then
    title.text = kAppTitle
    title.scale = 4
    title.align, title.valign = 'left', 'top'
    title.color, title.background = 0, 15
    title:place(kMargin, 12)
    keep(title)
  end
  local grid_top = 12 + l4c + 12
  local grid_w = W - 2 * kMargin
  local cell_w = grid_w // kDeckColumns
  local name_w = cell_w - 2 * kDeckPad
  local name_h_max = l4c
  for _, d in ipairs(decks) do
    local nh = ui.wrap_height(d.name or '', name_w, 4, 0)
    if nh > name_h_max then name_h_max = nh end
  end
  local cell_h = kDeckCellH
  if name_h_max + 8 > cell_h then cell_h = name_h_max + 8 end
  local pages_needed = math.ceil(#decks / kDeckColumns)
  local grid_h = cell_h
  if pages_needed > 1 then
    grid_h = cell_h + 37
    if grid_h <= 160 then grid_h = 161 end
  end
  local grid = ui.icon_grid(grid_w, grid_h)
  local chosen_cell = nil
  if grid ~= nil then
    grid.columns = kDeckColumns
    grid.scale = 4
    grid.index = selected_index
    grid:place(kMargin, grid_top)
    keep(grid)
    deck_grid = grid
    for _, d in ipairs(decks) do
      local cell = ui.grid_entry(cell_w, cell_h)
      if cell ~= nil then
        cell.background = 15
        cell.marked = (d.id == deck.id)
        local nh = ui.wrap_height(d.name or '', name_w, 4, 0)
        if nh <= 0 then nh = l4c end
        local label = ui.label(name_w, nh)
        if label ~= nil then
          label.text = d.name or d.id
          label.scale = 4
          label.lines = 0
          label.align, label.valign = 'center', 'middle'
          label.color, label.background = 0, 15
          label:place(kDeckPad, (cell_h - nh) // 2)
          cell:add(label)
        end
        local id = d.id
        cell.on_click = function() want_deck = id end
        grid:add(cell)
        if d.id == deck.id then chosen_cell = cell end
      end
    end
    if chosen_cell ~= nil then ui.focus(chosen_cell) end
  end
  -- The selector's words are secondary to the cover: scale 3 leaves the big card the room to grow.
  local info_w = W - 2 * kMargin
  local pieces = {}
  local function add_piece(text)
    if text == nil or text == '' then return end
    local h = ui.wrap_height(text, info_w, 3, 0)
    if h <= 0 then h = l3c end
    pieces[#pieces + 1] = { text = text, h = h }
  end
  add_piece(deck.theme)
  add_piece(deck.description)
  local meta = 'Year ' .. tostring(deck.start_year or kDefaultYear)
  if deck.cards > 0 then meta = meta .. ' ' .. string.char(183) .. ' ' .. deck.cards .. ' cards' end
  if deck.endings > 0 then meta = meta .. ' ' .. string.char(183) .. ' ' .. deck.endings .. ' endings' end
  add_piece(meta)
  local meta2 = ''
  if deck.version ~= '' then meta2 = 'Version ' .. deck.version end
  if deck.size > 0 then
    meta2 = meta2 .. ((meta2 ~= '') and (' ' .. string.char(183) .. ' ') or '') .. D.format_size(deck.size)
  end
  add_piece(meta2)
  local piece_gap = 4
  local info_h = 0
  for i, p in ipairs(pieces) do info_h = info_h + p.h + ((i > 1) and piece_gap or 0) end
  local play_x = (W - kPlayW) // 2
  local play_y = H - 16 - kPlayH
  local card_top = grid_top + grid_h + 10
  local room = play_y - 10 - card_top
  local card_h = even(room - 10 - info_h)
  if card_h > 480 then card_h = 480 end
  if card_h < 220 then card_h = 220 end
  local card_w = even(card_h * kCardRatio)
  local title_gap = 8
  local min_title_w = math.min(170, W // 3)
  local max_card_w = W - 2 * kMargin - title_gap - min_title_w
  if max_card_w < 120 then max_card_w = 120 end
  if card_w > max_card_w then
    card_w = even(max_card_w)
    card_h = even(card_w / kCardRatio)
  end
  local card_x = kMargin
  local card_y = card_top
  local title_x = card_x + card_w + title_gap
  local title_w = W - kMargin - title_x
  if title_w < 1 then title_w = 1 end
  local title_scale = 4
  while title_scale > 3 do
    local widest = 0
    for word in tostring(deck.name or ''):gmatch('%S+') do
      local tw = ui.text_width(word, title_scale) or 0
      if tw > widest then widest = tw end
    end
    if widest <= title_w then break end
    title_scale = title_scale - 1
  end
  cover_canvas = ui.canvas(card_w, card_h)
  if cover_canvas ~= nil then
    cover_canvas:place(card_x, card_y)
    D.draw_deck_cover(cover_canvas, card_w, card_h, deck)
    cover_canvas:invalidate()
    keep(cover_canvas)
  end
  local title_label = ui.label(title_w, card_h)
  if title_label ~= nil then
    title_label.text = deck.name or deck.id or ''
    title_label.scale = title_scale
    title_label.lines = 0
    title_label.align, title_label.valign = 'left', 'middle'
    title_label.color, title_label.background = 0, 15
    title_label:place(title_x, card_y)
    keep(title_label)
  end
  local y = card_y + card_h + 10
  for _, p in ipairs(pieces) do
    if y + p.h <= play_y - 4 then
      local label = ui.label(info_w, p.h)
      if label ~= nil then
        label.text = p.text
        label.scale = 3
        label.lines = 0
        label.align, label.valign = 'left', 'top'
        label.color, label.background = 0, 15
        label:place(kMargin, y)
        keep(label)
      end
    end
    y = y + p.h + piece_gap
  end
  local play = ui.button(kPlayW, kPlayH)
  if play ~= nil then
    play.title = 'Play'
    play.scale = 4
    play.primary = true
    play.on_click = function() want_play = true end
    play:place(play_x, play_y)
    keep(play)
  end
  if kProbe then
    console.print(string.format('[card_kingdom] decks page grid x=%d y=%d w=%d h=%d cell_w=%d cell_h=%d columns=%d',
                                kMargin, grid_top, grid_w, grid_h, cell_w, cell_h, kDeckColumns))
    console.print(string.format('[card_kingdom] decks card x=%d y=%d w=%d h=%d', card_x, card_y, card_w, card_h))
    console.print(string.format('[card_kingdom] decks title x=%d y=%d w=%d h=%d scale=%d', title_x, card_y, title_w,
                                card_h, title_scale))
    console.print(string.format('[card_kingdom] decks play x=%d y=%d w=%d h=%d', play_x, play_y, kPlayW, kPlayH))
    console.print(string.format('[card_kingdom] deck chosen id=%s name=%s', deck.id, deck.name))
  end
end

local function show_decks()
  D.build_decks_page()
  if quiet_return then
    quiet_return = false
    ui.forget_damage()
    if kProbe then console.print('[card_kingdom] quiet return: the page is composed and not presented') end
  else
    ui.present('gc16')
    wait_for_ink()
  end
end

function D.enter_game(id)
  if id == nil then return false end
  selected_deck = id
  if load_deck(id) then
    if not load_game() then
      new_game()
    elseif phase == 'choosing' and card_of == nil then
      deal()
      save_game()
    else
      save_game()
    end
  else
    deck_name = id
    phase = 'broken'
  end
  screen = 'game'
  D.save_status(id)
  save_shape()
  show_game(false)
  fresh_until = sys.time_ms() + 400
  return deck_loaded
end

function D.back_to_decks()
  if screen == 'game' and deck_loaded then save_game() end
  screen = 'decks'
  if selected_deck == nil then selected_deck = decks[1] and decks[1].id or nil end
  save_shape()
  show_decks()
end

-- ------------------------------------------------------------------ the play

function on_resize()
  if screen == 'game' then show_game(false) else show_decks() end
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
  show_game(false)
end

choose = function(side)
  if phase ~= 'choosing' or card_of == nil then return end
  local option = (side == 'left') and cards[card_of].left or cards[card_of].right
  if option == nil then return end
  was = { bars.church, bars.people, bars.army, bars.treasury }
  apply_effects(option.effects)
  choice = side
  turns = turns + 1
  year = year + 1
  phase = 'outcome'
  save_game()
  show_game(false)
end

-- The cards seen stay seen and the flags of the king who is dead go: the deck is the realm's and goes on, the years go
-- on, and the friends of one king are not the friends of the next.
new_reign = function()
  king = king + 1
  turns = 0
  for _, name in ipairs(kBarNames) do bars[name] = kStart end
  flags, ending, choice = {}, nil, nil
  deal()
  save_game()
  show_game(false)
end

function on_pause()
  if deck_loaded then save_game() end
  save_shape()
end

function on_save()
  if deck_loaded then save_game() end
  save_shape()
end

function on_close()
  if deck_loaded then save_game() end
  save_shape()
  sys.session_destroy('card')
end

local function inside(x, y, bx, by, bw, bh)
  return x >= bx and x < bx + bw and y >= by and y < by + bh
end

-- ------------------------------------------------------------------ the app

D.load_deck_catalog()
local shape = D.load_shape()
if shape ~= nil then
  if shape.focus ~= nil and find_deck(shape.focus) ~= nil then selected_deck = shape.focus end
  if shape.screen == 'game' then
    local id = D.load_status()
    if id ~= nil and find_deck(id) ~= nil and load_deck(id) then
      if not load_game() then
        new_game()
      elseif phase == 'choosing' and card_of == nil then
        deal()
        save_game()
      else
        save_game()
        if phase == 'choosing' and (shape.side == 'left' or shape.side == 'right') then
          restore_side = shape.side
        end
      end
      selected_deck = id
      screen = 'game'
    else
      screen = 'decks'
    end
  end
end
if selected_deck == nil or find_deck(selected_deck) == nil then
  selected_deck = decks[1] and decks[1].id or nil
end

if screen == 'game' then
  show_game(true)
  fresh_until = sys.time_ms() + 400
else
  show_decks()
end

while true do
  local gesture = touch.gesture()
  while gesture ~= nil do
    if screen == 'game' and not want_back then
      local kind = gesture.kind
      local gx, gy = gesture.x or 0, gesture.y or 0
      if kind == 'move' then
        local dx = gesture.dx or 0
        if on_the_card == nil then
          -- A frame of a walk carries the step it has just made, so the place of the landing is this one minus the step.
          on_the_card = inside(gx - dx, gy - (gesture.dy or 0), card_x + slide_px, card_y, card_w, card_h)
        end
        if on_the_card and phase == 'choosing' then
          drag_dx = drag_dx + dx
          leaning, dirty = true, true
        end
      elseif kind == 'drag' then
        -- **The walk positions the card and the finger leaving holds it there**; a tap is what takes the option.
        local dx, dy = gesture.dx or 0, gesture.dy or 0
        local landed = on_the_card
        if landed == nil then
          -- In a `drag`, x/y is the point where the finger came down.
          landed = inside(gx, gy, card_x + slide_px, card_y, card_w, card_h)
        end
        local side = slide_side
        if phase == 'choosing' and landed and math.abs(dx) >= kPreviewPx and math.abs(dx) > math.abs(dy) then
          side = (dx < 0) and 'left' or 'right'
        end
        drag_dx, on_the_card, dirty, leaning = 0, nil, false, false
        if phase == 'choosing' and side ~= slide_side then
          slide_side = side
          slide_px = slide_for(side)
          if kProbe then
            console.print(string.format('[card_kingdom] slide dx=%d side=%s', slide_px, slide_side or '-'))
          end
          note_the_preview(side)
          if stage_canvas ~= nil then stage_canvas:invalidate() end
          ui.present('du')
        end
      elseif kind == 'tap' then
        on_the_card = nil
        if sys.time_ms() >= fresh_until and not inside(gx, gy, kBackX, kBackY, kKey, kKey) then
          if phase == 'choosing' then
            if slide_side ~= nil then
              -- The filled arrow is painted before the result page replaces it.
              arrow_pressed = true
              if stage_canvas ~= nil then
                stage_canvas:invalidate()
                ui.present('du')
                wait_for_ink()
              end
              if kProbe then
                console.print(string.format('[card_kingdom] arrow filled side=%s', slide_side or '-'))
              end
              choose(slide_side)
            end
          elseif phase == 'outcome' then
            go_on()
          elseif phase == 'dead' then
            new_reign()
          end
        end
      else
        on_the_card = nil
        drag_dx, leaning, dirty = 0, false, false
      end
    end
    gesture = touch.gesture()
  end

  if want_deck ~= nil then
    local id = want_deck
    want_deck = nil
    if id ~= selected_deck then
      selected_deck = id
      save_shape()
      show_decks()
    end
  end
  if want_play then
    want_play = false
    D.enter_game(selected_deck)
  elseif want_back then
    want_back = false
    D.back_to_decks()
  end

  if screen == 'game' and leaning and dirty and ui.idle() then
    dirty = false
    local side = slide_side
    if drag_dx <= -kPreviewPx then side = 'left' elseif drag_dx >= kPreviewPx then side = 'right' end
    if side ~= slide_side then
      slide_side = side
      slide_px = slide_for(side)
      if kProbe then
        console.print(string.format('[card_kingdom] slide dx=%d side=%s', slide_px, slide_side or '-'))
      end
      note_the_preview(side)
      if stage_canvas ~= nil then stage_canvas:invalidate() end
      ui.present('du')
    end
  end
  sys.delay(20):await()
end
