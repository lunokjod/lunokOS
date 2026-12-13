-- look: **what the reader has in view** (1.1.48, docs/46 C18 and C21) —the words of the foot and the margin and the two steps of
-- the letter of a book— and the two files where they live.
--
-- **This file is a part of the app and not another app**: the reader gives it the values of the page —which page, of how many,
-- the chapter, the percentage, the title of the book, the hour— and what it returns is the sentence of the foot, so the view knows
-- nothing about files and this file knows nothing about the page (docs/46, C18).
--
-- **Why it is a file of its own**: `reader.lua` reached the ceiling of 98 304 B of an app file (docs/30, docs/46 D6), and what
-- has been split is what can be said in one sentence: what a person chooses of their page and where it is saved. The reader only
-- asks it for three numbers, one sentence and the changes (docs/46, D6).
--
-- **The foot is the app's and the margin is the book's** (docs/46, C18 and C21): what is read under the sheet does not change because
-- the book changes, and what a book needs does. `foot.txt` is a file and that is it; `layout.txt` are the settings of all the books and
-- `books/<path>` those of one book, with the same key as the marks —two books with the same name in two folders are two
-- settings— (docs/70).

local M = {}

-- **What the foot can say, in the order it says it** (docs/46, C18): the page of the chapter, the chapter of the book, how far in,
-- the title, the hour. **The order is this one and not the one that is chosen**, because two people with the same words have to see
-- the same foot (docs/46).
M.kWords = { 'page', 'chapter', 'progress', 'book', 'time' }
-- **The three choices of the settings** (docs/46, C21): three numbers and three steps, so a tap is a number and not a text
-- box that brings the band of the keyboard (docs/46).
M.kMargins = { 12, 24, 36 }
M.kBodies = { 4, 5, 3 }
M.kTitles = { 5, 6, 4 }

-- **What there is now**: the words of the foot and the three numbers of the open book. What is read from the disk is what there is
-- (`M.take`), and what a person touches is written there (`M.save`) (docs/46).
local foot_on = { chapter = true, progress = true }
local the_defaults = { margin = 24, body = 4, title = 5 }
local layout = { margin = 24, body = 4, title = 5 }

-- The name of a book is the one of the marks, and the reader gives it: this file does not have to know how a path is cleaned (docs/46).
local key_of = nil

function M.connect(what)
  key_of = what.key_of
  return M
end

-- ---- the three numbers of the book (C21) ----

function M.margin() return layout.margin end
function M.body() return layout.body end
function M.title() return layout.title end

-- **The value that changes, whichever it is** (docs/46): the three are numbers of the page and nothing else, so whoever changes them
-- passes a name and their list of choices.
function M.the_next_of(choices, value)
  for i = 1, #choices do
    if choices[i] == value then return choices[(i % #choices) + 1] end
  end
  return choices[1]
end

function M.set(what)
  for name, value in pairs(what) do
    if layout[name] ~= nil then layout[name] = value end
  end
end

local function a_layout_file()
  local base = fs.data()
  if base == nil then return nil end
  return base .. '/layout.txt'
end

local function a_book_file(path)
  local base = fs.data()
  if base == nil or path == nil or path == '' or key_of == nil then return nil end
  return base .. '/books/' .. key_of(path)
end

local function read_a_layout(file)
  local said = {}
  if file == nil then return said end
  local text = fs.read(file)
  if type(text) ~= 'string' then return said end
  for name, value in text:gmatch('(%a+)%s*=%s*(%-?%d+)') do said[name] = tonumber(value) end
  return said
end

local function write_a_layout(file, what)
  if file == nil then return end
  local words = {}
  for name, value in pairs(what) do words[#words + 1] = name .. '=' .. tostring(value) end
  table.sort(words)
  fs.write(file, table.concat(words, '\n'))
end

-- **Those of all, and those of the open book on top** (1.1.48, docs/46 C21): the defaults are read once and the book's file is put
-- on top of them when it opens, so a book without settings of its own is read with those of all and one that has them does not
-- touch the others (docs/46, C21).
function M.take(path)
  the_defaults = { margin = 24, body = 4, title = 5 }
  for name, value in pairs(read_a_layout(a_layout_file())) do the_defaults[name] = value end
  layout.margin = the_defaults.margin
  layout.body = the_defaults.body
  layout.title = the_defaults.title
  if path == nil or path == '' then return M end

  for name, value in pairs(read_a_layout(a_book_file(path))) do
    if layout[name] ~= nil then layout[name] = value end
  end
  return M
end

-- **What a change leaves in the files** (1.1.48, docs/46 C21): the three values of the book that is open go to its own file, and
-- the same three become the defaults of every book only when the person says so —`For every book`—, because a page that gets
-- big in one book and big in all is a decision and not a side effect (docs/46).
function M.save(path, of_every_book)
  local base = fs.data()
  if base == nil then return end
  fs.mkdir(base)
  fs.mkdir(base .. '/books')

  local mine = { margin = layout.margin, body = layout.body, title = layout.title }
  if of_every_book then
    write_a_layout(a_layout_file(), mine)
    for name, value in pairs(mine) do the_defaults[name] = value end
  else
    write_a_layout(a_book_file(path), mine)
  end
end

-- **And a book that is like all again** (docs/46, C21): the file of the book goes and the values are the defaults again.
function M.forget(path)
  local file = a_book_file(path)
  if file ~= nil then fs.remove(file) end
  M.take(path)
end

-- ---- the foot (C18) ----

function M.foot_on(word) return foot_on[word] == true end

local function a_foot_file()
  local base = fs.data()
  if base == nil then return nil end
  return base .. '/foot.txt'
end

local function save_the_foot()
  local file = a_foot_file()
  if file == nil then return end
  local list = {}
  for i = 1, #M.kWords do
    if foot_on[M.kWords[i]] then list[#list + 1] = M.kWords[i] end
  end
  fs.write(file, table.concat(list, ','))
end

-- **The foot is a preference and not a shape of the view** (1.1.48, docs/46 C18): what a person has chosen to read under the page
-- is theirs and it goes with the app —`/data/reader/foot.txt`, one line of words— and not with the book nor with the session: a
-- reader that changes book does not choose the foot again, and the foot is not saved on the way out (docs/30, docs/46).
function M.read_the_foot()
  local file = a_foot_file()
  if file == nil then return end
  local text = fs.read(file)
  if type(text) ~= 'string' then return end

  local said = {}
  for word in text:gmatch('[%w]+') do said[word] = true end
  -- **An empty file is an empty foot**, which is a choice and not an error: what is on the disk is what the foot says (docs/46).
  foot_on = said
end

function M.toggle_foot(word)
  if foot_on[word] then
    foot_on[word] = nil
  else
    foot_on[word] = true
  end
  save_the_foot()
end

-- **Each word of the foot, with what it says now** (1.1.48, docs/46 C18): nil is a word of the foot that has nothing to say at
-- this moment —the page number before the count of the chapter has landed, the title while the shelf is the glass— and the foot
-- leaves them out instead of saying a zero or a dash. It is what keeps a choice of words from ending in a broken foot (docs/46).
local function the_part_of_the_foot(word, values)
  if word == 'page' then
    if values.page == nil or values.pages == nil or values.pages < 2 or values.page < 1 then return nil end
    return string.format('page %d/%d', values.page, values.pages)
  end
  if word == 'chapter' then
    if values.chapter == nil or values.chapters == nil or values.chapters <= 0 then return nil end
    return string.format('Chapter %d/%d', values.chapter, values.chapters)
  end
  if word == 'progress' then
    if values.progress == nil then return nil end
    return string.format('%d%%', values.progress)
  end
  if word == 'book' then return values.book end
  if word == 'time' then
    if values.hour == nil then return nil end
    return string.format('%02d:%02d', values.hour.hour, values.hour.min)
  end
  return nil
end

-- **The sentence of the foot**: the words that are there and have something to say, in the order of the table and separated by a dash. **The dash is a
-- `-` and not the middle dot of the paper** (docs/46 D3): the face of this build is the ASCII plus the signs of a keypad (docs/46).
function M.foot_text(values)
  local said = {}
  for i = 1, #M.kWords do
    local word = M.kWords[i]
    if foot_on[word] then
      local part = the_part_of_the_foot(word, values or {})
      if part ~= nil and part ~= '' then said[#said + 1] = part end
    end
  end
  return table.concat(said, ' - ')
end

return M
