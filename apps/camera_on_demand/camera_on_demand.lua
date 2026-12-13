-- camera_on_demand: **the TimerCamera-F, which takes pictures for whoever asks and says so on the network** (1.1.0).
--
-- The owner: *«a lua app that connects to the wifi, mounts an AP with a webserver and mdns announcing it is a camera (that other
-- lunokOS devices will be able to capture and catalogue) with the same name used in bluetooth. Do not add support for bluetooth
-- on this board.»* And then: *«when I said WiFI AP I meant wifi STA (connected to a wifi)»* and *«we will make the AP too.... but
-- not now»*. So this is **a station**: the board enters the home network, listens there on 443 and announces itself as the
-- camera it is (docs/47).
--
-- **The big work is not here**: the web server, the key, the seven paths inside (`/take_picture/`, `/status/`, `/stream/`,
-- `/control/`…), the mDNS and the sensor are carried by the kernel, and this app is the one that decides **with which name, with which key and towards
-- which network**. A JPEG of a hundred kilobytes does not go through this file even once (docs/47, docs/75).
--
-- **No page and no `state` session, and it is a decision** (docs/45 § 5 bis): this board has no glass, so there is
-- no control, no tab and no place where a person could have left the ring. What **does** have to survive a reboot is
-- the key, and that is why it lives in `fs.data` and not in `state` (docs/30, docs/70).
--
--   run camera_on_demand          the camera, with the key it already has (or a new one the first time)
--   the URL and the key come out on the console at start
local function say(text) console.print('camera: ' .. tostring(text)) end

local function why_of(reason)
  if type(reason) == 'table' then return reason.message or reason.code or 'it did not say why' end
  return tostring(reason)
end

-- **The code is what says what has happened** (0.1.3): the network promises arrive with a `message` that is always the same
-- («the network did not come up»), and what distinguishes a bad key from a timeout is the `code` (`E_NONET`,
-- `E_TIMEOUT`). What is read on the console is the code, with the message beside it (docs/30, docs/50).
local function code_of(reason)
  if type(reason) == 'table' then
    if reason.code ~= nil and reason.message ~= nil then return reason.code .. ' (' .. reason.message .. ')' end
    return reason.code or reason.message or 'it did not say why'
  end
  return tostring(reason)
end

-- **A board with no camera says so and that is that**: there is nothing to publish, and the `needs` of the manifest already refuses it before
-- arriving here on a board that does not have it (docs/30, docs/47).
if sys.caps().camera ~= true or camera == nil then
  say('this board has no camera')
  return
end
if web == nil or mdns == nil then
  say('this build serves no pages or announces nothing: it needs net_web and net_mdns')
  return
end

-- **The name is the board's and is not invented**: `sys.name()` is the same one the Bluetooth keyboard uses (`lunokOS-A1B2`,
-- from the last two bytes of the eFuse), and that is why this board and its keyboard are called the same even if this one has none
-- (docs/47).
local the_name = sys.name()

-- **The key**: thirty-two bytes from the chip's generator in base64url —forty-three characters—, kept in `fs.data` so that the URL
-- another board has noted down keeps working after a reboot (docs/47, docs/70).
local kKeyFile = 'key'
local kKeyBytes = 32

local function the_key()
  -- The ground of the app has to be made before writing into it: a board that starts anew has no directory (docs/70).
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
  local path = fs.data(kKeyFile)
  local kept = fs.read(path)
  if type(kept) == 'string' then
    -- The file may end with a line break from when a person wrote it by hand; what counts is the characters.
    kept = kept:gsub('%s+$', '')
    if #kept >= 40 then return kept end
  end
  local fresh = crypto.b64(crypto.random(kKeyBytes), { url = true, pad = false })
  -- **`fs.write` returns the number of bytes and not `true`** (1.2.0, and it was the hole through which the key was not kept): comparing it
  -- with `true` was saying «it could not be kept» with the forty-three characters already on the disk, which is what the owner saw
  -- in the emulator. The check is the same as the one of the camera client (`cameras`, docs/47), and not a second way of
  -- saying the same thing (docs/30, docs/70).
  local written, why = fs.write(path, fresh)
  if type(written) ~= 'number' or written <= 0 then
    say('the key could not be kept: ' .. why_of(why) .. ' (it will be a new one next time)')
  else
    say('a new key was made and kept')
  end
  return fresh
end

-- **Port 443**, which is the HTTPS one: the certificate is the board's —self-signed and made at the first start— and its fingerprint
-- comes out here so that a person can compare it the first time (docs/47).
local kPort = 443
-- **The service it announces itself with**: the same name that is said on the network and the one another board looks for to catalogue it. The
-- key **is not in it and will not be** (docs/47).
local kService = '_lunokcam'

local key = the_key()

-- **The network**: the one the board already has kept (the one of the provisioning or the one the `wifi` app noted down). If it does not come up, it is tried
-- again with a growing wait, because a camera plugged in a corner has to end up saying where it is by itself (docs/47).
local function connect()
  -- **The wifi key of the panel** (1.0.19): the buttons of the bar are fuses and an app with no administrator only
  -- asks; this one asks the administrator for it because **a camera plugged in a corner has nobody to open the door for it**, and
  -- what it does is open it itself and say so on the console (docs/30, docs/40, docs/47).
  if cfg.wifi() ~= true then
    local ok, why = cfg.wifi(true)
    if ok ~= true then
      say('the wifi key could not be opened: ' .. why_of(why))
      return false
    end
    say('the wifi key was off and it is on now')
  end
  local wait = 5000
  -- **A board with no network stored says so before spending two and a half minutes** (0.1.3): the walk over the list of a board that
  -- has none cannot end well, and what the person needs is the command, not five attempts. It is the case of a board whose memory
  -- has been erased when flashing it (docs/47, docs/50).
  if net.provisioned() ~= true then
    say('this board has no network stored: give it one with `wifi add <name> <key>` (or the wifi app) and it will come up by itself')
  end
  for attempt = 1, 5 do
    if net.status() ~= 'up' then
      -- **`connect_stored` returns a promise and it has to be waited for** (0.1.3, and it is what left this board with no network): here there
      -- was `local ok, why = net.connect_stored(wait)`, which waits for nothing —`ok` was the promise and not the result, so the
      -- comparison with `true` always failed and the reason was always `nil`—, and on top of that it left a promise hanging in the slot of the
      -- network of the app, which is a single slot (docs/30 §promeses). With `await` inside the `pcall`, as in `cameras`: an error arrives as
      -- a throw and the second answer is the real reason (`E_NONET`, `E_TIMEOUT`, `E_UNSUPPORTED`…) (docs/30, docs/50).
      local ok, why = pcall(function() return net.connect_stored(wait):await() end)
      if ok ~= true then
        say('the network did not come up (' .. tostring(attempt) .. '): ' .. code_of(why))
        sys.delay(wait):await()
        wait = wait * 2
      end
    end
    if net.status() == 'up' then return true end
    sys.delay(200):await()
  end
  return net.status() == 'up'
end

if not connect() then
  say('there is no network: nothing to announce and nobody to answer')
  return
end

-- **The server, after the network and not before** (1.1.3): the certificate is made at the first start and carries **the address of the
-- board** in the list of names; if the server starts before the wifi is up, the certificate is made with no address and
-- `https://192.168.x.y/` stays as a name mismatch for ever. On top of that, a 443 listening with no network serves nobody.
-- And where the key is kept: if a person does `/rotate_key/`, the kernel has to write the new key into the same file this app
-- reads it from, or the next reboot would bring the old one back (docs/47).
-- **The sensor, opened early and before anything** (1.1.6, docs/47): the driver asks the internal RAM for a contiguous DMA buffer, and
-- the TLS of a visit leaves the heap in pieces. Opening it here, with the heap whole, is what the manufacturer does in his own
-- firmware (it opens the camera before the wifi). If it fails it is said and it goes on: the service answers `/status/` and will try it again.
local opened, why_not = camera.begin({})
if opened then
  say('the sensor is open at ' .. tostring(camera.status().size) .. ', quality ' .. tostring(camera.status().quality))
else
  say('the sensor does not open: ' .. why_of(why_not))
end

local server, refused = web.start({ port = kPort, key = key, path = fs.data(kKeyFile) })
if server == nil then
  say('the server did not start: ' .. why_of(refused))
  return
end

local address = net.ip() or '?'
mdns.start(the_name)
-- **And the fingerprint of the certificate, which is what makes it possible to pin it** (1.1.7, docs/47): what travels in a TXT is read by the whole
-- network, and a fingerprint is public —what can never go in it is the key—. With this, another board that finds this camera can
-- compare the certificate it is given with the one this one says it is, and pin it, instead of skipping the check.
mdns.service(kService, '_tcp', kPort, {
  kind = 'camera',
  name = the_name,
  board = sys.board,
  ver = sys.version,
  tls = '1',
  path = '/take_picture/',
  shot = tostring(camera.status().size),
  cert = server.fingerprint or '',
})

-- **The key and the URL, on the console** (the owner: *«When the app starts it has to show the key that has to be used in the url»*): this board
-- has no screen and the console is the only way to read them (docs/47).
say('name   ' .. the_name .. '.local')
say('ip     ' .. tostring(address))
say('key    ' .. key)
say('url    https://' .. the_name .. '.local/take_picture/?key=' .. key)
if server.fingerprint ~= nil and server.fingerprint ~= '' then say('cert   ' .. server.fingerprint) end
say('the camera sleeps after ' .. tostring(camera.status().idle_ms // 1000) ..
    ' s without being asked (change it with `cfg camera idle [0|30|60|120|300]`, 0 is never)')

-- **The end, when the app goes away**: the server, the announcement and the sensor. A board that leaves with the camera on is a 270 mAh
-- cell emptying itself in a drawer (docs/47, docs/75).
function on_close()
  web.stop()
  mdns.stop()
  camera.sleep()
end

-- **The loop**: the turn of the app is what answers the routes the app itself has taken (`web.route`), and the sensor falls asleep by itself
-- when nobody has asked for it for a while. A hundred milliseconds is fine enough for a page and costs the cell nothing (docs/47).
while true do
  web.poll()
  sys.delay(100):await()
end
