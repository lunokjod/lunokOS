# Lua perf

What Lua costs on this board, told by probes timed with the clock of the millisecond, and the counters of the
system about the interpreter.

## The headline

The instruction in big at the top —the number that decides whether a turn of the kernel is a wait a hand
feels—, the `sys.turn()` budget the board has in force below it, and the verdict: a turn of that many
instructions is worth *N* ms, and over ten milliseconds a hand waits (`cfg turn` cuts the slice).

The instruction is the lap of three of them (`spin`: `ADDI`, `MMBINI`, `FORLOOP`) counted on the bytecode, and
each probe answers the **smallest of three runs with the glass still**: a paint only ever adds time to a loop,
never takes it away (docs/95, E-9). The count of operations grows x4 until the clock sees twenty milliseconds,
so a slow board and a fast one are measured the same way.

## The probes

Five of them:

| Probe | What it does |
|---|---|
| `instructions` | the lap of three instructions |
| `calls` | a Lua call (`bump(x)`) |
| `table` | a write into a table and its read back |
| `text` | a `string.format('%d', i)` |
| `system` | a call into the system (`sys.time_ms()`) |

`instructions` runs by itself when the page opens, because it is the app's number; the other four are keys —
three of them on the first row and the fourth beside `All five`, the key that runs the whole set—. A key leaves a
wish and the loop of the app does the work (`on_click` cannot `await` the glass to be still, docs/30, docs/90).

## The counters of the system

`sys.stats` for the four meters that are about Lua, read when the page opens and after every probe:

- `lua.call` — a call into the system, its mean and how many;
- `lua.own` — the instructions of the app, what they have cost in total;
- `lua.run` — the interpreter's own blocks, the same way;
- `kernel.loop` — the turns of the kernel, which are the piece the other three sit inside.

Each one is a line of the page at scale 3 (`lua.call: 2.5 ms · 27 calls`): the name and the number share the
line because a table of two columns cut `kernel.loop` and the count of turns with `...`, and the title of the block
(`Lua since the boot · mean`) says that a number without `total` is the mean of the calls or of the turns. **The noun
of the count goes when the face is wide**: with the five by seven table of the flash the same row is a hundred pixels
longer than with the disc's face, the app asks `ui.text_width` and leaves the count without its noun
(`kernel.loop: 409 us · 1`) instead of a word cut with `...`; a line that still does not fit is said on the console.

They are since the boot and not since the app opened: they are the picture of the whole system.

## The console

`run luaperf` says on the console the same as the page plus the lengths (`64000 laps in 23 ms: 9.6 turns,
119.8 ns an instruction`) and the verdict lines, which is what the measurement of a board is written down from
(docs/85, docs/95).

## The view it leaves behind

`state` session of 256 B, layout `v1`: the key that had the focus (`key=<id>`), so the page comes back as the
person left it. The numbers are not kept —they are of the boot and a new boot measures again.

## The page

The controls it makes are the system's:

- `ui.label` — a line of text in a box, clipped with `...`
- `ui.button` — a key, nine millimetres high (84 px, docs/93), scale 4

Every size is a millimetre first: margin of two millimetres (20 px), a body line at scale 4 and the secondary
lines of the counters at scale 3 (docs/93). A board with no glass keeps the console alone.

## Files

- `luaperf.lua`
- `res/`: `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`, `m5-timer-camera-f`.
