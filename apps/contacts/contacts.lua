-- contacts: the people of this board, one file per person, i les etiquetes són les carpetes de la llista.
--
-- **EL QUE L'AMO VA DEMANAR, AMB LES SEVES PARAULES** (10/12): *«Fer una app per guardar contactes: Nom, telefon (amb
-- selector per dir si el número es Work o Home etc... cada cop que s'omple un telefon en posa unaltre buit per si es vol
-- afegir), email, adreça, població i etiquetes, les etiquetes son una llista separada per comes, cada element crea una
-- carpeta a la llista de contactes»*; i *«Les dades s'han de guardar a data de l'app (que acaba a l'SD) en format json. Un
-- arxiu per contacte i el nom de l'arxiu ha de ser el "[nom_complet]" + "_" + "[telefon]"+".json" (substitueix caràcters
-- especials al nom del fitxer per no tenir problemes amb la codificació)»*; i *«Al arrencar l'app llegeix tots els
-- contactes i els organitza en carpetes a la vista de l'app. Usa una pantalla de càrrega.»*
--
-- **UNA FITXA PER PERSONA I EL NOM DE LA FITXA ÉS LA PERSONA**: `data/` de l'app (que el sistema posa a la targeta quan n'hi
-- ha, docs/70) i dins, un `nom_telefon.json` per contacte. El nom es neteja de tot el que un sistema de fitxers no vol —les
-- lletres i els dígits es queden, la resta es torna un `_`— perquè un nom amb accents, barres o dues fletxes és un camí que
-- no existeix o és un altre camí, i el que hi ha dins del fitxer ja porta el nom de debò.
--
-- **LES ETIQUETES SÓN CARPETES I NO UNA SEGONA LLISTA**: una etiqueta és una carpeta a la vista i el contacte hi és perquè
-- porta l'etiqueta al seu fitxer, o sigui que **el disc és l'única veritat**: esborrar una etiqueta d'un contacte el treu de
-- la carpeta perquè el fitxer ja no la diu, i una carpeta que es buida deixa d'existir tota sola. **Un contacte amb dues
-- etiquetes és a dues carpetes** i és un sol fitxer llegit una vegada; i **un contacte sense cap etiqueta és a l'arrel**,
-- que és el que l'amo va demanar (*«Si no hi ha etiquetes, es mostra a l'arrel le de la llista»*).
--
-- **LA PANTALLA DE CÀRREGA ÉS UNA PÀGINA I NO UN SEGON CAMÍ**: llegeix un parell de fitxers per torn i ho diu amb la barra i
-- amb el nombre, i la llista es fa quan l'últim ha entrat. Un disc amb quaranta contactes i una targeta lenta són quaranta
-- lectures, i una app que les fes totes dins del primer torn seria una app que no ha pintat res fins al final (docs/30,
-- docs/45).
--
-- **EL FORMULARI ÉS UNA PÀGINA I EL SEU TORN ÉS EL DEL SISTEMA**: set files —el nom, els telèfons, el correu, el carrer, el
-- poble i les etiquetes— amb l'etiqueta a l'esquerra i el camp a la dreta, o sigui que amb la banda del teclat a sobre
-- encara hi caben. **El telèfon que s'omple en demana un altre de buit** (l'amo), i els buits no es desen.
--
-- **I EL QUE ES DESA ÉS JSON**, amb les claus en un ordre fix i una línia per cosa: aquesta app el torna a llegir amb el
-- mateix lector que el Moonlight i el Jellyfin (`json.lua`, i la còpia es diu), perquè el `json` del sistema llegeix dos
-- camps d'un text i no és un lector (docs/30).

local json = require('json')

-- ---------------------------------------------------------------- the numbers of the page

local kMargin = 12

-- **El cos d'una lletra es demana en píxels i no en passos** (docs/30, docs/45): the face of the disk is not the five by seven
-- of the flash, i un pas d'aquesta cara no és el mateix que un de l'altra.
local function scale_for(px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end
  local scale = math.floor(px / step + 0.5)
  if scale < 1 then scale = 1 end
  if scale > 16 then scale = 16 end
  return scale
end

local kSmall = scale_for(24)
local kBody = scale_for(34)

local function line(scale)
  return scale * ui.line_height(1)
end

-- **Una fila és el nom i, a sota, el telèfon o el poble**: the two lines are their own steps and the row is the two of
-- them plus the air of the top and the bottom — two labels that touch leave a mark at the end of the row (vist a
-- l'emulador, 10/12: una etiqueta que se superposa a la de sota deixa mitja ratlla de tinta a la vora dreta).
local kRowH = line(kBody) + line(kSmall) + 8
local kFieldH = line(kSmall) + 26   -- a row of the form: the label at the left and the box at the right
local kButtonH = line(kBody) + 20
local kNameW = 108                  -- the column of the labels of the form
local kNoteW = 96                   -- the column of the number of a folder, at the right of its row
local kPageMode = 'gc16'            -- a page that arrives: sixteen tones and one pass that cleans
local kCheapMode = 'du'             -- two tones: what moves inside a page
local kLayout = 'contacts v1'
local kStateBytes = 1024
local kReadPerTurn = 2              -- how many files the loading page reads in one turn
local kPhoneRows = 4                -- the rows of phones a form draws at most, one of them always empty

-- **Els noms dels telèfons són el que l'amo va dir** (`Work`, `Home`...) i la llista és una sola: el camp del formulari i
-- el desplegable que el tria llegeixen d'aquí, o sigui que no poden dir coses diferents (docs/30).
local kPhoneTypes = { 'Work', 'Home', 'Mobile', 'Other' }

-- ---------------------------------------------------------------- what the page has

-- **Les portes que es criden abans de ser escrites** (una funció local que no és a l'abast es compila com un global i el que
-- troba és `nil`): the list opens the form, the form goes back to the list and the loading page builds the list, i les tres
-- es diuen en un ordre que Lua no té.
local build_list, go_to, open_form, ask_the_kind, save_form, ask_delete, load_all, index_of_type, read_a_few

local mode = 'loading'          -- 'loading' | 'list' | 'form'
local folder = ''               -- the tag that is open; '' is the root of the list
local contacts = {}             -- every contact of the disk: { file, name, phones, email, address, town, tags }
local progress = nil            -- the loading page: { names, at, total, label, bar }
local form = nil                -- the form: { file, panel, phones, boxes, tags, save, wipe }
local picker = nil              -- the card of a phone's kind, while it is on the glass
local saving_next = false       -- the verb of a case asked for `Save` and the turn has not come yet
local asking = nil              -- what a card asked for, done in the next turn (docs/30)
local taking = nil              -- what an answer of a card asked for, done in the next turn
local status = ''               -- the line at the foot: what just happened
local view = ui.caps()
local screen = nil              -- the panel of the page that is up
local the_list = nil            -- the list of the page, when the page has one
local status_label = nil
local ring = nil                -- the control that has the ring, before the page was built again
local shape = { folder = '', page = 1, focus = nil }

-- ================================================================ the shape of the view (`state`, docs/30)

-- **LA CARPETA OBERTA, LA PÀGINA I LA FILA DEL CERCLE TORNEN COM LES VA DEIXAR LA PERSONA** (docs/30 § la sessió `state` i
-- docs/45 §5 bis): `folder` és l'etiqueta oberta (`''` és l'arrel), `page` la de la llista i `focus` el **nom** de la fila amb
-- el cercle i no el seu número, perquè un contacte que s'afegeix mou totes les files de sota. **Els contactes no hi són**:
-- són al disc i el disc és l'única veritat.
local state_block = nil

-- **`run contacts keys` diu on és cada cosa** (docs/30, docs/45, docs/85): a case of the suite presses a box and a row with a
-- finger, and a case that guessed a corner would be measuring the page of the day it was written.
local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
local want_keys = (asked:find('keys') ~= nil)
-- **`run contacts "keys form=Pere save"` obre la fitxa d'algú i la desa** (docs/45, i és el verb que deixa veure a una prova
-- el camí de `Save`): the same body the button runs, i el que el cas llegeix és el fitxer que queda al disc.
local want_form = asked:match('form=([^ ]+)')
local want_save = (asked:find('save') ~= nil)

-- **`caps()` d'un control és el seu lloc dins del seu pare i no dins del vidre** (trobat el 10/12 amb aquest cas): the boxes
-- of the form live in a row that the panel arranges, so the place of the row is added here —una fila pengiada d'una altra és
-- un número que no vol dir res sol— (docs/30, docs/45).
local function say_a_box(what, control, parent)
  if not want_keys or control == nil then return end
  local box = control:caps()
  if box == nil then return end
  local x = box.x or 0
  local y = box.y or 0
  if parent ~= nil then
    local around = parent:caps()
    if around ~= nil then
      x = x + (around.x or 0)
      y = y + (around.y or 0)
    end
  end
  console.print(string.format('[CONTACTS] keys %s %d,%d %dx%d', what, x, y, box.width, box.height))
end

-- **La geometria es diu al torn següent**, quan el panell ja ha col·locat els seus fills: a control that has not been
-- arranged yet answers `0,0`, and a case that pressed there would be pressing the corner of the glass (docs/30, docs/45).
local want_said = nil

local function say_what_was_asked()
  if want_said == nil then return end
  local list = want_said
  want_said = nil
  for i = 1, #list do say_a_box(list[i][1], list[i][2], list[i][3]) end
end

local function the_state()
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

-- **A Lua pattern does not escape with a backslash** —`%` is its escape— o sigui que un `\\` al literal és una barra al text.
local function unescape(text)
  return (text:gsub('\\(.)', function(c) return (c == 'n') and '\n' or c end))
end

local function save_state()
  local block = the_state()
  if block == nil then return false end
  if the_list ~= nil then shape.page = the_list.page end
  local lines = { kLayout, 'folder=' .. escape(folder), 'page=' .. tostring(shape.page) }
  if shape.focus ~= nil then lines[#lines + 1] = 'focus=' .. escape(shape.focus) end
  block:clear()
  block:write(0, table.concat(lines, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end
  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end
  local now, first = {}, true
  for one in body:gmatch('[^\n]+') do
    if first then
      first = false
      if one ~= kLayout then return nil end
    else
      local key, value = one:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end
  return now
end

-- ================================================================ the disk: one json per person

local function the_dir()
  return fs.data()
end

-- **La carpeta de l'app es fa si no hi és**, i una que ja hi és no és cap error: `fs.data()` és una adreça i no una promesa.
local function ensure_dir()
  local dir = fs.data()
  fs.mkdir(dir)
  return dir
end

local function quote(text)
  local out = tostring(text or '')
  out = out:gsub('\\', '\\\\'):gsub('"', '\\"'):gsub('\n', '\\n'):gsub('\r', '\\r'):gsub('\t', '\\t')
  return '"' .. out .. '"'
end

-- **El fitxer diu el mateix que la pàgina, amb les claus en un ordre fix i una línia per cosa**: an order that does not
-- depend on `pairs` is a file that a person can read and a diff that means something (docs/45).
local function contact_json(c)
  local phones = {}
  for i = 1, #c.phones do
    phones[i] = '{"type": ' .. quote(c.phones[i].type) .. ', "number": ' .. quote(c.phones[i].number) .. '}'
  end
  local tags = {}
  for i = 1, #c.tags do tags[i] = quote(c.tags[i]) end
  return '{\n' ..
      '  "name": ' .. quote(c.name) .. ',\n' ..
      '  "email": ' .. quote(c.email) .. ',\n' ..
      '  "address": ' .. quote(c.address) .. ',\n' ..
      '  "town": ' .. quote(c.town) .. ',\n' ..
      '  "tags": [' .. table.concat(tags, ', ') .. '],\n' ..
      '  "phones": [' .. table.concat(phones, ', ') .. ']\n' ..
      '}\n'
end

-- **Un nom que un sistema de fitxers no discuteix** (l'amo: *«substitueix caràcters especials al nom del fitxer»*): les
-- lletres i els dígits es queden, tot el que no ho és —accents, barres, cometes, espais— es torna un `_`, i dos `_` seguits
-- són un. El que hi ha dins del fitxer ja porta el nom de debò, o sigui que el nom del fitxer només ha de servir per no
-- xocar (docs/70).
local function safe_name(text)
  local out = tostring(text or ''):gsub('[^%w%-%.]', '_')
  out = out:gsub('_+', '_'):gsub('^_', ''):gsub('_$', '')
  if out == '' then out = 'contact' end
  if #out > 48 then out = out:sub(1, 48) end
  return out
end

local function file_for(c)
  local name = safe_name(c.name)
  local phone = ''
  if c.phones[1] ~= nil then phone = safe_name(c.phones[1].number) end
  if phone == '' then return name .. '.json' end
  return name .. '_' .. phone .. '.json'
end

local function split_tags(text)
  local out, seen = {}, {}
  for one in tostring(text or ''):gmatch('[^,]+') do
    local word = one:gsub('^%s+', ''):gsub('%s+$', '')
    if word ~= '' then
      local key = word:lower()
      if not seen[key] then
        seen[key] = true
        out[#out + 1] = word
      end
    end
  end
  return out
end

local function from_json(text, file)
  local one = json.decode(text)
  if type(one) ~= 'table' then return nil end
  local c = {
    file = file,
    name = tostring(one.name or ''),
    email = tostring(one.email or ''),
    address = tostring(one.address or ''),
    town = tostring(one.town or ''),
    phones = {},
    tags = {},
  }
  if c.name == '' then return nil end
  if type(one.phones) == 'table' then
    for i = 1, #one.phones do
      local phone = one.phones[i]
      if type(phone) == 'table' and tostring(phone.number or '') ~= '' then
        c.phones[#c.phones + 1] = { type = tostring(phone.type or kPhoneTypes[1]), number = tostring(phone.number) }
      end
    end
  end
  if type(one.tags) == 'table' then
    for i = 1, #one.tags do
      local tag = tostring(one.tags[i] or '')
      if tag ~= '' then c.tags[#c.tags + 1] = tag end
    end
  end
  return c
end

-- **Escriure un contacte i, si el nom del fitxer ha canviat, fer fora el vell**: the file is named after the person, so a
-- person whose number is corrected is another file, i dos fitxers per la mateixa persona són dues persones (docs/70).
local function save_one(c)
  local dir = ensure_dir()
  local name = file_for(c)
  if c.file ~= nil and c.file ~= name then fs.remove(dir .. '/' .. c.file) end
  local written = fs.write(dir .. '/' .. name, contact_json(c))
  -- **`fs.write` torna els bytes i no un `true`** (el forat del client de la càmera, 1.2.0): un fitxer que s'ha escrit és
  -- un número, i el que no ho és és el motiu del disc.
  if type(written) ~= 'number' then return nil, written end
  c.file = name
  return name
end

local function sort_contacts()
  table.sort(contacts, function(a, b) return a.name:lower() < b.name:lower() end)
end

local function all_tags()
  local out, seen = {}, {}
  for i = 1, #contacts do
    for j = 1, #contacts[i].tags do
      local tag = contacts[i].tags[j]
      if not seen[tag:lower()] then
        seen[tag:lower()] = true
        out[#out + 1] = tag
      end
    end
  end
  table.sort(out, function(a, b) return a:lower() < b:lower() end)
  return out
end

local function count_with(tag)
  local n = 0
  for i = 1, #contacts do
    for j = 1, #contacts[i].tags do
      if contacts[i].tags[j]:lower() == tag:lower() then
        n = n + 1
        break
      end
    end
  end
  return n
end

local function has_tag(c, tag)
  for j = 1, #c.tags do
    if c.tags[j]:lower() == tag:lower() then return true end
  end
  return false
end

-- **El que diu la segona línia d'una fila**: el primer telèfon amb el seu nom (`Work 555 1234`) o el correu, i res quan no
-- n'hi ha cap dels dos —una fila d'un contacte que només té un nom és una fila correcta— (docs/30, docs/45).
local function sub_text(c)
  if c.phones[1] ~= nil then return c.phones[1].type .. ' ' .. c.phones[1].number end
  if c.email ~= '' then return c.email end
  return ''
end

-- ================================================================ the words and the controls of the page

local function make_label(parent, width, text, scale, align, valign)
  -- **L'alçada d'una etiqueta és el seu pas i res més**: the extra air of a label is the panel's gap, and a label taller
  -- than its line is a label that eats the one under it (docs/30, docs/90).
  local label = ui.label(width, line(scale))
  if label == nil then return nil end
  label.text = text or ''
  label.scale = scale
  label.align = align or 'left'
  label.valign = valign or 'middle'
  label.color = 0
  label.background = 15
  if parent ~= nil then parent:add(label) end
  return label
end

-- **Un botó de la casa**: paper, cap vora, i la paraula la pinta el botó (docs/30, docs/92).
local function a_button(parent, width, text, on_click, primary)
  -- **El nom local no és `button`**: `tools/check_permissions.py` llegeix `button.algo` com l'ús de la taula del sistema i
  -- l'app hauria de declarar un permís que no toca (docs/40).
  local key = ui.button(width, kButtonH)
  if key == nil then return nil end
  key.background = 15
  key.border = 0
  key.scale = kBody
  key.title = text or ''
  key.primary = primary or false
  key.on_click = on_click
  if parent ~= nil then parent:add(key) end
  return key
end

-- **Una tecla que és una marca del sistema i no una paraula** (1.1.46, l'amo: *«a l'app Contacts també li cal donar-li
-- estil»*): la mateixa tecla de la casa amb `ui.button.icon`, o sigui el que el sistema ja fa servir a les cantonades de
-- les seves pàgines —el xevró que torna i el més que afegeix— i no dos mots en un idioma (docs/30, docs/92).
local function a_mark(parent, width, name, on_click, primary)
  local key = ui.button(width, kButtonH)
  if key == nil then return nil end
  key.background = 15
  key.border = 0
  key.primary = primary or false
  key.icon = name
  key.on_click = on_click
  if parent ~= nil then parent:add(key) end
  return key
end

local function say(text)
  status = tostring(text or '')
  if status_label ~= nil then status_label.text = status end
end

local function give_back()
  if screen ~= nil then screen:release() end
  screen, the_list, status_label, ring = nil, nil, nil, nil
end

-- ================================================================ the list

local function open_row(row)
  if row.kind == 'tag' then
    console.print('contacts: folder ' .. row.name)
    folder = row.name
    shape.folder, shape.focus = folder, nil
    save_state()
    build_list()
    ui.present(kPageMode)
    return
  end
  open_form(row.c)
end

local function add_row(list, row)
  local width = view.width - 2 * kMargin
  local entry = ui.list_entry(width, kRowH)
  if entry == nil then return nil end
  local name_w = width - 24
  local name = make_label(entry, name_w, row.name, kBody, 'left', 'top')
  if name ~= nil then name:place(12, 4) end
  -- **Una fila sense segona línia no en dibuixa cap**: una etiqueta buida no ha de pintar res, i la línia de sota comença
  -- on acaba la del nom (docs/30).
  if row.note ~= nil and row.note ~= '' then
    local sub = make_label(entry, name_w, row.note, kSmall, 'left', 'top')
    if sub ~= nil then sub:place(12, 4 + line(kBody)) end
  end
  entry.on_click = function() open_row(row) end
  entry.on_focus = function(self, on)
    if not on then return end
    shape.focus = row.name
    save_state()
  end
  list:add(entry)
  return entry
end

local function rows_of_the_view()
  local out = {}
  if folder == '' then
    local tags = all_tags()
    for i = 1, #tags do
      local n = count_with(tags[i])
      out[#out + 1] = { kind = 'tag', name = tags[i], note = (n == 1) and '1 contact' or (n .. ' contacts') }
    end
    for i = 1, #contacts do
      if #contacts[i].tags == 0 then
        out[#out + 1] = { kind = 'contact', c = contacts[i], name = contacts[i].name, note = sub_text(contacts[i]) }
      end
    end
  else
    for i = 1, #contacts do
      if has_tag(contacts[i], folder) then
        out[#out + 1] = { kind = 'contact', c = contacts[i], name = contacts[i].name, note = sub_text(contacts[i]) }
      end
    end
  end
  return out
end

-- **La pàgina de la llista**: la capçalera (el nom de la carpeta oberta, el botó de tornar i el de fer-ne un de nou), la
-- línia del peu i la llista, que és el que s'endú el que queda de la vista (docs/30).
build_list = function()
  give_back()
  mode = 'list'
  ui.clear(15)

  local width = view.width - 2 * kMargin
  local frame = ui.panel(view.width, view.height, 'vertical')
  if frame == nil then return end
  frame.padding = kMargin
  frame.gap = 8
  screen = frame

  -- **La capçalera: la fletxa de tornar a l'esquerra, el nom de la carpeta i el més a la dreta** (1.1.46): the way out of a
  -- folder is the chevron of the system and not a word, i el que afegeix una fitxa és el més, que és la marca que l'agenda
  -- acaba d'encendre —dues pàgines del mateix sistema amb les mateixes dues claus a les cantonades— (docs/30, docs/92). La
  -- fletxa només hi és quan hi ha una carpeta de la qual sortir, que és quan hi havia el `Back`.
  local head = ui.panel(width, kButtonH, 'horizontal')
  local new_one, back_one = nil, nil
  if head ~= nil then
    head.gap = 8
    frame:add(head)
    local room = width
    if folder ~= '' then
      back_one = a_mark(head, kButtonH, 'back', function() go_to('') end)
      if back_one ~= nil then room = room - kButtonH - 8 end
    end
    -- **El títol al mig i la porta a la dreta**: el que es llegeix és el nom de la pàgina i el botó és el que s'hi fa, o
    -- sigui que el títol va després de la fletxa i el `+` a la dreta (docs/30, docs/92).
    make_label(head, room - kButtonH - 8, (folder == '') and 'Contacts' or folder, kBody, 'left', 'middle')
    -- **Una fitxa nova des d'una carpeta ja porta l'etiqueta de la carpeta**: és el camí pel qual una persona afegeix el
    -- segon contacte d'una etiqueta, i fer-lo escriure el nom de la carpeta seria fer-lo repetir el que ja ha dit (docs/30).
    new_one = a_mark(head, kButtonH, 'plus', function() open_form(nil, (folder ~= '') and folder or nil) end, true)
  end

  status_label = make_label(frame, width, status, kSmall, 'left', 'middle')
  if status_label ~= nil then status_label.color = 8 end

  local rows = rows_of_the_view()
  if #rows == 0 then
    -- **La paraula diu la marca**: el botó de fer-ne un de nou ja no diu `New`, o sigui que la línia que el nomena diu el
    -- que hi ha dibuixat (`+`) i no un mot que no és a la pàgina (docs/30, docs/92).
    local words = (folder == '') and 'No contacts yet. The + puts the first one.' or 'Nobody with this tag.'
    local empty = make_label(frame, width, words, kBody, 'left', 'top')
    ring = new_one
    if empty ~= nil then empty.weight = 1 end
  else
    the_list = ui.list(width, kRowH)
    if the_list == nil then
      console.print('contacts: there is no room for the list')
    else
      the_list.weight = 1
      the_list.row_height = kRowH
      frame:add(the_list)
      local controls = {}
      for i = 1, #rows do controls[i] = add_row(the_list, rows[i]) end
      -- **La pàgina i el cercle que el bloc recorda** (docs/30): una pàgina que ja no existeix la baixa la llista sola, i
      -- una fila que ja no hi és no és cap focus.
      if shape.page > 1 then the_list.page = shape.page end
      local wanted = nil
      for i = 1, #rows do
        if shape.focus ~= nil and rows[i].name == shape.focus then wanted = controls[i] end
      end
      ring = wanted or controls[1]
      shape.page = the_list.page
      the_list.on_page = function(self, now)
        shape.page = now
        save_state()
      end
      save_state()
    end
  end

  ui.root():add(frame)
  want_said = { { 'list', the_list }, { 'new', new_one, head }, { 'back', back_one, head } }
  if ring ~= nil then ui.focus(ring) end
end

go_to = function(where)
  folder = where
  shape.folder, shape.focus, shape.page = folder, nil, 1
  save_state()
  build_list()
  ui.present(kPageMode)
end

-- ================================================================ the form

local function add_phone_row(number)
  if form == nil or form.panel == nil then return nil end
  local width = view.width - 2 * kMargin
  local selector_w = 176
  local row = ui.panel(width, kFieldH, 'horizontal')
  if row == nil then return nil end
  row.gap = 8
  form.panel:add(row)

  local box = ui.textbox(width - kNameW - selector_w - 16, kFieldH)
  local sel = nil
  local one = { box = box, sel = sel, row = row }
  if box ~= nil then
    box.text = number or ''
    row:add(box)
    sel = ui.selector(selector_w, kFieldH)
    if sel ~= nil then
      sel.label = 'Kind'
      sel.items = kPhoneTypes
      sel.index = 1
      sel.empty = '-'
      row:add(sel)
      sel.on_open = function(self) ask_the_kind(self) end
    end
    one.sel = sel
    -- **Un telèfon que s'omple en demana un altre de buit** (l'amo): la fila nova es fa aquí i no al bucle perquè la banda
    -- del teclat té l'app en pausa, o sigui que un desig que esperés el torn no arribaria fins que la persona tanqués el
    -- teclat (docs/30, docs/90).
    box.on_change = function(self, text)
      if form == nil then return end
      if text:match('%S') == nil then return end
      if one ~= form.phones[#form.phones] then return end
      if #form.phones >= kPhoneRows then return end
      local made = add_phone_row('')
      -- **La fila nova es diu quan el panell l'ha col·locada** (docs/45): the loop of the app is in pause while the band is
      -- up, o sigui que el número de files es diu quan la persona tanca el teclat i el torn torna.
      want_said = { { 'phone' .. #form.phones, made.box, made.row } }
      ui.present(kCheapMode)
    end
  end
  form.phones[#form.phones + 1] = one
  return one
end

-- **El desplegable del nom d'un telèfon**: el camp és una porta i la targeta és del sistema (`ui.picker`), i la targeta
-- s'obre al torn següent perquè el sistema acaba d'escriure el camp després del ganxo (docs/30).
ask_the_kind = function(sel)
  asking = function()
    local width = view.width - 2 * kMargin
    local height = math.min(line(kBody) * 9, view.height - 2 * kMargin)
    local card = ui.picker(width, height)
    if card == nil then return end
    card.title = 'Kind'
    card.items = kPhoneTypes
    card.index = sel.index
    card.on_pick = function(self, index)
      taking = function()
        card:release()
        picker = nil
        sel.index = index
        sel.choosing = false
        ui.focus(sel)
        ui.present(kCheapMode)
        -- **I el toc que ha triat no ha de tancar res més**: la cua de gestos es buida o el primer gest de després tancaria
        -- una targeta que ja no hi és (docs/30).
        while touch.gesture() do end
      end
    end
    card:place(kMargin, (view.height - height) // 2)
    ui.focus(card)
    picker = card
    ui.present(kPageMode)
    while touch.gesture() do end
  end
end

local function a_field(parent, width, text, value)
  local row = ui.panel(width, kFieldH, 'horizontal')
  if row == nil then return nil end
  row.gap = 8
  parent:add(row)
  make_label(row, kNameW, text, kSmall, 'left', 'middle')
  local box = ui.textbox(width - kNameW - 8, kFieldH)
  if box == nil then return nil end
  box.text = value or ''
  row:add(box)
  return box, row
end

open_form = function(c, prefill_tag)
  console.print('contacts: form ' .. ((c ~= nil) and c.name or 'new'))
  give_back()
  mode = 'form'
  ui.clear(15)

  local width = view.width - 2 * kMargin
  -- **El que s'escriu viu al formulari i no al disc fins que es prem `Save`**: una pàgina que desés a cada lletra seria una
  -- targeta que s'escriu quaranta vegades per un nom (docs/30, docs/70).
  form = { file = (c ~= nil) and c.file or nil, phones = {} }

  local frame = ui.panel(view.width, view.height, 'vertical')
  if frame == nil then return end
  frame.padding = kMargin
  frame.gap = 8
  screen = frame
  form.panel = frame

  -- **La fitxa també torna per la cantonada de dalt** (1.1.46): the `Back` key of the foot of this page was one more word
  -- under the fields, i el camí de tornar és la fletxa del sistema a l'esquerra del títol, com a la llista i com a l'agenda
  -- (docs/30, docs/92).
  local head = ui.panel(width, kButtonH, 'horizontal')
  if head ~= nil then
    head.gap = 8
    frame:add(head)
    local room = width
    local back = a_mark(head, kButtonH, 'back', function() go_to(folder) end)
    if back ~= nil then room = room - kButtonH - 8 end
    make_label(head, room, (c == nil) and 'New contact' or c.name, kBody, 'left', 'middle')
  else
    make_label(frame, width, (c == nil) and 'New contact' or c.name, kBody, 'left', 'middle')
  end

  form.name, form.name_row = a_field(frame, width, 'Name', (c ~= nil) and c.name or '')
  local first = (c ~= nil and c.phones[1] ~= nil) and c.phones[1].number or ''
  add_phone_row(first)
  local rows_of_phones = (c ~= nil) and #c.phones or 0
  if rows_of_phones >= 1 and form.phones[1] ~= nil and form.phones[1].sel ~= nil then
    form.phones[1].sel.index = index_of_type(c.phones[1].type)
  end
  for i = 2, math.min(rows_of_phones, kPhoneRows - 1) do
    add_phone_row(c.phones[i].number)
    local one = form.phones[#form.phones]
    if one ~= nil and one.sel ~= nil then one.sel.index = index_of_type(c.phones[i].type) end
  end
  -- **Sempre hi ha una fila buida a sota de l'última que té un número**: és el que fa que una persona vegi on escriure el
  -- segon telèfon sense demanar-lo (l'amo: *«cada cop que s'omple un telefon en posa unaltre buit»*).
  if #form.phones < kPhoneRows then add_phone_row('') end

  form.email, form.email_row = a_field(frame, width, 'Email', (c ~= nil) and c.email or '')
  form.address, form.address_row = a_field(frame, width, 'Address', (c ~= nil) and c.address or '')
  form.town, form.town_row = a_field(frame, width, 'Town', (c ~= nil) and c.town or '')
  local tags = ''
  if c ~= nil then tags = table.concat(c.tags, ', ') end
  if (tags == '') and prefill_tag ~= nil then tags = prefill_tag end
  form.tags, form.tags_row = a_field(frame, width, 'Tags', tags)

  local buttons = ui.panel(width, kButtonH, 'horizontal')
  form.buttons = buttons
  if buttons ~= nil then
    buttons.gap = 8
    frame:add(buttons)
    -- **El peu es queda el que es fa amb la fitxa**: `Delete` quan hi ha una fitxa al disc i `Save`, que és la porta que la
    -- pàgina espera; la tornada ja és a dalt (docs/30, docs/92).
    local room = width
    if c ~= nil then
      local wipe = a_button(buttons, 104, 'Delete', function() ask_delete() end)
      if wipe ~= nil then room = room - 112 end
    end
    form.save = a_button(buttons, room, 'Save', function() save_form() end, true)
  end

  status_label = make_label(frame, width, status, kSmall, 'left', 'middle')
  if status_label ~= nil then status_label.color = 8 end

  ui.root():add(frame)
  local said = { { 'name', form.name, form.name_row } }
  for i = 1, #form.phones do
    local one = form.phones[i]
    said[#said + 1] = { 'phone' .. i, one.box, one.row }
    said[#said + 1] = { 'kind' .. i, one.sel, one.row }
  end
  said[#said + 1] = { 'email', form.email, form.email_row }
  said[#said + 1] = { 'address', form.address, form.address_row }
  said[#said + 1] = { 'town', form.town, form.town_row }
  said[#said + 1] = { 'tags', form.tags, form.tags_row }
  said[#said + 1] = { 'save', form.save, form.buttons }
  want_said = said
  if want_save then
    -- **Al torn següent**, quan la pàgina ja s'ha pintat i la geometria s'ha dit: el mateix ordre que un dit que prem.
    want_save = false
    saving_next = true
  end
  if form.name ~= nil then ui.focus(form.name) end
end

-- **El nom d'una mena de telèfon és a la llista i al fitxer**, i el número del camp és la posició: una mena que el fitxer
-- digués i la llista no tingués no es pot triar i el camp ha de dir la primera.
index_of_type = function(kind)
  for i = 1, #kPhoneTypes do
    if kPhoneTypes[i]:lower() == tostring(kind):lower() then return i end
  end
  return 1
end

save_form = function()
  if form == nil then return end
  local name = (form.name ~= nil) and (form.name.text or '') or ''
  name = name:gsub('^%s+', ''):gsub('%s+$', '')
  if name == '' then
    say('A contact needs a name.')
    ui.present(kCheapMode)
    return
  end
  local c = {
    file = form.file,
    name = name,
    email = (form.email ~= nil) and (form.email.text or '') or '',
    address = (form.address ~= nil) and (form.address.text or '') or '',
    town = (form.town ~= nil) and (form.town.text or '') or '',
    phones = {},
    tags = split_tags((form.tags ~= nil) and (form.tags.text or '') or ''),
  }
  for i = 1, #form.phones do
    local one = form.phones[i]
    local number = (one.box ~= nil) and (one.box.text or '') or ''
    number = number:gsub('^%s+', ''):gsub('%s+$', '')
    if number ~= '' then
      local kind = kPhoneTypes[1]
      if one.sel ~= nil and one.sel.index > 0 then kind = kPhoneTypes[one.sel.index] end
      c.phones[#c.phones + 1] = { type = kind, number = number }
    end
  end
  local file, why = save_one(c)
  if file == nil then
    console.print('contacts: the disk did not take it: ' .. tostring(why))
    say('The disk did not take it: ' .. tostring(why))
    ui.present(kCheapMode)
    return
  end
  load_all()
  console.print('contacts: saved ' .. file)
  say('Saved ' .. c.name)
  form = nil
  go_to(folder)
end

ask_delete = function()
  if form == nil or form.file == nil then return end
  local who = form.file
  local name = (form.name ~= nil) and (form.name.text or '') or who
  local card = ui.dialog(math.min(view.width - 2 * kMargin, 460), 260)
  if card == nil then return end
  card.title = 'Delete ' .. name .. '?'
  card.text = 'The file ' .. who .. ' goes, and it cannot be undone.'
  card.accept = 'Delete'
  card.cancel = 'Keep'
  card.emphasis = 1
  card:place(kMargin, (view.height - 260) // 2)
  card.on_accept = function(self)
    taking = function()
      self:release()
      local gone = fs.remove(the_dir() .. '/' .. who)
      if gone then
        console.print('contacts: deleted ' .. who)
        load_all()
        say('Deleted ' .. name)
        form = nil
        go_to(folder)
      else
        say('The disk did not let ' .. who .. ' go')
        ui.present(kCheapMode)
      end
    end
  end
  card.on_cancel = function(self)
    taking = function()
      self:release()
      ui.present(kCheapMode)
    end
  end
  ui.root():add(card)
  ui.focus(card)
  ui.present(kPageMode)
end

-- ================================================================ the loading page

local function build_loading()
  give_back()
  mode = 'loading'
  ui.clear(15)
  local width = view.width - 2 * kMargin
  local frame = ui.panel(view.width, view.height, 'vertical')
  if frame == nil then return end
  frame.padding = kMargin
  frame.gap = 12
  screen = frame
  make_label(frame, width, 'Contacts', kBody, 'left', 'middle')
  progress = { names = {}, at = 1, total = 0 }
  progress.label = make_label(frame, width, 'Reading the contacts...', kBody, 'left', 'middle')
  progress.bar = ui.progress(width, 20)
  if progress.bar ~= nil then
    progress.bar.value = -1
    frame:add(progress.bar)
  end
  ui.root():add(frame)
end

-- **Els fitxers es llegeixen de dos en dos per torn**: quaranta fitxers dins del primer torn serien una app que no ha pintat
-- res fins al final, i la pàgina de càrrega és precisament el que diu que la feina s'està fent (docs/30, docs/45).
read_a_few = function()
  if progress == nil then return end
  local last = math.min(progress.at + kReadPerTurn - 1, progress.total)
  for i = progress.at, last do
    local name = progress.names[i]
    local text = fs.read(the_dir() .. '/' .. name)
    local one = (text ~= nil) and from_json(text, name) or nil
    if one ~= nil then contacts[#contacts + 1] = one end
  end
  progress.at = last + 1
  if progress.label ~= nil then
    progress.label.text = string.format('Reading the contacts... %d/%d', math.min(progress.at - 1, progress.total),
                                        progress.total)
  end
  if progress.bar ~= nil and progress.total > 0 then
    progress.bar.value = math.floor((progress.at - 1) * 100 / progress.total)
  end
  ui.present(kCheapMode)
  if progress.at > progress.total then
    sort_contacts()
    progress = nil
    build_list()
    ui.present(kPageMode)
  end
end

-- **Tornar a llegir el disc sencer**, que és el que fa `Save` i una esborrada: la llista sempre és el que hi ha al disc.
load_all = function()
  contacts = {}
  local dir = ensure_dir()
  local names = {}
  local list = fs.list(dir)
  if list ~= nil then
    for i = 1, #list do
      local one = list[i]
      if one.type == 'file' and tostring(one.name):sub(-5) == '.json' then names[#names + 1] = one.name end
    end
  end
  for i = 1, #names do
    local text = fs.read(dir .. '/' .. names[i])
    local one = (text ~= nil) and from_json(text, names[i]) or nil
    if one ~= nil then contacts[#contacts + 1] = one end
  end
  sort_contacts()
end

-- ================================================================ the app

-- **El que el sistema diu quan la vista canvia de mida** (una rotació, o la banda del teclat que hi entra): la llista es
-- torna a fer i el formulari **no** —els camps són a les mans d'una persona i donar-los la volta a mitja paraula és perdre
-- el que ha escrit— (docs/30, docs/90).
function on_resize(width, height)
  view = { width = width, height = height }
  if mode == 'list' then
    build_list()
    ui.present(kPageMode)
  elseif mode == 'loading' then
    build_loading()
    ui.present(kPageMode)
  end
end

-- **La vista on era la persona** (docs/30): la carpeta i la pàgina, i una carpeta que ja no hi és torna a l'arrel.
do
  local was = load_state()
  if was ~= nil then
    if was.folder ~= nil then shape.folder = unescape(was.folder) end
    if was.focus ~= nil and was.focus ~= '' then shape.focus = unescape(was.focus) end
    local saved_page = tonumber(was.page)
    if saved_page ~= nil then shape.page = math.max(1, math.floor(saved_page)) end
    folder = shape.folder or ''
  end
end

build_loading()
ui.present(kPageMode)
do
  local dir = ensure_dir()
  local list = fs.list(dir)
  if list ~= nil then
    for i = 1, #list do
      local one = list[i]
      if one.type == 'file' and tostring(one.name):sub(-5) == '.json' then
        progress.names[#progress.names + 1] = one.name
      end
    end
  end
  progress.total = #progress.names
end
console.print(string.format('contacts: %d file(s) in %s', progress.total, the_dir()))

-- **El verb d'una prova obre una fitxa pel seu nom** (`form=Pere`): the list is built and the page the case wants is the one
-- a finger would open, o sigui que el que es prova és el mateix camí i no una segona manera de desar (docs/45, docs/85).
if want_form ~= nil then
  while progress ~= nil do
    read_a_few()
    sys.delay(10):await()
  end
  for i = 1, #contacts do
    if contacts[i].name:lower():sub(1, #want_form) == want_form:lower() then
      open_form(contacts[i])
      break
    end
  end
end

while true do
  -- **El que una targeta ha demanat, al torn següent** (docs/30): llegir, tancar i llavors fer.
  if taking ~= nil then
    local doing = taking
    taking = nil
    doing()
  end
  if asking ~= nil then
    local doing = asking
    asking = nil
    sys.delay(300):await()
    doing()
  end

  local now = ui.caps()
  if now.width ~= view.width or now.height ~= view.height then
    view = now
    if mode == 'list' then
      build_list()
      ui.present(kPageMode)
    elseif mode == 'loading' then
      build_loading()
      ui.present(kPageMode)
    end
  end

  say_what_was_asked()

  if saving_next and form ~= nil then
    saving_next = false
    save_form()
  end

  if progress ~= nil then
    read_a_few()
  else
    -- **Un toc fora de la targeta del desplegable és la seva sortida sense triar** (docs/30): the card is the system's and
    -- the fingers that fall outside it are read here.
    local gesture = touch.gesture()
    while gesture do
      if picker ~= nil then
        picker:release()
        picker = nil
        ui.present(kCheapMode)
      end
      gesture = touch.gesture()
    end
  end

  sys.delay(20):await()
end
