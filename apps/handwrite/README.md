# Handwrite

The page that teaches the hand band of this system how this person writes, and then tests it.

## What it does

The page does not draw letters. The keyboard of the hand owns the paper, the recognition and the model; this page only

- says which letter is being taught (`kb.teach = 'a'`) and turns the band's learning on (`kb.learning = true`),
- shows, big, the letter, a word that starts with it and what the band has just read,
- counts the examples each letter has (`hand.count`) and keeps the score.

## The mode is the app's, not the person's

There is no *Learn* / *Test* button:

- a letter with fewer than `kGoal` examples is **learned**: the band takes the drawing as a sample of that letter —it is
  not written anywhere— and each sample moves the bar;
- a letter with enough examples is **tested**: the band recognises, the reading lands in a one-pixel field that sits
  outside the page, and the page compares it with the letter it asked for.

When a letter is failed it goes back into the queue a little behind, so what costs more is practised more. **The queue is the
whole alphabet ordered by need** (1.1.84, the owner: *«it always repeats from a to z; it should reinforce the ones it does not
detect well. Change the order of the letters by need of samples»*): the letters with samples still missing come first, then the
ones the model has failed —a wrong reading, a `next`, a letter left after `kTries`, a drawing it did not read—, and the alphabet
only decides a tie. It is filled again when it runs out and **the order is asked again before every letter**, because the model
changes while the page lives; the log says it with the need of each of the next four (`handwrite: the order is b(3) c(3) …`), so
with a model that knows nothing yet —every letter at `3`— the first round is the alphabet, which is the only order a page without
information can have.

## Reading without writing

While testing the page sets `kb.write = false`: the band still recognises the drawing, but it does not type it into the
box —the letters would pile up on the line of the band and none of them is what the person is writing. The reading is
left for the page in `kb:ink()`, with a `seq` that grows once per letter, and the page compares it with the letter it
asked for. With `write` off the band also answers with its best candidate instead of asking which letter it was, so the
game cannot stall.

A letter that is not read right after `kTries` attempts is left for the next round: a page that never moves on is a page
that looks broken.

## The misses train the model

When a drawing is **not recognised** while testing, the page's letter is still the context: the band keeps that drawing as
a sample of it (`the hand band drew nothing and kept the drawing as 'a'`). A failed attempt is not lost, it is one more
example of what the person meant — the detector's misses pay for themselves.

## The two keys under the bar

The page had no way of saying *that was not the letter*, and the drawing was the only thing a person could do. The band is
the page's paper, so the page says `kb.keep = true`: a finger on one of its own keys does not take the band down, the page
puts it back if something else did (`on_resize`) —but not on the way out: the resize of the goodbye is the band leaving, and a
band raised by a page that is not there is a keyboard over the page that comes next—, and —since the system pauses an app while the band is up— `keep` is also
what lets this page keep its loop running: it is how it reads `kb:ink()` and counts the examples.

The new letter is painted where it changes (`go_on`) and not from the loop, because the loop may get to it a turn later,
when the mark that asked for a wash is gone.

- **discard** throws the drawing away before it is judged (`kb:clear()`): the box of the ink and the line of the band are
  emptied and the attempt does not count, because a drawing that the person has already called wrong is not an answer;
- **next** leaves the letter for a later round: the streak starts again and the letter goes back near the front of the
  queue.

Above the bar the page says what to do —`draw it below 3 times` while learning, `draw it below: 10 points a right` while
testing—, because the drawing happens on the band and nothing said so.

## The score

10 points for a right answer (15 while the streak is three or more), 15 for a letter learned, 25 for a letter passed.
The streak and the best streak are shown and kept in the session, with the points.

## Where the words come from

`WORDS` holds one English word for each letter. The strings are written with the **byte** of their accent (`\xF3` for `ó`)
because this system paints Latin-1 and the file is UTF-8: a two-byte `ó` comes out as two marks (`Ã³`), which is the same
illness the names on the SD card had (docs/70).

## The enter key keeps the band

A one-line box takes the keyboard away when it is given an enter, unless the page's `on_enter` answers `true` and does the
rest itself. This page is never done with the keyboard, so it answers yes and does nothing with the key.

## What it needs

`cfg keyboard handwrite`: with any other keyboard of the software there is no band of the hand to draw on, so the page
does not draw the game — it draws the name of the keyboard it found and the command that fixes it, and stays there. A
page that closes itself when it cannot work is a page a person reports as *it does not open*. The model lives in `/data/handwrite/letters` and belongs to the keyboard, so what this page
teaches is what the band writes at the next character, without restarting anything.
