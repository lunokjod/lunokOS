-- lora: **the monitor of the air, which only looks** (0.192.49, the owner: *«Make a Monitor/Sniffer LORA app. It has to look for signals»*).
--
-- This page does two things and it does them in the order a monitor has to do them:
--
--   · **it sweeps a band** —from 863 to 870 MHz, from 433.05 to 434.79 or from 902 to 928— and measures **how much energy is there** on every channel
--     with the instant RSSI of the SX1262 (`lora.sniff()` and `lora.rssi()`), which is what a spectrum analyser shows. What
--     is seen is the bars of the canvas, the noise floor and the channel where there is more signal;
--   · **it listens to the strongest channel** the sweep found, and it tries the six spreading factors (7 to 12) there, two seconds
--     each, because a LoRa packet only arrives at whoever listens to it with the SF it went out with. What arrives is written down with
--     its hour, its power, its SNR and its data.
--
-- **And it never transmits** (the owner: *«It has to look for signals»*): the radio this system exposes has no door to transmit, and that
-- is not a limitation of the page but of the whole service —a radio that only listens can be left on without permission of
-- anybody and it cannot cover anybody else's voice (docs/30, docs/50).
--
-- **The numbers are the ones of the chip and not a translation**: the RSSI arrives in tenths of a dB and the SNR in quarters, and this page
-- divides them at the moment of writing them. A page that rounded them at the input would lose the half dB that tells one node from another
-- (docs/30).

-- **`v1`**: the first shape of this page; a shape of another version is thrown away (docs/30, docs/45).
local kLayout = 'v1'
local kStateBytes = 512

local MARGIN = 14
local TITLE_H = 46
local SUB_H = 22
local TABS_H = 44
local GAP = 10
local NOTE_H = 22

-- **The three bands this monitor knows**, with the name a person calls them by and not the number: the 868 one is the
-- one of Europe, the 433 one is the one of the remotes and the sensors of the house, and the 902 to 928 one is the one of America. **The app does not decide what is legal
-- in every country** —that is for whoever runs it— and what it does is say which band it is listening to (docs/30, docs/50).
local BANDS = {
  -- **The step is half the bandwidth**: a 125 kHz receiver looks at ±62.5 kHz around itself, that is, two channels
  -- separated by 200 kHz leave a hole of 75 kHz in the middle where nobody sees a carrier (seen in the emulator: the three nodes
  -- of 868.1, 868.3 and 868.5 were not there). With 100 kHz what is swept touches itself and what is in between is seen (docs/50).
  { name = 'EU 868', from = 863000000, to = 870000000, step = 100000 },
  { name = 'EU 433', from = 433050000, to = 434790000, step = 100000 },
  { name = 'US 915', from = 902000000, to = 928000000, step = 200000 },
}

-- **The noise floor and how much a channel has to rise above it for it to be worth listening to**: six dB. Below that what
-- there is is the same noise of every channel, and choosing it would be choosing at random (docs/30).
local kAboveTheFloorDb = 6

-- **A sweep shares the channels out among the turns of the loop** (0.192.49): every measure is a change of mode of the chip and the
-- settling time of the AGC, that is, making forty of them inside a single turn would be half a second without the system answering
-- a finger. Six channels per turn are a sweep that is seen to end and a glass that does not run out of hands (docs/30, docs/50).
local kChannelsPerTurn = 6

-- **The seconds given to every spreading factor** when listening: two, which is what a slow packet takes to arrive and what
-- makes the six SF of the tour cost twelve seconds (docs/50).
local kSfDwellMs = 2000
local kSfs = { 7, 8, 9, 10, 11, 12 }

-- **The sync word that is expected**: the public one (`0x34`, the one of LoRaWAN), which is the one almost everything that
-- speaks LoRa in the open air uses (docs/50).
local kSync = 0x34

local TABS = { 'Spectrum', 'Packets' }

local the_band = 1
local the_tab = 1
local state_block = nil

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

local function save_state()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, string.format('%s\ntab=%d\nband=%d\n', kLayout, the_tab, the_band))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, kStateBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  if text:match('^([^\n]*)') ~= kLayout then return end
  local tab = tonumber(text:match('tab=(%-?%d+)'))
  local band = tonumber(text:match('band=(%-?%d+)'))
  if tab ~= nil and tab >= 1 and tab <= #TABS then the_tab = math.floor(tab) end
  if band ~= nil and band >= 1 and band <= #BANDS then the_band = math.floor(band) end
end

-- ------------------------------------------------------------------ the numbers, said as a monitor says them

-- **The RSSI in tenths of dB, written with one decimal**: `-104.3 dBm`. An integer would lose the half dB that separates two nodes (docs/30).
local function dbm(tenths)
  local sign = ''
  local value = tenths
  if value < 0 then
    sign = '-'
    value = -value
  end
  return string.format('%s%d.%d dBm', sign, value // 10, value % 10)
end

-- **The SNR in quarters of a dB**: `6.5 dB`, and the sign is there because a negative SNR is what says the signal is weaker than
-- the noise, which is where LoRa still works (docs/50).
local function snr(quarters)
  local sign = ''
  local value = quarters
  if value < 0 then
    sign = '-'
    value = -value
  end
  return string.format('%s%d.%d dB', sign, value // 4, (value % 4) * 25 // 10)
end

-- **The hour of the person when the board has it, and the uptime when it has not** (docs/30, docs/60): a packet without an hour cannot be crossed with
-- anything, and a board without a battery must not invent one.
local function the_clock()
  local ok, now = pcall(time.date)
  if ok and type(now) == 'table' and now.hour ~= nil then
    return string.format('%02d:%02d:%02d', now.hour, now.min or 0, now.sec or 0)
  end
  local ms = sys.time_ms() or 0
  return string.format('%02d:%02d', (ms // 60000) % 60, (ms // 1000) % 60)
end

local function mhz(hz)
  return string.format('%d.%03d', hz // 1000000, (hz % 1000000) // 1000)
end

local function human_bytes(n)
  if n == nil then return '-' end
  if n < 1024 then return string.format('%d B', n) end
  return string.format('%.1f KB', n / 1024)
end

-- **A packet, said in two ways**: the data as they are if they are readable text —which is what almost all of them are— and in
-- hexadecimal if they are not. A page that shows raw bytes of a sentence serves nobody, and one that hides what it does not understand
-- hides what there is (docs/30).
local function words_of(data)
  local printable = true
  for i = 1, #data do
    local byte = data:byte(i)
    if byte < 32 or byte > 126 then
      printable = false
      break
    end
  end
  if printable and #data > 0 then return data end
  local out = {}
  for i = 1, math.min(#data, 48) do
    out[#out + 1] = string.format('%02x', data:byte(i))
  end
  if #data > 48 then out[#out + 1] = '...' end
  return table.concat(out, ' ')
end

-- ------------------------------------------------------------------ what the radio has heard

-- **The memory of this page**: what the sweep has measured and what has arrived listening. It does not go to `state` —a shape that
-- comes back has to say where the person was, and the air right now is data and not shape— and it is lost on closing, which is what a
-- monitor has to do: what somebody takes away is a photograph and not a log (docs/30, docs/45).
local spectrum = {}        -- one entry per channel: { hz = ..., dbm = ... }
local strongest = nil      -- the index of the strongest channel, or nil
local packets = {}         -- the newest first
local kMaxPackets = 40
local mode = 'stopped'     -- 'scanning', 'listening' or 'stopped'
local listen_band = 1
local note = 'press Scan to look at the air'
local sweeping = 0         -- the channel the sweep goes through
local sweep_band = 1       -- the band being swept, which is not the chosen one if it is changed on the way
local sf_index = 1
local dwell_from = 0
local radio_ok = false
-- **What makes the page leave** (0.192.49): the `Close` of the menu raises this flag and the loop ends, which is the way that
-- goes through the end of this file —the controls are given back, the paper is washed and the radio is left at rest—. `app.exit()` also
-- works from a hook since 0.192.49, but it would leave without going through here (docs/30, docs/90).
local quitting = false

local function the_band_now() return BANDS[the_band] end

local function channels_of(band)
  local out = {}
  local hz = band.from
  while hz <= band.to do
    out[#out + 1] = hz
    hz = hz + band.step
  end
  return out
end

-- **The noise floor is the weakest of the band and not a constant**: a receiver with its own noise and a band with its
-- own movement, and the only honest thing is to compare every channel with what this band has at the bottom (docs/30).
local function the_floor()
  local lowest = nil
  for i = 1, #spectrum do
    local dbm10 = spectrum[i].dbm
    if lowest == nil or dbm10 < lowest then lowest = dbm10 end
  end
  if lowest == nil then return -1250 end
  return lowest
end

local function find_the_strongest()
  local floor = the_floor()
  local best = nil
  for i = 1, #spectrum do
    local dbm10 = spectrum[i].dbm
    if dbm10 - floor >= kAboveTheFloorDb * 10 then
      if best == nil or dbm10 > spectrum[best].dbm then best = i end
    end
  end
  return best
end

-- ------------------------------------------------------------------ the page

local title, subtitle, tabs, bar, spectrum_view, packets_list, note_line
local wid, hei = 0, 0

local owned = {}

local function keep(control)
  if control ~= nil then owned[#owned + 1] = control end
  return control
end

local function give_back_the_view()
  for i = #owned, 1, -1 do
    local one = owned[i]
    if one ~= nil then pcall(function() one:release() end) end
  end
  owned = {}
  spectrum_view, packets_list = nil, nil
end

-- **The drawing of the spectrum**: one bar per channel, the scale on the left and the noise floor as a line. What is painted is
-- what has been measured and not an interpolation: a channel that has not been measured has no bar (docs/30, docs/45).
local function paint_the_spectrum(canvas)
  local box = canvas:caps()
  local scale = 2
  local lh = ui.line_height(scale)
  canvas:clear(15)
  local band = BANDS[listen_band] or the_band_now()

  if #spectrum == 0 then
    canvas:text(0, 0, 'no sweep yet', scale, 8)
    canvas:text(0, lh + 6, 'File > Scan measures every channel of', scale, 8)
    canvas:text(0, 2 * lh + 12, band.name .. ' and draws what it hears.', scale, 8)
    return
  end

  -- **The scale is the one of the window and its ceiling is the range of the chip**: from −125 to −55 dBm, which is where all the signals
  -- an SX1262 can receive fall. A bar that reaches the ceiling means «stronger than that» and not an invented number (docs/30).
  local low = -1250
  local high = -550
  local top = lh + 8
  local floor = the_floor()
  local plot_h = box.height - top - lh - 8
  if plot_h < 40 then plot_h = 40 end

  local function row_of(dbm10)
    local value = dbm10
    if value < low then value = low end
    if value > high then value = high end
    return top + plot_h - ((value - low) * plot_h) // (high - low)
  end

  -- The noise floor: a line that says where what is nobody's is.
  local floor_y = row_of(floor)
  for x = 0, box.width - 1, 6 do
    canvas:pixel(x, floor_y, 10)
    canvas:pixel(x + 1, floor_y, 10)
  end

  local count = #spectrum
  local slot = box.width / count
  local w = math.max(1, math.floor(slot) - 1)
  for i = 1, count do
    local x = math.floor((i - 1) * slot)
    local top_of_bar = row_of(spectrum[i].dbm)
    if top_of_bar < top + plot_h then
      local level = (i == strongest) and 0 or 4
      canvas:rect(x, top_of_bar, w, (top + plot_h) - top_of_bar, level)
      if i == strongest then canvas:frame(x, top_of_bar, w, (top + plot_h) - top_of_bar, 0) end
    end
  end

  -- **The ceiling and the floor of the scale, and the band**: what a person has to be able to read is how much and where, and the two things
  -- cost one line of text each (docs/30).
  canvas:text(0, 0, string.format('%s  %s to %s MHz', band.name, mhz(band.from), mhz(band.to)), scale, 0)
  -- **The ceiling at the top and the floor at the bottom, to the right of the trace**: what a person has to be able to read is how much and where, and the
  -- number upside down that is not touched (docs/30).
  local top_words = string.format('%d dBm', high // 10)
  canvas:text(box.width - ui.text_width(top_words, scale), lh + 6, top_words, scale, 8)
  local floor_words = string.format('floor %s', dbm(floor))
  canvas:text(0, box.height - lh, floor_words, scale, 8)
  local low_words = string.format('%d dBm', low // 10)
  canvas:text(box.width - ui.text_width(low_words, scale), box.height - lh, low_words, scale, 8)
end

-- **The list of packets**: the hour, the frequency, the SF, the RSSI and the SNR on the row, and the data below. The newest at
-- the beginning, because what matters is what has just arrived (docs/30).
local function packet_rows()
  local out = {}
  for i = 1, #packets do
    local one = packets[i]
    -- **The row fits in one line**: the hour is on the right, with the size, and the line carries the channel, the SF and
    -- the two measures —a row that says more than it fits is a row that loses its last number (docs/30).
    -- **What fits and what does not**: the row has two lines and a column on the right, and what has to stay is what a monitor
    -- looks for —the hour, the channel, the SF, the power and the SNR— with the size of the packet next to its text. A line that says
    -- more than it fits loses the last number and what is read is half a measure (docs/30).
    local detail = string.format('%s  SF%d  %s  %s%s', mhz(one.hz), one.sf, dbm(one.rssi), snr(one.snr),
                                 one.crc and '' or '  CRC BAD')
    out[#out + 1] = { title = string.format('%s  ·  %s', words_of(one.data), human_bytes(one.length)),
                      subtitle = detail, detail = one.at }
  end
  if #out == 0 then
    out[1] = { title = 'nothing heard yet', subtitle = 'a packet needs the same spreading factor as the listener', detail = '' }
  end
  return out
end

local function say_the_note()
  if note_line ~= nil then
    note_line.text = note
  end
end

-- ------------------------------------------------------------------ the layout and the views

local function geometry()
  local g = { wide = wid > hei, width = wid - 2 * MARGIN }
  g.bar = ui.line_height(4) + 10
  g.top = g.bar + 3 * GAP + TITLE_H + SUB_H + TABS_H
  g.room = hei - g.top - MARGIN - NOTE_H - GAP
  if g.room < 120 then g.room = 120 end
  return g
end

local function layout()
  local g = geometry()
  if bar ~= nil then
    bar:resize(g.width, g.bar)
    bar:place(MARGIN, GAP // 2)
  end
  local y = g.bar + GAP
  if title ~= nil then
    title:resize(g.width, TITLE_H)
    title:place(MARGIN, y)
  end
  y = y + TITLE_H
  if subtitle ~= nil then
    subtitle:resize(g.width, SUB_H)
    subtitle:place(MARGIN, y)
  end
  y = y + SUB_H + GAP
  if tabs ~= nil then
    tabs:resize(g.width, TABS_H)
    tabs:place(MARGIN, y)
  end
  if spectrum_view ~= nil then
    spectrum_view:resize(g.width, g.room)
    spectrum_view:place(MARGIN, g.top)
  end
  if packets_list ~= nil then
    packets_list:resize(g.width, g.room)
    packets_list:place(MARGIN, g.top)
  end
  if note_line ~= nil then
    note_line:resize(g.width, NOTE_H)
    note_line:place(MARGIN, hei - MARGIN - NOTE_H)
  end
  -- **The chosen tab is said on every layout** (0.192.49): a view that is made again —a new band, a return from a
  -- sleep, a glass that changes its size— has to say which tab is the real one, and the circle is put by the system on the one that is chosen
  -- when the focus arrives there (docs/30, docs/90).
  if tabs ~= nil then tabs.index = the_tab end
end

local function build_the_view()
  local g = geometry()
  if the_tab == 1 then
    spectrum_view = keep(ui.canvas(g.width, g.room))
    if spectrum_view ~= nil then
      spectrum_view.on_draw = function(self) paint_the_spectrum(self) end
    end
    if subtitle ~= nil then
      subtitle.text = string.format('%s · %s', the_band_now().name,
                                    (mode == 'listening') and ('listening on ' .. mhz(BANDS[listen_band].from)) or
                                    (mode == 'scanning' and 'sweeping' or 'stopped'))
    end
  else
    packets_list = keep(ui.list(g.width, g.room))
    if packets_list ~= nil then
      packets_list.items = packet_rows()
      packets_list.row_height = math.max(58, ui.line_height(2) * 3)
      packets_list.scale = 2
    end
    if subtitle ~= nil then
      subtitle.text = string.format('%d packet(s) heard', #packets)
    end
  end
end

-- **What the page has to say again, without painting it** (0.192.49): `ui.present` is the last thing of a change of view, and the
-- strip of tabs has to be said again before the present composes the page —if it is painted before, what is on the glass is
-- the strip of the previous view (seen in the emulator, docs/30, docs/90).
local function mark_the_page()
  if spectrum_view ~= nil then spectrum_view:invalidate() end
  if packets_list ~= nil then
    packets_list.items = packet_rows()
    -- **The count of the heading is said every time**: a page that says «2 packet(s) heard» with four rows below is a
    -- page that has not looked at what it shows (docs/30).
    if subtitle ~= nil then subtitle.text = string.format('%d packet(s) heard', #packets) end
  end
  say_the_note()
end

local function repaint_the_page(quality)
  mark_the_page()
  ui.present(quality or 'gl16')
end

-- ------------------------------------------------------------------ what the page does with the air

local function stop_the_radio()
  if radio_ok then pcall(lora.idle) end
  mode = 'stopped'
  note = 'stopped: the radio is at rest'
  if subtitle ~= nil and the_tab == 1 then subtitle.text = the_band_now().name .. ' · stopped' end
end

local function start_scanning()
  if not radio_ok then
    note = 'this board has no LoRa radio'
    return
  end
  local band = the_band_now()
  spectrum = {}
  strongest = nil
  sweeping = 1
  sweep_band = the_band
  mode = 'scanning'
  listen_band = the_band
  note = string.format('sweeping %s, %s to %s MHz', band.name, mhz(band.from), mhz(band.to))
  -- **The modulation of a sweep is the one of receiving and no more**: the bandwidth is what decides how many channels it sees at once, and
  -- 125 kHz is the one of LoRa and the one that gives one bar per channel (docs/50).
  pcall(lora.reception, { sf = 7, bw = 7, cr = 1, sync = kSync, preamble = 8 })
end

local function start_listening()
  if not radio_ok then
    note = 'this board has no LoRa radio'
    return
  end
  if strongest == nil then
    note = 'nothing above the noise: scan the band first'
    return
  end
  listen_band = the_band
  mode = 'listening'
  sf_index = 1
  dwell_from = sys.time_ms() or 0
  pcall(lora.frequency, spectrum[strongest].hz)
  pcall(lora.reception, { sf = kSfs[sf_index], bw = 7, cr = 1, sync = kSync, preamble = 8 })
  pcall(lora.listen, 0)
  note = string.format('listening on %s, SF%d', mhz(spectrum[strongest].hz), kSfs[sf_index])
end

-- **One turn of sweep**: a few channels, and when the end is reached the strongest is chosen. What is measured is the instant
-- level of the channel with the antenna placed at every frequency (docs/30, docs/50).
local function sweep_a_little()
  local band = BANDS[sweep_band] or the_band_now()
  local channels = channels_of(band)
  local from = sweeping
  local to = math.min(#channels, from + kChannelsPerTurn - 1)
  for i = from, to do
    -- **The antenna first and the measure after** (0.192.49): `rssi()` is the level of the channel where the chip is placed, and without the change
    -- of frequency what would be measured forty times is the same channel (seen in the emulator: all the bars equal).
    pcall(lora.frequency, channels[i])
    pcall(lora.sniff)
    local ok, level = pcall(lora.rssi)
    if not ok or type(level) ~= 'number' then level = -1250 end
    spectrum[i] = { hz = channels[i], dbm = level }
  end
  sweeping = to + 1
  if sweeping > #channels then
    strongest = find_the_strongest()
    mode = 'stopped'
    if strongest ~= nil then
      note = string.format('%s is the loudest on %s: press Listen', dbm(spectrum[strongest].dbm), mhz(spectrum[strongest].hz))
      if subtitle ~= nil and the_tab == 1 then
        subtitle.text = string.format('%s · %s on %s', band.name, dbm(spectrum[strongest].dbm), mhz(spectrum[strongest].hz))
      end
    else
      note = string.format('nothing above the noise in %s', band.name)
    end
    repaint_the_page('gl16')
  end
end

-- **Listening**: a packet only arrives with its SF, and what this loop does is give two seconds to each one and look whether any
-- has come. When one arrives, it is written down, it is said in the footnote and the page is repainted (docs/50).
local function listen_a_little()
  local at = sys.time_ms() or 0
  if at - dwell_from >= kSfDwellMs then
    dwell_from = at
    sf_index = sf_index + 1
    if sf_index > #kSfs then sf_index = 1 end
    pcall(lora.reception, { sf = kSfs[sf_index], bw = 7, cr = 1, sync = kSync, preamble = 8 })
    pcall(lora.listen, 0)
    if subtitle ~= nil and the_tab == 1 then
      subtitle.text = string.format('%s · listening %s, SF%d', the_band_now().name,
                                    mhz(spectrum[strongest].hz), kSfs[sf_index])
    end
    return false
  end
  local packet = lora.poll()
  if packet == nil then return false end
  packets[#packets + 1] = {
    at = the_clock(),
    hz = packet.hz,
    sf = kSfs[sf_index],
    rssi = packet.rssi,
    snr = packet.snr,
    data = packet.data,
    length = packet.length,
    crc = packet.crc,
  }
  while #packets > kMaxPackets do table.remove(packets, 1) end
  note = string.format('%d B from %s, %s', packet.length, mhz(packet.hz), dbm(packet.rssi))
  return true
end

-- ------------------------------------------------------------------ the menu

local function pick_the_band(index)
  the_band = index
  save_state()
  spectrum = {}
  strongest = nil
  mode = 'stopped'
  note = string.format('%s: press Scan', the_band_now().name)
  give_back_the_view()
  ui.clear(15)
  build_the_view()
  layout()
  -- **The strip is said again after the wash and the focus** (0.192.49): `ui.clear` paints white over the whole page and what the
  -- system had marked of the strip is lost with it, and the circle is only put back by a `ui.focus` on the strip. Without
  -- this, changing band left the chosen tab without the inversion and the page did not say where it was (seen in the emulator).
  if tabs ~= nil then ui.focus(tabs) end
  repaint_the_page('gl16')
end

local function choose_entry(entry)
  if entry == 1 then
    start_scanning()
    repaint_the_page('gl16')
  elseif entry == 2 then
    start_listening()
    repaint_the_page('gl16')
  elseif entry == 3 then
    stop_the_radio()
    repaint_the_page('gl16')
  elseif entry == 5 then
    -- **The `Close` of a menu of this house**: the radio goes to rest before the page leaves, because what stops listening
    -- has to be what turns it off and not the kernel finding a radio on, from an app that is no longer there (docs/30, docs/50).
    stop_the_radio()
    save_state()
    quitting = true
    return
  end
end

local function make_the_bar(g)
  bar = ui.menu_bar(g.width, g.bar)
  if bar == nil then return end
  bar.bar_height = g.bar
  bar.items = {
    { title = 'File', items = {
      { label = 'Scan' },
      { label = 'Listen' },
      { label = 'Stop' },
      '-',
      { label = 'Close' },
    } },
    { title = 'Band', items = {
      { label = BANDS[1].name, checked = (the_band == 1) },
      { label = BANDS[2].name, checked = (the_band == 2) },
      { label = BANDS[3].name, checked = (the_band == 3) },
    } },
  }
  bar.on_pick = function(self, title_index, entry)
    if title_index == 1 then
      choose_entry(entry)
    elseif title_index == 2 then
      pick_the_band(entry)
    end
  end
end

local show_tab

local function build()
  local c = ui.caps()
  wid, hei = c.width, c.height
  ui.clear(15)
  local g = geometry()
  make_the_bar(g)
  title = ui.label(wid - 2 * MARGIN, TITLE_H)
  if title ~= nil then
    title.text = 'LoRa'
    title.scale = 4
    title.align = 'left'
  end
  subtitle = ui.label(wid - 2 * MARGIN, SUB_H)
  if subtitle ~= nil then
    subtitle.scale = 2
    subtitle.align = 'left'
    subtitle.color = 8
    subtitle.text = 'the air around this board'
  end
  tabs = ui.tabs(wid - 2 * MARGIN, TABS_H)
  if tabs ~= nil then
    tabs.items = TABS
    tabs.index = the_tab
    tabs.on_change = function(_, index) show_tab(index) end
  end
  note_line = ui.label(wid - 2 * MARGIN, NOTE_H)
  if note_line ~= nil then
    note_line.scale = 2
    note_line.align = 'left'
    note_line.color = 8
    note_line.text = note
  end
end

show_tab = function(index)
  if index == nil or index < 1 or index > #TABS then return end
  if index ~= the_tab then
    the_tab = index
    save_state()
    give_back_the_view()
    -- **The sheet is washed and the strip is said again afterwards** (0.192.49): `ui.clear` paints white over the whole page and what the
    -- system had marked of the strip of tabs is lost with it, that is, the number of the chosen tab is written
    -- again after the wash and before composing the page (seen in the emulator: the chosen tab was the one from before).
    if tabs ~= nil then tabs.index = 0 end
    ui.clear(15)
    build_the_view()
    layout()
    if tabs ~= nil then tabs.index = the_tab end
    mark_the_page()
  end
  if tabs ~= nil then
    tabs.index = the_tab
    ui.focus(tabs)
  end
  ui.present('gl16')
end

-- ------------------------------------------------------------------ the app

load_state()
build()
build_the_view()
layout()
say_the_note()
ui.focus(tabs)
ui.present()

-- **The radio has to be asked for before anything else**: if this board has none, the page says so and does not fake an empty air. The
-- `begin` is idempotent and the kernel may have done it already (docs/30, docs/50).
if lora ~= nil then
  local ok, err = pcall(lora.begin)
  radio_ok = ok and (err ~= false)
  if not radio_ok then note = 'the radio did not answer' end
else
  note = 'this board has no LoRa radio'
end
say_the_note()
if not radio_ok then repaint_the_page('gl16') end

function on_resume()
  give_back_the_view()
  ui.clear(15)
  build_the_view()
  layout()
  if tabs ~= nil then ui.focus(tabs) end
  repaint_the_page('gl16')
end

function on_resize(w, h)
  wid, hei = w, h
  give_back_the_view()
  ui.clear(15)
  build_the_view()
  layout()
  if tabs ~= nil then ui.focus(tabs) end
  repaint_the_page('gl16')
end

-- **An app that goes to the background does not leave the radio on** (0.192.49): the chip in reception spends milliamps and what is
-- behind a card is not being looked at; what listens again is the finger that presses `Listen` again (docs/30, docs/50).
function on_pause()
  stop_the_radio()
  save_state()
end
function on_save() save_state() end
function on_close()
  stop_the_radio()
  save_state()
end

-- **The loop**: a piece of sweep, two seconds of listening, and the rest letting the kernel turn. What is not done is painting again
-- a page that has not changed: this glass animates nothing and every pass pays its own waveform (docs/30, docs/85).
--
-- **And while a menu is unfolded nothing is measured** (0.192.49): the card of the menu is painted on the pixels of the page and a
-- sweep that ended now would repaint it underneath, that is, the card would disappear with the first pass. What is done is
-- waiting for it to fold —the system folds the menu when an entry is chosen or when the finger touches outside— and coming back afterwards.
local open_was = 0
while not quitting do
  ui.present()
  -- **The inversion of the strip is said again if somebody has moved it** (0.192.49): the circle of the system walks along the stops of the
  -- page and the menu can leave it on another one, and a tab that says one thing while the page shows another is the
  -- worst a strip can do. Writing the number that belongs there only when it differs costs no pixel when it is already there.
  if quitting then break end
  local open = (bar ~= nil) and (bar.open or 0) or 0
  if open ~= open_was then
    -- **A menu that opens is not repainted underneath** (0.192.49): the card of the system is painted on the pixels of the page and the
    -- system has already composed what was in front of it; drawing the canvas again now would put it over the card and what
    -- would be read is a card cut in half. What has to be done is the opposite —putting the canvas back when the card
    -- has folded—, and meanwhile the bar has the whole height so that the drop-down fits in it (docs/30, docs/90).
    open_was = open
    if bar ~= nil then bar:resize(wid - 2 * MARGIN, (open > 0) and hei or geometry().bar) end
    if open == 0 then repaint_the_page('gl16') end
  elseif open == 0 then
    if mode == 'scanning' then
      sweep_a_little()
    elseif mode == 'listening' then
      if listen_a_little() then repaint_the_page('gl16') end
    end
  end
  sys.delay(50):await()
end

-- **A page that leaves leaves clean paper** (0.192.49): the controls first, because a bar that still owes pixels is painted over
-- the wash, and the radio is at rest already since the `Close` (docs/30, docs/90).
stop_the_radio()
local kids = ui.root().children
for i = #kids, 1, -1 do kids[i]:release() end
ui.clear(15)
ui.present('gld16')
console.print('lora: closed')
