-- mastermind: el codi de quatre xifres, amb el dit i prou (docs/45).
--
-- **El joc és de números i no de colors** (0.200.33): this glass has sixteen levels of grey and no colour at all, so the six pegs of
-- the board are the digits one to six —a page where two codes are the same ink is a page nobody can play— i el que es llegeix és la
-- xifra, que és el que un nonograma i un kakuro ja fan en aquest sistema (docs/30, docs/45).
--
-- **La resposta d'una fila, dita amb el seu nom** (0.200.45, l'amo: *«deixa clar el numero d'encerts i el numero d'existents, pero en
-- posició incorrecta. No posis només el numero»*): cada fila respostada porta **dues marques amb el seu compte** —un quadrat ple i
-- `2 in place`, un quadrat buit i `1 elsewhere`— i el títol, just després de comprovar, ho diu amb la frase sencera. Dos números
-- sense més no diuen quin és quin, que és el que hi havia fins avui. Deu files, i el codi és teu quan les quatre són al lloc.
--
-- **I les fitxes tenen quatre cares** (0.200.45, l'amo: *«Afegeix l'opció d'usar: numeros, runes, simbols o boletes de tons»*): the
-- six pegs are the digits, six runes of the Elder Futhark drawn stroke by stroke, six marks that are told apart by their shape, or six
-- balls of tone. **La roda dentada de dalt a la dreta** obre la pàgina de Settings, com a la resta d'apps d'aquesta casa, i la cara
-- triada viu a `fs.data('settings.txt')`: és una decisió de la persona i no la forma d'una vista, i `state` no hi té res a veure
-- (docs/30, docs/45).
--
-- **I el coixí de sota és la cara triada i no els números** (0.200.45, l'amo: *«no usis numeros als botons d'abaix, usa els simbols
-- escollits per l'usuari»*): les sis tecles són les sis fitxes del joc, pintades amb el mateix dibuix que la fitxa que hi entra, o
-- sigui que un joc de runes té sis runes a mà i un de tons sis boles. No són `ui.button` perquè un botó escriu el seu mot i no
-- dibuixa mai un fill amb buffer; el dit les llegeix per geometria, com abans (docs/30, docs/45).
--
-- **La partida és dada i la forma és `state`** (docs/30, docs/45): the secret, the rows played and the row in hand live in
-- `fs.data('game.txt')`; the slot with the ring, the page of the app and the control that has the ring go to
-- `sys.session('state', 1024)`.

local board = sys.caps()
if not board.display then
  console.print('mastermind: this board has no glass')
  return
end

if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

local kPegs = 4
local kFaces = 6
local kRows = 10
local kPaper = 15
local kInk = 0
local kOurs = 4
local kThin = 8
local kMark = 12
local kPadKeyH = 72
local kPadGap = 6
local kFootH = 52
-- **La resposta té quatre caselles i no tres** (0.200.52, l'amo: *«fes el mastermind una mica mes gros, i el tamany de lletra, que no
-- es veu quasi i hi ha molt espai»*): the three counts were drawn in a column of three cells, o sigui que el text de la resposta no hi
-- cabia a escala dos i es quedava a l'onze de sempre. Amb una casella més —pagada de l'aire de la vora, que el tauler era centrat amb
-- vuitanta-un píxels buits a cada banda— la columna és prou ampla per dir els dos comptes amb la lletra del doble (docs/30, docs/45).
local kAnswerCells = 3
-- **La roda dentada de dalt a la dreta és la de la casa** (0.200.45): 56 × 48 at the margin, the same box the weather and the
-- Jellyfin give their gear, and the mark is the `settings` one of the kernel (docs/30, docs/45).
local kGearW, kGearH = 56, 48
local kStateBytes = 1024
local kLayout = 'v2'
local kFileName = 'game.txt'
local kSettingsFile = 'settings.txt'
-- **Les quatre cares i els seus noms**: the index of `style` is the one of these two tables, so the file says `face=runes` and a word
-- that is not in the list is the first one.
local kStyles = { 'numbers', 'runes', 'symbols', 'tones' }
local kStyleNames = { 'Numbers', 'Runes', 'Symbols', 'Tones' }
local style = 1           -- the face of the pegs: an index into `kStyles`, from the settings (docs/45)

local secret = {}         -- the code: four digits from one to six
local played = {}         -- the rows already answered, each `{ pegs = {…}, exact = n, near = n }`
local pegs = {}           -- the row in hand
local slot = 1            -- which of the four slots has the ring
local said = ''           -- what the title says while the last touch still means something
local page = 'game'       -- 'game' or 'settings': the two pages of this app
local ring_ = ''          -- which control of the settings has the ring, so the page comes back as it was left

local function step(seed)
  local s = (seed * 1664525 + 1013904223) % 4294967296
  return (s < 0) and (s + 4294967296) or s
end

-- **El codi el tria el número de la partida** i no una tirada que no es pot repetir (docs/45): the same game comes back as the same
-- code, which is what a page that keeps its game needs.
local function make_a_code(number)
  local seed = (number * 2654435761 + 12345) % 4294967296
  local code = {}
  for i = 1, kPegs do
    seed = step(seed)
    code[i] = (seed % kFaces) + 1
  end
  return code
end

-- **La resposta d'una fila**: the exact ones first, and then the ones that are right but in another place, each digit counted once —
-- a four of the same digit in the guess and a two in the code cannot give more than one.
local function score(guess)
  local exact, near = 0, 0
  local left_code, left_guess = {}, {}
  for i = 1, kPegs do
    if guess[i] == secret[i] then
      exact = exact + 1
    else
      left_code[#left_code + 1] = secret[i]
      left_guess[#left_guess + 1] = guess[i]
    end
  end
  for _, want in ipairs(left_guess) do
    for k, has in ipairs(left_code) do
      if has == want then
        near = near + 1
        left_code[k] = 0
        break
      end
    end
  end
  return exact, near
end

local function solved()
  local last = played[#played]
  return last ~= nil and last.exact == kPegs
end

local function out_of_rows()
  return (#played >= kRows) and not solved()
end

-- ---------------------------------------------------------------- the game on the disk (docs/30)

local function ground()
  local folder = fs.data()
  if folder ~= nil then pcall(fs.mkdir, folder) end
  return folder
end

-- **La cara de les fitxes és una preferència i no la forma d'una vista** (docs/30, docs/45): a face that comes back is the one the
-- person chose, and a decision goes to `fs.data` and not to `state` —the core erases the `state` of every app on a real start, so a
-- preference that lived there would be lost on every boot—. A file of one line, and a word that is not in the table is the first.
local function load_prefs()
  if ground() == nil then return end
  local text = fs.read(fs.data(kSettingsFile))
  if type(text) ~= 'string' then return end
  local name = text:match('face=([a-z]+)')
  for i = 1, #kStyles do
    if kStyles[i] == name then style = i end
  end
end

local function save_prefs()
  if ground() == nil then return false end
  return fs.write(fs.data(kSettingsFile), 'face=' .. kStyles[style]) ~= nil
end

local function save()
  if ground() == nil then return false end
  local body = { 'v1', table.concat(secret, '') }
  for _, row in ipairs(played) do
    body[#body + 1] = string.format('%s %d %d', table.concat(row.pegs, ''), row.exact, row.near)
  end
  return fs.write(fs.data(kFileName), table.concat(body, '\n')) ~= nil
end

local function load()
  if ground() == nil then return false end
  local text = fs.read(fs.data(kFileName))
  if type(text) ~= 'string' or text == '' then return false end
  local lines = {}
  for line in (text .. '\n'):gmatch('([^\n]*)\n') do lines[#lines + 1] = line end
  if lines[1] ~= 'v1' then return false end
  local code = lines[2] or ''
  if #code ~= kPegs then return false end
  for i = 1, kPegs do secret[i] = tonumber(code:sub(i, i)) or 1 end
  played = {}
  for n = 3, #lines do
    local digits, exact, near = lines[n]:match('^(%d%d%d%d) (%d+) (%d+)$')
    if digits ~= nil then
      local row = { pegs = {}, exact = tonumber(exact), near = tonumber(near) }
      for i = 1, kPegs do row.pegs[i] = tonumber(digits:sub(i, i)) or 0 end
      played[#played + 1] = row
    end
  end
  return true
end

local function new_game()
  secret = make_a_code((sys.time_ms() or 1) % 9973)
  played = {}
  pegs = { 0, 0, 0, 0 }
  slot = 1
  said = ''
  save()
end

-- ---------------------------------------------------------------- the shape of the view (`state`, docs/30)

local state_block = nil

local function the_state()
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function save_state()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, string.format('%s\nslot=%d\npage=%s\nring=%s', kLayout, slot,
    (page == 'settings') and 'settings' or 'game', ring_))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local layout, which, there, ring = body:match('^(%S+)\nslot=(%d+)\npage=(%a+)\nring=(%a*)')
  if layout ~= kLayout then return nil end
  which = tonumber(which) or 1
  if which < 1 or which > kPegs then which = 1 end
  if there ~= 'settings' then there = 'game' end
  if ring ~= 'face' and ring ~= 'back' then ring = '' end
  return { slot = which, page = there, ring = ring }
end

-- ---------------------------------------------------------------- the page (docs/30, docs/90)

local W, H = 0, 0
local cell, bx, by, rowH, padY, keyW, footY = 0, 0, 0, 0, 0, 0, 0

-- **Les sis tecles, les dues portes del peu i la línia del títol són controls i no dibuixos** (0.200.36, l'amo: *«les apps noves no usen
-- UI, veig molts botons falsos fets manualment»*): `ui.button` i `ui.label`, o sigui que el sistema els dona el pes del marc, el relleu
-- del premut i la seva cara, i la banda del títol s'esborra sola quan la paraula canvia. **Es `focusable = false`** com a l'Snake i al
-- Tetris: la pàgina llegeix el dit a `tap_at` i el dial no hi ha de fer res (docs/30, docs/45, docs/90).
local title_ctl, check_ctl, new_ctl, gear_ctl = nil, nil, nil, nil
-- **La col·locació va aquí dalt i el cos aquí baix** (i per això la declaració va davant): a Lua una `local function` que ve després
-- no existeix per a qui la crida abans, i el que sortiria és `attempt to call a nil value` a la primera pàgina (docs/30).
local place_the_controls, release_the_game, build_settings, release_settings, place_settings
local paint_all, paint_settings, layout_and_paint, open_the_faces, show_page
local sett = nil            -- the controls of the page of the settings, and where they sit
local sett_at = { head = 0, face = 0, face_h = 0 }
local wanted_page = ''      -- la pàgina que ha demanat un ganxo: el bucle la fa (docs/30, docs/90)
local wanted_card = false   -- el dit ha demanat la llista de les cares: la fa el bucle
local card_ctl = nil        -- el desplegable de les cares mentre és al vidre
local chosen = 0            -- la cara triada a la targeta, que el bucle escriu
local closing = false       -- el dit ha tocat fora de la targeta

local function say(x, y, w, text, scale, level, mode)
  ui.text(x + (w - ui.text_width(text, scale)) // 2, y, text, scale, level, mode)
end

local function measure(w, h)
  -- **El marge és el més petit que aquesta casa gosa** (0.200.52): the board was spending eighteen pixels on each side of a page that
  -- had eighty-one empty on both flanks —the height was what limited the cell— i el marge no hi comprava res. Dotze és el terra de la
  -- casa perquè una lletra no toqui la vora (docs/30, docs/90).
  local m = math.max(6, w // 45)
  -- **La banda del títol és tan alta com el botó de la roda dentada** (0.200.45): the gear is 48 rows and the band of the title was
  -- the line of a doubled glyph plus the margin, o sigui que la roda hi quedava penjada a sota (docs/30, docs/45).
  local title = math.max(ui.line_height(2) + 4, kGearH + 6)
  -- **El que mana és l'alçada i no l'amplada** (0.200.52): the ten rows of the game, the pad, the foot and the five gaps between
  -- them, que és el que el `cell` ha de repartir. La fórmula comptava **onze** files —com si la fila que tens a la mà anés a sota del
  -- tauler— i en fa deu: la que s'omple és la de sota de l'última jugada, dins del mateix tauler, o sigui que la pàgina regalava una
  -- fila sencera de seixanta-quatre píxels (docs/30, docs/45).
  local rows_h = h - title - kPadKeyH - kFootH - 4 * m
  cell = math.max(10, math.min((w - 2 * m) // (kPegs + kAnswerCells), rows_h // kRows))
  bx = (w - (kPegs + kAnswerCells) * cell) // 2
  by = title + m
  rowH = cell
  padY = by + kRows * rowH + m
  keyW = math.max(16, (w - 2 * m - (kFaces - 1) * kPadGap) // kFaces)
  footY = padY + kPadKeyH + m
end

-- **El que diu el títol, al label** (0.200.36): the words are the control's and a label repaints its whole frame when they change, o
-- sigui que la paraula d'abans no queda sota la nova —que era el que passava dibuixant-la (docs/30, docs/50, docs/92).
-- **Una paraula més curta deixa la cua de la d'abans a la banda** (0.200.52): the label paints its whole frame, but the pass it goes
-- out with is `gld16` —the cheap one, which leaves a third of what was there— i el títol, quan passa de `0 in place, 3 elsewhere` a
-- `1 of 10 rows`, deixava `Mast` i `heck` als costats de la paraula nova. La funció diu si la paraula ha canviat i qui la crida ho
-- pinta amb `gl16`, que neteja els setze nivells amb un sol parpelleig de la banda (docs/30, docs/50).
local title_said = ''
local title_changed = false

local function say_the_title()
  if title_ctl == nil then return false end
  local word = string.format('%d of %d rows', #played, kRows)
  if solved() then word = 'Solved!' elseif out_of_rows() then word = 'Out of rows' end
  if said ~= '' then word = said end
  title_ctl.text = 'Mastermind - ' .. word
  title_ctl.color = (solved() or out_of_rows()) and kInk or kThin
  title_changed = (title_ctl.text ~= title_said)
  title_said = title_ctl.text
  return title_changed
end

-- ---------------------------------------------------------------- les quatre cares de les fitxes (docs/45)

-- **El que el dit acaba de posar ha d'arribar a la seva tinta** (0.200.45): a `du` els tons són el mateix negre, i a més la marca
-- d'una runa o d'un símbol —que és un traç prim i no una caixa plena— surt **grisa**, perquè `du` deixa el 37 % del que hi havia. El
-- dany d'un toc és la casella de la fitxa i la tecla premuda, o sigui que la passada que aterra al nivell (`gld16`, sense
-- parpelleig) costa el que costa una caixa i no la pàgina: la cara que es triï no canvia la qualitat (docs/50).
local function ink_mode()
  return 'gld16'
end

-- **Una línia gruixuda**: `ui.line` is one pixel and the panel eats a one-pixel line, so a stroke is two or three lines one pixel
-- apart, and a straight one is a rect that costs nothing more (docs/30, docs/50).
-- **Les primitives van a un canvas i no a la pàgina** (0.200.45): the same rune is drawn on the page, where it is a peg, and inside the
-- buffer of a mark over a key of the pad, so the first argument is the canvas that receives it —`ui` for the page and `self` inside an
-- `on_draw`— i no hi ha dues taules de dibuix (docs/30).
local function stroke(into, x0, y0, x1, y1, weight, level, mode)
  if x0 == x1 or y0 == y1 then
    local left = (x0 < x1) and x0 or x1
    local top = (y0 < y1) and y0 or y1
    local wide = (x0 == x1) and weight or (math.abs(x1 - x0) + weight)
    local high = (y0 == y1) and weight or (math.abs(y1 - y0) + weight)
    into.rect(left - weight // 2, top - weight // 2, wide, high, level, mode)
    return
  end
  for k = 0, weight - 1 do
    into.line(x0 + k, y0, x1 + k, y1, level, mode)
  end
end

-- **Les sis runes són les de l'alfabet antic, amb els traços que tenen a la pedra** (0.200.45, l'amo: *«Fes que les runes semblin
-- auténtiques»*): Fehu, Uruz, Thurisaz, Ansuz, Raidho i Kaunan, les sis primeres de l'Elder Futhark, escrites en un quadrat de mil i
-- dibuixades amb línies i no amb una lletra —una cara de vint-i-quatre glifs costa el bloc d'una app i aquí es tracta d'una fitxa de
-- quaranta píxels—. Cada runa és una llista de segments `x0,y0,x1,y1` i res més (docs/45, docs/92).
local kRunes = {
  { 300, 80, 300, 920, 300, 80, 720, 380, 300, 470, 720, 770 },                                  -- Fehu
  { 340, 300, 340, 80, 340, 80, 660, 80, 660, 80, 660, 920 },                                    -- Uruz
  { 300, 60, 300, 940, 300, 300, 720, 540, 720, 540, 300, 780 },                                 -- Thurisaz
  { 300, 60, 300, 940, 300, 120, 700, 380, 300, 400, 700, 660 },                                 -- Ansuz
  { 300, 60, 300, 940, 300, 60, 700, 180, 700, 180, 700, 420, 700, 420, 300, 540,
    440, 480, 760, 940 },                                                                        -- Raidho
  { 700, 60, 300, 500, 300, 500, 700, 940 },                                                     -- Kaunan
}

local function paint_rune(into, index, x, y, side, mode)
  local rune = kRunes[index]
  if rune == nil then return end
  local weight = math.max(2, side // 16)
  local box = side - side // 5
  local ox, oy = x + side // 10, y + side // 10
  for i = 1, #rune, 4 do
    stroke(into, ox + rune[i] * box // 1000, oy + rune[i + 1] * box // 1000, ox + rune[i + 2] * box // 1000,
      oy + rune[i + 3] * box // 1000, weight, kInk, mode)
  end
end

-- **Els sis símbols es distingeixen per la forma i no pel to** (0.200.45, l'amo: *«Que els simbols siguin clarament diferenciables»*):
-- a disc, a square, a triangle, a cross, a diamond and an X — two of them full, two of them hollow and two of them strokes—, o sigui
-- que dos no es poden confondre ni de lluny ni amb el vidre girat (docs/45).
local function paint_symbol(into, index, x, y, side, mode)
  local cx, cy = x + side // 2, y + side // 2
  local r = side // 2 - side // 6
  local weight = math.max(2, side // 18)
  if index == 1 then
    into.disc(cx, cy, r, kInk, mode)
  elseif index == 2 then
    into.frame(cx - r, cy - r, 2 * r, 2 * r, kInk, mode)
    into.frame(cx - r + 1, cy - r + 1, 2 * r - 2, 2 * r - 2, kInk, mode)
  elseif index == 3 then
    -- **Un triangle és una pila de rengles** i no una línia que puja: the tip is two pixels and the base is the whole box.
    for i = 0, 2 * r - 1 do
      local wide = 2 + ((2 * r - 2) * i) // math.max(1, 2 * r - 1)
      into.rect(cx - wide // 2, cy - r + i, wide, 1, kInk, mode)
    end
  elseif index == 4 then
    into.rect(cx - weight // 2, cy - r, weight, 2 * r, kInk, mode)
    into.rect(cx - r, cy - weight // 2, 2 * r, weight, kInk, mode)
  elseif index == 5 then
    stroke(into, cx, cy - r, cx + r, cy, weight, kInk, mode)
    stroke(into, cx + r, cy, cx, cy + r, weight, kInk, mode)
    stroke(into, cx, cy + r, cx - r, cy, weight, kInk, mode)
    stroke(into, cx - r, cy, cx, cy - r, weight, kInk, mode)
  else
    stroke(into, cx - r, cy - r, cx + r, cy + r, weight, kInk, mode)
    stroke(into, cx + r, cy - r, cx - r, cy + r, weight, kInk, mode)
  end
end

-- **Els tons són sis grisos separats de tres en tres** (0.200.45, l'amo: *«que les boletes usin tons que es diferenciïn bé»*): the
-- sixteen levels of this glass split in six even steps, i **cada boleta porta el seu anell de tinta**, o sigui que la del nivell
-- quinze —la del paper— és una boleta buida i no un forat (docs/45, docs/50).
local kTones = { 0, 3, 6, 9, 12, 15 }

local function paint_tone(into, index, x, y, side, mode)
  local cx, cy = x + side // 2, y + side // 2
  local r = side // 2 - side // 8
  into.disc(cx, cy, r, kTones[index] or 0, mode)
  into.circle(cx, cy, r, kInk, mode)
  into.circle(cx, cy, r - 1, kInk, mode)
end

-- **La marca d'un valor amb la cara triada**, que és la que porten una fitxa del tauler i la tecla del coixí que hi entra: una runa,
-- un símbol o una boleta, o la xifra si la cara és la primera (docs/45).
local function paint_mark(into, index, x, y, side, mode)
  if style == 2 then
    paint_rune(into, index, x, y, side, mode)
  elseif style == 3 then
    paint_symbol(into, index, x, y, side, mode)
  elseif style == 4 then
    paint_tone(into, index, x, y, side, mode)
  end
end

-- **Una fitxa**: the face the person chose, inside the box of the slot, or an empty frame for a slot with no digit yet.
local function paint_peg(x, y, side, digit, mode)
  if digit == nil or digit == 0 then
    ui.frame(x, y, side, side, kThin, mode)
    return
  end
  if style == 1 then
    -- **La xifra és la de sempre**: a black box and the digit in paper, which is the face the game was born with.
    ui.rect(x, y, side, side, kInk, mode)
    -- **La xifra d'una fitxa, la més gran que hi cap** (0.200.52): at fifty-four pixels a peg carried the digit at scale two and at
    -- the new size it carries it at three, que és el que fa que un tauler mig jugat es llegeixi de lluny (docs/45, docs/90).
    local scale = math.max(2, side // 18)
    local line = ui.line_height(scale)
    say(x, y + (side - line) // 2, side, tostring(digit), scale, kPaper, mode)
    return
  end
  -- **Les tres altres són una marca al paper dins del seu marc**: a rune, a symbol or a ball, each one in the box of the peg.
  ui.frame(x, y, side, side, kThin, mode)
  paint_mark(ui, digit, x, y, side, mode)
end

-- **La resposta d'una fila, amb la marca de cada compte** (0.200.45, l'amo: *«deixa clar el numero d'encerts i el numero d'existents,
-- pero en posició incorrecta. No posis només el numero»*): un quadrat ple és una xifra **al seu lloc** i un de buit una xifra que és
-- **al codi però en un altre forat**, i cada un porta el seu número i la seva paraula. Dues línies i no dos números solts, que és el
-- que hi havia fins avui (docs/45).
local function paint_answer(x, y, wide, high, row, mode)
  local exact, near = row.exact or 0, row.near or 0
  -- **L'escala més gran que hi cap**: two lines in the box of the row and the longest of the two sentences inside the column, which is
  -- what makes the words readable on a big page and does not overflow on a small one (docs/30, docs/45).
  local longest = string.format('%d elsewhere', 4)
  -- **La resposta més gran que hi cap** (0.200.52): the loop tried three and two and, when neither fitted, drew at one —which is
  -- exactly the *«no es veu quasi»* of the owner—. It now tries down to two and stops there: la lletra d'onze píxels era mitja pàgina
  -- que no es llegeix, i dues línies a escala dos capen en una fila d'aquest tauler (docs/30, docs/45).
  local scale = 2
  for s = 4, 2, -1 do
    if 2 * ui.line_height(s) <= high and ui.text_width(longest, s) + 16 <= wide then
      scale = s
      break
    end
  end
  local line = ui.line_height(scale)
  local mark = math.max(5, line // 2)
  local top = y + (high - 2 * line) // 2
  ui.rect(x, top + (line - mark) // 2, mark, mark, kInk, mode)
  ui.text(x + mark + 5, top, string.format('%d in place', exact), scale, kInk, mode)
  ui.frame(x, top + line + (line - mark) // 2, mark, mark, kInk, mode)
  ui.text(x + mark + 5, top + line, string.format('%d elsewhere', near), scale, kInk, mode)
end

local function paint_row(n, row, mode)
  local y = by + (n - 1) * rowH
  for i = 1, kPegs do
    paint_peg(bx + (i - 1) * cell, y, cell, row.pegs[i], mode)
  end
  paint_answer(bx + kPegs * cell + 2, y, kAnswerCells * cell - 2, cell, row, mode)
end

-- **El coixí, pintat aquí perquè dugui la cara i no un número** (0.200.45): cada tecla és un marc amb la fitxa del seu valor a dins,
-- al mateix dibuix que la que entra al tauler. El marc de la tecla és el de la cel·la del tauler —paper i una línia de tinta—, o
-- sigui que el que el dit prem i el que hi ha a sota són la mateixa mena de cosa (docs/30, docs/45).
local function paint_pad(mode)
  local m = math.max(6, W // 30)
  local side = math.max(16, math.min(keyW, kPadKeyH) - 14)
  for n = 1, kFaces do
    local x = m + (n - 1) * (keyW + kPadGap)
    ui.rect(x, padY, keyW, kPadKeyH, kPaper, mode)
    ui.frame(x, padY, keyW, kPadKeyH, kInk, mode)
    local left = x + (keyW - side) // 2
    local top = padY + (kPadKeyH - side) // 2
    if style == 1 then
      -- **La xifra és la marca d'aquesta cara** i es dibuixa a la tinta de la pàgina: el marc de la tecla ja és la seva caixa.
      local scale = math.max(2, math.min(5, side // 14))
      say(left, top + (side - ui.line_height(scale)) // 2, side, tostring(n), scale, kInk, mode)
    else
      paint_mark(ui, n, left, top, side, mode)
    end
  end
end

local function paint_board(mode)
  ui.rect(bx, by, (kPegs + kAnswerCells) * cell, kRows * rowH, kPaper, mode)
  for n = 1, #played do paint_row(n, played[n], mode) end
  -- **I les files que queden, dibuixades totes** (0.200.52, l'amo: *«hi ha molt espai»*): a row that has not been played was not
  -- painted **at all**, and its paper is the paper of the page — o sigui que el tauler era una sola fila de quatre caselles vores
  -- avall. Cada fila que queda és el seu marc fi: the page says how many rows are left without a word, i el forat de sota deixa de
  -- ser un forat (docs/30, docs/45).
  for n = (#played + 2), kRows do
    local y = by + (n - 1) * rowH
    for i = 1, kPegs do paint_peg(bx + (i - 1) * cell, y, cell, 0, mode) end
    -- **I els dos comptes de la fila, buits**: two hollow marks where the answers will be, que és el dibuix de debò d'un mastermind
    -- i el que fa que la columna de la dreta no sigui un buit al costat de quaranta caselles (0.200.52, docs/45).
    local line = ui.line_height(2)
    local mark = math.max(5, line // 2)
    local ax = bx + kPegs * cell + 4
    local top = y + (rowH - 2 * line) // 2
    ui.frame(ax, top + (line - mark) // 2, mark, mark, kThin, mode)
    ui.frame(ax, top + line + (line - mark) // 2, mark, mark, kThin, mode)
  end
  -- **I la fila que tens a la mà**, marcada amb un requadre perquè no es confongui amb les que ja estan respostes.
  local y = by + (#played) * rowH
  if not solved() and not out_of_rows() then
    for i = 1, kPegs do
      paint_peg(bx + (i - 1) * cell, y, cell, pegs[i], mode)
    end
    ui.frame(bx + (slot - 1) * cell - 1, y - 1, cell + 2, cell + 2, kInk, mode)
  end
end

-- ---------------------------------------------------------------- el que es veu a cada pàgina (docs/30, docs/45)

-- **La roda dentada, el botó de dalt a la dreta** (0.200.45, l'amo: *«amb la roda dentada en un botó com sempre a la part de dalt a la
-- dreta (mira altres jocs que ho fan)»*): `ui.button` with the `settings` mark of the kernel, el mateix que fan la `weather` i la
-- `life`, i el dit el llegeix el control i no aquest fitxer (docs/30, docs/45).
local function build_the_gear()
  local m = math.max(6, W // 30)
  if gear_ctl == nil then
    gear_ctl = ui.button(kGearW, kGearH)
    if gear_ctl == nil then return false end
    -- **El botó és del sistema i el dit l'ha de poder prémer**: `focusable = false` el treu del recorregut del tàctil —les tecles del
    -- coixí no hi són perquè les llegeix `tap_at` per geometria— i la roda s'ha de prémer amb el dit i amb el dial (docs/30).
    gear_ctl.focusable = true
    gear_ctl.icon = 'settings'
    -- **El ganxo només deixa dit on vol anar** (docs/30): la pàgina la canvia el bucle, amb el dit ja fora del control.
    gear_ctl.on_click = function() wanted_page = 'settings' end
  end
  gear_ctl:resize(kGearW, kGearH)
  gear_ctl:place(W - m - kGearW, m)
  return true
end

-- **Les sis tecles i les dues portes, fetes i col·locades** (0.200.36): one call on the first page and another on every resize. El
-- sistema en pinta el marc, el títol i la premsa del dit, i el dit el llegeix `tap_at` com abans (docs/30, docs/90).
function place_the_controls()
  local m = math.max(6, W // 30)
  local band = math.max(ui.line_height(2) + m, kGearH + 8)
  if title_ctl == nil then
    title_ctl = ui.label(W - kGearW - 2 * m, band)
    if title_ctl ~= nil then
      title_ctl.align = 'center'
      title_ctl.valign = 'middle'
      title_ctl.scale = 2
      title_ctl.background = kPaper
      title_ctl.color = kThin
    end
  else
    title_ctl:resize(W - kGearW - 2 * m, band)
  end
  if title_ctl ~= nil then title_ctl:place(m, 0) end
  build_the_gear()

  local half = (W - 2 * m) // 2
  if check_ctl == nil then
    check_ctl = ui.button(half - 4, kFootH)
    if check_ctl ~= nil then
      check_ctl.focusable = false
      -- **La paraula del peu, una mica més gran** (0.200.52): the two doors were at scale two on a button of fifty-two rows, o sigui
      -- que hi havia mitja pàgina de botó amb una lletra petita a dins (docs/30, docs/90).
      check_ctl.scale = 3
      check_ctl.title = 'Check'
    end
  else
    check_ctl:resize(half - 4, kFootH)
  end
  if check_ctl ~= nil then check_ctl:place(m, footY) end

  if new_ctl == nil then
    new_ctl = ui.button(half, kFootH)
    if new_ctl ~= nil then
      new_ctl.focusable = false
      new_ctl.scale = 3
      new_ctl.title = 'New code'
    end
  else
    new_ctl:resize(half, kFootH)
  end
  if new_ctl ~= nil then new_ctl:place(m + half, footY) end
end

-- **I la pàgina del joc se'n va sencera quan la de Settings ve** (docs/30): a control that stays is a button of nothing over a page of
-- another thing, i el títol d'una pàgina no és el d'una altra.
function release_the_game()
  if title_ctl ~= nil then title_ctl:release() title_ctl = nil end
  if gear_ctl ~= nil then gear_ctl:release() gear_ctl = nil end
  if check_ctl ~= nil then check_ctl:release() check_ctl = nil end
  if new_ctl ~= nil then new_ctl:release() new_ctl = nil end
end

local function paint_all(mode)
  ui.clear(kPaper, mode)
  paint_board(mode)
  paint_pad(mode)
  say_the_title()
  ui.present(mode)
end

-- ---------------------------------------------------------------- la pàgina de Settings (docs/30, docs/45)

-- **La cara triada és una preferència i el cercle és forma** (docs/30): the control with the ring comes back with the page, so the
-- state has its name and nothing else of this page.
local function remember(on, name)
  if not on or ring_ == name then return end
  ring_ = name
  save_state()
end

-- **Una escala que cap a l'amplada** (docs/30): the face of the system is a table of cells and its width is not assumed, so a
-- sentence is measured at one and the scale is what fits the box.
local function scale_to_fit(text, wide, most)
  local one = ui.text_width(text, 1)
  if one <= 0 then return 1 end
  local fit = wide // one
  if fit < 1 then fit = 1 end
  if most ~= nil and fit > most then fit = most end
  return fit
end

local function release_settings()
  wanted_card = false
  chosen = 0
  closing = false
  if card_ctl ~= nil then
    card_ctl:release()
    card_ctl = nil
  end
  if sett == nil then return end
  if sett.head ~= nil then sett.head:release() end
  if sett.face ~= nil then sett.face:release() end
  if sett.back ~= nil then sett.back:release() end
  sett = nil
end

function build_settings()
  if sett ~= nil then return true end
  local head, face, back
  head = ui.label(2, 2)
  if head == nil then return false end
  head.scale = 3
  head.align = 'left'
  head.valign = 'middle'
  head.color = kThin
  head.background = kPaper
  head.text = 'Settings'

  -- **El camp de la cara és un `ui.selector`** (docs/30): the question in the dim tone, the answer in ink and the column of the arrow,
  -- and the list is a card the app puts up because the system cannot hold a table that is not its own.
  face = ui.selector(2, 2)
  if face == nil then
    head:release()
    return false
  end
  face.label = 'Pegs'
  face.items = kStyleNames
  face.index = style
  face.on_open = function(self) wanted_card = true end
  face.on_focus = function(self, on) remember(on, 'face') end

  -- **La tornada és un botó del sistema amb la marca `back`** (docs/30, docs/45): the chevron the whole system uses for going back a
  -- view, que no necessita cap cara de l'app.
  back = ui.button(2, 2)
  if back == nil then
    face:release()
    head:release()
    return false
  end
  back.icon = 'back'
  back.on_click = function() wanted_page = 'game' end
  back.on_focus = function(self, on) remember(on, 'back') end

  sett = { head = head, face = face, back = back }
  return true
end

function place_settings()
  if sett == nil then return false end
  local m = math.max(6, W // 30)
  local head_h = ui.line_height(3) + 10
  sett_at.head = m
  sett_at.face_h = math.max(56, ui.line_height(3) + 26)
  sett_at.face = m + head_h + 18
  sett.head:resize(W - 2 * m, head_h)
  sett.head:place(m, sett_at.head)
  sett.face:resize(W - 2 * m, sett_at.face_h)
  sett.face:place(m, sett_at.face)
  sett.back:resize(120, 56)
  sett.back:place(m, H - m - 56)
  if sett.face.index ~= style then sett.face.index = style end
  return true
end

-- **La mostra de les sis fitxes i el que vol dir cada marca** (0.200.45): the page shows the face it is about to use and the two
-- marks of the answer with the sentence each one says, que és la llegenda que una pàgina de Settings deu a un joc que fins avui
-- responia amb dos números i prou.
function paint_settings(mode)
  local m = math.max(6, W // 30)
  ui.clear(kPaper, mode)
  -- the six pegs of the face, in a line under the field
  local gap = 12
  local side = math.min(76, (W - 2 * m - 5 * gap) // 6)
  local left = (W - (6 * side + 5 * gap)) // 2
  local y = sett_at.face + sett_at.face_h + 30
  -- **Les sis fitxes i prou** (0.200.45): the pad of the game shows these same six marks, o sigui que la pàgina no ha de dir cap
  -- número: el que es tria aquí és el que es veurà a les tecles (docs/30, docs/45).
  for i = 1, kFaces do
    paint_peg(left + (i - 1) * (side + gap), y, side, i, mode)
  end
  -- **I les dues marques, amb la frase sencera** (0.200.45): the legend is what makes `2 in place / 1 elsewhere` a sentence and not
  -- two numbers, i és la que respon a la confusió que l'amo hi va trobar (docs/45).
  local place_says = 'in place: the right digit, and where it belongs'
  local else_says = 'elsewhere: in the code, but in another slot'
  local wide = W - 2 * m - 24
  local scale = math.min(scale_to_fit(place_says, wide, 3), scale_to_fit(else_says, wide, 3))
  local line = ui.line_height(scale)
  local mark = math.max(6, line // 2)
  local top = y + side + 46
  ui.rect(m, top + (line - mark) // 2, mark, mark, kInk, mode)
  ui.text(m + mark + 10, top, place_says, scale, kThin, mode)
  ui.frame(m, top + line + 12 + (line - mark) // 2, mark, mark, kInk, mode)
  ui.text(m + mark + 10, top + line + 12, else_says, scale, kThin, mode)
  ui.present(mode)
end

-- **La llista de les cares, que obre el bucle** (docs/30): the card is opened a turn after the field asked for it —the system writes
-- `choosing` after the hook and a card placed there stays under the row— and the pick leaves a word that the loop writes.
function open_the_faces()
  if sett == nil or card_ctl ~= nil then return end
  local m = math.max(6, W // 30)
  -- **The card is as tall as its four values** (0.200.45): the picker grows its rows to the room it is given and the two rows of
  -- four faces left two thirds of a tall card empty, o sigui que es demana l'alçada que el joc necessita i no mitja pàgina.
  local card = ui.picker(W - 2 * m, math.min(H // 2, 200))
  if card == nil then
    sett.face.choosing = false
    return
  end
  card.title = 'Pegs'
  card.items = kStyleNames
  card.index = style
  card.scale = 3
  card.on_pick = function(self, index) chosen = index end
  card.on_cancel = function() closing = true end
  card:place(m, sett_at.face)
  card_ctl = card
  sett.face.choosing = true
  ui.focus(card)
  ui.present()
end

-- **El cercle torna al control on era** (docs/30, docs/45): the settings page is built again at the start of the app and on every
-- resize —the strip of the glass changes the view and the controls measure again—, so the name of the control with the ring is
-- read here, in the one place both doors go through.
local function the_ring_back()
  if sett == nil then return end
  if ring_ == 'face' then ui.focus(sett.face) elseif ring_ == 'back' then ui.focus(sett.back) end
end

-- **El canvi de pàgina, que fa el bucle** (docs/30, docs/90): the page of the glass is the app's, and a hook only says which one it
-- wants. Canviar de pàgina vol una passada que neteja, perquè a sota hi ha una altra cosa i el dany d'un control no la coneix.
function show_page(which, mode)
  if which == page then return end
  if which == 'settings' then
    release_the_game()
    page = 'settings'
    if not build_settings() then
      page = 'game'
      layout_and_paint(mode)
      return
    end
    place_settings()
    paint_settings(mode)
    the_ring_back()
  else
    release_settings()
    page = 'game'
    layout_and_paint(mode)
  end
  save_state()
end

-- **La pàgina del vidre, col·locada i pintada** (docs/30): one door for the start, a resize and a change of page.
function layout_and_paint(mode)
  measure(W, H)
  if page == 'settings' then
    if not build_settings() then
      page = 'game'
      layout_and_paint(mode)
      return
    end
    place_settings()
    paint_settings(mode)
    the_ring_back()
  else
    place_the_controls()
    paint_all(mode)
  end
end

-- ---------------------------------------------------------------- the finger (docs/30)

local function tap_at(x, y)
  -- **A Settings el dit és dels controls** (docs/30, docs/90): the field and the back button are controls of the system and they take
  -- their own presses, o sigui que el joc no hi ha de llegir res.
  if page ~= 'game' then return end
  local m = math.max(6, W // 30)
  -- **Els quatre forats de la fila de la mà**: a tap picks the slot and nothing else.
  local row_y = by + (#played) * rowH
  if not solved() and not out_of_rows() and y >= row_y and y < row_y + rowH and x >= bx and x < bx + kPegs * cell then
    slot = (x - bx) // cell + 1
    if slot > kPegs then slot = kPegs end
    said = ''
    save_state()
    say_the_title()
    paint_board(ink_mode())
    ui.present(title_changed and 'gl16' or ink_mode())
    return
  end

  if y >= padY and y < padY + kPadKeyH then
    local n = (x - m) // (keyW + kPadGap) + 1
    if n >= 1 and n <= kFaces then
      if solved() or out_of_rows() then return end
      -- **La mateixa xifra dues vegades l'esborra**, que és el que un dit vol dir quan torna a prémer el que ja hi és.
      pegs[slot] = (pegs[slot] == n) and 0 or n
      slot = (slot % kPegs) + 1
      said = ''
      console.print(string.format('[mastermind] put %d at %d', n, slot == 1 and kPegs or (slot - 1)))
      save_state()
      say_the_title()
      paint_board(ink_mode())
      ui.present(title_changed and 'gl16' or ink_mode())
    end
    return
  end

  if y >= footY and y < footY + kFootH then
    local half = (W - 2 * m) // 2
    if x < m + half then
      local full = true
      for i = 1, kPegs do
        if pegs[i] == 0 then full = false end
      end
      if not full then
        said = 'Four digits, then check'
      elseif solved() or out_of_rows() then
        said = 'This game is over'
      else
        local exact, near = score(pegs)
        played[#played + 1] = { pegs = { pegs[1], pegs[2], pegs[3], pegs[4] }, exact = exact, near = near }
        pegs = { 0, 0, 0, 0 }
        slot = 1
        -- **I el títol diu els dos comptes amb la frase sencera** (0.200.45): the row keeps them with their marks, and this is the
        -- moment a person reads them for the first time, o sigui que aquí hi van les paraules.
        said = (exact == kPegs) and '' or string.format('%d in place, %d elsewhere', exact, near)
        console.print(string.format('[mastermind] row %d: %d exact, %d near', #played, exact, near))
        save()
        save_state()
        paint_all('gc16')
        return
      end
    else
      new_game()
      paint_all('gc16')
      return
    end
    say_the_title()
    ui.present(title_changed and 'gl16' or 'du')
  end
end

-- ---------------------------------------------------------------- and here it is

pegs = { 0, 0, 0, 0 }
load_prefs()
if not load() then
  secret = make_a_code(1)
  save()
end
local form = load_state()
if form ~= nil then
  slot = form.slot
  page = form.page
  ring_ = form.ring
end

function on_pause() save(); save_state() end
function on_save() save(); save_state() end
function on_close() save(); save_state() end

function on_resize(width, height)
  W, H = width, height
  if card_ctl ~= nil then
    card_ctl:release()
    card_ctl = nil
    wanted_card = false
    if sett ~= nil then sett.face.choosing = false end
  end
  layout_and_paint('gc16')
end

local view = ui.caps()
W, H = view.width, view.height
layout_and_paint('gc16')
console.print(string.format('[mastermind] cell %d at %d,%d, pad %d key %d gap %d m %d answer %d', cell, bx, by, padY, keyW,
  kPadGap, math.max(6, W // 45), kAnswerCells * cell - 2))

while true do
  local now = ui.caps()
  if (now.width ~= W) or (now.height ~= H) then
    W, H = now.width, now.height
    layout_and_paint('gc16')
  end

  -- **La pàgina que ha demanat un ganxo** (docs/30, docs/90): the finger is off the control by the time this line runs.
  if wanted_page ~= '' then
    local want = wanted_page
    wanted_page = ''
    show_page(want, 'gc16')
  end
  -- **I la targeta de les cares, un torn després** (docs/30): the system writes `choosing` after the hook, so the card is put up here.
  if wanted_card and sett ~= nil and card_ctl == nil then
    wanted_card = false
    open_the_faces()
  end
  if chosen ~= 0 then
    local pick = chosen
    chosen = 0
    style = pick
    save_prefs()
    if card_ctl ~= nil then
      card_ctl:release()
      card_ctl = nil
    end
    ring_ = 'face'
    save_state()
    layout_and_paint('gc16')
  end
  if closing then
    closing = false
    if card_ctl ~= nil then
      card_ctl:release()
      card_ctl = nil
    end
    if sett ~= nil then
      sett.face.choosing = false
      ui.focus(sett.face)
    end
    layout_and_paint('gl16')
  end

  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'tap' then
      tap_at(gesture.x or 0, gesture.y or 0)
    elseif gesture.kind == 'drag' then
      if (math.abs(gesture.dx or 0) < 10) and (math.abs(gesture.dy or 0) < 10) then
        tap_at(gesture.x or 0, gesture.y or 0)
      end
    end
    gesture = touch.gesture()
  end

  sys.delay(30):await()
end
