-- marks: **the marks of a page of a book** (1.1.48, docs/46 C17) —choosing a piece with two long presses, underlining it,
-- writing a note in it, and the list of what the book has marked—.
--
-- **This file is a part of the app and not another app**: the reader gives it the page that is up, the corner it paints in and
-- the two levels of ink, and what it returns is a piece of bytes that the page knows how to paint (`epub.mark`) and a file per
-- book (`notes`). Nothing here touches the book nor the reading position: an underline is not where you are (docs/46, C17).
--
-- **Why it is a file of its own**: `reader.lua` reached the ceiling of 98 304 B of an app file (docs/30, docs/46 D6), and what
-- has been split is what can be said in one sentence: the marks have their state, their drawing and their cards, and the
-- reader only asks them for three things —what is under the finger, what has to be done and which lines have to be painted— (docs/46, D6).
--
-- **The picking is of two long presses and not of a swipe** (docs/46, C3): the swipe is already turning the page and a gesture
-- cannot be spent twice; the first long press opens the piece with the word under the finger and the second closes it, and then
-- the card of what can be done comes out. **The foot says how it ends** while it is picked, because a press that seems to do
-- nothing is worse than one that says it.

local notes = require('notes')

local M = {}

local ctx = nil        -- what the reader lets it use: the page, the drawing and the two inks
local marks = {}       -- the marks of the open book
local pick = nil       -- { chapter =, from =, to = } while it is picked
local card = nil       -- the card of the actions, while it is on the glass
local wanted = nil     -- what the card has asked, done in the turn
local note_card = nil  -- the card that writes a note
local note_box = nil   -- its box

-- **What the reader has to give**: six questions and one door. A table and not a global because the module can be tested alone and
-- the reader does not have to know where any of this lives (docs/46, D6).
function M.connect(what)
  ctx = what
  return M
end

function M.load(path)
  marks = notes.load(path)
  pick = nil
  return marks
end

function M.forget()
  marks, pick = {}, nil
end

-- **Whether something is being picked**: the foot says it with this question and not with a copy of its state (docs/30).
function M.picking() return pick ~= nil end

-- **The lines of what is saved and of what is being picked**, on the page that is composed: `epub.mark` walks the items of the
-- page and paints under the words of the piece, so this file does not have to know where anything falls (docs/46, A3).
function M.paint()
  if ctx == nil then return end
  local page = ctx.page()
  if page == nil or page.screen == nil or page.chapter == nil or page.next == nil then return end

  local ink = ctx.ink()
  local here = notes.on_the_page(marks, page.chapter, page.from, page.next)
  for i = 1, #here do epub.mark(page.screen, here[i].at, here[i].to, ink) end
  if pick ~= nil and pick.chapter == page.chapter then
    local first, last = pick.from, pick.to
    if first > last then first, last = last, first end
    epub.mark(page.screen, first, last, ink)
  end
end

local function release_card()
  if card ~= nil then
    card:release()
    card = nil
  end
end

local function a_card(items, on_what)
  -- **The card is as tall as its doors** (11/12, found on the glass): a hundred and seventy pixels were two rows, so the
  -- three doors of a selection came out in two columns with `Highl…` cut. The row is the system's own arithmetic —a line of the
  -- face plus twenty, never under fifty-two, which is what a fingertip needs— and the card keeps sixteen pixels of paper above
  -- the rows and below them (docs/90).
  local row = math.max(ui.line_height(4) + 20, 52)
  local one = ui.menu(ctx.width() - 2 * ctx.margin(), #items * row + 36)
  if one == nil then return nil end
  one.items = items
  one.index = 1
  one.color = ctx.ink()
  one.background = ctx.paper()
  one.dim = 8
  one.on_pick = function(self, which) on_what(which) end
  return one
end

-- **The card of what can be done with the picked piece**: the three doors of the reader of the paper. An underline and a note are the
-- same piece of bytes and what separates them is whether it carries written words (docs/46, C17).
local function open_the_card()
  if card ~= nil or pick == nil then return end

  local one = a_card({ 'Highlight', 'Note', 'Cancel' }, function(which) wanted = which end)
  if one == nil then return end
  -- **And a finger outside closes it and this page has to know it** (docs/30): a card the page still holds after it is
  -- gone is a card that cannot be opened again.
  one.on_cancel = function()
    card = nil
    pick = nil
    ctx.build()
  end
  card = one
  one:place(ctx.margin(), ctx.height() // 3)
  if ui.focus ~= nil then ui.focus(one) end
  ui.present()
end

-- **The door of the note**: a box over the paper and the band of the keyboard of the system. The text of the piece is already there —`epub.text_of`
-- takes the words out of the chapter— and what is added is what the person writes (docs/46, C17).
local function close_the_note(keep)
  local kb = (ui.keyboard ~= nil) and ui.keyboard() or nil
  if kb ~= nil then kb:hide() end
  if note_card ~= nil then note_card:release() end
  note_card, note_box = nil, nil
  if not keep then pick = nil end
  ctx.build()
end

-- **A note without written words is an underline** (1.1.48, docs/46 C17): the person opened the note card, looked at the
-- range and left the box as it was, so what is saved is what there is —a line— and not an empty note that the list
-- would have to show as a piece of text that says nothing (docs/46).
local function save_the_note()
  if pick == nil or note_box == nil then return end

  local first, last = math.min(pick.from, pick.to), math.max(pick.from, pick.to)
  local said = note_box.text or ''
  local one = {
    chapter = pick.chapter,
    at = first,
    to = last,
    kind = (said == '') and notes.kLine or notes.kNote,
    stamp = (time.now ~= nil) and time.now() or 0,
    text = epub.text_of(first, last),
    note = said,
  }
  local list, ok = notes.add(ctx.path(), marks, one)
  marks = list
  console.print(string.format('reader: note saved at bytes %d..%d, %d in the book, file %s', one.at, one.to, #marks,
                              ok and 'written' or 'NOT written'))
  if not ok then ctx.say('The note could not be written', 'the file of the marks could not be written to') end
  close_the_note(false)
end

local function open_the_note()
  if pick == nil then return end

  local width = ctx.width() - 2 * ctx.margin()
  local sheet = ui.panel(width, ctx.height() // 2, 'vertical')
  if sheet == nil then return end
  sheet.padding = 16
  sheet.gap = 10
  sheet.modal = true
  sheet.background = ctx.paper()

  local title = ui.label(width - 32, 44)
  if title ~= nil then
    title.text = 'Note'
    title.scale = 4
    title.align = 'left'
    title.color = ctx.ink()
    title.background = ctx.paper()
    sheet:add(title)
  end

  note_box = ui.textbox(width - 32, 120)
  if note_box ~= nil then
    note_box.text = ''
    sheet:add(note_box)
  end

  local row = ui.panel(width - 32, 56, 'horizontal')
  if row ~= nil then
    row.gap = 8
    sheet:add(row)
    local yes = ui.button((width - 40) // 2, 56)
    if yes ~= nil then
      yes.title = 'Save'
      yes.primary = true
      yes.scale = 3
      yes.on_click = function() wanted = 'Save' end
      row:add(yes)
    end
    local no = ui.button((width - 40) // 2, 56)
    if no ~= nil then
      no.title = 'Cancel'
      no.scale = 3
      no.on_click = function() wanted = 'Close' end
      row:add(no)
    end
  end

  sheet:place(ctx.margin(), ctx.height() // 6)
  note_card = sheet
  release_card()

  -- **The band of the keyboard, which is the system's**: the box takes keys and the band comes up, and the reader does not have to lay
  -- out the book again while the card is on top (which is what `M.painting()` says in `on_resize`, docs/46, C17).
  if note_box ~= nil then
    local kb = (ui.keyboard ~= nil) and ui.keyboard() or nil
    if kb ~= nil then
      kb.target = note_box
      kb:show('alpha')
    end
  end
  if ui.focus ~= nil then ui.focus(note_box) end
  ui.present('gc16')
end

-- **Whether a card of this file is on the glass**: `on_resize` asks it so as not to make the book again under the card when what
-- has changed is the band of the keyboard (docs/30, docs/46).
function M.busy()
  return note_card ~= nil or card ~= nil
end

-- **What the card has asked, done in the turn** (docs/30, docs/90): the hook of a card runs with the app's coroutine parked and
-- with the card in the system's hands, so what is done here is saving the choice and doing it when the drawer is not there.
function M.do_the_pick()
  local want = wanted
  if want == nil then return false end
  wanted = nil

  -- **The card of a row of the list**: `Go to it` is the byte the mark starts at and `Delete it` is the file written without
  -- it, so what is left on the disk is what the list says (docs/46, C17).
  if type(want) == 'table' then
    release_card()
    local one = marks[want.at]
    if one == nil then return true end
    if want.what == 1 then
      if ctx.go(one.chapter, one.at) then return true end
      ctx.say('The chapter of that mark cannot be read', 'the book does not carry that chapter any more')
      return true
    end
    if want.what == 2 then
      marks = notes.remove(ctx.path(), marks, want.at)
      console.print(string.format('reader: mark removed, %d in the book', #marks))
      M.open_the_list()
      return true
    end
    M.open_the_list()
    return true
  end

  if want == 'Close' then
    close_the_note(false)
    return true
  end
  if want == 'Save' then
    save_the_note()
    return true
  end
  if want == 'Cancel' then
    release_card()
    pick = nil
    ctx.build()
    return true
  end
  if pick == nil then return false end

  local first, last = math.min(pick.from, pick.to), math.max(pick.from, pick.to)
  local one = {
    chapter = pick.chapter,
    at = first,
    to = last,
    kind = notes.kLine,
    stamp = (time.now ~= nil) and time.now() or 0,
    text = epub.text_of(first, last),
    note = '',
  }
  release_card()
  pick = nil
  local list, ok = notes.add(ctx.path(), marks, one)
  marks = list
  console.print(string.format('reader: mark saved at bytes %d..%d, %d in the book, file %s', one.at, one.to, #marks,
                              ok and 'written' or 'NOT written'))
  if not ok then ctx.say('The mark could not be written', 'the file of the marks could not be written to') end
  ctx.build()
  return true
end

-- **A long press on the text picks a word**: the word under the finger is the one the page says is there —not a box
-- this file guessed— and the second one closes the piece. Outside the text the press is the menu of the reader, which is what it was (docs/46, C3).
function M.pick_at(x, y)
  if ctx == nil or ctx.book() == nil or ctx.cover() then return false end

  local word = epub.word((x or 0) - ctx.margin(), y or 0)
  -- **A press that falls nowhere says it in the log** (1.1.48): the page falls back to the menu, and a case that looks at it from the
  -- log needs to know whether the finger fell on the paper or between two words —a broken reader is not the same as a finger that
  -- has drifted ten pixels (docs/80).
  if word == nil then
    console.print(string.format('reader: no word under the finger at %d,%d', math.floor(x or 0), math.floor(y or 0)))
    return false
  end
  local page = ctx.page()
  if page == nil then return false end

  if pick == nil then
    pick = { chapter = page.chapter, from = word.at, to = word.after }
    console.print(string.format('reader: the range opens at byte %d', word.at))
    ctx.build()
    return true
  end

  if word.after <= pick.from then
    pick.to = pick.from
    pick.from = word.at
  else
    pick.to = word.after
  end
  console.print(string.format('reader: the range closes at bytes %d..%d', pick.from, pick.to))
  ctx.build()
  open_the_card()
  return true
end

-- **The list of the marks of the book**: a row for each mark, with the chapter it is in, the words it has and, if it is a
-- note, the note. Picking one asks what to do with it —a mark that cannot be taken out is a mark that stays for ever—
-- and the two doors are going to it and deleting it (docs/46, C17).
function M.open_the_list()
  if ctx == nil then return end
  if ctx.book() == nil then return end
  if #marks == 0 then
    ctx.build()
    ctx.say('This book has no marks', 'hold a word on the page to underline it or to write a note')
    return
  end

  local rows = {}
  local chapters = ctx.chapters()
  for i = 1, #marks do
    local one = marks[i]
    local which = 1
    for k = 1, #chapters do
      if chapters[k] == one.chapter then which = k end
    end
    local words = (one.note ~= '' and one.note) or one.text
    if words == '' then words = 'bookmark' end
    rows[i] = { title = string.format('%d  %s', which, words), at = i }
  end

  ctx.list('Marks', rows, 0, function(at)
    if marks[at] == nil then return end
    local one = a_card({ 'Go to it', 'Delete it', 'Cancel' }, function(which)
      wanted = { what = which, at = at }
    end)
    if one == nil then return end
    one.on_cancel = function() card = nil end
    card = one
    one:place(ctx.margin(), ctx.height() // 3)
    if ui.focus ~= nil then ui.focus(one) end
    ui.present()
  end)
end

return M
