-- editor: a page you type into, with the menu bar of the system over it.
--   run editor [path]
--
-- **File** makes a new page, saves it where it is, saves it somewhere else and closes it —**there is no `Open`**: a file is
-- opened from `Files`, which is the page that has the list and the permission to walk the tree (1.1.67, l'amo: *«Cap
-- aplicació ha de tenir "Open", es fa sempre a través de "Files"»*)—; **View** turns the page read-only and turns the
-- wrapping of long lines on and off. The two entries of View wear a **box**, which is how this system draws a checkbox inside a menu:
-- filled when the setting is on, because the glass has ink and paper and no third tone for "on", and empty when it is
-- off —an entry with a `checked` is a switch and an entry without one is a command— (docs/30).
--
-- **The document is the app's copy**: the box of lines keeps the text it was given and hands the new one over on
-- every key, so opening a file is a field written here and a `present`, and the page is never asked what it holds
-- (docs/30, docs/90).
--
-- **The bar is in front of the page, and it is as tall as its row while nothing hangs from it and as tall as the
-- page while a menu does**: a finger on an entry has to land on the bar and not on the text under it, and how tall
-- a menu comes out is the system's arithmetic —the app does not guess it, it gives the bar the room to cover it—
-- (docs/30, docs/90).
--
-- **Where a file is written is the filesystem's to say**: an app writes its own ground (`/data/editor`) and the
-- path the prompt named (`run editor /sd/notes.txt`). A save the kernel refused says which path it refused and
-- that starting the editor with that path is what grants it (docs/70).
--
-- **The page a person left is the page that comes back** (1.1.66): every document the editor has —named, new, saved
-- or not— is copied into `/data/editor/buffer` while it is open, and that copy is what the next run opens, so an
-- alarm, a dead battery or a Close with unsaved changes does not take the text away. Without a buffer the page is
-- **clean and nameless** and the first Save asks where it goes; there is no sample file opened by default.

-- The row of the bar: what the app asks the control for plus the line under it, which is what a finger presses. The
-- system never makes a row smaller than forty-four and this one is a comfortable fifty-two (docs/30, docs/90).
local kBarHeight = 52
local kBarRow = 54
-- **The two lines under the page are a caption and not a title** (0.108.0): they were at the size of the glass —nine
-- hundred and twelve pixels of page with a footer of a hundred and eight— and the owner read what it does on the
-- board: *«l'app editor lua te al peu un text massa gros»*. At two steps the same words take a line of fourteen pixels
-- and the page keeps the room (docs/30, docs/92).
local kSmall = 2
local kStatusH = 28
local kNoteH = 24
-- **Un `du` per tecla i un sol rentat net cada quatre** (0.179.35): every key used to ask the glass for a `gld16` —four
-- hundred and fifty milliseconds of a page painted for one letter, which is what a person writing felt as *«va tot molt
-- lent»*—. The quick pass is a hundred and twenty and keeps five sixteenths of what it finds, so four of them cost less
-- than one clean pass and the fifth key pays it: a letter costs a hundred and sixty on average and the page is washed
-- clean often enough that the ghost of the letters before is not read (docs/50, docs/92).
local kWashEvery = 4
-- **EL BUFFER, QUE ÉS EL QUE FA QUE UNA PÀGINA NO ES PERDA** (1.1.66, l'amo: *«L'app editor perd el context entre
-- execucions i amb la interrupció d'una alarma, el buffer torna a l'arxiu per defecte… el buffer s'ha de guardar en algun
-- lloc si no s'ha guardat»*): the text a person is writing —saved or not, named or not— is copied into the ground of the
-- app, and that copy is what the next run opens. Una app que no pot perdre la feina d'una persona la desa ella mateixa,
-- perquè el `state` del nucli no és capaç de dur un document (docs/30, docs/70).
local kBufferName = 'buffer'
-- **Cada dos segons mentre hi ha canvis**: a write is a temporary file and a rename, o sigui que no es pot pagar a cada
-- tecla; el que no pot esperar és un apagat, i eixe el cobreixen `on_pause`, `on_save` i `on_close`, que el nucli crida
-- abans de deixar la pàgina (docs/30, docs/50).
local kBufferMs = 2000
-- **I una pàgina nova no és la d'exemple**: obrir sempre `notes.txt` era obrir el document d'un altre damunt del que la
-- persona havia deixat a mitges (1.1.66, l'amo: *«No usis arxiu per defecte si inicies per primer cop en la sessió, usa
-- buffer net»*). El document d'exemple continua a `/res` per a qui el vulga obrir (docs/30, docs/70).
-- **A file the person has to name** starts in the app's own ground, which is the one place it may write without the
-- prompt having named a path (docs/70).
local kNewPath = '/data/editor/note.txt'

local box, status, note, bar, kb
local card, card_title, card_field, card_ok, card_cancel
local resume, layout, accept_card, ask_path
local write_buffer

local view = ui.caps()

-- **The document**: the text, where it came from, and the two switches of View. `dirty` is the `*` of the status
-- line, `readonly` is the absence of the keyboard, and `wrap` is the field of the box (docs/30, docs/90).
local doc = {
  path = nil,
  text = '',
  cursor = 0,
  dirty = false,
  pending = false,
  readonly = false,
  wrap = true,
  note = '',
  -- **Els comptes de tecles des de l'últim rentat net** (0.179.35): `on_change` pays a `du` and every `kWashEvery` keys
  -- the `gld16` that takes the ghost away (docs/50, docs/92).
  keys = 0,
}
local asking = nil   -- 'open' or 'save as' while the card is up
local quits = false  -- Close of the File menu
local bar_tall = false

local function code_of(err)
  if type(err) == 'table' then return tostring(err.code or err.message) end
  return tostring(err)
end

-- **Which row of the text the caret is on**, counted from one: the box says how many rows the whole text has
-- (`box:lines()`, 0.88.0) and this counts the breaks before the cursor, which is the only thing the box does not
-- say —it says where the window starts and not where the person is writing— (docs/30).
local function current_row()
  local _, breaks = string.gsub(string.sub(doc.text, 1, doc.cursor), '\n', '')
  return breaks + 1
end

-- **Two lines at the bottom of the page**: the state —the name of the file, its size and the row of the caret— and,
-- under it, the last thing that happened or, when nothing has, the two switches of View. One line for both is a line
-- that a path and a sentence do not fit in on this glass, and the note is the one place a person on the board reads
-- what a Save did (docs/30).
local function status_text()
  local total = 1
  if box ~= nil then total = box:lines() or 1 end
  local parts = {doc.dirty and '*' or ' ', doc.path or '(no file)', #doc.text .. ' B',
                 'row ' .. current_row() .. '/' .. total}
  return table.concat(parts, '  ')
end

local function flags_text()
  local parts = {}
  if doc.wrap then parts[#parts + 1] = 'wrap' end
  if doc.readonly then parts[#parts + 1] = 'read only' end
  if #parts == 0 then return '' end
  return table.concat(parts, '  ')
end

local function say()
  if status ~= nil then status.text = status_text() end
  -- **The note when there is one and the switches when there is not**: a line that says nothing is a line of the page
  -- spent, and the two ticks of View are what a person looks for when nothing just happened (docs/30).
  if note ~= nil then note.text = (doc.note ~= '') and doc.note or flags_text() end
end

-- **The whole page is painted again and clean**: opening a file, closing a card and unfolding a menu are moments
-- where the page changes all at once, and `gld16` is the wash that takes the old one away without a blink
-- (docs/50, docs/92).
local function redraw()
  -- **The text goes into the box with the page already measured**: a box that is told its text and then resized is a
  -- box that draws its rows at the size of before, and the rows of a long line move when the size changes (docs/30).
  if doc.pending then
    doc.pending = false
    box.text = doc.text
    box.cursor = doc.cursor
  end
  say()
  ui.present('gld16')
end

-- **Every control of the page owes its pixels again**, children included: a control that has already been composed
-- has nothing to compose, so wiping the canvas under it and presenting would leave its place empty (docs/30).
local function invalidate_all(control)
  control:invalidate()
  local kids = control.children
  if kids == nil then return end
  for i = 1, #kids do invalidate_all(kids[i]) end
end

-- **A menu is painted over the page and its card does not go away by itself** (0.86.2): the bar has no buffer of its
-- own —it paints the row and the card straight into the page—, so when the menu folds the pixels of the card are
-- still on the canvas under it. The page is painted again whole: the canvas is wiped, every control is asked for its
-- pixels again, and the bar draws its row (docs/30, docs/90).
local function repaint_page()
  ui.clear(15)
  invalidate_all(ui.root())
  redraw()
end

-- **Where the text goes when the file is not named**: the path of the open file, or the app's own ground. It is the
-- default the Save as card opens with, and the card shows it in full so nobody has to guess (docs/70).
local function path_or_new()
  return doc.path or kNewPath
end

local function load(path)
  local data, err = fs.read(path)
  if data == nil then
    doc.note = 'cannot open ' .. path .. ': ' .. code_of(err)
    return false
  end
  doc.text = data
  doc.cursor = 0
  doc.dirty = false
  doc.path = path
  doc.pending = true
  -- **A new file starts at the top**: the window a person had moved in the file before means nothing in this one,
  -- and the caret goes back to the first row (0.88.0, docs/30).
  box.top = -1
  doc.note = 'opened ' .. path
  console.print('editor: opened ' .. path .. ', ' .. #data .. ' bytes')
  write_buffer()
  return true
end

local function save(path)
  local written, err = fs.write(path, doc.text)
  if written == nil then
    local why = code_of(err)
    doc.note = 'cannot write ' .. path .. ': ' .. why
    -- **A refusal with a reason is a refusal somebody can act on**: the app's own ground and the path the prompt
    -- named are the two places it may write, and saying so costs one sentence (docs/70).
    if why == 'E_INVAL' then
      doc.note = doc.note .. ' (an app writes its own ground or the path the prompt named)'
    end
    console.print('editor: ' .. doc.note)
    return false
  end
  doc.path = path
  doc.dirty = false
  doc.note = 'saved ' .. path
  console.print('editor: saved ' .. path .. ', ' .. written .. ' bytes')
  -- **El buffer queda amb el que s'ha guardat**: the page is no longer unsaved, and the copy in the ground of the app says
  -- so, o sigui que el proper arrencament obri este document net i no una versió de hui (docs/30).
  write_buffer()
  return true
end

-- **The menus, built once and handed over**: an entry is a word, `{label=, checked=, enabled=}` or a dash, and the
-- tick of View is written here because the state of the document is the app's (docs/30, docs/90).
local menus = {
  {title = 'File', items = {
    -- **`New` és el primer, com a tot arreu** (0.192.84, l'amo: *«L'editor no té File -> New ????»*): a page with nothing in it
    -- and no name, i el primer `Save` demana on va (el camp de la targeta) en lloc d'inventar-se un fitxer (docs/30, docs/45).
    {label = 'New'},
    '-',
    {label = 'Save'},
    {label = 'Save as'},
    '-',
    {label = 'Close'},
  }},
  {title = 'View', items = {
    {label = 'Read Only', checked = false},
    {label = 'Word wrap', checked = true},
  }},
}

-- ---- la targeta que demana el camí (docs/30, docs/93) ----

-- **LES MIDES DE LA TARGETA, EN MIL·LÍMETRES** (1.1.67, l'amo: *«els modals de "New" i el de "Save as" són petits, horribles i
-- mal dibuixats»*): the card was two hundred and eight pixels tall, its title at scale 2 —which docs/93 says is a stain and not
-- a word— and two keys of fifty-six, o sigui sis mil·límetres, per sota del mínim de set que este vidre demana. El que una
-- targeta ha de tindre és el que diu la taula: **títol a escala 5** (35 px, 3,8 mm), **camp i botons de nou mil·límetres** (81
-- px), **marge de quatre** i **un píxel de línia** per al marc. I cap d'aquestes xifres és un píxel de la pantalla: el que es
-- tria és el mil·límetre i el que es pinta és la conversió (docs/93 §2 i §3).
local kPxMm = 9
local kTouchPx = 9 * kPxMm   -- el que un dit troba sense mirar
local kLeastPx = 7 * kPxMm   -- i el que no pot baixar mai
local kCardGap = 16          -- dos mil·límetres d'aire entre dues coses
local kCardMaxW = 480        -- cinc-centes quaranta menys quaranta de marge, o el màxim de llegir d'una línia

local card_w, card_h = 0, 0
local card_title_h, card_field_h, card_key_h = 0, 0, 0
local card_margin, card_gap = 24, kCardGap
local card_cancel_label, card_ok_label

-- **L'espai que hi ha de debò** (docs/30, docs/93): `ui.caps()` és la vista de l'app, que ja no té la banda del teclat a dins, o
-- sigui que estos números són el que queda entre la barra i el peu del vidre. Amb el teclat de la banda de mà a la T5S3 queden
-- **cent trenta-sis píxels**, i eixa és la raó perquè la targeta tinga graons en lloc d'una alçada fixa: el que no pot passar és
-- que el camp o els botons queden fora del vidre.
local function measure_card()
  local now = ui.caps()
  local title = ui.line_height(5)
  local field, key = kTouchPx, kTouchPx
  local margin, gap = 24, kCardGap
  local room = now.height - 16
  local function total(t, m, g)
    return m + t + ((t > 0) and g or 0) + field + g + key + m
  end
  -- **Els quatre graons**: la targeta sencera; els botons al mínim de set; sense títol; i els marges de dos píxels, que és el
  -- que fa que una targeta càpia en una vista de cent trenta-sis píxels (docs/93 §3).
  if total(title, margin, gap) > room then field, key = kLeastPx, kLeastPx end
  if total(title, margin, gap) > room then title = 0 end
  if total(title, margin, gap) > room then margin, gap = 8, 8 end
  if total(title, margin, gap) > room then gap = 2 end
  card_w = math.min(now.width - 40, kCardMaxW)
  card_h = total(title, margin, gap)
  card_title_h, card_field_h, card_key_h = title, field, key
  card_margin, card_gap = margin, gap
end

-- The children of the card are in the card's own pixels, so they are placed in one place and the card only moves and grows
-- (docs/30): a card that is told a size and then placed is a card whose box is the size of before.
local function place_card()
  if card == nil then return end
  measure_card()
  local now = ui.caps()
  card:resize(card_w, card_h)
  card:place(math.max(8, (now.width - card_w) // 2), math.max(8, (now.height - card_h) // 2))
  local inner = card_w - 2 * card_margin
  local at = card_margin
  if card_title_h > 0 then
    card_title:resize(inner, card_title_h)
    card_title:place(card_margin, card_margin)
    at = card_margin + card_title_h + card_gap
  else
    card_title:resize(0, 0)
  end
  card_field:resize(inner, card_field_h)
  card_field:place(card_margin, at)
  at = at + card_field_h + card_gap
  -- **Els dos botons es reparteixen l'amplada i cap dels dos baixa del mínim**: a card where `Cancel` is a slip of forty pixels
  -- is a card a finger cannot cancel (docs/93 §3).
  local half = (inner - card_gap) // 2
  card_cancel:resize(half, card_key_h)
  card_cancel:place(card_margin, at)
  card_cancel_label:resize(half - 16, card_key_h - 16)
  card_cancel_label:place(8, 8)
  card_ok:resize(half, card_key_h)
  card_ok:place(card_margin + half + card_gap, at)
  card_ok_label:resize(half - 16, card_key_h - 16)
  card_ok_label:place(8, 8)
end

-- The page, as the app has it now: the bar on top, the box of lines under it and the status at the bottom. Every
-- control is placed and sized here, which is what an `on_resize` needs (0.84.0, docs/30).
function layout()
  local now = ui.caps()
  -- **The text takes the glass** (0.108.0): the box goes from under the bar to the footer and from edge to edge, and
  -- the frame of the box is the only inset —an app that leaves twelve pixels of its own on each side is a page that
  -- gives away two hundred and forty pixels of a line of code— (docs/30, docs/92).
  local top = kBarRow
  local bottom = now.height - kStatusH - kNoteH
  box:resize(now.width, bottom - top)
  box:place(0, top)
  note:resize(now.width - 12, kNoteH)
  note:place(6, now.height - kStatusH - kNoteH)
  status:resize(now.width - 12, kStatusH)
  status:place(6, now.height - kStatusH)
  bar:resize(now.width, bar_tall and now.height or kBarRow)
  bar:place(0, 0)
  -- **I la targeta es torna a mesurar amb la pàgina nova**: un teclat que puja lleva centenars de píxels a la vista, i una
  -- targeta que no es torna a col·locar es queda mig fora (docs/30, docs/93).
  place_card()
end

local function close_card()
  if card == nil then return end
  -- **The children go with it**: `release` marks the control and its fills, and the system frees the slots after the
  -- page has been painted over them (docs/30).
  card:release()
  card = nil
  card_title = nil
  card_field = nil
  card_cancel = nil
  card_ok = nil
  card_cancel_label = nil
  card_ok_label = nil
  asking = nil
end

-- **Un botó amb la seua paraula a escala 4**: the label of a key is centred in it and reads at the size docs/93 asks for —the
-- text of a page at scale 3 and a stain at 2—, i el que es toca és el botó sencer i no la paraula (docs/30, docs/93).
local function a_buttons_word(parent, text)
  local label = ui.label(10, 10)
  label.text = text
  label.scale = 4
  label.align = 'center'
  label.valign = 'middle'
  parent:add(label)
  return label
end

-- **La targeta del camí, i només eixa** (1.1.67): the app used to have two cards behind the same function —one for `Open` and
-- one for `Save as`—, i obrir un fitxer és feina del `Files`; el que queda és **on va la pàgina** quan no té nom o quan es vol
-- una altra banda, i el camp arriba amb el camí posat perquè el cas normal siga prémer una tecla (docs/40, docs/93).
function ask_path()
  close_card()
  asking = 'save as'
  -- **El camí de la targeta es mesura abans de crear-la**: un canvas neix amb la seua mida i després només pot créixer amb
  -- `resize`, o sigui que el que es fa és mesurar, fer-la i col·locar-la (docs/30).
  measure_card()
  card = ui.canvas(card_w, card_h)
  if card == nil then
    doc.note = 'no room for the card'
    redraw()
    return
  end
  -- **El paper de la targeta i el seu marc d'un píxel**: the card is the two tones of this glass —ink around, paper inside—
  -- and the frame is one line of the thickness docs/93 gives a decorative line, o sigui dos píxels i no quatre (docs/93 §3).
  card.on_draw = function(self)
    -- **La mida es pregunta i no es recorda**: the card grows and shrinks with the room of the page —the keyboard takes the
    -- bottom away and the card goes down a step—, o sigui que el marc s'ha de pintar amb la caixa que el control té ara
    -- (docs/30, docs/93).
    local at = self:box()
    local w, h = card_w, card_h
    if at ~= nil then w, h = at.width, at.height end
    self:rect(0, 0, w, h, 0)
    self:rect(2, 2, w - 4, h - 4, 15)
  end

  -- **`Save as` i no una frase**: a card that says `Save the page as` at scale 5 is a title of sixteen letters in a line of
  -- four hundred and thirty pixels, o sigui que el vidre el talla amb punts suspensius —vist a l'emulador, 12/12—; la paraula
  -- del menú és la mateixa i cap en un títol de 3,8 mm (docs/93 §3).
  card_title = ui.label(card_w, ui.line_height(5))
  card_title.text = 'Save as'
  card_title.scale = 5
  card:add(card_title)

  -- **El camí es tecleja amb el teclat del sistema**: the card says where it will write and the person edits that line, i el
  -- text va a escala 4 perquè es puga llegir (docs/30, docs/93).
  card_field = ui.textbox(card_w - 48, card_field_h)
  card_field.scale = 4
  card_field.text = path_or_new()
  card_field.cursor = #card_field.text
  card_field.on_enter = function(self) accept_card() end
  card:add(card_field)

  card_cancel = ui.button(10, 10)
  card_cancel.on_click = function(self)
    close_card()
    resume()
  end
  -- **Cancel és l'esquerra i Save la dreta**, que és l'ordre de la casa: el que no fa res, lluny del polze que ve de la vora.
  card_cancel_label = a_buttons_word(card_cancel, 'Cancel')
  card:add(card_cancel)

  card_ok = ui.button(10, 10)
  card_ok.on_click = function(self) accept_card() end
  card_ok_label = a_buttons_word(card_ok, 'Save')
  card:add(card_ok)

  -- **The keyboard types into the field and not into the page** while the card is up: one band, one target
  -- (docs/30, docs/90).
  kb.target = card_field
  kb:show('alpha')
  place_card()
  say()
  -- **El paper darrere la targeta el neteja el control i no l'app** (docs/93 §4.1): the canvas has a view of its own and it is
  -- composed over the page, o sigui que el rectangle de paper que esta app pintava darrere seu era una segona veritat que el
  -- control ja diu.
  ui.present('gl16')
  -- **Les mides de la targeta al log**: the sizes are the ones docs/93 asks for —nine millimetres of field and of key, a title
  -- at scale 5 and a margin of four— and a case of the suite reads them instead of guessing them from the picture (docs/93 §6).
  console.print('editor: the card is ' .. card_w .. 'x' .. card_h .. ', field ' .. card_field_h .. ', keys ' ..
                card_key_h .. ', title ' .. card_title_h)
  console.print('editor: save as with ' .. card_field.text)
end

-- **Taking the card's answer**: the path is read before the card goes, because the field goes with it (docs/30).
function accept_card()
  if asking == nil or card_field == nil then return end
  local path = card_field.text
  close_card()
  if path == '' then
    doc.note = 'a path is needed'
    resume()
    return
  end
  save(path)
  resume()
end

-- ============================================================== the shape of the view (`state`, docs/30)

-- **EL LLOC ON ERA LA PERSONA AL DOCUMENT TORNA AMB L'APP** (0.189.52, la norma de la sessió `state` de docs/30 i
-- docs/45 §5 bis): `scroll` és la primera fila visible de la caixa de línies i `focus` quin dels dos controls tenia el cercle,
-- pel nom del control. **El document no hi és**: és dada de l'app i té el seu fitxer —`/data/editor/notes.txt` o el camí que
-- el prompt va dir—, i una caixa de mil vint-i-quatre bytes no és cap llibre (docs/30).
--
-- **El codi és el mateix de totes les apps i es copia sencer** (docs/30): a format que només llegeix aquest fitxer és un
-- format que no llegeix ningú.
local kStateBytes = 1024
local kLayout = 'v1'       -- bumped when a control is renamed or the page changes shape
local state_block = nil    -- the block: asked once and kept for the life of the app

local function the_state()
  -- **Un bloc que el sistema s'ha quedat no es pot fer servir** (0.192.55): the session blocks are the first thing the allocator
  -- gives back when the memory is short, and every call on one that is gone raises `the session memory was given back`, which ends
  -- the app. It is asked again —that is what the contract says an app must do— and if there is no room the page is built as if it
  -- were the first time (docs/30, docs/75).
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function escape(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\n', '\\n'))
end

local function unescape(text)
  return (text:gsub('\\(.)', function(c) return (c == 'n') and '\n' or c end))
end

local function save_state(now)
  local block = the_state()
  if block == nil then return false end
  local lines = { kLayout }
  for _, key in ipairs({ 'focus', 'page', 'tab', 'scroll', 'marked' }) do
    if now[key] ~= nil then lines[#lines + 1] = key .. '=' .. tostring(now[key]) end
  end
  for name, value in pairs(now.check or {}) do
    lines[#lines + 1] = 'check:' .. name .. '=' .. (value and '1' or '0')
  end
  for name, value in pairs(now.text or {}) do
    lines[#lines + 1] = 'text:' .. name .. '=' .. escape(value)
  end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  -- **El bloc és de mil vint-i-quatre bytes i el que s'hi escriu és més curt**: el que hi ha darrere és el zero amb què el
  -- nucli va fer el bloc, i una línia amb zeros al darrere no és cap valor —`tonumber` en treu `nil` i un nom deixa de ser
  -- el nom—, o sigui que el text s'acaba a la primera marca de zero (docs/30).
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now = { check = {}, text = {} }
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    elseif line:sub(1, 6) == 'check:' then
      local name, value = line:match('^check:([^=]+)=(%d)$')
      if name ~= nil then now.check[name] = (value == '1') end
    elseif line:sub(1, 5) == 'text:' then
      local name, value = line:match('^text:([^=]+)=(.*)$')
      if name ~= nil then now.text[name] = unescape(value) end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end
  return now
end

-- ---- the buffer: the page a person left, saved or not (`/data/editor/buffer`, docs/30, docs/70) ----

local function the_buffer_path()
  return fs.data(kBufferName)
end

-- **El document sencer cap en un fitxer i no en un bloc de memòria**: four lines of head and the text after them, o sigui que
-- el que no pot fer-se és buscar-hi una marca dins del text —un document pot contindre qualsevol cosa— i per això la
-- capçalera es compta en línies i el que ve després és el document tal qual (docs/30, docs/70).
write_buffer = function()
  local path = the_buffer_path()
  if path == nil then return false end
  -- **El terreny de l'app ha d'existir abans d'escriure-hi**: a write is a temporary file and a rename in the folder that
  -- holds it, and the folder of an app that has never written is not made by itself (docs/70).
  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end
  local head = table.concat({
    'editor-buffer v1',
    'path=' .. escape(doc.path or ''),
    'dirty=' .. (doc.dirty and '1' or '0'),
    'cursor=' .. tostring(math.floor(doc.cursor or 0)),
  }, '\n') .. '\n'
  local written = fs.write(path, head .. doc.text)
  if written == nil then
    console.print('editor: the buffer could not be written in ' .. path)
    return false
  end
  return true
end

-- **La pàgina que la persona va deixar**: `nil` quan no n'hi ha cap (el primer cop), i si el fitxer és d'una altra forma
-- —una versió vella o un tros tallat per un apagat— tampoc no és cap pàgina i es torna a començar de net (docs/30).
local function read_buffer()
  local path = the_buffer_path()
  if path == nil then return nil end
  local data = fs.read(path)
  if data == nil then return nil end
  local kept, dirty, cursor, text =
    data:match('^editor%-buffer v1\npath=([^\n]*)\ndirty=([01])\ncursor=(%d+)\n(.*)$')
  if kept == nil then return nil end
  return {
    path = (kept ~= '') and unescape(kept) or nil,
    dirty = (dirty == '1'),
    cursor = tonumber(cursor) or 0,
    text = text,
  }
end

-- **El que s'obre en arrencar** (1.1.66): el camí que el prompt ha nomenat mana, tret que el buffer siga d'eixe mateix camí
-- i tinga canvis sense guardar —que és el cas d'una alarma o d'un tancament sobtat: la persona hi tornava i el document era
-- el seu, no el del disc—. Sense camí i sense buffer, **una pàgina neta i sense nom**, i el primer `Save` pregunta on va
-- (l'amo: *«No usis arxiu per defecte… usa buffer net»*, docs/30, docs/70).
local function open_what_was_left()
  local asked = nil
  if app.args ~= nil and app.args.path ~= nil and app.args.path ~= '' then asked = app.args.path end
  local kept = read_buffer()
  if kept ~= nil and (asked == nil or (kept.dirty and kept.path == asked)) then
    doc.text = kept.text
    doc.path = kept.path
    doc.cursor = kept.cursor
    doc.dirty = kept.dirty
    doc.pending = true
    box.top = -1
    doc.note = kept.dirty and 'the page you left unsaved' or ('opened ' .. (kept.path or 'a page with no name'))
    console.print('editor: the buffer is ' .. (kept.path or 'a page with no name') .. ', ' .. #kept.text ..
                  ' bytes' .. (kept.dirty and ', unsaved' or ''))
    return true
  end
  if asked ~= nil then return load(asked) end
  doc.text, doc.path, doc.cursor, doc.dirty = '', nil, 0, false
  doc.pending = true
  doc.note = 'a clean page: Save asks where it goes'
  console.print('editor: a clean page, no file and nothing to recover')
  return true
end

-- ---- the page ----

-- **La forma d'aquest full**: la primera fila visible i el control amb el cercle (docs/30).
local shape = { focus = nil, scroll = 0 }

local function keep_the_place()
  if box ~= nil then
    local top = tonumber(box.top)
    -- **`-1` és «segueix el cursor»** (0.88.0): no és una fila i no és el que la persona va deixar, o sigui que no es desa.
    if top ~= nil and top >= 0 then shape.scroll = math.floor(top) end
  end
  save_state(shape)
end

box = ui.textbox_multiline(view.width, view.height - kBarRow - kStatusH - kNoteH)
box.wrap = doc.wrap
-- **Three steps of the system's body**: the glass holds a document and not a page of a book, so the text is smaller
-- than the title of a page on purpose —twenty-seven pixels a row is twenty-nine rows of a code file where the size of
-- the glass would show twenty-two— (docs/30, docs/92).
box.scale = 3
-- **The document fills the page and has nothing to be framed by** (0.116.0): the frame of a box is for a field that is a
-- piece of a page, and this one is the page (docs/30, docs/92).
box.framed = false
box:place(0, kBarRow)
-- **The finger that walks the box moves the window and the bar on the right**: the app registers the gesture with
-- `on_swipe` and the system does the arithmetic —it writes the `top` of the box and presents the page—, and all that is
-- left here is saying where the person is inside the file, which is what the line under the page can do
-- (0.88.0, docs/30, docs/90). Without this function a box has no gesture: the finger puts the caret there and nothing
-- more, and a swipe moves nothing.
box.on_focus = function(self, on)
  if not on then return end
  shape.focus = 'box'
  save_state(shape)
end
box.on_swipe = function(self, rows)
  if rows == nil or rows == 0 then return end
  -- **The row the window is on, with the two numbers the bar shows**: the system has already written `top`, so the
  -- person can read where they are inside the file without counting the pixels of the thumb (docs/90).
  local total = self:lines()
  if total ~= nil and total > 0 and self.top ~= nil and self.top >= 0 then
    doc.note = 'row ' .. (self.top + 1) .. ' of ' .. total
    console.print('editor: ' .. doc.note)
  end
  say()
  -- **La fila on és la persona és forma i es desa** (0.189.52, docs/30): a swipe is a kilobyte copied to the PSRAM.
  keep_the_place()
end
-- **The keys of the board move the caret once the box has been entered** (0.116.0): the centre enters the field and then
-- the two keys walk it, a row at a time; the app hears where the caret is so the line under the page says the row. It
-- does not present: the system paints the caret and this page in the same wash (docs/30, docs/90).
box.on_move = function(self, cursor)
  doc.cursor = cursor
  say()
end
box.on_change = function(self, text)
  doc.text = text
  doc.cursor = self.cursor
  doc.dirty = true
  doc.note = ''
  -- **Writing takes the window back to the caret**: the box follows the caret while nobody has moved it, and whoever has
  -- moved the bar and then writes wants to see what they write (0.88.0, docs/30).
  self.top = -1
  say()
  -- **The letters of the page go to the glass with a wash that cleans and does not blink**: a `du` keeps five sixteenths of
  -- the ink it finds and the text of the key before stays under the new one (docs/50, docs/92). The clean one comes every
  -- `kWashEvery` keys and not on each of them, which is the difference between a letter that costs four hundred and fifty
  -- milliseconds and one that costs a hundred and sixty (0.179.35).
  doc.keys = (doc.keys or 0) + 1
  if doc.keys % kWashEvery ~= 0 then
    ui.present('du')
    return
  end
  ui.present('gld16')
end

-- **The caption under the page, at two steps** (0.108.0): the note in the dim tone of a secondary word and the state in
-- the ink, both of them centred in their line (docs/30, docs/92).
note = ui.label(view.width - 12, kNoteH)
note.text = ''
note.scale = kSmall
note.color = 8
note.valign = 'middle'
note:place(6, view.height - kStatusH - kNoteH)

status = ui.label(view.width - 12, kStatusH)
status.text = status_text()
status.scale = kSmall
status.valign = 'middle'
status:place(6, view.height - kStatusH)

bar = ui.menu_bar(view.width, kBarRow)
bar.bar_height = kBarHeight
bar:place(0, 0)
bar.items = menus

kb = ui.keyboard()

-- **The band comes or goes and the page is another one**: the system says so and the page takes the room it has, which
-- is the whole of what an app has to say about the keyboard (0.84.0, docs/30, docs/90).
function on_resize(width, height)
  if quits then return end
  layout()
  -- **A page that moved is a page painted again**: a control that changes its place leaves the ink of where it was,
  -- and its damage is the box of where it is now, so a present alone keeps the old words on the glass (docs/30, docs/90).
  repaint_page()
end

-- **The page the editor has when no card is up**: the keyboard types into the box of lines, unless the document is
-- read-only —and then there is no keyboard, because a read-only page has nothing to type into— (docs/30, docs/90).
function resume()
  -- **The box is a page to read or a page to write** (0.116.0): `readonly` is the field the system asks before it puts a
  -- band up, and it keeps the caret —a page nobody types into is still a place a person is at—. Before it, the app had to
  -- say `keyboard = false` and it lost the block with it.
  box.readonly = doc.readonly
  if doc.readonly then
    kb:hide()
  else
    kb.target = box
    kb:show('alpha')
  end
  layout()
  repaint_page()
end

-- **A choice of the bar**: the system has already folded the menu, so this reads the action and then runs it
-- (docs/30, docs/90). The numbers are the entries of the menu, dashes included.
local function on_choice(title, entry)
  if title == 1 then
    if entry == 1 then
      -- **Una pàgina nova**: the text goes, the name goes with it, i la pàgina es torna a escriure amb el teclat demunt. Una
      -- pàgina que es obre per escriure no és de només lectura, o sigui que el commutador de `View` també es torna a apagar i el
      -- seu tic es diu (docs/30, docs/45).
      doc.path, doc.text, doc.cursor = nil, '', 0
      doc.dirty, doc.pending, doc.keys = false, true, 0
      doc.readonly = false
      menus[2].items[1].checked = false
      bar.items = menus
      doc.note = 'a new page: Save asks where it goes'
      console.print('editor: a new page')
      -- **La pàgina vella no es queda al buffer**: el que es recupera la propera volta és esta, i el document de abans ja
      -- no és el que la persona té davant (1.1.66, docs/30).
      write_buffer()
      resume()
      return
    elseif entry == 3 then
      -- **`Save` amb un camí guarda i punt** (1.1.67, l'amo: *«Save no mostra res, guarda i punt»*): the page is written where it
      -- came from and the line under it says so; només la pàgina que no té nom pregunta on va, perquè no hi ha cap lloc on
      -- escriure-la (docs/30, docs/93).
      if doc.path == nil then
        ask_path()
      else
        save(doc.path)
        redraw()
      end
    elseif entry == 4 then
      ask_path()
    elseif entry == 6 then
      quits = true
    end
  elseif title == 2 then
    if entry == 1 then
      doc.readonly = not doc.readonly
      menus[2].items[1].checked = doc.readonly
      bar.items = menus
      console.print('editor: read only ' .. tostring(doc.readonly))
      resume()
    elseif entry == 2 then
      doc.wrap = not doc.wrap
      menus[2].items[2].checked = doc.wrap
      bar.items = menus
      box.wrap = doc.wrap
      console.print('editor: wrap ' .. tostring(doc.wrap))
      -- **The page is painted again whole**: the rows of the box move when the wrapping changes, and a row that was
      -- there and is not any more leaves its ink if only the box is composed again (docs/30, docs/90).
      repaint_page()
    end
  end
end

bar.on_pick = function(self, title, entry) on_choice(title, entry) end

-- **The page as it starts**: what the buffer holds, or the path the prompt named. `app.args.path` is the only path the
-- prompt has granted and the one Save writes without asking (docs/30, docs/70).
open_what_was_left()

-- **The switches the manifest asks for when it hands this app a file** (0.120.0): `opensArgs` is `-ro`, so a page the
-- system opens for somebody is a page to read —no keyboard, and Save says so— until View turns it off. The system
-- hands the line over and reads nothing of it: which switches exist is this app's business (docs/30, docs/40).
local flags = (app.args ~= nil and app.args.flags) or ''
for word in flags:gmatch('%S+') do
  if word == '-ro' then
    doc.readonly = true
    doc.note = 'opened to read: View turns read only off'
    console.print('editor: -ro, the page is read only')
  end
end

layout()
resume()

-- **El lloc que la persona tenia al document, llegit abans del primer pintat** (0.189.52, docs/30): a row that is not a
-- row of this document is not a place —the box clamps what it is given— and a focus that names no control is no focus.
local was = load_state()
if was ~= nil then
  local row = tonumber(was.scroll)
  if row ~= nil and row >= 1 then shape.scroll = math.floor(row) end
  if was.focus ~= nil and was.focus ~= '' then shape.focus = was.focus end
end
if box ~= nil and shape.scroll > 0 then box.top = shape.scroll end

-- **Les tres portes del comiat** (docs/30, docs/40): the row the window is on is read from the box at the end, because the
-- box is the one that knows it —a swipe writes `top` and the app is told nothing else—.
-- **El comiat desa el document i no només la fila** (1.1.66): `on_pause` és el que el nucli crida abans d'apagar la placa o
-- de deixar la pàgina per una alarma, o sigui que és l'últim moment en què el text encara és a la memòria (docs/30, docs/50).
local function keep_the_page()
  keep_the_place()
  if doc.dirty then write_buffer() end
end
function on_pause() keep_the_page() end
function on_save() keep_the_page() end
function on_close() keep_the_page() end

console.print('editor: File makes a new page, saves it, saves it as and closes it; View is read only and wrapping')

-- The loop of the page: **a menu that changed is a page painted again**. The bar has no canvas of its own —it paints
-- its card straight into the page—, so the card of the menu before is still on the glass under the one that took its
-- place; a finger that goes from File to View folds one menu and unfolds another, and the page is the only thing that
-- takes the first card away. The room the bar needs is the other thing this loop keeps: as tall as the page while
-- something hangs from it, a row while nothing does (docs/30, docs/90).
local open_was = bar.open or 0
-- **El rellotge del buffer**: una pàgina que s'escriu no pot esperar que la persona guarde, i el que costa dos segons de
-- text és un fitxer de pocs kilobytes (1.1.66, docs/30, docs/50).
local buffer_was = sys.time_ms()
while not quits do
  -- **El text que s'escriu va al buffer cada dos segons**: an alarm or a dead battery does not say goodbye, o sigui que el
  -- que la persona ha escrit té una còpia al disc i no només a la memòria (docs/30, docs/70).
  if doc.dirty then
    local now_ms = sys.time_ms()
    if now_ms - buffer_was >= kBufferMs then
      buffer_was = now_ms
      write_buffer()
    end
  else
    buffer_was = sys.time_ms()
  end
  local open = bar.open or 0
  if open ~= open_was then
    open_was = open
    local tall = open > 0
    if tall ~= bar_tall then
      bar_tall = tall
      layout()
    end
    repaint_page()
  end
  sys.delay(50):await()
end

console.print('editor: closed' .. (doc.dirty and ' with unsaved changes' or ''))
close_card()
kb:hide()
-- **A page that is over leaves paper, and paper with nothing on it**: the glass is the app's while it lives and the
-- next page is not this one's to paint, so the last thing the editor does is clean it. The controls are let go first,
-- because a bar that still owes pixels paints itself again over the wiped page —its damage is its own and the wipe of
-- the canvas does not take it away— and the shell would be looking at the menu of an app that is gone (docs/30, docs/90).
local kids = ui.root().children
for i = #kids, 1, -1 do kids[i]:release() end
ui.clear(15)
ui.present('gld16')
