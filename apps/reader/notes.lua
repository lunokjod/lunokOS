-- notes: **the marks of a book** (1.1.48, docs/46 C17) —a bookmark, an underline and the note stuck to it— and the
-- file where they live.
--
-- **A mark is a piece of the book and not a box of the page**: the position of a bookmark or a highlight is the **byte** of
-- the chapter it starts at and the byte where it ends, which is the one thing this reader already has —every word of a page
-- carries its byte (docs/46, A3)— and what makes a mark survive a change of the size of the letter, a wider
-- page or another device. A box of pixels survives none of that (docs/46, docs/70).
--
-- **The files are of the app and not of the book** (docs/70): a book can be on the card and perhaps read-only, so what
-- is written goes to the app's `data/`, one file per book and with the name of the book inside the name: what a person has
-- marked in a book is **theirs** and survives deleting and putting the book back, which is what a card does when it is taken out
-- and put back.
--
-- **The format is one line per mark and it is read with the eyes**: `v1`, the chapter, the two bytes, the kind, the second it was
-- made in, the chosen text and the note —separated by tabs and with the tab and the newline escaped, because a person's note can
-- carry the two of them—. A file that does not start with `v1` is thrown away whole, like the `state` of a page: another shape
-- means another version of this file and half read is worse than empty (docs/30, docs/45).

local M = {}

local kLayout = 'v1'
-- **The kinds of mark**: a `line` is an underline and a `note` is the same with a note written inside; a `mark` has no piece
-- of text and is the bookmark of a page (docs/46, C17).
M.kLine, M.kNote, M.kMark = 'line', 'note', 'mark'

local function escape(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\t', '\\t'):gsub('\n', '\\n'))
end

local function unescape(text)
  local out = tostring(text or ''):gsub('\\(.)', function(c)
    if c == 't' then return '\t' end
    if c == 'n' then return '\n' end
    return c
  end)
  return out
end

-- **The name of the file is the path of the book and nothing else**, with what a file system does not want turned into a `_`: two books called
-- `moby.epub` on the flash and on the card are two books, and what a person has underlined in one must not come out in the other
-- (docs/46, C17 and docs/70).
function M.key_of(path)
  local text = tostring(path or '')
  text = text:gsub('^/+', '')
  text = text:gsub('[^%w%-%.]', '_')
  if text == '' then text = 'book' end
  if #text > 180 then text = text:sub(1, 180) end
  return text
end

-- **Where the file lives**: the folder of the app and one folder for the marks, which is made the first time something is written.
function M.path_of(path)
  local base = fs.data()
  if base == nil then return nil end
  return base .. '/notes/' .. M.key_of(path)
end

local function the_folder()
  local base = fs.data()
  if base == nil then return nil end
  fs.mkdir(base)
  fs.mkdir(base .. '/notes')
  return base .. '/notes'
end

-- **The marks of a book, in the order they were made**: the list is what the card of the marks walks, and what is saved
-- is what is read again, so there is no copy that could say one thing and save another (docs/46).
function M.load(path)
  local file = M.path_of(path)
  if file == nil then return {} end
  local text = fs.read(file)
  if type(text) ~= 'string' then return {} end
  local list = {}
  for line in text:gmatch('[^\n]+') do
    local layout, chapter, at, to, kind, stamp, said, note = line:match(
      '^([^\t]+)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t([^\t]*)\t?(.*)$')
    if layout == kLayout and chapter ~= nil and chapter ~= '' then
      local one = {
        chapter = unescape(chapter),
        at = tonumber(at) or 0,
        to = tonumber(to) or 0,
        kind = unescape(kind or M.kLine),
        stamp = tonumber(stamp) or 0,
        text = unescape(said or ''),
        note = unescape(note or ''),
      }
      if one.kind == M.kMark then one.to = one.at end
      list[#list + 1] = one
    end
  end
  return list
end

function M.save(path, list)
  if the_folder() == nil then return false end
  local file = M.path_of(path)
  if file == nil then return false end
  local lines = {}
  for i = 1, #list do
    local one = list[i]
    lines[#lines + 1] = table.concat({
      kLayout,
      escape(one.chapter),
      tostring(one.at or 0),
      tostring(one.to or one.at or 0),
      escape(one.kind or M.kLine),
      tostring(math.floor(one.stamp or 0)),
      escape(one.text),
      escape(one.note),
    }, '\t') .. '\n'
  end
  return fs.write(file, table.concat(lines)) ~= nil
end

-- **Adding a mark**, which is what the card of the reader does: the same range twice is the same mark and not two, so
-- it is looked at before writing and what is already there is not put there again (docs/46).
function M.add(path, list, one)
  for i = 1, #list do
    local there = list[i]
    if there.chapter == one.chapter and there.kind == one.kind and there.at == one.at and there.to == one.to and
       there.note == one.note then
      return list, false
    end
  end
  list[#list + 1] = one
  -- **In the order of the book**: the list of the card is read top to bottom and a mark of the last chapter after one of the first
  -- is a list a person cannot follow (docs/46).
  table.sort(list, function(a, b)
    if a.chapter ~= b.chapter then return a.chapter < b.chapter end
    return a.at < b.at
  end)
  return list, M.save(path, list)
end

function M.remove(path, list, index)
  if index == nil or list[index] == nil then return list, false end
  table.remove(list, index)
  return list, M.save(path, list)
end

-- **The ones that fall inside a page**: what the page has to paint, so what is asked is for the range of bytes that
-- the sheet occupies —from the byte it starts at to the byte the next one starts at— and not for a page number, which changes
-- with the letter (docs/46, A3 and C17).
function M.on_the_page(list, chapter, from, next_at)
  local out = {}
  for i = 1, #list do
    local one = list[i]
    if one.chapter == chapter then
      local last = (one.kind == M.kMark) and (one.at + 1) or one.to
      if one.at < next_at and last > from then out[#out + 1] = one end
    end
  end
  return out
end

return M
