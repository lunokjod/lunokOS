# Speaker

Finds a Bluetooth speaker or a pair of headphones and links this board to it, from the shell and with no page. run speaker looks around for five seconds and lists what answered, with its address and its signal; run speaker -2 links to the second of the list; run speaker -aa:bb:cc:dd:ee:ff links to one by its address without using the air at all. The radio is the A2DP source of this ATOM Lite —the maker's stack with the Classic half— so the sound goes from the board to the speaker and never the other way: a board of any other kind says it cannot send sound and stops.

## No page

It has no page of its own: it runs from the shell and says what it does on the console.

## Files

- `speaker.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`.
It asks for `a2dp`.
