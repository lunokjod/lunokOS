-- paint: the page where the finger draws and the drawing does not come out until the finger has lifted (0.192.47).
--
-- **What the owner asked for** (*«Make a freehand drawing app: While the finger is on the glass do not draw anything, keep all the
-- movements of the finger and take samples of the finger at the highest possible speed while the user traces the drawing … Once the finger has
-- lifted (after 2.3 seconds) the drawing is done»*). An e-ink glass is not a canvas that follows a finger: every ink put on it
-- is a pass of the panel, and a pass for every sample of a finger that moves is a glass that is half a pass behind the hand.
-- So this page does the opposite of what it seems: **while the finger is there nothing is painted**, what is done is noting its
-- path, and when the glass has gone quiet **two and a half seconds** everything that has been noted is painted in one single pass (`gc16`).
--
--   - **The samples are the chip's and that is all**. The panel of this board (GT911) gives a frame every ten milliseconds and the kernel
--     asks it at the same rhythm; this loop asks `touch.read()` every two milliseconds while the finger is there, so **not
--     one is lost** and the ones that repeat (the same frame read twice) are thrown away so that the point is the same. A
--     loop that asked much faster would not take out a single sample more: what rules is the chip and not the loop (docs/30, docs/50).
--   - **The paper is a `ui.canvas`** and not the page: the drawing has to be able to be saved (a capture of its pixels) and has to be able to
--     be filled with the bucket, and both things ask for a canvas with a buffer of its own (docs/30, docs/90).
--   - **The cheapest file this system has is an `ICS1`**: four bits per pixel, the width always even, and a header
--     of eight bytes —`ICS1`, the width and the height—. It is exactly what `cv:capture` gives, so saving a drawing is writing
--     a header and copying the block, and the file can be opened again with `cv:image` like any photo. **And it is the format of the
--     thumbnails of this system** (`.<name>.cache.ics`), so the drawing somebody saves here has its face made by the system
--     without this page doing anything (docs/46, C11, docs/70).
--   - **The extension is `.ics` and the manifest asks for it** (`"opens": "ics"`), and **there is no `Open` in the menu** (the owner: *«Do not put
--     the "Open" option, it is already done from the Files app or the open command»*): the door that opens a drawing is the system's —a row of
--     `Files`, `run paint <path>` or `app.run('paint', true, nil, path)`— and the path arrives at `app.args.path` (docs/40, docs/45).
--   - **`Export` writes a `PNG` of eight bits of grey, and the system does it** (0.192.51): `paper:export(path)` gives the canvas and the
--     path, and the kernel —which already has the pixels and the writer of the image library— writes the file. Before it was a PGM written line by
--     line from Lua, which is what hung the app (the owner: *«If exporting the image to png is too heavy for the lua app, let the
--     system do it (you pass it the canvas and it saves)»*, docs/30, docs/75).
--   - **The three doors of the name, and what each one does** (0.192.53): `Save` saves **to the name the drawing already has** and only asks when it
--     has none; `Save as` always asks —it is the door for another name, and the field starts with the current one—; and `Export` always asks and
--     suggests **the name of the drawing**, because what changes is only the extension and the PNG stays next to the `.ics` (the owner: *«When
--     pressing "Export" of an already saved file, use the same name for the exported file (the extension is different)»* and *«When exporting always
--     ask for a name, only suggest the same name that has been saved»*) (docs/30, docs/90).
--   - **The tools are the system's**: the brush and the bucket are two marks of `tools/iconart.py` (`paint-brush` and
--     `fill-drip`), like the house, the wheel and the cross of the card of the bar, and the palette is **the sixteen tones the glass has** —one
--     colour and not sixteen is a lie of this panel— (docs/45, docs/92).
--   - **The brush reaches sixty-four pixels** (0.192.56, the owner: *«The size of the brush of the Paint app has to be a bigger range,
--     the brush has to be able to be much thicker, 16px is not enough»*): the slider was a range of sixteen and the widest
--     brush it could ask for was a hair on a paper of five hundred; what a person paints with is a range that reaches a third of the
--     paper (docs/30, docs/90).
--   - **`File → New` and `Edit → Undo`** (0.192.56): a white paper that keeps nothing of the one before it —the drawing goes to its
--     file first— and **a single step back**, because the paper is a canvas and a canvas has no history: what is saved before painting is
--     a capture of the paper in a session called `undo`, and going back to it is a `blit` of that block (docs/30, docs/75).
--   - **And the drawing that is being painted is remembered** (0.192.56): its name lives in the `status` session and not in `state`, which the kernel
--     clears at every real boot —a page that went back to the draft of another drawing would be worse than a blank page—
--     (docs/30, docs/75).

local view = ui.caps()

-- A step of the face is eleven pixels of line with the bold face of the disk and seven with the table of the flash, so the
-- sizes are asked in pixels and the face answers with the steps it has (0.121.0, docs/30).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end
  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end
  return scale
end

local kBody = scale_for(34)
local kSmall = scale_for(24)
local kMargin = 12
local kBarRow = ui.line_height(kBody) + 12  -- the row of the bar of menus, which is also the room the paper does not have
local kBarHeight = ui.line_height(kBody) + 8
local kToolSide = 56                        -- the two keys of the tools, square
local kToolGap = 10
local kPaletteH = 28
local kAskPad = 18                             -- the room the ask's page gives its words from the edge of the glass
local kNoteH = 22                            -- the line of the foot, where the page says what it has just done

-- **The quiet that means «the hand has left»** (the owner: *«after 2.3 seconds»*): two and a half seconds, and it is the number of
-- this page and not of the system —a person who lifts a finger and puts it down again inside it is still drawing the same thing—.
local kIdleMs = 2500
local kPaperMode = 'gc16'  -- a drawing is a picture and not text: every pass of it is clean, not cheap
local kCheapMode = 'du'
local kStep = 2            -- the turn of the loop while a finger is on the glass: the chip reports every ten (docs/50)
local kQuiet = 40          -- and the turn when nobody is drawing, which is the one that costs nothing
local kStrokeCap = 4000    -- the points of one stroke: a digit that stays on the glass a minute must not fill the heap
-- **The thickest brush** (the owner: *«The size of the brush of the Paint app has to be a bigger range, the brush has to be able to be
-- much thicker, 16px is not enough»*): sixty-four pixels are a third of the paper, which is what a person painting with a
-- finger asks for; the stroke costs a disc every half radius and a stroke of sixty-four is still a handful of them (docs/30, docs/90).
local kThickest = 64

-- **The two tools** (0.192.47): the brush paints a stroke of the chosen thickness and the bucket floods the region of the tone the
-- finger landed on. They are the two things a drawing needs and they are two keys because the finger of this board is one.
local kBrush = 1
local kBucket = 2
local kToolNames = { 'brush', 'bucket' }

-- ---------------------------------------------------------------- the file of a drawing (docs/46, C11)

local kExtension = 'ics'
local kHeader = 'ICS1'
local kHeaderBytes = 8
local kChunk = 4096        -- the bytes of a save that are read from the block at a time

-- ---------------------------------------------------------------- the shape of the view (`state`, docs/30)

local kStateBytes = 512
-- **v2** (0.192.56): the page reads its `level` again —the block is a kilobyte of zeros after the text, and a value with zeros
-- behind it is not a number (`tonumber` says `nil`)— so the shape of v1 is thrown away and the next one is written whole.
local kLayout = 'v2'
local state_block = nil

-- **A block the system has taken back cannot be used again** (0.192.55): the session blocks are the first thing the
-- allocator gives back when the memory is short, and **saving a drawing is precisely the moment of pressure** —the capture of the pixels
-- asks for a hundred and eighty kilobytes—. So the block of the shape can die while the page lives, and `clear()` over a block that has
-- gone raises `the session memory was given back` and the app crashes (seen on the board: `paint.lua:114: the session memory was given
-- back`, with the page on the glass). `alive()` is asked —which costs nothing— and if it is not, a new block is asked for, which is what
-- the contract says (docs/30, docs/75).
local function the_state()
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

local now = { tool = kBrush, size = 3, level = 0, file = '' }

local function save_state()
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'tool', 'size', 'level' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. escape(now[key]) end
  end
  -- **And it is asked again just before writing**: between the moment the block is asked for and the moment of writing to it there is the
  -- work of the page, and the block may have disappeared in between (0.192.55, docs/30).
  if not block:alive() then
    state_block = nil
    block = the_state()
    if block == nil then return false end
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function read_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, kStateBytes)
  if text == nil or text == '' then return end
  -- **The block is longer than the text** (0.192.56): what follows the last line is the zero the block was made of, and a value with
  -- zeros behind it is not a value —`tonumber('2\0\0')` is `nil`—, so the last line was never read and the tone of the
  -- palette went back to the first one every time (the same trim the reader has, docs/30).
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  local first = true
  for line in text:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return end  -- a shape of another version is thrown away and not migrated (docs/30)
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = unescape(value) end
    end
  end
  -- **What has been read is judged before it is used** (docs/30): a tool that does not exist and a level outside the glass are a
  -- page with no brush and a palette with no tone.
  now.tool = tonumber(now.tool) or kBrush
  if now.tool ~= kBrush and now.tool ~= kBucket then now.tool = kBrush end
  now.size = math.max(1, math.min(kThickest, math.floor(tonumber(now.size) or 3)))
  now.level = math.max(0, math.min(15, math.floor(tonumber(now.level) or 0)))
  now.file = ''
end

read_state()

-- ---------------------------------------------------------------- the drawing that is being painted (`status`, docs/30, docs/75)

-- **The drawing that is being painted is a document and not the shape of the view** (the owner: *«Paint has to remember the image it is painting
-- with the status session»*): the kernel clears `state` at every real boot, so the name of the drawing cannot live there and the
-- page went back to the **draft** —which is the drawing of the last time it had no name—, and what the person saw was an old
-- drawing instead of theirs. The name lives in a session called `status`, which the kernel saves to the card before switching the board off and reads
-- again when the app starts, and it is the same kind of block as the `pixels` of this page (docs/30, docs/75).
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

-- **The name that is remembered is `now.file` and that is all**: an unnamed drawing is the draft, and the draft is already a file that the page
-- opens by itself —remembering `draft.ics` as if it were a name would make the next `Save` write over it without asking—.
local function remember_the_drawing()
  local block = the_status()
  if block == nil then return false end
  if not block:alive() then
    status_block = nil
    block = the_status()
    if block == nil then return false end
  end
  block:clear()
  block:write(0, kStatusLayout .. '\nfile=' .. escape(now.file or ''))
  return true
end

local function the_drawing_remembered()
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
      if key == 'file' then return unescape(value) end
    end
  end
  return ''
end

-- ---------------------------------------------------------------- the page

local page_w, page_h = view.width, view.height
local paper_w, paper_h = 0, 0
local paper_x, paper_y = kMargin, 0
local palette_x, palette_y = kMargin, 0
local palette_w = 0

local paper = nil       -- the canvas the strokes go into, which is what is saved
local palette = nil     -- the sixteen tones, in a canvas of their own so the hole of a menu gives it back
local brush_key = nil
local bucket_key = nil
local size_key = nil
local note_label = nil
local bar = nil

local strokes = {}      -- the ones the finger has drawn and nobody has painted yet
local drawing = false   -- a finger that started on the paper
local last_move = 0     -- the millisecond of the last sample of that finger
local picked = false    -- the palette has already taken the finger that is on it
local quitting = false
local note = ''         -- the last thing the page has to say, in the small face under the paper

-- **The page that asks for a name** (0.192.51, the owner: *«Save does not show a view to save with a name ... Use a new view, do not make a
-- modal»*): `asking` is `'save'`, `'save_as'`, `'export'` or nil, and while it is not nil the page of the drawing is under a white sheet
-- with the field of the name and the two doors. **It is not a card of the system**: it is a page of this app, like the one of the terminal of the `shell`,
-- and what is behind it is not half visible —the drawing is not touched and is not composed again (docs/30, docs/90).
local asking = nil
-- **The frame of the paper is named before it exists** (0.192.51): `close_the_ask` paints it again and it lives higher up in this file, and a
-- `local function` exists only for the functions that are defined after it (docs/30).
local paint_the_frame
local asking_owned = {}
local ask_sheet, ask_title, ask_field, ask_note, ask_cancel, ask_ok = nil, nil, nil, nil, nil, nil
local wanting = nil     -- what the menu has asked for and the loop has to open, outside the hook of the menu
local ask_wish = nil    -- what the page of the name has asked for ('ok' or 'cancel'), also outside the hook of the button
local ask_closed_at = 0 -- when the page of the name was folded, so as not to take the gesture of the button as a tap on the paper
local do_this = nil     -- the work the loop has to do (save or export), also outside the hooks
local keyboard = nil

-- ---------------------------------------------------------------- the pixels of the paper (a session block, docs/75)

local pixels = nil
local pixels_bytes = 0

local function the_pixels()
  local bytes = (paper_w // 2) * paper_h
  if bytes <= 0 then return nil end
  if pixels ~= nil and pixels:alive() then
    if pixels_bytes >= bytes then return pixels end
    -- **A bigger canvas asks for a bigger block**: the block grows and keeps what it had, which is the page as it was (docs/75).
    local bigger = sys.session('pixels', bytes)
    if bigger ~= nil then
      pixels = bigger
      pixels_bytes = bytes
      return pixels
    end
    return nil
  end
  local block = sys.session('pixels', bytes)
  if block == nil then return nil end
  pixels = block
  pixels_bytes = bytes
  return block
end

local function drop_the_pixels()
  if pixels == nil then return end
  sys.session_destroy('pixels')
  pixels = nil
  pixels_bytes = 0
end

-- ---------------------------------------------------------------- the one step back (`undo`, docs/30, docs/75)

-- **One step back and not a stack** (the owner: *«In the context menu of Paint what is missing … Edit -> Undo (to undo the last stroke)»*): the
-- paper is a canvas and a canvas has no history —what the stroke that is about to be painted covers is not written down anywhere—,
-- so what is saved **before** painting is the capture of the paper, and going back to it is a `blit` of that block. A block the
-- size of the paper, and that is all: two captures of a hundred and eighty kilobytes would be a stack this board does not have for a drawing.
local kUndoKey = 'undo'
local undo_block = nil
local undo_bytes = 0
local undo_ready = false

local function forget_the_undo()
  local had = undo_block ~= nil or undo_bytes > 0
  undo_block, undo_bytes, undo_ready = nil, 0, false
  -- **And it is thrown away from the disk and not saved** (docs/75): a block that lives is parked to the card on every pause, and a scratch the size
  -- of the paper is half a second of writing per app that comes and goes.
  if had then sys.session_destroy(kUndoKey) end
end

local function take_the_undo()
  if paper == nil then return false end
  local bytes = (paper_w // 2) * paper_h
  if bytes <= 0 then return false end
  if undo_block ~= nil and not undo_block:alive() then undo_block, undo_bytes, undo_ready = nil, 0, false end
  if undo_block == nil or undo_bytes < bytes then
    undo_block = nil
    local block = sys.session(kUndoKey, bytes)
    -- **Short memory means this page has no step back** and not that it cannot draw: the stroke is painted and the
    -- `Undo` of the menu will say there is nothing to take back (docs/30, docs/75).
    if block == nil then return false end
    undo_block, undo_bytes = block, bytes
  end
  if not undo_block:alive() then
    undo_block, undo_bytes, undo_ready = nil, 0, false
    return false
  end
  undo_ready = paper:capture(undo_block, 0) ~= nil
  return undo_ready
end

local function undo_the_paper()
  if not undo_ready or undo_block == nil then return false end
  if not undo_block:alive() then
    undo_block, undo_bytes, undo_ready = nil, 0, false
    return false
  end
  if paper:blit(undo_block, 0, 0, 0, paper_w, paper_h, kPaperMode) == nil then return false end
  undo_ready = false  -- one step: what the stroke covered is back, and the step before it was never kept
  paper:invalidate()  -- the present is the page's, once, when the note is said
  return true
end

-- ---------------------------------------------------------------- the palette, which is the sixteen tones of the glass

local function level_of_a_swatch(x)
  if palette_w <= 0 then return nil end
  local cell = palette_w / 16
  local index = math.floor((x - palette_x) / cell)
  if index < 0 then index = 0 end
  if index > 15 then index = 15 end
  return index
end

local function paint_the_palette(canvas)
  local cell = palette_w / 16
  for level = 0, 15 do
    local x = math.floor(level * cell)
    local w = math.floor((level + 1) * cell) - x
    if w < 2 then w = 2 end
    -- **The tone and that is all**: a swatch is the tone itself and a hairline of the middle gray round it, so the two ends of the palette—the ink
    -- and the paper— are still two boxes and not a hole and a hole (docs/30, docs/92).
    canvas:rect(x, 3, w - 2, kPaletteH - 6, level, kCheapMode)
    if level == now.level then
      for step = 0, 2 do
        canvas:frame(x - 1 - step, 2 - step, w - 2 + 2 * step, kPaletteH - 4 + 2 * step, 0, kCheapMode)
      end
    else
      canvas:frame(x, 3, w - 2, kPaletteH - 6, 8, kCheapMode)
    end
  end
end

-- ---------------------------------------------------------------- the strokes, which are points until the hand goes

-- **Every sample carries its millisecond** (the owner: *«Keep the time of every sample, so we can know whether the stroke was fast or slow»*):
-- the touch of this board gives a sample every ten milliseconds —and repeats it, which `add_a_point` drops— so the time of a point
-- is the only thing that tells a hand that was resting from one that was flying: a finger that walks a pixel every hundred
-- milliseconds and one that crosses six pixels every ten are the same two points on the glass and two different hands. **The time does not
-- go to the file**: an `.ics` is a picture and a picture has no samples (docs/46, docs/90), so the clock of a stroke lives
-- while the stroke is being painted.
local function start_a_stroke(x, y, t)
  if #strokes > 0 and strokes[#strokes].open then return end
  local points = { { x, y, t } }
  strokes[#strokes + 1] = { level = now.level, size = now.size, tool = now.tool, open = true, points = points }
end

local function add_a_point(x, y, t)
  local stroke = strokes[#strokes]
  if stroke == nil then return end
  local points = stroke.points
  local last = points[#points]
  if last ~= nil and math.abs(last[1] - x) < 1 and math.abs(last[2] - y) < 1 then return end
  if #points >= kStrokeCap then return end
  points[#points + 1] = { x, y, t }
end

-- **The smoothing, and how strong it is** (the owner: *«We will smooth the curves more or less depending on the distance and the speed between
-- samples»*): the samples of a slow hand land a pixel apart, on whole pixels, and the panel jitters inside one of them —so a line
-- through them is a staircase, and that staircase is the wobble of a finger that is barely moving—. Pulling every point a little
-- towards the middle of its two neighbours takes it away. A fast hand leaves samples ten or twenty pixels apart: there is nothing
-- between them to tidy, and pulling one of them would move the line where the finger did not go, so the weight falls to zero and
-- the stroke is the polyline the hand drew. **The weight is the more cautious of the two readings** —the step in pixels and the speed in
-- pixels per second— because one of the two being big means the finger was going nowhere.
local kDenseStep, kSparseStep = 3, 15    -- px between two samples: dense is a hand at rest, sparse is a hand in a hurry
local kSlowSpeed, kFastSpeed = 80, 700   -- and the same two ends in px/s (a sample every ten milliseconds, docs/50)
local kMostSmoothing = 0.85              -- the most a point may be pulled of the way to the middle of its neighbours

local function clamp01(v)
  if v < 0 then return 0 end
  if v > 1 then return 1 end
  return v
end

-- **How much a point moves, from 0 to `kMostSmoothing`**: it reads the sample before it —the step it took and the time it took to
-- happen— and that is the whole of the clock the file does not carry. A point in the middle of a slow curve moves, and the slower and
-- the closer together the samples, the more; and the first and the last never move, since they are where the finger touched and where it stopped touching.
local function the_smoothing(points, i)
  local a, b = points[i - 1], points[i]
  local dx, dy = b[1] - a[1], b[2] - a[2]
  local step = math.sqrt(dx * dx + dy * dy)
  local ms = math.max(1, (b[3] or 0) - (a[3] or 0))
  local speed = step * 1000 / ms
  local by_step = clamp01((kSparseStep - step) / (kSparseStep - kDenseStep))
  local by_speed = clamp01((kFastSpeed - speed) / (kFastSpeed - kSlowSpeed))
  return kMostSmoothing * math.min(by_step, by_speed)
end

-- **A bit of a stroke** (docs/30): the canvas has a line of one pixel and a disc of a radius, and the line of a pen of four is the
-- discs the pen leaves when it walks.
local function paint_a_bit(canvas, ax, ay, bx, by, radius, level)
  if radius < 1 then
    canvas:line(ax, ay, bx, by, level, kPaperMode)
    return
  end
  local dx, dy = bx - ax, by - ay
  local distance = math.sqrt(dx * dx + dy * dy)
  -- **The step is half a radius and not the whole radius** (0.192.56): two discs of radius r whose centres are r apart touch, but the envelope
  -- between them dips by 0,134·r —a pixel and a half with the old ceiling of sixteen, and **four with the new one of sixty-four**,
  -- which is the caterpillar a thick brush was leaving on the paper (seen on the emulator). Half a radius takes the dip to 0,03·r,
  -- which is a third of a pixel at the widest, and the price is twice the discs in a bit of a stroke (docs/30, docs/90).
  local n = math.max(1, math.ceil(distance / math.max(1, radius / 2)))
  for k = 0, n - 1 do
    local t = k / n
    canvas:disc(math.floor(ax + dx * t + 0.5), math.floor(ay + dy * t + 0.5), radius, level, kPaperMode)
  end
end

local function paint_a_stroke(stroke, canvas)
  local radius = math.floor(stroke.size / 2)
  local points = stroke.points
  local n = #points
  local first = points[1]
  if n < 2 then
    if radius < 1 then
      canvas:pixel(first[1], first[2], stroke.level, kPaperMode)
    else
      canvas:disc(first[1], first[2], radius, stroke.level, kPaperMode)
    end
    return
  end
  -- **It walks from the first point to the last with the point smoothed by hand** and no copy of the stroke is made: four thousand samples are
  -- four thousand tables, and the heap has a ceiling (docs/75). So the drawing reads the three points it needs, paints the bit
  -- and moves on to the next one.
  local px, py = first[1], first[2]
  local travel = 0
  for i = 2, n - 1 do
    local p = points[i]
    local nx, ny = p[1], p[2]
    local w = the_smoothing(points, i)
    if w > 0 then
      nx = nx + ((points[i - 1][1] + points[i + 1][1]) / 2 - nx) * w
      ny = ny + ((points[i - 1][2] + points[i + 1][2]) / 2 - ny) * w
    end
    paint_a_bit(canvas, px, py, nx, ny, radius, stroke.level)
    local dx, dy = nx - px, ny - py
    travel = travel + math.sqrt(dx * dx + dy * dy)
    px, py = nx, ny
  end
  -- the last one, so a stroke that stops does not lose its tip
  local tip = points[n]
  paint_a_bit(canvas, px, py, tip[1], tip[2], radius, stroke.level)
  if radius < 1 then
    canvas:pixel(tip[1], tip[2], stroke.level, kPaperMode)
  else
    canvas:disc(tip[1], tip[2], radius, stroke.level, kPaperMode)
  end
  local dx, dy = tip[1] - px, tip[2] - py
  travel = travel + math.sqrt(dx * dx + dy * dy)
  -- **And the step of the stroke comes out in the log** (the owner: *«so we can know whether the stroke was fast or slow»*): the two numbers a smoothing
  -- is judged by, said once per stroke —samples, how long the hand took to make them and how fast it was going— so a drawing that
  -- comes out looking wrong tells whether the hand or the weights were the ones that were off (docs/85).
  local span = math.max(0, (tip[3] or 0) - (first[3] or 0))
  if span > 0 then
    console.print(string.format('paint: %d samples in %d ms, %d px at %.0f px/s', n, span,
                                math.floor(travel + 0.5), travel * 1000 / span))
  end
end

-- **The drawing, in one single pass** (the owner: *«Once the finger has lifted … the drawing is done»*): everything the fingers left is painted
-- and the glass is presented once, which is the whole difference between this page and a canvas that follows a hand (docs/30, docs/50).
local function paint_the_strokes()
  if paper == nil or #strokes == 0 then return end
  -- **The paper as it is before these strokes** (0.192.56): it is what `Edit → Undo` gives back, and it is taken here because
  -- this is the only place where the paper changes (the strokes are painted and thrown away, docs/30).
  take_the_undo()
  for _, stroke in ipairs(strokes) do
    stroke.open = false
    if stroke.tool == kBucket then
      local p = stroke.points[1]
      paper:fill(p[1], p[2], stroke.level, kPaperMode)
    else
      paint_a_stroke(stroke, paper)
    end
  end
  strokes = {}
  paper:invalidate()
  ui.present(kPaperMode)
end

-- ---------------------------------------------------------------- saving, opening and exporting (docs/46, C11, docs/70)

local function the_folder()
  local base = fs.data()
  if base == nil then return nil end
  fs.mkdir(base)
  local folder = base .. '/drawings'
  fs.mkdir(folder)
  return folder
end

local function the_name_only(path)
  return (path or ''):match('([^/]+)$') or ''
end

local function with_another_extension(path, wanted)
  local stem = (path or ''):gsub('%.[%w]+$', '')
  return stem .. '.' .. wanted
end

local function a_free_name(folder)
  for i = 1, 999 do
    local name = string.format('%s/draw-%d.%s', folder, i, kExtension)
    if fs.stat(name) == nil then return name end
  end
  return string.format('%s/draw.%s', folder, kExtension)
end

-- **The header of an `ICS1`**: the four letters and the two numbers, the width made even because two pixels are a byte, and this is
-- the same arithmetic `img::ics_header` does on the other side of the system (docs/46, C11).
local function the_header()
  local wide = paper_w + (paper_w % 2)
  return kHeader .. string.char(wide % 256, wide // 256, paper_h % 256, paper_h // 256)
end

local function save_the_paper(path)
  if paper == nil then return nil, 'there is no paper to save' end
  local block = the_pixels()
  if block == nil then return nil, 'no room for the pixels of the drawing' end
  if paper:capture(block, 0) == nil then return nil, 'the pixels did not fit in the block' end
  local file = fs.open(path, 'w')
  if file == nil then return nil, 'the file would not open for writing' end
  file:write(the_header())
  local stride = paper_w // 2
  local total = stride * paper_h
  local at = 0
  while at < total do
    local want = math.min(kChunk, total - at)
    local chunk = block:read(at, want)
    if chunk == nil or #chunk == 0 then break end
    file:write(chunk)
    at = at + #chunk
    -- **Here the turn is not yielded** (0.192.51): this file is written from the three doors of the shell —`on_pause`, `on_save`,
    -- `on_close`—, which are not the coroutine of the page and where a `sys.delay():await()` is an error, so what there
    -- is is what there already was: forty-six pieces of four kilobytes in one turn. The one that does yield is the export, which is
    -- twenty times more work (docs/20, docs/75).
  end
  file:close()
  now.file = path
  -- **The block of the pixels is a scratch and it is given back** (0.192.47): a session block of a hundred and eighty kilobytes is parked to the
  -- card on every pause —half a second of writing for a scratch— and what it holds is the drawing that is already in the file it was
  -- just written to. Asked again when it is needed, which is a capture and not a read (docs/75).
  drop_the_pixels()
  return path, nil
end

-- **`Export` is done by the system** (0.192.51, the owner: *«If exporting the image to png is too heavy for the lua app, let the system
-- do it (you pass it the canvas and it saves)»*): before, this page read the block of the pixels, row by row, and wrote a PGM —five hundred
-- and forty rows and five hundred and forty turns of Lua, which is what hung the app—. Now it is `paper:export(path)`: the canvas is already in the
-- kernel and the PNG of eight bits of grey is made by it, with one call and without the app touching a single byte (docs/30, docs/75).
local function export_the_paper(path)
  if paper == nil then return nil, 'there is no paper to export' end
  local what, why = paper:export(path)
  if what == nil then return nil, tostring(why or 'the picture did not write') end
  return path, nil
end

-- **The name of the drawing, and whether the path is a name or a draft** (0.192.56): a draft is the drawing nobody has named yet, and
-- remembering `draft.ics` as a name would make the next `Save` write over it without asking (docs/30, docs/75).
local function open_the_drawing(path, named)
  if paper == nil then return nil, 'there is no paper' end
  paper:clear(15, kPaperMode)
  local ok, why = paper:image(0, 0, path, paper_w, paper_h, kPaperMode)
  if ok == nil then return nil, tostring(why or 'the picture did not open') end
  now.file = (named == false) and '' or path
  forget_the_undo()  -- the step back was of the paper that was here, and it is not this one
  remember_the_drawing()
  save_state()
  paper:invalidate()
  ui.present(kPaperMode)
  return path, nil
end

local say_the_note  -- the line of the foot, which is said at the end of this page's doors

-- **The drawing is not lost when the page goes** (docs/30, docs/75): it is a document and not the shape of a view, so it goes to the
-- file it came from —or to a draft, when nobody has named it yet— and the next start opens it again. **And `on_close` is not counted
-- on**: an app that ends by coming back from its own script —the `Close` of the File menu does exactly that— does not hear the
-- three doors of the shell (measured on the emulator, 0.192.47), so the path that leaves says it here before going out (docs/40).
local function keep_the_drawing()
  if paper == nil then return end
  local ground = the_folder()
  if ground == nil then return end
  local named = now.file
  local path = (named ~= '') and named or (ground .. '/draft.' .. kExtension)
  local what, why = save_the_paper(path)
  -- **A draft is not a name** (0.192.53): `save_the_paper` keeps the path it has written, and the one of a draft is not the name of the
  -- drawing —a person has never written `draft`—: if it stayed there, the next `Export` would export a `draft.png` without asking anything
  -- and the next `Save` would suggest `draft` again (docs/30, docs/75).
  now.file = named
  remember_the_drawing()
  if what == nil then say_the_note('the drawing was not kept: ' .. tostring(why or '?')) end
end

-- **The page says what it has done** (docs/30): a drawing that is saved with no word back is a page that nobody knows has saved it, and the
-- foot is a line of the small face like the one of the editor of this system. **And the foot is cleaned before saying anything** (0.192.53): `du`
-- paints the new black and does not erase the old one, so two notes in a row were read one over the other —seen on the emulator with
-- `exported vasa.png` and `saved vasa.ics` in the same place—; a clean pass of the foot costs a strip of twenty-two pixels (docs/30).
function say_the_note(text)
  note = tostring(text or '')
  if note_label ~= nil then note_label.text = note end
  console.print('paint: ' .. note)
  if note_label ~= nil then
    note_label:invalidate()
    ui.present(kPaperMode)
  end
end

-- **There is no card that asks for a path** (0.192.47, the owner: *«Do not put the "Open" option, it is already done from the Files app or the open
-- command»*): the page is a drawing and three doors —save it, export it, leave it— and the drawing that opens comes from the system. What there was
-- here was the sheet of a path with its keyboard, and without `Open` in the menu there is nothing that asks for it (docs/30, docs/40).

-- ---------------------------------------------------------------- the page that asks for a name

local function keep_ask(control)
  if control ~= nil then asking_owned[#asking_owned + 1] = control end
  return control
end

-- **The name that is written is not a path** (0.192.51): the user writes the name of the drawing and that is all, and the sheet where it is saved and the extension
-- are put by the app —a field where a `/` and `.ics` fit is a field where a person can make a drawing disappear somewhere else (docs/30).
local function a_name_from(text, extension)
  local name = tostring(text or ''):gsub('^%s+', ''):gsub('%s+$', '')
  name = name:gsub('[/\\]', '-')
  name = name:gsub('%.[%w]+$', '')
  if name == '' then return nil end
  return name .. '.' .. extension
end

local function layout_the_ask()
  local view = ui.caps()
  page_w, page_h = view.width, view.height
  local width = page_w - 2 * kMargin
  if ask_sheet ~= nil then
    ask_sheet:resize(page_w, page_h)
    ask_sheet:place(0, 0)
  end
  local inner = width - 2 * kAskPad
  local y = kAskPad
  if ask_title ~= nil then
    ask_title:resize(inner, ui.line_height(kBody) + 8)
    ask_title:place(kMargin + kAskPad, y)
    y = y + ask_title:caps().height + 18
  end
  if ask_field ~= nil then
    ask_field:resize(inner, ui.line_height(kBody) + 18)
    ask_field:place(kMargin + kAskPad, y)
    y = y + ask_field:caps().height + 10
  end
  if ask_note ~= nil then
    ask_note:resize(inner, ui.line_height(kSmall) + 6)
    ask_note:place(kMargin + kAskPad, y)
    y = y + ask_note:caps().height + 18
  end
  local half = (inner - 24) // 2
  if ask_cancel ~= nil then
    ask_cancel:resize(half, ui.line_height(kBody) + 14)
    ask_cancel:place(kMargin + kAskPad, y)
  end
  if ask_ok ~= nil then
    ask_ok:resize(half, ui.line_height(kBody) + 14)
    ask_ok:place(kMargin + kAskPad + half + 24, y)
  end
end

local function close_the_ask()
  -- **The tap that has pressed the button is not a tap of the paper** (0.192.51): the finger that says Save is still in the queue when the page
  -- under it comes back, and the loop of the drawing would see it as a point on the page —a little dot drawn under the button that has just been
  -- pressed (seen on the emulator)—. The queue is emptied here, which is the same as the loop does with the menu (docs/30, docs/90).
  while touch.gesture() do end
  -- **And the gesture of the button still has to arrive** (0.192.51): the system turns the contact into a tap about a third of a second after the
  -- finger lifted, so at this moment the queue is empty and the tap arrives later, when the paper is already underneath. The mark is what
  -- makes the loop not take it for a drawn point (seen on the emulator, docs/30, docs/90).
  ask_closed_at = sys.time_ms()
  if keyboard ~= nil then keyboard:hide() end
  for i = #asking_owned, 1, -1 do
    local one = asking_owned[i]
    if one ~= nil then pcall(function() one:release() end) end
  end
  asking_owned = {}
  ask_sheet, ask_title, ask_field, ask_note, ask_cancel, ask_ok = nil, nil, nil, nil, nil, nil
  asking = nil
  -- **The drawing comes back whole** (0.192.51): the white sheet and the ask's controls are gone, and the paper, the palette, the keys and
  -- the frame are asked for again —the sheet is painted into the page's pixels, and a control with its own buffer is the only thing
  -- that comes back by itself— (docs/30, docs/90).
  ui.clear(15)
  layout()
  paint_the_frame()
  if paper ~= nil then paper:invalidate() end
  if palette ~= nil then palette:invalidate() end
  ui.present(kPaperMode)
end

-- **The button does not do the work and does not close itself** (0.192.51): a control that releases the page it lives in from its own callback
-- is a slot the system is still painting —the shell wrote that lesson down for its own card— so the button leaves the wish and the
-- loop closes the page, writes the file and says how it went (docs/30, docs/90).
local function confirm_the_ask()
  local kind = asking
  local extension = (kind == 'export') and 'png' or kExtension
  local name = a_name_from((ask_field ~= nil) and ask_field.text or '', extension)
  if name == nil then
    if ask_note ~= nil then ask_note.text = 'a drawing needs a name' end
    ui.present(kCheapMode)
    return
  end
  local folder = the_folder()
  if folder == nil then
    if ask_note ~= nil then ask_note.text = 'there is no ground to write in' end
    ui.present(kCheapMode)
    return
  end
  -- **`Save as` is a way of saving and not another job** (0.192.53): the name written there makes an `.ics` like the one of `Save`, and
  -- what the loop has to do is exactly the same —the name is what changes, not the work—.
  do_this = { kind = (kind == 'export') and 'export' or 'save', path = folder .. '/' .. name }
  ask_wish = 'cancel'  -- the page folds; the work is the loop's
end

-- **The page is made when the menu has already come back** (0.192.51): the bar of menus is a control this page gives back to make room for the
-- question, and giving back the control that is running its own callback is a door the system asks for afterwards —the same lesson
-- the shell wrote down for its session name (docs/30, docs/90).
local function open_the_ask(kind)
  if paper == nil then return end
  asking = kind
  local view = ui.caps()
  page_w, page_h = view.width, view.height
  -- The sheet goes over the drawing and the ask's controls over the sheet: the order they are made in is the order they are painted.
  ask_sheet = keep_ask(ui.label(page_w, page_h))
  if ask_sheet ~= nil then
    ask_sheet.background = 15
    ask_sheet.color = 15
    ask_sheet.text = ''
  end
  ask_title = keep_ask(ui.label(page_w - 2 * kMargin, ui.line_height(kBody) + 8))
  if ask_title ~= nil then
    ask_title.text = (kind == 'export') and 'Export the drawing'
                         or (kind == 'save_as') and 'Save the drawing as'
                         or 'Save the drawing'
    ask_title.scale = kBody
    ask_title.align = 'left'
  end
  ask_field = keep_ask(ui.textbox(page_w - 2 * kMargin, ui.line_height(kBody) + 18))
  if ask_field ~= nil then
    -- **The field starts with the name the drawing already has** (0.192.53, the owner: *«When exporting always ask for a name, only suggest the same
    -- name that has been saved»*): `Export` because what changes is only the extension, and `Save as` because what is done is shortening or lengthening
    -- that name and not writing it again —a drawing with no name has none and what goes there is the first free one— (docs/30).
    local had = the_name_only(now.file)
    if had ~= '' then
      ask_field.text = had:gsub('%.[%w]+$', '')
    else
      local folder = the_folder()
      local free = (folder ~= nil) and the_name_only(a_free_name(folder)) or ('draw.' .. kExtension)
      ask_field.text = free:gsub('%.[%w]+$', '')
    end
    ask_field.cursor = #ask_field.text
    ask_field.scale = kBody
    ask_field.keyboard = 'alpha'
  end
  ask_note = keep_ask(ui.label(page_w - 2 * kMargin, ui.line_height(kSmall) + 6))
  if ask_note ~= nil then
    ask_note.text = (kind == 'export')
                          and 'a PNG of eight bits of grey, which any program reads'
                          or 'a drawing of four bits, the cheapest picture of this system'
    ask_note.scale = kSmall
    ask_note.align = 'left'
    ask_note.background = 15
  end
  local width = page_w - 2 * kMargin - 2 * kAskPad
  local half = (width - 24) // 2
  ask_cancel = keep_ask(ui.button(half, ui.line_height(kBody) + 14))
  if ask_cancel ~= nil then
    ask_cancel.title = 'Cancel'
    ask_cancel.scale = kBody
    ask_cancel.on_click = function() ask_wish = 'cancel' end
  end
  ask_ok = keep_ask(ui.button(half, ui.line_height(kBody) + 14))
  if ask_ok ~= nil then
    ask_ok.title = (kind == 'export') and 'Export' or (kind == 'save_as') and 'Save as' or 'Save'
    ask_ok.scale = kBody
    ask_ok.primary = true
    ask_ok.on_click = function() confirm_the_ask() end
  end
  layout_the_ask()
  if keyboard == nil then keyboard = ui.keyboard() end
  if keyboard ~= nil and ask_field ~= nil then
    keyboard.target = ask_field
    keyboard:show('alpha')
  end
  ui.focus(ask_field)
  ui.present('gc16')
end

-- ---------------------------------------------------------------- the page and the tools

local function the_paper_room()
  local tools_y = kBarRow + 6
  local palette_y_here = tools_y + kToolSide + 8
  local paper_top = palette_y_here + kPaletteH + 8
  local paper_bottom = page_h - kMargin - kNoteH
  local wide = page_w - 2 * kMargin
  if wide % 2 ~= 0 then wide = wide - 1 end
  local tall = paper_bottom - paper_top
  if tall < 120 then tall = 120 end
  return wide, tall, paper_top, palette_y_here
end

local function create_the_page()
  page_w, page_h = ui.caps().width, ui.caps().height
  paper_w, paper_h, paper_y, palette_y = the_paper_room()
  paper_x = kMargin
  palette_x = kMargin
  palette_w = page_w - 2 * kMargin
  if palette_w % 2 ~= 0 then palette_w = palette_w - 1 end

  ui.clear(15)

  paper = ui.canvas(paper_w, paper_h)
  if paper == nil then
    console.print('paint: no room for the paper of a drawing')
    return false
  end
  paper:place(paper_x, paper_y)
  paper:clear(15, kPaperMode)

  palette = ui.canvas(palette_w, kPaletteH)
  if palette ~= nil then
    palette:place(palette_x, palette_y)
    palette.on_draw = function(self) paint_the_palette(self) end
  end

  -- **The foot, which says what the page has done**: the last line of the glass, in the small face and the grey of a secondary word.
  note_label = ui.label(page_w - 2 * kMargin, kNoteH)
  if note_label ~= nil then
    note_label.text = note
    note_label.scale = kSmall
    note_label.color = 8
    note_label.valign = 'middle'
    note_label:place(kMargin, page_h - kMargin - kNoteH + 2)
  end

  local tools_y = kBarRow + 6
  brush_key = ui.button(kToolSide, kToolSide)
  if brush_key ~= nil then
    brush_key:place(kMargin, tools_y)
    brush_key.icon = kToolNames[kBrush]
    brush_key.primary = (now.tool == kBrush)
    brush_key.on_click = function(self) choose_the_tool(kBrush) end
  end
  bucket_key = ui.button(kToolSide, kToolSide)
  if bucket_key ~= nil then
    bucket_key:place(kMargin + kToolSide + kToolGap, tools_y)
    bucket_key.icon = kToolNames[kBucket]
    bucket_key.primary = (now.tool == kBucket)
    bucket_key.on_click = function(self) choose_the_tool(kBucket) end
  end

  -- **The thickness is a number that the finger moves** (0.192.34): a slider and not a row of four boxes, because what the brush wants is any
  -- number and not the one that seemed good to me (docs/30, docs/90).
  local slider_x = kMargin + 2 * kToolSide + kToolGap + 12
  size_key = ui.slider(page_w - slider_x - kMargin, 44)
  if size_key ~= nil then
    size_key:place(slider_x, tools_y + (kToolSide - 44) // 2)
    size_key.min = 1
    size_key.max = kThickest
    size_key.step = 1
    size_key.value = now.size
    size_key.suffix = ' px'
    size_key.scale = kSmall
    size_key.on_change = function(self, value)
      now.size = math.max(1, math.min(kThickest, math.floor(tonumber(value) or now.size)))
      save_state()
      -- **And the number is seen**: the control writes its field and asks the system for its own paint, and the paint happens at the
      -- next present; a page that never presents keeps the number it had on the glass and a person moves a slider that does
      -- nothing (found on the emulator, 0.192.47) (docs/30, docs/90).
      ui.present(kCheapMode)
    end
  end

  bar = ui.menu_bar(page_w, kBarRow)
  if bar ~= nil then
    bar.bar_height = kBarHeight
    bar:place(0, 0)
    -- **There is no `Open`** (0.192.47, the owner: *«Do not put the "Open" option, it is already done from the Files app or the open command»*): the door
    -- that opens a drawing is the system's —a row of `Files`, `run paint <path>` or `app.run('paint', true, nil, path)`— and the page
    -- receives the path in `app.args.path` and the drawing comes back to the glass. Two doors for the same thing would be two ways of asking where
    -- a file is, and the system's already knows what a drawing is (the manifest says `ics`) (docs/40, docs/45).
    bar.items = {
      { title = 'File', items = {
        -- **`New` and `Undo` are the two doors that were missing** (0.192.56, the owner: *«In the context menu of Paint what is missing is File->New,
        -- also Edit -> Undo (to undo the last stroke)»*). `New` throws nothing away: the drawing that is being left goes to its file
        -- first, and what comes back is a white paper without a name (docs/30, docs/90).
        { label = 'New' },
        { label = 'Save' },
        { label = 'Save as' },
        { label = 'Export' },
        '-',
        { label = 'Close' },
      } },
      { title = 'Edit', items = {
        { label = 'Undo' },
      } },
    }
    bar.on_pick = function(self, title, entry)
      if title == 2 then
        -- **The menu does not draw: it says what it wants and leaves** (0.192.51): the paper is put back and painted outside this hook, like every
        -- other job of this page (docs/30, docs/90).
        if entry == 1 then
          do_this = { kind = 'undo' }
          ui.present(kCheapMode)
        end
        return
      end
      if title ~= 1 then return end
      if entry == 1 then
        do_this = { kind = 'new' }
        ui.present(kCheapMode)
      elseif entry == 2 then
        -- **The menu does not save: it says what it wants and leaves** (0.192.51, the owner: *«Save does not show a view to save with a name»*). What is done
        -- here is to say it and leave, because the page of the drawing has to be given back to make room for it and a control is not given back inside its
        -- own hook (docs/30, docs/90). **`Save` saves with the name the drawing already has** and only asks when it has none (0.192.53).
        wanting = 'save'
        ui.present(kCheapMode)
      elseif entry == 3 then
        -- **`Save as` is for another name** (0.192.53, the owner: *«Also add "Save as" in case the user wants to save the drawing with
        -- another name»*): it always asks, and it does so with the current name in the field, which is what changes.
        wanting = 'save_as'
        ui.present(kCheapMode)
      elseif entry == 4 then
        -- **And exporting always asks** (0.192.53, the owner: *«When exporting always ask for a name, only suggest the same name that has been
        -- saved»*): what is in the field is the name of the drawing, and the extension of the PNG is put by the app.
        wanting = 'export'
        ui.present(kCheapMode)
      elseif entry == 6 then
        -- **The page that leaves saves the drawing before going out** (0.192.47): the script's own return is not a close the shell hears,
        -- so the drawing is written here —the file it came from, or the draft— and the next start puts it back (docs/30, docs/75).
        keep_the_drawing()
        save_state()
        quitting = true
      end
    end
  end
  return true
end

function choose_the_tool(which)
  now.tool = which
  save_state()
  if brush_key ~= nil then brush_key.primary = (which == kBrush) end
  if bucket_key ~= nil then bucket_key.primary = (which == kBucket) end
  ui.present(kCheapMode)
end

-- **The page, with the boxes of each thing**: the card is placed in its own pixels and the rest here, which is what a present after a
-- menu needs —the bar of menus is as tall as the page while something hangs from it— (docs/30, docs/90).
function layout()
  if paper == nil then return end
  local now_view = ui.caps()
  page_w, page_h = now_view.width, now_view.height
  local wide, tall, top, palette_top = the_paper_room()
  if wide ~= paper_w or tall ~= paper_h then
    -- **A canvas has one size and not another**: a paper that has to change its size is another paper, and the drawing that was on
    -- it is kept by asking for a new block and copying the two (docs/30, docs/90).
    local keep = the_pixels()
    local had = keep ~= nil and paper:capture(keep, 0) ~= nil
    paper:release()
    paper = ui.canvas(wide, tall)
    if paper == nil then
      console.print('paint: no room for the paper of a drawing')
      return
    end
    paper:place(paper_x, top)
    paper:clear(15, kPaperMode)
    if had then paper:blit(keep, 0, 0, 0, wide, tall, kPaperMode) end
    paper_w, paper_h, paper_y = wide, tall, top
    forget_the_undo()  -- the step back was a capture of the paper of another size
  else
    paper:place(paper_x, top)
  end
  palette_y = palette_top
  if palette ~= nil then
    palette:place(palette_x, palette_y)
    palette:invalidate()
  end
end

-- **The paper has a binding row** (docs/92): the page of a drawing and the paper of the app are both the fifteenth tone of
-- this glass, and a person who cannot see where the paper starts does not know where the brush begins. One pixel of the middle grey
-- round the paper is a control of nothing —it is ink on the page— and the hole of a menu would take it away, so it is painted again
-- every time the page is put back together (docs/30, docs/90).
paint_the_frame = function()
  if paper == nil then return end
  ui.frame(paper_x - 1, paper_y - 1, paper_w + 2, paper_h + 2, 8)
end

local function repaint_the_page()
  layout()
  paint_the_frame()
  -- **The paper is composed again and not only presented**: the card of a menu is painted into the page's pixels over the paper, and
  -- the hole it leaves is paper and the controls that were under it —a control with a buffer is composed, but only the part of it
  -- the hole's repair asks for—. A paper asked again with its own buffer is the drawing that was there, which is what a person
  -- expects to come back (found on the emulator: a pale rectangle left over the drawing after a menu folded) (docs/30, docs/90).
  if paper ~= nil then paper:invalidate() end
  if palette ~= nil then palette:invalidate() end
  ui.present(kPaperMode)
end

-- ---------------------------------------------------------------- the loop, which samples the finger and waits

local open_was = 0
local bar_tall = false

local function in_the_paper(x, y)
  return x >= paper_x and x < paper_x + paper_w and y >= paper_y and y < paper_y + paper_h
end

local function in_the_palette(x, y)
  return palette ~= nil and x >= palette_x and x < palette_x + palette_w and y >= palette_y and y < palette_y + kPaletteH
end

local function pick_a_level(x)
  local level = level_of_a_swatch(x)
  if level == nil or level == now.level then return end
  now.level = level
  save_state()
  if palette ~= nil then
    palette:invalidate()
    ui.present(kCheapMode)
  end
end

-- **What is in the folder of this app, said at the prompt**: a page that saves somewhere nobody can see is a page that hides its
-- drawings. `/data/paint/drawings` is what `Files` shows and what the system uses for the face of each file (docs/70).
local folder = the_folder()
console.print('paint: drawings go to ' .. tostring(folder or '(no ground)') .. '; a drawing is an .ics, the cheapest picture here')

if not create_the_page() then
  return
end
-- **The drawing that was opened with the app comes back to the glass** (`app.args.path`, docs/30): a row of `Files` that picks a drawing opens this
-- page with it, and the paper is that drawing before the first finger arrives. **And what was left half done comes back alone**: a page
-- that pauses or closes keeps its drawing in the file it came from —or in a draft (`/data/paint/drawings/draft.ics`), when nobody
-- has named it yet—, and the name of that file is remembered in `status` so that the next start opens **the same drawing** and not
-- the draft of the last one that had no name (0.192.56, docs/30, docs/75).
local opened = false
if app.args ~= nil and app.args.path ~= nil and app.args.path ~= '' then
  local what, why = open_the_drawing(app.args.path)
  opened = what ~= nil
  if what == nil then say_the_note(tostring(why or 'the drawing did not open')) end
end
if not opened then
  local remembered = the_drawing_remembered()
  if remembered ~= '' and fs.stat(remembered) ~= nil then
    local what, why = open_the_drawing(remembered)
    opened = what ~= nil
    if what == nil then say_the_note(tostring(why or 'the drawing did not open')) end
  end
end
if not opened and folder ~= nil then
  local draft = folder .. '/draft.' .. kExtension
  if fs.stat(draft) ~= nil then
    local what, why = open_the_drawing(draft, false)
    if what ~= nil then
      opened = true
    else
      say_the_note(tostring(why or 'the draft did not open'))
    end
  end
end
-- **The page says which drawing it has** (0.192.56): a drawing that comes back without a word is a page that nobody can tell from a fresh
-- one, and the name is remembered by `status` and not by the path of this start (docs/30, docs/75).
console.print('paint: ' .. ((now.file ~= '') and ('the drawing is ' .. now.file) or 'a drawing with no name yet'))
repaint_the_page()

while not quitting do
  local open = (bar ~= nil) and (bar.open or 0) or 0
  local just_changed = false
  if open ~= open_was then
    open_was = open
    just_changed = true
    local tall = open > 0
    if tall ~= bar_tall then
      bar_tall = tall
      if bar ~= nil then bar:resize(page_w, tall and page_h or kBarRow) end
    end
    -- **A menu that folds or opens is the page made again**: the card is painted into the page and its hole is paper plus the
    -- controls that were under it; the paper of this app and its frame are put back here, which is the same thing the editor of
    -- this system does with its own page when a menu changes (docs/30, docs/90).
    repaint_the_page()
  end

  -- **What the menu has asked for is done here** (0.192.51): opening the page of the name wants the one of the drawing given back, and that is not done inside the
  -- hook of the menu; and the work that the page of the name has asked for —saving or exporting— is also the loop's, because what the
  -- foot has to say and what has to be given back to the page are its own and not the hook of a button (docs/30, docs/90).
  if wanting ~= nil and asking == nil then
    local kind = wanting
    wanting = nil
    -- **`Save` with a name already set asks nothing** (0.192.53): the drawing that has a file is saved over it and that is all, which is what saving
    -- means; for another name there is `Save as`, and `Export` always asks and suggests the name the drawing already has, because what
    -- changes is only the extension (the owner: *«When exporting always ask for a name, only suggest the same name that has been saved»*).
    if kind == 'save' and now.file ~= '' then
      do_this = { kind = 'save', path = now.file }
    else
      open_the_ask(kind)
    end
  end
  if ask_wish ~= nil and asking ~= nil then
    ask_wish = nil
    close_the_ask()
  end
  if do_this ~= nil then
    local job = do_this
    do_this = nil
    local what, why
    if job.kind == 'undo' then
      -- **A stroke that has not been painted yet undoes itself** (0.192.56): it is the last thing the hand did, it is still a list of
      -- points, and there is nothing on the paper to give back —so the step back is free and needs no block at all (docs/30).
      if #strokes > 0 then
        strokes = {}
        say_the_note('the last stroke was taken back')
      elseif undo_the_paper() then
        say_the_note('the last stroke was taken back')
      else
        say_the_note('nothing to undo')
      end
    elseif job.kind == 'new' then
      -- **`New` does not throw the drawing in the bin** (0.192.56): it goes to its file first —the same door `Close` uses— and what
      -- the page gets is a white paper with no name, so the `Save` after it will ask again where it goes (docs/30, docs/75).
      keep_the_drawing()
      if paper ~= nil then
        paper:clear(15, kPaperMode)
        paper:invalidate()
      end
      strokes = {}
      forget_the_undo()
      now.file = ''
      remember_the_drawing()
      save_state()
      say_the_note('a new drawing')
    elseif job.kind == 'export' then
      -- **Exporting also saves the drawing** (0.192.51): a PNG is a copy for another program, and what this app has is the `.ics`; an
      -- export that left the drawing unsaved would be a copy of something nobody has (docs/46).
      local kept = save_the_paper(with_another_extension(job.path, kExtension))
      if kept == nil then
        what, why = nil, 'the drawing did not save, so it was not exported'
      else
        what, why = export_the_paper(job.path)
      end
    else
      what, why = save_the_paper(job.path)
    end
    if job.kind == 'export' or job.kind == 'save' then
      if what == nil then
        say_the_note(tostring(why or 'that did not work'))
      elseif job.kind == 'export' then
        remember_the_drawing()
        say_the_note('exported ' .. the_name_only(what))
      else
        remember_the_drawing()
        say_the_note('saved ' .. the_name_only(what))
      end
    end
  end

  -- **While the card of a menu is on top, the finger is its** (docs/30): the card of the bar hangs over the top of the paper, and a
  -- finger on an entry —`Close` is the third line, and it is over the drawing— would be a finger on the drawing too: the stroke would
  -- be drawn under the card a person is reading. The gesture is taken here and not done, because a queue nobody empties grows.
  -- **And while the page of the name is on the glass nothing is drawn either**: the white sheet covers the paper and a finger on the field of the name cannot
  -- leave a stroke underneath (0.192.51).
  local ask_up = asking ~= nil or (sys.time_ms() - ask_closed_at) < 500
  local menu_up = open > 0 or just_changed or ask_up
  do
    local fingers = touch.read()
    local stamp = sys.time_ms()
    local on_the_paper = false
    -- **A tap is a gesture and not a contact** (0.192.47): a finger that lands and lifts inside one turn of this page —forty
    -- milliseconds when nothing is being drawn, and a quick tap is shorter than that— is never seen by `touch.read()`, because when the loop looks
    -- it has already lifted. The gesture is there, and it is what makes a sample of the tone or a point on the paper answer at the first try
    -- (docs/30, docs/90). **And the queue has to be emptied always**, or an old tap is taken when it no longer means anything.
    local gesture = touch.gesture()
    if menu_up then
      -- the fingers of this turn belong to the card: a stroke that was open is closed where it was and nothing is drawn from here
      if drawing then
        drawing = false
        last_move = stamp
        local stroke = strokes[#strokes]
        if stroke ~= nil then stroke.open = false end
      end
      gesture = nil
      fingers = {}
    end
    if gesture ~= nil and gesture.kind == 'tap' then
      if in_the_palette(gesture.x, gesture.y) then
        pick_a_level(gesture.x)
      end
      -- **A tap alone draws nothing** (0.192.51): the gesture is the palette's, and a tap on the paper used to leave a dot —which is
      -- also what made a finger that pressed a key of the ask page leave one under it, because the tap of a control and the tap of
      -- the page are the same gesture (seen on the emulator). What draws is the stroke, and a stroke is a finger that moves (docs/30).
    end
    if #fingers > 0 then
      local finger = fingers[1]
      if in_the_paper(finger.x, finger.y) then
        on_the_paper = true
        if not drawing then
          drawing = true
          start_a_stroke(finger.x - paper_x, finger.y - paper_y, stamp)
        end
        add_a_point(finger.x - paper_x, finger.y - paper_y, stamp)
        last_move = stamp
      elseif not drawing and in_the_palette(finger.x, finger.y) then
        if not picked then
          picked = true
          pick_a_level(finger.x)
        end
      end
    end
    if drawing and not on_the_paper then
      -- **The finger has left the paper**: the stroke is closed where it was and the quiet starts counting from here.
      drawing = false
      last_move = stamp
      local stroke = strokes[#strokes]
      if stroke ~= nil then stroke.open = false end
    end
    if #fingers == 0 then
      if drawing then
        drawing = false
        last_move = stamp
        local stroke = strokes[#strokes]
        if stroke ~= nil then stroke.open = false end
      end
      picked = false
    end
    -- **And the drawing, when the glass has been quiet** (the owner: *«after 2.3 seconds»*): the pause is the page's and not the system's,
    -- and a finger that comes back before has lost nothing (docs/30, docs/50).
    if not drawing and #strokes > 0 and (stamp - last_move) >= kIdleMs then
      paint_the_strokes()
      note = ''
    end
    sys.delay(drawing and kStep or kQuiet):await()
  end
end

-- ---------------------------------------------------------------- the end of the page

-- **The keyboard changes the height of the page** (0.192.51): the band of the keyboard takes the bottom of the view and the system says
-- so with `on_resize`; while the page of the name is on the glass what is placed again is it —the field, the buttons and the sheet— and
-- the drawing is not touched (docs/30, docs/90).
function on_resize()
  if asking ~= nil then
    layout_the_ask()
    if ask_sheet ~= nil then ask_sheet:invalidate() end
    ui.present('gc16')
    return
  end
  layout()
  paint_the_frame()
  if paper ~= nil then paper:invalidate() end
  if palette ~= nil then palette:invalidate() end
  ui.present(kPaperMode)
end

function on_pause()
  -- **A half-done drawing is not lost by opening the page of the name**: while the ask is up the paper is still the page's and a pause
  -- has nothing to keep —the drawing is already where it was (docs/30, docs/75).
  if asking == nil then keep_the_drawing() end
  save_state()
  -- **The step back does not leave with the page** (0.192.56): a scratch of the size of the paper that is kept is parked to the card on
  -- every pause —half a second of writing each time an app comes to the glass—, so the block is given back here and the step back
  -- is a thing of the page that is on the glass (docs/30, docs/75).
  forget_the_undo()
end

function on_save()
  if asking == nil then keep_the_drawing() end
  save_state()
end

function on_close()
  if asking == nil then keep_the_drawing() end
  save_state()
end

-- **A page that leaves leaves clean paper**: the controls go first, because a bar that still owes pixels paints itself over the wipe
-- (docs/30, docs/90). **And the block of the step back is thrown away before**, because a session block that lives is half a page written to the
-- card when the app ends (0.192.56, docs/75).
forget_the_undo()
local kids = ui.root().children
for i = #kids, 1, -1 do kids[i]:release() end
ui.clear(15)
ui.present('gld16')
console.print('paint: closed')
