# Moon calendar

A lunar calendar: one month per page, with the moon of every day drawn in its cell, and the selected
day explained underneath —phase, lit part, age and the next principal phase.

## The page

- **The month** is drawn by this app and not with `ui.month`. The system calendar only knows how to
  put a dot under a day, and what this page needs is the phase inside every cell.
- **The header is the month and the year, and nothing else**: the page has no keys, because the
  month is turned with the finger (see below) and the day that is today is already marked in the grid.
- **Every cell** carries the day at scale 4 and a moon of 30 px. Today's number is inverted; the
  selected day has a two-pixel frame.
- **The detail** under the grid has a 116 px moon, the long date, the phase, the lit part and the age
  on one line, and the next new moon, quarter or full moon with its local date and time.
- The moon is a black disc with the lit part in paper and a two-pixel outline: a new moon is the dark
  circle and a full one the white circle with its edge, which is how a printed calendar reads it.
- The sizes are the ones of `docs/93`: the day and the detail are at scale 4 (28 px, 3 mm of cap
  height), the secondary lines at scale 3, and the margins at 12 px (1.3 mm).

## How the moon is computed

The phase is the Moon's elongation from the Sun, from the low-precision series of Meeus
(*Astronomical Algorithms*, chapter 47): the mean longitudes and anomalies of both bodies, the
evection term of the Moon and the latitude from the node. The illuminated fraction is
`(1 − cos ψ) / 2`, the age is `phase × 29.530588853` days, and the terminator of the drawing is the
ellipse that projects the day/night line on the disc.

The error of the series is about a degree of elongation, which is a few hours of the cycle: enough
for a phase per day, and not a promise of the minute of a syzygy. The next principal phase is found
by walking the days and interpolating the crossing, so the date it gives is the day the phase
happens at the person's local time.

The phase of a day is taken at **local noon**, `time.epoch(year, month, day, 12, 0)`, so the grid and
the detail always agree and a day has one moon. The lit side is drawn for the northern hemisphere
(waxing on the right); the app has no hemisphere setting, because the system has no place to keep it.

## How it is used

- **A finger that falls still selects the day it is on.**
- **A finger that walks sideways turns the month**, as in the agenda: to the left is the next month
  and to the right the previous one, like the pages of a list of this system.
- **A finger that walks up or down moves the year**: up is the next year and down the previous one,
  which is what a person does not want to count twelve times.
- **The dial** does the same without a finger: `up`/`left` is the previous month, `down`/`right` the
  next one, the centre and the long press go to today.
- The month survives within the run and across a deep sleep in the `state` session: layout `v2` with
  `year`, `month` and `day`. It is the shape of the page and not a preference; a real boot starts it
  again from today.

## When the clock is not set

The app still draws the month it is told (January 1970, the epoch), but the detail says
`Clock not set` and `Set the clock` instead of inventing a next phase. The clock is set from
`Settings`.
