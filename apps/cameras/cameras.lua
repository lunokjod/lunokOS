-- cameras: the cameras of this house and their pictures (1.1.7).
--
-- **This app invents no protocol**: the camera of this system announces itself over mDNS as `_lunokcam._tcp` and publishes its
-- picture at `/take_picture/` with the key in the URL (docs/47). What this does is find them, say their names and **show what
-- they see**, which is the only thing a person wants to do with a camera.
--
-- **The certificate of the camera is self-signed and the connection goes encrypted without validating it** (1.2.5, docs/30, docs/47): the camera
-- makes its own certificate at the first start and no authority backs it, which means the client **cannot check its origin**. What
-- can be done, and is what is done, is **encrypting**: `insecure` leaves the session encrypted with the certificate the server
-- gives —the key of the URL and the picture do not travel in the clear— and what cannot be stated is that the server is who it says it is. Pinning it
-- for real would ask for the PEM before talking to it, and that means either a clear port on the camera or accepting it blindly: neither
-- of the two is better than encryption alone. The fingerprint that the camera announces over mDNS is still shown, so that a person
-- can compare it with the one on the console of the camera.
--
--   run cameras        the list of cameras, and a touch to look into one
--
-- **The key is given by the person** (the camera prints it on the console when it starts): it is asked once per camera, it is kept in
-- `fs.data` and it never comes out again. And the picture is **downloaded to a file** and painted from there, which is what makes a JPEG of a hundred
-- kilobytes pass through nobody's heap (docs/30, docs/75).

local view = ui.caps()

-- A step of the face is eleven pixels of line with the bold face of the disk and seven with the table of the flash, so the
-- sizes are asked in pixels and the face answers with the steps it has (docs/30).
local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end

  local scale = math.floor(line_px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end

  return scale
end

local kSmall = scale_for(30)
local kBody = scale_for(40)
local kMargin = 20
local kRow = ui.line_height(kBody) + 20
local kButton = ui.line_height(kBody) + 20
local kGap = 12
local kNoteWidth = 240 -- the column of the right: the address of the camera, in the small face
-- **The mode of the pages is the cheap one and not the pretty one** (0.3.5, and it is what made the `Task watchdog` come out on the board): a whole
-- page in sixteen greys (`gl16`, the default mode of `ui.present()`) is seconds of waveform on this glass —the two wires
-- of epdiy turn at the highest priority and the IDLE task of the two cores does not run while it lasts— and the list and the page of a camera
-- are black letters on white, which need no grey at all. `du` is the mode that `settings`, `files` and the clock use for
-- the same reason: what changes is a row and not a photograph (docs/30, docs/50, docs/95).
local kCheapMode = 'du'
-- **The picture does want the greys, and `gl16` and that is all**: `gc16` is the cleanest pass and the most expensive of all, and what it wins over
-- `gl16` in a JPEG is not seen at fifteen centimetres (docs/30, docs/47).
local kPictureMode = 'gl16'

local function line(scale)
  return scale * ui.line_height(1)
end

-- ------------------------------------------------------------------ what the page has

local found = {}      -- the last find: {name, host, port, txt}
local manual = {}     -- the ones given by hand: `run cameras 192.168.1.41`
local known = {}      -- the notebook: the ones already seen some time, with the name, the address and (apart) the key
local open_name = nil -- the camera on the glass, or nil for the list
local hint = ''       -- what just happened, on the line under the list
local hint_label = nil
local screen = nil
local pending = nil   -- the work a press leaves for the loop
local type_key = ''   -- the key being typed
local showing = nil   -- the path of the picture on the glass, or nil
local picture_box = {x = 0, y = 0, w = 0, h = 0}

-- ============================================================== the shape of the view (`state`, docs/30)

-- **Only which camera was on the glass** (docs/30, docs/45 § 5 bis): the list is of the network —another pass and it may be another
-- one— and what the person left is **which camera the picture was being looked at from**. The name and not the index: the order of the network
-- is nobody's.
local kStateBytes = 256
local kLayout = 'v1'
local state_block = nil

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
  if block == nil then return false end
  block:clear()
  block:write(0, kLayout .. '\nopen=' .. (open_name or ''))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return false end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local first = true
  for one in body:gmatch('[^\n]+') do
    if first then
      first = false
      if one ~= kLayout then return false end
    else
      local key, value = one:match('^([%w_]+)=(.*)$')
      if key == 'open' and value ~= nil and value ~= '' then open_name = value end
    end
  end
  return not first
end

-- ------------------------------------------------------------------------ the house helpers

local build
local build_list
local build_camera
local look_around
local show_picture
local take_picture
local open_camera

local function say(text)
  hint = text or ''
  if hint_label ~= nil then hint_label.text = hint end
  if hint ~= '' then console.print('cameras: ' .. hint) end
end

local function make_label(width, text, scale, align, valign)
  local label = ui.label(width, line(scale) + 6)
  if label == nil then return nil end

  label.text = text or ''
  label.scale = scale
  label.align = align or 'left'
  label.valign = valign or 'middle'
  label.color = 0
  label.background = 15
  return label
end

local function a_button(parent, width, height, text, on_click)
  local button = ui.button(width, height)
  if button == nil then return nil end

  button.background = 15
  button.border = 0
  button.scale = kBody
  button.title = text or ''
  button.on_click = on_click
  parent:add(button)
  return button
end

local function a_page()
  ui.clear(15)
  local page = ui.panel(view.width, view.height, 'vertical')
  if page == nil then
    console.print('cameras: there is no room for the page')
    return nil
  end
  page.padding = kMargin
  page.gap = kGap
  page:place(0, 0)
  return page
end

local function give_back()
  if screen ~= nil then
    screen:release()
    screen = nil
  end
  hint_label = nil
end

-- ------------------------------------------------------------------------ the small data

-- **What is kept of each camera, by its name**: the key the person has written, the certificate that was pinned and the last
-- picture. They are three files of this app and they live in `/data/cameras/` (docs/70).
local function data_file(name, ext)
  return fs.data(name .. '.' .. ext)
end

-- **A door that refuses returns a table and not an exception** (docs/30): `code` and `message` are what a person can read,
-- and `tostring` of a table is a memory address that says nothing.
local function why_of(reason)
  if type(reason) == 'table' then
    local code = tostring(reason.code or 'E_?')
    if reason.message ~= nil and tostring(reason.message) ~= '' then return code .. ': ' .. tostring(reason.message) end
    return code
  end
  return tostring(reason)
end

local function read_text(path)
  local kept = fs.read(path)
  if type(kept) ~= 'string' or kept == '' then return nil end
  return (kept:gsub('%s+$', ''))
end

-- **`fs.write` returns the number of bytes and not `true`** (1.2.0, and it was the hole through which the keys did not stay): comparing it with
-- `true` made every write look failed —the file was written and the app said «it could not be kept» and stopped—, which
-- means that a key written by hand never reached the disk. What counts is that the number is the one of the string that was given (docs/30).
local function write_text(path, text)
  local wrote, why = fs.write(path, text)
  if type(wrote) ~= 'number' or wrote <= 0 then
    say('it could not be kept: ' .. why_of(why))
    return false
  end
  return true
end

-- The TXT of a find is `kind=camera;name=…;cert=…`, and what counts is the name and not the position (docs/30).
local function field_of(txt, wanted)
  if type(txt) ~= 'string' then return nil end
  for pair in txt:gmatch('[^;]+') do
    local key, value = pair:match('^([^=]+)=(.*)$')
    if key == wanted then return value end
  end
  return nil
end

-- **And the notebook of the ones already seen** (1.2.0, the owner: *«keep the mdns name and the key, so the next time we see the camera
-- no key is needed»*): one line per camera with `name`, `host` and `port`, in `known.txt`. It serves two things the name alone does not do:
--   · the camera **appears in the list even if mDNS does not answer** at that moment, which is what happens the day the
--     multicast is down;
--   · and **the name and the address are the same camera**. A camera given by hand is called `192.168.1.41` and the same one, over mDNS, is called
--     `lunokos-5346`: whoever writes the key once does not have to write it for every name the camera presents itself with. The key is looked for
--     by the name **and by the address** (docs/47, docs/70).
local function known_file() return fs.data('known.txt') end

local function read_known()
  local kept = fs.read(known_file())
  known = {}
  if type(kept) ~= 'string' then return end
  for line in kept:gmatch('[^\n]+') do
    local name, host, port, tls = line:match('^([^\t]*)\t([^\t]*)\t(%d+)\t([01])$')
    if name ~= nil and name ~= '' and host ~= nil and host ~= '' then
      -- **A name without a domain is asked as `.local`** (0.3.4): the mDNS of the camera gives the host **without** the `.local`, and the
      -- notebook of an earlier version kept that name as it was. `getaddrinfo` with `lunokos-5346` and that is all returns `202` —it is not
      -- any name the resolver knows how to look for— and the picture never arrives (`E_HTTP: could not open the page`): what is asked
      -- is the whole mDNS name, which is what the camera announces (docs/47, docs/50).
      if not host:find('%.', 1) then host = host .. '.local' end
      known[#known + 1] = {
        name = name,
        host = host,
        port = tonumber(port) or 443,
        -- **The encryption is kept with the camera** (1.2.0): one that does not encrypt has to go on without encrypting when it comes back from the notebook, and
        -- before, `tls=1` was always written there, which means that one given with `http://` was asked again over HTTPS and there was no
        -- way of getting it right (docs/47).
        txt = 'kind=camera;tls=' .. tls .. ';path=/take_picture/;shot=vga',
      }
    end
  end
end

-- **Remembering one** (and not repeating it): the whole notebook is written, which is eight lines and costs nothing.
-- **The notebook keeps where the camera is and not what it is called** (0.3.4): `host` used to be the mDNS name, and a name is only resolved while
-- mDNS answers —precisely the day the notebook is useful is the day it does not answer—. What is written there is the address that has come
-- with the answer when there is one, and the name only when there has been no address at all (docs/47, docs/70).
local function where_to_keep(one)
  if one.address ~= nil and one.address ~= '' then return one.address end
  return one.host
end

local function remember(one)
  if one == nil or one.name == nil or one.name == '' or one.host == nil or one.host == '' then return end
  one = { name = one.name, host = where_to_keep(one), port = one.port, txt = one.txt, address = one.address }
  local secure = (field_of(one.txt, 'tls') ~= '0') and '1' or '0'
  local function write_it()
    local out = {}
    for j = 1, #known do
      out[#out + 1] = string.format('%s\t%s\t%d\t%s', known[j].name, known[j].host, known[j].port,
                                    (field_of(known[j].txt, 'tls') ~= '0') and '1' or '0')
    end
    write_text(known_file(), table.concat(out, '\n') .. '\n')
  end
  for i = 1, #known do
    if known[i].name == one.name or known[i].host == one.host then
      -- **The name is not changed** (1.2.0): if the camera was already in the notebook with the mDNS name and now it arrives with the address, what
      -- is updated is where it is and how it talks there, not what it is called. Changing it would leave the key hanging from a name that is no longer there.
      if known[i].name == nil or known[i].name == '' then known[i].name = one.name end
      known[i].host = one.host
      known[i].port = one.port or 443
      known[i].txt = 'kind=camera;tls=' .. secure .. ';path=/take_picture/;shot=' ..
                       (field_of(one.txt, 'shot') or 'vga')
      write_it()
      return
    end
  end
  known[#known + 1] = { name = one.name, host = one.host, port = one.port or 443,
                        txt = 'kind=camera;tls=' .. secure .. ';path=/take_picture/;shot=' ..
                              (field_of(one.txt, 'shot') or 'vga') }
  write_it()
end

-- **The key of a camera, by the name or by the address**: the second half of what makes two names a single camera.
local function the_key_for(one)
  if one == nil then return nil end
  local kept = read_text(data_file(one.name, 'key'))
  if kept ~= nil and kept ~= '' then return kept end
  -- **Also by the name of the address**: a key written while the camera was only a number is called `192.168.1.41.key`, and the same
  -- camera over mDNS is called `lunokos-5346`. Without this line, having written the key once was of no use for the pretty name.
  if one.host ~= nil and one.host ~= one.name then
    local by_host = read_text(data_file(one.host, 'key'))
    if by_host ~= nil and by_host ~= '' then return by_host end
  end
  for i = 1, #known do
    if known[i].host == one.host or known[i].name == one.name then
      local other = read_text(data_file(known[i].name, 'key'))
      if other ~= nil and other ~= '' then return other end
      if known[i].host ~= nil then
        local twin = read_text(data_file(known[i].host, 'key'))
        if twin ~= nil and twin ~= '' then return twin end
      end
    end
  end
  return nil
end

-- **A camera given by hand** (docs/47): mDNS is the pretty path and it does not always arrive —a network with the multicast down, a
-- camera in another subnet—, and an address a person writes is a camera that can be looked at all the same.
local function the_camera(name)
  for i = 1, #found do
    if found[i].name == name then return found[i] end
  end
  for i = 1, #manual do
    if manual[i].name == name then return manual[i] end
  end
  for i = 1, #known do
    if known[i].name == name then return known[i] end
  end
  return nil
end

-- **A camera is one row, not one per name it has presented itself with** (1.2.0): first what mDNS answers —which is the
-- good and fresh name—, then what has been given by hand, and at the end the notebook. An entry of the notebook with the same address as a
-- found one is not repeated, and one given by hand that mDNS has also found is not either.
local function every_camera()
  local all = {}
  local seen_name = {}
  local seen_host = {}
  local function add(one)
    if one == nil or one.name == nil then return end
    if seen_name[one.name] or (one.host ~= nil and seen_host[one.host]) then return end
    seen_name[one.name] = true
    if one.host ~= nil then seen_host[one.host] = true end
    all[#all + 1] = one
  end
  for i = 1, #found do add(found[i]) end
  for i = 1, #manual do add(manual[i]) end
  for i = 1, #known do add(known[i]) end
  return all
end

local function short_fingerprint(print)
  if type(print) ~= 'string' or print == '' then return '' end
  -- The first six pairs and the last two: enough to see that it is another one and not to compare it whole, which is what
  -- is done with the one of the console of the camera.
  local groups = {}
  for one in print:gmatch('[^:]+') do groups[#groups + 1] = one end
  if #groups <= 5 then return print end
  return table.concat(groups, ':', 1, 2) .. ':..:' .. groups[#groups]
end

-- ------------------------------------------------------------------------ the network

-- **The network, the one the board already has** (docs/30, docs/50): the wifi key of the panel is opened if needed —a camera is looked at with the
-- radio in hand— and it connects to the saved network. What is said is what the person has to know if it does not come up.
local function the_network()
  if net.status() == 'up' then return true end
  if cfg.wifi() ~= true then
    local ok, why = cfg.wifi(true)
    if ok ~= true then
      say('the wifi key could not be opened: ' .. tostring(why))
      return false
    end
  end
  local ok, why = pcall(function() return net.connect_stored(25000):await() end)
  if not ok then
    say('the network did not come up: ' .. tostring(why))
    return false
  end
  if net.status() ~= 'up' then
    say('the network did not come up')
    return false
  end
  return true
end

-- **Forgetting the key of a camera** (1.2.4): it erases the file of the key and that is all — the certificate is public and the picture is a picture; what
-- is forgotten is the secret. **Both possible names are erased** (the one of the camera and the one of its address), because if not the key
-- would come back by the way of the other name, which is exactly half of what makes a camera a single camera. The
-- camera stays in the notebook: what has been forgotten is the key, not the camera.
local function forget_the_key(one)
  if one == nil or one.name == nil then return false end
  local gone = false
  for _, name in ipairs({ one.name, one.host or '' }) do
    if name ~= '' then
      local where = data_file(name, 'key')
      if fs.stat(where) ~= nil then
        pcall(fs.remove, where)
        if fs.stat(where) == nil then
          gone = true
          console.print('cameras: the key is forgotten at ' .. where)
        else
          console.print('cameras: the key could not be removed at ' .. where)
        end
      end
    end
  end
  type_key = ''
  return gone
end

-- ------------------------------------------------------------------------ the picture

-- **Where the camera is spoken to**: the address that has come with the answer of mDNS, if there is one, and the name if not. The name alone is missing
-- the `.local` that the resolver needs, and the address is always an address (docs/30, docs/47).
local function where_it_is(one)
  if one == nil then return '' end
  if one.address ~= nil and one.address ~= '' then return one.address end
  return one.host or ''
end

-- **A picture, to a file** (docs/30, docs/47): the URL carries the key, the answer is a JPEG and what paints it is the kernel from
-- the disk. None of that goes through the heap of Lua.
local function fetch_picture(one)
  local key = the_key_for(one) or type_key
  if key == nil or key == '' then return nil, 'this camera needs its key' end

  -- **The contract is the one of `camera_on_demand` and no other** (1.2.5): the camera listens on 443 with `web.start` and its own
  -- app prints `https://<name>.local/take_picture/?key=<key>`. In other words: **always HTTPS**, the path of the TXT (`path`) and the
  -- key in the query. Nothing more.
  --
  -- **The certificate of the camera is self-signed and the client cannot check its origin** —the board itself makes it at the first
  -- start— which means the connection is made **encrypted and without validating the certificate** (`insecure`): the key and the picture do not travel
  -- in the clear, which is what this TLS has to give, and what cannot be stated is that the server is who it says it is. To pin it for
  -- real the PEM would be needed, and to have the PEM a clear port or accepting it blindly would be needed: the two things are worse than
  -- encryption alone, and that is why they are not there (docs/30, docs/47).
  -- **And nothing more than the key** (0.3.2): the URL is the one the camera prints on the console when it starts, `?key=<key>` and that is all. The
  -- size **is not asked from here**: `size=` makes the server close the sensor and open it again at the size asked for, which
  -- means the client was changing its size at every picture and the camera could be left without a sensor half way (500 `E_CAMERA`). The size
  -- is the camera's and she says it in the TXT (`shot=svga`), which is what the row shows (docs/30, docs/47).
  local secure = field_of(one.txt, 'tls') ~= '0'
  local route = field_of(one.txt, 'path') or '/take_picture/'
  -- **What is said when it fails, without the key** (0.3.4): a picture that does not arrive is `E_HTTP` and that is all, and with two cameras in the notebook and
  -- an old address —a camera that has changed IP, or an mDNS that has not answered— what is missing is knowing **where** it was called. The whole URL
  -- carries the key and does not go to the console; what goes there is the scheme, the address and the port (docs/30, docs/47).
  local where = (secure and 'https://' or 'http://') .. where_it_is(one) .. ':' .. tostring(one.port or 443)
  local url = where .. route .. '?key=' .. key
  local to = data_file(one.name, 'jpg')
  local ok, answer = pcall(function()
    return http.download(url, to, { ms = 30000, insecure = secure }):await()
  end)
  if not ok then return nil, 'the picture did not come from ' .. where .. ': ' .. why_of(answer) end
  if type(answer) ~= 'table' then return nil, 'the picture did not come from ' .. where end
  if answer.status == 401 then return nil, 'the camera says the key is not this one' end
  if answer.status ~= 200 then return nil, 'the camera at ' .. where .. ' answered ' .. tostring(answer.status) end
  return to, nil
end

-- ------------------------------------------------------------------------ the list

local function add_camera(the_list, one, index)
  local width = view.width - 2 * kMargin

  local row = ui.list_entry(width, kRow)
  if row == nil then return nil end

  local shot = field_of(one.txt, 'shot') or '?'
  -- What the row says on the right: the size of the picture and, if the camera publishes it, its short fingerprint —which is what allows
  -- comparing it with what comes out of the console of the camera when somebody wants to check that it is theirs (docs/47).
  local note_text = shot
  local print = field_of(one.txt, 'cert')
  if print ~= nil and print ~= '' then note_text = shot .. '  ' .. short_fingerprint(print) end
  -- **The right column is the one of what is inside** (docs/30): an address like `192.168.1.41` cannot be left cut by a
  -- column reserved for a fingerprint that this camera does not have yet.
  local note_w = math.min(kNoteWidth, ui.text_width(note_text, kSmall) + 16)

  local shown = (one.name ~= nil and one.name ~= '') and one.name or '(no name)'
  local name = make_label(width - note_w - 24, shown, kBody, 'left', 'middle')
  if name ~= nil then
    name:place(12, 2)
    row:add(name)
  end

  -- What the camera says of itself: the size of the picture and the fingerprint, short. A camera without a pinned certificate is not an
  -- error: it is one that has not been looked at yet.
  local note = make_label(note_w, note_text, kSmall, 'right', 'middle')
  if note ~= nil then
    note:place(width - note_w - 12, 2)
    row:add(note)
  end

  -- **The row opens the page of the camera** (1.2.4, and it is what makes the button to forget the key pressable): before, a
  -- camera with a key went straight to the picture and its page was never seen, which means that all there is inside —taking
  -- a picture, forgetting the key, coming back— was invisible. One touch more and everything is where it is seen (docs/30, docs/45).
  row.on_click = function()
    pending = function() open_camera(one.name) end
  end
  the_list:add(row)
  return row
end

build_list = function()
  give_back()
  open_name = nil
  showing = nil
  save_state()

  local page = a_page()
  if page == nil then return end

  local heading = make_label(view.width - 2 * kMargin, 'The cameras', kBody, 'left', 'top')
  if heading ~= nil then page:add(heading) end

  local said = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
  if said ~= nil then
    page:add(said)
    hint_label = said
  end

  a_button(page, view.width - 2 * kMargin, kButton, 'Look for cameras', function() pending = look_around end)

  local all = every_camera()
  if #all == 0 then
    local none = make_label(view.width - 2 * kMargin, 'Nobody yet: press Look.', kSmall, 'left', 'top')
    if none ~= nil then page:add(none) end
  else
    local the_list = ui.list(view.width - 2 * kMargin, kRow)
    if the_list == nil then
      console.print('cameras: there is no room for the list')
    else
      the_list.weight = 1
      the_list.row_height = kRow
      page:add(the_list)
      local first = nil
      for i = 1, #all do
        local row = add_camera(the_list, all[i], i)
        if row ~= nil and first == nil then first = row end
      end
      if first ~= nil then ui.focus(first) end
    end
  end

  screen = page
  ui.present(kCheapMode)
end

-- ------------------------------------------------------------------------ one camera

-- **The picture, whole and scaled to what fits** (docs/30): the frame is what the page leaves at the top and the foot at the bottom, and the image
-- goes in without deforming. The canvas is the system's and the image is decoded from the file.
local function paint_picture()
  local info = ui.image_info(showing)
  if info == nil or info.width == nil or info.height == nil or info.width <= 0 or info.height <= 0 then
    say('the picture cannot be read')
    showing = nil
    build_camera()
    return
  end

  local box_w = view.width - 2 * kMargin
  local box_h = view.height - 3 * kRow - 2 * kGap
  if box_h < 64 then box_h = 64 end

  local scale = math.min(box_w / info.width, box_h / info.height)
  local draw_w = math.max(1, math.floor(info.width * scale))
  local draw_h = math.max(1, math.floor(info.height * scale))
  picture_box.w = draw_w
  picture_box.h = draw_h
  picture_box.x = math.floor((view.width - draw_w) / 2)
  picture_box.y = math.floor(kRow + 2 * kGap + (box_h - draw_h) / 2)

  -- **In the view and not in a canvas** (docs/30): the image viewer of the system does the same, and a canvas of the size of the glass
  -- would be another block of pixels for an image that already has its own.
  local ok, why = ui.image(picture_box.x, picture_box.y, showing, draw_w, draw_h, kPictureMode)
  if ok ~= true then
    say('the picture cannot be painted: ' .. tostring(why))
  end
  console.print(string.format('cameras: %s is %dx%d, drawn %dx%d at %d,%d', showing, info.width, info.height, draw_w,
                              draw_h, picture_box.x, picture_box.y))
end

-- **Going in is pushing a view, and asking for the band is another thing** (docs/30, like the wifi): the band of the keyboard changes the
-- size of the glass and the system makes the page again; asking for it in that rebuild would be telling it that the glass has changed one
-- more time. `entering_camera` is true only in the first pass and `asking_band` governs the `band:show`.
local entering_camera = false
local asking_band = true

local function the_keyboard()
  local ok, band = pcall(ui.keyboard)
  if ok then return band end
  return nil
end

-- **Leaving the page of a camera is a single thing** (docs/30, and it is what the wifi does): hiding the band of the keyboard that the
-- page had asked for, lowering the view that had been pushed and stopping saying that there is a camera open.
local function leave_camera()
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  open_name = nil
  showing = nil
  type_key = ''
  save_state()
  app.view_pop()
  build_list()
end

build_camera = function()
  give_back()
  local one = the_camera(open_name)
  if one == nil then
    open_name = nil
    build_list()
    return
  end

  local page = a_page()
  if page == nil then return end

  -- **With the keyboard up the glass is half** (1.2.1, and it is what left the owner with no button at all): the band of the keyboard takes the
  -- bottom half, and a page made for the whole glass leaves the button to take the picture **under the band**, which means the only
  -- thing that could be pressed was Back. What is done is looking at the height there is and, if it is short, taking the title and the line of
  -- what has happened away —which at this moment say nothing the box does not say— and leaving the box and the two buttons (docs/30, docs/90).
  local compact = view.height < (kRow * 5)

  local key = the_key_for(one)
  if not compact then
    local heading = make_label(view.width - 2 * kMargin, one.name, kBody, 'left', 'top')
    if heading ~= nil then page:add(heading) end

    local said = make_label(view.width - 2 * kMargin, hint, kSmall, 'left', 'top')
    if said ~= nil then
      page:add(said)
      hint_label = said
    end
  end

  page.gap = kGap / 2

  -- **The key, if it does not have one**: the camera prints it on the console when it starts and it is asked once. The box does not hide it —a key
  -- of forty-three characters written wrong is seen or never seen— but it does not shout about it either: what stays kept is what
  -- there is when the button is pressed (docs/30, docs/47).
  local box = nil
  if key == nil then
    if not compact then
      -- **The caption has to fit whole** (0.3.1): «The key of this camera (it is on its console)» was cut in the middle of a word, and
      -- half a sentence says nothing. What is kept and how it is written is already said by the button (docs/30).
      local caption = make_label(view.width - 2 * kMargin, 'The key of this camera', kSmall, 'left', 'top')
      if caption ~= nil then page:add(caption) end
    end
    box = ui.textbox(view.width - 2 * kMargin, kRow)
    if box ~= nil then
      box.text = type_key
      box.on_change = function(self) type_key = self.text or '' end
      page:add(box)
    end
  else
    -- **No characters the font does not have** (1.2.3, and it is what was seen as a mangled key): the fat dots `•` and
    -- the ellipsis are not in the face of this system, and on the page they came out as boxes or scribbles. What is said is
    -- something the font knows how to write: that the key is there and how many letters it has, which is what a person needs to know (docs/30).
    local kept = make_label(view.width - 2 * kMargin, string.format('the key is kept (%d characters)', #key), kSmall,
                             'left', 'top')
    if kept ~= nil then page:add(kept) end
  end

  -- **The button says what it really does** when the key is missing: keeping it and taking the picture is a single action for whoever has it in hand.
  -- **And what has been written is read from the box here and not from the copy** (1.2.1, and it is what made the key not be kept):
  -- `on_change` does not arrive at every key —a box fires it when it feels like it—, which means the copy could be empty with forty-three
  -- characters written inside. The control is the one that knows what is there; it is asked itself (docs/30).
  -- **With the glass low the buttons are thinner** (1.2.4): with the band of the keyboard up there are three buttons to fit, and
  -- three thick ones plus the box do not fit. The letter is the same; what is cut is the air around it.
  local button_height = compact and (line(kBody) + 8) or kButton

  local word = (key == nil) and 'Save the key' or 'Take a picture'
  a_button(page, view.width - 2 * kMargin, button_height, word, function()
    if box ~= nil then type_key = box.text or type_key end
    pending = function() take_picture(one.name) end
  end)
  -- **The button to forget it is only there when there is one**: a button that can do nothing is a thing that is pressed to see what happens.
  if key ~= nil then
    a_button(page, view.width - 2 * kMargin, button_height, 'Forget the key', function()
      forget_the_key(one)
      -- **And the page is made again**: the box of the key has to be there again, which is what says that it has been forgotten for real.
      build_camera()
    end)
  end
  a_button(page, view.width - 2 * kMargin, button_height, 'Back to the cameras', leave_camera)

  screen = page

  -- **The box that is written has the ring and the keyboard** (docs/30): the band goes up because there is a box that takes keys, and it is told
  -- to the one that writes. Without this the page asked for a key there was no way of writing.
  if box ~= nil then
    ui.focus(box)
    local band = the_keyboard()
    if band ~= nil then
      band.target = box
      if asking_band then band:show('alpha') end
    end
  end

  if entering_camera then
    app.view_push()
    entering_camera = false
  end
  ui.present(kCheapMode)
end

-- **Opening the page of a camera**: the name that is opened, the view pushed and the page made. It is the path of the touch of the row and the one of
-- `show_picture` when the key is missing.
open_camera = function(name)
  local one = the_camera(name)
  if one == nil then
    say('that camera is not on the list any more')
    build()
    return
  end
  open_name = name
  showing = nil
  type_key = ''
  save_state()
  entering_camera = true
  say('')
  build()
end

build = function()
  if open_name ~= nil and showing == nil then
    build_camera()
  elseif showing ~= nil then
    -- **The picture, alone on the glass** (docs/30, docs/50): what is painted is the image and a line, and the touch asks for another one.
    give_back()
    ui.clear(15)
    ui.title(open_name or 'Cameras')
    paint_picture()
    local foot = 'tap: another picture'
    local scale = kSmall
    local at = math.floor((view.width - ui.text_width(foot, scale)) / 2)
    ui.text(at, view.height - ui.line_height(scale) - 6, foot, scale, 0, 'gld16')
    ui.present(kPictureMode)
  else
    build_list()
  end
end

-- ------------------------------------------------------------------------ the work

look_around = function()
  say('looking for cameras')
  if hint_label ~= nil then ui.present(kCheapMode) end

  if not the_network() then
    build()
    return
  end

  -- **A door that says no returns `nil` and the reason, not an exception** (docs/30): `pcall` gives true all the same and what has to
  -- be read is the second answer. Before, a refusal of mDNS was seen as a house with no cameras, which is a very different thing.
  local ok, list, refused = pcall(function() return mdns.find('_lunokcam', '_tcp', 2000) end)
  if not ok then
    say('the question did not go out: ' .. why_of(list))
    build()
    return
  end
  if type(list) ~= 'table' then
    say('the mDNS question was refused: ' .. why_of(refused))
    build()
    return
  end

  found = list
  for i = 1, #found do
    console.print(string.format('cameras: %s at %s:%d (%s)', tostring(found[i].name), tostring(found[i].host),
                                tonumber(found[i].port) or 0, tostring(found[i].txt)))
  end
  if #found == 0 then
    say('there is no camera answering (or give one: run cameras <ip>)')
  else
    say(tostring(#found) .. ' camera(s)')
  end
  build()
end

show_picture = function(name)
  local one = the_camera(name)
  if one == nil then
    say('that camera is not on the list any more')
    build()
    return
  end

  local key = the_key_for(one) or type_key
  if key == nil or key == '' then
    -- Without a key nothing is asked: what is done is asking for it, which is a page the person knows how to read.
    open_name = name
    type_key = ''
    save_state()
    say('this camera needs its key')
    entering_camera = true
    build()
    return
  end

  open_name = name
  say('taking a picture')
  if hint_label ~= nil then ui.present(kCheapMode) end

  local path, why = fetch_picture(one)
  if path == nil then
    showing = nil
    say(why or 'the picture did not come')
    save_state()
    build()
    return
  end

  showing = path
  remember(one)
  say('')
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  save_state()
  build()
end

take_picture = function(name)
  local one = the_camera(name)
  if one == nil then
    say('that camera is not on the list any more')
    build()
    return
  end

  -- **What has been written is kept before anything else**: a key that is not kept is a key that has to be written again (docs/47).
  local typed = (type_key:gsub('%s+$', ''))
  if typed ~= '' then
    local where = data_file(one.name, 'key')
    if not write_text(where, typed) then return end
    -- **It is said where it has stayed, on the console** (1.2.1): a key nobody knows whether it has been kept is a key that is written again, and
    -- this line is what makes it possible to check with `fs.read` instead of guessing. It goes to the log and not to the line of
    -- the page because that one is replaced at once by the «taking a picture» (docs/30, docs/47).
    console.print('cameras: the key is kept at ' .. where)
    type_key = ''
  end
  -- **And the camera is remembered with its name and its address** (1.2.0): it is what makes the next time it appears over mDNS
  -- with another name —or it does not appear and you want it in the list— the key already be there (docs/47, docs/70).
  remember(one)

  say('taking a picture')
  if hint_label ~= nil then ui.present(kCheapMode) end

  local path, why = fetch_picture(one)
  if path == nil then
    showing = nil
    say(why or 'the picture did not come')
    build()
    return
  end

  showing = path
  say('')
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  save_state()
  build()
end

-- **A view that changes size is made again**: the band of the keyboard takes the bottom half of the glass and gives it back when it goes, and the
-- system says so here (docs/30, docs/90). Without this the page stayed with the old height and the buttons under the band.
local resizing = false

function on_resize(width, height)
  if width == nil or height == nil then return end
  view = { width = width, height = height }
  if resizing then return end
  resizing = true
  asking_band = false
  entering_camera = false
  console.print(string.format('cameras: the glass is %dx%d, the page built again', width, height))
  if open_name ~= nil and showing == nil then
    build_camera()
  elseif showing ~= nil then
    build()
  else
    build_list()
  end
  asking_band = true
  resizing = false
end

-- **The pinch from big to small brings the list back** (docs/30): the system has already lowered the view, which means that here only
-- the page below is put back.
function on_back(depth)
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  open_name = nil
  showing = nil
  type_key = ''
  console.print(string.format('cameras: back by the gesture, %d views left', depth or 0))
  build_list()
end

-- ------------------------------------------------------------------------ the start

-- **The ground of the app has to be made before writing into it** (docs/70): a board that starts anew has no directory, and the
-- first `fs.write` of a key would fall for a folder that is not there.
do
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
end

-- **`run cameras <address>`**: a camera that is given by hand, with 443 and the usual path (docs/47).
do
  local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
  if asked ~= '' and not asked:find('^/') then
    -- `https://` or `http://` in front say whether it speaks encrypted; without a scheme, the camera of this house is encrypted (docs/47).
    local scheme, rest = asked:match('^(https?)://(.+)$')
    local secure = (scheme == nil) or (scheme == 'https')
    if rest == nil then rest = asked end
    local host, port = rest:match('^([^:/]+):?(%d*)$')
    if host ~= nil and host ~= '' then
      manual[1] = {
        name = host,
        host = host,
        port = (port ~= nil and port ~= '') and tonumber(port) or (secure and 443 or 80),
        txt = 'kind=camera;tls=' .. (secure and '1' or '0') .. ';path=/take_picture/;shot=vga',
      }
      console.print('cameras: given by hand: ' .. host)
    end
  end
end

read_known()

local restored = load_state()
if restored and open_name ~= nil then
  -- The camera that was on the glass comes back if it is still there; if not, the list (docs/30).
  local path = data_file(open_name, 'jpg')
  if fs.stat(path) ~= nil then showing = path end
end

build()

function on_pause()
  save_state()
end
function on_save()
  save_state()
end
function on_close()
  local band = the_keyboard()
  if band ~= nil then band:hide() end
  save_state()
end

-- **The loop**: the turn of the app is the one that answers the touches. What a press leaves done is long work —a page, a
-- picture— and it is done here because a page that waits inside an `on_click` is a page that cannot be painted (docs/30).
while true do
  if pending ~= nil then
    local work = pending
    pending = nil
    local ok, why = pcall(work)
    if not ok then console.print('cameras: the work failed: ' .. tostring(why)) end
  end

  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'tap' or gesture.kind == 'long' then
      if showing ~= nil then
        -- The title carries back and the rest of the picture asks for another one.
        if gesture.y <= kRow then
          console.print('cameras: back to the list')
          showing = nil
          open_name = nil
          save_state()
          build_list()
        else
          console.print('cameras: another picture')
          pending = function() take_picture(open_name) end
        end
      end
    end
    gesture = touch.gesture()
  end

  ui.present(kCheapMode)
  sys.delay(60):await()
end
