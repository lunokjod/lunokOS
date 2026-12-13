-- brokenapp: an app that breaks in seven different ways, to look at the error page of the system (0.189.162).
--
-- The owner: *«If an app crashes, the least would be to know why, with the screen and the fingers. A modal with the error message? I want
-- details of why an app crashes. Make a sample app that crashes in different ways when pressing some buttons. Call it "Broken App
-- Test"»*.
--
-- **Every button is a way of breaking and the reason is different**: a nil that is indexed, a global that is not a function, a
-- message of the app's own, an error thrown as a table, two tables compared, a recursion with no end and a string that does not fit
-- in the memory. The system paints the page of the error with what it said and the traceback of where, and it waits for its button
-- —the page is `kernel::app_error` and this app is only the way to call it— (docs/30, docs/50).
--
-- **And a loop with no end is not one of these seven ways** (0.190.2, the owner: *«Why does the test app not crash?»*): the turn budget of
-- the interpreter is **a slice and not a kill** (`docs/20`: «an app that never yields keeps running, but the console, the alarms, the
-- button, the glass and the radio get a turn between slices»), so an app inside a `while true` **does not die**: the system
-- takes the turn back, the page stays frozen and the error page never arrives. It was there as the seventh way of breaking since
-- 0.189.162 and it could not break; now the seventh button compares two tables, which is an error, and the budget of the turn is explained
-- where it belongs.
--
-- **The button does not break, and that is the lesson**: an error thrown inside `on_click` is a hook of the system and it is called in a protected
-- call of its own, so the app would go on as if nothing had happened. **What does cross the hook is `app.exit()`** since
-- 0.192.49 —the goodbye is an intention and not an error, and the turn of the kernel fulfils it when the hook has returned—, but a real
-- error does not: the button writes a wish and **the turn of the page** is what breaks, which is the path a control of this system takes for
-- anything that ends the app (docs/30, docs/90).

local kTitle = 4
local kBody = 2
local kMargin = 16
local kGap = 8

local view = ui.caps()
local width, height = view.width, view.height

-- **What the finger has asked for**, which the page carries out in its turn.
local wanted = nil

local function label(text, scale, y)
  local words = ui.label(width - 2 * kMargin, ui.line_height(scale) + 4)
  if words == nil then return end
  words.text = text
  words.scale = scale
  words.align = 'center'
  words.valign = 'middle'
  words.color = 0
  words.background = 15
  words:place(kMargin, y)
  return words
end

-- **The seven ways of breaking**, with the name of the one it is in the log of the app: a line that says what has been asked for is what makes
-- an error page reproducible. **And what is seen on the glass goes in English**, like the buttons and the rows of every
-- page of this system —the code and the comments are another thing— (docs/45).
local crashes = {
  { id = 'nil-index', text = 'An index into a nil',
    run = function()
      local nothing = nil
      return nothing.field
    end },
  { id = 'nil-call', text = 'Call what is not there',
    run = function()
      no_such_function_here()
    end },
  { id = 'message', text = 'An error with a message',
    run = function()
      error('the message this app wrote on purpose')
    end },
  { id = 'table', text = 'An error with a table',
    run = function()
      error({ code = 'E_BROKEN', message = 'an error thrown as a table' })
    end },
  { id = 'compare', text = 'Two tables compared',
    run = function()
      local first = {}
      local second = {}
      return first < second
    end },
  { id = 'recursion', text = 'A recursion with no end',
    run = function()
      local function down(n) return down(n + 1) + 1 end
      return down(1)
    end },
  { id = 'memory', text = 'A string that does not fit',
    run = function()
      local big = string.rep('x', 64 * 1024 * 1024)
      return #big
    end },
}

local function build()
  ui.clear(15)
  local top = kMargin
  label('Broken App Test', kTitle, top)
  top = top + ui.line_height(kTitle) + 4

  label('A button, and the page of the error', kBody, top)
  top = top + ui.line_height(kBody) + kGap

  local row = ui.line_height(kBody) + 20
  for _, one in ipairs(crashes) do
    local button = ui.button(width - 2 * kMargin, row)
    if button ~= nil then
      button.title = one.text
      button.background = 15
      button.border = 0
      button.on_click = function()
        console.print('brokenapp: ' .. one.id)
        wanted = one.id
      end
      button:place(kMargin, top)
      top = top + row + kGap
    end
  end
  ui.present('gc16')
end

build()

while true do
  local now = ui.caps()
  if now.width ~= width or now.height ~= height then
    width, height = now.width, now.height
    build()
  end

  -- **And here it breaks**: the wish of the button is carried out in the app's own turn, which is the only place an error of this app
  -- is an error of the app and not of a hook of the system (docs/30, docs/90).
  if wanted ~= nil then
    local which = wanted
    wanted = nil
    for _, one in ipairs(crashes) do
      if one.id == which then
        one.run()
        console.print('brokenapp: ' .. which .. ' did not break, which is a bug of this app')
      end
    end
  end

  local gesture = touch.gesture()
  while gesture do gesture = touch.gesture() end
  ui.present()
  sys.delay(30):await()
end
