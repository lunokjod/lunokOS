# 95 · Measurements on the board (field sheet)

This sheet is what has to be measured **on the hardware**, what each number is for and where it goes
once it has been taken. It is born from `docs/90`, and when a number is taken here it is copied to
the document it belongs to and erased from this list.

House rules, which apply to every number here:

- **A number without "measured on the board" and without what it was measured with does not exist**
  (docs/80).
- Every measurement carries **the date** and **the board** (v1.0 or v1.1, docs/50).
- If a measurement does not come out the way "it should come out" says, **that is also a result**: it
  is noted down and work is opened, the row is not erased.
- To measure durations from inside an app, **always `sys.time_ms()`** and never `time.now()`
  (docs/60): the latter jumps when a sync arrives.

---

### What is still to be measured on the camera (1.1.0, docs/47)

Everything here is written and compiled, and **none of these numbers has been taken on a board**:

- how long the **first boot** takes to make the EC P-256 certificate (in the emulator there is no
  mTLS and it cannot be known);
- that the **fingerprint** that comes out on the console is the same before and after a reboot (it is
  now always computed over the certificate DER, which is the number from
  `openssl x509 -fingerprint -sha256`, and that is what has to be seen in two consecutive boots);
- the **handshake** of an HTTPS connection on the ESP32, which is what decides whether a control page
  is brisk or not;
- the **fps** of a `/stream/` at VGA (the code allows ten; what the board gives is not what the code
  says);
- the **mA** with the camera on, asleep and taking a photo with the flash —the cell is 270 mAh and it
  is the number that says how long a camera lasts in a stint—;
- the **time to open the sensor** after a `sleep` (it is given by `/status/` with `asleep`, and it is
  what another board has to know before asking for a photo).

## A · The clock and sleep (what is most missing)

### A-1 · Where the time comes from and what can wake the board (1 minute)

```
lua
console.print('now ' .. time.now() .. ' from ' .. time.caps().source
  .. ' (wake ' .. time.caps().wake .. ')')
console.print('wake ' .. power.caps().wake .. ' source ' .. time.caps().source)
exit
```

The first line has to say `from rtc` —the `wake` of `time.caps()` only says whether the board can
wake from some clock—, and the second is the one that gives the words: it has to say
**`wake timer, clock source rtc`**. If it says `soc` or `none` instead of `rtc`, the BM8563 has not
been read and **it is not worth measuring anything else in this section** until that says `rtc`.

**Done on 31/10 on the Paper**: `now 1793483079 from rtc (wake yes)` and `wake timer, clock source rtc`.

| What to note | Where it goes |
|---|---|
| `source` = `rtc` / `soc` / `none` and the `wake` line | `docs/50` (Paper clock), `docs/90` step 4 |

### A-2 · **The measurement missing since day one**: ten minutes of deep sleep on battery

It answers three questions at once: whether the current really **drops** when the board turns off,
whether **the chip's alarm turns it back on**, and **how much** the chip's quartz **drifts**.

```
power idle on
lua
alarm.at({in_ms = 600000, raise = true, persist = true})
power.sleep({mode = 'deep', in_ms = 600000})
exit
```

And right then **unplug the USB cable** (if you do not unplug it, the board does not drop and what is
measured is the chip's timer, not the quartz). Once the *Sleep after* time has passed with nobody on
the console —five minutes if the dropdown has not been touched, and it can be lowered with
`cfg idle 5`—, the kernel turns itself off until the alarm; after ten minutes the board has to turn
on **all by itself**, boot and show `ALARM wake up … late N ms`.

Then, with the cable plugged in:

```
power last
log
```

| What to note | Where it goes |
|---|---|
| `power last` says **`(clock)`** → the current dropped and it was the quartz. If it says `(timer)`, the board **did not** turn off (the cable was plugged in) | `docs/50` §"Really turning off" |
| The `+N ms` (or `−N ms`) number for ten minutes, and the alarm's `late N ms` | `docs/60` §Precision and the row "Precision of delivery" |
| Whether the board has turned itself back on (yes / no) | `docs/90` duty 2 ("measure the idle policy on the board") |

**Three runs**, not one: one of ten minutes, one of an hour and one of eight hours if possible (a
night). What matters is whether the error **grows with time** (quartz drift) or is fixed (boot
cost).

**On 31/10 it was tried with the cable plugged in** and it came out `woke on the timer`: that means
the board **did not** turn off, and that A-2 is still pending. It is a good sign anyway: `(timer)`
with cable and `(clock)` without are the two halves of the same test.

### A-3 · The counter's minute granularity (5 minutes)

The chip's counter, when the wait exceeds 255 s, counts **whole minutes** and can fire up to a minute
early (docs/60). It has to be known for real to decide whether it is worth arming 255 s + the rest.

```
lua
alarm.at({in_ms = 330000, raise = true, persist = true})
power.sleep({mode = 'deep', in_ms = 330000})
exit
```

(330 s are 5.5 minutes: the plan is 6 minutes on the clock.) Once awake:

```
power last
```

| What to note | Where it goes |
|---|---|
| The `late` / drift number: if it comes out between `−60 000` and `+0 ms`, the granularity is one minute as the chip's sheet says | `docs/60`, and it decides whether it is armed in two runs |

### A-4 · The sleep that does **not** arrive on time (2 minutes)

It has to be stated, not measured as a drift: a sleep that is cut short proves nothing about the
clock.

```
sleep deep 600000
```

and, before ten minutes pass, **press PWR** (or plug the cable in):

| What to note | Where it goes |
|---|---|
| That `the sleep was cut short by …` comes out and that `power last` carries `cut short` | It is already in `docs/60` (31/10); it is checked again here |

### A-5 · Delivery precision with the system awake (2 minutes)

```
lua
local t0 = time.now_ms()
alarm.after(2000)
--
print('late ' .. (time.now_ms() - t0 - 2000) .. ' ms')
exit
```

| What to note | Where it goes |
|---|---|
| The number of milliseconds (`late N ms`) | `docs/60` §Precision |

**Done on 31/10 on the Paper: `late 0 ms`.**

### A-6 · The twenty-second sleep from an app (2 minutes)

```
lua
local t0 = time.now_ms()
power.sleep({mode = 'deep', in_ms = 20000}):await()
print('the wake was ' .. (time.now_ms() - t0 - 20000) .. ' ms off (positive is late)')
exit
```

It sleeps twenty seconds and, on returning, says how far off the wake was.

| What to note | Where it goes |
|---|---|
| The number, and whether it says `hour from: rtc` | `docs/60` §Precision, next to A-5 |

**Done on 31/10, with the cable plugged in** (that is, **chip sleep**, not quartz): `woke on the
timer, +1191 ms` and `+1236 ms` in two runs, with the boot cost inside. The kernel already subtracts
it (`hal::wake_error_ms`), so **it has to be repeated with the new firmware** to have the clean
number. What did come out clean: `a wait of 1000 ms took 1002 ms of the clock` (0.2 %, four times
less than the 6 % the sleep seemed to be).

### A-7 · **The RTC memory survives sleep** (3 minutes)

**First something is written to it**, or what is read is 7 168 zeros and nothing has been proven:

```
lua
f = fs.open('/rtc', 'w') f:write('hola') f:close()
exit
hexdump /rtc
```

Then `sleep deep 20000` (or the A-2 alarm) and, on returning, `hexdump /rtc` again: the same bytes
have to be there.

| What to note | Where it goes |
|---|---|
| Yes / no it survives (and whether the chip clears it when the current drops) | `docs/50`, `docs/70` (`/rtc` row) |

### A-8 · `poweroff` for real (2 minutes, no cable)
Without cable: `poweroff` → the board has to turn off completely (the screen is not there, so it is
noticed because **the console disappears**). Press PWR → it boots and `power last` **must not** say
any new drift.

With cable: `poweroff` → the current does not drop and the chip stays in deep sleep; since 0.189.24
the sleep arms **`ext0` on GPIO38**, so pressing the dial key has to wake it again. If it does not,
note it down: it is what says whether the arming happens before the current drops.

| What to note | Where it goes |
|---|---|
| On battery: it stays off and the button brings it back (yes / no) | `docs/50` §"`poweroff`: turning off without coming back" |
| With cable: the key wakes it (yes / no) | `docs/50` §"Turning off everything that can be turned off" |

### A-10 · **The `deepsleep` consumption**, which is the only thing that decides its use (10 minutes, with a USB meter)

0.189.25 leaves the board **on and asleep** with a key to come back, and the number that makes it
usable or not is **what it consumes at rest**. It is not measured, and that is why docs/50 says "days
and not months" and not a number.

1. With the cable and a USB meter: note the consumption at the prompt, with the radio on and off.
2. `deepsleep` and leave the meter still for a minute: **the rest number** (chip + PSRAM in
   self-refresh + the regulators; half of that current is the PSRAM and not the chip).
3. Press the dial key: the board has to come back **by itself** (if a reset is needed, the `ext0` has
   armed nothing and it is an error and not a number).
4. On battery, and with the meter in series: the same two numbers, which should match those of points
   1 and 2 except for what the charger consumes.
5. Note it in `docs/50` §"Turning off everything that can be turned off", changing "a few milliamps"
   for the number. **The decision whether that is enough for an e-reader** belongs to the owner, with
   the number in hand.

**And there are two rests and not one** (0.200.69). The `poweroff` **releases the latch**: the current
drops and only the BM8563 remains with the coin cell — **that is the number the v1.1 sheet announces
(10 µA at 3.7 V) and the v1.0 announces none** —. The policy's `deepsleep`, on the other hand,
**holds the latch** so that a key can bring the board back, that is, it is another number and a
bigger one (chip asleep + PSRAM in self-refresh + the SY7088 and its regulators). The meter has to
give both, and the first point of the list is the one compared with the manufacturer's sheet.

| What to note | Where it goes |
|---|---|
| The rest in mA **with the latch held** (`deepsleep`) and **with the latch released** (`poweroff`) | `docs/50` |
| The rest in mA (cable) | `docs/50` |
| The rest in mA (battery) and the days that come out of it with 1 150 mAh | `docs/50`, `docs/90` |
| Whether the key really wakes it | `docs/50` (and if not, an error in `docs/90`) |

### A-11 · Flash at 80 MHz, and the two sides that were in charge of it (done, 5/12)

This board's flash was running at **40 MHz** and said so: the image header (`firmware.bin` and
`bootloader.bin`, byte 3, low half at zero) and the boot (`SPI Speed : 40MHz`). Meanwhile,
`sdkconfig.defaults.m5-paper-idf` said `CONFIG_ESPTOOLPY_FLASHFREQ_80M=y` and **did nothing**,
because the one that writes the header is `board_build.f_flash` of `boards/m5stack-paper.json`. Two
truths in two files.

0.200.69 sets both to 80 and tries it on the board:

```
I (13) boot.esp32: SPI Speed      : 80MHz
I (823) boot: Loaded app from partition at offset 0x10000
lunokOS 0.200.69  m5stack-paper
```

**Proven**: it boots, loads the app and reaches the first turn, with the image (byte 3 = `0x4F`) and
the bootloader saying the same. **What is not proven** is the margin: a board with a flash that does
not reach eighty, what it would do is not boot, and that would be said by the first boot (and it is
recovered by flashing the two files at forty again — the ROM enters download mode anyway). If some
unit went crazy with the disk, the first thing to try is going back to 40.

### A-9 · The FRAM answers and holds without current (5 minutes)

The **FM24C02** is the chip that does not need current, and what the board has to say is that it is
there and that it can be written to.

```
hexdump /fram
lua
f = fs.open('/fram', 'w')
f:write('hola fram')
f:close()
exit
hexdump /fram
```

Then, **remove the cable and the battery** (or wait for the chip to lose power) and come back:

```
hexdump /fram
```

| What to note | Where it goes |
|---|---|
| That `/fram` comes out in `mounts` (it means the chip has answered at 0x50) and that the bytes are still there after removing the current | `docs/50` (FM24C02 row), `docs/70` (`/fram` row) |
| If `mounts` does **not** list it, the chip does not answer and the code must not be touched: hardware first | `docs/90` |

---

## B · The battery

### B-1 · Millivolts against the multimeter (10 minutes, two points)

It answers whether the ×2 divider on GPIO35 and the ADC tell the truth (docs/50).

1. With the battery **full** (or charged recently): probe on `BAT` and on `GND`, note the mV.
2. `lua` and `power.battery()` (it says `mv`, `pct` and `charging`; `charging` can be `nil`, which
   means "this board does not know").
3. Repeat **at half** (let it go down for a while).

| What to note | Where it goes |
|---|---|
| mV multimeter / mV the system says / % of the curve, at both points | `docs/50` (Battery row), `docs/90` step 5 |
| **What it costs to read it**: the `power.battery` row of `stats` (in the emulator it is **400 µs** for four ADC conversions and ~1 ms of characterisation the first time) | `docs/50`, `docs/85` |
| Whether the factor needs correcting (today `{35, 2}` in `lib/hal_paper/`) | One line of the HAL |

**Seen on 31/10, with the cable plugged in (that is, charging)**: `4246 mV, 100 %`. The 4 246 mV are
above a full cell —it is the charger— and that is why **this measurement is only valid with the cable
out** and with the multimeter beside it.
### B-2 · The TimerCamera-F divider, which is the manufacturer's and not this one's (1.0.20, 10 minutes)

**This board has never been measured**: what the HAL does is what the manufacturer's library says —
`raw_to_voltage(raw) / 0.661`, that is `{38, 1000, 661}`— and what is needed is the same B-1 case with
its 270 mAh cell: probe on `BAT` and on `GND`, `power.battery()`, and the two numbers side by side.

| What to note | Where it goes |
|---|---|
| mV of the multimeter against the system's, with the cell full and at half | `docs/50` (the board's list, `docs/50`, TimerCamera section) |
| Whether the 0.661 is the real divider of this unit | One line of `lib/hal_timercam/` |
| **What has not been tried at all yet**: that the GPIO33 latch holds the board without cable, and that the BM8563 turns it back on at the armed time (the `Power_Class::timerSleep` path) | `docs/50`, `docs/60`, and step A-2 with this board |

---

## C · The disk

### C-1 · What a flash or card read costs (5 minutes)

`docs/85` uses **1 ms** for flash and double that for the card: it is an approximation until someone
measures it.

```
lua
t = sys.time_ms(); for i = 1, 50 do fs.read('/res/hola.txt') end; console.print((sys.time_ms() - t) / 50)
exit
```

(The prompt lines are **128 B**: a longer line has to be split in two, and that is why the `print`
here carries no word.) The same with a file on the card (`/sd/…`, replacing the path), and an atomic
write —a temporary one alongside and a rename— with `fs.write`:

```
lua
t = sys.time_ms(); for i = 1, 20 do fs.write('/data/lua/t.txt', 'x') end; console.print((sys.time_ms() - t) / 20)
exit
```

| What to note | Where it goes |
|---|---|
| ms per flash read, card read and per write | `docs/85` (row "Cost of a read"), `docs/70`, `docs/90` |

### C-2 · The card at 20 MHz (5 minutes, experiment)

Today it runs at **10 MHz** because the two changes were made together and it is not known which of
the two saved the card (docs/90 step 7).

1. Change `kSdPins` to `20000000` in `lib/hal_paper/src/hal_paper.cpp`, flash.
2. `mounts` and **ten** `ls /sd` in a row, and boot again and repeat.

| What to note | Where it goes |
|---|---|
| Whether at 20 MHz the card always mounts (ten out of ten, two boots) or fails | `docs/50` (SD), `docs/90` step 7 |

---

## D · The console and the radio

### D-1 · The serial port latency (2 minutes)

With an app that answers `pong` on disk and the board at the prompt:

```
tools/serial_ping.py --port /dev/ttyUSB0 --rounds 10
```

(`tools/serial_bridge.py` says which port it is, and it can be `ttyUSB0` or `ttyACM0`.)

| What to note | Where it goes |
|---|---|
| Minimum, median and maximum of the ten round trips, with the name of the bridge (CP2104 or CH9102) | `docs/80` §"The port latency can indeed be measured" |

### D-2 · What it costs to wait for the console (2 minutes)

The kernel says in the log, on every boot, how long it has waited for the console:

```
[D][SYS] console quiet after 12 ms
[D][SYS] console at the ceiling after 250 ms
```

The empty line and the bridge connected have to give **~12 ms**; with the cable out and the board on
battery, the GPIO3 pull-up has to do the same. If `at the ceiling` comes out, the pin is not quiet:
noise, a `break` or a bridge that is still talking. The number that counts for the user is the `boot`
of `stats` (docs/95 E-3), which has to drop about 230 ms with respect to 0.190.20.

| What to note | Where it goes |
|---|---|
| The two numbers of the log, with cable and on battery, and the `boot` of `stats` before and after | `docs/50` §The console |

### D-2b · What it costs to send a page at 80 (3 minutes)

`[I][PANEL] paint 0,0 960x540 mode 5 gld16 … (214 ms on the wire as burst, 99 ms gathering, …)` and
right after `[D][GLASS] flush gld16 799 ms`. The `paint` line already separates the wire from the
`gather`; what changes with **0.190.26** is the processor step: sending to the panel is a **wait** and
runs at 80 (`power::wait_cpu("a paint")`), while an image, a font or an epub page is **work** and runs
at 240 (`power::work_cpu`).

| What to note | Where it goes |
|---|---|
| The `gather` of the same page at 240 and at 80 (`power idle off` + `power cpu 240` / `power cpu 80`, and a whole paint) | docs/50 §The speed |
| The whole `flush` of the same page in the two steps | docs/50 §The speed |
| The milliamps of the board at rest at 80 and at 240 (if there is a clamp) | docs/50 §The speed |

The question it answers: whether the `gather` at 80 costs more time than it saves in current. The
reckoning in `docs/60` is that the panel takes 783 ms to ink anyway, so the extra `gather` should fit
inside those.

### D-2c · Light sleep: what it saves and what is lost (5 minutes)

Light sleep (`sleep light 3000`, `power.sleep({mode='light'})`) **is never used by the kernel**: it is
a manual tool, and the reason is documented (docs/60): with the APB stopped, a character arriving on
the port is lost. What is missing is the number.

```
sleep light 5000
```

| What to note | Where it goes |
|---|---|
| The milliamps with light sleep and without, with the screen still | docs/50 §Sleep |
| Whether a character written during sleep appears afterwards (a key on the console while it sleeps) | docs/60 §Sleep |
| `awake after N ms` on the line, against the 5000 requested | docs/50 §Sleep |
| The `power last` of the sleep, to know how much the timer has drifted | docs/60 §The drift |

If the characters are not lost, the next step is for the **kernel turn** (the `queue.pop` between
turns) to sleep light instead of doing `WFI`, which is where the board spends most of its time when
there is nothing to do.

### D-3 · The radio and the time for real (5 minutes)

```
wifi scan
ntp
http https://example.com
```

And, after `ntp`, `lua` with `console.print(time.caps().source)` to see whether the time comes from
the `rtc` or from the `soc`.

| What to note | Where it goes |
|---|---|
| Whether `ntp` sets the time (and `time.caps().source` no longer says `soc`), the HTTP code and how many bytes | `docs/90` step 6 (already taken as good; this is the check) |

---

## E · The keys and the memory

### E-1 · Which key is which (2 minutes)

The manufacturer's library contradicts itself between the header and the README, and that decides
whether the top key says `up` or `down` (docs/90 step 3).

```
button
lua
while true do
  local b = button.read()
  if b then console.print(b) end
  sys.delay(50)
end
exit
```

The loop gives a function to each **position** and says where you pressed, so it is enough to press
the three keys **one by one** (three fingers at once are not needed: each press comes out on the
console) and read what it says. `button` at the prompt, alone, already says which key is pressed at
that moment.

| What to note | Where it goes |
|---|---|
| For each key (left, centre/PWR, right): what the loop says (`up`, `down` or the middle one). If the top one says `down`, two lines of `kKeys` in `lib/hal_paper/` are swapped | `docs/50` (`kKeys` table), `docs/90` step 3 |

### E-2 · The memory for real (2 minutes)

```
mem
lua
local t0, peak = sys.time_ms(), 0
for i = 1, 100 do
  sys.delay(1)
  local used = sys.heap().used
  if used > peak then peak = used end
end
console.print('100 waits in ' .. (sys.time_ms() - t0) .. ' ms')
console.print('heap used ' .. sys.heap().used .. ' B, peak ' .. peak .. ' B')
exit
```

| What to note | Where it goes |
|---|---|
| `free heap`, `min free heap` and `largest block` at the prompt; and what the loop says (`heap used`, `peak`) | `docs/75` §1 and §2 |

**Done on 31/10 on the Paper**: `100 waits in 101 ms`, `heap used 37 883 B, peak 37 883 B`.
The `limit 65 536 B` that came out then was the default ceiling, because **the measurement is from
before 0.7.0**: since 0.7.0 the Paper answers **4 194 304 B** (the mapped PSRAM, docs/75) and that
line is the one that has to be read again.

### E-3 · What booting costs (1 minute)
It is the part that is left in the A-6 number when the kernel has already subtracted what it measures
itself: boot loader, banner, flash, card and settings. Right after a boot or on coming back from a
sleep:

```
lua
console.print(sys.time_ms())
exit
```

The number is **ms since the firmware starts running**, and it is what has to be known to read a wake
with millisecond precision (A-6's and A-2's).

| What to note | Where it goes |
|---|---|
| ms until the prompt | `docs/60` §Precision |

### E-4 · The PSRAM is there and an app can use it (5 minutes)

```
mem
lua
console.print('extra ' .. sys.heap().extra_total .. ' free ' .. sys.heap().extra_free)
local t = {}
for i = 1, 60000 do t[i] = i end
console.print('holding ' .. #t)
t = nil
collectgarbage()
console.print('free ' .. sys.heap().extra_free)
exit
```

It has to say `holding 60000` and, afterwards, that the memory has come back.

| What to note | Where it goes |
|---|---|
| That `mem` says `extra memory  4067 of 4095 KB usable, of 8192 KB on the chip (psram)` and that `sys.heap().extra_total` is **4194304** | `docs/75` §"The extra memory", `docs/50` (PSRAM row) |
| If `extra_total` is 0, the PSRAM has not started: check `BOARD_HAS_PSRAM` before touching anything else | `docs/90` |

**Done on 31/10 with 0.7.1**: `mem` → `free heap 162 728`, `min free heap 156 648` and
**`extra memory 4067 of 4095 KB free (psram)`** (before it said `of 8192`, which was the chip and not
what can be mapped). Since **0.8.1** the line says the **three** numbers —`4067 of 4095 KB usable, of
8192 KB on the chip`— because the first thing seen on the board was a contradiction (docs/75). The
second half remains: the table of 60 000 integers and seeing `holding 60000`.

**Checked in the emulator on 31/10 with 0.8.1** (179 of 179 tests and the three builds in `SUCCESS`):
`test_the_extra_memory_is_there_for_any_app` measures the chip at **8 388 608 B** and what the CPU
addresses at **4 194 304 B**, and the one-megabyte app fits. What is missing is the same number **read
on the board**.
### E-5 · The air (2 minutes)

```
lua
while true do
  console.print(string.format('air %.1f C %.1f %%', env.read()))
  sys.delay(2000)
end
exit
```

It has to say `air 21.5 C 48.0 %` every two seconds (the numbers are whatever the room gives).

| What to note | Where it goes |
|---|---|
| That `caps` says **`env yes`** on the Paper and that `env.read()` gives a temperature and a humidity that **match a thermometer** in the same room (±1 °C and ±5 %) | `docs/50` (SHT30 row), `docs/30` (§`env`) |
| If `caps` says `env no`, the chip has not answered: look at the log (`i2c: …`) before blaming the driver | `docs/50` |

**If the number does not match** the thermometer, the formula is not changed: the SHT30 datasheet is
what it is, and what has to be looked at is whether the chip heats up with the rest of the board
(self-heating is a known fault of this assembly and it is seen by leaving it still for ten minutes).

**What the board said the first time (1/11, version 0.10.0)**, and which is the reason this test still
has no number:

```
lunokOS 0.10.0  m5stack-paper
sd: /sd mounted, 15193 MB
i2c: read of 44 failed (ESP_ERR_TIMEOUT)

lunok> caps
  env  no
lunok> lua
lua> console.print(string.format('air %.1f C %.1f %%', env.read()))
this board has no ambient sensor
```

The chip **was there and answered its address** (the command write did not fail): what did not fit was
the wait. This IDF's driver allows **100 µs** of clock stretching and the SHT30 holds up to **6 ms**, so
the master counted it as a dead bus, reset the bus and left the sensor unannounced. 0.10.1 raises the
ceiling to **13.1 ms**; the detail and the reckoning are in `docs/50` ("The bus has to let the chip hold
the clock").

**And with 0.10.1, on 1/11, the board says**:

```
lunokOS 0.10.1  m5stack-paper
sd: /sd mounted, 15193 MB

lunok> caps
  env  yes          (14 of 18: the row goes from "no" to "yes")
lunok> lua
lua> console.print(string.format('air %.1f C %.1f %%', env.read()))
air 21.1 C 63.5 %
air 21.1 C 63.5 %
```

Two reads in a row the same and with no `i2c:` line in the log: **the sensor answers and the
measurement arrives whole with both CRCs good**. What remains of this test is **one** thing, and it is
what no firmware number can say: that these 21.1 °C and this 63.5 % **match a thermometer** in the same
room (±1 °C and ±5 %).

### E-6 · The touch (5 minutes)

What is measured here is **in which frame this chip counts** —which is what the Lua call needs to
know— and **the sample rate**.

```
# at boot, before the prompt, one line comes out:
touch: GT911 at 0x5d, config 66, 540x960, 2 fingers
```

**What the board said on 1/11 with 0.11.0**: that line and, before it, an
`i2c: read of 14:8140 failed (ESP_FAIL)` that **was noise and is no longer there** (0.13.0): asking an
address where nobody is is not a fault, and the bus now has `present(address)` —a one-byte read that
says nothing— so that the probe asks who is there before reading its product. That is, this unit
**answers at 0x5D** (not 0x14), its configuration is **66**, it counts in a frame of **540 × 960** and
it is configured for **two fingers** and not five: `touch.caps().points` gives 2, which is what the
chip will really report.

**The frame, closed on 1/11 with 0.18.1**: four touches, one at each corner of the factory portrait
page (270), reading the first frame of each touch that the console said:

| Touch | `raw` of the chip | Page |
|---|---|---|
| top left (the clock) | `46,28` | `46,0` |
| top right | `515,49` | `515,21` |
| bottom left | `31,926` | `31,898` |
| bottom right | `500,920` | `500,892` |

`x` grows to the right and `y` downwards, the same way the page is drawn: **no quarter turn and no
mirror**, and with the factory page the rotation is **zero** (`kChipPage = 270`). What made this hard
to find was not the chip but a rotation error of mine in a chain —a touch on the clock came out at
`539,900`, bottom right— which is explained in `docs/50` and has a test on the PC. The console line that
said so **has been removed** (0.18.2): one line per touch is not a console that can be used. For another
board or another panel, it is put back in the same place.

**On 1/11 with 0.19.0, an app that read the panel** (a minute of finger on the screen): the boot line is
the one above, and what the console said is what was wanted to be seen:

```
glass 540 x 932, up to 2 fingers
long at 294,171 after 1002 ms
#0 432,323 s28  #1 104,787 s30        (six turns in a row while the two fingers did not move; on the sixth, 427,330 and 110,784)
```

Three things are measured here: **the two points at once** (the chip gives two and the call returns
both, each with its own contact size), **the long-press gesture** with its duration —1002 ms, that is,
the 1000 ms threshold is met with the board's data and not with the emulator's— and **that the points do
not freeze**: while the finger does not move the coordinates repeat (which is what it has to do), and
they move as soon as the finger moves.

**The emulator already simulates the chip (1/11, 0.24.0)**: `--touch` gives the emulator a GT911 in this
unit's frame —540 × 960, two fingers, sizes 28 and 30— that costs **400 µs per turn with no finger and
2 550 with two** (three transactions at 100 kHz) and that **gives the frame once per sweep**, so a reader
faster than the screen reads "nobody" (docs/85). The two things missing here can be compared with it:
the `touch.read` row of `stats` and the frames the finger counts. **And since 0.174.4 the kernel asks the
chip once per sweep** —ten milliseconds, what the screen takes to have something new— and not on every
turn: the 400 µs are paid ten times per second and not once per turn, which with a one-millisecond turn
was 80 % of the processor (docs/50).

| What to note | Where it goes |
|---|---|
| **The sample rate**: drag the finger quickly from one side to the other and count how many frames the chip gives in a second. `M5GFX` deduces the Hz from `0x8056` (`5 + (byte & 0x0F)`); this number is what is compared with what the finger counts | `docs/50` |
| **The cost of a read**: `stats` and note the `touch.read` row. In the emulator it is **400 µs** with no finger and **1 830 with one finger** (the state, the frame and the zero, at 100 kHz, docs/50) and on the board it has to be the same or more, because the bus is shared with the clock, the FRAM and the SHT30. **The row counts chip reads and not turns** (0.174.4): one read per sweep, ten per second, and what is compared with the board is the number of reads and what each one takes | `docs/50`, `docs/75` |
| If the line does not come out or says `no answer at 0x14 or 0x5D`, look first at the I2C log (`i2c: …`): the touch goes on the same bus as the clock and the sensor | `docs/50` |

### E-7 · The panel: the handshake and the first page (5 minutes)

The controller answers over SPI and what is measured here is **whether the image arrives whole and
straight**, which way the levels go and how long a `gc16` takes. The boot line is the whole handshake:

```
panel: 960x540, image at 0x001236e0, words 03c0 021c 36e0 0012 6d35 7374
```

**What the board said on 1/11 with 0.12.0**: exactly the line above, and the number that makes it
trustworthy is `0x001236e0`, because it is **the address the manufacturer has written by hand in its
driver** (`_tar_memaddr = 0x001236E0`) when it stopped trusting `GetDeviceInfo`. That the controller
returns the same one to me means that what I read and what is on the screen are the same board. The four
following words (`03c0 021c` = 960 and 540, and `36e0 0012` = the address) are the ones checked by eye.

**And the page comes out straight with 0.13.0** (said on the board on 1/11): the frame, the 16-level
scale and the five squares arrive whole after sending **a single data preamble per frame** instead of one
per word. What is still not measured is the `gc16` time and the direction of the levels: the number a
test page will say when it is run again.

**And the second of ramp is only paid by a cold screen** (0.190.22): `It8951::begin` asks the BUSY line
before `power_on()`; if it is high, it arms the controller without cycling the rail and the log says
`[I][PANEL] the panel was already up: the second of ramp is not owed`. The `boot` of `stats` has to drop
~1 s on a reboot or a wake with the rail kept (the `[I][PANEL] busy reads 1`); if the second is paid,
the screen was cold (the battery, the `poweroff`) or the `rest()` of the shutdown had put it to sleep.

Before that, the handshake failed in four ways and each one has its name in the log. It serves not to go
back there:

| Line | What it means |
|---|---|
| `SYS_RUN did not go out: busy stayed low (busy reads 0)` | the panel rail (GPIO23) has not come up: the manufacturer waits **1000 ms** there and 100 is not enough |
| `…: bus refused the prefix` | `ESP_ERR_INVALID_ARG` from `spi_master.c`: a `CS_KEEP_ACTIVE` without `spi_device_acquire_bus()` |
| `…: the pack-write register did not take` | register `0x0004` has not accepted the write |
| `GetDeviceInfo did not come back (…; words …)` | the read of the 20 words did not come back; `ffff` is a MISO high, `0000` a low |

**And the error that cost the crooked page**: `LISAR` is not `0x0200`. The real addresses are in the
manufacturer's `utility/IT8951_Defines.h`, which writes them as sums and not as numbers:

| Register | Manufacturer's sum | Address | What happened with mine |
|---|---|---|---|
| `LISAR` (low word) | `MCSR_BASE_ADDR (0x0200) + 0x0008` | **0x0208** | it wrote to `0x0200`, which is **`MCSR`**, a converter status register |
| `LISAR` (high word) | `+ 0x000A` | **0x020A** | it wrote to `0x0202` |
| `LUTAFSR` | `DISPLAY_REG_BASE (0x1000) + 0x0224` | **0x1224** | it asked at `0x0000`, so `display.idle()` never finished |

**On 1/11 with 0.19.0, the test page** (a frame, a 16-level scale and five squares):

```
panel: 540x960 turned 270 (glass 960x540), image at 0x001236e0, words 03c0 021c 36e0 0012
ui: view 540x932 at 0,28, 251640 bytes of canvas

view 540 x 932 at 0,28, 16 levels
2 region(s) with damage
paint asked; waiting for the glass
done in about 120 ms
```

The **two regions** are the two qualities the page asks for (the border and the squares on one side, the
sixteen-level scale on the other), and it is what question 4 wanted to see: a single `present` that
carries two.

**And one thing this number does not say, and which has to be said clearly: `~120 ms` is not the paint
time.** The app waits 120 ms **itself** (`sys.delay(120)`, because the first `LUTAFSR` read is no good)
and then asks `ui.idle()`; what the number means is "at 120 ms it was no longer painting", and the `+120`
in the sum is that same wait. With the manufacturer saying **450 ms** for `GC16`, a 120 ms wait **cannot
measure it**: the loop comes out on the first question. To have the number for real one has to count
from before the `present` and not take the first read as good: until 0.19.1 **this number did not
exist**.

**And since 0.19.2 it can be taken, because the two halves of the problem have been closed:**

- **The driver no longer says it has finished before the engine has started.** It keeps **when the
  paint was asked for** and does not answer yes until **20 ms** have passed (`kEngineStartMs`, in
  `it8951.cpp`). It is a **guard and not a measurement** —nobody has timed how long the engine takes to
  mark itself busy, and the number can only make the answer later, never earlier—, and it also serves
  for the wait of the previous paint, which had the same hole: a `present` of two qualities could send
  the second on top of a first that had not yet started.
- **The app counts from before the `present`** and asks every 10 ms, with no sleep in between. The line
  it prints now is `the ink took %d ms` and **that is what was wanted to be measured**.

**The first real number, measured on the board on 1/11 with 0.19.2:**

```
2 region(s) with damage, du and gc16
the ink took 1985 ms (asked with a poll of 10 ms)
```

**What is inside this 1985 ms**, because it is not a single thing: the clock starts **before** the
`present`, so it includes (a) the SPI sending of the two regions —the `du` one is the whole page,
**251 640 B**—, (b) the `du` paint, (c) the wait for the previous paint inside the second `flush` and
(d) the `gc16` paint of the scale. They are **two paints in a row** and not one.

**And the number does not match the manufacturer, and that is the result**: 450 ms for a full-page
`gc16` would mean about 0.6 s for this page, and what has been measured is **three or four times more**.
It is not yet known whether what costs is **the engine, the sending or both**, and the measurement that
separates them is a test square: it paints **a single quality per `present`** and since 0.19.3 it prints
`painted with du in N ms` and `erased with du in N ms` for a 40 × 40 square —about 800 B of transfer,
so what comes out there is **the engine and nothing else**—. With the two numbers side by side, what is
left is the sending, and it can be attacked separately (the bus width and the frames per row, `docs/50`).

**What is to be seen in it, and what is not.** The number **includes the two paints of the page** (the
`du` one and then the `gc16` one, which cannot go at the same time), so what is to be expected is the
**sum**: about 120 + 450 = **570 ms** if the manufacturer's numbers are this unit's. To separate them,
the test is to paint **a single quality** per `present` (a three-line app, or the test square, which
already paints one mode at a time).

**The emulator breaks it down, and what comes out is a clue and not an answer (1/11, 0.23.0)**: the ink
model (`docs/85`) does this page in **1 954 ms** —570 of ink, 1 227 of wire and rows for the `du` of the
view (540 × 932) and 157 for the `gc16` of the scale—, **1 970 ms** the whole path measured in the
emulator the same day, and to square it with the board's 1 985 one has to assume that **a row costs a
millisecond outside the wire**. That millisecond is what is not measured, and the two questions that
close it are what an `spi_device_transmit` of a 480 B row costs and how many rows fit in a single
transaction. The test that separates it is to paint **a thin line along the whole screen** (960 × 2, some
960 rows of one byte) and a **thin column** (2 × 960, that is a row of 270 bytes for each side): if the
column comes out much more expensive than the line, what is paid is the row; if they come out the same,
what is paid is the byte.

**And a second thing this run has uncovered**: that page was drawn with **`du4`** —the border, the white
and the squares— and `du4` is, precisely, one of the modes that up here is measured as **not painting**.
The page seen on the board with that version may be the one from the previous version. Since 0.19.1 the
page uses `du` for the fast regions and `gc16` for the scale.

**On 1/11 with 0.19.1, the same page with `du`** (and looking at the screen):

```
view 540 x 932 at 0,28, 16 levels
2 region(s) with damage
paint asked; waiting for the glass
done in about 120 ms
```

The output is the same —**two regions**, because regions of the same mode join: the page and the border
with `du` on one side, the scale with `gc16` on the other— and **the page is whole**: said by whoever
looks at the screen, "I see no problem in the redraw". So the one that was not painting was **the mode**
and not the composition path nor the view size, and what 0.19.1 changes is the mode. `du4` continues, as
a measurement, saying what the test square said (it did not paint), and **it has not been tried again**
with this page: if some day one wants to know whether it paints "sometimes", the test is to paint two
halves of the page, one with each mode, and look at which one is there.

What to note:

| What to note | Where it goes |
|---|---|
| **Whether the page comes out straight**: a test page draws a frame, a 16-level scale and five squares. The first time (1/11) it came out **crooked**, and it was not the image address: it was that a `0x0000` was sent in front of **every** word inside a frame with CS held, that is double the bytes per row. The manufacturer can do it because it raises CS on every pair of words and the controller resynchronises there (see `docs/50`, "CS does not stay low…") | `docs/50` |
| **Which way the levels go**: the manufacturer leaves the screen white by writing `0x0000FFFF` to the gram, so **15 is white and 0 is black** in this controller | `docs/50`, `docs/30` (§`display`) |
| **Which mode can really be used.** Measured on 1/11 with a test square and the 4-bit image: `gc16` paints (the whole page came out white and straight) and **`du` paints but does not clean** —a black square erased with `du` leaves the grey trace and, after a while, the page has darker zones and the borders of the previous times—. **`du4` and `a2` painted nothing**: the `present` answered `true` and the screen did not change. Practical consequence: painting with `du` and **erasing with `gc16` over the same region** is what leaves the white clean while costing only the region. **The test square erases with `du` on purpose** (4/11): the page is about the damage, and with `gc16` on every square it ended up **cleaner than it had started** —the trace it was supposed to leave, it removed again itself—; now one square out of twenty erases with `gc16`, so that the two qualities are seen side by side. **The emulator is more optimistic than this unit**: it simulates the flicker of `a2` and the trace of `du4` from the manufacturer's sheet, and here what is needed is to look again at whether the screen does them (docs/85) | `docs/50` |
| **How much ghost a `du` leaves, in levels**: paint a sixteen-level step with `gc16`, repaint it white with `du` and look at what difference remains between the bands. It is the number that sets `keep_of_16` in `emu_ink.cpp`: today **five sixteenths** for `du` and **seven** for `du4`, **one** for `gld16`, with a dirt ceiling of **four** that counts `dirt >> 2` sixteenths in the mix (docs/85). And the grain: five pixels in a thousand miss a level or two on `du` | `docs/50`, `docs/85` |
| **The time of a `gc16`**: a page that counts the milliseconds of its `present` says `the ink took N ms`, counted **from before the `present`** until `ui.idle()` says yes. The manufacturer documents **450 ms** for `GC16` and **290 ms** for `A2`, and the page carries **two paints** (du and gc16), so the number is the sum. The first `LUTAFSR` read was no good —the engine does not mark itself busy at the same instant, and the measurement said `0 ms` on 1/11 with the page still moving ink— and since 0.19.2 the driver does not let it answer before 20 ms | `docs/50`, `docs/75` |
| **The `init`**: the first `kInit` is the two-second one and the one that clears the ghost; it must not be used for anything else | `docs/30` |
### E-8 · The widget layer on the board (5 minutes)

What is measured here is **that the composition and the damage do not depend on the screen**: the same
lines on the board as in the emulator. The boot line says the view size and how many bytes the app's
canvas has:

```
ui: view 540x932 at 0,28, 251640 bytes of canvas
```

They are **540 × 932** (960 minus the 28 of the bar back then) and **251 640 B**, which are the same
bytes `docs/75` counted for a four-bit page: `540 × 932 / 2`. **Since 0.52.0** the bar is 48 rows, the
view is **540 × 912** and the canvas **246 240 B**; the measurement below is the one from 1/11.

**On 1/11 with 0.19.0, two canvases and a button on the board**:

```
layers: view 540 x 932 at 0,28
layers: 1 draw of the panel, and the page is on the glass
layers: 1 draw of the panel after a present with nothing new
layers: 2 draw of the panel after the button moved
layers: button is canvas 120x40 at 30,20, its father is slot 3
layers: the box that holds it is canvas 160x60 at 20,60 and has no view of its own
layers: after the dot went away, canvas (gone)
```

**And they are exactly the same six lines the emulator gives** (`program --board m5stack-paper
--display --script …`), number by number: the counts `1 / 1 / 2`, the father at **slot 3**, the frame
with no view and `canvas (gone)`. That is, the widget layer does not depend on the screen: what is
tested on the PC is what happens on the board.

**And the test square with 0.19.0**:

```
square at 443,110 44x44 (du), 1 region(s) with damage
painted, 0 region(s) left, idle says true
```

One region per square, and none left behind. The `idle says true` is right after the `present` and says
what it has to say: a `du` of a 44 × 44 square is not a page.

### E-9 · What it costs, with `stats` (2 minutes)

The first measurement of anything slow is this one, and no stopwatch is needed: `stats` gives **how many
times, how long, the average, the minimum, the maximum and when the last one was** for each door of the
system, and three lines that close it —the kernel turns, the app's turn and the sum of the doors against
the life of the system— (docs/30).

```
lunok> stats reset     # the measurement of one run and not of a lifetime
lunok> run <app>
lunok> stats
```

**What to look for in it**:

| Symptom | What it means |
|---|---|
| A door with many calls and a high total | the path goes through there too many times: one looks at who calls it |
| A door with few calls and a high **maximum** | there is a slow call now and then: the minimum says whether it is always or only sometimes |
| `doors` near 100 % of the life | the system does nothing but wait for devices: the bottleneck is in the hardware |
| `lua.run` high and `lua.own` low | the app spends its time asking for things, not computing |
| `turns` high with `kernel` low | the kernel turns many short rounds: what it waits for is an event |
| `lua.own` of a known loop | **the price of one instruction of this interpreter**: a loop of ten thousand additions and the `lua.own` row gives the ns per instruction that have to go into `--lua-cpu` (today the model says **60 ns at 160 MHz**, docs/85). Since 0.169.3 there is no need to write the loop: **`run luaperf`** measures it and says the number |
| `radio.up` with a high **total** and few calls | the stack turns on and off too much: every switching on is the radio's heap and what the board does not have if there is no PSRAM (docs/50) |
| `radio.tap` near **12 ms** on average | it is not slowness: it is the wait between pressing and releasing, and the floor for writing a key over the air |
| `radio.scan` and `radio.pair` with a **maximum** of seconds | a device that does not answer or a bonding that is refused: one looks at the log, which says which of the two |

**And the number that decides whether a turn's budget is too big is the one from `run luaperf`**
(0.169.3): the three-instruction loop that counts the bytecode —the minimum of three runs, with the
screen still— and, then, half a second of rounds to know what a batch of instructions is worth. It comes
out on the console and on the page. What 0.169.3 said, with the budget of then (100 000) and its
verdict —which later had to be corrected, further down—:

```
luaperf: two lengths, 500000 and 2525252 laps: 198 and 198 ns a lap
luaperf: 2525252 laps in 500 ms: 75.8 turns, 66.0 ns an instruction
luaperf: a turn of 100000 instructions is worth 6.6 ms, the kernel's own turn in it
luaperf: a key waits at most 6.6 ms, against the 120 ms a page of ink costs
luaperf: the budget is nothing next to the glass: do not touch it
```

That **6.6 ms is the emulator** (its 60 ns per instruction model and the 850 µs turn) and it is for a
batch of 100 000 instructions, which was the budget then. The last line of that capture **is no longer
said**: the verdict is now two lines —`a key waits at most N ms, against the 120 ms a page of ink costs`
and, depending on the number, `over 10 ms a hand waits: cut the slice with cfg turn` or `under 10 ms a
hand does not notice it: the slice is not what makes a key slow`— because the good comparison is with
the hand and not with the screen (`apps/luaperf/luaperf.lua`, 0.174.7). On the board it will be whatever
the board says, and that is why the app exists. **And since 0.174.7 the app does not carry the number
inside**: the budget is a setting (`cfg turn`, 20 000 by default) and `luaperf` reads it from
`sys.turn()`, so the line `a turn of N instructions` says the batch the board has in force.

**And since 0.2.0 the app is not one number but five probes and the counters** (26/12/2026): the lap of three
instructions is joined by a Lua call, a table write and its read back, a `string.format` and a call into the
system (`sys.time_ms`), one key of nine millimetres each plus `All the probes`, and the page carries the four
meters of `sys.stats` that are about Lua —`lua.call`, `lua.own`, `lua.run` and `kernel.loop`, since the boot—
read when the page opens and after every probe. The count of operations grows x4 until the clock sees 20 ms
and the answer is the smallest of three runs with the glass still, so the same page measures the model of the
emulator and the board. What the emulator said on that day, with the slice of 20 000:

```
luaperf: 64000 laps in 23 ms: 9.6 turns, 119.8 ns an instruction
luaperf: a turn of 20000 instructions is worth 2.4 ms, the kernel's own turn in it
luaperf: a key waits at most 2.4 ms, against the 120 ms a page of ink costs
luaperf: under 10 ms a hand does not notice it: the slice is not what makes a key slow
```

Those 120 ns are the 60 ns of the model, the turn of 850 µs inside (9.6 of them for 64 000 laps) and the
count of the bytecode: the same loop with the slice of 100 000 that 0.169.3 used gave 66 ns. The number to
read is the one of the board, and it is read with the slice in force.

**And the decision is not the one this page said**: 0.169.3 compared the batch with the 120 ms of a page
of ink and concluded that a budget of 6.6 ms did not touch anything. It is the wrong comparison, and the
owner corrected it —*"I want a system that answers the buttons and the touch quickly"*—: what has to be
short is not the turn against the ink, but the turn against **the hand**, because it is the time the
kernel takes to look again at the screen and the keys. That is why the default is 20 000 (1.2 ms in the
model) and why the app's verdict now compares what a key waits with ten milliseconds and not with the
page.

**What the emulator says and what it does not**: since 0.26.0 the emulator **pays the times of every
device** —flash blocks and card sectors, the bus and the panel ink, the three touch transactions, the
four gauge conversions— and since 0.29.0 **also the app's code** at the simulated frequency, so the rows
`flash.read`, `glass.flush`, `touch.read`, `power.battery` and `lua.own` can be compared directly with
the board's. What the emulator **cannot** say is what it does not model: the consumption, the real chip
frequency and whether the hardware does what the sheet says (docs/85).

---

### E-10 · The panel that stops answering (CS and re-arming, 0.118.9)

**The symptom, with 0.118.8 on the board on 7/11**: the boot logo comes out fine and **no further page**
ever appears —neither an app's, nor `splash boot-alt`, nor `splash hide` with `0,0 960x540`—, and the app
says it has presented the page. The log gives it away in a single line, because the engine flag is read
three times per paint:

```
[I][PANEL] engine flag 0000 -> 0000 -> 0000   (the splash)
[I][PANEL] paint 0,0 960x540 mode 7
[I][PANEL] engine flag ffff -> ffff -> ffff   (all that comes after)
```

`ffff` is not "busy": it is a **MISO that nobody drives**. The controller is not listening, which is why
it accepts the `DPY_AREA` and paints nothing, and why the screen keeps the last image: electronic ink is
bistable and needs no power to keep it. A `0000` would be the same with the line pulled low. No rectangle
fixes it, and that is why versions 0.118.6, 0.118.7 and 0.118.8 —which tried different areas— changed
nothing.

**The cause, and it is in this repository's code**: `PaperPlatform::caps()` calls `deselect_panel()`
before mounting the card —it sets GPIO15 (the panel's CS) as a normal output and holds it high, because
it is a strap pin and the panel boots **selected**, and that made the card fail (measured on 31/10)—.
That call was written when this board still had no screen driver. Since 0.115.0 the boot paints the
splash **before** anyone asks for the capabilities, so when `count_caps()` runs the panel **is already a
bus device with CS 15**, and `deselect_panel()` **takes the pin away from the peripheral**. From that
instant the controller is never selected again: all reads return `ffff` and all the `DPY_AREA` come to
nothing. The order was the whole problem.

**What 0.118.9 changes**:

1. The pin parking is only done **while the panel is not a bus device** (`panel_joined_`, which
   `display()` sets). The card still has a bus without a second listener, and the panel keeps its CS for
   the whole session.
2. And a net underneath: `It8951::flush()` already reads the flag before each paint, and a `ffff` now
   **re-arms the controller** (`revive()`: the rail down and up, the whole handshake and the whole image
   sent to a memory that has started empty), up to three attempts; if it does not come back, it says so
   and paints no more instead of painting into the void. The log sings it with
   `[W][PANEL] the panel had stopped answering; the rail was cycled and it is back: …`.

**What to note when going back to the board**:

| What to note | Where it goes |
|---|---|
| The `engine flag` line of the **first paint of an app** has to say a number and not `ffff` (the splash's `0000` is healthy: the engine flag is low when nothing is running) | docs/50 |
| **No** `[W][PANEL] … the rail was cycled` during a normal session: if any comes out, something is again leaving the controller without CS or without power, and what has to be looked at is who writes GPIO15 or GPIO23 after `display::boot` | docs/50 |
| The time of a full-page paint after the re-arming (**the rail waits 1000 ms**, the manufacturer's number): if the re-arming comes out often, what has to be fixed is the cause and not the number | docs/50, docs/75 |
### E-11 · The three sending styles, with the log (5 minutes)

**What is measured**: the same rectangle painted with the three styles, and **the number that counts is
the one of the `GLASS` line of the log** (0.189.67), which is the time the `present` call has cost —the
transfer and the command— and not the ink:

```
[D][GLASS] flush du 194 ms (rows)
```

**How it is done**:

```
panel flush rows     (and the same with burst and with 2bit)
```

and an app that paints the same thing a few times: the `loading` one will do (a 64 × 64 frame, `du`, some
four paints per second on `rows`), and a whole page is measured with any app that changes screen, looking
at the `gc16` line.

**The board, on 15/11 (0.189.68), with `splash hide` and `splash boot` and the 48 × 540 strip** —and the
number that counts is `on the wire`, the transfer alone, now that the line separates it from the previous
ink—:

| paint | `rows` | `burst` | `2bit` |
|---|---|---|---|
| **page** 960 × 540 (259 200 B; 129 600 with `2bit`) | 665 ms | 662 ms | 552 ms |
| **strip** 48 × 540 (12 960 B; 6 480 with `2bit`) | 81 ms | 24 ms | 19 ms |
| ink of the previous page, which the call pays anyway | 1 180 ms | 1 180 ms | 1 181 ms |

**And this knocks down the model the project had written**: `burst` **gains nothing on a page** (662
against 665 ms) and `2bit` saves seventeen per cent of it and not half. If the wire were the dominant
thing, `burst` should do the 259 200 B in about 207 ms and `2bit` half of that. It does not happen. On the
other hand, in a small rectangle the `burst` is indeed seen whole —**81 ms to 24**, three and a half
times—, so what eats the page **is neither the number of transactions nor the thickness of the wire**.

And the second run (0.189.69), with the wire and the work of gathering the rows counted separately, says
which of the two it is:

| paint | style | wire | gathering | total |
|---|---|---|---|---|
| page 960 × 540 | `rows` | 282 ms | 383 ms | 665 ms |
| page 960 × 540 | `burst` | 229 ms | 433 ms | 662 ms |
| page 960 × 540 | `2bit` | 111 ms | 441 ms | 552 ms |
| strip 48 × 540 | `rows` | 66 ms | 15 ms | 81 ms |
| strip 48 × 540 | `burst` | 10 ms | 14 ms | 24 ms |
| strip 48 × 540 | `2bit` | 5 ms | 14 ms | 19 ms |

**The wire is what the model said** —229 ms for 259 200 B is 1.1 MB/s, a well-used ten megahertz— and
`2bit` does exactly half of it (111 ms). And **what costs on a page is turning it**: 433 ms for 518 400
pixels is **133 cycles per pixel**, which is one PSRAM cache miss per pixel and no more. At ninety
degrees a screen row is a column of the image and the loop walks it with a jump of 270 bytes: 518 400
misses × ~100 cycles at 160 MHz = **324 ms**, which is the measured number.

**What has to be attacked, then, is not the bus but the rotation**, and there are two ways:

1. **Let the controller do the turn**: the rotation field of `LD_IMG_AREA` (the `0` this driver always
   puts there) and the image comes out in page order, contiguous in the PSRAM, without turning it at all.
   It is what the manufacturer does (`SetArea` with `_rotate` and `UpdateArea` that translates the
   rectangle). **Risk**: the code it touches (90 or 270) and the rectangle map have to be found on the
   board, and it is the piece of code that has caused the most scares in this project.
2. **Turn it in chunks** (tiles): the transpose stays in software but reads the image in cache lines
   —32 pixels per miss instead of one—, so about eight times fewer misses and some 80–100 ms instead of
   433. **No protocol change.**

**And the price of a row of the usual path is measured twice and matches**: ~100 µs of transaction per
row (282 − 229 on the page, 66 − 10 on the strip).

**The third run (0.189.70, board on 15/11)**: the rotation gathers in bands of eight rows and the bus
span becomes 3 840 bytes. The page, with the screen correct and no row shifted:

| paint | wire | gathering | total |
|---|---|---|---|
| page, `burst` | 216 ms | **321 ms** | 537 ms (was 662) |
| page, `rows` | 264 ms | **527 ms** | 791 ms (was 665) |

**The band gained a hundred and forty milliseconds and made the usual path lose a hundred and twenty**,
and the second is a regression of the driver and not of the idea: the new loop, with a single band row,
is slower than the old one. Two fixes come out of this (0.189.71): the row byte is done in the register
instead of carrying three tables per band row, and the usual path also gathers in bands (the sending is
still one row per transaction, which is what this style is).

**The fourth run (0.189.72, board on 15/11)**: the two fixes above left the number **stuck where it
was**: 321 ms of gathering with `burst` and 319 with `rows` —the regression of the usual path did get
cured, from 527 to 319—. So neither the three tables per row nor the cache were the bottleneck: **what
cost was a function call per pixel**.

The proof is in the code the compiler generates, not in a suspicion: with `-Os` —which is what Arduino
sets by default and therefore what this project compiles— an `inline` function of this size **is not
inlined**, and `objdump` said `callx8` inside the loop. With `__attribute__((always_inline))` the call
disappears. And the count of pixels of a byte, which was a variable, is now **two functions compiled from
a single write** (a lambda called with a constant), so that the compiler can unroll the two or four
pixels of a byte.

**Still to be measured**: the `gathering` of the page with `burst` and with `rows`, and the 48 × 540 strip
(which has to say ~10 ms of wire and ~10 of gathering). The page has to come out the same: if it comes
out rotated, upside down or with a row shifted, what fails is the band and one goes back to `rows` to
confirm it.

**And the fifth run (0.189.74) is the experiment that discriminates** (board on 15/11): `gathering` stayed
at **318 ms** with the `always_inline` and with the byte in the register, so neither the call per pixel
nor the unrolling was the bottleneck there —or was no longer there—. Two explanations remain and only one
variable separates them: **the code** or **the chip's memory**. At 160 MHz (the rest step) a page of
518 400 pixels costs 318 ms, which is **ninety-eight cycles per pixel**: too much for a handful of
instructions and too little for a cache miss per pixel, and that is why what is done now is **paint with
the processor at 240** (`display::hold_for_a_paint()`, a 1 500 ms window that the system itself closes).

- if `gathering` drops to around **210 ms**, the bottleneck is the **code** and what is needed is to keep
  thinning it;
- if it stays at **318**, the bottleneck is the **PSRAM**.

**And the answer was the code** (board on 15/11): 318 → **232 ms** with the same page and twice the
clock, so half of what remains is instructions. The number says it all: at 160 MHz, 318 ms for 518 400
pixels is **ninety-eight cycles per pixel** — impossible for a handful of instructions, and the look at
the compiled code confirmed it: the real loop did **thirty-five instructions and thirteen loads per
pixel**, and eight of those were `l32i a2, N`, that is, **every variable captured by a lambda, read again
from a pointer on every pixel**.

The fix (0.189.75): no lambdas, the two formats as two compile-time specialisations
(`column_walk_inside<2,4>` and `<4,2>`), the image walked with pointers that advance and the byte of each
row written once. The new loop does **eleven instructions per pixel** —three times fewer— and only when
the whole band falls inside the image, which is every normal paint; if not, there is the general path
that checks the limits.

**And the sixth run (0.189.75, board on 15/11) closes the circle**: the same loop does **99 ms** —not the
100 that were expected, and not the 433 it started from— and the screen comes out right with the two
styles.

| paint (CPU at 240) | wire | gathering | preparation |
|---|---|---|---|
| **page** 960 × 540, `burst` | 214 ms | **99 ms** | **313 ms** |
| **page** 960 × 540, `rows` | 259 ms | 100 ms | 359 ms |
| strip 48 × 540, `burst` | 10 ms | 3 ms | 13 ms |
| strip 48 × 540, `rows` | 60 ms | 3 ms | 63 ms |
| 36 × 88, `burst` | 1 ms | 1 ms | 2 ms |

**The path of this number, and it is the summary of the whole job**: 433 ms with one row per band and the
processor at 160 · 321 with eight rows · 232 with the clock at 240 · **99 with the loop without the
lambda**. What each step taught is in the sheets above and none of them could be guessed: the first was
seen by looking at the clock, the second by counting instructions in the binary.

**And the default style was the bad one** (0.189.83): the boot painted with `rows` —259 ms of wire for a
page and **59 for a strip of 48 × 540**, against the 214 and **10** the bursts pay for the same bytes—
and nothing in the system needed the old path, so the bursts are the default now, with the rows kept for
a board without the PSRAM of the stretch and `panel flush rows` to go back in a breath. The preparation
of a page stays at **312 ms** and that of a strip at **13**.

**And the clock had to be split in two** (board on 15/11, the one that left the screen stuck): with the
whole bus at twenty-four the boot said

```
[I][PANEL] 270x480 turned 270 (glass 480x270), image at 0x010e010e, words 01e0 010e 010e 010e
```

which is **a broken read**, not a panel: `GetDeviceInfo` returns rubbish at twenty-four and the driver
believes a 270 × 480 screen with the image at an address that does not exist. The pixel **writes** do
hold twenty-four (that is why the curve below could be measured with the panel already booted), and what
does not hold is the **MISO**. Since 0.189.81 the bus carries **two devices**: one at ten megahertz for
the words —commands, registers and everything it reads— and another at the clock that `panel bus` asks
for, for the image. And the handshake has a new guard: **four words that return the same number are not a
panel** and they are refused with the reason, instead of being believed.

**And the clock run, in a single flash** (0.189.77, board on 15/11): `panel bus` moves the SPI hot and the
curve came out clean and linear, with the whole page well painted at all four steps:

| bus | `on the wire` of a page | strip 48 × 540 |
|---|---|---|
| 10 MHz | 214 ms | 10 ms |
| 16 MHz | 136 ms | 6 ms |
| 20 MHz | 110 ms | 5 ms |
| **24 MHz** | **84 ms** | **4 ms** |

In other words: **the preparation of a page is now 182 ms** (84 of wire and 98 of rotation) against the
**662** it started from, and that of a strip **7 ms** against 24. **And the bus runs at twenty-four by
default since 0.189.78**: ten was a precaution from when the handshake was not clear, and the number that
replaces it is measured. `panel bus 16` goes back to it if a page ever comes out striped.

**And the last bit is the band size** (0.189.80): with the wire at twenty-four the rotation is the bigger
half of the preparation (98 against 84), and what limits it is that a band of eight rows reads **four
bytes** of a thirty-two-byte cache line. With a band of **sixty-four rows** the line is used whole, and
the price is a separate gathering buffer of thirty-two kilobytes in the PSRAM: the gathering and the
sending stop being the same span of three thousand eight hundred and forty bytes, which is what forced
bands of eight.

**Still to be measured**: the `gathering` of a page (**~50 ms** expected, and the preparation ~135) with
the two styles.

This was the recipe that was used, and it works for any other curve:

```
panel bus            →  says how many MHz it runs at (ten from the factory)
panel flush burst
panel bus 20
splash hide
splash boot          →  the same `on the wire`, with the new clock
panel bus 24
splash hide
splash boot
panel bus 10         →  and back
```

What is expected: `on the wire` of the page from **214 ms to ~110** (20 MHz) or **~90** (24). **If the
panel stops answering or the page comes out striped, the clock is too high for this wiring**:
`panel bus 10`, or a reboot, and it stays as it was.

**And what is left is no longer the rotation but the wire**: 214 ms for 259 200 B is **1.21 MB/s**, which
is a ten megahertz used at ninety-seven per cent. The image can no longer be turned faster; the only way
to send it faster is **to raise the bus clock** (20 or 24 MHz, which is what the reference driver uses
for the data), and that would cut the 214 to about 110.

**And `2bit` really paints but with the levels in the wrong place**: the page does not slip and the
rectangle is the right one, but the screen comes out **notably darker** (the owner: *"the screen has gone
noticeably darker, it is not black, just darker"*). The four codes that are sent are not the four levels
the panel shows: the controller has a **colour table** (`BGVR`, 0x1250) for this mode and the project
does not know it yet. **It is left parked**: while the page is not bound to the wire, half a byte per
pixel only saves seventeen per cent and does not pay for a guessed colour table.

**And what the emulator says** —which is the model, not the board: `kRowUs = 1100` measured, `kBusHz`
from the sheet, forty microseconds per span estimated—:

| style | `du` of 64 × 64 | `gc16` of a whole page |
|---|---|---|
| `rows` | **194 ms** | 1 516 ms |
| `burst` | **5 ms** | 515 ms |
| `2bit` | **4 ms** | 407 ms |

So **the bottleneck of an animation was the wire and not the ink**: with `burst` the frame drops from 194
to 5 ms and what remains is the `du` ink (120 ms), which is the panel's floor.

**What to note when going back to the board**:

| What to note | Where it goes |
|---|---|
| The **`du` of 64 × 64 with `rows`** against the 194 ms of the model: if the number is very different, what is wrong is `kRowUs` and not the driver | docs/50, docs/95 |
| The **`du` of 64 × 64 with `burst`**: if it drops to the order of five milliseconds, the page does not slip and the animation is possible again; if the page comes out shifted, what fails is the single prefix with CS held and one has to go back to `rows` (measured on 1/11) | docs/50 |
| The **`du` of 64 × 64 with `2bit`**: if the image comes out in four tones and not shifted, the `IT8951_2BPP` format really works on this panel; if it comes out as rubbish or only half the rectangle, `burst` stays | docs/50 |
| The **`gc16` of a whole page with `burst` and with `2bit`**, which is where the style should really win (1 516 ms in the model) | docs/50, docs/75 |
| Whether the touch answers while an app animates with `burst`: the touch sample is **one per turn**, and a turn of five milliseconds does catch a gesture | docs/50 |

---

## F · The LilyGO T-Koala (0.94.0)

The new board has not yet passed through any hand. The three things the firmware already takes for
granted and that have to be seen on the hardware are the PSRAM, the card and the LED.

```
mem
caps
ls /sd
led
```

| What to note | Where it goes |
|---|---|
| `mem` says `extra memory 4 095 of 4 096 KB usable, of 8 192 KB on the chip`; if it says `0`, the `BOARD_HAS_PSRAM` or the QSPI of `boards/ttgo-t-koala.json` is not this board's | docs/50, docs/75 |
| The **real free** of the internal heap and of the PSRAM at the prompt (the two numbers of `mem`), which replace the ones the model inherits from the ATOM and the Paper | docs/75, docs/85 (`Model::free_heap_bytes` and `Model::extra_free_bytes`) |
| `caps` says `sd yes` with a card inserted and `ls /sd` lists the contents; if not, the HSPI map (CS 15, SCK 14, MOSI 13, MISO 12) has to be checked with the foot of the slot | docs/50 |
| `led` turns on the green of GPIO5 and lets it go off; the colour is not there and it is not a fault | docs/50 |
| The battery: if it is to be announced, first one has to **find the divider** (pin 25 is the candidate the network says, unconfirmed) and measure the voltage with a multimeter; until then `power.battery()` has to say `nil` | docs/50, docs/75 |

**The image of this environment is 2 286 000 B** (`firmware.bin`, 5/11) and the app partition is the
2.5 MB one of `partitions.csv`: 86.7 % used. The 1 441 792 B disk carries the apps that say `esp32` or
`ttgo-t-koala`.

---

## The panel, where it ended up (15/11, 0.189.83)

**The E-11 sheets of this document explain how it got here; this is what there is.** A whole 960 × 540
page and a 48 × 540 strip, with the CPU at 240 while it paints and the bus at ten megahertz:

| | preparation | ink | total |
|---|---|---|---|
| **page** (`gc16`, the first one or after a plate) | **312 ms** | ~1 150 ms | 1.46 s |
| **text page turn** (`du`, what the reader does) | **312 ms** | ~120 ms | 0.43 s |
| **strip** (bar, foot, cell) | **13 ms** | — | 13 ms |

And where each thing comes from, in case someone has to touch it:

1. **The rotation of the image** (433 → 98 ms): the rows gather in bands, the image is walked with
   pointers and the two formats are two functions. What unblocked it was not an idea but **counting
   instructions in the binary**.
2. **The wire** (259 → 214 ms): the bursts instead of row by row, and they are what the driver does by
   default.
3. **The ink** has not been touched: it is the panel's floor and the quality of each paint decides it.

**What is left open, and it is not in the work done**:

- **The bus at twenty-four**: measured as good for the pixels (**259 → 84 ms** of wire) but **it cannot be
  done with two devices that share CS** (`spi_bus_add_device` reserves one of the three lines of the
  peripheral and connects it to the GPIO, and the second takes it from the first). The way is **CS by
  GPIO** with the two devices at `spics_io_num = -1`, as the manufacturer does, and with `panel bus` to
  go back without flashing. It is worth some 140 ms of a 1 460 ms page.
- **The `2bit`** paints and does not slip, but **the four codes are not the four levels** the panel
  shows: the page comes out darker. It needs the colour table (`BGVR`) and, while the wire is not the
  bottleneck, it is not worth it.
## The energy, what has already been measured (15/11, 0.189.87)

The first number of all the energy work, and the one that set its course: **what the console does when there
is nothing to do**. With the screen still and two `stats` separated by 72 seconds (0.189.85, before fixing
anything):

| number | value | what it means |
|---|---|---|
| turns | **69.5 per second** | the loop never sleeps completely |
| events | **4 in 72 s** | nothing at all was happening |
| waits run out | 99.9 % of the turns | every round is the 10 ms ceiling |
| `queue.wait` | 9.8 ms per turn | what is waited |
| **work per turn** | **4.5 ms** | what is worked, and it was neither the disk nor the paint |
| `touch.read` | one call per turn, **0 frames** | and 4.4 ms on average, with a minimum of 5 µs |

**A third of the awake time went into asking the touch about a finger that was not there.** The cause: the
INT line —GPIO36— was configured **with no pull at all**, and the chip lets it go between frames; the pin
picked up noise and the ISR raised the flag **fifteen times per second** with no frame behind it. Every
false notice cost the **twenty one-millisecond attempts** waiting for the status bit.

Two fixes, both measured:

1. **Internal pull-up** on the line (0.189.86): the false notices drop from ~15 to **3.5 per second**. The
   line will always fall a little —it is a long wire inside a board with a panel that switches—, and that
   is why the second fix is the one that counts.
2. **A notice with no frame costs two reads and one write** (0.189.87): two attempts with 2 ms between
   them (the frame arrives some 3 ms behind the edge) and, if it is not there, the status zero is written
   **before** lowering the flag —without that write the line stays low and the chip never gives notice
   again, which is the fault that works only once since 0.188.7—. From thirty milliseconds to a half.

**And the measurement after, with the two fixes (0.189.87, 146 s window)**:

| number | before | after |
|---|---|---|
| work per turn | 4.5 ms | **0.59 ms** |
| `touch.read` average | 4.4 ms | **368 µs** |
| **duty cycle** (work × turns) | **31 %** | **5.7 %** |
| turns | 69.5 /s | 96.6 /s |
| false notices | ~15 /s | 9.7 /s |

The turns **go up** because every round is cheap: now the loop is limited by the 10 ms wait and not by the
work, which is exactly where step 1 has to come in. And of the 5.7 % that remain, **3.7 points are the false
notices**: leaving the line clean makes the chip fall again —10 times per second— and each one still costs
the 2 ms wait of the second attempt. The next bit, then, is not the loop but **removing that wait** (or a
debounce in the ISR), and then step 1.

**What remains to be done, in order, and what each step has to say**:

1. **That the interrupt wakes the queue** (`push_from_isr` in the PAL, the touch ISR and a new one for the
   keys, `rings()` and a 250 ms ceiling on the wait): the turns have to drop from ~70 to **~4 per second**.
2. **The CPU scale** 240 for work · 160 at rest · 80 after two minutes with no input.
3. ~~**The light nap** with a 40 ms timer that doubles up to 1 s, woken by the touch, the keys and the
   clock, with `power nap on|off`.~~ **Done in 0.190.63** (the owner: *"[X] Light sleep instead of wait.
   Apply lightSleep wherever you can"*): `IPower::nap` with each board's gates (keys, the touch line and
   the console) and the switch in the Battery tab (`cfg nap on|off`, `cfg.nap()`). **All of this is read in
   the log** (0.190.64): the boot line says whether the board naps, `a nap of N ms ended by …` comes out
   every time a key, the finger or the console cut a nap, and `N nap(s) in a row, M ms asleep, and now
   something has happened` closes each run. **What has to be measured in it**: (a) the **turns per second**
   with the board still, which have to drop towards 1 and not stay at ~70; (b) that **a key and a finger**
   bring the board back in less than a hundred milliseconds —what is noticed as a slow touch is this
   number—; (c) that **what is typed at the prompt while it sleeps is not lost**, which is the door that
   cannot be lost; (d) the battery drift in mV/hour with the switch on and off, which is the only measure
   of the saving this board can give (docs/50, docs/60).
4. **The panel to sleep** (`TCON_SLEEP`, and the rail) in long stillness, and the **deep sleep with keys**
   when there is no alarm.

**And what cannot be said without a meter**: the mA. The duty cycle can be measured (above) and the
**battery drift** in mV/hour with the board unplugged, which is the only thing this board can say about its
own appetite.

## The crash inside `tlsf`, hunted with canaries (20/11, 0.190.101)

The `StoreProhibited` of `run home_eink &` came back, and this time with a name: `EXCVADDR 0x0000000b`,
`PC` inside `tlsf_free` → `block_absorb`, and the call chain says **what was being done**:

```
savelineinfo → luaK_code → ...                      (the Lua compiler growing the line table)
luaM_growaux_ → luaM_saferealloc_ → luaM_realloc_
counting_alloc → EspExtraMemory::resize → resize_raw → heap_caps_realloc
heap_caps_malloc_base ... tlsf_free                 ← it falls here
```

That is: `home_eink` starts, its code is **compiled**, the line table grows and the `realloc` of the old
block dies because **the block it frees has a broken header**. It is not the Lua compiler: it is someone
who has written beyond what they asked for.

**The three nets that are now in the build** (0.190.101):

- **the extra memory canaries** (`LUNOK_MEMORY_GUARDS`, in `lib/pal_esp32`): every block that comes out of
  the door carries a thirty-two byte header (mark, size mark, size) and a sixteen byte tail (mark, size,
  complement), and both are checked **on the `release` and on the `resize` of that block**. A block with a
  broken tail **is not freed and is not moved**: it is let go and the log says the size and the byte. It is
  the same moment in which it used to die without saying anything.
- **the `multi_heap` poison** (`CONFIG_HEAP_POISONING_COMPREHENSIVE`) and **the stack protector**
  (`CONFIG_COMPILER_STACK_CHECK_MODE_STRONG`), for a hole that does not come from the extra memory door.
- **a command at the prompt, and only in this build**: `heapguard <bytes>` arms a **hardware watchpoint**
  (`esp_cpu_set_watchpoint`) on the tail of the next block of that size, and then the crash **is not at the
  victim but at the murderer** —the `PC` and the stack of whoever writes there—; `heapguard off` disarms
  it. **The command does not exist in the builds without canaries** (0.193.1): it does not come out in
  `help` nor in the tab completion, because a command that only knows how to say "this build does not have
  one" is not a tool.
- **and `mem check`**, which walks both heaps with `heap_caps_check_integrity` and says which of the two is
  broken. **This one is not from the canaries and is in all the builds** (0.193.1): a broken heap is
  looked at the same with canaries as without, and that is why it lives in `mem`, next to `ram in use` and
  `largest block`.

**What has to be seen on the board**: a line `[MEMORY] guard: the tail of a N B block at 0x… is broken at
byte +M …`. With that `N` one boots again with `heapguard N` and the next crash gives the writer. **The
price of this build**: thirty-two bytes per block and a copy on every `resize`; `mem` will show a little
more memory per block and the disk does not change.

**And that is why it is not the everyday build** (0.193.1, the owner: *"Leave the maximum of RAM for the
radios"*): the hole these canaries hunted is closed and this board's RAM is for the radios.
`-DLUNOK_MEMORY_GUARDS=1` turns them on again —and makes `heapguard` exist again— the day it is needed,
and meanwhile the canary path is still compiled on every change with
`PLATFORMIO_BUILD_FLAGS="-DLUNOK_MEMORY_GUARDS=1" pio run -e lilygo-t5s3-idf`, which is how 0.193.1 was
checked.

## `Interrupt wdt timeout on CPU0` on the Paper, and where it was (4/12, 0.200.65)

What the board said, after a paint of 641 ms:

```
[D][PANEL] LUTAFSR 0000 1714 ms after the paint
[I][PANEL] a page held the engine 1714 ms
[D][GLASS] flush a2 641 ms (burst)
Guru Meditation Error: Core  0 panic'ed (Interrupt wdt timeout on CPU0).
Core  0 was running in ISR context:
EPC1    : 0x40157aab     Backtrace: 0x40085063 … 0x40097c08
```

**Read with the build's ELF (`addr2line`), the two addresses that count are `0x40085063` = `_xt_medint2` —the
vector of level 2 and 3 interrupts— and `0x40157aab` = the first bytes of `uart_hal_write_txfifo`**, which
is what the serial port handler calls to fill the FIFO. So what blew up was not the code that was working:
it was a **level 2/3 interrupt handler of the serial port**, and the interrupt watchdog —which is only fed
by the **FreeRTOS tick on CPU0**— had expired before. The rule that comes out of it: **the place of an
`Interrupt wdt timeout` is not the culprit, it is the first code that runs when the interrupts come back**.

**And why it was level 2/3**: `uart_driver_install(..., intr_alloc_flags = 0)` lets the IDF pick **any of 1,
2 or 3** (`ESP_INTR_FLAG_LOWMED`, `intr_alloc.c`), and on the Paper level 1 is full. Two things go with
this: a level 2/3 handler **silences the tick** (level 1) while it runs, and `portYIELD_FROM_ISR` stops
being legal there. **Level 1** is asked for with the explicit flag (`ESP_INTR_FLAG_LEVEL1`, plus
`ESP_INTR_FLAG_IRAM` when `CONFIG_UART_ISR_IN_IRAM` is there), and if level 1 had no room what there is
stays and **it is said** —a board without a serial port cannot even be diagnosed—.

**What has to be looked at next time**: the twenty register lines **before** the `Guru`, and whether there
is a `[POWER] cpu … from …` line in between. `wait_cpu("a paint")` lowers the clock before every paint,
and a paint that at 80 MHz takes three times what the *gather* costs is time in which the outside world can
arrive late.

## `mem` panicking on the T5S3 Pro: the walk of the largest piece (1.2.17, the owner's board)

The owner's T5S3 Pro printed every row of `mem` and then panicked on the last one, the `extra largest` row
that the pack arena had added (`bd4614c1`, 25/12):

```
  extra memory        5.8 MB of 8.0 MB usable
Guru Meditation Error: Core  0 panic'ed (Interrupt wdt timeout on CPU0).
```

Read with the build's ELF, `0x421c2d72` is `multi_heap_get_info_tlsf`, called through `tlsf_walk_pool` ←
`multi_heap_get_info` ← `heap_caps_get_info` ← `heap_caps_get_largest_free_block` ← `pal::memory_left` ←
`kernel::shell::print_mem`. `EXCCAUSE 0x5` is IDF's pseudo reason `PANIC_RSN_INTWDT_CPU0`: the interrupt
watchdog is three hundred milliseconds (`CONFIG_ESP_INT_WDT_TIMEOUT_MS=300`) and is fed by the tick of CPU0,
which cannot run inside a portmux critical section —and `MULTI_HEAP_LOCK` is one, the whole walk is done with
the interrupts masked—.

**The numbers on the board make that walk impossible with a healthy pool**: `mem blocks` says 84 blocks
booked, `mem lua` 4 arena segments, and the rows account for the 2.2 MB the PSRAM shows as used (the view
canvas of 540×892 at four bits is 240 840 B, the table of canvases 45 056 B, the image cache 66 entries, the
arena 512 KB, the session 128 KB, and epdiy's three framebuffers ~1 MB which are not in the books). Ninety
blocks of a healthy pool are a walk of microseconds; the internal heap's walk —`largest block`, a quarter of a
megabyte with more blocks than that— answers in this same command. **What the walk proves is that it did not
end, and the rule is the one measured on the Paper**: the place of an `Interrupt wdt timeout` is the code
that was running, not the code that is to blame.

**And the writer was found with the same board and `mem check`** (1.2.18). With `LUNOK_MEMORY_GUARDS=1`
flashed, `mem check` walked the two heaps and said, word by word, where the heap was not what it should be:

```
CORRUPT HEAP: Invalid data at 0x3c2ef72c. Expected 0xfefefefe got 0xffffffff
```

`0xFE` is the fill of a **free** region of the pool (comprehensive poisoning, `FREE_FILL_PATTERN`), and
`0xFF` is paper. `Epd47::clear` and `Epd47::wash_the_glass` filled **`kGlassW * kGlassStride`** bytes of
epdiy's framebuffer —960 × 480 = **460 800**— where the buffer is `epd_width() / 2 * epd_height()`, the rows
times the stride, 540 × 480 = **259 200**: 201 600 bytes of white past the end of `front_fb`, into the free
PSRAM of the heap, and the first walk that came after the first white page (`mem`'s `extra largest`) found the
block's size word under paper and never came out. The file is `lib/hal_t5s3` —only this board builds it—,
which is why the Paper never saw it. Now the frame is `kGlassBytes`, one number in the header, and the trap is
written down there.

**And the rule that stays**: the biggest piece of the extra memory is not answered by walking it. `pal::memory_left`
leaves `largest_free_bytes` at zero on a board, `mem` no longer prints that row, and the relief asks
`pal::memory_can_give` —a reservation of the size, given back at once— (docs/75).

## What **does not** need measuring yet

- **The touch sample rate**: counting frames with the finger (E-6). The frame is already measured.
- **The flash wear**: it only makes sense with the system really writing every day.
- **The autonomy**: it is deduced from the consumption and the battery, and it is not promised until the
  consumption is measured with the USB meter (docs/75).

## How a number is noted down in the document it belongs to

1. The row is copied to the table of the destination document, with **"measured on the board on <day>"** and
   **with what**.
2. If the number **contradicts** what the document said, the document is changed and the contradiction is
   noted in one line (what it said, what the hardware says, why).
3. The row of this sheet is marked as done or erased: this sheet only has things to do.

## The screen as video: sixty images per second, and how many are left (0.190.133)

**The owner's question**: *"More little things for the eink screen! I want you to make this 60hz thing
possible"*, with the manufacturer's `epd_60fps_probe` example. The answer, measured on the board with
`tools/epd_video_probe` (a sibling project that does not boot lunokOS), in four numbers:

| what | number | how |
|---|---|---|
| a 540-row frame over the wire, at 24 MHz | **12 910 µs** | DMA, no content: 77 images per second |
| the same frame with the engine on top | **17.2 ms** | 58 images per second |
| a new drawing | every **17 frames** | 2 of reset + 15 of push, some 3.4 images per second |
| the door of each row | **2 µs** | fifteen rows make 30 µs of path, and the panel's path is 13.5 µs |

**Why epdiy's waveform cannot get there**: this panel's waveform has **22 phases for `du` and 38 for
`gc16`**, and each phase sends **the whole frame**; at 12.9 ms per frame that is 276 and 477 ms. It is not
the wire nor the DMA —the output path is already the LCD_CAM with `gdma`—: it is that the ink needs many
passes to move, and what direct drive does is **put the information of each pass in a single frame** (two
bits per pixel: `0` do nothing, `1` towards black, `2` towards white) and repeat it.

**What it costs and what it breaks**: the reset has to be **per pixel** (two pushes towards the rail the
pixel comes from, like this project's `kFastToBlack = {2, 2, 1, 1, 1, 1}`) and not of the whole page, or the
image flickers every cycle. And the frame that is sent fifteen times has to live in **internal RAM**: the
DMA does not read the PSRAM, and the copy of 129.6 KB per frame cost 7.5 ms of the 20 it took. **And the
price of all of it is what the manufacturer already says in its README**: the image has two inks (there are
no greys) and direct drive leaves the ghost that the kernel's `gc16` clears.
