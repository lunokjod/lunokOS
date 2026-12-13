-- **Device Lock**: the page that hides what is on the glass, with the padlock and the three taps.
--
-- It is a port of `OLD/PaperOS/src/apps/lock_app.cpp` and it has to be **the same picture**: the padlock is drawn with
-- the same percentages —a body as tall as it is wide with a stroke and not a slab of ink, a shackle of two thirds of
-- the body whose legs go into it, the plate of the keyhole and the two rivets at the foot— and the two sentences and
-- the three dots sit in the same places, with the same 3 seconds between one tap and the next (the owner: *«I want an
-- exact copy except for the calls to the system»*).
--
-- What changes is only what the system calls are: PaperOS asked its host for the whole glass and for the way out and
-- hid an app that was still alive under it; here it is `admin.LockScreen` and `app.exit`, which are this system's own
-- doors. And the taps: PaperOS counted the UP of a finger that had not travelled on the middle third of the glass, and
-- here the padlock is **a control with no frame** and the three taps are its three clicks —one tap of a finger is a press
-- and a release of the control, which is the same count with the box the person is looking at— (docs/30, docs/90).
--
-- **And the system must stop closing the app with three taps** (0.189.101): three taps on the glass are the way out of
-- every app and the kernel takes the gesture before the page reads it, so a page that counts taps to open itself would
-- be closed by the third one. `admin.triple_tap_close(false)` is that door closed on the system's side (docs/30).
--
-- **The drawing carries not a single grey**: paper and ink, and ink only for the hole and the details. That is what lets a
-- cheap pass (`du`) carry it and what keeps the panel from having to be washed to show it (docs/50).

-- **The three taps and the window**, which is the owner's number: three taps and no other number, and three seconds between one and
-- the next —not from the first—, because what separates them is a person tapping with a hand resting on the glass.
local kTapCount = 3
local kTapWindowMs = 3000

-- **The three circles of the count**: the radius, the distance between them and the thickness of the ring of the one still owed.
local kDotRadius = 9
local kDotStep = 34
local kRingWidth = 3

-- **The two sentences**, with the measures of the PaperOS view: the title is 57 pixels of line and the hint 33, which on
-- this face of eleven pixels a step are five steps and three.
local kTitleText = 'Device locked'
local kHintText = 'Tap three times to unlock'
local kTitleScale = 5
local kHintScale = 3

-- **The gaps of the PaperOS view** (`padLarge` 18, `gap` 10), which are what separates the padlock from the sentence, the sentence
-- from the hint and the hint from the circles.
local kGapIcon = 48
local kGapTitle = 16
local kGapHint = 24

-- **The proportions of the padlock**, the ones of `lock_app.cpp` and the ones of `tools/make_lock_icon.py`: a single set of numbers for the
-- view and for the app's icon.
local kBodyWPercent = 34
local kBodyHPercent = 95
local kLiftPercent = 45
local kShacklePercent = 62
local kRingPercent = 12
local kStrokePercent = 6
local kCornerPercent = 14
local kPlatePercent = 26
local kPlateThick = 4
local kKeyPercent = 8
local kRivetPercent = 4

-- **The count**, which is the only thing this page has to say inside the app.
local taps = 0
local lastTapMs = 0
-- **And the door the third tap asks for**: it is done at the page's turn and not inside the control's hook (see `count_a_tap`).
local unlock_wanted = false

-- **Where each thing goes**, in pixels of the view: it is made again when the glass changes size or rotation.
local box = {}

-- ------------------------------------------------------------------ the drawing

-- **A rectangle with round corners**, made of two bars and four discs: it is what this system has no
-- primitive for and what the padlock needs for its body and its shackle. **And it is drawn on the canvas it is told** (0.189.101):
-- the padlock is no longer ink of the page but the face of a button, and the button carries the drawing in a canvas of its own (docs/30).
local function round_fill(at, x, y, w, h, radius, level)
  if radius <= 0 then
    at:rect(x, y, w, h, level)
    return
  end
  at:rect(x + radius, y, w - 2 * radius, h, level)
  at:rect(x, y + radius, w, h - 2 * radius, level)
  at:disc(x + radius, y + radius, radius, level)
  at:disc(x + w - radius - 1, y + radius, radius, level)
  at:disc(x + radius, y + h - radius - 1, radius, level)
  at:disc(x + w - radius - 1, y + h - radius - 1, radius, level)
end

-- **The padlock, with the proportions of the PaperOS view**: the body is an outline —the same round box twice,
-- the second one in paper—, the shackle is a ring with the legs inside the body, and the solid black is only the plate, the hole,
-- the slot and the two rivets.
local function paint_padlock(at, x, y, body_w, ink, paper)
  local body_h = body_w * kBodyHPercent // 100
  local lift = body_w * kLiftPercent // 100
  local body_top = y + lift
  local stroke = body_w * kStrokePercent // 100
  local corner = body_w * kCornerPercent // 100

  local hoop_w = body_w * kShacklePercent // 100
  local hoop_t = body_w * kRingPercent // 100
  local hoop_r = hoop_w // 2
  local hoop_x = x + (body_w - hoop_w) // 2
  round_fill(at, hoop_x, y, hoop_w, lift + hoop_r, hoop_r, ink)
  round_fill(at, hoop_x + hoop_t, y + hoop_t, hoop_w - 2 * hoop_t, lift + hoop_r - hoop_t, hoop_r - hoop_t, paper)

  round_fill(at, x, body_top, body_w, body_h, corner, ink)
  round_fill(at, x + stroke, body_top + stroke, body_w - 2 * stroke, body_h - 2 * stroke, corner - stroke, paper)

  local plate_r = body_w * kPlatePercent // 100
  local plate_t = body_w * kPlateThick // 100
  local key_r = body_w * kKeyPercent // 100
  local cx = x + body_w // 2
  local face_y = body_top + body_h // 2
  local hole_y = face_y - plate_r * 30 // 100
  local slot_w = key_r * 14 // 10
  local slot_y = face_y + plate_r * 45 // 100

  at:disc(cx, face_y, plate_r, ink)
  at:disc(cx, face_y, plate_r - plate_t, paper)
  at:disc(cx, hole_y, key_r, ink)
  at:rect(cx - slot_w // 2, hole_y, slot_w, slot_y - hole_y, ink)
  at:disc(cx, slot_y, slot_w // 2, ink)

  local rivet_r = body_w * kRivetPercent // 100
  local rivet_y = body_top + body_h - stroke - rivet_r * 2
  at:disc(x + body_w * 22 // 100, rivet_y, rivet_r, ink)
  at:disc(x + body_w * 78 // 100, rivet_y, rivet_r, ink)
end

-- **The padlock is a control with no frame and the drawing inside it** (0.189.101, the owner: *«the app must register the triple tap on the
-- button with no frame with the padlock drawing»*): a canvas of its own with `focusable` and `on_click` is the button this page wants
-- —the finger falls on it, the dial can take it and **the three taps are its three clicks**— and **it is not a `ui.button` with
-- `framed = false`**, which is the frameless button of the system, for a reason that is seen on the glass: a button paints its face on
-- every press and a box of one hundred and eighty-four by two hundred and fifty-five pixels of paint leaves **the grey ghost
-- of the box** over the padlock (measured on the emulator, 15/11). A canvas paints when the app says so and never on a press: the
-- click only counts, and the signal a person receives is the circles (docs/30, docs/50, docs/90).
--
-- **The canvas is the width of the button and one pixel more if need be** (docs/30): `ui.canvas` cuts an odd width down to even, and a
-- row too many is worth more than a padlock sheared by one pixel.
local padlock = nil
-- **The count is carried by the control and done where the window of the taps is** (0.189.101): the control is built before the counting
-- is written, so the name is said here and filled in below —a `local function` after this line would be a global to the
-- handler and the padlock would count to `nil`.
local count_a_tap

-- **The face of the padlock, when the system asks for it**: ink on paper (docs/30, docs/50).
--
-- **And only when the padlock has changed** (0.189.101): the system asks for the drawing of a control when it touches it —the press
-- marks the control as changed even if the drawing knows nothing about it—, and painting one hundred and eighty-four by
-- two hundred and fifty-five pixels with ink again costs an `a2` pass that leaves **the grey ghost of the box** over the
-- padlock: three taps and the lock screen has a box that PaperOS did not have (measured on the emulator, 15/11). What
-- this page draws does not change on a tap, so the drawing is made when it is born and when the glass changes size, and on
-- a tap nothing is done —which is what this system says of a control that has nothing to paint again (docs/30, docs/90).
local owes_the_drawing = false

local function paint_the_padlock(canvas)
  if not owes_the_drawing then return end
  owes_the_drawing = false
  canvas:clear(15)
  paint_padlock(canvas, 0, 0, box.body_w, 0, 15)
end

local function make_the_padlock()
  if padlock ~= nil then
    padlock:release()
    padlock = nil
  end
  local wide = box.body_w + box.body_w % 2
  local face = ui.canvas(wide, box.icon_h)
  if face == nil then
    console.print('device lock: no room for the padlock')
    return
  end
  face:place((box.width - wide) // 2, box.icon_y)
  owes_the_drawing = true
  face.focusable = true
  face.on_click = function() count_a_tap(sys.time_ms()) end
  face.on_draw = function(self) paint_the_padlock(self) end
  padlock = face
end

-- **The three circles and nothing else**, which is all that one tap changes: the one that has fallen is full and the one still owed is a ring
-- of the same size, so the row does not change width while somebody taps.
local function paint_dots()
  for i = 1, kTapCount do
    local cx = box.dots_x + (i - 1) * kDotStep + kDotRadius
    local cy = box.dots_y + kDotRadius
    ui.disc(cx, cy, kDotRadius, 0)
    if i > taps then ui.disc(cx, cy, kDotRadius - kRingWidth, 15) end
  end
end

-- **Where each thing goes**, with the same arithmetic as the PaperOS view: everything comes out of the short side of the view, so
-- the same padlock is the same drawing with the panel turned and only the sentences around it move.
local function arrange(width, height)
  local unit = math.min(width, height)
  local title_h = ui.line_height(kTitleScale)
  local hint_h = ui.line_height(kHintScale)

  box.body_w = unit * kBodyWPercent // 100
  box.icon_h = box.body_w * kLiftPercent // 100 + box.body_w * kBodyHPercent // 100
  box.title_h = title_h
  box.hint_h = hint_h
  box.dots_h = kDotRadius * 2

  local block = box.icon_h + kGapIcon + title_h + kGapTitle + hint_h + kGapHint + box.dots_h
  local y = (height - block) // 2
-- **The floor**: a block that does not fit starts where the margin starts, so what is lost is the blank below and
-- never the sentence.
  if y < 12 then y = 12 end

  box.width = width
  box.height = height
  box.icon_x = (width - box.body_w) // 2
  box.icon_y = y
  y = y + box.icon_h + kGapIcon
  box.title_y = y
  y = y + title_h + kGapTitle
  box.hint_y = y
  y = y + hint_h + kGapHint
  box.dots_y = y
  box.dots_x = (width - kTapCount * kDotStep) // 2
end

-- **A letter centred**, which is how the PaperOS view places them (`TextAlign::Center`).
local function centered(text, y, scale, level)
  local w = ui.text_width(text, scale)
  local x = (box.width - w) // 2
  if x < 0 then x = 0 end
  ui.text(x, y, text, scale, level)
end

-- **The whole page**: the paper, the two sentences and the circles. **The padlock is not here** (0.189.101): it is a control of its own with
-- the drawing inside it, and its canvas is painted when the system asks it to. It is painted when the app arrives and when the glass
-- changes, and not on a tap —a tap only makes the row of circles again—.
local function paint_page()
  ui.clear(15)
  centered(kTitleText, box.title_y, kTitleScale, 0)
  centered(kHintText, box.hint_y, kHintScale, 0)
  paint_dots()
-- **The strongest wash that does not flash** (0.179.5): the lock screen is painted over whatever was on the glass, and
-- what was there can be anything, so the page asks for the sixteen levels without a flicker.
  ui.present('gl16')
end

-- ------------------------------------------------------------------ the taps

-- **A count that has cooled down empties itself**: the window is between one tap and the next, and when it passes the counter goes
-- back to zero and the row is painted again, because a full dot that stays there forever is a screen that remembers a tap
-- from yesterday.
local function window_gone(now)
  if taps == 0 then return false end
  return now < lastTapMs or (now - lastTapMs) > kTapWindowMs
end

local function paint_the_dots_only()
  ui.rect(box.dots_x - 2, box.dots_y - 2, kTapCount * kDotStep + 4, box.dots_h + 4, 15)
  paint_dots()
-- **The cheap pass and only its box**: three dots of two tones are what `du` carries, and sending the whole screen
-- to the panel for one tap is what the owner found out of place in the games (0.189.x, docs/50).
  ui.present('du')
end

local function unlock()
-- **The way back is the system's and not this page's** (docs/30): the bar comes back and the app closes, and what was
-- behind comes back to its screen. **And the bar does not come back up to here**: this app is an administrator one
-- (`admin` in the manifest's `permissions`) and the screen is **locked**, so the system does not let it recover with three
-- taps nor with any `ui.full_screen(false)` of another page; the latch is this line (0.189.99, docs/30).
  admin.LockScreen(false)
-- **And it says so in the system log** (0.189.101, the owner: *«Put a system log here to warn»*): the lock came off
  -- because three taps fell on the padlock, and a line here is the difference between a page that closed and a page that let
  -- somebody in. What writes it is the console path, which is the only door this API has to say a thing —the log of
  -- the ring (`log.info`) is not there for Lua yet (docs/30)—, and the system says its own half line already: `[I][UI] the screen
  -- is unlocked`.
  console.print('device lock: three taps on the padlock, the screen is unlocked')
  -- **And the page of the start comes behind the latch** (0.189.159, the owner: *«Start the lock first and then, if there is a home
  -- defined, you start it from device_lock»*): the board boots into this page and not into the launcher, so the launcher is
  -- asked for here —`cfg home` is the person's word for it—. **`app.run` is the whole road**: the wish is carried out at the
  -- end of the turn and the app that asked for it is the one that goes away, so this page must **not** call
  -- `app.exit()`: the exit ends the turn before the kernel reads the wish and what is left is the prompt (seen on the emulator,
  -- 17/11). A home that is not chosen (`none`) or that is this very page is not started: an app that opens another one on top
  -- of itself is a page that comes back to a lock (docs/30, docs/40).
  local home = cfg.home()
  if home ~= nil and home ~= '' and home ~= 'none' and home ~= app.id then
    console.print('device lock: the page of the start is ' .. home)
    app.run(home)
    return
  end
  app.exit()
end

-- **And the tap that counts is a click of the button** (0.189.101): the system brings a real tap and release to it —the finger falls and
-- rises without walking— and the dial presses it from the centre, so three taps in a row are three clicks even if the touch
-- calls them `tap`, `double` and `triple` in the queue of gestures (which this page no longer reads, because the system does not close
-- it with them; see `admin.triple_tap_close`). The window of three seconds is still the owner's: what separates one tap from
-- another is a person and not the clock of the glass.
-- **The third tap opens nothing from here** (0.189.101): the click arrives inside a hook of the system —`on_click` is called from
-- the turn of the touch, in a protected call of its own— and what the hook cannot do is **undo the whole road of the page**: the
-- wish is a flag and the page's own turn does the rest. **`app.exit()` does cross the hook since 0.192.49** —the
-- goodbye is an intention and not an error, and the kernel's turn carries it out—, but this page has to do one thing before leaving
-- (open the `home` or clean the latch) and that is why the flag is still its way (docs/30, docs/90).
count_a_tap = function(now)
  if window_gone(now) then taps = 0 end
  lastTapMs = now
  taps = taps + 1
  if taps > kTapCount then taps = kTapCount end
  paint_the_dots_only()
  if taps < kTapCount then return end
  taps = 0
  unlock_wanted = true
end

-- --------------------------------------------------------------------- the app

-- **The whole glass, and with the latch on** (0.189.99): `ui.full_screen(true)` takes the bar away but the system brings it back with
-- three taps anywhere, and a lock screen that opens with three taps is not a door. `admin.LockScreen(true)`
-- is the same whole glass with the key turned: the bar does not come back, and with it there is no tap that opens the card of the
-- system —the only thing on this glass that can close the app below— (docs/30, docs/46 D1).
admin.LockScreen(true)
-- **And the three taps of the glass belong to this page** (0.189.101, the owner: *«admin.triple_tap_close(false) — turn the 3 taps off
-- so the system does not send it app.exit()»*): the three taps of the glass are the system's way out of any app and it takes
-- the gesture out of the queue before the page reads it, so the page that has to count them —this one— never saw one: an app
-- closed by a gesture it did not hear, and a lock with the door on the system's side. With the gesture left in the queue the
-- system closes nothing here, and the way out is the one this page draws (docs/30, docs/46 D1).
admin.triple_tap_close(false)

local view = ui.caps()
local width, height = view.width, view.height
-- **The first page is always painted** and not when the glass changes size: the view the system gives here can already be
-- the one of the whole glass, and a loop that only paints when it sees a different size would keep a blank page forever
-- (seen on the emulator, 15/11).
arrange(width, height)
make_the_padlock()
paint_page()

while true do
  view = ui.caps()
  if view.width ~= width or view.height ~= height then
    width, height = view.width, view.height
    arrange(width, height)
    make_the_padlock()
    paint_page()
  end

-- **And the third tap opens the page from here** (0.189.101): the wish is taken before the gestures are read, so a tap that
  -- arrived while the dots were being painted opens the page in this turn.
  if unlock_wanted then
    unlock_wanted = false
    unlock()
  end

-- **The queue of gestures is emptied and that is all** (0.189.101): the system does not read it here any more —that is what was asked for—
  -- and the taps that count are the clicks of the padlock, so a gesture is a line of the log and nothing else. A queue nobody
  -- empties is a gesture of yesterday arriving tomorrow.
  local gesture = touch.gesture()
  while gesture do gesture = touch.gesture() end

-- **And the count that cools down is seen**: without this, a full dot would stay there until the next tap.
  if window_gone(sys.time_ms()) then
    taps = 0
    paint_the_dots_only()
  end

  sys.delay(20):await()
end
