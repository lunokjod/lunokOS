-- links: **a door inside the text** (1.1.82, docs/46 C22) —a tap on a word that comes from an `<a href>` opens what there is
-- on the other side, which in a book is a footnote or an entry of the index—.
--
-- **Why it is a file of its own**: `reader.lua` is at the ceiling of 98 304 B of an app file (docs/46, D6), so what can
-- be said in one sentence has its module: a door and the card of what is over there. The reader only asks it for `tap(x, y)` and
-- gives it the six things it needs to know about the open book. The `<a href>` is found by the tokenizer and the word carries it
-- (`epub.word().link`), so there is nothing of XHTML here (docs/46, C22).
--
-- **The note does not take you out of the page**: what is on the other side is read in a card over the text and the sheet does not
-- move, which is what a paper book does. A door that goes to another chapter does jump, because what is there does not fit in a
-- card and what has to be seen is the whole chapter.

local M = {}

local ctx = nil       -- what the reader lets it use
local parts = nil     -- the controls of the note, while it is on the glass
local closed_at = 0   -- when it was closed, so the tap of the door does not fall on the text below

-- **The size of the text of a note is the reading one** (docs/93 §3): the cap height of 2.5 mm is scale 4 of this face, and a note
-- in scale 3 is half a note.
local kNoteScale = 4

function M.connect(what)
  ctx = what
  return M
end

-- **Is there a note on the glass?** The reader asks it before letting a finger or a key through, as with the notice (docs/30).
function M.up() return parts ~= nil end

function M.release()
  if parts == nil then return end
  for i = 1, #parts do parts[i]:release() end
  parts = nil
  closed_at = sys.time_ms()
  ui.present()
end

-- **An `href` in two halves**: the file and the name of the place, which is what a `#fragment` means.
local function split(href)
  local hash = string.find(href, '#', 1, true)
  if hash == nil then return href, nil end
  local name = string.sub(href, hash + 1)
  return string.sub(href, 1, hash - 1), (name ~= '') and name or nil
end

-- **The name of a file without the folder**: an `href` is relative to the chapter it is in and the `spine` is a path of the zip, so
-- `../Text/cap2.xhtml` and `cap2.xhtml` are the same chapter (docs/46, C2).
local function bare(path)
  local out = path
  for at in string.gmatch(path, '[^/]+') do out = at end
  return out
end

-- **The chapter of an `href`**: the one the book has with this name, looked for by the file name when the exact path is not there.
local function the_chapter_of(file)
  if file == nil or file == '' then return ctx.chapter() end

  local list = ctx.chapters()
  for i = 1, #list do
    if list[i] == file then return list[i] end
  end
  local name = bare(file)
  for i = 1, #list do
    if bare(list[i]) == name then return list[i] end
  end
  return nil
end

-- **The card of what is on the other side**: one single door, because a note that has been read is only closed. **And it is not a
-- `ui.dialog`** (1.1.82): the text of a system card stays in **six lines** —it is a sentence, not a paragraph— and a
-- footnote of a book spends ten; what is of the system is the drawing, a frame with its background and a key of 9 mm
-- (docs/93 §5), and the paper is measured with `ui.wrap_height` so the whole text fits (docs/30).
local function show(headline, text)
  M.release()
  local view = ctx.view()
  local width = math.min(view.w - 40, 560)
  local inner = width - 40
  local pad = 16
  local door_h = 84
  local line = ui.line_height(kNoteScale)
  local room = view.h - 120 - 96

  local body_h = ui.wrap_height(text, inner, kNoteScale, 0)
  local lines = 0
  local total = pad + line + 10 + body_h + 14 + door_h + pad
  if total > room then
    -- **A note that does not fit says that it goes on**: the last line ends with `...`, which is what a label with a ceiling of
    -- lines does, and what is not done is painting half a note and saying nothing (docs/93 §4).
    body_h = room - (pad + line + 10 + 14 + door_h + pad)
    lines = body_h // line
    body_h = lines * line
    total = room
  end

  local x = (view.w - width) // 2
  local y = 120
  local paper = ui.button(width, total)
  if paper == nil then return false end
  paper.background, paper.border = 15, 0
  paper.focusable = false
  paper.title = ''
  paper:place(x, y)

  local title = ui.label(inner, line)
  title.text, title.scale = headline, kNoteScale
  title.color, title.background = 0, 15
  title.align = 'center'
  title:place(x + 20, y + pad)

  local body = ui.label(inner, body_h)
  body.text, body.scale, body.lines = text, kNoteScale, lines
  body.color, body.background = 0, 15
  body:place(x + 20, y + pad + line + 10)

  local close = ui.button(inner, door_h)
  close.title = 'Close'
  close.scale = kNoteScale
  close.primary = true
  close:place(x + 20, y + total - pad - door_h)

  -- **What the card has in its hands**: it is all given back, and closing is the same path whether it comes from the key or from a
  -- tap on the paper (docs/90, docs/93).
  parts = { paper, title, body, close }
  paper.on_click = function() M.release() end
  close.on_click = function() M.release() end
  ui.focus(close)
  ui.present()
  return true
end

-- **The finger on a word of a door**: the word says where it goes and what is left is reading what is over there. A tap on
-- text that is not a door does nothing, which is what a book does.
function M.tap(x, y)
  -- **The tap that closes the card is not a tap of the text** (docs/46 C22): the system answers the press of the door and the same
  -- finger arrives here once more, and on the paper there would be another note open that nobody has asked for.
  if ctx == nil or parts ~= nil or sys.time_ms() < closed_at + 350 then return false end
  if x < 0 or y < 0 or y >= ctx.height() then return false end

  -- **The paper starts at the column of the margin** (docs/46 C21): the item of a word talks about the box of the text and the
  -- finger of the glass talks about the whole page, so what is asked is `x` minus the margin —what the picking of a mark does.
  local word = epub.word(x - ctx.margin(), y)
  if word == nil or word.link == nil or word.link == '' then return false end

  local file, name = split(word.link)
  local chapter = the_chapter_of(file)
  if chapter == nil then
    console.print('reader: the link "' .. word.link .. '" points nowhere in this book')
    return false
  end

  local at = 0
  if name ~= nil then
    local found = epub.anchor(chapter, name)
    if found == nil then
      console.print('reader: the link "' .. word.link .. '" names no place of this book')
      return false
    end
    at = found
  end

  -- **Another chapter is a jump**, and what is seen is the chapter of what has been touched —and a door that names no place goes to
  -- the beginning of its chapter—: inside the same chapter and with a name nothing moves, because the note is read in a card over
  -- the text (docs/46, C22).
  if name == nil or chapter ~= ctx.chapter() then
    ctx.open_chapter(chapter, at)
    return true
  end

  -- **The text of the note**, cut to what fits in a card: a footnote is not a chapter.
  local note = epub.text_of(at, at + 400)
  if note == nil or note == '' then return false end
  return show((name ~= nil) and 'Note' or 'This page', note)
end

return M
