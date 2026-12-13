# The source images of the moments that come from PaperOS

**They are not the image the system draws**: they are what was looked at to copy the drawing, and
they stay here so that the copy can be checked without going to the other repository.

| file | where it comes from |
|---|---|
| `lowbatt-paperos.png` | `~/code/PaperOS/captures/Power off - the battery is low.png`, 540 × 960 and eight bits: the screen PaperOS draws with `drawPowerOffScreen(canvas, PowerOffNotice::BatteryLow)` (`src/ui/power_screen.cpp`, and the badge is `drawBatteryLowMark`) |
| `bear-sleeping-clipart-14.webp` | the sleeping bear of the `sleep` moment, brought by the owner on 15/11: 900 × 930, **RGB and no alpha channel** — the white and grey checkerboard of the false transparency is in the pixels — and with the line `by cleanpng.com` below the grass. `tools/make_bear_sleep.py` is what pulls the drawing out of it and what writes `data/res/splash/sleep.png` (1 024 × 454 → 500 × 310) |

**There is no capture of the charging card**, and it is not an oversight: PaperOS's
`tools/ui_preview.cpp` only draws the bar with the cable inside it (`Bar - the battery is charging`),
not the card
of `src/apps/charging_app.cpp`. So the source of that one is **the code** — `ChargingApp::arrange` and
`::onDraw`, with the six-dot bolt of `src/ui/title_bar.cpp` (`fillBolt`) — and it is what
`tools/make_splash_from_paperos.py` copies number by number.

The result of the copy: `data/res/splash/lowbatt.png` and `data/res/splash/charging.png`, **cropped to
the drawing** (0.183.4): 540 × 456 and 293 × 200. The design is drawn on top of the 540 × 960 page of
PaperOS and is saved as what the ink occupies, which is what the system draws. The low-battery badge
comes out **at 67 pixels** of the capture over 11 468 of ink (0.6 %, and it is the antialiasing of the
edge of the triangle): the rest is the same image, and the ink box is the same (251..707 from top to
bottom). The only intended difference is the name of the system, which on the first line says
`lunokOS` and not `PaperOS`.
