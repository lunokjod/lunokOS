-- map: **the map to navigate with, on the ink** (1.0.10, the owner: *«make an app that gets the tiles of OpenStreetMap, I want a complete app
-- of GPS...»*, and then *«...I meant navigation. The app can use GPS, but it is optional, by default, put the position at plaça
-- catalunya»*).
--
-- **Where you are** (the tile centred on the receiver, with the scale and the position), **where you are going** (a double tap fixes a destination), **the edge** (the finger
-- drags, the pinch and the two boxes zoom) and **the card** (each tile is converted once to `ICS1` and the PNG is deleted). **And the
-- receiver is optional** (1.0.10): with no sky, it opens at Plaça de Catalunya and lets the finger carry it.
--
-- **The tiles, the queue and the network are the control's** (12/12, the owner: *«this has to be done by the control, not lua, lua only shows a map and
-- the bottom bar. The rest is all the controlUI map (the data of the bottom bar is got from the control)»*): this page says which
-- view it looks at and paints the strip with the numbers the control gives back (`map:pump()`), and nothing else (docs/40, docs/46, docs/70).
--
-- **What this page does not do**: it is not the sky's page; the `gps` app says the quality of the position (docs/30, docs/50).

local caps = sys.caps()

-- **The pinch is the map's and not the system's** (1.1.28, the owner: *«can you add two gestures to the map? pinch in and out, to do zoom in zoom
-- out»*): the system takes a pinch from big to small as «close the app» and the page never saw one, so the map closed
-- instead of zooming out. The door is asked for when it opens and the glass gives it back when the app ends (docs/30, docs/50).
if caps.touch then
  local ok, closes = pcall(touch.pinch_close, false)
  if not ok then console.print('map: this build does not give the pinch away: ' .. tostring(closes)) end
end

-- **`v1`**: the first shape of this page; a shape of another version is thrown away (docs/30, docs/45). **`v3`** carries the name that
-- the person had written in the search box, which is a shape of the view like the zoom and the centre (1.1.22), and **`v4`** the place the
-- search found and the map marks with the drop (1.1.27).
local kLayout = 'v4'
local kStateBytes = 512

-- **A tile is what the server gives and what the glass paints, pixel by pixel**: the server makes them 256 and the glass must not scale anything,
-- which is what makes a copy of the card the drawing and not the drawing enlarged (docs/30, docs/75).
local kTile = 256
local kMinZoom = 3
local kMaxZoom = 18
local kStartZoom = 15

-- **The numbers of time**: the receiver is read once per second —the kernel already reads it every turn—, the numbers below are repainted
-- every two, and the map only when the person moves it or when the position has gone more than twenty-eight pixels away (docs/30, docs/85).
local kFixMs = 1000
-- **Five seconds and not two, and with a pass that makes no flash** (1.1.22): `gld16` cleans, grounds to the level and does not speckle, which is the
-- same reason the strip of the keyboard uses it (docs/30, docs/50, docs/90).
local kStripMs = 5000
local kFollowPx = 28

-- **The map does not follow the finger, and it is the bus** (the owner: *«the drag is a mistake I had not thought that the eink panel and the touch panel
-- share a bus... put it disabled by default»*): the GT911 and the ink hang from the same bus, and with this at `false` the finger walks
-- without painting and the map moves with the `drag`, with a single clean pass (docs/30, docs/40).
local kFollowTheFinger = false

-- **The tone of the drawing** (1.0.12): the paper of the OSM is 242 of 255 and a building 213 —fourteen and thirteen—, and `gamma` 3 lowers the
-- middle tones. **And the look is a folder** (1.1.31): what is already there is never erased and each layer has its own (docs/30, docs/45, docs/70).
local kDefaultLook = 'ink'
local the_look = kDefaultLook

-- **The layers are the control's** (11/12, the owner: *«I asked you to put the layers of the server»*): the name, the address, the tone and the
-- credit of the styles **with no key** are said by `map:layers()`, and here only the menu with the names is made. A layer the control does not
-- know is a folder somebody has left on the card (docs/30, docs/40).
local the_styles = {}       -- the layers the control knows, filled when the page opens

-- **The place where the page opens when there is nothing** (1.0.10, the owner: *«by default, put the position at plaça catalunya»*): the square of
-- Barcelona —41,387 °N and 2,170 °E— that the emulator walks on, which is a place that exists and is next door (docs/85).
local kHomeLat, kHomeLon = 41.3874, 2.17005

-- **The strip below**: four lines at most —where you are, how you are going, where you are going and what is on the card—, and the one in the middle of the four is only
-- there when there is a destination (docs/30).
local kNoteH = 104
local kMargin = 6
local kBoxSide = 56

local wid, hei = 540, 892
local the_map = nil          -- **the map, which is a control of the system** (1.1.30)
local strip_canvas = nil
local state_block = nil

-- ------------------------------------------------------------------ what the page knows now

local view = {
  zoom = kStartZoom,
  lat = nil,     -- the centre of the map, in degrees, when the person has moved it
  lon = nil,
  follow = true, -- whether the centre is the receiver
  goal_lat = nil, -- where the person is going, in degrees, or nil for no destination
  goal_lon = nil,
  pin_lat = nil, -- the place a search found, which the map marks with the drop of a map, or nil
  pin_lon = nil,
  dirty = true,  -- whether the map has to be painted again
}

local the_fix = nil          -- the table `gps.info()` gave, or nil
local said = ''              -- the line that says what is happening with the tiles, and the control says it
local said_word = ''         -- the last sentence of the control, which is the one shown for a while
local said_until = 0         -- and until when: a sentence must not hide the count of the queue for ever
local map_pending = 0        -- the tiles the queue of the control still owes this view
local have, needed = 0, 0    -- how many of the tiles of the view are on the disk
local the_disk = nil         -- "sd", "littlefs" or nil: where `/data` is
local where_said = false     -- whether the log has been told where the tiles live
local last_fix_ms, last_strip_ms = 0, 0
local last_words = nil       -- the three lines that are on the strip, so a page that says the same thing is not repainted
-- **The tiles are the system's** (1.1.30): the cache, the decoding and the drawing live in `kernel/mapview.cpp` and every map of every
-- app shares them; this page has no tile left in memory and no session block (docs/30, docs/75).

local tiles_arrived = false  -- whether a tile has arrived since the last paint of the map
local last_tile_paint_ms = 0 -- and when that paint was, so twelve tiles are not twelve flashes (1.1.27)
-- **The finger that drags** (1.1.30): while it walks the map is painted with the fast pass (`du`) and when the finger stops for half a second the
-- clean pass (`gld16`) brings the drawing back to its tone; without that every step of the finger paid the pass of a page (docs/30, docs/50).
local dragging_until = 0
local draft_on = false

-- ------------------------------------------------------------------ what the search knows now

-- **The search by name** (1.1.22, the owner: *«does the OpenStreetMap api allow searching by street name?...»*): the Nominatim gives back a list of
-- places with the coordinates and the town of each one. **Whoever uses it introduces itself and does not run**: the board sends its name on every request
-- (`hal::kWhoAsks`), **one request per second at most** and nothing in bulk, and `kSearchWaitMs` is the clock that keeps it (docs/40, docs/70).
local kSearchServer = 'https://nominatim.openstreetmap.org/search?format=jsonv2&addressdetails=1&limit=%d&q=%s'
local kSearchResults = 5
local kSearchMs = 9000
local kSearchWaitMs = 1200
local kSearchZoom = 16      -- a street is read at sixteen, and a town looked for by name opens at the same size
local kTilesPaintMs = 1000  -- the map is repainted once per second at most while the tiles arrive (1.1.27)
local kPinchPx = 40         -- what the two fingers must open or close for one step of zoom (1.1.28)
local kResultGap = 6        -- the air between the capsule and the list that comes out of it
local kLensSide = 44        -- the room of the lens inside the capsule, which is the button that asks for the search
-- **A round corner and not a tube** (1.1.22, the owner: *«the capsule has to be longer than the text box, it looks overlapping. can you make
-- the edges less round?»*): the radius is a third of the height and not the half, and the box inside comes close enough for its
-- corners never to reach the arc.
local kCapsuleRadius = 12
local kCapsuleAir = 8       -- the air above and below between the box and the edge of the capsule
local kCapsuleSide = 10     -- and the one on the right, which is what makes the capsule longer than the box
local kSaidMs = 8000        -- how long the strip says what the search has done
-- **The drawing of the street** (1.1.27, the owner: *«can it mark the street with a line that goes along it when one is looked up… can OpenStreetMaps
-- do us that service?»*): **yes**, the Nominatim gives the shape of a place with `polygon_geojson=1` (docs/40, docs/70).
local kShapeServer = 'https://nominatim.openstreetmap.org/search?format=jsonv2&limit=%d&polygon_geojson=1&q=%s'
local kShapeResults = 40    -- pieces asked for: twenty are those of Balmes in Barcelona, and the service gives no more
local kShapeBytes = 16384   -- what `http.get` keeps: a street fits in it and a city does not, and what does not fit is not drawn
local kShapeMost = 256      -- points of a line: a real piece of street has twelve and a border many more
local kShapeMs = 9000

local search_box = nil      -- the box of the header
local results_list = nil    -- the list of answers, when there are any
local search_text = ''      -- what the person has written, which is a shape of the view and not data (docs/30, docs/45)
local results = nil         -- the answers of the last search, each one { name, where, lat, lon }
local search_wanted = nil   -- the name a hook has asked for and the loop has not asked the network yet
local pick_wanted = nil     -- the answer a finger has chosen and the loop has not opened yet
local the_ways = nil        -- the pieces of the street the search found, each with its points, or nil
local way_started_ms = 0    -- when the shape was asked for, so it is not repeated before a second
local search_said = ''      -- what the search says on the strip for a while
local paint_now = false     -- an action of the person: it is painted even if the keyboard is on top
local last_search_ms = 0
local result_h = 0          -- the height of one answer, measured once when the glass is already there
local the_keys = nil        -- the band of the keyboard of the system
local was_typing = false    -- whether the turn before found the band on top
local pinch_left = 0        -- the piece of pinch that has not made a step of zoom yet
local moved_on_the_map = false -- whether the contact of right now has moved the map with a `move` (1.1.30)
local cache_wanted = false  -- the gear has been pressed and the loop has not opened the cache view yet
local purge_wanted = false  -- the row to purge has been pressed and the loop of the view has erased nothing yet
local close_wanted = false  -- the row to go back has been pressed and the loop of the view has not given the map back yet
local cache_tiles = 0       -- the tiles that are on the card, counted when the cache view opens
local cache_slots = 0       -- and the ones the cache of the memory has at that moment
local cache_said = ''       -- what the cache view says about what has just been done

-- **The centre of the map, and never `nil`** (1.0.10): the receiver when the page follows it, the place the person left otherwise, and the square when
-- there is neither —a page with no centre is a page with no map, and the receiver is optional (docs/30, docs/40).
local function the_centre()
  if view.follow and the_fix ~= nil then return the_fix.lat, the_fix.lon end
  if view.lat ~= nil and view.lon ~= nil then return view.lat, view.lon end
  if the_fix ~= nil then return the_fix.lat, the_fix.lon end
  return kHomeLat, kHomeLon
end

-- **If the centre is the square and there is no position**: the foot says it with the name of the place and not with a number alone (docs/30).
local function at_the_home()
  if the_fix ~= nil then return false end
  local lat, lon = the_centre()
  return math.abs(lat - kHomeLat) < 0.0001 and math.abs(lon - kHomeLon) < 0.0001
end

local function read_the_sky()
  if not caps.gps then
    the_fix = nil
    return
  end
  local ok, info = pcall(gps.info)
  the_fix = (ok and type(info) == 'table') and info or nil
  if the_fix ~= nil and not the_fix.fix then the_fix = nil end
end

-- **Where the tiles live**: `/data` follows the preferred disk, and the card is what «on the SD» means (docs/70). It is asked once and it is
-- said in the log, because a card that is not there and a small flash do not look alike and the person has to be able to read it.
local function read_the_disk()
  if the_disk ~= nil then return the_disk end
  local ok, list = pcall(fs.mounts)
  if ok and type(list) == 'table' then
    for i = 1, #list do
      local one = list[i]
      if type(one) == 'table' and one.path == '/data' then
        the_disk = tostring(one.type or '')
        break
      end
    end
  end
  if the_disk == nil then the_disk = '' end
  if not where_said then
    where_said = true
    console.print(string.format('map: the tiles live in %s, look %s (%s)', fs.data('tiles'), the_look,
                                the_disk == 'sd' and 'the card' or 'the flash'))
  end
  return the_disk
end

-- ------------------------------------------------------------------ the `state` session: where the map was and how big it was

local function the_state()
  -- **A block the system has kept cannot be used** (0.192.55, docs/30): it is the first the allocator gives when the memory runs
  -- short, and a call on a block that is not its own any more raises and takes the app with it.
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
  if block == nil then return false end
  local lat, lon = the_centre()
  local lines = { kLayout, string.format('zoom=%d', view.zoom), string.format('follow=%d', view.follow and 1 or 0) }
  if lat ~= nil then
    lines[#lines + 1] = string.format('lat=%.7f', lat)
    lines[#lines + 1] = string.format('lon=%.7f', lon)
  end
  -- **The destination is a shape of the view** (docs/30): where the person was going is lost when the board restarts, like the page it was on, and what has
  -- to last longer than one power-on is not that.
  if view.goal_lat ~= nil and view.goal_lon ~= nil then
    lines[#lines + 1] = string.format('goal=%.7f,%.7f', view.goal_lat, view.goal_lon)
  end
  -- **What is written in the search box is a shape of the view** (1.1.22, docs/30, docs/45): the page comes back as the person left
  -- it, and a search half written is not lost when the zoom changes. The lines are the format of the block, so there can be no breaks.
  if search_text ~= '' then
    lines[#lines + 1] = 'search=' .. (search_text:gsub('[\n\r]', ' '))
  end
  -- **And the place the search found** (1.1.27): the drop is part of the shape of the page like the destination is, and the street
  -- drawn is not —a shape of two hundred points does not fit in this block and what is lost on a restart is the drawing and not the place— (docs/30).
  if view.pin_lat ~= nil and view.pin_lon ~= nil then
    lines[#lines + 1] = string.format('pin=%.7f,%.7f', view.pin_lat, view.pin_lon)
  end
  -- **The layer is a shape of the view like the zoom** (1.1.31, docs/30, docs/45).
  if the_look ~= kDefaultLook then
    lines[#lines + 1] = 'look=' .. the_look
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local body = block:read(0, kStateBytes) or ''
  -- **The block is longer than what has been written in it** (0.189.52): what is behind is the zero of the creation, and a line with zeros
  -- behind it is not a value.
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key == 'zoom' then
        -- **What comes back is text and it is bounded**: two numbers that were good yesterday may not be today (docs/30).
        local zoom = tonumber(value)
        if zoom ~= nil then view.zoom = math.max(kMinZoom, math.min(kMaxZoom, math.floor(zoom))) end
      elseif key == 'follow' then
        view.follow = (value == '1')
      elseif key == 'lat' then
        local lat = tonumber(value)
        if lat ~= nil and lat >= -85 and lat <= 85 then view.lat = lat end
      elseif key == 'lon' then
        local lon = tonumber(value)
        if lon ~= nil and lon >= -180 and lon <= 180 then view.lon = lon end
      elseif key == 'search' then
        search_text = value
      elseif key == 'look' then
        -- **A folder name and nothing else**: what is not one is not loaded (docs/30, docs/70).
        if value:match('^[%w_%-]+$') ~= nil then the_look = value end
      elseif key == 'pin' then
        local lat, lon = value:match('^([^,]+),([^,]+)$')
        lat, lon = tonumber(lat), tonumber(lon)
        if lat ~= nil and lon ~= nil and lat >= -85 and lat <= 85 and lon >= -180 and lon <= 180 then
          view.pin_lat, view.pin_lon = lat, lon
        end
      elseif key == 'goal' then
        local lat, lon = value:match('^([^,]+),([^,]+)$')
        lat, lon = tonumber(lat), tonumber(lon)
        if lat ~= nil and lon ~= nil and lat >= -85 and lat <= 85 and lon >= -180 and lon <= 180 then
          view.goal_lat, view.goal_lon = lat, lon
        end
      end
    end
  end
end

-- ------------------------------------------------------------------ the map: the coordinates and the tiles

-- ------------------------------------------------------------------ the cache of the memory: the tiles already decoded

-- **The lettering that fits**: the longest line rules and the size goes down until it all fits, which is what keeps a number from being left half
-- outside the page on a board of another size (docs/30, docs/90).
local function a_scale_that_fits(words, wide, most)
  local scale = most
  while scale > 1 do
    local fits = true
    for i = 1, #words do
      if words[i] ~= nil and ui.text_width(words[i], scale) > wide then
        fits = false
        break
      end
    end
    if fits then return scale end
    scale = scale - 1
  end
  return 1
end

-- **The height of one answer**, measured once (docs/30, docs/75).
local function a_result_height()
  if result_h == 0 then result_h = ui.line_height(2) + ui.line_height(1) + 16 end
  return result_h
end

-- **Where the boxes of the corner, the capsule and the list are**: they are computed from the map because it changes size with the board and the keyboard (docs/30).
local function the_boxes()
  local room = the_map and the_map:caps() or { width = wid, height = hei - kNoteH }
  local left = kMargin + kBoxSide + 8
  local wide = math.max(80, room.width - kMargin - kBoxSide - 8 - left)
  local capsule = { x = left, y = kMargin, w = wide, h = kBoxSide }
  -- **The box goes inside the capsule and with no edge of its own** (1.1.22).
  return {
    follow = { x = kMargin, y = kMargin, w = kBoxSide, h = kBoxSide },
    plus = { x = room.width - kMargin - kBoxSide, y = kMargin, w = kBoxSide, h = kBoxSide },
    minus = { x = room.width - kMargin - kBoxSide, y = kMargin + kBoxSide + 8, w = kBoxSide, h = kBoxSide },
    capsule = capsule,
    mark = { x = capsule.x, y = capsule.y, w = kLensSide, h = capsule.h },
    search = { x = capsule.x + kLensSide, y = capsule.y + kCapsuleAir,
               w = capsule.w - kLensSide - kCapsuleSide, h = capsule.h - 2 * kCapsuleAir },
    results = { x = capsule.x, y = capsule.y + capsule.h + kResultGap, w = capsule.w,
                h = (results ~= nil) and (#results * a_result_height()) or 0 },
    -- **The two new boxes, at the same numbers as the engine** (1.1.31).
    gear = { x = kMargin, y = room.height - kMargin - kBoxSide, w = kBoxSide, h = kBoxSide },
    layers = { x = room.width - kMargin - kBoxSide, y = kMargin + 2 * (kBoxSide + 8), w = kBoxSide, h = kBoxSide },
  }
end

local function inside(box, x, y)
  return box ~= nil and x >= box.x and x < box.x + box.w and y >= box.y and y < box.y + box.h
end

local function the_metres(lat1, lon1, lat2, lon2)
  local earth = 6371000.0
  local dlat = math.rad(lat2 - lat1)
  local dlon = math.rad(lon2 - lon1)
  local a = math.sin(dlat / 2) ^ 2 + math.cos(math.rad(lat1)) * math.cos(math.rad(lat2)) * math.sin(dlon / 2) ^ 2
  if a < 0 then a = 0 end
  if a > 1 then a = 1 end
  return 2 * earth * math.atan(math.sqrt(a), math.sqrt(1 - a))
end

-- **Which way it is, in degrees from the north and turning like the hands**: the initial bearing of the loxodrome, which is the one a person follows with
-- a compass and not what an aeroplane does (docs/30).
local function the_bearing(lat1, lon1, lat2, lon2)
  local p1 = math.rad(lat1)
  local p2 = math.rad(lat2)
  local dl = math.rad(lon2 - lon1)
  local y = math.sin(dl) * math.cos(p2)
  local x = math.cos(p1) * math.sin(p2) - math.sin(p1) * math.cos(p2) * math.cos(dl)
  local degrees = math.deg(math.atan(y, x))
  return (degrees + 360) % 360
end

-- **The distance as a person reads it**: metres when it is near and kilometres when not (docs/30, docs/90).
local function a_distance(metres)
  if metres >= 10000 then return string.format('%d km', math.floor(metres / 1000 + 0.5)) end
  if metres >= 1000 then return string.format('%.1f km', metres / 1000) end
  return string.format('%d m', math.floor(metres + 0.5))
end

-- **The map of the system** (1.1.30, the owner: *«Turn the map into a UI control...»*): the tiles, the street, the drop, the destination, the
-- person, the scale, the boxes and the credit are drawn by `kernel/mapview.cpp`. This page says **what** the map is and the control keeps
-- nothing (docs/30, docs/90).
local function sync_the_map()
  if the_map == nil then return end
  local lat, lon = the_centre()
  the_map.lat, the_map.lon = lat, lon
  the_map.zoom = view.zoom
  the_map.follow = view.follow
  the_map.look = the_look
  the_map.pin_lat, the_map.pin_lon = view.pin_lat, view.pin_lon
  the_map.goal_lat, the_map.goal_lon = view.goal_lat, view.goal_lon
  if the_fix ~= nil then
    the_map.mark_lat, the_map.mark_lon = the_fix.lat, the_fix.lon
    the_map.mark_course = the_fix.course or 0
    the_map.mark_moves = (the_fix.speed or 0) > 0.5
  else
    the_map.mark_lat, the_map.mark_lon = nil, nil
  end
  the_map.way = the_ways
  the_map.results_h = (results ~= nil) and (#results * a_result_height()) or 0
end

-- **Painting the map is telling it what it is and letting it draw**: `draw` runs the drawing of the system in this same turn, and it is what makes
-- the strip below able to say how many tiles there are *now* and not the ones of the turn before (docs/30, docs/90).
local function paint_the_map()
  if the_map == nil then return end
  sync_the_map()
  the_map:draw()
  -- **What goes over the map is composed again** (1.1.42): the map is a control with a buffer of its own, and drawing it
  -- composes it over the page, which means the paper of the capsule covers what was over it: the search box and the list of
  -- answers are only composed when they have a load of their own, so after the map they have to be asked again or the name the
  -- person has written is erased from the glass (the owner: *«the text box of the map cannot be used»*, with the box empty and the name inside
  -- —`self.text` has it and the search uses it—, docs/30, docs/90).
  if search_box ~= nil then search_box:invalidate() end
  if results_list ~= nil then results_list:invalidate() end
  have, needed = the_map.have or 0, the_map.needed or 0
end

-- ------------------------------------------------------------------ the numbers below

-- **Five decimals and not seven** (1.1.22, the owner: *«on the emulator it is a disaster!»*): the seventh is a digit that moves with the receiver still
-- (docs/30, docs/90).
local function lat_lon(value, positive, negative)
  local number = value or 0
  local side = (number < 0) and negative or positive
  if number < 0 then number = -number end
  return string.format('%.5f %s', number, side)
end

local kPoints = { 'N', 'NE', 'E', 'SE', 'S', 'SW', 'W', 'NW' }

local function course_name(degrees)
  local point = (math.floor((degrees or 0) / 45 + 0.5)) % 8
  return kPoints[point + 1]
end

-- **What the line below says** (1.0.10): the numbers of the person, what the map does and what is on the card. Three lines and no more, because
-- what this page has to say at all is not a technical sheet of the receiver —that is the `gps` app— but where you are and whether the map is whole
-- (docs/30, docs/90).
local function the_words()
  local fix = the_fix
  local lines = {}

  -- **Where you are**: the position of the receiver, or the centre of the map when there is none —with the name of the square if it is the starting one— (docs/30).
  if fix ~= nil then
    lines[#lines + 1] = { text = string.format('%s   %s', lat_lon(fix.lat, 'N', 'S'), lat_lon(fix.lon, 'E', 'W')), level = 0, most = 4 }
  elseif at_the_home() then
    lines[#lines + 1] = { text = 'Pla\xE7a de Catalunya, Barcelona', level = 0, most = 4 }
  else
    local lat, lon = the_centre()
    lines[#lines + 1] = { text = string.format('%s   %s', lat_lon(lat, 'N', 'S'), lat_lon(lon, 'E', 'W')), level = 0, most = 4 }
  end

  -- **How you are going**: the speed and the bearing when the receiver gives them, and the zoom and the following always.
  if fix ~= nil then
    lines[#lines + 1] = {
      text = string.format('%s %s   alt %d m   %d sats   z%d',
        string.format('%.1f', (fix.speed or 0) * 3.6), course_name(fix.course), math.floor(fix.altitude or 0),
        math.floor(fix.satellites_used or 0), view.zoom),
      level = 0,
      most = 3,
    }
  else
    local reason = caps.gps and 'no position from the sky' or 'this board has no receiver'
    lines[#lines + 1] = { text = string.format('%s   z%d', reason, view.zoom), level = 0, most = 3 }
  end
  if fix ~= nil and view.follow then
    lines[#lines].text = lines[#lines].text .. '   following'
  end

  -- **Where you are going**: the distance and the bearing to the destination, and what is left of it when you are there (docs/30).
  if view.goal_lat ~= nil then
    local from_lat, from_lon = the_centre()
    local metres = the_metres(from_lat, from_lon, view.goal_lat, view.goal_lon)
    local bearing = the_bearing(from_lat, from_lon, view.goal_lat, view.goal_lon)
    local words
    if metres < 25 then
      words = '> you are there'
    else
      words = string.format('> %s %s', a_distance(metres), course_name(bearing))
      if fix == nil then words = words .. '   (from the middle)' end
    end
    lines[#lines + 1] = { text = words, level = 0, most = 3 }
  end

  -- **And what is on the card**, which is the last one and the small one.
  local last = said
  -- **What the search has said** is there for a while and then the strip goes back to what it says about the map (1.1.22, docs/30, docs/85).
  if search_said ~= '' then last = search_said end
  if last == '' then
    local where = (the_disk == 'sd') and 'the card' or 'the flash'
    -- **And what waits in the queue, which is what says if the map is filling up or is already whole** (12/12, the owner: *«in the bottom bar where it says
    -- X of 12 tiles on the card let it put too (X pending)»*): the queue is the work that is owed, and a strip that only says what there is
    -- on the card does not say whether what is missing is asked for or not (docs/30, docs/40).
    local queued = (map_pending > 0) and string.format(' (%d pending)', map_pending) or ''
    if needed > 0 then
      last = string.format('%d of %d tiles on %s%s', have, needed, where, queued)
    else
      last = string.format('the view is whole, %d tiles on %s%s', have, where, queued)
    end
  end
  lines[#lines + 1] = { text = last, level = 6, most = 2 }
  return lines
end

local function paint_the_strip()
  local cv = strip_canvas
  if cv == nil then return false end
  local words = the_words()
  local was_long = #(last_words or '')
  -- **What says the same is not painted again** (docs/30, docs/85): the paper is ink and a strip repainted every two seconds with
  -- the same numbers leaves a ghost and wears the panel for nothing. The lines are four or three seconds if there is a destination, and the signature
  -- compares them all.
  local signature = {}
  for i = 1, #words do signature[i] = words[i].text end
  signature = table.concat(signature, '|')
  if last_words == signature then return false end
  last_words = signature
  local box = cv:caps()
  cv:clear(15)
  -- **A line of two pixels at the top**, which is the edge it shares with the map (docs/30, docs/90).
  cv:rect(0, 0, box.width, 2, 0)
  -- **The lines must all fit, and the one that is too much is shortened** (1.1.27, and it was seen with the name of a whole street): a strip of a
  -- hundred and four rows with a long sentence at the bottom used to draw the last line out of its own canvas —half a name under the
  -- edge—, which is a line that is not there. Every line asks for the size that fits it, and then the biggest ones go down a step
  -- until the whole strip fits, without ever going under one (docs/30, docs/90).
  local scales = {}
  local room = box.height - 8
  local needed = 0
  for i = 1, #words do
    scales[i] = a_scale_that_fits({ words[i].text }, box.width - 20, words[i].most)
    needed = needed + ui.line_height(scales[i]) + 4
  end
  while needed > room do
    local biggest, at = 0, nil
    for i = 1, #words do
      if scales[i] > 1 and ui.line_height(scales[i]) > biggest then biggest, at = ui.line_height(scales[i]), i end
    end
    if at == nil then break end
    scales[at] = scales[at] - 1
    needed = 0
    for i = 1, #words do needed = needed + ui.line_height(scales[i]) + 4 end
  end
  local y = 6
  for i = 1, #words do
    cv:text(10, y, words[i].text, scales[i], words[i].level)
    y = y + ui.line_height(scales[i]) + 4
  end
  -- **A strip that now says less than before is painted clean** (1.1.27, and it was seen with the name of a street: `16 of 16 tiles on the
  -- card` over the ghost of `…, España`): `gld16` leaves two sixteenths of what was there, so the tail of a short sentence stays
  -- there and what is needed is a pass that erases. The second value tells the turn that this one wants `gl16` (docs/30, docs/50).
  return true, #signature < was_long
end

-- ------------------------------------------------------------------ the queue of the tiles

-- **What the system says when it says no** (docs/30): an error of the kernel is a table with a code and a sentence, and a page that
-- prints the table prints an address.
local function the_reason(why)
  if type(why) == 'table' then
    local code = tostring(why.code or '')
    local words = why.message
    if words ~= nil and tostring(words) ~= '' then return code .. ': ' .. tostring(words) end
    return code
  end
  return tostring(why)
end

-- **The queue is the control's** (12/12, the owner: *«this has to be done by the control, not lua... the data of the bottom bar is got from the
-- control»*): `map:pump()` does a whole turn —what the view finds missing, the crown of the look-ahead when the view is already served,
-- one tile of the network at most and, when there is nothing to download, one read of the card— and gives back the numbers of the strip. This
-- page weaves no order and asks nobody for anything: it says which view it looks at and reads the answer (docs/30, docs/40, docs/70).
local function pump_the_tiles()
  if the_map == nil then return end
  -- **And the map is not synchronised on every turn** (12/12, and it is what made the page repaint itself whole every five seconds):
  -- writing a field of a control is invalidating it, and `sync_the_map()` writes the mark of the person, which moves every second —so
  -- the control was left dirty on every turn and the first paint that arrived afterwards (the one of the strip, every five seconds)
  -- took the whole page with it: `paint 0,0 540x892 ... gld16`, a second and a half of panel for one line of text. The
  -- fields are already the ones of the view when the map has been painted, which is when they change (`paint_the_map` runs before, in this same
  -- turn), and the pump only reads which view it looks at (docs/30, docs/50, docs/85).
  local progress = the_map:pump()
  if progress == nil then return end
  map_pending = progress.pending or 0
  -- **The control says what happens and the page shows it for eight seconds**: a message that never goes away hides the count of the queue,
  -- which is what the strip has to say; a new sentence counts again (docs/30, docs/40).
  local words = progress.said or ''
  local now = sys.time_ms() or 0
  if words ~= said_word then
    said_word = words
    said_until = (words ~= '') and (now + kSaidMs) or 0
  end
  said = (now < said_until) and said_word or ''
  if progress.arrived then tiles_arrived = true end
end

-- ------------------------------------------------------------------ moving the map
-- **The zoom and the finger are the control's and the centre stays where the person looks** (1.1.30): the page only says the number it wants.
local function set_zoom(zoom)
  zoom = math.max(kMinZoom, math.min(kMaxZoom, math.floor(zoom)))
  if zoom == view.zoom then return end
  -- **The point of the middle stays in the middle**: the zoom is a lens over what the person looks at and not a jump to another place (docs/30).
  view.zoom = zoom
  view.dirty = true
end

-- **The finger pushes the paper and the arithmetic is the control's** (1.1.30): the page says how far the finger walked and the map says where the
-- middle is now; what stays here is the save and the strip (docs/30).
local function pan(dx, dy)
  if the_map == nil then return end
  local lat, lon = the_map:pan(dx or 0, dy or 0)
  if lat == nil then return end
  view.lat, view.lon = lat, lon
  view.follow = false
  view.dirty = true
  -- **The finger is on top**: with `kFollowTheFinger` the map is painted with the fast pass until half a second after the last step (docs/50).
  if kFollowTheFinger then dragging_until = (sys.time_ms() or 0) + 500 end
end

local function follow_the_sky()
  view.follow = true
  view.dirty = true
end

-- ------------------------------------------------------------------ the search: a name, a list and a place

-- **A name has to go inside an address and not inside another**: what is not a letter, a number or one of the four signs the address lets
-- through is written with its byte in hexadecimal (docs/40, docs/45).
local function enc(text)
  return (tostring(text or ''):gsub('[^%w%-%._~]', function(c) return string.format('%%%02X', string.byte(c)) end))
end

-- **What a place takes up** (1.1.31): the `jsonv2` gives `boundingbox` (south, north, west, east), which is what says if a result is a
-- street or a city of ten kilometres (the owner: *«it has to go to the position of what I have selected from the drop-down»*).
local function the_bounding_box(text)
  local inside = tostring(text or ''):match('"boundingbox"%s*:%s*%[([^%]]*)%]')
  if inside == nil then return nil end
  local numbers = {}
  for one in inside:gmatch('(%-?%d+%.?%d*)') do
    numbers[#numbers + 1] = tonumber(one)
    if #numbers == 4 then break end
  end
  if #numbers < 4 then return nil end
  return { south = numbers[1], north = numbers[2], west = numbers[3], east = numbers[4] }
end

-- **What the search has found** (1.1.22): every answer carries the address inside and it is walked with `%b{}` (there is no JSON tree), field by field
-- with `json.get_string`; the town is the small line under the name, because two places of two towns can be called the same (docs/30, docs/40).
local function read_the_answers(body)
  local found = {}
  for one in tostring(body or ''):gmatch('(%b{})') do
    local lat = tonumber(json.get_string(one, 'lat'))
    local lon = tonumber(json.get_string(one, 'lon'))
    if lat ~= nil and lon ~= nil then
      local full = json.get_string(one, 'display_name') or ''
      local name = json.get_string(one, 'name')
      if name == nil or name == '' then name = full:match('^[^,]+') or '?' end
      local where = json.get_string(one, 'city') or json.get_string(one, 'town') or json.get_string(one, 'village')
        or json.get_string(one, 'municipality') or json.get_string(one, 'county')
      local country = json.get_string(one, 'country')
      if where == nil then
        -- With no city in the address —a coast, a whole country— the town is what comes after the name.
        where = full:match('^[^,]+,%s*([^,]+)')
      end
      if where ~= nil and country ~= nil and where ~= country then
        where = where .. ', ' .. country
      elseif where == nil then
        where = country
      end
      found[#found + 1] = { name = name, where = where or '', lat = lat, lon = lon, box = the_bounding_box(one) }
    end
    if #found >= kSearchResults then break end
  end
  return found
end

-- **The list of what it has found**: a row per answer with the name big and the place small below it, and the finger chooses one. The rows are
-- entries and not data because an entry is a control and the touch reaches it with the row it touches, which is what a list of data does not have
-- (docs/30, docs/90).
local function a_line(width, height, text, scale, level)
  local label = ui.label(width, height)
  if label == nil then return nil end
  label.text = text or ''
  label.scale = scale
  label.align = 'left'
  label.color = level
  label.background = 15
  return label
end

-- **The fingers that were the keyboard's are not the map's** (1.1.22): the 13 of the band is a key **and** a `tap` on the page, which closed the
-- list that had just arrived (the owner: *«pressing enter on the keyboard or tapping the magnifier shows no results»*; docs/30, docs/90).
local function forget_the_taps()
  if not caps.touch or touch == nil then return end
  while touch.gesture() do end
end

local function hide_the_results()
  results = nil
  if results_list ~= nil then
    results_list:release()
    results_list = nil
  end
  view.dirty = true
end

-- **What the finger has chosen is done on the turn of the loop and not inside the hook** (1.1.22, docs/30, docs/45): the list that received the touch is
-- the one that closes, and closing a control from its own hook is undoing the page in the middle of a gesture.
-- **The points of a `coordinates`** (1.1.27): GeoJSON gives them as `[longitude, latitude]` (docs/40).
local function the_points_of(text, from)
  local open = text:find('%[', from)
  if open == nil then return nil end
  local depth, ends = 0, #text
  for i = open, #text do
    local c = text:sub(i, i)
    if c == '[' then
      depth = depth + 1
    elseif c == ']' then
      depth = depth - 1
      if depth == 0 then
        ends = i
        break
      end
    end
  end
  local points = {}
  for lon, lat in text:sub(open, ends):gmatch('(%-?%d+%.?%d*),%s*(%-?%d+%.?%d*)') do
    local a, b = tonumber(lat), tonumber(lon)
    if a ~= nil and b ~= nil and a >= -85 and a <= 85 and b >= -180 and b <= 180 then
      points[#points + 1] = { lat = a, lon = b }
      if #points >= 4096 then break end
    end
  end
  if #points < 2 then return nil end
  -- **A long line is thinned whole and is not cut** (docs/40, docs/90).
  if #points > kShapeMost then
    local step = math.ceil(#points / kShapeMost)
    local kept = {}
    for i = 1, #points, step do kept[#kept + 1] = points[i] end
    if kept[#kept] ~= points[#points] then kept[#kept + 1] = points[#points] end
    points = kept
  end
  return points
end

-- **All the pieces of one answer** (1.1.27): a street of the OpenStreetMap is not a single way, but many `way`s with the same name
-- (docs/40).
local function read_the_shapes(body)
  local text = tostring(body or '')
  local lines = {}
  for one in text:gmatch('(%b{})') do
    local at = one:find('"geojson"', 1, true)
    if at ~= nil then
      local kind = one:match('"type"%s*:%s*"([%a]+)"', at)
      -- **A `Point` is not a line and a `Polygon` is not a street**: what is drawn is the line of a way (docs/40).
      if kind == 'LineString' or kind == 'MultiLineString' then
        local from = one:find('"coordinates"%s*:%s*%[', at)
        if from ~= nil then
          local points = the_points_of(one, from)
          if points ~= nil then lines[#lines + 1] = points end
        end
      end
    end
  end
  return lines
end

-- **The pieces are one single street and have to be read in a row** (1.1.27, the owner: *«the lines do not run along the whole street...»*): the Nominatim
-- gives back a part of the `way`s and the missing ones are in the middle. Two pieces are glued when their tips are near and the gap goes in the same
-- direction as both of them (250 m and 45 degrees): in the gap the street that lies underneath is drawn (docs/30, docs/40).
local kJoinMetres = 250
local kJoinDegrees = 45

local function the_bearing(a, b)
  local dlat = b.lat - a.lat
  local dlon = (b.lon - a.lon) * math.cos(math.rad(a.lat))
  if dlat == 0 and dlon == 0 then return nil end
  return (math.deg(math.atan(dlon, dlat)) + 360) % 360
end

local function the_turn(one, other)
  local d = math.abs(one - other) % 360
  return (d > 180) and (360 - d) or d
end

local function the_metres(a, b)
  local dlat = (a.lat - b.lat) * 111320
  local dlon = (a.lon - b.lon) * 111320 * math.cos(math.rad(a.lat))
  return math.sqrt(dlat * dlat + dlon * dlon)
end

-- **The tip of one with the beginning of the other, and the gap following the way** (docs/30, docs/90).
local function joins(a, b)
  if the_metres(a[#a], b[1]) > kJoinMetres then return false end
  local gap = the_bearing(a[#a], b[1])
  if gap == nil then return true end
  if #a >= 2 then
    local run = the_bearing(a[#a - 1], a[#a])
    if run ~= nil and the_turn(run, gap) > kJoinDegrees then return false end
  end
  if #b >= 2 then
    local run = the_bearing(b[1], b[2])
    if run ~= nil and the_turn(gap, run) > kJoinDegrees then return false end
  end
  return true
end

local function join_the_lines(lines)
  local out = {}
  for i = 1, #lines do out[i] = lines[i] end
  local joined = true
  while joined do
    joined = false
    for i = 1, #out do
      for j = 1, #out do
        if i ~= j then
          local a, b = out[i], out[j]
          if joins(a, b) then
            for k = 1, #b do a[#a + 1] = b[k] end
            table.remove(out, j)
            joined = true
            break
          end
          local back = {}
          for k = #b, 1, -1 do back[#back + 1] = b[k] end
          if joins(a, back) then
            for k = 1, #back do a[#a + 1] = back[k] end
            table.remove(out, j)
            joined = true
            break
          end
        end
      end
      if joined then break end
    end
  end
  return out
end

-- **And asking for the shape of the street**, on the turn of the loop and with the clock of the service (docs/40, docs/70). It is asked by name and with
-- fifteen results —the pieces of the street, one per block of houses— and what does not fit in sixteen kilobytes is not drawn.
local function ask_for_the_shape(one)
  the_ways = nil
  local name = tostring(one.name or '')
  if name == '' then return end
  local now = sys.time_ms() or 0
  if last_search_ms ~= 0 then
    local wait = kSearchWaitMs - (now - last_search_ms)
    if wait > 0 then sys.delay(wait):await() end
  end
  local asked = name
  if one.where ~= nil and one.where ~= '' then asked = name .. ', ' .. one.where end
  local url = string.format(kShapeServer, kShapeResults, enc(asked))
  local ok, answer = pcall(function() return http.get(url, kShapeBytes, kShapeMs):await() end)
  last_search_ms = sys.time_ms() or 0
  if not ok or type(answer) ~= 'table' or (answer.status or 0) ~= 200 then return end
  -- **An answer that has not fitted is not a shape** (docs/40, docs/70).
  if (answer.bytes or 0) >= kShapeBytes then
    console.print(string.format('map: the shape of %s does not fit in %d B: the map marks the point and no street', name,
                                kShapeBytes))
    return
  end
  local lines = read_the_shapes(answer.body)
  if #lines == 0 then return end
  the_ways = join_the_lines(lines)
  local points = 0
  for i = 1, #the_ways do points = points + #the_ways[i] end
  console.print(string.format('map: the map has the shape of %s: %d of %d line(s), %d point(s)', name, #the_ways,
                              #lines, points))
end

local function a_zoom_for(lines, room_w, room_h)
  if lines == nil or #lines == 0 then return kSearchZoom end
  for zoom = kMaxZoom, kMinZoom, -1 do
    local min_x, max_x, min_y, max_y = nil, nil, nil, nil
    for n = 1, #lines do
      local points = lines[n]
      for i = 1, #points do
        local x, y = the_map:proj(points[i].lat, points[i].lon, zoom)
        if min_x == nil or x < min_x then min_x = x end
        if max_x == nil or x > max_x then max_x = x end
        if min_y == nil or y < min_y then min_y = y end
        if max_y == nil or y > max_y then max_y = y end
      end
    end
    local wide = (max_x - min_x) * kTile
    local tall = (max_y - min_y) * kTile
    if wide <= room_w * 80 // 100 and tall <= room_h * 80 // 100 then return zoom end
  end
  return kMinZoom
end

-- **The zoom of what the place takes up** (1.1.31): the four corners of the `boundingbox`, so a town opens whole and a
-- street at the size of a street (docs/30, docs/40).
local function a_zoom_for_box(box, room_w, room_h)
  if box == nil or room_w <= 0 or room_h <= 0 then return kSearchZoom end
  for zoom = kMaxZoom, kMinZoom, -1 do
    local x1, y1 = the_map:proj(box.north, box.west, zoom)
    local x2, y2 = the_map:proj(box.south, box.east, zoom)
    local wide = math.abs(x2 - x1) * kTile
    local tall = math.abs(y2 - y1) * kTile
    if wide <= room_w * 80 // 100 and tall <= room_h * 80 // 100 then return zoom end
  end
  return kMinZoom
end

-- **The shape has to be of the place chosen** (1.1.31): the service answers with the `way`s of the first street with that name **anywhere**
-- —choosing «Girona» took the map to Carrer de Girona in Barcelona—, and a shape more than a kilometre from the point is not this place
-- (docs/30, docs/40).
local kShapeNear = 1000

local function a_shape_of_the_place(lines, lat, lon)
  local at = { lat = lat, lon = lon }
  for n = 1, #lines do
    local points = lines[n]
    for i = 1, #points do
      if the_metres(points[i], at) <= kShapeNear then return true end
    end
  end
  return false
end

local function pick_result(one)
  if one == nil or one.lat == nil or one.lon == nil then return end
  hide_the_results()
  search_text = one.name
  if search_box ~= nil then
    search_box.text = search_text
    search_box.cursor = #search_text
  end
  view.follow = false
  view.lat, view.lon = one.lat, one.lon
  -- **The drop, at the exact place the search has found** (1.1.27): the drop of a map with its point on the place, so the person sees
  -- which corner of the street is the answer and not only a piece of paper that moved (the owner: *«mark the exact position when
  -- they ask for a concrete address… that inverted drop typical of maps»*).
  view.pin_lat, view.pin_lon = one.lat, one.lon
  -- **The first zoom is the one of what the result takes up, and the one of the shape corrects it afterwards** (1.1.31, docs/30, docs/40).
  local room = the_map and the_map:caps() or { width = wid, height = hei - kNoteH }
  set_zoom(a_zoom_for_box(one.box, room.width, room.height))
  -- **And the line of the street, asked for now and painted when it arrives** (docs/40): the zoom is then the one that fits the shape, because a
  -- street of four hundred metres does not fit at sixteen and a house does not need eighteen.
  ask_for_the_shape(one)
  if the_ways ~= nil and not a_shape_of_the_place(the_ways, one.lat, one.lon) then
    console.print(string.format('map: the shape the service gave for %s is somewhere else: the map marks the point and no street',
                                tostring(one.name)))
    the_ways = nil
  end
  if the_ways ~= nil then
    set_zoom(a_zoom_for(the_ways, room.width, room.height))
    local lat, lon, count = 0, 0, 0
    for n = 1, #the_ways do
      for i = 1, #the_ways[n] do
        lat = lat + the_ways[n][i].lat
        lon = lon + the_ways[n][i].lon
        count = count + 1
      end
    end
    if count > 0 then view.lat, view.lon = lat / count, lon / count end
  end
  view.dirty = true
  paint_now = true
  search_said = (one.where ~= '') and (one.name .. ', ' .. one.where) or one.name
  console.print('map: the map is at ' .. search_said)
  forget_the_taps()
  save_state()
end

-- **The shape of a place, asked for by its `osm_id`** (1.1.27): the `lookup` of the Nominatim gives back a single object with its `geojson`, and what
-- is wanted is the line of a street and the point of an address. **What does not fit is not drawn**: a `MultiPolygon` of forty-seven
-- kilobytes (a city) does not go into eight and what arrives cut is not a shape (docs/40, docs/70).
local function build_the_results()
  if results_list ~= nil then
    results_list:release()
    results_list = nil
  end
  if results == nil or #results == 0 then return end
  local boxes = the_boxes()
  local row = a_result_height()
  local list = ui.list(boxes.results.w, row * #results)
  if list == nil then return end
  list.row_height = row
  for i = 1, #results do
    local one = results[i]
    local entry = ui.list_entry(boxes.results.w, row)
    if entry ~= nil then
      entry.background = 15
      entry.separator = (i < #results)
      -- **A row that is a sentence and not a place** (1.1.22): what found nothing says it here, and it has no finger.
      if one.note ~= nil then
        local words = a_line(boxes.results.w - 20, ui.line_height(1) + 4, one.note, 2, 0)
        if words ~= nil then
          words:place(10, (row - ui.line_height(2)) // 2)
          entry:add(words)
        end
      else
        local name = a_line(boxes.results.w - 20, ui.line_height(2) + 4, one.name, 2, 0)
        if name ~= nil then
          name:place(10, 4)
          entry:add(name)
        end
        local where = a_line(boxes.results.w - 20, ui.line_height(1) + 4, one.where, 1, 4)
        if where ~= nil then
          where:place(10, 4 + ui.line_height(2) + 2)
          entry:add(where)
        end
        entry.on_click = function() pick_wanted = one end
      end
      list:add(entry)
    end
  end
  list:place(boxes.results.x, boxes.results.y)
  results_list = list
end

-- ------------------------------------------------------------------ the layers: the menu of the box on the right

-- **A menu of text with the layers there are** (1.1.31, the owner: *«with this button a contextual text menu comes out with the list of layers
-- available»*): the layer is the folder of the tiles, so the menu lists what there is on the card (docs/30, docs/40).
local kLooksWide = 168

local looks_box = nil       -- where the menu is, so the finger that falls in it does not move the map
local looks_list = nil      -- the controls of the menu, opened
local the_looks = nil       -- the names of the folders, when the menu is open

-- **The layers of the server and the folders of `tiles/`, which is what the menu has to show** (11/12): the styles of `map:layers()`
-- are always there —they have an address and a folder is made for them the first time one is chosen— and the folders that are on the
-- card are the ones earlier versions left behind, with their tone and their name (docs/30, docs/40, docs/70).
local function read_the_looks()
  local out, seen = {}, {}
  for i = 1, #the_styles do
    out[#out + 1] = the_styles[i].name
    seen[the_styles[i].name] = true
  end
  local root = fs.list(fs.data('tiles'))
  if root ~= nil then
    for i = 1, #root do
      local one = root[i]
      -- **A layer is a name and not a number**: the folders are a look (`ink`) or the old shape with no look (`15`, a zoom).
      if one.type == 'dir' and one.name ~= nil and one.name:match('^%a[%w_%-]*$') ~= nil and not seen[one.name] then
        out[#out + 1] = one.name
        seen[one.name] = true
      end
    end
  end
  if not seen[the_look] then out[#out + 1] = the_look end
  table.sort(out)
  return out
end

local function hide_the_looks()
  if looks_list ~= nil then
    looks_list:release()
    looks_list = nil
  end
  looks_box = nil
  the_looks = nil
  view.dirty = true
end

-- **Choosing a layer is changing the folder and nothing else**: the centre and the zoom do not move (docs/30, docs/45).
local function pick_the_look(name)
  if name == nil or name == '' then return end
  the_look = name
  hide_the_looks()
  view.dirty = true
  paint_now = true
  console.print('map: the tiles are read from the layer ' .. name)
  forget_the_taps()
  save_state()
end

local function show_the_looks()
  if looks_list ~= nil then
    hide_the_looks()
    return
  end
  local names = read_the_looks()
  -- **What the menu offers is said in the log** (11/12): a list of layers that a person cannot see and a page that says nothing
  -- about it are the same picture, and this line is what makes a test able to read it without a finger (docs/30, docs/85).
  console.print('map: the layers are ' .. table.concat(names, ', '))
  local boxes = the_boxes()
  local row = a_result_height()
  if row <= 0 then return end
  local list = ui.list(kLooksWide, row * #names)
  if list == nil then return end
  list.row_height = row
  for i = 1, #names do
    local name = names[i]
    local entry = ui.list_entry(kLooksWide, row)
    if entry ~= nil then
      entry.background = 15
      entry.separator = (i < #names)
      local words = a_line(kLooksWide - 20, ui.line_height(2) + 4, (name == the_look) and (name .. '  *') or name, 2, 0)
      if words ~= nil then
        words:place(10, (row - ui.line_height(2)) // 2)
        entry:add(words)
      end
      entry.on_click = function() pick_the_look(name) end
      list:add(entry)
    end
  end
  local x = boxes.layers.x + boxes.layers.w - kLooksWide
  if x < kMargin then x = kMargin end
  local y = boxes.layers.y + boxes.layers.h + 4
  list:place(x, y)
  looks_box = { x = x, y = y, w = kLooksWide, h = row * #names }
  looks_list = list
  the_looks = names
  view.dirty = true
end

-- **Asking the Nominatim** (1.1.22): one request and the page waits for it —a map held by a search for a moment is the price of
-- asking somebody else, and the strip says what is happening— (docs/30, docs/40, docs/70). **The clock of the service is kept here**:
-- two searches closer than a second are one search that waits, and a page that asked twice would be a page that the service refuses.
local function look_for(name)
  name = tostring(name or ''):match('^%s*(.-)%s*$') or ''
  if name == '' then
    hide_the_results()
    return
  end
  local now = sys.time_ms() or 0
  if last_search_ms ~= 0 then
    local wait = kSearchWaitMs - (now - last_search_ms)
    if wait > 0 then sys.delay(wait):await() end
  end
  last_search_ms = sys.time_ms() or 0
  -- **A new search erases the street and the drop of the previous one**: the mark answers the question that was asked, and a line of two
  -- searches back is a line that says something nobody has asked (1.1.27, docs/30).
  the_ways = nil
  view.pin_lat, view.pin_lon = nil, nil
  search_said = string.format('looking for "%s"', name)
  console.print('map: ' .. search_said)
  local url = string.format(kSearchServer, kSearchResults, enc(name))
  local ok, answer = pcall(function() return http.get(url, 16384, kSearchMs):await() end)
  local status = (ok and type(answer) == 'table') and (answer.status or 0) or 0
  if not ok then
    search_said = 'the search did not answer: ' .. the_reason(answer)
    results = { { note = 'the search did not answer: ' .. the_reason(answer) } }
  elseif status ~= 200 then
    search_said = string.format('the search said %d', status)
    results = { { note = string.format('the search said %d and no places', status) } }
  else
    results = read_the_answers(answer.body)
    if #results == 0 then
      search_said = string.format('no place is called "%s"', name)
      results = { { note = search_said } }
    else
      search_said = string.format('%d places for "%s"', #results, name)
    end
  end
  last_search_ms = sys.time_ms() or 0
  console.print('map: ' .. search_said)
  build_the_results()
  view.dirty = true
  -- **The answer is painted even if the keyboard is on top** (1.1.22): the pause of the page is for the idle refreshes —the strip,
  -- the tiles, the receiver— and not for what a person asked: without this the list arrived and nobody saw it, and a name that finds
  -- nothing said nothing at all (the owner: *«pressing enter on the keyboard or tapping the magnifier shows no results... if there are no results it has to
  -- say so»*).
  paint_now = true
  forget_the_taps()
end

-- **The search box, made once per page**: the text is the person's and comes back from where it was, and the 13 of the keyboard asks for the search on the
-- loop and not inside the hook (docs/30, docs/45).
local function build_the_search()
  local boxes = the_boxes()
  if search_box ~= nil then
    search_box:place(boxes.search.x, boxes.search.y)
    return
  end
  local box = ui.textbox(boxes.search.w, boxes.search.h)
  if box == nil then return end
  box.scale = 2
  -- **The edge is the capsule's and not the box's** (1.1.22): `framed = false` leaves the edge the colour of the paper, so the
  -- box is the paper inside the capsule and what is seen is a single shape (docs/30, docs/92).
  box.framed = false
  -- **The text before the hook**: what the app puts in it is not a key, and a page that is made again must not present itself half done.
  box.text = search_text
  box.cursor = #search_text
  box.on_change = function(self, text)
    search_text = text or ''
    -- **The page has to say what has been typed and clean** (docs/30): a box that does not present keeps the letters to itself.
    ui.present('gl16')
  end
  box.on_enter = function(self) search_wanted = self.text or '' end
  box:place(boxes.search.x, boxes.search.y)
  box.text = search_text
  box.cursor = #search_text
  box:invalidate()
  search_box = box
end

-- **The touches**: the boxes of the zoom and of following, and any other place of the map that puts the person back in the middle (docs/30, docs/90).
-- **And the header of the search is not the map's** (1.1.22): the touch of the box is the system's, the one of the list chooses an answer, and what
-- closes the drop-down does not press what was underneath (docs/30, docs/90).
local function over_the_search(x, y)
  local boxes = the_boxes()
  return inside(boxes.mark, x, y) or inside(boxes.search, x, y) or (results ~= nil and inside(boxes.results, x, y))
    -- **And the menu of the layers is the page's**: a finger that walks in it does not drag the map (docs/30).
    or (looks_box ~= nil and inside(looks_box, x, y))
end

-- **What is under the finger is said by the control** (1.1.30): the boxes of the corner, the lens, the capsule and the list are the map's
-- own geometry, so the page does not measure them again; what is of this page is what each of them means (docs/30, docs/90).
local function tap_at(x, y)
  if the_map == nil then return end
  -- **The menu of the layers is looked at before the map** (1.1.31): inside the menu there is a row and outside it closes it, and none of that reaches the
  -- map (docs/30, docs/90).
  if looks_box ~= nil then
    if inside(looks_box, x, y) then
      local row = a_result_height()
      if row > 0 and the_looks ~= nil then
        local n = math.floor((y - looks_box.y) / row) + 1
        if n >= 1 and n <= #the_looks then pick_the_look(the_looks[n]) end
      end
    else
      hide_the_looks()
    end
    return
  end
  local what = the_map:hit(x, y)
  if what == 'plus' then
    set_zoom(view.zoom + 1)
  elseif what == 'minus' then
    set_zoom(view.zoom - 1)
  elseif what == 'follow' then
    follow_the_sky()
  elseif what == 'gear' then
    -- **The gear opens the view of the cache**, and the loop opens it and not the gesture (1.1.31, docs/90).
    cache_wanted = true
  elseif what == 'layers' then
    show_the_looks()
  elseif what == 'lens' then
    -- **The lens asks for what is written in the box**: with the box empty the finger goes in, which is what a map does when the lens has nothing to
    -- look for (1.1.22).
    if search_text == '' then
      if search_box ~= nil then pcall(ui.focus, search_box) end
    else
      search_wanted = search_text
    end
  elseif what == 'search' then
    return
  elseif what == 'results' then
    -- **The row is also chosen by the page** (1.1.31): the finger that falls inside the list says which row it wants, and what is done with it is what the
    -- click of the control does (docs/30, docs/90).
    local row = a_result_height()
    local boxes = the_boxes()
    if results ~= nil and row > 0 then
      local n = math.floor((y - boxes.results.y) / row) + 1
      if n >= 1 and n <= #results and results[n].note == nil then pick_wanted = results[n] end
    end
  elseif results ~= nil then
    hide_the_results()
  else
    follow_the_sky()
  end
end

-- **A double tap is a destination** (1.0.10, and it is what the owner means by «a navigation app»): the point under the finger becomes the place
-- the person is going to, and a second double tap on that same mark lifts it. It is the gesture and not a menu because a map is a
-- surface: what you touch is where you go (docs/30, docs/90). **The place is said by the control** (1.1.30).
local function goal_at(x, y)
  if the_map == nil then return end
  local what, lat, lon = the_map:hit(x, y)
  if what ~= 'map' or lat == nil then return end
  -- **Where the destination that is already there is, if there is one**: touching it means taking it out, and touching anywhere else means changing it.
  if view.goal_lat ~= nil then
    local lat_now, lon_now = the_centre()
    local cx, cy = the_map:proj(lat_now, lon_now, view.zoom)
    local gx, gy = the_map:proj(view.goal_lat, view.goal_lon, view.zoom)
    local mark_x = math.floor((gx - cx) * kTile + (wid / 2) + 0.5)
    local mark_y = math.floor((gy - cy) * kTile + ((hei - kNoteH) / 2) + 0.5)
    local dx, dy = x - mark_x, y - mark_y
    if dx * dx + dy * dy <= 40 * 40 then
      view.goal_lat, view.goal_lon = nil, nil
      view.dirty = true
      return
    end
  end
  view.goal_lat, view.goal_lon = lat, lon
  view.dirty = true
end

local function read_the_gestures()
  if not caps.touch or touch == nil then return end
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'move' then
      -- **The path of the finger, frame by frame** (1.1.30), which this page does not read on the shared bus (`kFollowTheFinger`): the map
      -- moves with the `drag`, when the finger leaves (the owner: *«the user has no feedback until they take the finger out»*, docs/30).
      if kFollowTheFinger and not over_the_search(gesture.x or 0, gesture.y or 0) then
        pan(gesture.dx, gesture.dy)
        moved_on_the_map = true
      end
    elseif gesture.kind == 'drag' then
      -- **The end of the contact, which carries the whole path**: a page that has already followed every `move` must not apply it again, and one that
      -- has received none —a glass that only says the drag— moves it here (docs/30, docs/90).
      if not moved_on_the_map and not over_the_search(gesture.x or 0, gesture.y or 0) then
        pan(gesture.dx, gesture.dy)
      end
      moved_on_the_map = false
      if kFollowTheFinger then dragging_until = (sys.time_ms() or 0) + 300 end
    elseif gesture.kind == 'tap' then
      tap_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'double' then
      goal_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'pinch' then
      -- **The two fingers do the zoom, and when they have done it the count starts again** (1.1.28): `spread` is how much the fingers have opened or
      -- closed since the last read, and the gesture arrives every turn: what has been spent is discounted so the same
      -- forty pixels do not raise the map twice (docs/30, docs/90).
      local spread = (gesture.spread or 0) + pinch_left
      local step = 0
      while spread >= kPinchPx do
        step = step + 1
        spread = spread - kPinchPx
      end
      while spread <= -kPinchPx do
        step = step - 1
        spread = spread + kPinchPx
      end
      pinch_left = spread
      if step ~= 0 then
        set_zoom(view.zoom + step)
        -- **What the pinch does comes out in the log** (1.1.28): a gesture that nobody can see in a log is a gesture nobody can
        -- debug on a board, and a line per step of zoom is what a test can read (docs/30, docs/85).
        console.print(string.format('map: pinch %+d, zoom %d', step, view.zoom))
      end
    end
    gesture = touch.gesture()
  end
end

-- **The key of the board**: a tap puts the person back in the middle and a long press makes the map bigger, which is what a board with a
-- single button can offer (docs/30, docs/50).
function on_button(kind, held_ms, key)
  if kind == 'long' then
    set_zoom(view.zoom + 1)
  else
    follow_the_sky()
  end
end

-- ------------------------------------------------------------------ the page

-- **With the keyboard on top the page waits** (1.1.22, the owner: *«the bottom bar of the map app refreshes too often and it ANNOYS while
-- the keyboard is used»*): the system does not stop the app with the band, so it stops itself: neither strip nor map while typing.
local function the_band_is_up()
  if the_keys == nil then the_keys = ui.keyboard() end
  return the_keys ~= nil and the_keys:visible() == true
end

local function layout()
  local map_h = hei - kNoteH
  if the_map ~= nil then the_map:place(0, 0) end
  if strip_canvas ~= nil then strip_canvas:place(0, map_h) end
end

local function build()
  local c = ui.caps()
  wid, hei = c.width, c.height
  -- **The page says its size** (1.1.22): it is the first thing asked when a page does not shrink with the keyboard, and a
  -- line in the log is what makes a test able to measure it without guessing the drawing (docs/30, docs/85).
  console.print(string.format('map: the page is %dx%d', wid, hei))
  ui.clear(15)
  last_words = nil
  -- **The map is a control of the system** (1.1.30): before it was a canvas this page filled with tiles from Lua, and now the drawing
  -- —the tiles and everything that goes over them— is a C++ call (`kernel/mapview.cpp`, docs/30, docs/40, docs/90).
  the_map = ui.map(wid, hei - kNoteH)
  -- **The layers are known by the control** (12/12): the name, the address, the tone and the credit of the styles of the server come out of `map:layers()`, and
  -- the page only makes the menu out of them (docs/30, docs/40).
  if the_map ~= nil then the_styles = the_map:layers() or {} end
  strip_canvas = ui.canvas(wid, kNoteH)
  layout()
  -- **The header and the drop-down go over the map**: they are made after the canvases because a control is composed in the order in
  -- which it has been made, and what has to cover the drawing is made last (1.1.22, docs/30).
  build_the_search()
  build_the_results()
end

-- ------------------------------------------------------------------ the view of the cache: the gear

-- **What there is on the card and how it is emptied** (1.1.31, the owner: *«a button with a gear that leads to a new view with the option of purging
-- the whole cache of the map»*): counting and erasing is the same walk through the four levels of `tiles/<layer>/<z>/<x>/` (docs/30, docs/70).
local in_the_cache = false
local cache_controls = nil
-- **The anchor of the map that was there**: the cache of the memory is emptied through the door of the control, which survives the `release` (docs/70).
local the_cache_map = nil

-- **A walk through the tiles**: the count is what the page says and the erasing what the row does (docs/70).
local function walk_the_tiles(purge)
  local seen, removed = 0, 0
  local root = fs.list(fs.data('tiles'))
  if root == nil then return seen, removed end
  for i = 1, #root do
    local look = root[i]
    if look.type == 'dir' then
      local look_path = fs.data('tiles/' .. look.name)
      local zs = fs.list(look_path)
      if zs ~= nil then
        for j = 1, #zs do
          if zs[j].type == 'dir' then
            local z_path = look_path .. '/' .. zs[j].name
            local xs = fs.list(z_path)
            if xs ~= nil then
              for k = 1, #xs do
                if xs[k].type == 'dir' then
                  local x_path = z_path .. '/' .. xs[k].name
                  local files = fs.list(x_path)
                  if files ~= nil then
                    for n = 1, #files do
                      if files[n].type == 'file' then
                        seen = seen + 1
                        if purge and pcall(fs.remove, x_path .. '/' .. files[n].name) then removed = removed + 1 end
                      end
                    end
                  end
                end
              end
            end
          end
        end
      end
    end
  end
  return seen, removed
end

-- **The cache of the memory is said by the map that was there** (docs/30, docs/70).
local function the_memory_cache(forget)
  if the_cache_map == nil then return 0 end
  return the_cache_map:cache(forget) or 0
end

local function drop_the_cache_page()
  if cache_controls ~= nil then
    for i = 1, #cache_controls do cache_controls[i]:release() end
  end
  cache_controls = {}
end

-- **What the view says**: the tiles of the card, the ones of the cache, the row that erases and what has been done (docs/30, docs/90).
local function build_the_cache_page()
  drop_the_cache_page()
  ui.clear(15)
  local room = wid - 24
  local function a_row(text, scale, level, y)
    local one = a_line(room, ui.line_height(scale) + 6, text, scale, level)
    if one ~= nil then
      one:place(12, y)
      cache_controls[#cache_controls + 1] = one
    end
    return ui.line_height(scale) + 8
  end
  local y = 14
  -- **A thing a finger chooses is a list of one entry** (docs/30, docs/90): the row that purges and the one that goes back are the same piece
  -- and what tells them apart is what the click does.
  local function a_door(text, press)
    local row = a_result_height()
    if row <= 0 then return end
    local list = ui.list(room, row)
    if list == nil then return end
    list.row_height = row
    local entry = ui.list_entry(room, row)
    if entry ~= nil then
      entry.background = 15
      local words = a_line(room - 20, ui.line_height(2) + 4, text, 2, 0)
      if words ~= nil then
        words:place(10, (row - ui.line_height(2)) // 2)
        entry:add(words)
      end
      entry.on_click = press
      list:add(entry)
    end
    list:place(12, y)
    cache_controls[#cache_controls + 1] = list
    y = y + row + 8
  end
  y = y + a_row('The cache of the map', 2, 0, y)
  y = y + a_row(string.format('%d tile(s) on the card, %d of %d in the memory', cache_tiles, cache_slots, 30), 1, 0, y)
  y = y + 8
  a_door('Purge every tile on the card', function() purge_wanted = true end)
  if cache_said ~= '' then
    y = y + a_row(cache_said, 1, 0, y)
  end
  a_door('Back to the map', function() close_wanted = true end)
  a_row('A pinch or three taps also take you back.', 1, 4, hei - kNoteH)
end

-- **A view and not another page of the map** (docs/30): the map comes back as it was, and while the view lasts it draws nothing and downloads nothing.
local function open_the_cache_page()
  cache_said = ''
  the_cache_map = the_map
  cache_tiles = walk_the_tiles(false)
  cache_slots = the_memory_cache(false)
  app.view_push()
  in_the_cache = true
  -- **The pinch is the system's again**: here there is nothing to make bigger, and the gesture that closes a page is the one that has to come back (docs/30).
  if caps.touch then pcall(touch.pinch_close, true) end
  -- **The map leaves the glass and its anchor stays**, which is the door of the cache of the memory (docs/30, docs/70).
  if the_map ~= nil then the_map:release() end
  if strip_canvas ~= nil then strip_canvas:release() end
  if search_box ~= nil then search_box:release() end
  if results_list ~= nil then results_list:release() end
  hide_the_looks()
  the_map, strip_canvas, search_box, results_list = nil, nil, nil, nil
  build_the_cache_page()
  ui.present('gc16')
  forget_the_taps()
  console.print(string.format('map: the cache page, %d tile(s) on the card', cache_tiles))
  while in_the_cache do
    sys.delay(80):await()
    if purge_wanted then
      purge_wanted = false
      cache_said = 'purging the tiles of the card...'
      build_the_cache_page()
      ui.present('gl16')
      local seen, removed = walk_the_tiles(true)
      cache_tiles = seen - removed
      cache_slots = the_memory_cache(true)
      cache_said = string.format('%d tile(s) removed from the card, %d left', removed, cache_tiles)
      build_the_cache_page()
      ui.present('gl16')
      console.print(string.format('map: %d tile(s) purged, %d left on the card', removed, cache_tiles))
    end
    if close_wanted then
      close_wanted = false
      in_the_cache = false
    end
    -- **The gestures of this view are not the map's**: what the finger does here is the click of a row, which is the control's.
    if caps.touch and touch ~= nil then
      while touch.gesture() do end
    end
  end
  if caps.touch then pcall(touch.pinch_close, false) end
  drop_the_cache_page()
  ui.clear(15)
  the_cache_map = nil
  build()
  read_the_sky()
  paint_the_map()
  paint_the_strip()
  ui.present('gl16')
  was_typing = the_band_is_up()
  view.dirty = false
  console.print('map: back from the cache page')
end

-- **The gestures of the system have already taken the view down when `on_back` arrives**: here it is only said that it has ended (docs/30, docs/90).
function on_back(depth)
  if in_the_cache then
    console.print(string.format('map: the cache page is left, %d views left', depth))
    in_the_cache = false
  end
end

-- **The receiver is turned on when the page opens**: a map that has to wait for a person to open another app is not a map (docs/30,
-- docs/50). If the board does not have one, the page says it and the map moves with the finger.
if caps.gps then
  local ok, why = pcall(gps.on)
  if not ok then console.print('map: the receiver does not answer: ' .. tostring(why)) end
end

read_the_disk()
load_state()
build()
read_the_sky()
paint_the_map()
paint_the_strip()
ui.present('gl16')
save_state()

last_fix_ms = sys.time_ms() or 0
last_strip_ms = last_fix_ms

-- **The hooks are defined BEFORE the loop** (1.1.22): a `function on_resize` written after an endless loop is never defined, and a
-- page that does not answer the size is left with the height of the glass and the bottom rows under the band of the keyboard (the owner: *«the keyboard is
-- outside the view of the app. It cannot stay overlapped!!»*) (docs/30, docs/45, docs/90).
function on_resize(w, h)
  wid, hei = w, h
  -- **With the view of the cache open what is made again is the cache** (1.1.31): the map is not on the glass, and a `build` here would put
  -- it back on top of a page that is not the map (docs/30, docs/90).
  if in_the_cache then
    ui.clear(15)
    build_the_cache_page()
    ui.present('gl16')
    return
  end
  ui.clear(15)
  if the_map ~= nil then the_map:release() end
  if strip_canvas ~= nil then strip_canvas:release() end
  if search_box ~= nil then search_box:release() end
  if results_list ~= nil then results_list:release() end
  the_map, strip_canvas = nil, nil
  search_box, results_list = nil, nil
  build()
  read_the_sky()
  paint_the_map()
  paint_the_strip()
  ui.present('gl16')
  -- **And the page has just been painted whole** (1.1.22): the loop looked whether the band had just left and, believing it was still
  -- there, asked for **a second whole pass** right behind this one —two flashes in a row for having touched a key—. What was
  -- pending is already in this pass and the next turn does not go back to it.
  was_typing = the_band_is_up()
  view.dirty = false
end

function on_pause() save_state() end
function on_save() save_state() end
function on_close()
  save_state()
  -- **A board with no receiver has nothing to turn off** (1.0.10): the table does not exist on a board that does not look at the sky, and
  -- `gps.off` there is an index of a nil and not a call that refuses.
  if not caps.gps then return end
  -- **The module is not turned off if the system needs it**: with the switch of Settings on the clock believes the sky and the receiver has to
  -- stay on even if this page goes away (docs/30, docs/50).
  local ok, sync = pcall(cfg.gps_sync)
  if ok and sync == true then return end
  pcall(gps.off)
end

while true do
  sys.delay(60):await()
  local now = sys.time_ms() or 0

  -- **The search is done on its turn and not inside the hook of the box** (1.1.22): the hook only says which name has been asked for, and the network is
  -- asked from the loop, which is the place where a page can wait (docs/30, docs/45).
  if search_wanted ~= nil then
    local asked = search_wanted
    search_wanted = nil
    look_for(asked)
    last_strip_ms = 0
  end

  if pick_wanted ~= nil then
    local one = pick_wanted
    pick_wanted = nil
    pick_result(one)
  end

  -- **And what the search had said does not stay on the strip for ever** (docs/30, docs/85).
  if search_said ~= '' and now - last_search_ms > kSaidMs then search_said = '' end


  read_the_gestures()

  -- **The gear leaves the map and the loop goes away with the view** (1.1.31): it is done here, when the map has already received the finger, and the
  -- view has a loop of its own until the person comes back from it (docs/30, docs/90).
  if cache_wanted then
    cache_wanted = false
    open_the_cache_page()
  end

  if now - last_fix_ms >= kFixMs then
    last_fix_ms = now
    local was = the_fix
    read_the_sky()
    -- **The map follows the person but not at every step**: twenty-eight pixels is what makes walking not repaint the paper every second and
    -- the map not to fall behind in a car (docs/30, docs/85).
    if view.follow and the_fix ~= nil then
      local lat, lon = the_centre()
      local x1, y1 = the_map:proj(lat, lon, view.zoom)
      local x2, y2 = the_map:proj(the_fix.lat, the_fix.lon, view.zoom)
      if math.sqrt((x2 - x1) ^ 2 + (y2 - y1) ^ 2) * kTile >= kFollowPx then view.dirty = true end
      -- **And the centre stays where it was**: if the sky goes away, the map must not jump to Plaça de Catalunya; it stays where the person was (docs/30).
      view.lat, view.lon = the_fix.lat, the_fix.lon
    end
    -- **A position that arrives for the first time is a map that has to be made**: without this the page would stay saying «waiting for the sky» with the
    -- sky already on top (docs/30).
    if was == nil and the_fix ~= nil and view.follow then view.dirty = true end
  end

  -- **And meanwhile nothing is painted**: what was asked while the band was on top stays marked in `view.dirty` and comes out on the first
  -- turn afterwards, with a single pass (1.1.22).
  local typing = the_band_is_up()
  if was_typing and not typing then view.dirty = true end
  was_typing = typing
  local may_paint = (not typing) or paint_now
  paint_now = false
  -- **The finger has stopped**: what is on the glass is the fast pass and the drawing has to go back to its tone once (1.1.30, docs/50).
  if draft_on and now >= dragging_until then
    draft_on = false
    view.dirty = true
  end

  if view.dirty and may_paint then
    view.dirty = false
    -- **The finger that drags pays the fast pass and the one that looks gets a clean one** (1.1.30): the pass of a page (`gld16`) is the
    -- one that leaves the drawing at its tone, and while the map moves there is no tone to reach —what the person wants to see is that the paper moves—.
    -- **And the strip below is not touched while the finger walks**: two boxes that touch are a single one, and the whole page with the fast
    -- pass climbs like a clean one (the kernel does not dare a `du` of the whole glass): the strip is painted when the finger stops (docs/30, docs/50).
    -- **With `kFollowTheFinger` this never happens**: with no finger on top there is nothing half done, and the page is painted whole and clean.
    local dragging = kFollowTheFinger and now < dragging_until
    paint_the_map()
    if not dragging then
      local words_changed = paint_the_strip()
      if words_changed then strip_canvas:invalidate() end
    end
    -- **The clean pass at the end is `gl16` and not `gld16`** (1.1.30): the map that has followed the finger carries the ghost of the fast
    -- passes, and `gld16` leaves two sixteenths of what was there —the drawing was left with a trace of boxes—, so what
    -- cleans it is the whole pass, as this page did before the control (docs/30, docs/50).
    ui.present(dragging and 'du' or 'gl16')
    draft_on = dragging
    -- **The map is not saved at every step of the finger**: a write to the card for every frame of a finger is the disk working for nothing, and what
    -- has to be remembered is where the person left the map and not where it was halfway (docs/30, docs/70).
    if not dragging then save_state() end
  elseif not typing and now - last_strip_ms >= kStripMs then
    last_strip_ms = now
    local painted, clean = paint_the_strip()
    if painted then
      strip_canvas:invalidate()
      ui.present(clean and 'gl16' or 'gld16')
    end
  end

  -- **A turn of the queue, and the control does it** (12/12): the page says its view and reads the numbers of the band; the order, the ring,
  -- the disk and one tile of the network are the control's, so what is downloaded must not make the drawing the person
  -- looks at wait (docs/30, docs/40, docs/75).
  pump_the_tiles()

  -- **A tile that arrives does not repaint the page for every tile** (1.1.27, and it was seen with the search: a new view is twelve tiles and every
  -- one was a flash of the whole glass). The map is repainted **once per second at most**, and always when there is none left to
  -- download: the person sees the map fill up, and the panel suffers three or four passes instead of twelve (docs/30, docs/50, docs/90).
  -- **And the tile alone cannot be painted yet** (12/12, the owner: *«never redraw more than needed… the other two tiles blink too»*):
  -- the control composes the whole canvas —the line of the street, the drop and the mark go over the seams— and the damage that it
  -- leaves is the whole map, so this paint drags the tiles that were already there. What is needed is that the control leaves as
  -- damage only the box of each tile that has arrived **plus the boxes of the elements that move** (the mark, the drop, the street and the
  -- pin), which is what has not been done yet: painting only the tile left the line dotted and the old mark on the glass (measured on
  -- the emulator) (docs/30, docs/50, docs/85).
  if tiles_arrived and (now - last_tile_paint_ms >= kTilesPaintMs or map_pending == 0) then
    tiles_arrived = false
    last_tile_paint_ms = now
    -- **The control has already painted the tile when it has arrived** (1.1.64, the owner: *«I still see strange redraws»*): it painted that
    -- tile and the layers over it and left the box it owes as the damage, so what the page has to do is tell the glass that
    -- it paints —and not ask for the whole map, which was what painted again the eleven tiles that were already there— (docs/30, docs/85).
    if not view.dirty then ui.present('gl16') end
  end

  -- **A step of the collector per turn**: every tile that arrives leaves ten kilobytes of answer and strings behind, and a step per turn
  -- keeps the peak flat instead of letting it climb until the collector has to take a big bite (docs/30, docs/75).
  if sys.gc ~= nil then sys.gc('step') end
end
