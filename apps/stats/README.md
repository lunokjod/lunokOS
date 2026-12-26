# Stats

What the machine costs, where the time went and what the system is doing: the bars of the meters the kernel keeps,
ordered by what they cost and with the rate since the last look, the pie of the four families with its legend, a Load
tab that samples the load of the system and the RAM the heap has taken every ten seconds and draws them over half an hour
of history, a window that rolls and never starts again from zero, kept in a session that comes back when the page does
and fed by a minute tick of the system while the board is awake, a Memory tab with a column that paints the occupied
bytes of the board RAM and leaves the free ones white, a System tab with what this board is, what it is doing now and where things are kept, and a Log tab that reads the
system log. The look of the LogApp of
the paper project (dark bars, a pie, ordered numbers) on the controls this system already has.

## The tabs (26/12/2026)

- **Cost** — the meters of `sys.stats()` from more to less, in a canvas of its own, and **the rate since the last look**:
  the meters are totals since the boot, so the difference against the look before over the seconds between the two is what
  says what the machine costs *now* (`… µs/s since the last look`).
- **Time** — the pie of the four families (the glass, storage, Lua and the rest) with its legend and the strip that says
  the same shares at a glance.
- **Load** — `power.load()` and the RAM every ten seconds over half an hour, with the column of the memory.
- **Memory** — the rows of the heap with the column that is a map of the board's RAM.
- **System** — the board, the version and the uptime; the processor's speed (`power.cpu()`); the heap and the PSRAM; the
  cell with its current and temperature (`power.battery()`) and the charger's chip (`power.charger()`); the WiFi
  (`net.status()`), the Bluetooth (`bt.available()`, `bt.ready()`, `bt.connected()`); **what the board measures**
  (`sensors.list()`: temperature, humidity and pressure); the queue of alarms (`alarm.list()`); the hour's zone
  (`time.tz()`); and **the capability table** —`sys.caps()`— which is the row that says what this machine is. **And the
  end of the page is where things are kept**: every mount of `fs.mounts()` with what `fs.space()` says is free (a bar of
  what is taken) and the ring of the log. `/session` is not listed: it is the kernel's bookkeeping and the ground of an
  app answers there. Every call is guarded: a board without the piece has no row, never an error.
- **Log** — **the system log**, the same lines the `log` command prints at the prompt: `syslog.dump()` in a read-only
  box of several lines with wrap, the newest in view, and in the head what the ring holds and the level that rules.

## The page

The controls it makes are the system's:

- `ui.canvas` — a canvas of its own, where the app paints pixel by pixel
- `ui.chart` — a series in time, with its axis
- `ui.label` — a line of text in a box, clipped with `...`
- `ui.list` — rows in pages, with the system pager and a swipe that turns them
- `ui.list_entry` — a row that the app builds with a child inside
- `ui.pie` — a pie of four slices at most
- `ui.progress` — a bar
- `ui.tabs` — a strip of tabs (six: Cost, Time, Load, Memory, System, Log)
- `ui.textbox_multiline` — the read-only box of the Log tab, with its wrap and the end of the log in view

**And a swipe to the side over the view** —`touch.gesture()`— asks for the tab before (to the right) or the one after (to
the left), `64` pixels sideways at the least and more sideways than up or down. A swipe the list of the tab has spent on
its own page keeps the tab: the page comes first, and the swipe that finds the list at its first or last page turns the
tab because there is nothing left to turn (docs/30).

## The state session

The shape of the view a person left is kept in `sys.session('state', 1024)` under `kLayout = 'v5'`: what control had the ring, the page, the chosen tab. It is the shape and nothing else — a decision of the person goes to the file of the app (docs/30, docs/45).

## Files

- `stats.lua`
- `res/`: `icon-source.png`, `icon.png`, `shots`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`.
It asks for `display`, and for the tables of the log (`syslog`, the ring of the kernel in RAM), of the finger (`touch`,
the swipe that changes tab) and of the board (`sensors`, `alarm`, `bt`, `fs`, `net`, `power`, `cfg`). It has no `needs`
of any chip: the System tab shows what each board has and a call the board does not answer is a row that is not there.
