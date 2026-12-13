---
description: "The mandatory `state` session of every app of this system — the shape of the view a person left behind. Use when touching, reviewing, writing or porting any app under apps/, or when an app does not come back as the person left it."
applyTo: "apps/**/*.lua"
---

# The `state` session of the apps (rule, 0.189.12)

**And it holds for a single power-on, with sleep as the exception** (0.189.167 and 0.189.176): the
kernel **clears the `state` of every app at every real boot**, but **not when the board comes back
from a deep sleep** — there the page must be exactly the one the person left, and the `state` is
what brings it back —. So an app that comes back to its shape does it within the same power-on or
after a sleep, and never across a reboot. Do not put anything in it that you have to find after a
shutdown: that is `fs.data`, not `state`.

**Every app with a page has `sys.session('state', 1024)` and that is what makes the view come back
exactly as the person left it**: the widget that had the circle, the page of a list or a grid, the
tab that was chosen, the boxes that were checked, the content of the text boxes and how far a long
box was scrolled. The whole contract — the format, the code that is copied, when it is saved and
when it is read — is in **`docs/30-lua-api.md` § "The `state` session"**; the list of what has to be
mapped into it when porting an app is in **`docs/45-porting-an-app-from-the-paper.md` § "5 bis"**.

## What you must do every time you touch the code of an app

1. **Go over the `state` session** even if the change does not look related: read the block in
   `build()` **before** placing anything, save it at every change of shape and also in `on_pause`,
   `on_save` and `on_close`.
2. **Judge what you read** before using it: `tonumber` it and clamp the page and the tab to the ones
   that exist, and put the focus on a widget that is there; a widget that does not exist is not a
   focus, it is a page without a circle.
3. **If a widget changes its name, one is removed or a new one arrives, raise `kLayout`** (`v1` →
   `v2`). Never migrate an old shape into a new one: a state of another shape is thrown away.
4. **The block can do nothing but remember the shape**: if what you want to put in it is a decision
   of the person (theme, unit, language, order), it goes to `/cfg` or to `fs.data`, not to `state`.
   The test: if the app can decide it on its own and the person would not miss it, it is shape.
   **And the name of the document the app has open does not go in it either** (0.192.56): the
   kernel **clears the `state` at every real boot**, so a page that read it would come back to the
   default document — Paint, which saved the drawing in its file, always opened the scratch of
   another drawing when it came back —. A document is remembered in a **session of its own**
   (`sys.session('status', 256)`, with the path inside), which is what the kernel saves on the card
   before switching the board off; and if the app needs to undo a step, what it saves is a capture
   in another session (`undo`) that is thrown away with `sys.session_destroy` when the page leaves,
   because a live block is written to the card at every pause.
5. **Check that `sys.session` can return `nil`** (the memory was short): the app must build the page
   as if it were the first time, not crash.
6. **And check that the block you have saved is still yours** (0.192.55, and this kills apps):
   `alive()` is `false` from the moment the allocator has given it back for lack of memory, and then
   `clear()`, `write()` and `read()` **raise `the session memory was given back`** and the app ends.
   Paint crashed saving a drawing — the capture of the pixels asks for one hundred and eighty
   kilobytes, so the pressure arrives exactly when you save — and there were twelve more apps with
   the same hole. The guard is one line, and it goes next to the request, not at every call:

   ```lua
   local function the_state()
     if state_block ~= nil and not state_block:alive() then state_block = nil end
     if state_block == nil then
       local block = sys.session('state', kStateBytes)
       if block == nil then return nil end
       state_block = block
     end
     return state_block
   end
   ```

   And an app that writes a lot asks for it again just before writing, because between the request
   and the write there is the work of the page.

## What never goes in it

- Preferences of the person. Documents, games and notes (that is app data, with its file in
  `fs.data`).
- Caches that the app rebuilds by reading the disk: they have their own key (`apps`, `index`…) and
  they are not `state`.
- Nothing about the hardware or about the person: not the battery, not the time, not the name.
