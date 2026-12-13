--[[
moonlight: **the shop of downloads of lunokOS** (0.200.0, the owner: *«We will make the shop of downloads of lunokOS. We will
call it "Moonlight Installer"... You download the list of files, you download the manifesto.json and you go on downloading the icons. You will show
a list of apps with its icon in a list, over the list a search box, with its magnifier and the whole
catch. Typing in that box makes the list shrink until the app looked for is found. If you touch an app of the list you go
to a details view where you have all the info of the app. And the "Install" button if the app is not in the system, "Uninstall" if it is and
"Upgrade" if the version is bigger. In case of having an app of a version more advanced than the one of the repo you will have to mark it
with a different background»*).

TWO PAGES AND ONE THING BEHIND THEM:

  · **the list** — the title with its subtitle (**`package manager`**, 1.0.12, the owner: *«Under the title of Moonlight put
    "package manager" as a subtitle, with a smaller letter»*), a `Refresh`, the search box with its magnifier, the rows
    of the apps (the icon, the name and the version that is here and the one that is in the repository) and the pager. Writing in the box
    **shrinks the list**;
  · **the card** — the big icon, the name, the id and the author, the two versions, the boards and the whole description, with
    **a single button** that is the one that applies: `Install` if it is not there, `Upgrade` if the repository's is newer, `Uninstall` if it is.

And **a third one that is born from the card**, the gallery of screenshots: the list of pictures is answered by the repository —two folders and two
trips on the network— and until it has done so the glass shows **a card of «Loading...»** and not a still page; if the app has
none, it says **«No images available»**, and if the repository has not answered, the reason under it (1.0.12, the owner: *«When the
gallery loads, you should show a modal saying "Loading..." or something similar... If there are no screenshots you say "No
images availiable"»*).

And behind it `store.lua`, which is the one that speaks with github.com (what the `repo` command does), and a **queue of work** that the
loop empties **one app per turn**: downloading a manifest and its icon can take a second and forty-one apps are forty-one
turns, and the page has to be touchable while that happens (docs/30, docs/85).

**TWO THINGS THAT THIS PAGE DOES AND THAT ARE NOT SEEN** (docs/30, docs/45, docs/90):

 1. **the page is not built again while typing**: the text box has the focus of the keyboard and the cursor, and
    releasing it at every letter would be losing the cursor and asking for the keyboard again. What is rebuilt is **the list** and no more
    (`refilter`), and an answer that arrives from the repository **touches the labels that are already there** (`update_rows`) instead of
    making the rows again: every row has an icon, and an icon is a PNG decode (docs/75).
 2. **an app that is more advanced here than in the repository carries the grey background** (`kNewer`): it is the only way this glass has
    to say it with no other word, and it is what the owner has asked for.

**An administrator app** (the manifest carries `admin` in `permissions`): the system lets it write where the prompt writes, and that is
what makes install and uninstall possible from the glass (docs/40, docs/70).
]]

local store = require('store')

-- **The magnifier is a real mark and not a circle drawn by hand** (0.200.0, the owner: *«The thing on the left of the search box is
-- a magnifier? it is not seen, it is too thin, look for a good magnifier icon in the font we have from awesome»*): `res/marks.ttf` is a
-- glyph of FontAwesome —the one of the magnifier, U+F002— written with `tools/make_keys.py` in one byte (`\1`), which is what an app can
-- write in a text of this system: the drawing is done by the face and not by a table of coordinates of mine (docs/30, docs/45).
local marks_face, marks_why = ui.load_font('/apps/moonlight/res/marks.ttf')
if marks_face == nil then console.print('moonlight: res/marks.ttf: ' .. tostring(marks_why)) end
local kLens = '\1'

local function say(t) console.print('moonlight: ' .. t) end

-- The sizes of the paper project in pixels of line, asked of the face the system draws with (docs/45 § 3).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end
  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end
  return scale
end

local kSmall = scale_for(33)
local kBody = scale_for(43)
local kTitle = scale_for(57)
-- **The state goes one step below the version** (0.200.0, the owner: *«the «up to date» next to the version (and in small
-- text)»*): the version is a number a person looks for and the state is a note about it, so the note is a size smaller
-- and it sits at the version's side instead of at the other end of the row.
local kTiny = scale_for(26)

local Margin = 12
local Gap = 8
local INK, PAPER = 0, 15
-- **The background of a row that is of a version more advanced than the one of the repository** (0.200.0): a light grey and not the paper,
-- which is the only way this glass has to say "this one is not like the others" with no other word (docs/30, docs/90).
local kNewer = 13
-- **A dimmed mark is mid grey and not a lighter tone** (0.200.0): the circular arrow of `Refresh` is drawn in level five while
-- the shop does not have to ask the repository yet, and in ink when it does (docs/30, docs/90).
-- **An app that is already here, in a lighter tone** (0.200.0, the owner: *«The installed apps have to have a different colour (text a
-- bit lighter)»*): level five is a mid grey that reads on the paper and is not the ink of the ones that are not here. A row
-- with the grey background —the one that is *newer here*— keeps its ink, because grey on grey is a word nobody reads.
local kInstalled = 5
local kDim = 5
-- **The three tones of the key of the card** (0.200.1): the sixteen levels of this glass are the paper at fifteen and the ink at
-- zero, so `Install` keeps the paper, `Upgrade` one step below and `Uninstall` goes down to the middle —the tone that the finger
-- finds without looking for it and that the dial must not be the first to offer (docs/30, docs/45, docs/90).
local kToneIn = 15
local kToneUp = 13
local kToneOut = 9
-- The key of the arrow: a square of the size of the mark's drawing, like the one of the panel of the bar.
local kAskW = 64
local kAskH = 48
-- **The height of the card of the question** (0.200.0): the card measures `height / 7` for its doors and the rest is the title,
-- the message and the note. **Five hundred** (0.200.1, the owner: *«Taller buttons»*): the two doors want seventy-one pixels
-- of height —the most the kernel gives a card this tall—, the message fits at the body size and the note keeps a line under it
-- (docs/30, docs/90).
local kAskCardH = 500
-- **The repository is asked every two hours** (0.200.0, the owner: *«a circular arrow and disabled for now (it already refreshes on
-- start, and the ideal would be to wait 2h to enable the refresh)»*): the age of the cache —the `mtime` of the index, which the
-- system keeps since 0.199.0— is what decides, and a clock nobody set means "ask", never "wait" (docs/70).
local kRefreshEvery = 2 * 3600
-- **The rows are almost cards** (0.200.0, the owner: *«The icons are cut in the list! You have to make the rows taller,
-- almost cards»*): the icon takes the first floor and it is **ninety-six pixels, the size of the drawing an app ships**, so it
-- is not a ninety-four-pixel picture squeezed into sixty and it cannot look cut. The title sits beside it and **under the
-- icon** goes the second line at the whole row's width —the version touching the icon's side and the state glued to it a size
-- smaller—, which is what the owner drew. **A hundred and forty-eight and not a hundred and fifty-six**: the strip of the pages at the foot of
-- the list takes forty-one pixels and with a hundred and fifty-six that band cost a whole row —three per page instead of four—,
-- which is what `list_page_of` says and what the counter of the page showed.
local kRow = 148
local kIcon = 96
local kIconBig = 96
-- **The width of a button is measured and not guessed, and it is measured while painting** (0.200.0): the first run of the page on the
-- emulator showed `R...`, `B...` and `N...` —a button of a hundred and four pixels holds four letters at the body size of this
-- face, not seven—, and a second run said `Refre...` because the measure had been taken **when the app was loaded**, when the
-- face of the system was not the one the page draws with. `ui.text_width` is the same measure the face draws with, and the
-- one that counts is the one asked for while the page is being built (docs/30, docs/45).
local function a_width_of(text, scale, least)
  -- **Thirty-two pixels belong to the frame and not to the word**: the key of a button gives sixteen pixels of margin on each side
  -- (`text_left = x + 16`, `text_width = width - 32`, docs/30) and a width of the word plus twenty-eight cut it by the
  -- four pixels that were missing —`Refre...`—. Forty leave the word whole with eight of air.
  local said = math.floor(ui.text_width(text, scale)) + 40
  return (said < least) and least or said
end

-- **The subtitle of the page** (1.0.12, the owner: *«Under the title of Moonlight put "package manager" as a subtitle, with a smaller
-- letter»*): the shop says what it is under its own name, which is the one thing a person landing here does not know. It is a
-- word of the app and not a translation of the manifest, and it lives here so the title and the box under it are measured from
-- the same number (docs/30).
local kSubtitle = 'package manager'

-- **It does not ask whether there is glass**: the manifest says `needs: display` and the system does not let this shop start on a board that
-- has none (1.0.19, the owner: *«since the manifest gives the list of capabilities, the apps do not have to ask whether there is glass or not»*).
local wid, hei = 0, 0
do
  local c = ui.caps()
  wid, hei = c.width, c.height
end

-- ---------------------------------------------------------------- the shape that is remembered

local kLayout = 'v3'   -- the shape of the view: `first` is a **row** and `shot` the screenshot of the gallery (0.200.2, 0.200.5)
local kStateBytes = 1024
local state_block = nil

local page = 'list'    -- 'list', 'detail' or 'gallery'
local query = ''       -- what is in the search box
local chosen = ''      -- the app of the card
local shot_ = 1        -- which screenshot of the gallery is seen (1 to n)
local wanted_shot = nil -- the picture of the repository the loop has to download
local first_ = 1       -- the first row of the list that is seen (0.200.2: it was the page)
local focus_ = ''      -- the name of the control where the circle was
local asked = nil      -- what a hook has asked for and the loop does
local wanted = ''      -- the app the button of the card asks for
local asking = false   -- the card of the «Are you sure?» is over the card
-- **What the bar does while a job is on its way** (0.200.2): 0..100 when it is known how much is left and -1 when not —the number
-- `ui.progress` paints as «I do not know yet»—, and `nil` means that there is nothing to wait for and the bar is not there (docs/30).
local progress_ = nil
local painted_ = ''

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
  block:write(0, string.format('layout=%s\npage=%s\nfirst=%d\nchosen=%s\nshot=%d\nquery=%s\n',
                               kLayout, page, first_, chosen, shot_, (query:gsub('[\r\n]', ' '))))
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, block:size()) or ''
  local at = {}
  for line in text:gmatch('[^\r\n]+') do
    local k, v = line:match('^([%w_]+)=(.*)$')
    if k ~= nil then at[k] = v end
  end
  if at.layout ~= kLayout then return end
  if at.page == 'detail' then page = 'detail' end
  if at.page == 'gallery' then page = 'gallery' end
  local k = tonumber(at.shot)
  if k ~= nil and k >= 1 then shot_ = math.floor(k) end
  local n = tonumber(at.first)
  if n ~= nil and n >= 1 then first_ = math.floor(n) end
  if at.chosen ~= nil then chosen = at.chosen end
  if at.query ~= nil then query = at.query end
end

-- ---------------------------------------------------------------- what is known of the repository and of the disk

local repo = {}       -- id -> { id, title, version, icon, author, boards, says } of the repository
local have = {}       -- id -> { version, title, icon } of what this board has
local status_ = ''    -- the last thing the app has said, in the line below
local busy = false    -- a job of the button (install, take out) is on its way
local queue = {}      -- the apps that are still to be asked to the repository
local queue_total = 0 -- how many they were when it was asked, which is what the bar counts
local queue_done = 0  -- how many of them have been asked for

local function installed_now() have = store.installed() end

local function repo_count()
  local n = 0
  for _ in pairs(repo) do n = n + 1 end
  return n
end

-- **In which state an app is** (0.200.0): `not here` if it is not there, `here only` if the repository does not have it, and if it is in both
-- places `store.compare` compares it, which counts the numbers and not the letters (docs/40).
local function state_of(id)
  local here = have[id]
  local there = repo[id]
  local mine = (here ~= nil) and (here.version or '') or ''
  local theirs = (there ~= nil) and (there.version or '') or ''
  if here == nil then return 'not here', theirs end
  if there == nil then return 'here only', mine end
  local order = store.compare(theirs, mine)
  if order > 0 then return 'upgrade to ' .. theirs, mine end
  if order < 0 then return 'newer here', mine end
  return 'up to date', mine
end

local function title_of(id)
  local there = repo[id]
  if there ~= nil and there.title ~= nil and there.title ~= '' then return there.title end
  local here = have[id]
  if here ~= nil and here.title ~= nil and here.title ~= '' then return here.title end
  return id
end

-- The icon of an app: **the one of the repository if it is already in the cache** (the same drawing as the manifest's, and that is why it wins)
-- and if not the one this board has installed (docs/70).
local function icon_of(id)
  local file = store.icon_path(id)
  if fs.stat(file) ~= nil then return file end
  local here = have[id]
  if here ~= nil and here.icon ~= nil and here.icon ~= '' then return here.icon end
  return nil
end

-- **The list, filtered by the search box**: the title or the id, and capitals do not count —whoever writes `jelly` wants
-- to find `Jellyfin`—. It is done every time the box changes and every time an app arrives from the repository (docs/30).
local function visible()
  local needle = string.lower(query)
  local rows, seen = {}, {}
  local function one(id)
    local title = title_of(id)
    if needle ~= '' then
      local in_id = string.find(string.lower(id), needle, 1, true) ~= nil
      local in_title = string.find(string.lower(title), needle, 1, true) ~= nil
      if not in_id and not in_title then return end
    end
    local state, version = state_of(id)
    rows[#rows + 1] = { id = id, title = title, state = state, version = version }
  end
  for id in pairs(repo) do
    if not seen[id] then seen[id] = true one(id) end
  end
  for id in pairs(have) do
    if not seen[id] then seen[id] = true one(id) end
  end
  table.sort(rows, function(a, b)
    local left, right = string.lower(a.title), string.lower(b.title)
    if left == right then return a.id < b.id end
    return left < right
  end)
  return rows
end

-- **Whether the repository has to be asked** (0.200.0): the age of the cache is the `mtime` of the index. A file that is not there, a
-- `mtime` of zero —which means nobody knows, not "very old"— and a board whose clock was never set all answer `true`: a shop
-- that cannot tell is a shop that asks.
local function may_refresh()
  local info = fs.stat(store.index_path())
  if info == nil then return true end
  local wrote = tonumber(info.mtime) or 0
  if wrote <= 0 then return true end
  local now = time.now()
  if now == nil or now <= 0 then return true end
  return (now - wrote) >= kRefreshEvery
end

-- How old what is known is, said in words: a dimmed mark with no reason said is a mark that looks broken.
local function asked_age()
  local info = fs.stat(store.index_path())
  if info == nil then return 'the repository has not been asked yet' end
  local wrote = tonumber(info.mtime) or 0
  local now = time.now()
  if wrote <= 0 or now == nil or now <= 0 then return '' end
  local secs = now - wrote
  if secs < 0 then secs = 0 end
  if secs < 120 then return 'asked just now' end
  if secs < 3600 then return string.format('asked %d min ago', secs // 60) end
  return string.format('asked %.1f h ago', secs / 3600)
end

-- ---------------------------------------------------------------- the controls of the page

local owned = {}
local named = {}
local rows_shown = {}
local since_build = 0   -- how many answers have arrived since the last time the rows were made

local function keep(control)
  if control ~= nil then owned[#owned + 1] = control end
  return control
end

local function let_go(control)
  if control == nil then return end
  for i = #owned, 1, -1 do
    if owned[i] == control then table.remove(owned, i) end
  end
  pcall(function() control:release() end)
end

local function give_back()
  for i = #owned, 1, -1 do
    pcall(function() owned[i]:release() end)
  end
  owned, named, rows_shown = {}, {}, {}
end

local function a_label(text, w, scale, ink)
  local label = keep(ui.label(w, ui.line_height(scale)))
  if label ~= nil then
    label.text = text
    label.scale = scale
    label.color = ink or INK
  end
  return label
end

local function a_button(text, w, h, scale, on_click, primary)
  local button = keep(ui.button(w, h))
  if button == nil then return nil end
  button.title = text
  button.scale = scale
  button.primary = primary or false
  button.on_click = on_click
  return button
end

local function draw_now()
  ui.present('gl16')
end

-- **The refusal of the killswitch is said with the words of the person** (1.0.19, the owner: *«Apps without admin can only consult whether
-- whether they have permission and whether any request they make is let through or not, per the killswitch»*): a repository that does not answer is
-- not a shop that is down — the Wi-Fi key of the panel is off, and that is a key and not a retry (docs/30, docs/50).
local function why_words(why)
  if tostring(why) == 'E_NORADIO' then return 'the Wi-Fi key of the panel is off: turn it on and ask again' end
  return tostring(why)
end

-- **The line under the page is where the app says what it is doing** (0.200.0), and it is painted when it changes: a download of half
-- a second with no word is a page that looks dead (docs/30). `quiet` is for the turn of the queue, which paints the
-- list right after and does not need to paint twice.
local function the_status(text, quiet)
  status_ = tostring(text or '')
  say(status_)
  if named.status_line ~= nil then
    named.status_line.text = status_
    if not quiet then draw_now() end
  end
end

-- **The bar of the job** (0.200.2, the owner: *«You have a progress bar for the install/uninstall/update, right???
-- And while we wait: buttons disabled (install/uninstall/update) until the process ends»*): `ui.progress` with the number that
-- is known —the sheets of the queue are a known count— and **a negative when not**: a download of one file does not say how many are missing
-- until the list of the folder arrives, and a bar that lies a percentage is worse than a bar that says it does not know
-- (docs/30). `nil` means that there is no job and the bar is not made.
local function the_progress(value)
  progress_ = value
  local bar = named.progress
  if bar == nil then return end
  local shown = (value == nil) and 0 or math.max(-1, math.min(100, math.floor(value)))
  bar.value = shown
  ui.present('gl16')
end

-- **The magnifier, with the face of the marks** (0.200.0): a `ui.label` of the mark and not a canvas of two circles, because a
-- ring of one pixel on this glass is a smudge and the glyph of FontAwesome is drawn by the face at any size. `kLensScale`
-- is the body that makes it as tall as the search box's line (the glyph is a 1664-unit mark in a 1000-unit em).
local kLensScale = 4

local function a_magnifier(w, h)
  local lens = keep(ui.label(w, h))
  if lens == nil then return nil end
  if marks_face ~= nil then lens:font(marks_face) end
  lens.text = kLens
  lens.scale = kLensScale
  lens.color = INK
  lens.align = 'center'
  lens.valign = 'middle'
  return lens
end

-- ---------------------------------------------------------------- the page: the list

local function list_geometry()
  -- **The subtitle takes a small line between the title and the box**: the top of the rows and the box of the search are measured
  -- from the same three lines, so adding it here and not there is what keeps them from covering each other (docs/30).
  local top = Margin + ui.line_height(kTitle) + ui.line_height(kSmall) + Gap + ui.line_height(kBody) + 8 + Gap
  local pager_h = ui.line_height(kBody) + 16
  local pager_y = hei - Margin - ui.line_height(kSmall) - Gap - pager_h
  local per = math.max(1, (pager_y - Gap - top) // kRow)
  return top, pager_y, per
end

--[[
**ONE ROW YES AND THE NEXT ONE TURNED ROUND** (0.200.0, the owner: *«Can you make every row go the reverse of the one before?»*): odd rows have the
icon on the left and the words on its right, and the even ones are the same row turned round —the icon on the right, the title
on the left, the version and the state swapped with it—, so a list of forty apps reads as a shelf and not as a column:

     [icon] [title]                  [title] [icon]
     [version] [state]               [state] [version]

The two lines of the second row are **two halves of the row** and not a pair of texts one after the other: a half each keeps
every row the same width when a version grows (`1.10.0`), when a state changes (`upgrade to 9.9.9`) and when one arrives from
the repository while the page is on the glass — the light update writes the words and never has to move a box (docs/30).

**The drawing is done at the moment of painting and not at the moment of making the row**: an icon that has not arrived yet is seen when it arrives.
]]
-- The tone of a row: the ink of the ones that are not here, a mid grey for the ones that are already here, and the ink on the row that has the grey
-- background (an app newer here than in the repository), which is the only one where the light grey would not be read.
local function ink_of(row)
  if row.state == 'newer here' then return INK end
  if row.state == 'not here' then return INK end
  return kInstalled
end

-- **The piece that fits, split in two lines by the app** (0.200.4): a label of this system is one line and cuts it with dots,
-- and what a card of three floors wants is two whole lines with the dots only on the last one. The measure is taken with
-- `ui.text_width` while the page is being built, which is when the face is the one that draws (docs/30).
local function two_lines(says, width, scale)
  local first, second = '', ''
  for word in tostring(says):gmatch('%S+') do
    local line = (second ~= '') and second or first
    local next_one = (line == '') and word or (line .. ' ' .. word)
    if line ~= '' and ui.text_width(next_one, scale) > width then
      -- **The first line is the one being filled while `second` is empty** (0.200.4, and it was seen on the glass: the second line
      -- said only `...`): `first` already has words when the first line breaks, so the question is whether the second one has not
      -- started yet and not whether the first one is empty.
      if second == '' then
        first = line
        second = word
      else
        second = second .. ' ...'
        return first, second
      end
    elseif second ~= '' then
      second = next_one
    else
      first = next_one
    end
  end
  return first, second
end

-- **What an app says, asked once** (0.200.4): the manifest of an app is already on the cache after a Refresh, and a row of
-- the list reads it the first time that app appears in a page and never again in this run —a `cached_manifest` per row and per
-- paint would be one file and one decoder for every four rows (docs/30, docs/70).
local blurbs = {}
local function blurb_of(id)
  local said = blurbs[id]
  if said ~= nil then return said end
  local data = store.cached_manifest(id)
  said = ''
  if data ~= nil and data.description ~= nil then
    said = store.plain(tostring(data.description)):gsub('%s+', ' ')
  end
  blurbs[id] = said
  return said
end

-- And the screenshots, which only exist in the app that is here (a crop of the first one, 0.200.4).
local function a_row(row, shown, at)
  local row_w = wid - 2 * Margin
  -- **A row that is not given back stays painted** (0.200.2, and it was seen on the glass: the whole list under the card): the
  -- rows live on the page and not inside a `ui.list` any more, so nothing of the system gives them back —`keep` puts them with
  -- the other controls of the page, and `build_rows` releases the ones it made before making the next ones (docs/30, docs/90).
  local entry = keep(ui.list_entry(row_w, kRow))
  if entry == nil then return nil end
  entry.background = (row.state == 'newer here') and kNewer or PAPER
  entry.on_click = function()
    chosen = row.id
    asked = 'detail'
    save_state()
  end
  shown.entry = entry

  local turned = (at % 2 == 0)
  local line_body = ui.line_height(kBody)
  local line_small = ui.line_height(kSmall)
  -- **The words are stuck to the icon and not to the edge of the row** (0.200.0, the owner: *«the title of the odd app
  -- should be stuck to the icon on the right side, as they already are on the left»*): the box of the words is the same
  -- in both rows —from the icon's side to the row's other edge— and what turns is where it starts and which edge the words
  -- touch. A title that is flush left on a row whose icon is on the right is a title that belongs to no drawing.
  local floor_y = 8
  local words_x = turned and 8 or (8 + kIcon + 12)
  local words_w = row_w - kIcon - 28

  local picture = ui.canvas(kIcon, kIcon)
  if picture ~= nil then
    picture:place(turned and (row_w - 8 - kIcon) or 8, floor_y)
    picture.on_draw = function(self)
      shown.skin = icon_of(row.id)
      self:clear(entry.background)
      if shown.skin ~= nil then self:image(0, 0, shown.skin, kIcon, kIcon, nil, true) end
    end
    shown.picture = picture
    entry:add(picture)
  end

  -- **The title at the top of the column of the words** (0.200.4): the icon is ninety-six tall and the title is not on the
  -- middle of it any more, because what is under the title is a sentence and not air.
  local at_y = floor_y
  local title = ui.label(words_w, line_body)
  if title ~= nil then
    title.text = row.title
    title.scale = kBody
    title.color = ink_of(row)
    title.align = turned and 'right' or 'left'
    title:place(words_x, at_y)
    entry:add(title)
    shown.title = title
  end

  -- **What is left between the title and the line of the version** (0.200.4, the owner: *«There is a zone that is left empty, you can put text
  -- between the title and the sign of "newer here", a lot of card is left. You can put a piece of the beginning of the app's description or
  -- if there are screenshots in /res/shots/ some crops»*): two lines of the beginning of the description inside the half of the card that
  -- was left blank. The icon and the title are the top floor; what is read of an app is the second one (docs/30, docs/90).
  --
  -- **The screenshots are not there and are not invented** (and it has been tried: a `ui.canvas` for a crop could not even be made in a row with
  -- the icon, and no app of the repository carries `res/shots/`). The day an app carries them, the place is this one and the drawing is a
  -- `cv:image` with the crop centred (docs/30, docs/70).
  do
    local band_y = floor_y + line_body + 4
    local band_h = kIcon - line_body - 4
    local first, second = two_lines(blurb_of(row.id), words_w, kTiny)
    if first ~= '' then
      local room = band_h
      for i, one in ipairs({ first, second }) do
        if one ~= '' and room >= ui.line_height(kTiny) then
          local says = ui.label(words_w, ui.line_height(kTiny))
          if says ~= nil then
            says.text = one
            says.scale = kTiny
            says.color = ink_of(row)
            says.align = turned and 'right' or 'left'
            says:place(words_x, band_y + (i - 1) * ui.line_height(kTiny))
            entry:add(says)
            if i == 1 then shown.blurb = says end
            room = room - ui.line_height(kTiny)
          end
        end
      end
    end
  end

  -- **The version and its state are a single group and not two columns** (0.200.0): the version touches the side of the icon and
  -- the state is stuck to it, a size smaller —`0.2.4  up to date`, and on the turned row `up to date  0.5.312`—, so the eye
  -- reads them together and the row's other end stays empty. The two boxes are placed again when the text changes,
  -- because the width of a number is not always the same (docs/30).
  local line_tiny = ui.line_height(kTiny)
  local under_y = floor_y + kIcon + 4
  local version = ui.label(row_w - 16, line_small)
  local state = ui.label(row_w - 16, line_tiny)
  if version ~= nil and state ~= nil then
    version.text = (row.version ~= '' and row.version) or '-'
    version.scale = kSmall
    version.color = ink_of(row)
    state.text = row.state
    state.scale = kTiny
    state.color = ink_of(row)
    entry:add(version)
    entry:add(state)
    shown.version = version
    shown.state = state
    -- **Every label is as wide as its text** (0.200.2, the owner: *«Clearly it is the text that has a white background and covers, why is it
    -- so long?»*): a label of this system paints its own paper, so a box of the whole row drawn after the version **erased it**
    -- on the turned rows —the ones whose words hug the icon on the right—, and the version number of every row on the right was not
    -- there. The box is measured again when the text changes (`cv:resize`, which a label accepts because it has no pixels of its own) and the
    -- paper of one never reaches the other (docs/30, docs/92).
    shown.place_under = function()
      local words = version.text or ''
      local says = state.text or ''
      local vw = math.floor(ui.text_width(words, kSmall)) + 6
      local sw = math.floor(ui.text_width(says, kTiny)) + 6
      pcall(function() version:resize(vw, line_small) end)
      pcall(function() state:resize(sw, line_tiny) end)
      local low = under_y + (line_small - line_tiny)     -- the two lines share the foot
      if turned then
        version:place(row_w - 8 - vw, under_y)
        state:place(row_w - 8 - vw - 8 - sw, low)
      else
        version:place(8, under_y)
        state:place(8 + vw + 8, low)
      end
    end
    shown.place_under()
  end
  return entry
end

-- **The foot says the window and the total** (0.200.2): `1-4 / 43 app(s)` is all a list that walks has to say —where the
-- person is and how many there are— and `Slide for more!` comes out only when one is left below. The dots of the pager are not there
-- because there are no pages (docs/30, docs/90).
local function say_the_count()
  local first = named.first or 1
  local last = named.last or 0
  local total = named.total or 0
  if total <= 0 then first = 0 end
  if named.counter ~= nil then
    named.counter.text = string.format('%d-%d / %d app(s)', first, last, total)
  end
  if named.more ~= nil then named.more.text = (last < total) and 'Slide for more!' or '' end
end

-- The rows that fit, from the row `first_`. It is called again when the filter changes or when the finger walks.
--[[
**THE LIST WALKS UP AND DOWN AND HAS NO PAGES** (0.200.2, the owner: *«Change the swipe of the sides for the one of up/down inside
the control of the list of applications of the repository. Without the pager it is the most natural»*): the list of the system turns a
page for a sideways finger and draws the strip of dots at its foot, and what a shop of forty-three apps wants is to walk the
rows; so the app keeps the first visible row (`first_`), builds only the ones that fit —no row can be seen
clipped because none is made outside the box— and the finger that goes up or down moves it the rows it has walked, read from the gesture of
`touch.gesture()` because a gesture never reaches the tree of the controls (docs/30, docs/90).
]]

local function build_rows()
  for _, shown in ipairs(rows_shown) do
    if shown.entry ~= nil then let_go(shown.entry) end
  end
  rows_shown = {}

  local rows = visible()
  local top, pager_y, per = list_geometry()
  local most = math.max(1, #rows - per + 1)
  if first_ > most then first_ = most end
  if first_ < 1 then first_ = 1 end

  -- **The rows that fit and no more**, children of the page and not of a `ui.list` (0.200.2, the owner: *«Change the swipe of the
  -- sides for the one of up/down inside the control of the list of applications of the repository. Without the pager it is the most
  -- natural»*): the list of the system turns a page for a sideways finger and draws the strip of dots, and what a shop of
  -- forty-three apps wants is to walk the rows up and down, so the app keeps the first visible row (`first_`) and builds
  -- only the ones that fit —no row is ever clipped, because none of them is built outside the box— (docs/30, docs/90).
  for i = 0, per - 1 do
    local at = first_ + i
    local row = rows[at]
    if row == nil then break end
    local shown = { id = row.id }
    local entry = a_row(row, shown, at - 1)
    if entry ~= nil then
      entry:place(Margin, top + i * kRow)
      rows_shown[#rows_shown + 1] = shown
    end
  end

  since_build = 0
  named.first = first_
  named.last = math.min(#rows, first_ + per - 1)
  named.total = #rows
  say_the_count()
end

local function build_list()
  -- **The title of the page is the short name** (0.200.0): `Moonlight Installer` at the title size makes five hundred and thirteen
  -- pixels and does not fit next to the button, and a title that ends with dots is not a title. The whole name is in the
  -- manifest and in the bar of the system.
  local title = a_label('Moonlight', wid - 2 * Margin - kAskW - Gap, kTitle)
  if title ~= nil then title:place(Margin, Margin) end
  -- **«package manager», a bit smaller and right under it** (1.0.12): the same ink and the size doing the hierarchy, which is the
  -- rule of this page —and of the two other pages of this house— and not a second grey (docs/30, docs/45).
  local subtitle = a_label(kSubtitle, wid - 2 * Margin - kAskW - Gap, kSmall)
  if subtitle ~= nil then subtitle:place(Margin, Margin + ui.line_height(kTitle)) end

  -- **A circular arrow and not a word inside a frame** (0.200.0, the owner: *«The refresh button is too retro, a circular
  -- arrow and disabled for now»*): the mark of the system called `reboot` is that arrow —a circle that starts again—, so
  -- the key is the drawing and nothing else (`framed` out), and while the shop does not have to ask the repository it is drawn
  -- in a mid grey and has no click at all: a door that does nothing is worse than a door that is not there, and a dimmed mark
  -- says both things at once (docs/30, docs/90).
  local may = may_refresh() and not busy
  local refresh = keep(ui.button(kAskW, kAskH))
  if refresh ~= nil then
    refresh.icon = 'reboot'
    refresh.framed = false
    refresh.color = may and INK or kDim
    refresh.focusable = may
    if may then
      refresh.on_click = function()
        focus_ = 'refresh'
        asked = 'refresh'
        save_state()
      end
    end
    refresh:place(wid - Margin - kAskW, Margin)
    named.refresh = refresh
    named.may = may
  end

  -- **The search box with its magnifier** (0.200.0): the magnifier is a canvas of its own to the left and the box takes
  -- the rest, because a text box of this system has no room for a drawing inside it (docs/30).
  local box_y = Margin + ui.line_height(kTitle) + ui.line_height(kSmall) + Gap
  local lens_w = ui.line_height(kBody)
  local lens = a_magnifier(lens_w, ui.line_height(kBody) + 8)
  if lens ~= nil then
    lens:place(Margin, box_y)
    named.lens = lens
  end
  local box = keep(ui.textbox(wid - 2 * Margin - lens_w - Gap, ui.line_height(kBody) + 8))
  if box ~= nil then
    box.text = query
    box.cursor = #query
    box.scale = kBody
    box.on_change = function(self, text)
      query = tostring(text or '')
      first_ = 1
      focus_ = 'search'
      asked = 'filter'
      save_state()
    end
    box.on_focus = function(self, on)
      if on then
        focus_ = 'search'
        save_state()
      end
    end
    box:place(Margin + lens_w + Gap, box_y)
    named.search = box
  end

  build_rows()

  local _, pager_y = list_geometry()
  local counter = a_label('', wid - 2 * Margin - 200, kSmall)
  if counter ~= nil then
    counter:place(Margin, pager_y + 8)
    named.counter = counter
  end
  -- **«Slide for more!» and no more**: the two keys are gone (the owner: *«Buttons "next" and "back" are the fucking worst»*) because the
  -- list of the system turns the page with the finger and with the arrows of the dial, and the invitation is a word and not a button
  -- that does nothing when there are no more pages (docs/30, docs/90).
  local more = a_label('', 200, kTiny)
  if more ~= nil then
    more.align = 'right'
    more:place(wid - Margin - 200, pager_y + 13)
    named.more = more
  end
  say_the_count()

  local line_y = hei - Margin - ui.line_height(kSmall)
  if progress_ ~= nil then
    -- **The bar goes down to the foot and the line goes up** (0.200.2): the bar is the last thing on the glass, ten pixels tall, and what the
    -- app is saying moves up the fourteen it takes.
    line_y = line_y - 16
    local bar = keep(ui.progress(wid - 2 * Margin, 10))
    if bar ~= nil then
      bar:place(Margin, hei - Margin - 10)
      bar.value = math.max(-1, math.min(100, math.floor(progress_)))
      named.progress = bar
    end
  end
  local line = a_label('', wid - 2 * Margin, kSmall)
  if line ~= nil then
    line:place(Margin, line_y)
    named.status_line = line
    -- **When there is nothing to say, the line says when the repository was asked**: a dimmed arrow with no word at its
    -- side is an arrow that looks broken (docs/30).
    line.text = (status_ ~= '') and status_ or asked_age()
  end
end

-- A row that is already on the page, brought up to date with what is known now: the name, the version and the state, the grey background of an
-- app more advanced here than in the repository, and the icon if a new one has arrived (docs/30).
local function update_one(shown, row)
  if shown.title ~= nil then shown.title.text = row.title end
  if shown.version ~= nil then shown.version.text = (row.version ~= '' and row.version) or '-' end
  if shown.state ~= nil then shown.state.text = row.state end
  if shown.place_under ~= nil then shown.place_under() end
  local ink = (row.state == 'newer here') and kNewer or PAPER
  if shown.entry ~= nil and shown.entry.background ~= ink then
    shown.entry.background = ink
    if shown.picture ~= nil then shown.picture:invalidate() end
  end
  -- The drawing asks every time which path there is: if the one of the icon has changed, it is decoded again, and if not, not.
  if shown.picture ~= nil and icon_of(row.id) ~= shown.skin then shown.picture:invalidate() end
end

-- **What changes when the filter changes**: the rows and the line of the counter, and the text box stays where it is with the
-- cursor and the keyboard (0.200.0, docs/30).
local function refilter()
  build_rows()
  ui.present('gl16')
end

-- **What changes when an app arrives from the repository**: the name, the version and the background of the rows already there, **touching the
-- labels** and without remaking a row —a row is an icon, and forty-one icons decoded forty-one times is
-- what this page does not do (docs/30, docs/75). If what has arrived did not fit (the filter or the page are other ones),
-- the rows are made again, but not at every arrival: every four, and always the last one.
local function update_rows()
  if page ~= 'list' then return end
  local rows = visible()
  -- **The window and not the whole list**: `rows_shown` are the rows that are on the glass, that is the ones that start at `first_`;
  -- comparing them with the first ones of the list was comparing two different things (0.200.2).
  local same = (#rows - first_ + 1 == #rows_shown)
  if same then
    for i = 1, #rows_shown do
      if rows[first_ + i - 1].id ~= rows_shown[i].id then same = false break end
    end
  end
  if not same then
    if since_build < 4 and #queue > 0 then
      -- The ones that are there are updated and the missing ones come in when it is time: the list does not beat every second.
      for _, shown in ipairs(rows_shown) do
        local row = nil
        for _, one in ipairs(rows) do if one.id == shown.id then row = one break end end
        if row ~= nil then update_one(shown, row) end
      end
      ui.present('gl16')
      return
    end
    refilter()
    return
  end

  for i, shown in ipairs(rows_shown) do
    for _, row in ipairs(rows) do
      if row.id == shown.id then update_one(shown, row) break end
    end
  end
  named.first = first_
  named.last = first_ + #rows_shown - 1
  named.total = #rows
  say_the_count()
  ui.present('gl16')
end

-- ---------------------------------------------------------------- the page: the card

local function wrapped(says, width, scale)
  local lines = {}
  for piece in (says .. '\n'):gmatch('([^\n]*)\n') do
    local line = ''
    for word in piece:gmatch('%S+') do
      local next_one = (line == '') and word or (line .. ' ' .. word)
      if line ~= '' and ui.text_width(next_one, scale) > width then
        lines[#lines + 1] = line
        line = word
      else
        line = next_one
      end
    end
    lines[#lines + 1] = line
  end
  return lines
end

-- **The size in words of a person** (0.200.3): the same three steps the file browser uses —bytes, kilobytes, megabytes—, or
-- the empty text when nobody knows, because a `0 B` next to an app that is here is a lie (docs/30, docs/45).
local function size_text(n)
  local bytes = tonumber(n) or 0
  if bytes <= 0 then return '' end
  if bytes < 1000 then return bytes .. ' B' end
  if bytes < 1000000 then return math.floor(bytes / 1024) .. ' KB' end
  return string.format('%.1f MB', bytes / 1048576)
end

-- **The date of publication, in day and not in clock**: a card says when the app was written and not the second it was, and
-- the `time.date` of the system is the one that says it (the field of the minute is `min`, docs/30).
local function date_text(sec)
  local when = tonumber(sec) or 0
  if when <= 0 then return '' end
  local d = time.date(when)
  if d == nil or d.day == nil or d.month == nil or d.year == nil then return '' end
  return string.format('%02d/%02d/%04d', d.day, d.month, d.year)
end

local function build_detail()
  local id = chosen
  local here = have[id]
  -- **The index carries four fields and the card wants seven** (0.200.0): the page showed `by ?` and `boards: any board` because
  -- the entry of the list has no author and no boards —the index is a line of four fields and nothing more—, and the whole
  -- manifest is in the cache since the Refresh. What the list knows rules (it is what the compared version has said) and the cache puts
  -- the rest there (docs/70).
  local cached = store.cached_manifest(id) or {}
  local there = repo[id] or {}
  local data = {
    title = there.title or store.plain(cached.title or id),
    version = there.version or cached.version,
    author = store.plain(cached.author or ''),
    boards = cached.boards,
    says = store.plain(cached.description or ''),
  }

  local back = keep(ui.button(64, 48))
  if back ~= nil then
    back.icon = 'back'
    back.on_click = function()
      focus_ = 'back'
      asking = false
      asked = 'back'
      save_state()
    end
    back:place(Margin, Margin)
  end

  -- **And the door of the gallery, at the other side** (0.200.5, the owner: *«Add another arrow-button like the one of "back" that you have in the
  -- details view to go back, but to the right to open the gallery of screenshots»*): the same key of the system with the
  -- chevron turned round (the fifteenth mark, `forward`), at the top right where a page of this system puts the way on; a finger
  -- that goes right on the card is the same door (docs/30, docs/45).
  local on = keep(ui.button(64, 48))
  if on ~= nil then
    on.icon = 'forward'
    on.on_click = function()
      focus_ = 'forward'
      shot_ = 1
      asked = 'gallery'
      save_state()
    end
    on:place(wid - Margin - 64, Margin)
    named.forward = on
  end

  local y = Margin + 48 + Gap
  local skin = icon_of(id)
  local picture = nil
  if skin ~= nil then
    picture = keep(ui.canvas(kIconBig, kIconBig))
    if picture ~= nil then
      picture:place(Margin, y)
      picture.on_draw = function(self)
        self:clear(PAPER)
        self:image(0, 0, skin, kIconBig, kIconBig, nil, true)
      end
    end
  end

  local text_x = (picture ~= nil) and (Margin + kIconBig + Gap) or Margin
  local text_w = wid - text_x - Margin
  local title = a_label(tostring(data.title or id), text_w, kTitle)
  if title ~= nil then title:place(text_x, y) end
  local who = a_label(string.format('%s  -  by %s', id, tostring(data.author or '?')), text_w, kSmall)
  if who ~= nil then who:place(text_x, y + ui.line_height(kTitle) + 2) end
  y = y + math.max(kIconBig, ui.line_height(kTitle) + ui.line_height(kSmall) + 8) + Gap

  local mine = (here ~= nil) and (here.version or '') or ''
  local theirs = (data.version ~= nil) and tostring(data.version) or ''
  local boards = '-'
  if type(data.boards) == 'table' and #data.boards > 0 then boards = table.concat(data.boards, ', ') end
  local needs = '-'
  if type(data.needs) == 'table' and #data.needs > 0 then needs = table.concat(data.needs, ', ') end
  -- **Whether this board can run it, asked to the system** (1.0.5): the manifest of the repository is a file of the cache and
  -- nothing of it is on the disks, so the question is `apps.judge` —the same reader and the same three checks that
  -- the kernel does for an app on the disk— and not a second opinion of this page. What the shop does not show is an install key
  -- for an app that the door will refuse afterwards (docs/30, docs/40, docs/41).
  local runs, why = true, nil
  do
    local path = store.manifest_path(id)
    local text = (fs.stat(path) ~= nil) and fs.read(path) or nil
    if type(text) == 'string' and text ~= '' and apps ~= nil and apps.judge ~= nil then
      runs, why = apps.judge(text, id)
    end
  end
  -- **How much it takes and when it is from** (0.200.3, the owner: *«the whole program's size is missing (Mb/Kb/b) and the date of publication (ctime
  -- of the manifest.json file)»*): the folder of the app walked and the date of its manifest, and what cannot be known is a dash
  -- and not a zero —an app that is not here has neither size nor date, and a board with no clock has no date (docs/30, docs/70).
  local mine_now = (here ~= nil) and store.footprint(id) or nil
  local mine_size = (mine_now ~= nil) and size_text(mine_now.bytes) or ''
  local mine_when = (mine_now ~= nil) and date_text(mine_now.mtime) or ''
  local facts = {
    { 'here', (mine ~= '') and mine or 'not installed' },
    { 'in the repository', (theirs ~= '') and theirs or '-' },
    { 'boards', boards },
    { 'needs', needs },
    { 'size', (mine_size ~= '') and mine_size or '-' },
    { 'published', (mine_when ~= '') and mine_when or '-' },
  }
  if not runs then facts[#facts + 1] = { 'not here', tostring(why or 'this board cannot run it') } end
  for _, one in ipairs(facts) do
    local line = a_label(string.format('%s: %s', one[1], one[2]), wid - 2 * Margin, kSmall)
    if line ~= nil then
      line:place(Margin, y)
      y = y + ui.line_height(kSmall) + 2
    end
  end

  -- **The whole description inside a read-only box** (0.200.1, the owner: *«The details view, the
  -- description will have to go inside a read-only text box»*): `ui.textbox_multiline` with `readonly` and `wrap` —the text is not
  -- cut at the edge of the glass, it splits by itself— and with no edges, because what has to be seen is the prose and not a frame inside
  -- a card that already has one. The box **takes the place the data and the button leave** (`floor`), so the card
  -- of a description of two lines and the one of twenty make the same drawing, and **the finger moves it** when it does not fit: the gesture is
  -- made by the system and it is enough to register it for the box to take it (docs/30, docs/90).
  -- **The key of the card is tall and not a strip** (0.200.1, the owner: *«Make the button taller, this way the edge of the icon will not be seen
  -- over the button»* and then *«a bit taller and the edge of the icon will not be seen on the button»*): the mark of a key is a square of
  -- the **face's height** and the drawing keeps a fifth of it as air on every side, so a face of sixty-four
  -- leaves the drawing touching the edge of the button and what is seen is the frame of the icon and not the icon. With seventy-eight the face has
  -- ten pixels of air at the top and at the bottom and the drawing is read on its own (docs/30, docs/45).
  local action_h = ui.line_height(kBody) + 38
  -- **While a job is on its way, the bar keeps its place over the key** (0.200.2): the bar takes fourteen pixels off
  -- the description —which has its own way of scrolling— and the key below it is the one that cannot be pressed.
  local bar_h = (progress_ ~= nil) and 14 or 0
  local floor = hei - Margin - ui.line_height(kSmall) - Gap - action_h
  -- What comes from the repository lives in `says` and what is read from the manifest of the cache carries the name of the field of the manifest.
  local says = tostring(data.says or data.description or '')
  if says ~= '' and floor - bar_h - y > ui.line_height(kSmall) then
    y = y + Gap
    local box = keep(ui.textbox_multiline(wid - 2 * Margin, floor - bar_h - y))
    if box ~= nil then
      box:place(Margin, y)
      box.text = says
      box.readonly = true
      box.framed = false
      box.wrap = true
      box.top = 0
      box.scale = kSmall
      box.color = INK
      box.background = PAPER
      box.on_swipe = function(self, rows) end
      named.says = box
      y = floor
    end
  end

  -- **A single button and the one that applies** (0.200.0): `Install` if it is not there, `Upgrade` if the repository's is newer, `Uninstall` if
  -- it is there. And the shop does not uninstall itself (docs/30, docs/40).
  --
  -- **`Upgrade` means going up and not down** (0.200.0, and it was seen on the glass): the first run of the card of an app that is
  -- *newer here* offered `Upgrade` to the older version of the repository —`newer here` is not a reason to install an older
  -- one—, and what there is to do when the one here is newer is to take it out (or nothing).
  local state = state_of(id)
  local newer_over_there = state:find('^upgrade to ') ~= nil
  local what = nil
  if here == nil then
    what = 'Install'
  elseif id == 'moonlight' then
    what = nil
  elseif newer_over_there then
    what = 'Upgrade'
  else
    what = 'Uninstall'
  end
  -- **An app that does not run here is not offered to install** (1.0.5): the key is drawn in the dim ink and without the click, which is
  -- the pair this system uses for a control that has nothing to do —the same one the arrow of `Refresh` wears—, and the reason is already in
  -- the card (docs/30, docs/40).
  if not runs and what == 'Install' then what = nil end
  if what ~= nil then
    local action = a_button(what, wid - 2 * Margin, action_h, kBody, function()
      focus_ = 'action'
      if what == 'Uninstall' then
        -- **The key of taking out does not take anything out** (0.200.0): it opens the card of the question and what is under it is not touched until
        -- the finger or the dial choose the door.
        asking = true
        asked = 'detail'
        save_state()
        return
      end
      wanted = id
      asked = 'install'
      save_state()
    end, what ~= 'Uninstall')
    if action ~= nil then
      -- **Every key carries its mark and its tone** (0.200.1, the owner: *«On the Uninstall button put the colour of the button in a darker
      -- tone, not the same colour as the others. The install button lighter and with a thumbs-up icon»* and *«The
      -- Update button, with an update icon (I do not know, arrows up?)»*): the three meanings of the one key are three
      -- marks of the system —the bin, the thumb and the two chevrons— and three greys of the sixteen of this glass, from the
      -- paper of `Install` to the tone of `Uninstall`, which is the one that takes something away and is not the one a finger
      -- should find first. The kernel keeps a square of the face's height at the side for the mark and centres the word in what
      -- is left, so the mark and the word are one key and the ink of both turns with the key (docs/30, docs/45).
      if what == 'Uninstall' then
        action.icon = 'trash'
        action.background = kToneOut
      elseif what == 'Install' then
        action.icon = 'thumb'
        action.background = kToneIn
      else
        action.icon = 'upgrade'
        action.background = kToneUp
      end
      action.icon_side = 'left'
      -- **The key is not pressed while the job lasts** (0.200.2): a control of this system has no `disabled`, so it is the ink and
      -- the click that go —`kDim` and no `on_click`—, which is the same pair the arrow of `Refresh` wears when it has nothing to
      -- ask (docs/30, docs/90).
      if busy then
        action.color = kDim
        action.on_click = nil
        action.focusable = false
      end
      action:place(Margin, floor)
      named.action = action
    end
  end

  if progress_ ~= nil then
    local bar = keep(ui.progress(wid - 2 * Margin, 10))
    if bar ~= nil then
      bar:place(Margin, floor - 12)
      bar.value = math.max(-1, math.min(100, math.floor(progress_)))
      named.progress = bar
    end
  end

  local line = a_label((status_ ~= '') and status_ or state, wid - 2 * Margin, kSmall)
  if line ~= nil then
    line:place(Margin, hei - Margin - ui.line_height(kSmall))
    named.status_line = line
  end

  -- **«Are you sure?» with wide doors** (0.200.0, the owner: *«I hope this button has a modal "Are you sure?" with the
  -- buttons wide enough»*): a card of the system and not a drawing of the app —the frame of three that says that it is on top, the message
  -- that fits in lines and is not cut, and two doors that share the width of the card (214 px each)—. What it says
  -- is what the app really loses: `uninstall` takes the files of the app out and leaves what the person wrote (docs/30, docs/41).
  if asking then
    -- **The card does not leave the glass of a small board**: `kAskCardH` is the height the question wants, and a glass shorter than
    -- that keeps the card inside the page and lets the message say fewer lines (docs/30).
    local ask_h = math.min(kAskCardH, hei - 2 * Margin)
    local card = keep(ui.dialog(wid - 2 * Margin, ask_h))
    if card ~= nil then
      card:place(Margin, math.max(Margin, (hei - ask_h) // 2))
      card.scale = kBody
      card.title = 'Are you sure?'
      card.text = string.format('%s leaves this board: its folder and its cache go, and the alarms it left in the '
                                .. 'queue. What you wrote in it stays.', tostring(data.title or id))
      card.note = 'it can be installed again'
      card.accept = 'Uninstall'
      card.cancel = 'Keep it'
      -- **The cancel is the default door**, and it is said not by one sign but by two: the frame of three of the door (0.185.3) and
      -- the ring of the dial, which starts there. Taking an app out is not the easy path and the card must not choose it (docs/90).
      card.emphasis = 1
      card.choice = 1
      card.on_accept = function(self)
        asking = false
        wanted = id
        asked = 'remove'
        save_state()
      end
      card.on_cancel = function(self)
        asking = false
        asked = 'detail'
        save_state()
      end
      named.asking = card
    end
  end
end

-- ---------------------------------------------------------------- the page: the gallery

-- **The screenshots of an app: the ones of the board and, if there are none, the repository's** (0.200.5): `res/shots/` travels neither in the image
-- nor with an install, so the gallery asks the repository for the list and downloads the picture that is looked at into the corner of this
-- app. It is asked once per app and start, and the picture once and no more (`store.fetch_shot` looks whether it is already there) (docs/70).
-- **The list is asked to the repository from the loop and not from here** (1.0.12): `store.repo_shots` waits for the network —two
-- folders, two trips—, and asking for it while the page is being built was a gallery that stayed still with the glass
-- showing what was there before and no sign of life. What is looked at first is the folder of the board, which is a `fs.list` and
-- costs nothing; if there is none, the list returns **`nil`** and the loop asks for it with the card of «Loading...» on top (docs/30).
local gallery = {}          -- id -> the screenshots, once it is known which ones they are
local shots_failed = {}     -- id -> why the repository did not answer, when it did not answer
-- **A picture that has not arrived is not asked for again on its own** (1.0.12): the loop asked for it again on every paint —a failure put
-- the shop in a loop of downloads that never ended and that a person read as a page frozen on "fetching it"—, so the
-- picture that has failed stays said and the page says that it has not come (docs/30).
local shot_failed = {}      -- url -> true, when the download of that picture has not arrived
local function shots_of(id)
  local list = gallery[id]
  if list ~= nil then return list end
  local here = store.shots(id)
  if #here > 0 then
    list = {}
    for at, path in ipairs(here) do
      list[#list + 1] = { at = at, name = path:match('([^/]+)$'), path = path }
    end
    gallery[id] = list
    return list
  end
  return nil
end

-- **A screenshot on the glass, as big as it fits and without stretching it** (0.200.5): `ui.image` draws inside the page and spends no
-- canvas buffer —a screenshot is five hundred by nine hundred and a canvas of this size is not there—, and what is left over of the
-- box is air at both sides (docs/30, docs/75).
local function build_gallery()
  local id = chosen
  local cached = store.cached_manifest(id) or {}
  local there = repo[id] or {}
  local name = there.title or store.plain(cached.title or id)

  local back = keep(ui.button(64, 48))
  if back ~= nil then
    back.icon = 'back'
    back.on_click = function()
      focus_ = 'back'
      asked = 'detail'
      save_state()
    end
    back:place(Margin, Margin)
    named.back = back
  end
  local title = a_label(name .. '  -  pictures', wid - 2 * Margin - 64 - Gap, kSmall)
  if title ~= nil then
    title:place(Margin + 64 + Gap, Margin + (48 - ui.line_height(kSmall)) // 2)
    named.gallery_title = title
  end

  local list = shots_of(id)
  local top = Margin + 48 + Gap
  local foot = hei - Margin - ui.line_height(kSmall) - Gap
  if list == nil then
    -- **The list is not known yet and the loop asks for it** (1.0.12): the page under the card is the back key and the title of the
    -- app and nothing else, and the card of «Loading...» is put there by `paint()` when it sees that it is not known (docs/30).
    asked = 'fetch_shots'
    return
  end
  if shot_ > #list then shot_ = #list end
  if shot_ < 1 then shot_ = 1 end
  local shot = list[shot_]
  if shot ~= nil and shot.path == nil and shot.url ~= nil and not busy and not shot_failed[shot.url] then
    -- **A picture of the repository is downloaded in the loop and not here**: a download is a wait and a hook cannot wait (docs/30).
    wanted_shot = shot
    asked = 'fetch_shot'
  end
  if shot == nil then
    -- **An empty gallery says so, and with the words of the owner** (1.0.12, the owner: *«If there are no screenshots you say "No
    -- images availiable"»*): «No images available» and, if the repository did not answer, the reason under it in a smaller letter —
    -- because an empty gallery and a broken gallery are not the same (docs/30).
    -- **Centred, because it is an empty page and not a card**: the words sit in the middle of the room the picture would have
    -- taken, and the reason, when there is one, goes under it in a smaller letter and split in two lines (docs/30).
    local at = (top + foot - ui.line_height(kBody)) // 2
    local says = a_label('No images available', wid - 2 * Margin, kBody)
    if says ~= nil then
      says.align = 'center'
      says:place(Margin, at)
    end
    local why = shots_failed[id]
    if why ~= nil then
      at = at + ui.line_height(kBody) + Gap
      local lines = wrapped('the repository did not answer: ' .. why_words(why), wid - 2 * Margin, kSmall)
      for i = 1, math.min(2, #lines) do
        local line = a_label(lines[i], wid - 2 * Margin, kSmall)
        if line ~= nil then
          line.align = 'center'
          line:place(Margin, at)
        end
        at = at + ui.line_height(kSmall) + 2
      end
    end
  else
    local box_w, box_h = wid - 2 * Margin, foot - top
    local info = (shot.path ~= nil) and ui.image_info(shot.path) or nil
    local w, h = box_w, box_h
    if info ~= nil and info.width > 0 and info.height > 0 then
      local scale = math.min(box_w / info.width, box_h / info.height)
      w = math.max(1, math.floor(info.width * scale))
      h = math.max(1, math.floor(info.height * scale))
    end
    if shot.path == nil then
      local said = shot_failed[shot.url] and 'the picture did not come' or 'fetching it from the repository...'
      local wait = a_label(said, wid - 2 * Margin, kSmall)
      if wait ~= nil then wait:place(Margin, (top + foot - ui.line_height(kSmall)) // 2) end
    else
      ui.image(Margin + (box_w - w) // 2, top + (box_h - h) // 2, shot.path, w, h, nil, false)
    end
  end

  local counter = a_label(string.format('%d / %d', (#list > 0) and shot_ or 0, #list), wid - 2 * Margin, kSmall)
  if counter ~= nil then
    counter:place(Margin, hei - Margin - ui.line_height(kSmall))
    named.counter = counter
  end
  if #list > 1 then
    local more = a_label('Slide for the next', 260, kTiny)
    if more ~= nil then
      more.align = 'right'
      more:place(wid - Margin - 260, hei - Margin - ui.line_height(kTiny) - 2)
      named.more = more
    end
  end
end

-- **The card of «Loading...»** (1.0.12, the owner: *«When the gallery loads, you should show a modal saying "Loading..." or
-- something similar»*): a card of the system over the page while the repository is being asked for the list of pictures. It is
-- paper with the three rings of a card —the same weight `ui.dialog` gives one, drawn with the primitives because this card has
-- no doors— and a `ui.panel` with `modal = true` over it, so while it is on top neither the finger nor the dial reach the
-- gallery underneath (docs/30, docs/90).
local function a_loading_card(said)
  local w = math.min(wid - 2 * Margin, 420)
  local h = ui.line_height(kBody) + 32
  local x = (wid - w) // 2
  local y = (hei - h) // 2
  ui.rect(x, y, w, h, PAPER)
  for ring = 0, 2 do
    ui.frame(x + ring, y + ring, w - 2 * ring, h - 2 * ring, INK)
  end
  local words_w = ui.text_width(said, kBody)
  ui.text(x + (w - words_w) // 2, y + (h - ui.line_height(kBody)) // 2, said, kBody, INK)
  local shield = keep(ui.panel(w, h))
  if shield ~= nil then
    shield.modal = true
    shield:place(x, y)
    named.loading = shield
  end
end

-- ---------------------------------------------------------------- the page

local function paint()
  give_back()
  ui.clear(PAPER)
  if page == 'gallery' and chosen ~= '' then
    build_gallery()
  elseif page == 'detail' and chosen ~= '' then
    build_detail()
  else
    page = 'list'
    build_list()
  end

  -- **The loading card, when the gallery does not know what there is yet** (1.0.12): the ask is the loop's and this is the only
  -- moment the page can say that something is on its way (docs/30).
  if page == 'gallery' and chosen ~= '' and gallery[chosen] == nil then
    a_loading_card('Loading...')
  end

  local target = nil
  if asking and named.asking ~= nil then
    -- **The card keeps the dial while it is on top** (0.200.0): the circle walks the two doors and the centre presses the one that is
    -- there, so the card underneath must not receive a single turn (docs/30).
    target = named.asking
  elseif focus_ == 'search' then
    target = named.search
  elseif focus_ == 'refresh' then
    target = named.refresh
  elseif focus_ == 'back' then
    target = named.back
  elseif focus_ == 'next' then
    target = named.next
  elseif focus_ == 'action' then
    target = named.action
  end
  if target ~= nil then ui.focus(target) end

  ui.present((page ~= painted_) and 'gc16' or 'gl16')
  painted_ = page
  save_state()
end

function on_resize(w, h)
  wid, hei = w, h
  paint()
end

-- ---------------------------------------------------------------- the repository, one app per turn

-- **What the repository has and this board cannot run** (1.0.6): it is not in the list, and the line under it says how many stayed out and
-- why in one number —a shop that hides twenty apps and does not say that it has done so is an empty shop with no explanation (docs/30, docs/41).
skipped = {}

local function keep_index()
  local rows = {}
  for id, one in pairs(repo) do
    rows[#rows + 1] = { id = id, version = one.version, icon = one.icon, title = one.title }
  end
  store.save_index(rows)
end

-- **An app of the repository, whole**: the manifest (the name, the version and the icon) and the icon. The index is kept every time,
-- so that an app that is closed in the middle of a Refresh does not lose what it already had (docs/70).
local function fetch_one(id)
  local data, why = store.fetch_manifest(id)
  if data == nil then return false, why end
  -- **An app that does not run on this board does not enter the shop** (1.0.6, the owner: *«Moonlight (and the repo command) have to sift the apps
  -- that are not compatible»*): the manifest is here and the question is the system's —`apps.judge` is the same reader and the same three
  -- checks that the kernel does for an app on the disk—, so the list does not show what the door will refuse afterwards. **And no
  -- index is needed for that**: the queue already downloads one manifest per turn, and the judgement is free (docs/30, docs/40, docs/41).
  local manifest_text = fs.read(store.manifest_path(id))
  if type(manifest_text) == 'string' and manifest_text ~= '' and apps ~= nil and apps.judge ~= nil then
    local runs = apps.judge(manifest_text, id)
    if not runs then
      skipped[id] = true
      return true
    end
  end
  -- **The text of the manifest is passed through `plain`** (0.200.0): it is UTF-8 and the face is Latin-1, and a description with a long
  -- dash came out on the glass as three Russian letters (docs/30, docs/45).
  repo[id] = {
    id = id,
    title = store.plain(data.title or id),
    version = tostring(data.version or ''),
    icon = tostring(data.icon or ''),
    author = store.plain(data.author or ''),
    boards = data.boards,
    says = store.plain(data.description or ''),
  }
  keep_index()
  store.fetch_icon(id, repo[id].icon)
  return true
end

local function refresh()
  the_status('asking the repository...')
  local ids, why = store.list_ids(say)
  if ids == nil then
    the_status('the repository did not answer: ' .. why_words(why))
    return false
  end
  repo = {}
  queue = {}
  for _, id in ipairs(ids) do queue[#queue + 1] = id end
  queue_total = #queue
  queue_done = 0
  progress_ = 0
  first_ = 1
  if page == 'list' then paint() end
  the_status(string.format('%d app(s) in the repository, asking one by one', #queue))
  return true
end

-- **One turn, one app** (0.200.0): the queue is emptied by the loop and not by the Refresh, because a download is a wait and
-- a wait inside a hook cannot be done (docs/30, docs/85). While the queue has work the line below says how much is missing.
local function step_queue()
  if #queue == 0 then return end
  local id = table.remove(queue, 1)
  local ok, why = fetch_one(id)
  if not ok then say(string.format('%s: %s', id, tostring(why))) end
  queue_done = queue_done + 1
  if queue_total > 0 then the_progress(queue_done * 100 / queue_total) end
  if #queue > 0 then
    the_status(string.format('%d left - %s', #queue, id), true)
  else
    -- **When it ends, the line says the age of the cache again** (0.200.0): a long sentence about forty-one apps does not fit a
    -- line of this face and it was cut with dots; `asked just now` is shorter, is true, and it is what the dimmed arrow means.
    -- **And how many have stayed out, because a shop that hides things has to say so** (1.0.6): the ones of the repository that this board
    -- cannot run are not in the list, and the number is the only thing a person can see of the sifting (docs/30, docs/41).
    local left_out = store.count(skipped)
    if left_out > 0 then
      say(string.format('%d app(s) in, %d not for this board', repo_count(), left_out))
    else
      say(string.format('all %d app(s) of the repository are in', repo_count()))
    end
    status_ = ''
  end
  if #queue == 0 and page == 'list' then
    -- the last one: the page is made again so the arrow is dimmed again for two hours
    progress_ = nil
    paint()
  elseif page == 'list' then
    update_rows()
  else
    draw_now()
  end
end

-- ---------------------------------------------------------------- what the button of the card does

local function do_install(id)
  busy = true
  the_status('installing ' .. id .. '...')
  -- The bar and the dead key have to be seen **before** the job starts: what comes after is a wait inside the same turn.
  progress_ = -1
  paint()
  local ok, why, files = store.install(id, function(what) the_status(tostring(what)) end)
  busy = false
  progress_ = nil
  installed_now()
  if ok then
    the_status(string.format('%s installed: %d file(s)', id, files or 0))
  else
    the_status(string.format('%s did not install: %s', id, tostring(why)))
  end
  paint()
end

local function do_remove(id)
  busy = true
  the_status('taking ' .. id .. ' out...')
  progress_ = -1
  paint()
  local ok, why, taken = store.uninstall(id, function(what) the_status(tostring(what)) end)
  busy = false
  progress_ = nil
  installed_now()
  if ok then
    -- **What the door has taken away, said in numbers**: files, alarms and sessions are what a person wants to know when an
    -- app does not quite disappear completely (docs/30).
    local files = (type(taken) == 'table' and taken.files) or 0
    local alarms = (type(taken) == 'table' and taken.alarms) or 0
    the_status(string.format('%s is out: %d file(s), %d alarm(s)', id, files, alarms))
  else
    the_status(string.format('%s did not come out: %s', id, tostring(why)))
  end
  paint()
end

-- ---------------------------------------------------------------- the life of the app

load_state()
installed_now()
for _, former in ipairs(store.load_index()) do
  repo[former.id] = { id = former.id, title = former.title, version = former.version, icon = former.icon }
end
if (page == 'detail' or page == 'gallery') and chosen == '' then page = 'list' end
paint()

-- **And at the start it asks by itself if what is known is old** (0.200.0): not only the first time —an empty page that waits for a
-- button is a page that does not say what to do— but when the cache is more than two hours old, which is the same term as the button. With the
-- cache warm the shop opens without touching the radio (docs/30, docs/70).
if may_refresh() or next(repo) == nil then asked = 'refresh' end

function on_pause() save_state() end
function on_save() save_state() end
function on_close() save_state() end

-- **And the arrow lights up by itself when the cache is two hours old** (0.200.0): the page is looked at every twenty seconds —a hundred turns
-- of the loop— and it is only rebuilt on the day the answer changes, which is once every two hours and not every second.
local since_check = 0

while true do
  sys.delay(200):await()
  since_check = since_check + 1

  -- **The finger up and down walks the rows** (0.200.2): a gesture never reaches the tree of the controls, so the page reads
  -- it here; the rows the finger has walked are the rows the window moves, and a gesture that is not taken here is a gesture
  -- that does nothing (docs/30, docs/90).
  local gesture = touch.gesture()
  while gesture do
    local kind = gesture.kind
    local dx, dy = gesture.dx or 0, gesture.dy or 0
    if kind == 'drag' and not asking and page == 'list' then
      if math.abs(dy) > math.abs(dx) and math.abs(dy) >= 60 then
        local steps = math.max(1, math.floor(math.abs(dy) / kRow))
        first_ = first_ + ((dy < 0) and steps or -steps)
        asked = 'scroll'
        save_state()
      end
    elseif kind == 'drag' and not asking and page == 'gallery' then
      -- **In the gallery the finger walks sideways**, which is how pictures are passed everywhere (0.200.5).
      if math.abs(dx) > math.abs(dy) and math.abs(dx) >= 60 then
        shot_ = shot_ + ((dx < 0) and 1 or -1)
        asked = 'gallery'
        save_state()
      end
    elseif kind == 'drag' and not asking and page == 'detail' then
      -- **And the finger to the right on the card is the door of the screenshots** (0.200.5).
      if math.abs(dx) > math.abs(dy) and dx <= -60 then
        shot_ = 1
        asked = 'gallery'
        save_state()
      end
    end
    gesture = touch.gesture()
  end

  if asked == 'refresh' then
    asked = nil
    refresh()
  elseif asked == 'filter' then
    asked = nil
    refilter()
  elseif asked == 'page' or asked == 'scroll' then
    asked = nil
    paint()
  elseif asked == 'detail' then
    asked = nil
    page = 'detail'
    status_ = ''
    paint()
  elseif asked == 'gallery' then
    asked = nil
    page = 'gallery'
    paint()
  elseif asked == 'fetch_shots' then
    -- **The list of screenshots, asked in the loop** (1.0.12): two folders and two network trips, so it is done here, where
    -- waiting is what fits and the card of «Loading...» is already on the glass (docs/30).
    asked = nil
    local id = chosen
    if id ~= '' then
      local list, why = store.repo_shots(id)
      for at, one in ipairs(list or {}) do one.at = at end
      gallery[id] = list or {}
      shots_failed[id] = why
    end
    paint()
  elseif asked == 'fetch_shot' then
    asked = nil
    if wanted_shot ~= nil then
      local got, why = store.fetch_shot(chosen, wanted_shot.at or 1, wanted_shot.url)
      if got ~= nil then
        wanted_shot.path = got
        the_status('')
      else
        shot_failed[wanted_shot.url] = true
        the_status('the picture did not come: ' .. tostring(why))
      end
      wanted_shot = nil
    end
    paint()
  elseif asked == 'back' then
    asked = nil
    page = 'list'
    status_ = ''
    paint()
  elseif asked == 'install' then
    asked = nil
    do_install(wanted)
  elseif asked == 'remove' then
    asked = nil
    do_remove(wanted)
  end

  if not busy then step_queue() end

  if since_check >= 100 then
    since_check = 0
    if page == 'list' and named.may ~= nil and may_refresh() ~= named.may then paint() end
  end
end
