# 47 · The camera and its web service (1.1.18)

*The TimerCamera-F, which takes photos for whoever asks and says so on the network.* This document is the whole contract: **what is
turned on, which key comes out, which path answers what, what each error number means and how another lunokOS finds it**. The code is in
`lib/hal_esp32/src/esp32_{web,mdns,camera}.cpp` (the hardware), `lib/kernel/src/{web,camera,mdns}.cpp` (the policy) and
`apps/camera_on_demand/` (the app) — docs/30 has the Lua tables and docs/50 the HAL.

## 1 · What the app does, in order

1. **It looks whether it has a camera.** `sys.caps().camera` and the `camera` table; a board that does not have one says so and ends, and the manifest's
   `needs` refuses it beforehand. **The capability is declared by the board** (`kCapCamera` in `lib/hal_timercam`): the sensor is soldered and the
   driver is in the build, and a board that does not declare it refuses itself with `needs camera and this board has not got it`.
2. **The name.** `sys.name()` → `lunokOS-A1B2`, **the same one the Bluetooth keyboard uses** and with no Bluetooth in between: it comes
   from the last two bytes of the chip's eFuse (`hal::the_board_name`, docs/50).
3. **The key.** `fs.data('key')`; if it is not there, `crypto.random(32)` → `crypto.b64(..., {url = true, pad = false})` →
   **43 characters** and it is saved. The key **survives a restart** so that the URL another board has pointed at keeps serving.
4. **The network.** The wifi key of the panel (the firewall) is opened if it was closed —the app is `admin` for that— and it connects with
   `net.connect_stored():await()`. If it does not come up, it tries again with growing waits (5 s, 10, 20…). **The promise is waited for
   for real** (0.1.3): `net.connect_stored()` without `:await()` connects nothing and what it returns is not the result —the app said
   `the network did not come up (1): nil` forever—, and the errors of a promise arrive as a throw, so they go inside
   a `pcall` and the code (`E_NONET`, `E_TIMEOUT`) is what is read in the console (docs/30). And **a board with no stored network
   says it before spending two and a half minutes** in attempts: `wifi add <name> <key>` once and the camera comes up by itself.
4 bis. **And the board boots this app and not another** (1.1.22): the build environment compiles `-DLUNOK_HOME_APP="camera_on_demand"` **and**
   `-DLUNOK_HOME_FIXED=1`, so the build's name rules over the memory (`cfg/home` is not read) and `cfg home` refuses the
   change. A camera hung in a corner has nobody to write a command to it, and this board had booted at the prompt with the
   memory of a previous life (docs/30, docs/40).
5. **The server.** `web.start{port = 443, key = <the key>}` → HTTPS with the board's certificate.
6. **The announcement.** `mdns.start(name)` and `mdns.service('_lunokcam', '_tcp', 443, {...})`.
7. **Through the console**: the name, the IP (`net.ip()`), **the key**, the whole URL and the certificate's fingerprint. This board has no
   screen and the console is the only way to read them.
8. **The loop**: `web.poll()` every 100 ms (the routes the app has taken) and the sensor falls asleep by itself.

```
$ run camera_on_demand
camera: name   lunokOS-C53A.local
camera: ip     192.168.1.42
camera: key    pW7DkW6l4X5IScQD_otM1wd0XoBo3giVSrh2VlWmiK4
camera: url    https://lunokOS-C53A.local/take_picture/?key=pW7DkW6l4X5IScQD_otM1wd0XoBo3giVSrh2VlWmiK4
camera: cert   3A:0F:…
```

## 2 · The two halves of the service

| Where | What there is | It runs in |
|---|---|---|
| `hal::IWebServer` (`esp_https_server`) | the connection, the certificate, sending in spans | the **server task** |
| `kernel::web` | the key, the bad attempts, the paths inside, the counters | the server task |
| `kernel::web` (pumped) | the routes **the app** has taken | the **app's turn** |

**The photo never goes through Lua.** `/take_picture/` is answered by the kernel inside the server task with the PSRAM frame
sent in spans and given back to the driver at once: a string of one hundred kilobytes in an app's heap is the hole that killed Paint
with the capture of a drawing (docs/75).

**The app's routes** (`web.route('GET', '/mine', fn)`) are answered with the **pumped** mode: the server leaves the request parked and
waits for two seconds; the app's turn calls `web.poll()`, which calls the Lua function and returns the response. If the app does not turn, **503**.
It is the price of not calling Lua from two tasks at the same time.

## 3 · The key

- **Thirty-two bytes** from the chip's generator, in **base64url without `=`** → 43 characters of `[A-Za-z0-9_-]`. Normal base64
  carries `+` and `/`, which inside a query break (`+` is a space) — that is why `crypto.b64` has the URL alphabet by default.
- **It travels in the URL**: `?key=…` and nowhere else. **There is no header at all** (`X-Lunok-Key` or another one): `hal::WebRequest` does not
  carry them, and `kernel::web` reads the *query* and nothing else, so a key that arrives in a header does not count and the
  response is `401 E_KEY`. The `/` page saves it in the browser's `localStorage` when it is reached with `?key=`, which is what
  makes it not have to be written on every photo (further down).
- **The comparison is in constant time**: what is measured is not how long a bad key takes but the one that looks like the good one.
- **Three bad attempts from the same client and the port is closed for ten seconds for it** → `429`. Two table entries are enough:
  a house is not a server and what this stops is a guessing game.
- **`/rotate_key/`** makes a new one, saves it where the app said (`web.start{... , path = ...}`, which the app passes as
  `fs.data('key')`) and prints it through the console. **The old one stops serving instantly** and the new one survives the restart: the kernel
  resolves the path through the system's VFS and writes it to the volume it belongs to (docs/70).
- **The key is never announced through mDNS**: what travels in a TXT is read by anyone on the network. **Both** doors refuse it
  (`kernel::mdns` and the HAL).

## 4 · The endpoints

All of them carry `key`. All of them answer `application/json` with `{"error": "E_…", "message": "…"}` when something goes wrong.

### `GET /`

**The page to use it from a browser** (1.1.8). It is not a status line: it carries the board's name and IP, the photo, the
buttons to **take a photo** and to **see it live** (the MJPEG of `/stream/`), the size, the quality, the flash, the mirror and the
turn, and the whole table of the sensor below. **The key stays in the browser** (`localStorage`) when it is reached with `?key=…`, and the
page takes the first photo by itself.

The page is a string of the build and **does not go through any response cushion**: what is copied is the pointer and the length, so
four kilobytes of page do not cost a single byte of RAM (docs/75). And if anybody wonders why the browser complained:
`CONFIG_HTTPD_MAX_REQ_HDR_LEN` was **512 bytes**, and a real request —`User-Agent`, `Accept`, `Accept-Language`,
`Accept-Encoding`, `Cookie`— does not fit in it: the server answered **`431`** to the `/favicon.ico` that the browser asks for straight after.
Now it is **2048**.

The controls page (HTML+JS of the firmware, ~1,2 KB): a field for the key (saved in `localStorage`), a button that loads
`/take_picture/` in an `<img>` and the board's state in text. It serves to check the camera with a browser and nothing else.

### `GET /status/`

What the board knows about itself.

```json
{"name":"lunokOS-C53A","board":"m5-timer-camera-f","version":"1.1.0","uptime_ms":32882,
 "wifi":{"ssid":"casa","rssi":-52,"ip":"192.168.1.42"},
 "camera":{"ready":true,"sensor":"OV3660","size":"svga","quality":12,"pictures":3,"asleep":false,
           "width":800,"height":600},
 "web":{"port":443,"tls":true,"requests":9,"pictures":3,"refused":1,"timeouts":0,"bytes_out":27104,
        "fingerprint":"3A:0F:…"}}
```

`asleep` is true when the sensor has fallen asleep for inactivity: the first photo after that takes as long as it takes to open.
`refused` counts the bad keys and `timeouts` the app's routes that have not answered.

### `GET /take_picture/`

A photo. **`image/jpeg`**, with `Content-Disposition: inline; filename="picture.jpg"` and `X-Capture-Ms` with how long it took.

| Parameter | Values | By default |
|---|---|---|
| `size` | `qqvga` (160×120), `qvga` (320×240), `vga` (640×480), `svga` (800×600), `xga` (1024×768), `uxga` (1600×1200) | the one it already has |
| `quality` | `0`–`63`, **lower is better and bigger** | 12 |
| `flash` | `0` or `1`: the board's LED while the photo is taken | 0 |

A change of `size` **opens the sensor again** (the driver does not change it without giving it back the buffers) and the next photo comes out with the
new size. A second request while one is open does not wait: **`409 E_BUSY`**, because the sensor has a single DVP path.

**And that is why a client does not ask for `size`** (0.3.2): asking for it means making it close and open the sensor again on every photo, and a sensor
that is reopened halfway is a `500 E_CAMERA` that the camera had no problem at all giving. The size is the camera's, and the client
reads the one it announces in the TXT (`shot=svga`); the `cameras` app does `?key=…` and nothing else.

### `GET /stream/`

MJPEG: `multipart/x-mixed-replace; boundary=lunokframe`, one part per frame.

| Parameter | Values | By default |
|---|---|---|
| `seconds` | `1`–`300` | 15 |
| `fps` | `1`–`10` | 5 |
| `size`, `quality` | as in `/take_picture/` | the board's |

The connection is closed by the client, or by the ceiling of seconds. **While it lasts, the camera does not fall asleep** and the app has to be in the foreground (the
pumped mode is not there, but the sensor is). With `curl`: `curl -s "https://…/stream/?key=…&seconds=5" -o out.mjpeg`.

### `GET /control/`

Reads or writes the sensor's knobs. Each **field of the query** that is a knob is written; the one that is not is
refused with its name (`400 E_PARAM`). `reset=1` puts all the values back in their place. The response is **always the whole table**,
which is what a page draws again.

**The table is a single one** (`hal/camera.cpp`, `camera_knob_range`): the same one `camera.set` uses in Lua.

| Name | Range | What it is |
|---|---|---|
| `quality` | 0–63 | the JPEG compression (lower, better) |
| `brightness` | −2–2 | the light |
| `contrast` | −2–2 | the contrast |
| `saturation` | −2–2 | the colour |
| `sharpness` | −2–2 | the sharpness |
| `denoise` | 0–4 | the noise removal |
| `special_effect` | 0–6 | none, negative, grey, red, green, blue, sepia |
| `wb_mode` | 0–4 | automatic white, sun, cloud, office, house |
| `awb`, `awb_gain` | 0–1 | the white balance and its gain |
| `aec`, `aec2` | 0–1 | the automatic exposure |
| `ae_level` | −2–2 | the level of the exposure |
| `aec_value` | 0–1200 | the exposure by hand (with `aec` at 0) |
| `agc`, `agc_gain` | 0–1 / 0–30 | the automatic gain |
| `gainceiling` | 0–6 | the ceiling of the gain (2×…128×) |
| `bpc`, `wpc` | 0–1 | the black and white points |
| `raw_gma`, `lenc` | 0–1 | the gamma and lens correction |
| `hmirror`, `vflip` | 0–1 | the mirror and the turn |
| `dcw` | 0–1 | the window crop |
| `colorbar` | 0–1 | the chip's colour bars, to test the path |

The ranges are the ones the driver accepts, and **the last word is the sensor's**: `camera_set` answers no if the chip refuses the
number, and then the response is `400 E_CAMERA` with the name of the knob.

### `POST /rotate_key/`

New key. Response `{"key": "…", "url": "https://name.local/take_picture/?key=…"}` and the key through the console.

### `POST /reboot/`

`202 {"reboot": true}` and the board restarts half a second later (the response comes out before).

### `GET /favicon.ico` → `204`. Any other path → `404 E_PATH`.

### The error numbers

| Code | `error` | It means |
|---|---|---|
| 400 | `E_PARAM` | a parameter that is not what it has to be (a size, a range, a name that is no knob) |
| 401 | `E_KEY` | the key is not there or is not this board's |
| 404 | `E_PATH` | there is no page on that path |
| 405 | `E_METHOD` | the path is there and the method is not (a photo is a GET, a new key is a POST) |
| 409 | `E_BUSY` | **another request has the frame** (only that) |
| 503 | `E_NOFRAME` | the sensor has not given a frame in five seconds, **with whatever the HAL has seen inside** |
| 429 | `E_TOO_MANY` | three bad keys from this client: ten seconds |
| 500 | `E_CAMERA` | the sensor has not opened or has refused the number |
| 500 | `E_WEB` | the new key could not be made |
| 503 | `E_APP` | a page of the app and its turn has not arrived in time |

## 5 · The certificate and port 80

- **The certificate is the board's**: an **EC P-256** made with mbedTLS on the **first boot** (`/cfg/web.crt` and `/cfg/web.key` on
  disk), with the board's name in `CN` and in `SAN`, `CA:TRUE` of depth zero and a `key_usage` of signing and of signing certificates.
  Ten years of life, and enough for a house device. **It carries no `ext_key_usage`**: mbedTLS wants it as an OID in DER and not as the text `serverAuth`, and an extension written with
  the text leaves a certificate that may not parse —that is, a server that does not start— for something the `key_usage` already says.
- **It carries a serial number**, and that is not a detail: `mbedtls_x509write_crt_der` **does not force** putting one and, if there is none, it writes
  an `INTEGER` of **zero length**, which **is not valid DER**. The browser, faced with a badly written certificate, gives
  `SEC_ERROR_BAD_DER` (`nssBadCert`) and **does not even offer the button to accept the risk**: it looks like it does not want to let you through and what
  happens is that the certificate is broken. It is what 1.1.0 showed and what 1.1.1 fixes: eight bytes of the chip's entropy
  with the first bit at zero (a positive integer, RFC 5280 §4.1.2.2).
- **It is a CA of itself** (`CA:TRUE`, depth zero) and the `key_usage` is signing **and signing certificates**, which is what
  `openssl req -x509` does. A self-signed one that declares itself only a server is a certificate the browser does not even let you add to the
  trust list, because it cannot sign what it itself is.
- **The `SAN` carries the board's name, the name with `.local` and its address**: the browser compares what is in the bar with
  the `SAN`, so `https://lunokOS-XXXX.local/` with a certificate that only says `lunokOS-XXXX` **does not match**, and
  `https://192.168.x.y/` with one that carries no address does not either. The address can change with the router's DHCP and the names are there
  anyway. **That is why the app raises the server *after* the network**: the certificate is made on the first boot and, if it were made
  before the wifi, it would be left without an address for evermore.
- **A certificate that is not the one this version writes is made again by itself**: on boot the one on the disk is read and, if it
  lacks **the serial**, **`CA:TRUE`** or **the `.local` name** (or if it cannot be read), a new one is made and written over both
  files. A board flashed with 1.1.0 carries the bad certificate on disk and
  **nothing has to be erased**: the first `run` of 1.1.1 changes it and `[W][WEB] the certificate on the disk is not one a browser
  can be told to accept: a new one is made` comes out. The check is the serial and **not whether the PEM can be read**: `mbedtls_x509_crt_parse`
  accepts an `INTEGER` of zero length (checked with the same mbedTLS 3.5.0), which is the forgiving reader that let
  the bad certificate through; a strict reader —the browser's, and Python's `cryptography`— refuses it.
- **The fingerprint is always the DER one**, which is the number `openssl x509 -fingerprint -sha256` gives: the one of the first boot and
  the one of the second are the same number (computing it on the PEM text gave two different numbers for the same certificate).
- **Why it is not shared**: a certificate equal for all the devices is a private key that everybody has, and what this has to
  protect —that a house's photo does not travel in the clear— it would not protect at all.
- **Self-signed means the browser doubts it**, and it is normal: **the SHA-256 fingerprint** comes out through the console and is compared the first
  time (`curl --insecure` or pinning it). What really authenticates is the key of the URL. With the certificate well written, Firefox does
  give **`Advanced → Accept the Risk and Continue`**; to leave it pinned for real: `Settings → Privacy & Security →
  Certificates → View Certificates → Servers → Add Exception`.
- **Port 80 only answers `301`** towards `https://<whatever you asked for>`, with no body and no key: an `http://` that says nothing looks
  like a dead device. There is nothing else in the clear.
- **And this board turns the camera on by itself** (1.1.8): `camera_on_demand` is its **home app**
  (`-DLUNOK_HOME_APP`), so a board plugged into a corner already announces and already serves without anybody writing anything at the
  prompt. `cfg home` can change it and `cfg home none` leaves the prompt alone (docs/30).
## 6 · The sensor

**The sensor's clock is 10 MHz**, and it is the manufacturer's number: `TimerCam-idf`, branch `FishEye`,
`timer_cam_config.h` → `#define CAM_XCLK_FREQ 10000000`. Twenty had been put there from memory, and a sensor of this family
**without its clock does not answer on the SCCB** — and what fails then is not the photo, it is the detection of the sensor.

**The sizes are mapped by name, never with a `cast`**: `CameraSize` (six names of ours) and `framesize_t` (fourteen values of the driver,
which starts at 96x96) are two different lists. Converting them with a `cast` gave `kSvga` → `FRAMESIZE_HQVGA` (240x176) and
`kUxga` → `FRAMESIZE_QVGA` (320x240): the photo came out a different size from the one `/status/` said. The map is a `switch` in
`the_sensor_size()`.

**The sensor is opened with the whole heap, and the driver's DMA towards the 8 KB** (1.1.6). Three things that were learned on the board
with an `E_CAMERA` that said nothing:

- **The sensor is opened with the whole heap**, and that is what made it open for real: `esp32-camera` reserves the frame cushions in
  the PSRAM and a DMA cushion in the internal RAM **in one go**, and if the TLS and the WiFi have already left the heap in
  pieces the reservation fails and `esp_camera_init` returns **`ESP_FAIL`** — a memory error that looks like the sensor's.
- **The WiFi and LWIP cushions go to the PSRAM** (`CONFIG_SPIRAM_TRY_ALLOCATE_WIFI_LWIP`), as in the rest of the build environments
  of this project: the internal RAM is left for what has to be internal, which is the sensor's DMA.
- **The app opens the sensor before the server**, with the whole heap, which is what the manufacturer does in its own firmware
  (it opens the camera before the wifi). If it does not open, it says so and the service goes on: `/status/` answers and the photo tries again.

**`cam_hal: EV-EOF-OVF` is not a system error** (measured on the board, 8/12). It is the `esp32-camera` driver saying that it **has
lost a frame**: the sensor's interrupt wanted to put the end of the frame in its task's event queue
(`xQueueSendFromISR`), the queue was full —they are seven places— and the driver **stops the DMA and throws that frame away**
(`ll_cam_send_event`, `cam_hal.c`). It happens when the sensor goes faster than the task, which has to copy each span of the DMA cushion
of the internal RAM to the frame cushion in the PSRAM while the wifi and the TLS eat the cache. **It comes out without the prefix
`[I][…]` because `ESP_CAMERA_ETS_PRINTF` is `ets_printf`**: it writes to the UART from the interrupt and skips the system's
log. The next frame is good; if one out of two comes out, what has to be touched is the size, the cushions (`fb_count`) or the capture
mode (`CAMERA_GRAB_WHEN_EMPTY` makes the sensor wait instead of writing over).

**And since 1.1.10 a stuck sensor is opened again by itself**: if `esp_camera_fb_get` returns NULL —what happens after an
overflow, when the cushions are left marked as busy— the kernel **closes and opens the sensor again** and asks for the frame
once more, instead of waiting for an unblocking that may never arrive (which was a camera that stopped taking photos until the
restart). They are also **three cushions** and not two, which is one frame more of air while the one that has been made is sent. And when even so there is
none, the response is **`503 E_NOFRAME`** with what the HAL has seen; the `409 E_BUSY` is left only for a second real
request, which is what it says. The browser page, moreover, **asks for the photo again once** if the image does not load.

**And when the sensor does not open, the console says what has happened** — they are three different faults and before they were said the same way:

```
[I][CAM] opening the sensor at 800x600: 4032 kB of PSRAM free of 4096, 96 kB of RAM
[W][CAM] the sensor did not open: 0x105 (ESP_ERR_NOT_FOUND)
```

| code | what it means |
| --- | --- |
| `0x105` `ESP_ERR_NOT_FOUND` | nobody answers on the SCCB: pins, power, or the sensor's clock |
| `0x106` `ESP_ERR_NOT_SUPPORTED` | there is a bus and somebody answers, but no sensor the driver knows |
| `0x101` `ESP_ERR_NO_MEM` | there has been no room for the cushions (the PSRAM) |
| `0xffffffff` `ESP_FAIL` | a reservation of the driver has failed, almost always the PSRAM's |

And the line before gives the free memory, which is what distinguishes the last row from the others.

**And since 1.1.5 the `500` of `/take_picture/` carries it written**, because whoever reads it from the browser does not have the console at
hand:

```json
{"error":"E_CAMERA","message":"the sensor did not open: 0x105 ESP_ERR_NOT_FOUND, sccb: nobody answers on sda 25 / scl 23"}
```

What is behind the comma is what the HAL has learned **by asking the bus itself** after the failure: it turns on the
sensor's clock (LEDC timer 0, channel 0, the same ones as the driver), puts the reset high, opens the SCCB on port 1 and goes through
all the addresses. Each device that answers comes out with its **PID** (`0x3c pid 3660` is an OV3660, `0x26xx` an OV2640):

| what it says | what it is |
| --- | --- |
| `sccb: nobody answers on sda 25 / scl 23` | there is nobody on the bus: power, cable or clock |
| `sccb: 0x3c pid 3660` | the sensor is there and is the right one: what fails is something else (memory, driver) |
| `sccb: 0x3c pid 26xx` | there is a sensor, but it is not this board's |
| `sccb: the bus could not be opened` | the I2C port could not be opened |

- **OV3660** (2048×1536, JPEG on the chip), behind the official driver `espressif/esp32-camera` (component from the registry, docs/80). The
  sixteen DVP pins are from the manufacturer's PinMap and live in `lib/hal_timercam` (docs/50).
- **It sources the buffers in the PSRAM** (2 frames): at SVGA and quality 12 a JPEG is ~60–90 KB.
- **It falls asleep by itself** after **sixty seconds** with nobody asking for it: the board's cell is **270 mAh** and the camera is
  the only thing that brings it down (docs/75). `/status/` says it with `asleep` and `camera.status().idle_ms` from Lua.
- **And when it falls asleep is decided by the board, not by the app**: `cfg camera idle [0|30|60|120|300]` in the console, saved in the NVS and applied at
  boot and instantly. `0` means **never** (the sensor stays on), and the others are seconds of quiet. The count is
  reset with every photo, every `begin` and every knob, so while you ask it for something more often than that time the
  sensor does not close.
- **The flash is the board's LED** (GPIO2), and its use is not to light up a room: turning it on brings the voltage down and it is
  what the manufacturer itself warns can restart the chip (docs/50, docs/95).

## 7 · How another lunokOS finds it and captures from it

The announcement is **mDNS**, the protocol that makes a `.local` name exist without a name server.

| Field | Value |
|---|---|
| Host | `lunokOS-A1B2.local` (the board's name, in lower case) |
| Service | `_lunokcam._tcp` |
| Port | 443 |
| TXT | `kind=camera`, `name=<name>`, `board=m5-timer-camera-f`, `ver=1.1.7`, `tls=1`, `path=/take_picture/`, `shot=svga`, `cert=<the SHA-256 fingerprint of the certificate>` |

**The key is not there and will not be.** The **certificate's fingerprint is**: it is a public number and it is what lets a person
compare what comes out of the camera's console with what it announces.

The whole path, which is what the `cameras` app does (docs/40), is **a single call**:

```lua
local cameras = mdns.find('_lunokcam', '_tcp', 1500)   -- {{name, host, port, address, txt}, …}
local one = cameras[1]
local route = nil -- `path` of the TXT, which is always /take_picture/
local r = http.download('https://' .. one.address .. ':' .. one.port .. '/take_picture/?key=' .. key,
                        '/data/cameras/foto.jpg', { ms = 30000, insecure = true }):await()
```

**Why `insecure`** (1.2.5): the camera's certificate is made by itself on the first boot, so **no client
can check its origin** —there is no authority that vouches for it and the client does not have its PEM before talking to it—. What is done is
encrypt the connection with the certificate the camera gives: **the key of the URL and the photo do not travel in the clear**, and what cannot be
stated is that the server is who it says it is. Pinning it for real would mean having the PEM before the first connection, and the two
ways of having it —a door in the clear on the camera or accepting it blind— are worse than encryption alone. The board that receives the photo
has it allowed with `CONFIG_ESP_TLS_SKIP_SERVER_CERT_VERIFY`, which **is only good for connections without a CA** (docs/30).

**`insecure` is of the request and not of the system** (1.2.6): it travels inside the job (`kernel::net::Request::insecure`) and dies with
it, so **the camera's photo is the only thing downloaded without checking the certificate**. Any page the
app asks for afterwards —the weather, a store, whatever— demands a real certificate again, because there is no global that
somebody can leave switched on.


## 8 · What is still not there

- **The access point.** The owner: *"we'll do the ap too.... but not now"*. Today the board is **a station only**: it joins the house network.
  The day it is done, the doors will be `ap_start/ap_stop/ap_ip/ap_clients` in `INet` and the `WIFI_MODE_APSTA` mode that the provisioning already
  uses (docs/50).
- **Saving the photos to disk** (`?save=1`): the board's disk is 1,4 MB and a photo of sixty kilobytes fits there, but it is not
  the goal of this version.
- **Bluetooth**: this board adds no support. The name comes from the eFuse and nothing else.
- **Streaming of more than ten frames per second**: with WiFi and the PSRAM, the ESP32 gives what it gives; the ceiling is the measurement, not the code.

## 9 · The trap that made everything a 404 (1.1.3)

- **`esp_http_server` knows nothing about wildcards unless it is told**: with the `uri_match_fn` that `HTTPD_DEFAULT_CONFIG()` sets —that is
  `NULL`— the matcher is `httpd_uri_match_simple`, which is **an exact text comparison**. The single route `/*` that this
  server registers would only have matched a request that was literally `/*`, and all the rest —`/status/`, `/take_picture/`,
  `/`— fell into IDF's internal 404: `404 Not Found` with the body `Nothing matches the given URI`, **whatever the method**
  (a `PUT` also gives 404, not 405, because it does not even get to look at the method). It is said with
  `config.httpd.uri_match_fn = httpd_uri_match_wildcard`, and that is what 1.1.3 does.
- **Why it was not seen before**: in the emulator the server is ours (`emu_web.cpp`), with its own router; IDF's
  only exists on the board. It is the first path that the PC could not show.
- **And the log is not ignored**: if `httpd_register_uri_handler` fails, `[W][WEB] the page route was not taken: <error>`
  comes out through the console. A server that answers 404 to everything has to be seen in the log, not deduced from the browser.

## 10 · How it is tested

**In the emulator** (no board, no real network: a socket at `127.0.0.1`, `docs/85`):

```sh
pio run -e emulator
Xvfb :97 -screen 0 1280x1024x24 &            # never the owner's screen
DISPLAY=:97 .pio/build/emulator/program --board m5-timer-camera-f --no-gui \
    --web-port 8099 --state /tmp/cam --fs /tmp/cam --script prep.script   # cfg wifi on ; wifi add casa secret
DISPLAY=:97 .pio/build/emulator/program --board m5-timer-camera-f --no-gui \
    --web-port 8099 --state /tmp/cam --fs /tmp/cam --run camera_on_demand
curl "http://127.0.0.1:8099/status/?key=$KEY"
curl "http://127.0.0.1:8099/take_picture/?key=$KEY" -o shot.jpg     # FFD8 = JPEG
curl "http://127.0.0.1:8099/stream/?key=$KEY&seconds=2&fps=2" -o s.mjpeg
```

The emulator gives a real JPEG (64×48, a gradient that is this project's) and **does no TLS**: encryption is only validated on the
board, with `curl --insecure` or `openssl s_client -connect name.local:443`.

**On the board**: it is flashed, the console is opened and the key is read; then, from another PC on the same network, the URL that has
come out. The fingerprint is compared the first time.

**The four written cases** (in `test/test_apps/test_main.cpp`, compiled and **not run**: the suite is run when the owner says
so):

| Test | What it pins down |
|---|---|
| `test_the_camera_board_has_a_camera_and_an_atom_has_not` | the camera board has `camera`/`web`/`mdns` and the `OV3660` sensor; on the ATOM the same app does not start and says `needs camera and this board has not got it` |
| `test_a_key_of_thirty_two_bytes_is_forty_three_characters_of_url` | `crypto.b64` of 32 bytes makes **43** characters of the URL alphabet and `crypto.unb64` undoes them without loss |
| `test_the_announcement_says_camera_and_never_the_key` | `mdns.service('_lunokcam', …)` with `kind=camera` yes; with `key=` **no** |
| `test_the_web_server_opens_says_where_and_closes` | `web.status()` before and after, `web.start` with the app's key (43 characters), `web.poll()` with nothing parked, and `web.stop()` |

**And the port the server says is the one it listens on** (1.1.25): `web.status().port` was the number the app had asked for, and in
the emulator that was a lie —the board listens on the 443 it is asked for, and the emulator on the port of its options, because a privileged
port of the host is not its own—. The kernel now asks the HAL (`web_port()`) when the server has started. The case asks for **its
own port** (`web_port = 8791`) and not the house's 8080: a machine with something on 8080 —a copy, a proxy, a synchroniser—
made the `bind` fail and the case came out red with the right code (measured on the owner's machine, 9/12: syncthing has 127.0.0.1:8080).

The real request (good key → JPEG, bad key → 401) is the `curl` recipe above: inside a test a
connection cannot be waited for without stopping the turn of the kernel that has to answer it.
