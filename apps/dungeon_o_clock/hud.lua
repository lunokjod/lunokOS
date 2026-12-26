-- The head of the game page: the name of the room on the line of the hearts, the two rows of counters —a mark of
-- `res/marks.ttf` and its number at scale 3— and the purse over the bag box. The marks are Font Awesome Free 5.15.4
-- (`tools/make_keys.py`, docs/30); without the face the page says the counters in words, as it did.
local kItems = require('items')
local kMark = { dungeon = 1, sun = 2, cleared = 3, kills = 4, rooms = 5, missions = 6, coins = 7 }
local kScale = 3
local kMarkGap = 6
local kItemGap = 14
local M = { face = nil, line = 33 }

do
  local face, why = ui.load_font('/res/marks.ttf')
  if face == nil then
    console.print('[dungeon_o_clock] res/marks.ttf: ' .. tostring(why) .. ': the counters say words')
  end
  M.face = face
end

-- **The height the head takes**, so the map of the page starts under it and not under a block of a fixed size.
function M.height(l4, line3)
  return (M.face ~= nil) and (2 * line3) or (5 * l4)
end

-- **The two rows of the counters**: the dungeon, the day and the dungeons cleared above; the kills, the rooms and
-- the missions below. The mark codes are the ones of `res/marks.ttf` (1..7).
function M.build(depth, values)
  return {
    { { mark = kMark.dungeon, text = tostring(depth) },
      { mark = kMark.sun, text = tostring(values.day) },
      { mark = kMark.cleared, text = tostring(values.cleared) } },
    { { mark = kMark.kills, text = string.format('%d/%d', values.kills, values.monsters) },
      { mark = kMark.rooms, text = string.format('%d/%d', values.rooms, values.total) },
      { mark = kMark.missions, text = string.format('%d/%d', values.missions, values.missions_total) } },
  }
end

local function draw_rows(canvas)
  canvas:clear(15)
  local rows = M.rows
  if rows == nil then return end
  for r = 1, #rows do
    local x, y = 0, (r - 1) * M.line
    for i = 1, #rows[r] do
      local item = rows[r][i]
      if M.face ~= nil then
        local glyph = string.char(item.mark)
        canvas:font(M.face)
        canvas:text(x, y, glyph, kScale, 0)
        canvas:font(nil)
        x = x + (M.face:text_width(glyph, kScale) or 0) + kMarkGap
      end
      canvas:text(x, y, item.text, kScale, 0)
      x = x + (ui.text_width(item.text, kScale) or 0) + kItemGap
    end
  end
end

local function draw_purse(canvas)
  canvas:clear(15)
  local text = tostring(kItems.coins())
  local x = 0
  if M.face ~= nil then
    local glyph = string.char(kMark.coins)
    canvas:font(M.face)
    canvas:text(0, 0, glyph, kScale, 0)
    canvas:font(nil)
    x = (M.face:text_width(glyph, kScale) or 0) + kMarkGap
  else
    text = 'Coins ' .. text
  end
  canvas:text(x, 0, text, kScale, 0)
end

-- **The head built on the page**: the role of the room at scale 4 centred on the line of the hearts, the counters
-- (two rows of 33 px, 3 mm of air; or the five lines of words) and the purse on the bag box. `bottom` is the lowest
-- pixel the ground of the page leaves free.
function M.page(keep, mini, w, margin, l4, hearts_w, bottom)
  M.rows, M.shown, M.coins_shown = nil, nil, nil
  -- **The two keys of the corner**: the gear and the diary are 65 px each and stand side by side at the height of
  -- the counters, so the block of the counters stops where the diary begins — a canvas that reaches under it paints
  -- its paper over the book every time the hour or a number of the run is rewritten (26/12/2026).
  local keys = 2 * (mini.gear or mini.button_w) + mini.gap
  local status_w = w - 2 * margin - hearts_w - 8
  if status_w < 120 then status_w = w - 2 * margin end
  if M.face ~= nil then
    M.name = keep(ui.label(status_w, l4))
    if M.name ~= nil then
      M.name.scale = 4
      M.name.align, M.name.valign = 'left', 'middle'
      M.name.color, M.name.background = 0, 15
      M.name:place(margin, margin)
    end
    M.counters = keep(ui.canvas(w - 2 * margin - keys, 2 * M.line))
    if M.counters ~= nil then
      M.counters:place(margin, margin + l4)
      M.counters.on_draw = draw_rows
    end
  else
    M.words_label = keep(ui.label(w - 2 * margin - keys, 5 * l4))
    if M.words_label ~= nil then
      M.words_label.scale = 4
      M.words_label.lines = 5
      M.words_label.align, M.words_label.valign = 'left', 'top'
      M.words_label.color, M.words_label.background = 0, 15
      M.words_label:place(margin, margin)
    end
  end
  local grid = mini.settings.grid_rect
  if grid ~= nil then
    M.purse = keep(ui.canvas(grid.w, M.line))
    if M.purse ~= nil then
      M.purse:place(grid.x, math.max(grid.y - M.line - 2, bottom + 2))
      M.purse.on_draw = draw_purse
    end
  end
end

-- **The sentence of the death card** (26/12/2026): what the run had done when the knight fell.
function M.fallen(values)
  return string.format('The knight has fallen and the run is over. Day %d, %d monsters slain, %d of %d rooms.',
    values.day, values.kills, values.rooms, values.total)
end

function M.update(depth, values)
  if M.name ~= nil and M.name.text ~= (values.name or '') then
    M.name.text = values.name or ''
    M.name:invalidate()
  end
  local shown = string.format('%s|%d|%d|%d|%d|%d|%d|%d|%d|%d', tostring(values.name), depth, values.day,
    values.cleared, values.kills, values.monsters, values.rooms, values.total, values.missions,
    values.missions_total)
  if shown ~= M.shown then
    M.shown = shown
    M.rows = M.build(depth, values)
    if M.counters ~= nil then M.counters:invalidate() end
  end
  if M.purse ~= nil and values.coins ~= M.coins_shown then
    M.coins_shown = values.coins
    M.purse:invalidate()
  end
end

function M.words(text)
  if M.words_label ~= nil and M.words_label.text ~= text then
    M.words_label.text = text
    M.words_label:invalidate()
  end
end

function M.release()
  M.name, M.counters, M.purse, M.words_label = nil, nil, nil, nil
  M.rows, M.shown, M.coins_shown = nil, nil, nil
end

return M
