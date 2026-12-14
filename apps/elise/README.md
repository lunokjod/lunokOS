# Elise

Plays the opening theme of Für Elise —Beethoven, 1810, and therefore public domain— on the speaker on the other side of the air, from the shell: run elise plays it once and stays listening, Enter or p plays it again and an empty line or stop ends it, run elise -2 plays it twice and ends, and -f or -s make it a little faster or slower. The tune is a single voice with the left hand interleaved, which is exactly what those old QBasic PLAY programs did: one note at a time. **The notes are not in this file**: they live in res/tune.txt, one <note> <sixteenths> a line, and the prompt reads the same file with `bt play elise` —so there is one copy of the melody and the two doors cannot drift apart—. On the board of this band the interpreter needs more memory than the A2DP source leaves, so the app is the long way round and `bt play elise` is the one that fits today.

## No page

It has no page of its own: it runs from the shell and says what it does on the console.

## Files

- `elise.lua`
- `res/`: `icon-source.png`, `icon.png`, `tune.txt`

## Boards

It is installed on `m5stack-atom`.
It asks for `a2dp`.
