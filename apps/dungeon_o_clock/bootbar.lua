-- **The bar of the start** (26/12/2026, the owner: *«Afegeix una barra de progrés al splash (mentre carrega l'app)»*):
-- the manifest's `res/splash.png` is on the glass while the script loads and the dungeon, the room and its base are
-- built, and the system **owes the whole page** —that debt is what takes the picture away—. `ui.present_over()` puts
-- the bar's box over the picture and leaves the debt for the `ui.present()` of the page complete (docs/30, docs/50).
-- The drawing is 526 x 918 at 7,21 of a page of 540 x 960, so the bar goes in the clean band under it, **nine
-- pixels** —the thinnest this system draws: its frame is one pixel and only shows above eight (docs/90)—, 320 wide
-- from the left margin and **in rows of the glass**: `ui.caps().y` is the row of the system's bar, which is above the
-- page of the app. **It is not centred because the stamp of the build is**: `lunokOS v<version>` takes the bottom
-- right corner (x 344..524, rows 930..944 of the glass, `splash.cpp`), and a bar of 320 centred on the same rows
-- would draw over it (seen in the mock and in a run of the emulator).
--
-- **A few steps and not one per thing**: a paint of this glass is a tenth of a second, so the bar walks four times
-- and never for nothing (docs/50). **It is let go before the page is built**: the boxes of what the app has drawn go up
-- with `ui.present_over()`, so a bar that lived past `build_page` would paint the page over the splash (seen in the
-- run of the emulator: a whole-glass du at that step). The name of the stage goes to the log and not to the page, which is what the owner
-- took out of the bar of Fonts (docs/30). **Only the start of the app draws it**: `fresh_game` is also the New game of
-- the settings, where the page is the app's and the splash is gone. It lives in a module of its own because the entry
-- file of the app is already at the edge of the 96 KB a source may have (kSourceCap, docs/40).
-- The bar goes from the left margin (16, the margin of the page) and ends 8 px before the stamp: 196 px of the right
-- side are the words and their air.
local M = { glass_y = 930, h = 9, steps = 4, n = 0, left = 16, stamp = 196 }

-- **No splash, no bar** (26/12/2026, the owner: *«the load bar of the splash appears when coming back from an alarm; if
-- there is no splash there is no progress bar»*): a quiet return is composed into the buffer and presents nothing, and
-- the system paints no picture for it, so a bar raised there is left on the glass with no page to come over it.
local function no_splash()
  return app ~= nil and app.args ~= nil and app.args.restore == true and app.args.quiet == true
end

function M.start(tag)
  M.tag = tag or ''
  if no_splash() then return end
  local caps = ui.caps()
  if caps == nil then return end
  local width = math.min(320, caps.width - M.left - 8 - M.stamp)
  if width % 2 ~= 0 then width = width - 1 end
  local bar = ui.progress(width, M.h)
  if bar == nil then
    console.print(M.tag .. 'the bar of the start was not made')
    return
  end
  bar.value = 0
  bar:place(M.left, M.glass_y - caps.y)
  M.widget, M.n = bar, 0
  ui.present_over()
end

function M.step(what)
  if M.widget == nil then return end
  M.n = M.n + 1
  if M.n > M.steps then M.n = M.steps end
  M.widget.value = math.floor(100 * M.n / M.steps)
  if what ~= nil then console.print(M.tag .. 'loading ' .. what) end
  ui.present_over()
end

function M.stop()
  if M.widget == nil then return end
  M.widget:release()
  M.widget, M.n = nil, 0
end

return M
