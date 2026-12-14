# Tones

Makes the speaker on the other side of the air sound, from the shell: run tones -440 2000 is a second of 440 hertz, run tones -440 2000 660 200 880 is a little tune, and run tones -c5 200 e5 200 g5 takes the names of the notes instead of the numbers (c#5 sharp, eb5 flat). One number with nothing after it sounds until a person writes stop; the app stays listening after a tune, because the rest of a run line is forty-seven characters and a long melody is written line by line at its console, and stop or an empty line end it. The sound goes off by itself the moment the app is not running any more —the system silences the tone when the page that made it is gone— so a board is never left whistling in an empty room. It is the A2DP source of the ATOM Lite: a board without it says so and stops.

## No page

It has no page of its own: it runs from the shell and says what it does on the console.

## Files

- `tones.lua`
- `res/`: `icon-source.png`, `icon.png`

## Boards

It is installed on `m5stack-atom`.
It asks for `a2dp`.
