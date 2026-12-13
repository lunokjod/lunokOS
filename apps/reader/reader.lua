-- reader: the app of a book — the shelf, the page, the foot, the menu and where you were (docs/46, C1..C16).
--
-- **The app does not lay out anything.** The engine behind a page is the system's —the zip, the tokenizer, the
-- paginator and the face— and this file is what a person touches: which book, which page, and the number that says
-- how far in they are (docs/46, §1). Everything else here is the shelf, the menu, the foot and the file of positions.
--
-- **The position of a book is a chapter and a byte**, not a page number, because a page is as many words as fit a
-- box of a machine: `epub.page` says the byte the next page starts at and the app keeps it. Going forward is that
-- byte; going back is walking the chapter from zero with `measure`, which lays the pages out and paints nothing
-- (docs/46, B4) — a chapter of a book is a few dozen pages and walking them is cheaper than keeping a table that
-- the screen would have to be told about anyway.
--
-- **The gesture that turns the page is the swipe** (0.200.21, docs/46 C3): left and right the page and up the beginning of the
-- chapter, and the keys when the page is entered. **A tap turns nothing** —and the three taps do not close the app either since
-- 0.200.24: they are of this page and what they do is take away whatever is on top— and it has only one job: **on the foot, which opens the
-- menu** (0.200.20, C4). The book says that it is opening in a turn of its own (C8), what
-- the page will cost is decided by the tones the two pages have (C10), a book that does not open is a notice on the shelf and
-- not a line of the console (C12), and the words and the titles have a face each (C13).
--
-- **And the shelf is cells with the cover** (0.200.18, C16): each cell is a `ui.grid_entry` with a canvas that paints the
-- cache of the book and a label with the title, and the click of the cell is what opens the book.

-- **The app is more than one file** (0.149.0, docs/46 D6): `require` reads the modules from the folder the app was
-- installed in and runs each of them once; what is left here is the page, its count, its foot and the hands that
-- turn it.
-- **The modules are asked one by one, and what is not there is said instead of killing the app** (1.1.50, the owner: *«now go through the reader epub. it does not
-- start»*): a disk with the entry changed and the modules died inside the `require`, before the first line that draws anything, with
-- the splash on the glass for ever. What is missing is said on the glass and in the console and the app ends (docs/30, docs/46 D6, docs/70).
local kModules = { 'library', 'notes', 'look', 'lists', 'cells', 'chapters', 'notice', 'marks', 'links' }
local the_modules = {}
local the_missing = nil
for _, name in ipairs(kModules) do
  local ok, module = pcall(require, name)
  if ok and type(module) == 'table' then
    the_modules[name] = module
  else
    the_missing = (the_missing ~= nil) and (the_missing .. ' ' .. name) or name
  end
end
if the_missing ~= nil then
  console.print('reader: missing module(s), this page cannot read: ' .. the_missing)
  ui.clear(15)
  -- **At the size this screen lets be read** (docs/93): it was in scale 2 (14 px, 1.5 mm), which is a blot; the title at 4 and
  -- the names at 3, and all of it in ink (docs/93 §3 and §4).
  local line = ui.line_height(4)
  local said = ui.label(500, line * 2)
  local why = ui.label(500, line * 3)
  if said ~= nil then
    said.text, said.scale = 'The reader cannot start', 4
    said.color, said.background = 0, 15
    said:place(20, 24)
  end
  if why ~= nil then
    why.text = 'not on the disk: ' .. the_missing
    why.scale = 3
    why.color, why.background = 0, 15
    why:place(20, 24 + line * 3)
  end
  ui.present('gl16')
  sys.delay(8000):await()
  app.exit()  -- raises, so nothing of the page below runs (docs/30)
end
local library = the_modules.library
local notes = the_modules.notes
local look = the_modules.look
local lists = the_modules.lists
local cells = the_modules.cells
local chapters = the_modules.chapters
local notice = the_modules.notice
local marks = the_modules.marks
local links = the_modules.links

-- **The three taps do not close this app** (0.200.24, the owner: *«turn off the 3 taps to close the reader epub app»*): the gesture
-- is the system's —on a page that is the only one it closes the app, and on a page with the whole glass it puts the bar back— and
-- this page reads every touch of the book, so the third one ended a book in the middle of a paragraph. `touch.triple_tap_close(false)`
-- asks for it the way the games and the lock screen do, without the `admin` package (docs/30), and **the page then does with the
-- gesture what the system did and not its last step**: a menu or an index that is up goes away, a page that has the whole glass
-- gives the bar back, and a page that has neither is left alone. **The three taps of the middle key and the pinch are touched by
-- nobody** —those are still the ways out of a book, and the system takes them back when the app ends— (docs/46, C3 and D1).
if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

-- **The whole glass is the person's choice and not this app's** (0.151.11, docs/46 D1 and C4): the bar of the system
-- keeps its forty-eight rows at start-up like in every other app, and asking for all of it is the **`Full screen` entry
-- of the menu of the book** — `ui.full_screen(not ui.full_screen())` when it is picked —, which is where the original
-- reader of the paper has it. Asking for it here, before the app has drawn a single pixel, made the system re-make the
-- canvas and wash the whole page, and the start of this app was **two paints of the whole glass** in a row: the second
-- one left the panel of the board silent in every run since 0.151.1 (measured 8/11, docs/50).
--
-- The two faces and the list of the shelf are read from the disk **before the first paint** (0.151.9), with the glass
-- still: a page of this glass moves ink for more than a second, and the disk has no business in the middle of it.

-- **The size of the view is read every time the system gives another one** (0.136.0): asking for the whole glass and
-- giving it back are two of those moments, and a canvas of the size of before is a page with a strip of paper left over.
--
-- **The foot is the one of the reader of the paper** (0.138.0, docs/46 C5): **84 rows** —a line across at the top, the
-- chapter and how far in on the left with the end of the chapter on the right, and under them the strip of the pages of
-- the chapter— which is the row the text of the book never touches.
-- **The margin of the page** (0.200.18): the canvas of the page is the view with a margin on each side, because the layout gives
-- the words the whole box it is handed and a page whose letters touch the edge of the glass cannot be read —the panel has a
-- border and the eye has no rest—. The foot and the strip keep the whole width: they are the system's row and not the page's
-- (docs/46, C5).
local kMargin = 24
local kFoot = 84
local kFootLine = 2
local kFootText = 8
local kFootRow = 30
-- **The right of the foot is a word and not a third of the page** (1.1.50, docs/93): `menu` makes four letters and the two hundred
-- pixels they left it were the ones the sentence on the left needed —in scale 3 the foot was left with `...` and what was read was
-- half a foot (seen in the emulator)—. One hundred and twenty for the `menu` and the rest for the sentence.
local kFootEnd = 120
local kStripTop = 44
local kStripH = 40

-- **The foot and the settings of the book live in its module** (1.1.48, docs/46 C18 and C21): `look` is the words of the foot and the
-- margin and the two steps of the letter with the files they live in, so this file only asks it for a sentence and three
-- numbers and tells it what the person has changed (docs/46, D6).

-- **The refresh counter** (1.1.48, docs/46 C19): a text on this glass leaves a ghost after twenty pages of `gl16`, so
-- every ten sheets the reader asks for the whole pass even when the page is two tones. It is the number of KOReader and the
-- one the owner asked for when he said he wanted the refresh counter (docs/46, C19).
local kRefreshEvery = 10
local turns_since_the_wash = 0

-- **The overlap of the page** (1.1.48, docs/46 C20): the page that comes starts two lines before the end of the one being read,
-- so the thread of a paragraph is not lost because the sheet has turned. The number is the one of KOReader for a text book and the
-- one a page of 892 rows takes without the reader having to read half a page again (docs/46, C20).
local kOverlap = 2
-- **Where the page that repeats the end of this one starts**, said by `epub.page` and not guessed by the app (docs/46, C20).
local page_overlap = -1
local view = { w = 0, h = 0 }
local kPageW = 0
local kPageH = 0

-- **The marks of the open book, and the picking that is being done** (1.1.48, docs/46 C17): the list is the file's, read when the
-- book opens, and what a person picks with a long press is a piece of bytes that is painted while it is picked. The card of what can
-- be done is a `ui.menu` over the page, and what it asks is done in the turn —like the menu above— because the hook of a card runs
-- with the app's coroutine parked (docs/30, docs/90).


-- **The whole screen is only the page** (0.200.39, the owner: *«Full screen means: only the page, the swipe gesture to
-- turn the page forward and back and the 3 taps to go back. NOTHING ELSE»*): with the whole glass the foot is not there —not its
-- line, not the chapter, not the strip of balls—, so what is left is the sheet and the finger. The foot comes back with the
-- bar of the system, and it is there where the menu can be opened again (docs/46, C5 and D1).
local function in_the_whole_glass()
  return ui.full_screen ~= nil and ui.full_screen()
end

local function use_view(width, height)
  view.w = width
  view.h = height
  kPageW = width
  kPageH = in_the_whole_glass() and height or (height - kFoot)
end

do
  local now = ui.caps()
  use_view(now.width, now.height)
end

-- **And the notice is told where the glass is** (0.149.0): it draws the band at the bottom of the view and the card in
-- the middle of it, and the table `view` is the same one `use_view` changes, so a view the system gives later reaches the
-- module without another call (docs/46, D1).
notice.set_view(view)

-- **The two faces of the book** (0.140.0, docs/46 C13): the serif of the words and the sans of the titles, both on the
-- disk and both with the letters of Latin-1. A disk without the sans reads the titles in the serif, and a disk with
-- neither reads the book in the face of the system — the page is the same page with the letters this machine has. The
-- step is `body` of the layout, which is four by default —the thirty-six pixels of body of the paper project— and the person
-- can change it in every book (1.1.48, docs/46 C21).
local face = ui.load_font('/fonts/dejavuserif-latin1.ttf')
if face == nil then
  console.print('reader: no serif face on the disk, the system face reads the book')
end
local title_face = ui.load_font('/fonts/dejavusans-latin1.ttf')
if title_face == nil then title_face = face end
-- **The face of a book and the face of the disk** (0.150.0, docs/46 D6): the serif of the disk is what this reader reads
-- with until a book carries its own, and the face of a book takes one of the three slots of the app while it is open and
-- goes back when the book does. `disk_face` is kept so that closing a book gives the letter of the disk back.
local disk_face = face
local book_face = nil

-- **The disk is read while the glass is still** (0.151.9): the faces above and the shelf here, and only then the whole
-- glass and its page. `shelf_read` says the list is the one read before the first paint, so `show_shelf` does not go to
-- the card again on top of the ink it has just asked for.
local shelf_read = false
local books = library.shelf_of()
shelf_read = true

ui.title('Library')

-- What is on the page, and the two screens are two different sets of controls: a screen is built and given back,
-- never hidden (docs/30, docs/90).
local screen = nil
-- **The grid of the shelf is of this file and `give_back` lets it go** (0.200.17): it was declared two hundred
-- lines below, next to the shape of the view, and a `local` that arrives after the function that writes it is a
-- *global* for that function —so `give_back()` emptied a table nobody read and the loop went on asking the ring of a
-- released grid while a book was open— (docs/30).
local shelf_grid = nil
-- **`open_chapter` is declared here and is filled much further down** (0.200.18): the next chapter of a sheet that ends and the one
-- before a sheet that goes back ask for it from `turn_forward`/`turn_back`, which are above the function —and in Lua a
-- `local` that arrives later is a global for the function that touches it before, which is what broke it the first time— (docs/30).
local open_chapter
-- **A quiet return from the window of an alarm** (0.200.54): `quiet_return` is read at the start —the page comes back to a glass
-- that still has its drawing— and **`nothing_to_paint`** holds it while it lasts: the page is composed and the damage it leaves is
-- dropped (`ui.forget_damage`), so the `ui.present` of the loop —which is there every fifty milliseconds— pays no whole pass for a
-- page that is already on the glass, and the foot does not paint the balls of the count again with the same numbers. It ends with
-- the first gesture or the first key of the person. **Both are up here and not near the beginning**: in Lua a `local` that comes
-- later is a global for the function that touches it before —`open_book` and `draw_strip` are above— (docs/30, docs/46).
local quiet_return = false
local nothing_to_paint = false
local book = nil
local chapter = nil
local title = ''
-- **Which chapter of the book is open, and how many the book has** (0.138.0, docs/46 C5): what the foot says in
-- `Chapter 3/12` and what the percentage is a share of. The list is the chapters this reader can see —an `.xhtml`,
-- `.html` or `.htm` that is not inside `META-INF`, in the order of the names—, which is the same answer the system gives
-- for `epub.first_chapter` until the OPF is read (docs/46, C2).
local chapter_at = 1
local chapter_total = 1
local bytes = 0
local from = 0
local next_at = 0
local ended = false
local foot = nil
local endmark = nil
local strip = nil
-- **The foot of the shelf** (0.147.0, docs/46 C1): the same band and the same two labels as the foot of a page, so the
-- shelf and a book are one machine and not two. They are released with the glass, like the page's foot.
local shelf_foot = nil
local shelf_help = nil
-- **The spine of the open book and its index** (0.143.0, docs/46 C2 and C14): the chapters in the order they are read
-- and the entries of the book's own index —a label and the chapter it opens—. A book of one chapter declares no index
-- and one is not made up for it.
local chapter_list = {}
local toc = {}
-- **The cover of the book and the fact of being on it** (0.144.0, docs/46 C7): the first page of the first chapter
-- starts at byte zero, so «I am on the cover» is a state and not a byte, and it is saved with the position.
local cover = nil
local cover_mode = false
-- **The index on the glass**: the list of its rows while it is up and the title above it. It is a screen of its own,
-- so the page is given back while it is there and built again when it goes (docs/30, docs/90).

-- **The finger that chose a row belongs to the row** (docs/46, C14): the system answers the press and the same finger
-- arrives once more as a `tap`, and a page turned by it would be a page nobody asked for. This is the moment until
-- which a tap is that one, and the window is the one the finger takes to be counted as a tap (docs/30).
local swallow_tap = 0

-- **The pages of a chapter, counted in the background** (0.138.0, docs/46 C5): `measure` lays a page out and paints
-- nothing, and the walk of a chapter of half a megabyte is more than one turn of the glass, so it is paid a few pages at
-- a time between two turns of the loop. `pages` is the byte each page starts at, in order, and it is also what going
-- back a page needs: the page before this one is the one before it in the table (docs/46, B4).
local kCountPerTurn = 4
local kMaxPages = 512
local pages = {}
local walked = 0
local counting = false
local count_at = 0
local count_w = -1
local count_h = -1
-- **The page with its ink and its paper swapped** (0.137.0, docs/46 C9): it is only the page of the book —not the shelf
-- and not the cover—, it is not saved anywhere, and it says the same words in the same places with the two tones the
-- other way round. The menu of the View has the switch that turns it (docs/46, C4).
local dark = false
-- **A page of text is two tones and a page with a plate is not** (0.140.0, docs/46 C10): the engine paints words, rules
-- and plates and nothing between them, so this flag is the whole answer about the levels of a page, and the turn of a
-- page reads it to choose between the two-level pass and the wash that leaves no ghost (docs/50).
local two_tone = false
-- **The keys of the board are the page's only after the centre enters it** (0.141.0, docs/46 C3): the gate a slider
-- has (`ui.slider`: the arrows walk the controls until a person says «enter» with the middle key), which is what the
-- owner asked for with the page in his hands. Here the page is the only thing on the glass, so before the centre the
-- arrows walk nothing at all; the right of the foot says `keys` while the page is entered, because a mode nobody can
-- see is a mode that looks like a key that does not work.
local page_mode = false

-- The two tones of a page, which are the two tones of the menu over it: ink and paper, or paper and ink.
local function ink_level() return dark and 15 or 0 end
local function paper_level() return dark and 0 or 15 end

-- **How far in the book the page is**, which is what the foot says (docs/46, C5): the chapters that are behind us and
-- the share of this one that is read, over the chapters the book has — the same sum the reader of the paper makes, and
-- the reason the number is of the book and not of the chapter.
local function percent()
  if bytes <= 0 or chapter_total <= 0 then return 0 end
  local p = math.floor(100 * ((chapter_at - 1) + from / bytes) / chapter_total + 0.5)
  if p < 0 then p = 0 end
  if p > 100 then p = 100 end
  return p
end



-- **The walk of the chapter, a few pages at a time** (0.138.0, docs/46 C5): from zero to the end of the chapter, and
-- the table of what each page starts at. False when there is no chapter to count, and `counting` says whether it is
-- still going, which is what the foot reads to say a number or a percentage.
local function start_count(force)
  if not force and count_w == kPageW and count_h == kPageH and walked > 0 then return end
  pages = {}
  walked = 0
  count_at = 0
  count_w = kPageW
  count_h = kPageH
  counting = (book ~= nil and screen ~= nil and bytes > 0)
end

-- **A few pages of the walk per turn**, and the answer says whether it found any: the foot is written again only when
-- the count has landed, because a foot repainted every turn is ink spent on a number that has not changed (docs/50).
local function count_some()
  if not counting or screen == nil then return false end
  for i = 1, kCountPerTurn do
    local nxt, done = epub.page(screen, count_at, {
      face = face,
      title_face = title_face,
      scale = look.body(),
      title_scale = look.title(),
      small_scale = look.body() - 1,
      measure = true,
    })
    if nxt == nil then
      counting = false
      return true
    end
    walked = walked + 1
    pages[walked] = count_at
    if done or nxt <= count_at or walked >= kMaxPages then
      counting = false
      return true
    end
    count_at = nxt
  end
  return true
end

-- **Which page of the chapter a byte is on**, from the table of the count: 0 while the walk has not reached it.
local function page_index(at)
  local found = 0
  for i = 1, walked do
    if pages[i] > at then break end
    found = i
  end
  return found
end

-- **The strip of the pages of the chapter is the paginator of the system** (0.176.0, the owner: *«the paginator has to be
-- the same everywhere, if not it is not understood that it is a paginator control»*). It was a canvas drawn here with a ball of twelve
-- pixels, a gap of six, a window of fourteen and its own three marks —**a second paginator**, with other numbers and other
-- sizes than the one a list or a grid has—, and now it is a `ui.dots`: the same balls of twenty-five, the same ring, the
-- same rod and the same marks as everywhere else on this glass, inked in the black of the page (or the white of the dark
-- page) and not in a tone of its own (docs/30, docs/90, docs/92).
local function draw_strip()
  if strip == nil then return end
  -- **The foot of the book is not painted over a page that is not the book's** (1.1.50, docs/30, docs/46 C21).
  if lists.up() then return end
  -- **Nothing is presented while the glass is already this page** (0.200.54): the balls of the foot are the same numbers, so
  -- painting them again is a pass over a piece of the glass to say what it already says (docs/30, docs/50).
  if nothing_to_paint then return end
  -- **The cover has no strip of pages**: it is a picture of the book and not one of its pages (docs/46, C7).
  if cover_mode then return end
  local total = walked
  local here = page_index(from)
  strip.level = ink_level()
  strip.background = paper_level()
  -- **One page is no strip**: the control paints its paper and no balls, which is what it did and what a list with a
  -- single page does (docs/90).
  strip.pages = (total >= 2 and here >= 1) and total or 1
  strip.current = (here >= 1) and here or 1
  strip:invalidate()
end

-- **What the foot says**: what the person has chosen to read on the left and —on the right— the end of the chapter when the page
-- is the last one, or when the keys are the page's (docs/46, C5). **And since 1.1.48 what it says on the left is chosen by her**
-- (C18): the words are `look`'s and the values of this page are this file's, so the foot is a sentence that is asked for and not
-- one composed here (docs/46).
local function say_foot()
  if foot == nil then return end
  -- **And what the foot says neither** (1.1.50, docs/30, docs/46 C14).
  if lists.up() then return end
  -- **And the foot does not say again what it already says** (0.200.54): the count of the chapter starts over when the page comes
  -- back, so the `0%` of the new count would be painted over the `21%` on the glass, which is the true number of the page being
  -- read. While the silence lasts the foot is not touched; the first gesture says it again with the good number (docs/30,
  -- docs/46).
  if nothing_to_paint then return end
  foot.text = look.foot_text({
    page = (walked >= 2) and page_index(from) or nil,
    pages = walked,
    chapter = chapter_at,
    chapters = chapter_total,
    progress = (bytes > 0) and percent() or nil,
    book = (book ~= nil) and book.title or nil,
    hour = (time ~= nil and time.date ~= nil) and time.date() or nil,
  })
  if endmark ~= nil then
    if page_mode then
      -- **The page is entered and the arrows are its own** (docs/46, C3): the right of the foot says what they do while
      -- it lasts, and the end of the chapter comes back when the mode goes.
      endmark.text = 'keys'
    elseif marks.picking() then
      -- **While it is being picked, the foot says how it ends** (1.1.48): a long press on another word closes the range, and a
      -- page that does not say it is a page where the first press seems to have done nothing (docs/46, C5 and C17).
      endmark.text = 'hold the end'
    elseif ended then
      endmark.text = (chapter_at >= chapter_total) and 'the end' or 'chapter end'
    else
      -- **And when it has nothing else to say, it says where the menu is** (0.200.20, the owner: *«I still cannot see the contextual menu in the reader
      -- EPUB app. WHERE IS IT?»*): the foot is repainted with every page, so the word costs no ink that is not paid the same anyway, and a
      -- function that only opens with a press of a second without moving does not exist for whoever does not know it (docs/46, C5).
      endmark.text = 'menu'
    end
  end
end

-- **The page and its foot go back together** (docs/30): a canvas, two labels and the strip of the balls, which are
-- the four things a page of a book is made of here. The count of the chapter stays: the index gives the page back and
-- takes it again, and recounting a chapter for that would be walking it for nothing.
local function release_page()
  if screen ~= nil then
    screen:release()
    screen = nil
  end
  -- **The foot is the page's and it goes with it** (0.138.0): a label left behind would keep its words on the glass of the
  -- shelf for ever, because nothing paints over what is not drawn again (docs/30, docs/90).
  if foot ~= nil then foot:release() end
  foot = nil
  if endmark ~= nil then endmark:release() end
  endmark = nil
  if strip ~= nil then strip:release() end
  strip = nil
  -- **And the foot of the shelf, when the glass was the shelf** (0.147.0): a label left behind keeps its words on the
  -- glass for ever, because nothing paints over what is not drawn again (docs/30, docs/90).
  if shelf_foot ~= nil then shelf_foot:release() end
  shelf_foot = nil
  if shelf_help ~= nil then shelf_help:release() end
  shelf_help = nil
end

-- **The cells of the shelf go with the page** (0.200.18): a canvas of a cover is a block of the glass, and the grid
-- gives its children back —but the table that remembers which book has which canvas is this file's and does not go with
-- them— so it is emptied here, or the next page would invalidate a canvas that is not there any more (docs/30, docs/75).
local function release_shelf()
  cells.forget()
  shelf_grid = nil
end

local function give_back()
  marks.forget()
  release_page()
  lists.release()
  release_shelf()
  chapter_list = {}
  toc = {}
  pages = {}
  walked = 0
  counting = false
  count_w = -1
  count_h = -1
  -- **The page that says what the glass has on it goes with the page** (docs/46, C10): the next page is composed over
  -- whatever the shelf left, and a `du` asked from a flag of a book that is gone is a ghost.
  two_tone = false
  -- **And the keys are nobody's until the centre says so again** (docs/46, C3), and the cover is the book's (C7).
  page_mode = false
  cover = nil
  cover_mode = false
  notice.release()
  -- **And the face of the book goes back with it** (0.150.0, docs/46 D6): a face is one of the three slots of an app, and
  -- the letter of the disk is what the shelf and the next book start with.
  if book_face ~= nil then
    book_face:release()
    book_face = nil
  end
  face = disk_face
end

-- **The word of the paper under a finger** (1.1.48): the canvas of the page is placed at `kMargin` and takes the whole height, so
-- the point of the view becomes the point of the paper with the margin taken away. `nil` when there is no word there (docs/46).
local function the_word_at(x, y)
  local word = epub.word((x or 0) - look.margin(), y or 0)
  return word
end

local function present_page(wash, silent)
  -- **While a page of the module is on the glass the book is not painted** (1.1.50): the book painted under it leaves the fields and
  -- the card over the text, and `build_page` already releases the module before (docs/30, docs/46 C21).
  if lists.up() then return true end
  if screen == nil or book == nil then return end

  -- **A page on the glass is not the cover any more** (docs/46, C7).
  cover_mode = false

  -- **The paper of the page goes down first and the quality is decided later**: what is drawn below is written before the
  -- page says whether it carries a plate, and the present at the end is the one that chooses the pass (docs/46, C10).
  screen:clear(paper_level(), 'du')
  -- **And the place where a page that repeats this one would start** (1.1.48, docs/46 C20): the reader asks for the last `kOverlap`
  -- lines, and what `epub.page` returns is the byte they start at or -1 when none has been asked for (docs/46).
  local nxt, done, used, picture, over = epub.page(screen, from, {
    face = face,
    title_face = title_face,
    scale = look.body(),
    title_scale = look.title(),
    small_scale = look.body() - 1,
    dark = dark,
    overlap = kOverlap,
  })
  if nxt == nil then
    -- **A page that cannot be composed is a notice and not a line of the console** (0.140.0, docs/46 C12): the person
    -- is looking at the glass, and the card of the notice has the whole sentence when it is touched.
    notice.put('This page cannot be composed', 'the book is open and this page is not: turn it or go to the shelf')
    return false
  end

  next_at = nxt
  ended = done
  page_overlap = (type(over) == 'number') and over or -1
  -- **And the marks, over the page**: the ink of the words is down, so what is left is the lines of the marks and the
  -- range that is being chosen (docs/46, C17).
  marks.paint()
  -- **A control may not have been born** (0.200.17): `ui.label` answers nil when the memory is short, and a page that
  -- painted its words and then died on the colour of a label is a page a person loses —`say_foot` and `draw_strip`
  -- already ask their controls whether they are there— (docs/30, docs/75).
  if foot ~= nil then
    foot.color = ink_level()
    foot.background = paper_level()
  end
  say_foot()
  draw_strip()

  -- **The turn of a two-tone page is a `gl16` and not a `du`** (0.200.39): `du` was the cheap pass and left the page
  -- below at a third of its ink —the words of the sheet that left were seen over the one that arrived, which is what the owner
  -- called «coses rares»—, because a `du` cleans nothing and a whole page changed does ask for it. `gl16` paints the sixteen
  -- levels with **a single blink** (the `gc16` does four) and the 450 ms are the same, so it is the mode suited
  -- to the change and not a quality too many (docs/46, C10 and docs/50).
  -- **A page with a plate, and the one that comes from a plate, want the whole pass** (docs/46, C10): the greys of the drawing
  -- are there and their ghost too (docs/50). **And a page that is made again** —a change of size, the menu that folds, the
  -- dark page— wants the whole pass whatever it is: under it there was a card, the bar or the same page in the
  -- other tones.
  local two = not picture
  local quality = (two and two_tone and not wash) and 'gl16' or 'gc16'
  -- **And the refresh counter** (1.1.48, docs/46 C19): every `kRefreshEvery` pages the pass is the whole one even when the page
  -- is two tones, which is what takes out the ghost of a text painted twenty times without cleaning it. The counter counts
  -- sheets turned and not paints: a card that opens and folds is not a page that has been read (docs/46).
  if turns_since_the_wash >= kRefreshEvery then
    quality = 'gc16'
    turns_since_the_wash = 0
  end
  two_tone = two
  if not silent then ui.present(quality) end

  return true
end

-- **The cover** (0.144.0, docs/46 C7): it is a picture of the book and a state of the reader, it sits before the first
-- page of the first chapter and nowhere else, and it goes with the position. **A picture keeps its paper** — it is not
-- inverted on the dark page, because a negative cover is not a cover (C9) — and the foot says the one thing a person
-- has to know there: the page is to the right.
-- **The position is saved and `show_cover` does it** (docs/46, C6 and C7): `forget_page` is written below it and a
-- `local function` only exists from its own line, so the cover called a global that was not there (the suite found
-- it on 8/11: `attempt to call a nil value (global 'forget_page')`).
local forget_page

local function show_cover(silent)
  if screen == nil or book == nil or cover == nil then return end

  cover_mode = true
  screen:clear(15, 'gc16')
  -- **And the system says why a cover did not come up** (0.151.20): the name of it is half the answer, and the other
  -- half —the book does not carry it, it is bigger than the block of a picture, it is not a picture— is the one that
  -- tells a person what to do with the book (docs/46, C7).
  local drawn, why = epub.picture(screen, cover)
  if not drawn then
    console.print('reader: the cover cannot be read: ' .. tostring(why and why.message or why))
  end

  if foot ~= nil then
    foot.color = 0
    foot.background = 15
    foot.text = 'Cover - right to read'
  end
  if endmark ~= nil then endmark.text = '' end
  if strip ~= nil then
    strip.level = 0
    strip.background = 15
    strip.pages = 1
    strip.current = 1
    strip:invalidate()
  end

  -- **A picture is not two tones**: the page that comes after it takes the wash (docs/46, C10).
  two_tone = false
  forget_page()
  if not silent then ui.present('gc16') end
end

function forget_page()
  if chapter ~= nil and book ~= nil then library.remember(book.path, chapter, from, cover_mode) end
end

-- **The foot of the page** (docs/46, C5): the paper of the row, its line across, the chapter on the left and the end of
-- it on the right, and under them the strip of the pages. **In the whole screen it is not made** (0.200.39): there what there
-- is is the sheet and the finger, so the foot is not painted nor made and the three controls stay at `nil` with the page going
-- through the `release_page` above.
local function build_foot()
  -- **The paper of the foot and its line across** (docs/46, C5): the foot is the system's row and not the page's, so the
  -- app paints it —and on a dark page it is black like the page— before the words and the strip go on it.
  ui.rect(0, kPageH, kPageW, kFoot, paper_level(), 'du')
  ui.rect(16, kPageH + kFootLine, kPageW - 32, 1, ink_level(), 'du')

  -- **The chapter on the left and the end of it on the right**, on the first row of the foot.
  foot = ui.label(kPageW - 32 - kFootEnd, kFootRow)
  if foot ~= nil then
    foot.text = ''
    foot.scale = 3
    foot.align = 'left'
    foot.color = ink_level()
    foot.background = paper_level()
    foot:place(16, kPageH + kFootText)
  end

  endmark = ui.label(kFootEnd, kFootRow)
  if endmark ~= nil then
    endmark.text = ''
    endmark.scale = 3
    endmark.align = 'right'
    endmark.color = ink_level()
    endmark.background = paper_level()
    endmark:place(kPageW - 16 - kFootEnd, kPageH + kFootText)
  end

  -- **And the paginator of the system under them**, with the whole width of the page: it is the same control a list and a
  -- grid carry at their foot, so the strip of a book is the strip of a page of anything on this glass (0.176.0).
  strip = ui.dots(kPageW, kStripH)
  if strip ~= nil then strip:place(0, kPageH + kStripTop) end
end

-- **The page of the book, built again when the view changes size** (0.136.0, docs/46 D1): a canvas of the new size, the
-- foot under it, and the page drawn in it. The system makes a new view and the objects of before point at a canvas
-- nobody has any more, so this is a build and not a move (docs/30, docs/90).
-- **The chapter of which it has already been said that it is not text** (docs/46 C23): once per chapter.
local garbled_said = nil

local function build_page(restart, silent)
  release_page()
  -- **The glass goes back to the book and the page of a list cannot stay on top of it** (1.1.50, docs/30, docs/46 C21).
  lists.release()
  if book == nil then return false end

  -- **The paper of the whole page first, and the text inside the margin** (0.200.18): the margins are paper like the rest —on the
  -- dark page they are black— and nothing has to be painted over them when the page changes.
  ui.rect(0, 0, kPageW, kPageH, paper_level(), 'du')
  screen = ui.canvas(kPageW - 2 * look.margin(), kPageH)
  if screen == nil then
    console.print('reader: there is no memory for a page')
    return false
  end
  screen:place(look.margin(), 0)
  if face ~= nil then screen:font(face) end

  -- **No foot in the whole screen** (0.200.39): `kPageH` is already the whole height and the foot is not made, because what
  -- the owner wants there is the sheet and the finger (docs/46, C5).
  if not in_the_whole_glass() then build_foot() end

  -- **And the chapter is counted from here**, because a page is as many words as fit this box and the box has just been
  -- made (docs/46, C5). A chapter the index opens is counted from zero even when the box is the same (docs/46, C14).
  start_count(restart == true)

  -- **A chapter that is not text says it** (1.1.82, docs/46 C23): a page of signs without a sentence is the worst a reader
  -- can do (docs/30, docs/46).
  if epub.garbled() and garbled_said ~= chapter then
    garbled_said = chapter
    notice.put('This chapter is not text', 'this file is not UTF-8 nor Latin-1: the page is not the book')
  end

  return present_page(true, silent)
end

-- **The glass the book is on**: its page at the byte it is at, or the cover when the cover is where the reader is
-- (0.144.0, docs/46 C7). Every path that gives the glass back to the book comes through here, so a menu closed over a
-- cover leaves a cover and not the first page of the chapter.
local function build_the_book()
  local was_cover = cover_mode and cover ~= nil
  build_page(false, was_cover)
  if was_cover then show_cover() end
end

-- **The page after this one** is the byte the page said, and there is nothing to compute (docs/46, §1).
local function turn_forward()
  if screen == nil or book == nil then return end

  -- **From the cover the next page is the first of the book** (docs/46, C7), and the cover was a picture: the page takes
  -- the wash (C10).
  if cover_mode then
    cover_mode = false
    forget_page()
    present_page(true)
    return
  end

  -- **The end of a chapter is the next chapter** (0.200.18): the foot has said `chapter end` since 0.138.0 and there was
  -- no door under it —a book read page by page stopped at the last page of every chapter and the only way on was the index,
  -- which a person does not expect to open in the middle of a book—. The spine is the order of the book and the next name of
  -- it is the next chapter, from its first byte (docs/46, C2 and C5).
  if ended then
    local ahead = chapter_list[chapter_at + 1]
    if ahead ~= nil then
      if not open_chapter(ahead, 0) then
        notice.put('This chapter cannot be read', 'the book is open and "' .. tostring(ahead) .. '" is not')
      end
    end
    return
  end

  -- **And the overlap** (1.1.48, docs/46 C20): the page after this one starts at the byte `epub.page` gave as the beginning of
  -- its last lines, when this byte moves the page for real: an overlap that does not advance —a page of a single line, a
  -- chapter that ends— would leave the person looking at the same sheet for ever, so it is only taken if it is beyond where
  -- we are and before where the next page starts (docs/46).
  local wanted = (page_overlap > from and page_overlap < next_at) and page_overlap or next_at
  from = wanted
  turns_since_the_wash = turns_since_the_wash + 1
  forget_page()
  present_page()
end

-- **The page before this one** is the one before it in the table of the count (0.138.0, docs/46 C5), and while the walk
-- has not reached the page we are on it is the last page that started before this byte, found by walking the chapter with
-- `measure`: the same arithmetic and not a pixel (docs/46, B4).
local function turn_back()
  if screen == nil or book == nil then return end

  -- **The cover sits before the first page of the first chapter and only there** (0.144.0, docs/46 C7): from the first
  -- byte of the first chapter, back is the cover.
  if not cover_mode and from == 0 and chapter_at <= 1 and cover ~= nil then
    show_cover()
    return
  end

  if cover_mode then return end

  -- **And the first page of a chapter back is the last one of the chapter before** (0.200.18): the same door as the end of a
  -- chapter, the other way round. The chapter before is opened and walked to its last page with `measure` —the same
  -- arithmetic the count uses and not a pixel—, which is what going back from the first page of a chapter has always been
  -- missing (docs/46, B4 and C5).
  if from == 0 then
    local behind = chapter_list[chapter_at - 1]
    if behind == nil then return end
    if not open_chapter(behind, 0) then
      notice.put('This chapter cannot be read', 'the book is open and "' .. tostring(behind) .. '" is not')
      return
    end
    local walk = 0
    local last = 0
    while true do
      local nxt, done = epub.page(screen, walk, {
        face = face,
        title_face = title_face,
        scale = look.body(),
        title_scale = look.title(),
        small_scale = look.body() - 1,
        measure = true,
      })
      if nxt == nil or done or nxt <= walk then break end
      last = nxt
      walk = nxt
    end
    if last > 0 then
      from = last
      forget_page()
      build_page(false)
    end
    return
  end

  -- **And the overlap does not eat the page before** (1.1.48, docs/46 C20): the byte the reader is on can be the beginning of the
  -- last lines of the page it repeats, so the first thing to look at is whether we are *inside* a page and not at its beginning:
  -- in that case back is that page, which is the sheet the person has just read, and not the one before the one before. Without
  -- the overlap the two numbers are the same and that changes nothing (docs/46).
  local which = page_index(from)
  if which > 0 then
    if pages[which] ~= nil and from > pages[which] then
      from = pages[which]
    else
      from = (which > 1) and pages[which - 1] or 0
    end
  else
    local walk = 0
    local last = 0
    while true do
      -- **The page walked back is the same one the count uses** (0.200.17): the walk of the count asks for
      -- the three faces and the three steps of the book, and one time that asked only for the body it measured the titles
      -- with the serif and broke the line in another place —`title_face` falls to `face` when it is not said—, so the
      -- page before could be no page at all (docs/46, C5).
      local nxt = epub.page(screen, walk, {
        face = face,
        title_face = title_face,
        scale = look.body(),
        title_scale = look.title(),
        small_scale = look.body() - 1,
        measure = true,
      })
      if nxt == nil or nxt <= walk or nxt > from then break end
      last = walk
      walk = nxt
    end
    from = last
  end

  turns_since_the_wash = turns_since_the_wash + 1
  forget_page()
  present_page()
end

-- **The book of a shelf entry, opened** — and the ways it can refuse are a notice and not a line of the console
-- (0.140.0, docs/46 C12): the person stays on the shelf, the band says what happened and the card has the whole sentence.
local show_shelf
-- **The open book, saved in its block** (docs/30, the `status` session): the one that opens a book and the one that goes back to
-- the shelf are the two places that know it, and what reads it is the start of the page. In front of its use because in Lua a
-- `local` that arrives later is a global for the function that touches it before (docs/30).
local remember_the_book

local function open_book(one)
  give_back()

  local ok, why = epub.open(one.path)
  if not ok then
    local said = tostring((why ~= nil and why.message) or 'the file is not a book this reader can open')
    book = nil
    show_shelf(said)
    return false
  end

  local list, book_title, book_toc, toc_from, book_cover, book_fonts = chapters.chapters_of_book()
  local where = library.positions()[one.path]
  local which = (where ~= nil) and where.chapter or list[1]
  local n = (which ~= nil) and epub.chapter(which) or nil
  if n == nil and list[1] ~= nil and which ~= list[1] then
    -- **A chapter the book does not carry any more** —the file was replaced under a saved position—: the book opens
    -- at its first chapter and the position of this one starts again (docs/46, C6).
    which = list[1]
    n = epub.chapter(which)
  end
  if n == nil then
    epub.close()
    book = nil
    show_shelf('the book has no chapter this reader can read')
    return false
  end

  book = one
  -- **The marks of the book, read with it** (1.1.48, docs/46 C17): the file is the app's and one book's, so it is
  -- read when the book opens and let go when it goes —a book that is not open has no mark to show.
  marks.load(one.path)
  -- **And the settings of the book, with it** (1.1.48, docs/46 C21): the margin and the two steps of this book are its own file's,
  -- so they have to be read when the book opens and not when the app starts —the shelf has no page and the first one that is made
  -- has to be already with what the book says (docs/46, C21).
  look.take(one.path)
  -- **And the open book is saved here, which is the moment it is** (0.200.45): a return from a park comes back to this path and
  -- the shelf erases it (docs/30, docs/46).
  remember_the_book(one.path)
  ui.title(book_title or one.title)

  chapter = which
  bytes = n
  title = chapter:match('([^/]+)%.%w+$') or chapter
  -- **Which chapter of the book is open, and how many the book has** (0.142.0, docs/46 C2 and C5): the spine of the
  -- OPF is the order of the book, and the names sorted are what a book without an OPF falls back to.
  chapter_at = 1
  for i = 1, #list do
    if list[i] == which then chapter_at = i end
  end
  chapter_total = (#list > 0) and #list or 1

  chapter_list = list
  toc = book_toc
  cover = book_cover
  -- **The cache of the book, beside the book** (0.146.0, docs/46 C11): the cover scaled to 64 pixels and written as an
  -- `ICS1` —a hidden `.la-vaca-cega.epub.cache.ics` beside the `.epub`— so that whoever lists the folder has the face of
  -- the book without opening it. It is asked once when the book opens and not at every page, and it is guarded: a cache
  -- is a courtesy beside a book and not the book.
  if cover ~= nil then pcall(epub.thumbnail, cover, 64) end
  -- **The face the book carries inside itself** (0.150.0, docs/46 D6): the first font its manifest declares is the body.
  -- A book with two is a book whose titles have their own letter, and the three slots of an app are three: the disk keeps
  -- two and the book takes the third. If the face cannot be read, the serif of the disk reads the book and the log says
  -- which of the two it was.
  if #book_fonts > 0 then
    local got, made = pcall(epub.font, book_fonts[1])
    if got and made ~= nil then
      book_face = made
      face = book_face
      console.print('reader: the face of the book is ' .. book_fonts[1])
    else
      console.print('reader: the face of the book cannot be read')
    end
  end

  from = (where ~= nil) and where.byte or 0
  if from >= bytes then from = 0 end
  -- **The cover is a state that is saved with the position** (docs/46, C7): a book opened where it was left on its
  -- cover is on its cover again.
  local on_cover = (where ~= nil) and where.cover == true
  library.remember(one.path, chapter, from, on_cover)

  -- **What the book is, said in the log** (docs/46, C2, C7 and C14): the title of its OPF, how many chapters the spine
  -- says, where its index came from and whether it has a cover — the three things a reader that had to fall back to the
  -- names cannot say.
  console.print(string.format('reader: %s, %d chapter(s), index %d (%s), cover %s', book_title or one.title,
                              chapter_total, #toc, toc_from, cover and 'yes' or 'no'))

  -- **A return from the window of an alarm paints nothing** (0.200.54, the owner: *«the epub should not show anything and the user would
  -- notice nothing»*): the page is composed whole —the glass has to hold it as the person left it, and the first tap has to find what
  -- is there— but **it is not presented**, because what the glass has is already this page: the window of the alarm painted
  -- nothing and the system brought the view back without a wash (`app.args.quiet`, docs/60). It is what keeps `Opening book` from
  -- showing up every ten minutes (docs/30, docs/46).
  if not build_page(false, on_cover or quiet_return) then
    epub.close()
    book = nil
    show_shelf('there is no memory for a page of this book')
    return false
  end

  -- **And it opens where it was left**: a book saved on its cover is on its cover, and one page of it is drawn first
  -- without a present, so the glass goes from the shelf to the cover and not through the first page (docs/46, C7).
  -- **And in the silent return not even this**: the cover is already on the glass (docs/30).
  if on_cover then show_cover(quiet_return) end

  -- **And what has been drawn owes the glass nothing** (0.200.54): the buffer is the truth of the page —the next box composes
  -- against it— but what the glass already has is this same page, so the damage composing it left is dropped and the `ui.present`
  -- of the loop paints nothing. **The silence lasts until the person touches**: the first gesture or key ends it, and then the page
  -- is painted as always (docs/30, docs/46).
  if quiet_return then
    ui.forget_damage()
    nothing_to_paint = true
  end
  quiet_return = false
  return true
end

-- **The book opens in the turn after the one that asks for it** (0.140.0, docs/46 C8): the panel only starts travelling
-- when the callback that drew has finished, so the page that says which book is being opened has to be a turn of its own.
-- The app draws it and presents it here, and the loop below opens the book in the turn that comes.
local pending = nil

local function ask_for(one)
  give_back()
  ui.title(one.title)

  local page = ui.canvas(kPageW, kPageH)
  if page == nil then
    -- **A loading page is a courtesy and not the door**: a machine with no memory for it opens the book anyway.
    pending = one
    return
  end

  page:clear(15)
  page:text(20, 60, 'Opening the book...', 4, 0, 'du')
  page:text(20, 140, one.title, 3, 8, 'du')
  page:place(0, 0)
  screen = page
  pending = one
  -- **The page is three lines of words and the quality is the system's** (0.179.5): a `gc16` here was four flashes for a page
  -- of paper that the kernel paints with the pass that cleans and does not flash (docs/30, docs/50).
  ui.present()
end

-- **The foot of the shelf** (0.147.0, docs/46 C1): the band of 84 rows of a page of a book —the paper, the line across
-- and one row of words— with the books it has on the left and what the keys do on the right. The strip of balls of the
-- paper's shelf is **not** here: the grid of cells already says which page its cells are on at the bottom of its own box,
-- and the system decided a grid's footer replaces the row of dots because two counters of one number on one glass is one
-- too many (docs/30, docs/90). The count is the shelf's because the grid cannot say it: it counts pages of cells.
local function draw_shelf_foot(count)
  ui.rect(0, view.h - kFoot, view.w, kFoot, 15, 'du')
  ui.rect(16, view.h - kFoot + kFootLine, view.w - 32, 1, 0, 'du')

  shelf_foot = ui.label(view.w - 32 - kFootEnd, kFootRow)
  if shelf_foot ~= nil then
    shelf_foot.text = (count == 1) and '1 book' or string.format('%d books', count)
    shelf_foot.scale = 3
    shelf_foot.align = 'left'
    shelf_foot.color = 0
    shelf_foot.background = 15
    shelf_foot:place(16, view.h - kFoot + kFootText)
  end

  shelf_help = ui.label(kFootEnd, kFootRow)
  if shelf_help ~= nil then
    shelf_help.text = 'centre opens'
    shelf_help.scale = 3
    shelf_help.align = 'right'
    shelf_help.color = 0
    shelf_help.background = 15
    shelf_help:place(view.w - 16 - kFootEnd, view.h - kFoot + kFootText)
  end
end

-- **The shelf, and the sentence of what went wrong when there is one** (0.140.0, docs/46 C12): the notice is put after the
-- shelf is on the glass, so it is the last thing the person sees and the first thing they can touch.
-- ============================================================== the shape of the view (`state`, docs/30)

-- **THE BOOK THAT HAS THE CIRCLE ON THE SHELF COMES BACK WITH THE APP (0.189.52, the rule of the `state` session of docs/30 and docs/45 §5 bis): `focus` is the path of the book with the circle —the name of the grid cell— and `page` the page of the shelf. **The page where it was inside the book is not there**: it is a chapter and a byte and it already lives in the positions file of the app (docs/46, C6 and C7), and the open book neither, which is the document and is data (docs/30).**
--
-- **The code is the same one of every app and it is copied whole** (docs/30): a format that only this file reads is a
-- format that nobody reads.
local kStateBytes = 1024
local kLayout = 'v1'       -- bumped when a control is renamed or the page changes shape
local state_block = nil    -- the block: asked once and kept for the life of the app

local function the_state()
  -- **A block the system has taken back cannot be used** (0.192.55): the session blocks are the first thing the allocator
  -- gives back when the memory is short, and every call on one that is gone raises `the session memory was given back`, which ends
  -- the app. It is asked again —that is what the contract says an app must do— and if there is no room the page is built as if it
  -- were the first time (docs/30, docs/75).
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function escape(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\n', '\\n'))
end

local function unescape(text)
  return (text:gsub('\\(.)', function(c) return (c == 'n') and '\n' or c end))
end

local function save_state(now)
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'focus', 'page', 'tab', 'scroll', 'marked' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. tostring(now[key]) end
  end
  for name, value in pairs(now.check or {}) do
    lines[#lines + 1] = 'check:' .. name .. '=' .. (value and '1' or '0')
  end
  for name, value in pairs(now.text or {}) do
    lines[#lines + 1] = 'text:' .. name .. '=' .. escape(value)
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  -- **The block is of a thousand and twenty-four bytes and what is written in it is shorter**: what is behind is the zero with which
  -- the kernel made the block, and a line with zeros behind is no value —`tonumber` takes `nil` out of it and a name stops being
  -- the name—, so the text ends at the first mark of zero (docs/30).
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now = { check = {}, text = {} }
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    elseif line:sub(1, 6) == 'check:' then
      local name, value = line:match('^check:([^=]+)=(%d)$')
      if name ~= nil then now.check[name] = (value == '1') end
    elseif line:sub(1, 5) == 'text:' then
      local name, value = line:match('^text:([^=]+)=(.*)$')
      if name ~= nil then now.text[name] = unescape(value) end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end
  return now
end

-- ============================================================== the open book (`status`, docs/30, docs/75)

-- **The open book is a document and not the shape of the view** (0.192.56, the rule of the `state` session): the kernel erases
-- the `state` at every real boot, so the path of the book cannot live in it. It lives in **a session of its own**, `status` —the
-- same one Paint spends for the drawing it is painting—, which the kernel saves on the card and reads again when the app starts.
-- **And only the path**: where it was inside the book is already in the positions file, and two copies of the same thing are two
-- things that have to agree (docs/46, C6).
--
-- It serves for a return: a window of an alarm parks the page and starts it again, and the page **has to be the same one** the
-- person left (the owner: *«the EPUB closes the current book when an alarm goes off»*) (docs/30, docs/60).
local kStatusBytes = 256
local kStatusLayout = 'v1'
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

-- **The shelf is saved as an empty book**: `''` means there is none, and a return to the shelf has to go there, so
-- what is written in it is the truth of the page at the moment of saving it and not the last book that was opened there.
remember_the_book = function(path)
  local block = the_status()
  if block == nil then return false end
  if not block:alive() then
    status_block = nil
    block = the_status()
    if block == nil then return false end
  end
  block:clear()
  block:write(0, kStatusLayout .. '\nbook=' .. escape(path or ''))
  return true
end

local function the_book_remembered()
  local block = the_status()
  if block == nil then return '' end
  local text = block:read(0, kStatusBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  local first = true
  for line in text:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kStatusLayout then return '' end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key == 'book' then return unescape(value) end
    end
  end
  return ''
end

-- ============================================================== the shelf with the covers (docs/46, C11 and C16)

-- **The shape of the shelf**: the path of the book with the circle. The page is not there and must not be: the grid of icons
-- has no field of a page, because it is the circle that moves it forward and back —the control shows the page of the `index`—,
-- so what is saved is the circle and the page comes back on its own (docs/30, 0.200.17).
-- **The sizes of the title of a cell** (docs/90): the name is asked in pixels and the face answers with the step it has, and the
-- row of the title is that of this step —the same arithmetic of the launcher (0.200.18)—. The cover and its drawing are the
-- module of the cells' (docs/46, C16) and here there is only what makes the height of the cell and the step of the grid (docs/30).
local kName = 3
local kNameLine = kName * ui.line_height(1)
local kPad = 4

local shape = { focus = nil }

function show_shelf(why, silent)
  -- **Who has put the shelf on the glass** (0.200.44): the owner saw the shelf come back by itself a few seconds after a page was open
  -- (the owner: *«A few seconds after having the page open does Shelf come back on its own?¿¿?? do you have some timer?»*), and this file has no
  -- timer that shows it: what it has is six doors —the menu, the first start, a book that will not open, a chapter that will not be
  -- read, no memory for a page, and a view that arrives while no book is open— and the line says which one it was (docs/46, C12).
  console.print('reader: the shelf, why=' .. tostring(why) .. ', book=' .. tostring(book ~= nil))
  give_back()
  if book ~= nil then
    epub.close()
    book = nil
  end
  -- **And the shelf is what there is on the glass** (0.200.45): the block of the open book is emptied here, so a return goes
  -- back to the shelf if the person was there and to their book if they were reading —what the page was, and not the last book opened
  -- there (docs/30, docs/46).
  remember_the_book('')

  ui.title('Library')
  -- **The first shelf is the list read before the first paint** (0.151.9); the ones after it go to the disk again, which
  -- is fine: by then the page they replace has been on the glass for a while.
  if not shelf_read then books = library.shelf_of() end
  shelf_read = false

  -- **The shelf is paper from edge to edge** (0.147.0): a book read in the dark leaves a black page on the glass, and the
  -- margins around the grid and the air above the foot are rows that neither the grid nor the foot paints — without this
  -- line they keep the ink of the page that was being read (docs/46, C9). **And it is a wash and not a `du`** (0.151.2):
  -- the whole glass in the two-level waveform is what the controller of the Paper does not take, and the kernel turns a
  -- `du` that big into a `gc16` anyway —saying it here is saying which of the two the app meant (docs/50).
  ui.rect(0, 0, view.w, view.h, 15, 'gc16')

  if #books == 0 then
    local empty = ui.label(view.w - 40, 120)
    if empty ~= nil then
      empty.text = 'No book on the flash or the card. Put one in /epub.'
      empty.scale = 3
      empty.color = 0
      empty.background = 15
      empty:place(20, 20)
    end
    screen = empty
    if not silent then ui.present('gc16') end
    if why ~= nil then notice.put('The book would not open', why) end
    return
  end

  local columns = 2
  local width = view.w - 40
  local cell_w = width // columns
  local cell_h = cells.the_cover_size() + 8 + kNameLine + 8
  local name_w = cell_w - 2 * kPad

  -- **The cells are the app's and are the cover of the book** (0.200.18, docs/46 C16): a grid of `items` is painted by the
  -- kernel and its cells are not controls —a finger on one chose nothing—, so the shelf is built like the
  -- launcher: one entry per book, with the canvas of the cover and the title under it.
  release_shelf()
  local grid = ui.icon_grid(width, view.h - 20 - kFoot - 8)
  if grid == nil then return end
  grid.columns = columns
  grid.scale = kName
  grid.index = 1
  grid:place(20, 20)

  cells.queue_the_covers(books)
  local ring = nil
  for i, one in ipairs(books) do
    local cell = cells.cell(grid, one, cell_w, cell_h, name_w)
    if cell == nil then break end
    if ring == nil then ring = cell end
    -- **The circle comes back to the book the person had** (0.189.52, docs/30): the path of the book and not its number,
    -- because a book that is put on the card or taken away moves every number after it. And if the cache is not there yet, the
    -- book enters the queue that makes it.
    if shape.focus ~= nil and one.path == shape.focus then
      grid.index = i
      ring = cell
    end
  end
  shelf_grid = grid
  if ring ~= nil then ui.focus(ring) end

  -- **The foot goes under the cells and not on them** (0.147.0, docs/46 C1): the grid keeps its own footer —`2 / 3` and
  -- the two triangles of the pages— in the air the band leaves it.
  draw_shelf_foot(#books)

  screen = grid
  -- **And a shelf that is already on the glass is not painted again** (0.200.54): the page comes back from the window of an alarm,
  -- the grid is built so the finger has something to press, and the glass already holds exactly this —presenting it would be a
  -- whole pass to leave the same drawing there— (docs/30, docs/46).
  if not silent then ui.present('gc16') end
  if why ~= nil then notice.put('The book would not open', why) end
end

-- **A chapter of the open book, from a byte** (0.143.0, docs/46 C14): the index lands here, and it is the same three
-- things opening a book does — inflate the chapter, remember where we are and build the page again— with the count of
-- the new chapter starting from zero, because the pages of the old one are not its pages.
-- **And this is the one that fills the `local` above** (0.200.18): a `local function` here would be a second `local` that hides it, and
-- the one above would stay `nil` for ever.
function open_chapter(href, byte)
  local n = epub.chapter(href)
  if n == nil then return false end

  chapter = href
  bytes = n
  from = (byte ~= nil and byte > 0 and byte < n) and byte or 0
  cover_mode = false
  chapter_at = 1
  for i = 1, #chapter_list do
    if chapter_list[i] == href then chapter_at = i end
  end
  library.remember(book.path, chapter, from)

  return build_page(true)
end

-- **A row of the index is a chapter**: the finger that chose it belongs to it, the index goes, and the chapter is read
-- from its first byte (docs/46, C14). A chapter that cannot be read leaves the reader on the shelf with a notice.
-- **The foot, picked with the list of the system** (1.1.48, docs/46 C18): a row for each word the foot can say, with its box, and
-- what is picked stays in the list to pick another one —a person who wants `page` and `time` does not have to open the menu again—.
-- What is saved is `/data/reader/foot.txt` and the foot is said again when the list folds (docs/46, C18).
local foot_wanted = nil

local function open_footer()
  if book == nil then return end

  -- **The words of the foot are five switches of the system and not a `[x]` written by hand** (docs/93, docs/30): each row carries its
  -- state and the list builds a `ui.checkbox` with it.
  local rows = {}
  for i = 1, #look.kWords do
    local word = look.kWords[i]
    rows[i] = { title = word, check = look.foot_on(word), at = i }
  end

  lists.open('Footer', rows, 0, function(at)
    -- **The hook only says what has been picked** (docs/30, docs/90): the hook of a control runs with the app's coroutine parked
    -- and with the list in the system's hands, so the foot is changed in the turn and not here.
    foot_wanted = at
  end)
end

-- **The settings of the book, with the controls of the system** (docs/46 C21): **the three numbers are picked with the card of the system**
-- (1.1.50, docs/93, the owner: *«Move all the standard controls to UI controls»*): a tap said the next number; the `ui.picker` is the
-- control for picking a value from a list and the one picked comes out marked (docs/30, docs/45).
-- **The screen of the settings of the book** (1.1.50, docs/46 C21): the page itself lives in `lists` —the controls, the head with the
-- back arrow and the card of the picking— and what this file brings there is what only it knows: which value each number of the
-- open book has and where what has been picked is saved. **Nothing of rows of a list nor of cards here**: this file is at the ceiling of 98 304 B
-- of an app file (docs/30, docs/46 D6).
local open_layout = function()
  if book == nil then return end
  lists.open_the_layout()
end

-- **The beginning of the chapter**, which is what a finger going up asks for: the first byte, and the position is
-- written down as any page (docs/46, C3).
local function first_page()
  if screen == nil or book == nil then return end

  -- **From the cover, the beginning of the chapter is the first page**: the cover is already behind (docs/46, C7).
  if cover_mode then
    turn_forward()
    return
  end

  if from == 0 then return end

  from = 0
  forget_page()
  -- **Going to the beginning of the chapter is a jump and not a turn** (0.200.17): a page turn is a `du` because the two pages are
  -- the same paper with other words, and a page that is ten pages away leaves the words of the one that was there on
  -- the rows where the first page has none. The three other ways of landing on a byte take the wash (docs/46, C10).
  present_page(true)
end

-- **The menu of the reader** (0.137.0, docs/46 C4): a row of words over the page and the card of the one that is
-- unfolded, and nothing of it is on the page until a person asks for it. That shape is what the page needs: a control
-- that is always there takes the dial, and then the keys stop turning the page (0.135.0). So the menu is made when it is
-- asked for and given back when it goes (docs/30, docs/90).
--
-- The way in is a **long press** on the page. The ways out are the same long press, a tap outside the row of words and a
-- swipe: a menu that stays open behind a finger that has moved on is a menu a person has to dismiss twice (docs/90).
local kMenuBar = 52
local menu = nil
-- **The title where the menu opens** (0.200.40): `Book` first, which is where the Shelf, the Contents and the Page are, and then the
-- one the person picked last time —a reader that changes the dark page or the whole screen twice in a row does not
-- have to bring the bar down to come back—. Before, every tap on the foot opened the `View`, and whoever wanted to go to Contents
-- had to unfold the `Book` every time (docs/46, C4).
local menu_last = 1

local function release_menu()
  if menu ~= nil then
    menu:release()
    menu = nil
  end
end

-- **What the menus say**: the Book has the Shelf —the Contents will be here when the book gives its real chapters
-- (C2, C14)— and the View has the whole glass and the dark page, which are the two states of this page. An entry with
-- `checked` carries its box, even when it is off (docs/30, docs/90).
local function menu_items()
  return {
    -- **The Book is Shelf, Contents and Page** (docs/46, C1, C14 and C15): where the books are, which chapter and which
    -- page of it.
    { title = 'Book', items = { 'Shelf', 'Contents', 'Page', 'Marks' } },
    -- **And the `View` has the foot** (1.1.48, docs/46 C18): the two things of the whole screen and of the dark page, and the row of
    -- words of the foot, which is a preference of the person and not a shape of the book.
    { title = 'View', items = {
      { label = 'Full screen', checked = ui.full_screen() },
      { label = 'Dark page', checked = dark },
      'Footer',
      'Layout',
    } },
  }
end

local function close_menu()
  if menu == nil then return end
  release_menu()
  -- **The page under the card comes back whole** (0.200.39): the card covered a part of it and a `du` paints only what the
  -- page says has changed —the pixels under the menu were never the page's—, so the piece it covered stayed in paper
  -- and the page lost the title and the drawing above. The wash is of the page and not of the present of each control (docs/30, docs/50).
  if book ~= nil then
    build_the_book()
    ui.present('gc16')
  else
    show_shelf()
  end
end

-- **A choice of the menu**, said by the system with the card already folded (docs/90): the title and the entry, counted
-- from one and in the order of `menu_items`.
local menu_wanted = nil
local function on_menu_pick(title, entry)
  -- **The hook only says what has been picked** (0.200.39): `on_pick` runs with the app's coroutine parked and with this very
  -- control in the system's hands, so releasing the menu here is undoing the page under the drawer's feet —the menu
  -- went and the view with it—. The loop is what lets it go and what opens the page the person has picked (docs/30, docs/90,
  -- and the same rule that `weather` already follows with `save_the_credentials`).
  menu_wanted = { title = title, entry = entry }
  -- **And the title that has been used is the one that will open next time** (0.200.40): the bar comes down where the person
  -- was working and not always on the `View` (docs/46, C4).
  menu_last = title
  -- **The finger that chose an entry belongs to the entry** (docs/46, C14): the system answers the press and the same
  -- finger also arrives as a tap, and the page behind the card must not turn for it.
  swallow_tap = sys.time_ms() + 600
end

local function do_the_menu_pick()
  local want = menu_wanted
  if want == nil then return false end
  menu_wanted = nil
  release_menu()
  local title, entry = want.title, want.entry
  if title == 1 then
    if entry == 1 then
      show_shelf()
    elseif entry == 2 then
      lists.open_the_index()
    elseif entry == 3 then
      lists.open_the_pages()
    else
      marks.open_the_list()
    end
  elseif entry == 1 then
    -- **The system answers with `on_resize`**, which builds the page in the new box: nothing else is owed here.
    ui.full_screen(not ui.full_screen())
  elseif entry == 2 then
    dark = not dark
    build_the_book()
  elseif entry == 3 then
    open_footer()
  else
    open_layout()
  end
end

local function open_menu(which)
  if menu ~= nil or book == nil then return end

  -- **A menu takes the dial, so the page gives it back** (docs/30, docs/46 C3): a control the dial leaves is not entered
  -- any more, and a person who comes back to the page says «enter» again. The foot of the cover is not a page's.
  page_mode = false
  if not cover_mode then say_foot() end

  local bar = ui.menu_bar(kPageW, kPageH)
  if bar == nil then return end

  bar.items = menu_items()
  -- **The title that comes down is the person's** (0.200.40): the `Book` first —which is where the Shelf, the Contents and the
  -- Page are— and then the one picked last time. **From the keys the one that asks rules** (0.145.0): the long press
  -- asks for the `Book`, because the arrows only walk the entries of the open title and a title is unfolded by the glass and not by the dial
  -- (docs/46, C4 and docs/90).
  bar.open = which or menu_last
  bar.index = 1
  bar.bar_height = kMenuBar
  bar.color = ink_level()
  bar.background = paper_level()
  bar.dim = 8
  bar:place(0, 0)
  bar.on_pick = function(self, which_title, which_entry)
    on_menu_pick(which_title, which_entry)
  end
  menu = bar
  -- **The menu keeps the dial and the finger** (0.200.39): without the circle, the taps never reach the control —the system only
  -- gives the gestures to the control that has the focus— and what receives them is this file, which closes the menu at any tap under
  -- the bar. It was the real defect: the menu opened, the tap that had to pick an entry closed it, and the page was made again
  -- without the piece the menu covered (docs/30, docs/90).
  if ui.focus ~= nil then ui.focus(bar) end
  ui.present()
end

-- **A page is turned with a finger or with a key** (0.135.0), and the two say the same three things: a drag to the
-- left is the page after this one, a drag to the right the one before, and a drag up the beginning of the chapter.
-- The length is a hand's, and the way that moves more is the way the gesture is: a diagonal is not two pages.
--
-- The gestures are shapes of the flow of fingers that the system makes (`touch.gesture`, docs/30) and not something
-- the chip knows. **The keys arrive through the queue** (0.181.2): the app is a subscriber in cascade, so it hears the keys the
-- dial does not take —this page has no focusable control to walk— and the ones it does not want it leaves, which is the
-- guard of its own function (docs/30, docs/90).
local kSwipe = 60

local function on_gesture()
  if touch == nil or touch.gesture == nil then return end

  local gesture = touch.gesture()
  if gesture == nil then return end
  -- **The first gesture ends the silence** (0.200.54): from here on the page the person is looking at may change, and what is
  -- painted is what they have to see (docs/30, docs/46).
  nothing_to_paint = false

  -- **The three taps are of this page** (0.200.24, docs/46 C3 and D1): the system was asked for the gesture at the top of this
  -- file, so what is left is to do its two jobs here —a card that is up goes away, and a page that has the whole glass gives the
  -- bar back, which is what `on_resize` then draws again—. **What it does not do is close the book**, which is what the owner asked for.
  if gesture.kind == 'triple' then
    if lists.up() then
      lists.close()
    elseif menu ~= nil then
      close_menu()
    elseif ui.full_screen ~= nil and ui.full_screen() then
      ui.full_screen(false)
    end
    return
  end

  -- **The finger that chose a row belongs to the row** (docs/46, C14): the system answered the press and the same
  -- finger arrives here once more, and a page turned by it would be a page nobody asked for.
  if gesture.kind == 'tap' and sys.time_ms() < swallow_tap then return end

  -- **The list has its gestures and the reader does not touch them** (0.200.43, the owner: *«When the view changes, the gestures have to be removed
  -- and the own ones put in»*). A swipe over the rows is the list turning its page —the same gesture that turns a page of the book,
  -- which is why the two cannot both listen— and this file closed the index on every drag, so turning a sheet in the list
  -- was going back to the page of the book. The ways out are the three taps and the long press, which the list does not use
  -- (docs/46, C14 and docs/30).
  if lists.up() then
    if gesture.kind == 'long' then lists.close() end
    return
  end

  if screen == nil or book == nil then return end

  -- **With a menu up, the finger is the menu's**: a tap below the row of words and a swipe put it away, and neither
  -- turns the page behind it. The tap that chose an entry was already answered by the system and the menu is gone by the
  -- time this one arrives (docs/90).
  if menu ~= nil then
    local kind = gesture.kind
    if kind == 'long' or kind == 'drag' then
      close_menu()
    elseif kind == 'tap' and (gesture.y or 0) >= kMenuBar then
      close_menu()
    end
    return
  end

  -- **And with a notice up the finger is the notice's**: the band and its card are the last word on the glass, and a tap
  -- that opens or dismisses them is not a page turn (0.140.0, docs/46 C12). **And the same with a note of the text** (docs/46 C22).
  if notice.up() or links.up() then return end

  -- **A long press is the menu**, which is the one gesture that does not fight a page turn: a drag is a page and a tap is
  -- a page too (docs/46, C3 and C4). **And over the text it is a picking** (1.1.48, docs/46 C17): the foot has had the menu since
  -- 0.200.20, so the long press of the paper is left for the marks, which is the only gesture a page of text asks for and did not have.
  if gesture.kind == 'long' then
    if not cover_mode and (gesture.y or 0) < kPageH and marks.pick_at(gesture.x or 0, gesture.y or 0) then return end
    open_menu()
    return
  end

  -- **The tap does not turn the page**: the foot is the menu, on the text it is a door or nothing (docs/46, C3, C5 and C22).
  if gesture.kind == 'tap' then
    if not in_the_whole_glass() and (gesture.y or 0) >= kPageH then
      open_menu()
    else
      links.tap(gesture.x or 0, gesture.y or 0)
    end
    return
  end

  if gesture.kind ~= 'drag' then return end

  local dx = gesture.dx or 0
  local dy = gesture.dy or 0
  if math.abs(dx) >= math.abs(dy) then
    if dx <= -kSwipe then
      turn_forward()
    elseif dx >= kSwipe then
      turn_back()
    end
  elseif dy <= -kSwipe then
    first_page()
  end
end

-- **The system gave the app another view** (0.136.0, docs/46 D1): the whole glass when it is asked for, and the glass
-- under the bar when three taps give it back —which the system hears and the app does not—. The page of a book is drawn
-- again in the new box, on the byte it was at: a resize is not a page turn and the position does not move.
function on_resize(width, height)
  -- **A new view takes the controls with it** (docs/90): the menu of the page before is a canvas nobody has any more.
  release_menu()
  use_view(width, height)
  -- **A card of the marks rules while the band of the keyboard comes and goes** (1.1.48, docs/46 C17): the view is smaller while
  -- the person writes and bigger when the band goes, and composing the book twice under a card nobody is looking at is ink spent on
  -- nothing. The page is made again when the card has closed, and the byte has not moved.
  if marks.busy() then
    ui.present()
    return
  end
  if lists.up() then
    -- **The index is built again in the new box**: its rows are controls of a page that is gone, and a row a finger
    -- can press on a page that is gone is a row that opens nothing (docs/30).
    lists.open_the_index()
  elseif pending ~= nil then
    -- **A book that is still being opened keeps its page** (docs/46, C8): the loading page is drawn again in the new box
    -- and the book opens in the turn that comes, which is where it was going anyway.
    ask_for(pending)
  elseif book ~= nil then
    -- **A resize is not a page and not a cover** (docs/46, D1 and C7): the byte does not move, and the glass that held
    -- a cover holds it again in the new box.
    build_the_book()
  else
    show_shelf()
  end
end

-- **The keys of the board**: the centre **enters the page** and leaves it, and while it is entered the two keys turn
-- it —up goes back and down goes forward, the same order as the fingers—. It is the gate of the slider (docs/30):
-- before the centre the keys are the walk of the dial, and this page has no control to walk, so they do nothing. A
-- notice or a menu is a page of its own and takes the keys and the mode with it (docs/46, C3, C4 and C12).
-- **The keys through the queue** (0.181.2): `button.subscribe` is the queue of the system, and the app says which function hears
-- the keys instead of the system looking for a global called `on_button`. The mode is **cascade** because this page wants the
-- keys the dial does not take —the menu that is open walks the dial, and the guard below leaves the keys to it— and the place
-- is given back by the system when the app ends (docs/30, docs/46).
button.subscribe(function(event)
  local kind, key = event.kind, event.key
  -- **And a key ends the silence of a return as well** (0.200.54): the keys turn the page and open the menu, so what is painted
  -- from here on is what the person asked for (docs/30, docs/46).
  nothing_to_paint = false
  -- **A book is what the keys are for**, and the lists of it take the keys themselves (docs/46, C14 and C15).
  if book == nil or lists.up() then return end

  -- **A long press of the centre is the menu** (0.145.0, docs/46 C4), the way a long press on the glass is, and with
  -- the Book unfolded so the dial can walk it: a person at the keys has no finger to unfold a title with. The second
  -- long press folds it again.
  if kind == 'long' then
    if key ~= 0 then return end
    -- **A notice is the last word of the glass and also for the long key** (0.200.17): the finger already left the
    -- notice alone (the `on_gesture` guard) and the centre opened a menu over it, so the card that says what happened
    -- ended up with the row of a menu on top of it (docs/30, docs/46 C12).
    if notice.up() or links.up() then return end
    if menu ~= nil then
      close_menu()
    else
      open_menu(1)
    end
    return
  end

  if kind ~= 'press' or screen == nil then return end
  if menu ~= nil or notice.up() or links.up() then return end

  if key == 0 then
    page_mode = not page_mode
    -- **The foot of the cover is not a page's**: the mode has no `keys` to say there (docs/46, C7).
    if not cover_mode then say_foot() end
    return
  end

  if not page_mode then return end

  if key == 1 then
    turn_back()
  elseif key == 2 then
    turn_forward()
  end
end)

-- The book of the manifest, when the shell opened one with `open`: the app starts on its page and not on the shelf
-- (docs/46, B10). It opens through the loading page like a book picked on the shelf (docs/46, C8).
-- **And the circle of the shelf the person left there** (0.189.52, docs/30): the shape is read before the shelf is
-- built, and a path that the disk does not have any more is not a ring —the shelf clamps it to its first cell—.
local was = load_state()
if was ~= nil then
  if was.focus ~= nil and was.focus ~= '' then shape.focus = was.focus end
end

local opened = app.args and app.args.path
local coming_back = (app.args ~= nil) and (app.args.restore == true)
-- **And whether the app has started with a book or without** (0.200.44): a shelf that comes back by itself is either a door of the file or
-- a start of this app, and the two are told apart here: a start without a path is a second line of this one (docs/46, B10).
console.print('reader: opened, path=' .. tostring(opened) .. ', back=' .. tostring(coming_back))
-- **And whether the glass still holds the drawing of this page** (0.200.54): a page that an alarm window parked comes back to a
-- glass nobody painted over, and what this file has to do then is **compose the page and not present it**: what is there is
-- already what has to stay (the owner: *«the EPUB puts "Opening book" every few minutes … the epub should not show anything and the user
-- would notice nothing»*). **It is not the same as coming back from a sleep**, where the glass has the picture of the sleep and the
-- page has to be painted (docs/30, docs/60).
quiet_return = coming_back and (app.args.quiet == true)

-- **And what the cells of the shelf need** (1.1.48, docs/46 C16): where the cache is, whether a file is there, whether the shelf is
-- on the glass, how the cache of a book is made and what the finger that picks one does. No global (docs/46, D6). **And it is
-- connected before the first page** (1.1.50): `show_shelf` calls `cells.queue_the_covers` and a start that showed the shelf broke
-- with `cells.lua:43: attempt to index a nil value (upvalue 'ctx')`; in the emulator it was not seen because there was a book remembered.
cells.connect({
  cache_of = function(path)
    local folder, name = tostring(path or ''):match('^(.*/)([^/]+)$')
    if folder == nil or name == nil then return nil end
    return folder .. '.' .. name .. '.cache.ics'
  end,
  a_file = function(path)
    local ok, there = pcall(fs.stat, path)
    return ok and type(there) == 'table' and there.type == 'file'
  end,
  the_shelf_is_the_glass = function() return book == nil and screen ~= nil end,
  make_the_cache = function(one)
    -- **The cache of a book is made by the system** (0.146.0, docs/46 C11): the book is opened, the name of its cover is asked and the
    -- cache is written beside it, so the shelf does not have to know anything about the zip (docs/30, docs/70).
    local ok = epub.open(one.path)
    if not ok then return false end
    local _, _, _, _, cover = chapters.chapters_of_book()
    if cover ~= nil then epub.thumbnail(cover, cells.the_cover_size()) end
    epub.close()
    return true
  end,
  open_the_book = function(one)
    if pending == nil then ask_for(one) end
  end,
})

-- **Which book this start has to show** (docs/46, B10): the one the door gives it, or the one that was being read when the app
-- started itself again. **The book is looked for on the shelf and not on the disk**: the books of the machine are the system's door
-- (`epub.books`, which is the list `books` already has) and an app does not walk the flash (docs/30, docs/70); a name that is not on
-- that list is a book that went away, and what is left is the shelf.
local one = nil
if opened ~= nil and opened ~= '' then
  one = { path = opened, title = opened:match('([^/]+)%.epub$') or opened }
else
  -- **And a page that returns goes back to the book that was being read** (0.200.45, the owner: *«the EPUB closes the current book when
  -- salta una alarma»*): the path comes from this app's own `status` block, so it does not depend on the kernel handing it over at
  -- the start (`AStart::path`); **where it was inside the book is already in the positions file** and it opens it again alone (docs/46, C6 and C7).
  local last = the_book_remembered()
  for _, there in ipairs(books) do
    if last ~= '' and there.path == last then one = there end
  end
end

if one == nil then
  -- **And a shelf that comes back is the same shelf** (0.200.54): the glass that was parked held it —the app builds its cells again
  -- so the finger has something to press— and the same rule as the book holds: compose and do not present, or the person browsing
  -- the shelf sees it flash every ten minutes (docs/30, docs/46).
  show_shelf(nil, quiet_return)
  if quiet_return then
    ui.forget_damage()
    nothing_to_paint = true
  end
elseif quiet_return then
  -- **The loading page only when there is someone to look at it** (0.200.54): `Opening book...` is a page —a canvas of the whole
  -- glass presented at once—, so a quiet return skips it and opens the book in the next turn, which is the way it always goes
  -- (`pending`, docs/46 C8). That page is what the owner saw every ten minutes.
  console.print('reader: back to ' .. one.path .. ' with nothing to paint')
  pending = one
else
  ask_for(one)
end

-- **What the lists need, and that is it** (1.1.48, docs/46 D6): the view, the doors of this file and the four things the rows
-- know about the book —the index, the pages of the chapter, where the reader is and in which chapter—. No global: the module can be
-- tested alone and this file does not have to know how a row is painted (docs/46, D6).
lists.connect({
  view = function() return view end,
  build = function() build_the_book() end,
  release_the_page = function() release_page() end,
  leave_the_page = function() page_mode = false end,
  say = function(what, body) notice.put(what, body) end,
  shelf = function(why) show_shelf(why) end,
  book = function() return book end,
  chapter = function() return chapter end,
  toc = function() return toc end,
  pages = function() return pages end,
  walked = function() return walked end,
  here = function() return page_index(from) end,
  anchor = function(what, name) return epub.anchor(what, name) end,
  open_chapter = function(what, byte) return open_chapter(what, byte) end,
  swallow_the_tap = function() swallow_tap = sys.time_ms() + 600 end,
  -- **The three numbers of the open book, and nothing else** (1.1.50, docs/46 C21): the page of the layout asks this file what each
  -- number is worth now and where a choice is written, so the lists module does not have to know how a setting is named nor where it lives.
  layout_rows = function()
    local out = {}
    for i, one in ipairs({ { 'margin', 'Margin', look.kMargins }, { 'body', 'Text', look.kBodies },
                           { 'title', 'Title', look.kTitles } }) do
      local items, index = {}, 1
      for at = 1, #one[3] do
        items[at] = tostring(one[3][at])
        if one[3][at] == look[one[1]]() then index = at end
      end
      out[i] = { label = one[2], items = items, index = index }
    end
    return out
  end,
  layout_took = function(at, which)
    local one = ({ { 'margin', look.kMargins }, { 'body', look.kBodies }, { 'title', look.kTitles } })[at]
    if one == nil then return end
    local value = one[2][which or 0]
    if value == nil then return end
    look.set({ [one[1]] = value })
    look.save((book ~= nil) and book.path or nil, false)
  end,
  layout_save = function(every)
    local where = (book ~= nil) and book.path or nil
    if every then look.save(where, true) else look.forget(where) end
    -- **And the page closes before the book's is made** (1.1.50): `build_the_book` does not release the controls of the module and
    -- they stayed painted over the text; `lists.close` is releasing and making the one below again (docs/30).
    lists.close()
  end,
  go_to_the_byte = function(byte)
    cover_mode = false
    from = byte
    forget_page()
    build_page(false)
  end,
})

-- **And the name of a book is the one of the marks** (1.1.48, docs/46 C21): `look` saves the settings of a book with the same key
-- that `notes` saves its marks with, so the two things of a book live with the same name and the module does not have to know how
-- a path is cleaned (docs/46, docs/70).
look.connect({ key_of = notes.key_of })
look.read_the_foot()

-- **What the module of the marks needs, and that is it** (1.1.48, docs/46 C17 and D6): the page that is up, the corner it is
-- painted in, the two inks of the glass, the doors of the reader —build the page, open a chapter, show a list, say a notice— and the
-- book. No global: the module can be tested alone and the reader does not have to know where any of this lives.
marks.connect({
  page = function()
    -- **The last page of the chapter ends where the chapter ends** (1.1.48): `epub.page` says the page after this one starts at
    -- zero when this was the last one of the chapter, so the end of the sheet is the one of the chapter. With the zero, a mark
    -- of the last page was never painted —the piece fell outside the range `from..next`— and there was nothing in the log that
    -- said it (docs/46, C17).
    local after = (next_at ~= nil and next_at > 0) and next_at or bytes
    return { screen = screen, chapter = chapter, from = from, next = after }
  end,
  width = function() return kPageW end,
  height = function() return kPageH end,
  margin = function() return look.margin() end,
  ink = ink_level,
  paper = paper_level,
  book = function() return book end,
  path = function() return (book ~= nil) and book.path or '' end,
  cover = function() return cover_mode end,
  chapters = function() return chapter_list end,
  build = function() build_page(false) end,
  list = function(what, rows, marked, pick) lists.open(what, rows, marked, pick) end,
  go = function(chapter_of_it, byte)
    lists.release()
    return open_chapter(chapter_of_it, byte)
  end,
  say = function(head, body) notice.put(head, body) end,
})

-- **The doors of the text** (1.1.82, docs/46 C22): what a `<a href>` opens is the module's business, and this sheet only tells it
-- which chapter is open and how another one is opened (docs/46, C22).
links.connect({
  view = function() return view end,
  height = function() return kPageH end,
  margin = function() return look.margin() end,
  chapter = function() return chapter end,
  chapters = function() return chapter_list end,
  open_chapter = function(what, byte) return open_chapter(what, byte) end,
})

-- **The three doors of the goodbye** (docs/30, docs/40): the ring of the shelf is saved here as well, because an app does not
-- always see the end coming —a raise, the ESC, a `poweroff`—. The position inside a book is the app's own file and it is
-- written when a page turns.
function on_pause() save_state(shape) end
function on_save() save_state(shape) end
function on_close() save_state(shape) end

while true do
  -- **The book asked for in the turn before opens in this one** (docs/46, C8): the loading page was presented on the
  -- glass before the callback that asked ended, and this is the next turn.
  if pending ~= nil then
    local one = pending
    pending = nil
    open_book(one)
  end

  -- **And a notice whose last card was dismissed goes now**: the turn that heard the cross is not the one that takes
  -- the control away (docs/90).
  if notice.gone() then
    notice.release()
    ui.present()
  end

  -- **Where the circle of the shelf is, saved when it moves** (0.189.52, docs/30): a grid of `items` moves its own cursor and
  -- tells nobody, so the one place that knows is this turn, and the copy to the block is a kilobyte in the PSRAM.
  if shelf_grid ~= nil and #books > 0 then
    local at = shelf_grid.index
    if at ~= nil and at >= 1 and at <= #books and books[at].path ~= shape.focus then
      shape.focus = books[at].path
      save_state(shape)
    end
  end

  on_gesture()
  -- **And what the menu has asked is done here** (0.200.39): the control is let go and the page it asked for is opened with the
  -- coroutine running and the system out of the callback, which is the only way neither the drawer nor the dial gets hung
  -- on a control that is not there any more (docs/30, docs/90).
  do_the_menu_pick()
  -- **And what the card of a mark has asked** (1.1.48): it is the same rule as the menu of the page —the card is let go and
  -- the page is painted with the coroutine running, which is the only way neither the drawer nor the dial gets hung.
  marks.do_the_pick()
  -- **And the foot the list has picked** (1.1.48, docs/46 C18): the box of a word of the foot is changed here and the list is put
  -- up again with it, which is what keeps picking two words in a row from costing the menu opened twice (docs/46).
  if foot_wanted ~= nil then
    local at = foot_wanted
    foot_wanted = nil
    local word = look.kWords[at]
    if word ~= nil then
      look.toggle_foot(word)
      open_footer()
    end
  end
  -- **And the back arrow and the field of a page of the module of the lists** (1.1.50): the key of the head and the field of a
  -- number leave their wish in the module —a hook runs with the coroutine parked— and it is done here, with the running coroutine
  -- (docs/30, docs/90).
  lists.do_the_pick()
  -- **And what the list of the settings has asked** (docs/46 C21), and the card of one of the three numbers (1.1.50).
  lists.do_the_layout_choice()
  -- **The count of the chapter takes a few pages of every turn** (docs/46, C5), and the strip is drawn again when it
  -- has landed: a foot painted every turn would be ink spent on a number that has not changed (docs/50).
  if count_some() and not counting then draw_strip() end
  -- **And a cover that is missing is made while the shelf is on the glass** (0.200.18, docs/46 C11): one book a turn, so a shelf
  -- of books nobody has opened still ends up with its pictures, and the book that is open is never touched (docs/30, docs/75).
  if book == nil and shelf_grid ~= nil then cells.make_one() end
  ui.present()
  sys.delay(50):await()
end
