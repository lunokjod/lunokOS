# Lua perf

What one instruction of Lua costs on this board, and what the turn budget is worth in milliseconds.

It prints the numbers and paints them: the price of an instruction, the slice a turn gets and what a turn of the kernel costs around it.

## The page

The controls it makes are the system's:

- `ui.label` — a line of text in a box, clipped with `...`
- `ui.panel` — a column or a row that gives each child its frame

## Files

- `luaperf.lua`
- `res/`: `icon.png`

## Boards

It is installed on `m5stack-atom`, `m5stack-atom-matrix`, `m5stack-paper`, `lilygo-t5s3-epaper-pro`, `ttgo-t-koala`, `esp32dev`, `m5-timer-camera-f`.
