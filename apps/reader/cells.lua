-- cells: **the cells of the shelf and their covers** (1.1.48, docs/46 C11 and C16) —the cache of the book in the cell, the
-- letter when there is none, and the queue of the books that have no cache made yet—.
--
-- **This file is a part of the app and not another app**: the shelf of the reader is a grid of the system and each cell is a
-- picture and a name, and what this file asks is where the cache is, how a book is opened and what the finger that picks a
-- cell has to do (docs/30, docs/46).
--
-- **Why it is a file of its own**: `reader.lua` reached the ceiling of 98 304 B of an app file (docs/30, docs/46 D6), and what
-- has been split is what can be said in one sentence: a cell of the shelf. The reader only asks it for a cell, a cover that is
-- missing and a reset (docs/46, D6).

local M = {}

local kCover = 72          -- the biggest mark a cell of a grid gets (`icon_grid_cells`, docs/90)
local kCoverMode = 'gld16' -- a cell is new ink over clean paper and does not flash (0.179.15, docs/30)
-- **The sizes of the title are those of the grid** (docs/90): the name is asked in pixels and the face answers with the step it
-- has, and the row of the title is that of this step —the same arithmetic of the launcher (0.200.18)—.
local kName = 3
local kNameLine = kName * ui.line_height(1)
local kPad = 4

local ctx = nil            -- what the reader lets it use
local cover_cells = {}     -- the path of a book to the canvas of its cell, so a cover that arrives repaints that one
local cover_queue = {}     -- the books whose cache is not made yet, asked one a turn
local cover_at = 1
local cover_tried = {}     -- a book that could not give a cover is not asked again at every turn

-- **What the reader has to give**: where the cache is, whether a file is there, how a book is opened and what the finger of a
-- cell does. A table and not a global because the module can be tested alone (docs/46, D6).
function M.connect(what)
  ctx = what
  return M
end

function M.the_cover_size() return kCover end

-- **A cover that is missing** (docs/46, C11): the queue is the books of the shelf whose cache is not on the disk, and the reader
-- makes one per turn.
function M.queue_the_covers(books)
  cover_queue = {}
  cover_at = 1
  for _, one in ipairs(books) do
    local at = ctx.cache_of(one.path)
    if at == nil or not ctx.a_file(at) then cover_queue[#cover_queue + 1] = one end
  end
end

function M.there_are_covers() return cover_at <= #cover_queue end

function M.forget()
  cover_cells = {}
  cover_queue = {}
  cover_at = 1
end

-- **Where the cache of a book is**: the same name `book::thumbnail` writes —the folder of the book, a dot, its name and `.cache.ics`—
-- (0.146.0, docs/46 C11). An `ICS1` is a picture of this system, so the cell paints it with `canvas:image` and no decoder of the
-- app is needed.
local function cache_of(path)
  local folder, name = path:match('^(.*/)([^/]+)$')
  if folder == nil or name == nil then return nil end
  return folder .. '.' .. name .. '.cache.ics'
end

-- **The cover of a cell**: the cache if it is there, and if not the letter of the book, which is what the launcher does with an
-- app without an icon. The canvas is painted again when the cache arrives (`:invalidate()`), and the day the cache is there the
-- cell does not read a single byte of the book (docs/46, C11).
local function paint_cover(picture, one, inverted)
  picture:clear(15, kCoverMode)
  local at = cache_of(one.path)
  local drawn = false
  if at ~= nil then drawn = picture:image(0, 0, at, kCover, kCover, kCoverMode) == true end
  if not drawn then
    local letter = string.upper(string.sub(one.title or '?', 1, 1))
    if letter ~= '' then
      local wide = ui.text_width(letter, 4)
      local high = ui.line_height(4)
      picture:text((kCover - wide) // 2, (kCover - high) // 2, letter, 4, 0, kCoverMode)
    end
  end
  if inverted then picture:invert(0, 0, kCover, kCover, kCoverMode) end
end

-- **A cell of the shelf**: the cover above, the title below and the click that opens the book. It is the same shape as the
-- cell of the launcher (docs/30, docs/90), and **the cell is of the app and not of the kernel** because a cell the kernel paints
-- is not a control and the finger that falls on it picks nothing (0.200.18, docs/46 C16).
function M.cell(grid, one, cell_w, cell_h, name_w)
  local cell = ui.grid_entry(cell_w, cell_h)
  if cell == nil then return nil end
  cell.background = 15

  local picture = ui.canvas(kCover, kCover)
  if picture ~= nil then
    picture:place((cell_w - kCover) // 2, 4)
    picture.on_draw = function(self, inverted) paint_cover(self, one, inverted) end
    cell:add(picture)
    cover_cells[one.path] = picture
  end

  local name = ui.label(name_w, kNameLine)
  if name ~= nil then
    name.text = one.title
    name.scale = kName
    name.align = 'center'
    name.color = 0
    name.background = 15
    name:place(kPad, kCover + 6)
    cell:add(name)
  end

  -- **The finger and the centre of the dial do the same**: the click of a cell is the click of a control, and opening the book
  -- is what it does (docs/30, docs/46 C8). The reader says whether one is pending, because a book being opened opens no other.
  cell.on_click = function() ctx.open_the_book(one) end

  grid:add(cell)
  return cell
end

-- **A cover that is not there is made now** (0.200.18, docs/46 C11): the cache of a book is written when the book is opened, so
-- a shelf of books nobody has opened yet would not have any. One book per turn —the same rhythm with which the launcher
-- reads its icons— is opened, the name of its cover is asked, the cache is saved and it is closed; and if the book has none
-- or does not let itself be opened, the letter stays and it is not asked again (docs/30, docs/75).
function M.make_one()
  if not ctx.the_shelf_is_the_glass() then return false end
  if cover_at > #cover_queue then return false end

  local one = cover_queue[cover_at]
  cover_at = cover_at + 1
  if one == nil or cover_tried[one.path] then return true end
  cover_tried[one.path] = true

  local at = ctx.cache_of(one.path)
  if at == nil or ctx.a_file(at) then return true end
  if ctx.make_the_cache(one) then
    local picture = cover_cells[one.path]
    if picture ~= nil then picture:invalidate() end
  end
  return true
end

return M
