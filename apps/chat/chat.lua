-- chat: **a conversation with a language model of DeepSeek** (26/12/2026, the owner: *«Fer un app de xat per LLM's
-- DeepSeek: A la vista un log de text i una caixa de text, a la roda dentada; settings: URL, api key i prompt»*).
--
-- **The page is the conversation and the box** (docs/93): every message is a **bubble** of a canvas of its own —a frame
-- with round corners, the mark of who wrote it and the words—, one under the other and walked by the finger, and under
-- them the row of the person: a microphone, the box where they write with the band of the system, and an arrow that
-- sends.
--
-- **The row of the top is the chat**: a `+` that starts a clean one, the name of the one that is open —a key that
-- unfolds the conversations kept on the disk, each with its pencil and its bin— and the gear of the settings (26/12/2026,
-- the owner: *«un croquis "[+][________\/][s]". El botó "+" obre un xat net. (l'anterior es guarda a disc i es pot
-- seleccionar al desplegable per recuperar-lo, afegeix un botó al desplegable per esborrar i unaltre per reanomenar)»*).
--
-- **The door to the model is `http.post` with a body and its headers**: the JSON of the request (`model`, `messages`,
-- `stream = false`) and the `Authorization: Bearer …` of the key. What goes out is **the prompt and the message of the
-- moment**: the body of a POST of this system is a kilobyte and a conversation of twenty lines in it would be a request
-- refused with `E_TOOBIG` (docs/30, docs/50).
--
-- **The text of this system is one byte a character** (Latin-1 and the marks of Windows-1252 the face carries, docs/30,
-- docs/92 §34) and a model answers in UTF-8: `to_the_glass` translates what has a byte of its own and says so of the
-- rest.
--
-- **The conversations are documents** in `fs.data('chats')`, the one that is open is remembered in a session of its own
-- (`status`) because a document is not the shape of the view, and `state` keeps the shape: the page, the focus, how far
-- the conversation was walked and what is written in the box (docs/30, docs/45).

local kLayout = 'v6'
local kStateBytes = 4096
local kStatusBytes = 256
local kSettingsFile = 'settings'
local kChatsDir = 'chats'

local view = ui.caps()

-- **The three taps of the glass are the page's** (26/12/2026, the owner: *«desactiva el triple tap per tancar l'app a
-- l'app de Chat»*): the finger that walks the conversation and the tap that closes the band of the keyboard are the
-- same hand, and three taps in a row ended the app in the middle of a message. The door is the one the games and the
-- reader close (docs/30, docs/90).
if touch ~= nil and touch.triple_tap_close ~= nil then touch.triple_tap_close(false) end

-- **Every size is a millimetre first** (docs/93): the margin of two millimetres is twenty pixels, the keys are nine
-- millimetres high and the text that is read is scale 4.
local kMargin = 20
local kTop = 12
local kKeyH = 84
local kHead = 104
local kGap = 12
local kBody = 4
local kSmall = 3
-- **The room of a conversation in memory and in its file** (27/12/2026, the owner: *«Amplia el tamany del buffer a
-- 512kb»*): the messages are let go from the oldest only when the whole text passes this, which is what the session
-- that travels to the model and the log of the glass are read from (docs/30, docs/70).
local kLines = 512 * 1024
-- **The prompt is a paragraph**: four rows of scale 4, which is what a sentence of a system prompt takes and what fits
-- under the URL and the key of the page (docs/90).
local kPromptRows = 4
-- **The mark of a message is a line of text tall** (26/12/2026): the person who wrote and the model that answered are
-- two marks of the system's set, beside the words (docs/45, docs/93). **They are copies in `res/` of the app and not
-- `/res/icons/<name>.png`**: from a page, `/res` is the app's own room (docs/70), and the kernel's marks are on the disk
-- at `/littlefs/res/icons/`; a picture of the app's room is the one the cache of pictures keeps, and a canvas that is
-- painted again at every turn is a canvas that pays the copy. **The answer is a robot and not a phone** (27/12/2026, the
-- owner: *«Canvia l'icona de l'LLM (un movil negre) per un de mes simpàtic»*): the mobile is the board a person is
-- holding and the robot is the machine on the other side (docs/45, docs/92).
local kYouMark = '/res/person.png'
local kModelMark = '/res/robot.png'
-- **The mark is the size of a seal and not of a letter** (26/12/2026, the owner: *«les icones d' usuari i resposta més
-- grans, quasi no son visibles»*): five millimetres of a side, which is what a silhouette needs to be read beside a line
-- of text and still be a mark of the page (docs/93).
local kIcon = 48
local kIconGap = 10
-- **The bubble**: the words live inside a frame with round corners —ten pixels of air inside, a stroke of two and a
-- corner of sixteen, which is the round of a key of the system— and one bubble is one message (docs/93, docs/94).
local kBubblePad = 10
local kBubbleStroke = 2
local kBubbleCorner = 16
local kMsgGap = 12
-- **The finger that opened the page does not press its key** (docs/30, docs/90).
local kSettle = 1000
local built_at = 0

local kDefaultUrl = 'https://api.deepseek.com/chat/completions'
local kDefaultPrompt = 'You are a helpful assistant. Answer in one short paragraph. When tools are available you may '
    .. 'use them to read the files of the app and to read and control the phone through Android\'s accessibility service.'
local kModel = 'deepseek-chat'
-- **The agent mode** (26/12/2026, the owner: *«a settings vull un toggle que digui "Agent mode" … l' LLM rebrà la llista
-- de tools i podrà fer crides»*): the Responses API of DeepSeek, the only one that has `tool_search`, with the model
-- the tool search of docs needs; the Chat Completions has no deferred loading at all (docs/30, docs/50).
local kAgentModel = 'deepseek-flash'
-- **The rounds of one turn**: walking a phone is search, tree, act, tree and back, more than the four a folder asked.
local kAgentRounds = 12
local kAgentRead = 400
local kAgentSaid = 200

local function fresh()
  return (sys.time_ms() or 0) < built_at + kSettle
end

-- ---------------------------------------------------------------- the settings

local url_now = kDefaultUrl
local key_now = ''
local prompt_now = kDefaultPrompt
local agent_now = false
-- **The tools the person switched off** (28/12/2026, the owner: *«A l'app Chat vull una tira de toggles amb cadascuna
-- de les tools exposades al Agent»*): a set of names, kept in the settings file with the rest —what the person
-- decided is `fs.data` and not the shape of the page (docs/30, docs/45), and it is `nil` for the tool while the
-- catalog below is declared after these functions.
local tools_off = {}
local kAgentTools

local function ground()
  local where = fs.data()
  if where ~= nil then pcall(fs.mkdir, where) end
  return fs.data(kSettingsFile)
end

local function load_settings()
  local text = fs.read(ground())
  if type(text) ~= 'string' then return end
  local url = json.get_string(text, 'url')
  if type(url) == 'string' and url ~= '' then url_now = url end
  local key = json.get_string(text, 'key')
  if type(key) == 'string' then key_now = key end
  local prompt = json.get_string(text, 'prompt')
  if type(prompt) == 'string' and prompt ~= '' then prompt_now = prompt end
  -- **The toggle is a number and not a boolean**: the `json` table of this system reads words and whole numbers, which
  -- is what a manifest and an answer need (docs/30), so the flag is written `0` or `1`.
  local agent = json.get_int(text, 'agent')
  agent_now = (agent ~= nil and agent ~= 0)
  local off = json.get_string(text, 'off')
  if type(off) == 'string' then
    for name in off:gmatch('[^,]+') do tools_off[name] = true end
  end
end

-- **A text as a JSON string**: the quotes, the backslashes and what a keyboard of this system can write —a return and a
-- tab— are the only characters a message needs escaped (docs/30).
local function as_json_text(text)
  local s = tostring(text or '')
  s = s:gsub('\\', '\\\\')
  s = s:gsub('"', '\\"')
  s = s:gsub('\n', '\\n')
  s = s:gsub('\r', '\\r')
  s = s:gsub('\t', '\\t')
  return '"' .. s .. '"'
end

-- **The tools that are off, in the order of the catalog**: a comma between names, which is the whole of what a list
-- of settings needs (docs/30).
local function the_off_text()
  local names = {}
  for i = 1, #kAgentTools do
    local name = kAgentTools[i].name
    if tools_off[name] then names[#names + 1] = name end
  end
  return table.concat(names, ',')
end

local function save_settings()
  local body = string.format('{"url":%s,"key":%s,"prompt":%s,"agent":%d,"off":%s}', as_json_text(url_now),
                             as_json_text(key_now), as_json_text(prompt_now), agent_now and 1 or 0,
                             as_json_text(the_off_text()))
  local written = fs.write(ground(), body)
  if type(written) ~= 'number' or written <= 0 then
    console.print('chat: the settings could not be kept')
  end
end

-- **A toggle of the strip of the tools**: the decision goes to the settings file and the agent hears it on the next
-- search and on the next call, which is what the word `off` means in this app (docs/30, docs/45).
local function keep_tool(name, on)
  if on then tools_off[name] = nil else tools_off[name] = true end
  save_settings()
  console.print(string.format('chat: tool %s %s', name, on and 'on' or 'off'))
end

-- ---------------------------------------------------------------- the text the glass can draw

local text = require('text')
local to_the_glass = text.to_the_glass
local as_utf8 = text.as_utf8

-- ---------------------------------------------------------------- what the app holds

local controls = {}
local plus_key, pick_key, gear, back_key, head_word, log_view, box, send_key, mic_key, said_label, agent_box
local tools_list, tools_label
local tools_page = 1
local name_label, name_box, keep_key
local ask_card = nil
local ask_id = nil
local session_card = nil
local card_owes_the_ink = false
local wanted = nil

local messages = {}
local chat_id = '1'
local chat_name = 'Chat 1'
local kept = {}
local renaming_id = nil
local renaming_name = ''
local picked_id = nil
local said = ''
local page_now = 'chat'
local focus_id = nil
local asked = nil
local state_block = nil
local status_block = nil
local message_now = ''
local first_build = true
local keep_setting
local fill_the_selector, the_list_of_chats, the_name_of
-- **The agent paints its rounds as they come** (26/12/2026): the three of the page are written further down and it
-- needs them before, so they are names of this file and not globals (docs/30).
local repaint, place_chat, to_the_bottom
local log_total, log_skip, log_h, log_w = 0, -1, 0, 0
-- **The window is tied to the far end until a finger walks it away** (27/12/2026, the owner: *«Quan el log es va
-- quedant sense espai has de fer scroll del xat per deixar espai a la seguent interacció. Si una bombolla toca el fons
-- de la vista, ha de pujar tot el xat per poder-hi cabre»*): the height of the window is not always the same —the band
-- of the keyboard takes the bottom and gives it back— and a number kept from before leaves the last bubble under the
-- edge. The flag says it is the far end that is followed, so every measure puts the window there (docs/30, docs/90).
local log_follow = true
local fields = {}
-- **The wait for the model can be stopped** (29/12/2026, the owner: *«afegeix un botó d'stop per parar l' LLM»*): the
-- stop key puts the flag and every wait of the service looks at it on every turn of the page (docs/30, docs/90).
local llm_busy = false
local llm_stop = false

local function the_stop_key(on)
  llm_busy = on
  if send_key ~= nil then send_key.icon = on and 'stop' or 'send' end
end

-- **The wait of the service in pieces of fifty milliseconds**: a promise of its own would hold the page still to its
-- last byte and the person could not stop it (docs/30).
local function await_the_service(promise)
  while promise.state == 'pending' do
    if llm_stop then return nil end
    sys.delay(50):await()
  end
  return promise:await()
end

-- **The two blocks are asked for again when the allocator has given them back** (docs/30): a block that is not mine
-- raises on `clear` and on `write`, which is an app that ends while it saves.
local function the_state()
  if state_block ~= nil and not state_block:alive() then state_block = nil end
  if state_block == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state_block = block
  end
  return state_block
end

local function the_status()
  if status_block ~= nil and not status_block:alive() then status_block = nil end
  if status_block == nil then
    local block = sys.session('status', kStatusBytes)
    if block == nil then return nil end
    status_block = block
  end
  return status_block
end

local function escape_text(text)
  return (tostring(text or ''):gsub('\\', '\\\\'):gsub('\n', '\\n'))
end

local function unescape_text(text)
  local out = {}
  local i = 1
  while i <= #text do
    local c = text:sub(i, i)
    if c == '\\' and i < #text then
      local n = text:sub(i + 1, i + 1)
      out[#out + 1] = (n == 'n') and '\n' or n
      i = i + 2
    else
      out[#out + 1] = c
      i = i + 1
    end
  end
  return table.concat(out)
end

-- **The shape of the view** and nothing else: the page, the key that had the focus, how far the conversation was walked
-- and what is written in the box (docs/30, docs/45).
local function save_state()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  local head = { kLayout, 'page=' .. page_now, 'skip=' .. string.format('%d', math.floor(log_skip)),
                 'follow=' .. (log_follow and '1' or '0'), 'say=' .. escape_text(message_now),
                 'tools=' .. string.format('%d', math.floor(tools_page)) }
  if focus_id ~= nil then head[#head + 1] = 'key=' .. focus_id end
  block:write(0, table.concat(head, '\n'))
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return end
  local text = block:read(0, kStateBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  if (text:match('^([^\n]*)') or '') ~= kLayout then return end
  local page = text:match('\npage=([^\n]+)')
  if page == 'settings' or page == 'chat' then
    page_now = page
  elseif page == 'rename' then
    page_now = 'chat'  -- a page that renames needs the chat it was renaming, which is not shape
  end
  focus_id = text:match('\nkey=([^\n]+)')
  local skip = tonumber(text:match('\nskip=(%d+)') or '')
  if skip ~= nil then log_skip = skip end
  local follow = text:match('\nfollow=(%d)')
  if follow ~= nil then log_follow = (follow == '1') end
  local say = text:match('\nsay=([^\n]*)')
  if say ~= nil then message_now = unescape_text(say) end
  -- **The page of the strip of the tools**: a number of another build or one written by nobody is judged here and
  -- not handed to the list, which would show a page that does not exist (docs/30, docs/45).
  local page_of_tools = tonumber(text:match('\ntools=(%d+)') or '')
  if page_of_tools ~= nil and page_of_tools >= 1 and page_of_tools <= 16 then tools_page = page_of_tools end
end

-- **Which conversation is open is a document and not a shape** (docs/30, the `state` session): it goes in a session of
-- its own, which the kernel saves on the card before switching the board off.
local function save_status()
  local block = the_status()
  if block == nil then return end
  block:clear()
  block:write(0, 'chat=' .. tostring(chat_id) .. '\nname=' .. escape_text(chat_name))
end

local function load_status()
  local block = the_status()
  if block == nil then return false end
  local text = block:read(0, kStatusBytes) or ''
  local zero = text:find('\0', 1, true)
  if zero ~= nil then text = text:sub(1, zero - 1) end
  local id = text:match('^chat=([^\n]+)')
  if id == nil then return false end
  chat_id = id
  local name = text:match('\nname=([^\n]*)')
  chat_name = (name ~= nil) and unescape_text(name) or ('Chat ' .. id)
  return true
end

-- ---------------------------------------------------------------- the conversations on the disk

local function chats_dir()
  return fs.data(kChatsDir)
end

local function chat_path(id)
  return fs.data(kChatsDir .. '/' .. tostring(id) .. '.txt')
end

-- **A conversation is one text file**: the name on the first line and a message per line —`u` or `a`, a tab and the
-- words with their returns escaped as `\n`—, which is what a message of several lines needs to come back whole and the
-- same shape the conversation had when it lived in the state (docs/45, docs/70). **A step of a tool is an `a` of its
-- own** (27/12/2026): it is on the glass like any bubble, and it is not a thing the model said —what goes back to the
-- service is the dialogue and not the steps— (docs/30).
local function read_chat(id)
  local text = fs.read(chat_path(id))
  if type(text) ~= 'string' then return nil end
  local head, rest = text:match('^name=([^\n]*)\n(.*)$')
  if head == nil then return nil end
  local list = {}
  for line in (rest .. '\n'):gmatch('([^\n]*)\n') do
    local who, body = line:match('^([uat])\t(.*)$')
    if who ~= nil then
      list[#list + 1] = { who = (who == 'u') and 'you' or 'model', text = unescape_text(body), step = (who == 't') }
    end
  end
  return { name = unescape_text(head), messages = list }
end

local function write_chat(id, name, list)
  local out = { 'name=' .. escape_text(name), '\n' }
  local total = 0
  for i = 1, #list do
    local mark = list[i].step and 't' or ((list[i].who == 'you') and 'u' or 'a')
    local line = mark .. '\t' .. escape_text(list[i].text) .. '\n'
    out[#out + 1] = line
    total = total + #line
  end
  local written, why = fs.write(chat_path(id), table.concat(out))
  if type(written) ~= 'number' then
    console.print('chat: the conversation was not kept: ' .. tostring(why))
  end
end

-- **The conversations that are kept**: the files of the folder, the newest first, with the name that is written on the
-- first line of each (docs/70).
local function list_chats()
  local dir = chats_dir()
  pcall(fs.mkdir, dir)
  local entries = fs.list(dir)
  local out = {}
  if type(entries) ~= 'table' then return out end
  for i = 1, #entries do
    local one = entries[i]
    local id = (one.type == 'file') and tostring(one.name):match('^(%d+)%.txt$') or nil
    if id ~= nil then
      local head = fs.read(chat_path(id), 128) or ''
      local name = head:match('^name=([^\n]*)')
      out[#out + 1] = {
        id = id,
        name = (name ~= nil) and unescape_text(name) or ('Chat ' .. id),
        mtime = one.mtime or 0,
      }
    end
  end
  table.sort(out, function(a, b)
    if a.mtime ~= b.mtime then return a.mtime > b.mtime end
    return (tonumber(a.id) or 0) > (tonumber(b.id) or 0)
  end)
  return out
end

local function next_id()
  local best = 0
  for i = 1, #kept do
    local n = tonumber(kept[i].id) or 0
    if n > best then best = n end
  end
  return tostring(best + 1)
end

-- **What is on the glass is kept before it is left**: a conversation with messages is a file, and one that was never
-- written in is not a document yet (26/12/2026).
local function save_current()
  if #messages == 0 or chat_id == nil then return end
  write_chat(chat_id, chat_name, messages)
end

local function start_a_new_chat()
  save_current()
  kept = list_chats()
  local id = next_id()
  chat_id, chat_name, messages = id, 'Chat ' .. id, {}
  log_skip = 0
  log_follow = true
  save_status()
end

local function open_a_chat(id)
  if id == nil then return false end
  if id ~= chat_id then save_current() end
  local got = read_chat(id)
  if got == nil then return false end
  chat_id, chat_name, messages = id, got.name, got.messages
  log_skip = 1.0e9
  log_follow = true
  save_status()
  return true
end

local function rename_a_chat(id, name)
  -- **The name comes from the box, which is a text of the glass**: converting it again turned its accents into `?`
  -- (28/12/2026).
  local clean = tostring(name or ''):gsub('^%s+', ''):gsub('%s+$', '')
  if clean == '' then return false end
  local got = read_chat(id)
  if got == nil then return false end
  write_chat(id, clean, got.messages)
  if id == chat_id then
    chat_name = clean
    save_status()
  end
  return true
end

-- ---------------------------------------------------------------- the conversation

-- **A text that is already of the glass is not converted again** (28/12/2026): what `read_file` returns are the bytes
-- of the page, and passing them through `to_the_glass` turned every accent into a `?`.
local function append(who, words, step, glass)
  messages[#messages + 1] = { who = who, text = glass and tostring(words or '') or to_the_glass(words),
                              step = step or false }
  local total = 0
  for i = 1, #messages do total = total + #messages[i].text end
  while #messages > 1 and total > kLines do
    total = total - #messages[1].text
    table.remove(messages, 1)
  end
end

-- **The two things the answer of the service can say**: the message of the model (`choices[0].message.content`) and,
-- when it refuses, the words of its error. The `json` table of this system reads a key at any depth of a text, which
-- is what a nested answer needs (docs/30).
local function the_answer_of(body)
  local words = json.get_string(body, 'content')
  if type(words) == 'string' then return words end
  local why = json.get_string(body, 'message')
  if type(why) == 'string' then return nil, why end
  return nil
end

-- ---------------------------------------------------------------- the session that goes with the question

-- **The conversation above goes to the service with the question** (27/12/2026, the owner: *«Fes que l' LLM obtingui
-- la sessió per poder continuar fent bé la feina. i poder seguir una conversa»*): DeepSeek is stateless in both formats
-- —the guide of *Multi-round Conversation* says the client concatenates the history, and the Responses API answers
-- `previous_response_id is not supported (stateless API)`—, so what was said before travels in every request. **What
-- travels is the dialogue**: the words of the person and the answers of the model, and not the steps of the tools —a
-- tool is loaded only where its `tool_search_output` is, so an answer of before that names one would be a call the
-- service refuses—, and a conversation is sent as far as the body of a POST allows (docs/30, docs/50). **The app is of
-- the phone since 27/12/2026**, and there the body of a POST is half a megabyte —`LUNOK_POST_CAP` in the kernel, the
-- emulator and the APK—: this number is that one, and the session of the whole conversation fits in it and so does the
-- sound of a recording —sixteen thousand hertz for fifteen seconds are four hundred and eighty thousand bytes— (docs/86).
local kPostCap = 524288

local function the_history(room, upto)
  if room <= 2 then return '' end
  local pieces = {}
  local total = 0
  for i = upto - 1, 1, -1 do
    local one = messages[i]
    if one ~= nil and not one.step and one.text ~= '' then
      local role = (one.who == 'you') and 'user' or 'assistant'
      local piece = string.format('{"role":"%s","content":%s}', role, as_json_text(as_utf8(one.text)))
      if total + #piece + 1 > room then break end
      pieces[#pieces + 1] = piece
      total = total + #piece + 1
    end
  end
  if #pieces == 0 then return '' end
  local out = {}
  for i = #pieces, 1, -1 do out[#out + 1] = pieces[i] end
  return table.concat(out, ',') .. ','
end

-- **One turn of the conversation**: the prompt, the dialogue of before and the message of the moment. What it says and
-- the conversation holds is written here; the page is painted by the caller, which is what lets it say «the model is
-- thinking» before the wait (docs/30, docs/50, docs/90).
local function send_the_message(words)
  local head = '{"model":' .. as_json_text(kModel) .. ',"stream":false,"messages":[{"role":"system","content":'
      .. as_json_text(as_utf8(prompt_now)) .. '},'
  local tail = '{"role":"user","content":' .. as_json_text(as_utf8(words)) .. '}]}'
  local body = head .. the_history(kPostCap - #head - #tail, #messages) .. tail
  local ok, answer = pcall(function()
    return await_the_service(http.post(url_now, {
      body = body,
      ms = 18000,
      max_bytes = 16384,
      headers = { Authorization = 'Bearer ' .. key_now, ['Content-Type'] = 'application/json' },
    }))
  end)
  if llm_stop then
    said = 'stopped'
    console.print('chat: the model was stopped')
    return
  end
  if not ok then
    -- **A request that was stopped is still on its way with the service**: the next one waits for it (docs/30).
    if type(answer) == 'table' and answer.code == 'E_BUSY' then
      said = 'the phone is still finishing the request that was stopped: try again in a moment'
    else
      said = 'the request did not go: ' .. tostring(type(answer) == 'table' and (answer.code or answer.message) or answer)
    end
    append('model', said)
    return
  end
  if type(answer) ~= 'table' then
    said = 'the request did not go'
    append('model', said)
    return
  end
  if answer.status ~= 200 then
    local _, why = the_answer_of(answer.body)
    said = string.format('the server said %s%s', tostring(answer.status), (why ~= nil) and (': ' .. why) or '')
    append('model', said)
    return
  end
  local reply = the_answer_of(answer.body)
  if reply == nil then
    said = 'the answer was not a conversation'
    append('model', said)
    return
  end
  append('model', reply)
  said = ''
end

-- ---------------------------------------------------------------- the voice

-- **A text of the page cut short for the console**: the log is a ring and a tool or a service that answers with a whole
-- document must not empty it (docs/30).
local function a_cut(text, most)
  local s = tostring(text or '')
  if #s > most then return s:sub(1, most) .. '...' end
  return s
end

-- **The key of the microphone records and the service writes it down** (27/12/2026, the owner: *«Capturar audio amb el
-- botó del micròfon. Un cop tinguis l'audio (mono) l'envíes a deepseek, revisa: https://api-docs.deepseek.com/guides/asr/
-- mira bé la documentació per no enviar mes dades de les necessaries per obtenir la transcripció»*): the speech service
-- of DeepSeek is `POST https://api.deepseek.com/v1/tools/asr`, one `multipart/form-data` request with the audio in the
-- `file` field, and it answers `{text, duration_ms}`. **What is sent is the least it takes**: one channel at eight
-- thousand hertz —the lowest rate its list of WAVs allows and a quarter of what a phone records—, sixteen bits a sample,
-- and only as long as the person spoke (the key stops it, with the ceiling of fifteen seconds of the kernel). There is
-- no language parameter: the service detects it from the audio (docs/30, docs/50, docs/86).
local kSpeechPath = '/v1/tools/asr'
-- **The key stops the recording, or the ceiling does**: what is said afterwards is not read, which is how a page that is
-- left recording does not fill the memory of the board for ever.
local kRecordMs = 15000
local recording = false

-- **The address of the speech service**, taken from the base the person wrote in the settings: the scheme and the host
-- of `url_now`, with `/v1/tools/asr` behind. A URL that is not an address answers nil and the page says so (docs/86).
local function the_speech_url()
  local base = tostring(url_now or ''):match('^(https?://[^/]+)')
  if base == nil then return nil end
  return base .. kSpeechPath
end

-- **The name and the type of the part the sound travels in**: the phone of Android 10 and on records Ogg Opus and the
-- one before records a WAV, and the service tells them apart by their content —the name and the type say the truth of
-- what is inside— (docs/30, docs/86).
local function the_speech_kind()
  local caps = (mic ~= nil and mic.caps ~= nil) and mic.caps() or nil
  if type(caps) == 'table' and caps.format == 'ogg' then return 'ogg' end
  return 'wav'
end

-- **The bytes of the recording inside a body of `multipart/form-data`**: the boundary is a word of the app and not a
-- random one, so a case can look for it and a second request cannot cut through the first (docs/86).
local function the_speech_body(sound, boundary, kind)
  local name = (kind == 'ogg') and 'voice.ogg' or 'voice.wav'
  local content = (kind == 'ogg') and 'audio/ogg' or 'audio/wav'
  return '--' .. boundary .. '\r\n'
      .. 'Content-Disposition: form-data; name="file"; filename="' .. name .. '"\r\n'
      .. 'Content-Type: ' .. content .. '\r\n\r\n'
      .. sound .. '\r\n'
      .. '--' .. boundary .. '--\r\n'
end

-- **The words of the recording**, which go into the box of the message**: what a person says is what they would have
-- typed, so it lands where they would have typed it and the arrow sends it (docs/86).
local function transcribe(ms)
  local sound = mic.sound()
  if sound == nil then
    said = 'Nothing was recorded.'
    place_chat()
    repaint()
    return
  end
  local url = the_speech_url()
  if url == nil then
    said = 'The URL of the settings has no address to ask for the words of the recording.'
    place_chat()
    repaint()
    return
  end
  local boundary = 'lunokos-voice'
  local kind = the_speech_kind()
  said = 'the service is writing down what was said'
  llm_stop = false
  the_stop_key(true)
  place_chat()
  repaint()
  local ok, answer = pcall(function()
    return await_the_service(http.post(url, {
      body = the_speech_body(sound, boundary, kind),
      ms = 60000,
      max_bytes = 4096,
      headers = {
        Authorization = 'Bearer ' .. key_now,
        ['Content-Type'] = 'multipart/form-data; boundary=' .. boundary,
      },
    }))
  end)
  local stopped = llm_stop
  the_stop_key(false)
  llm_stop = false
  if stopped then
    said = 'stopped'
    console.print('chat: the speech service was stopped')
    place_chat()
    repaint()
    return
  end
  if not ok or type(answer) ~= 'table' then
    said = 'the recording did not go: '
        .. tostring(type(answer) == 'table' and (answer.code or answer.message) or answer)
    place_chat()
    repaint()
    return
  end
  if answer.status ~= 200 then
    local _, why = the_answer_of(answer.body)
    said = string.format('the server said %s%s', tostring(answer.status), (why ~= nil) and (': ' .. why) or '')
    place_chat()
    repaint()
    return
  end
  local text = to_the_glass(json.get_string(answer.body, 'text') or '')
  if text == '' then
    said = 'The service understood nothing.'
    place_chat()
    repaint()
    return
  end
  -- **The words land in the box** and the caret after them, which is where a person looks before sending. **The text of
  -- the service is turned to the glass once** (29/12/2026, found on the phone as *«surten ? als accents»*): turning the
  -- box and the words together —the words already glass— was a second `to_the_glass` over a byte that is not UTF-8 and
  -- every accent came out as `?` (docs/30).
  message_now = (message_now ~= '' and (message_now .. ' ') or '') .. text
  if box ~= nil then
    box.text = message_now
    box.cursor = #message_now
  end
  console.print(string.format('chat: spoken %d ms -> %s', ms, a_cut(text, 60)))
  said = ''
  to_the_bottom()
  place_chat()
  repaint()
end

-- **The key of the microphone**: the first press opens the recorder, the second closes it and sends what was said, and a
-- recording that reaches its ceiling closes itself in the loop of the page (docs/30, docs/86).
local function mic_pressed()
  if mic == nil or mic.caps == nil then
    said = 'This board has no microphone.'
    place_chat()
    repaint()
    return
  end
  if recording then
    recording = false
    local ms = mic.stop()
    if ms < 200 then
      said = 'Nothing was recorded.'
      place_chat()
      repaint()
      return
    end
    transcribe(ms)
    return
  end
  if key_now == '' then
    said = 'Write the API key of the service in the settings first.'
    place_chat()
    repaint()
    return
  end
  local ok, why = mic.start(kRecordMs)
  if ok == nil then
    said = tostring(type(why) == 'table' and (why.message or why.code) or why)
    place_chat()
    repaint()
    return
  end
  recording = true
  said = 'listening: press the microphone again to stop'
  place_chat()
  repaint()
end

-- ---------------------------------------------------------------- the agent

-- **The tools the model may load**: eight tools over the folder of the agent, which is `fs.data('agent')` inside the
-- ground of the app (26/12/2026, the owner: *«list_files, read_file write_file append_file, trunc_file remove_file.
-- dins el directori data/ de l'app. Filtra el path per evitar escapades»*). None of them takes a path of the system:
-- the name the model writes is a name inside that folder and nothing else (docs/30, docs/70).
local function the_agent_ground()
  local base = fs.data('agent')
  if base ~= nil then pcall(fs.mkdir, base) end
  return base
end

-- **A name of the model is a path of the folder of the agent or it is nothing**: no leading slash, no `..` anywhere, no
-- backslash, no empty piece, no letter a file system does not take, and the answer is always built under the ground of
-- the agent and checked against it —the VFS refuses a write outside the app's ground too, and this is the first door
-- and the one that says why (docs/30, docs/70).
local function the_agent_path(name)
  local s = tostring(name or '')
  if s == '' then return nil, 'a path is needed' end
  if #s > 96 then return nil, 'that path is too long' end
  if s:sub(1, 1) == '/' then return nil, 'a path is inside the folder of the agent, without a leading slash' end
  if s:find('..', 1, true) then return nil, 'a path may not climb with ..' end
  if s:find('[^%w%._%-/]') then return nil, 'a path is letters, digits, dot, dash and slash' end
  local pieces = {}
  for piece in (s .. '/'):gmatch('([^/]*)/') do
    if piece == '' then return nil, 'a path has no empty piece' end
    if piece == '.' then return nil, 'a path has no dot of its own' end
    pieces[#pieces + 1] = piece
  end
  if #pieces == 0 then return nil, 'a path is needed' end
  local base = the_agent_ground()
  if base == nil then return nil, 'the app has no ground on this board' end
  local place = base .. '/' .. table.concat(pieces, '/')
  if place:sub(1, #base + 1) ~= base .. '/' then return nil, 'that path leaves the folder of the agent' end
  return place
end

local function the_field(args, key)
  local value = json.get_string(args, key)
  if type(value) == 'string' then return value end
  return ''
end

local android = require('android')
-- **The flag of the stop goes to the tools too**: the wait of `android_open` is up to eight seconds and ends on the
-- next tick of the page when the person stopped the model (docs/30).
local android_tools = android.tools(to_the_glass, function() return llm_stop end)

-- **The tools**: what each one is worth to the model, the schema of its arguments, and what it does. The words of a
-- description are the ones a search of the model looks for, so they say what the tool touches: a file, a folder, the
-- text of a file or the screen of the phone (docs/30, docs/50).
kAgentTools = {
  {
    name = 'list_files',
    keywords = 'list llistar llistat llista listar listado names noms nombres veure mira mostra mostrar ensenya carpeta carpetes directori directoris folder folders fitxer fitxers arxiu arxius file files',
    description = 'List the files and folders of a folder of the app.',
    parameters = '{"type":"object","properties":{"path":{"type":"string","description":"A folder, empty for the root"}},'
        .. '"required":[]}',
    run = function(args)
      local raw = the_field(args, 'path')
      local folder
      if raw == '' then
        folder = the_agent_ground()
      else
        local why
        folder, why = the_agent_path(raw)
        if folder == nil then return 'refused: ' .. why end
      end
      if folder == nil then return 'refused: the app has no ground on this board' end
      local entries = fs.list(folder)
      if type(entries) ~= 'table' then return 'there is no such folder' end
      local names = {}
      for i = 1, #entries do
        names[#names + 1] = entries[i].name .. ((entries[i].type == 'dir') and '/' or '')
      end
      if #names == 0 then return 'the folder is empty' end
      return a_cut(table.concat(names, ', '), kAgentSaid)
    end,
  },
  {
    name = 'read_file',
    keywords = 'read llegir llegit lectura leer leer-contenido contingut content obrir open mostra mostrar veure text fitxer file arxiu',
    description = 'Read the text of a file of the app.',
    parameters = '{"type":"object","properties":{"path":{"type":"string","description":"The file to read"}},'
        .. '"required":["path"]}',
    run = function(args)
      local place, why = the_agent_path(the_field(args, 'path'))
      if place == nil then return 'refused: ' .. why end
      local text = fs.read(place, kAgentRead)
      if type(text) ~= 'string' then return 'there is no such file' end
      if text == '' then return 'the file is empty' end
      return text
    end,
  },
  {
    name = 'write_file',
    keywords = 'write escriure escrit escribir guardar desar save crear text fitxer file arxiu sobreescriure reescriure',
    description = 'Write a file of the app and leave out what it had.',
    parameters = '{"type":"object","properties":{"path":{"type":"string","description":"The file to write"},'
        .. '"text":{"type":"string","description":"What the file will say"}},"required":["path","text"]}',
    run = function(args)
      local place, why = the_agent_path(the_field(args, 'path'))
      if place == nil then return 'refused: ' .. why end
      -- **The model answers in UTF-8 and the pages of this system write Latin-1** (28/12/2026, the owner: *«l'LLM de Chat
      -- ha escrit un document usant les seves tool call. Al obrir-lo amb l'editor veig accents malament»*): an `é` that
      -- went to the disk as its two bytes was read by the editor as `Ã©`, so what a tool writes goes first through
      -- `to_the_glass`, which is the same door the words of the answer take (docs/30, docs/50).
      local text = to_the_glass(the_field(args, 'text'))
      local put = fs.write(place, text)
      if type(put) ~= 'number' then return 'the file could not be written' end
      return string.format('wrote %d bytes', put)
    end,
  },
  {
    name = 'append_file',
    keywords = 'append afegir agregar anyadir anadir add final end afegit afegeix',
    description = 'Add text at the end of a file of the app.',
    parameters = '{"type":"object","properties":{"path":{"type":"string","description":"The file to add to"},'
        .. '"text":{"type":"string","description":"What is added"}},"required":["path","text"]}',
    run = function(args)
      local place, why = the_agent_path(the_field(args, 'path'))
      if place == nil then return 'refused: ' .. why end
      local file = fs.open(place, 'a')
      if file == nil then return 'the file could not be opened' end
      local put = file:write(to_the_glass(the_field(args, 'text')))
      file:close()
      if type(put) ~= 'number' then return 'the file could not be written' end
      return string.format('appended %d bytes', put)
    end,
  },
  {
    name = 'trunc_file',
    keywords = 'trunc truncate buidar buida buit vaciar empty netejar zero esborra-contingut',
    description = 'Empty a file of the app and keep the file.',
    parameters = '{"type":"object","properties":{"path":{"type":"string","description":"The file to empty"}},'
        .. '"required":["path"]}',
    run = function(args)
      local place, why = the_agent_path(the_field(args, 'path'))
      if place == nil then return 'refused: ' .. why end
      local put = fs.write(place, '')
      if type(put) ~= 'number' then return 'the file could not be emptied' end
      return 'the file is empty'
    end,
  },
  {
    name = 'remove_file',
    keywords = 'remove delete esborrar eliminar borrar suprimeix suprimeix treure fora fitxer file arxiu',
    description = 'Remove a file of the app.',
    parameters = '{"type":"object","properties":{"path":{"type":"string","description":"The file to remove"}},'
        .. '"required":["path"]}',
    run = function(args)
      local place, why = the_agent_path(the_field(args, 'path'))
      if place == nil then return 'refused: ' .. why end
      local ok = fs.remove(place)
      if ok == nil then return 'there is no such file' end
      return 'removed'
    end,
  },
  {
    name = 'mkdir',
    keywords = 'mkdir make create crear fer nova nou nuevo carpeta carpetes directori directoris folder directory',
    description = 'Make a folder of the app, with the folders on the way.',
    parameters = '{"type":"object","properties":{"path":{"type":"string","description":"The folder to make"}},'
        .. '"required":["path"]}',
    run = function(args)
      local place, why = the_agent_path(the_field(args, 'path'))
      if place == nil then return 'refused: ' .. why end
      local ok = fs.mkdir(place)
      if ok == nil then return 'the folder could not be made' end
      return 'made the folder'
    end,
  },
  {
    -- **A folder and not a tree**: a name that is a file is not this door, and one that still holds something is not
    -- either —dropping what is inside is `fs.remove_all`, and a model that asked for a folder to go is not asking for
    -- its files to go without a word (docs/70).
    name = 'rmdir',
    keywords = 'rmdir remove esborrar eliminar borrar suprimeix treure carpeta carpetes directori directoris folder directory',
    description = 'Remove an empty folder of the app.',
    parameters = '{"type":"object","properties":{"path":{"type":"string","description":"The empty folder to remove"}},'
        .. '"required":["path"]}',
    run = function(args)
      local place, why = the_agent_path(the_field(args, 'path'))
      if place == nil then return 'refused: ' .. why end
      local info = fs.stat(place)
      if type(info) ~= 'table' or info.type ~= 'dir' then return 'there is no such folder' end
      local entries = fs.list(place)
      if type(entries) ~= 'table' then return 'there is no such folder' end
      if #entries > 0 then return 'the folder is not empty' end
      local ok = fs.remove(place)
      if ok == nil then return 'the folder could not be removed' end
      return 'removed the folder'
    end,
  },

  -- **The phone**: the accessibility service of Android as the tools of the model —the state of the service, where its
  -- switch is, the apps of the phone, the tree of the window in front, the events that press it and the way back
  -- (docs/30, docs/85).
}

for i = 1, #android_tools do kAgentTools[#kAgentTools + 1] = android_tools[i] end

local function the_tool_named(name)
  for i = 1, #kAgentTools do
    if kAgentTools[i].name == name then return kAgentTools[i] end
  end
  return nil
end

-- **The tools that are on**: a switch of the strip of the settings takes one out of the catalog, and the agent —
-- searches and calls— never sees it again (docs/30, docs/45).
local function the_tools_on()
  local on = {}
  for i = 1, #kAgentTools do
    if not tools_off[kAgentTools[i].name] then on[#on + 1] = kAgentTools[i] end
  end
  return on
end

-- **What the search of the model finds** (27/12/2026, the owner: *«L'LLM no troba totes les tools, només read file i
-- list files ????»*): the words of the query against the keywords of every tool and not against the name and the
-- description, which are in English and do not hear a question asked in Catalan or Spanish —«crear una carpeta» only
-- met `list_files` and `read_file`, and the model never saw `mkdir`—, and the best ones first. **The whole catalog when
-- no keyword of any tool is in the query**, which is an answer that at least leaves the model something to call, and
-- the catalog of the tools that are on: one switched off in the settings is not offered.
-- **How many definitions travel is the room of the body that asks** —two kilobytes— and that is counted where the body
-- is built (docs/30, docs/50).
local function the_tools_for(query)
  local asked = (tostring(query or '') .. ' '):lower()
  local pool = the_tools_on()
  local hits = {}
  for i = 1, #pool do
    local one = pool[i]
    local score = 0
    for word in (tostring(one.keywords or '') .. ' '):gmatch('(%S+)') do
      if #word >= 3 and asked:find(word, 1, true) then score = score + 1 end
    end
    if score > 0 then hits[#hits + 1] = { one = one, score = score, at = i } end
  end
  if #hits == 0 then return pool end
  table.sort(hits, function(a, b)
    if a.score ~= b.score then return a.score > b.score end
    return a.at < b.at
  end)
  local found = {}
  for i = 1, #hits do found[i] = hits[i].one end
  return found
end

-- **The address of the agent**: the Responses API is the same base with `/responses` where the chat completions has
-- `/chat/completions`, so the URL the person wrote in the settings is the base and only the end changes (docs/30).
local function the_agent_url()
  local url = tostring(url_now or '')
  if url:match('/chat/completions$') then return (url:gsub('/chat/completions$', '/responses')) end
  return url
end

local kSearchTool = '{"type":"tool_search","execution":"client","description":"Search the tools of this device that '
    .. 'can help with the question: files of the app and the controls of the screen of the phone.","parameters":{"type":"object",'
    .. '"properties":{"query":{"type":"string","description":"What the tool has to do"}},"required":["query"]}}'

-- **The items of an array of objects and the text of each one**: the `json` table of this system has no tree, so what
-- has to be read item by item is cut out of the answer with the strings respected —a quote inside a value is not the
-- end of an item— and each slice is then read with `json.get_string`, which finds its keys first in the slice and not
-- the ones of the answer above it: `id` at the top of a response is the response's and not the call's (docs/30).
local function the_items_of(body, key)
  local items = {}
  local at = body:find('"' .. key .. '"%s*:%s*%[')
  if at == nil then return items end
  local open = body:find('%[', at)
  if open == nil then return items end
  local i = open + 1
  while i <= #body do
    local c = body:sub(i, i)
    if c == '{' then
      local depth, j, in_string, escape = 0, i, false, false
      while j <= #body do
        local d = body:sub(j, j)
        if in_string then
          if escape then
            escape = false
          elseif d == '\\' then
            escape = true
          elseif d == '"' then
            in_string = false
          end
        elseif d == '"' then
          in_string = true
        elseif d == '{' then
          depth = depth + 1
        elseif d == '}' then
          depth = depth - 1
          if depth == 0 then break end
        end
        j = j + 1
      end
      items[#items + 1] = body:sub(i, j)
      i = j + 1
    elseif c == ']' then
      break
    else
      i = i + 1
    end
  end
  return items
end

-- **What the answer of the service holds**: the tools it asks to load (`tool_search_call`), the tools it calls
-- (`function_call`) and the words it says (`message` with its `output_text`). **The three kinds are told apart by the
-- `type` of each item and never by the words of the answer**: a message that talks about a tool is a message (docs/30).
local function the_output_of(body)
  local out = { searches = {}, calls = {}, text = nil }
  local items = the_items_of(body, 'output')
  for i = 1, #items do
    local one = items[i]
    local kind = json.get_string(one, 'type')
    if kind == 'tool_search_call' then
      -- **The arguments are an object in the doc and a string in the answer**: both are read, so the search works with
      -- either (docs/30, the tool calls guide).
      local query = json.get_string(one, 'query')
      if query == nil then
        local raw = json.get_string(one, 'arguments')
        if raw ~= nil then query = json.get_string(raw, 'query') end
      end
      out.searches[#out.searches + 1] = {
        item = one,
        call_id = tostring(json.get_string(one, 'call_id') or ''),
        query = tostring(query or ''),
      }
    elseif kind == 'function_call' then
      out.calls[#out.calls + 1] = {
        item = one,
        call_id = tostring(json.get_string(one, 'call_id') or ''),
        name = tostring(json.get_string(one, 'name') or ''),
        arguments = tostring(json.get_string(one, 'arguments') or '{}'),
      }
    elseif kind == 'message' then
      local words = json.get_string(one, 'text')
      if type(words) == 'string' and words ~= '' then out.text = words end
    end
  end
  return out
end

-- **The two ends of the body of a round**, which the search of the model asks for its own room: every definition of a
-- tool travels in the same body as the prompt and the items of the turn (docs/30, docs/50).
local function the_agent_frame()
  local head = '{"model":' .. as_json_text(kAgentModel) .. ',"reasoning":{"effort":"none"},"instructions":'
      .. as_json_text(as_utf8(prompt_now)) .. ',"input":['
  local tail = '],"tools":[' .. kSearchTool .. ']}'
  return head, tail
end

-- **The turn is `upto` and not the end of the list**: the steps of the tools of this turn are bubbles of the log too,
-- so the list grows under the round and the words of the person would come twice (docs/30, docs/90).
local function the_agent_body(items, upto)
  local head, tail = the_agent_frame()
  local turn = table.concat(items, ',')
  -- **The room the turn leaves**: a round carries the tool_search and every call of it, so the session of before
  -- gives way to the items of now and not the other way (docs/30).
  return head .. the_history(kPostCap - #head - #tail - #turn, upto) .. turn .. tail
end

-- **One ask of the agent**: the body goes and the answer comes back, and what did not go or what the service refused is
-- said in the same words as a conversation (`said` and a bubble), never swallowed (docs/30).
local function an_agent_ask(items, upto)
  if llm_stop then return nil, 'stopped' end
  local ok, answer = pcall(function()
    return await_the_service(http.post(the_agent_url(), {
      body = the_agent_body(items, upto),
      ms = 18000,
      max_bytes = 16384,
      headers = { Authorization = 'Bearer ' .. key_now, ['Content-Type'] = 'application/json' },
    }))
  end)
  if llm_stop then return nil, 'stopped' end
  if not ok then
    if type(answer) == 'table' and answer.code == 'E_BUSY' then
      return nil, 'the phone is still finishing the request that was stopped: try again in a moment'
    end
    return nil, 'the request did not go: ' .. tostring(type(answer) == 'table' and (answer.code or answer.message) or answer)
  end
  if type(answer) ~= 'table' then return nil, 'the request did not go' end
  if answer.status ~= 200 then
    local why = json.get_string(answer.body, 'message')
    return nil, string.format('the server said %s%s', tostring(answer.status), (why ~= nil) and (': ' .. why) or '')
  end
  return answer.body
end

-- **One turn of the agent**: the message of the person, and the rounds after it while the model asks to load tools or to
-- call one. Every round carries the whole `input`, because the Responses API keeps nothing on the server, and the
-- number of rounds has an end: a model that asks for a tool for ever is a page that dies (docs/30, docs/50).
local function run_the_agent(words)
  local items = { string.format('{"role":"user","content":%s}', as_json_text(as_utf8(words))) }
  local upto = #messages
  -- **A tool loaded once in the turn is not loaded again** (29/12/2026): a second `tool_search_output` with a name
  -- already in the `input` is refused by the service with `400 Tool names must be unique`.
  local loaded = {}
  for round = 1, kAgentRounds do
    local body, why = an_agent_ask(items, upto)
    if body == nil then
      if why == 'stopped' then
        said = 'stopped'
        console.print('chat: the model was stopped')
      else
        said = why
        append('model', said)
      end
      android.back_to_lunokos()
      return
    end
    local out = the_output_of(body)
    if out.text ~= nil and #out.searches == 0 and #out.calls == 0 then
      said = ''
      append('model', out.text)
      android.back_to_lunokos()
      return
    end
    if #out.searches == 0 and #out.calls == 0 then
      said = 'the answer had no words and no call'
      append('model', said)
      android.back_to_lunokos()
      return
    end
    for i = 1, #out.searches do
      local one = out.searches[i]
      local found = the_tools_for(one.query)
      -- **As many definitions as the body of the next round holds**: the search of the model answers with tools and
      -- not with a request the service cannot read —a body of more than two kilobytes is refused and nothing goes—
      -- (docs/30, docs/50).
      local head, tail = the_agent_frame()
      local room = kPostCap - #head - #tail - #table.concat(items, ',') - 2 - #one.item
          - #string.format('{"type":"tool_search_output","call_id":%s,"execution":"client","tools":[]}',
                           as_json_text(one.call_id))
      local defs, names = {}, {}
      for t = 1, #found do
        local tool = found[t]
        if not loaded[tool.name] then
          local def = string.format('{"type":"function","name":%s,"description":%s,"parameters":%s}',
              as_json_text(tool.name), as_json_text(tool.description), tool.parameters)
          local cost = #def + ((#defs > 0) and 1 or 0)
          if #defs > 0 and cost > room then break end
          room = room - cost
          defs[#defs + 1] = def
          names[#names + 1] = tool.name
          loaded[tool.name] = true
        end
      end
      items[#items + 1] = one.item
      items[#items + 1] = string.format('{"type":"tool_search_output","call_id":%s,"execution":"client","tools":[%s]}',
          as_json_text(one.call_id), table.concat(defs, ','))
      append('model', string.format('tool_search("%s") -> %s', one.query, table.concat(names, ', ')), true)
      console.print(string.format('chat: tool_search %s -> %s', one.query, table.concat(names, ' ')))
    end
    for i = 1, #out.calls do
      if llm_stop then break end
      local one = out.calls[i]
      local tool = the_tool_named(one.name)
      local result = 'there is no tool called ' .. one.name
      -- **A tool that the person switched off is not called** even if the model names it: the answer says why, so the
      -- next round of the same turn knows what happened instead of asking again (docs/30, docs/45).
      if tools_off[one.name] then
        result = 'refused: ' .. one.name .. ' is switched off'
      elseif tool ~= nil then
        result = tostring(tool.run(one.arguments))
      end
      items[#items + 1] = one.item
      items[#items + 1] = string.format('{"type":"function_call_output","call_id":%s,"output":%s}',
          as_json_text(one.call_id), as_json_text(as_utf8(result)))
      append('model', string.format('%s %s', one.name, a_cut(one.arguments, 80)), true)
      append('model', '-> ' .. a_cut(result, kAgentSaid), true, true)
      -- **The line names the arguments too** (27/12/2026, the owner: *«el log mes inútil que he vist... diu que l'han
      -- usat pero no diu quin directori ? xD»*): a call of a tool is the name, what it was asked (the path) and what it
      -- answered, which is what the bubble of the log already shows (docs/30, docs/86).
      console.print(string.format('chat: tool %s %s -> %s', one.name, a_cut(one.arguments, 60), a_cut(result, 60)))
    end
    to_the_bottom()
    place_chat()
    repaint()
  end
  if llm_stop then
    said = 'stopped'
    console.print('chat: the model was stopped')
    android.back_to_lunokos()
    return
  end
  said = 'the agent asked for more rounds than the page allows'
  append('model', said)
  android.back_to_lunokos()
end

-- ---------------------------------------------------------------- the conversation on the glass

-- **A rectangle with round corners**, made of two bars and four discs: it is what this system has no primitive for and
-- what a bubble of a message needs (docs/30, docs/94).
local function round_fill(at, x, y, w, h, radius, level)
  if radius <= 0 or w < 2 * radius + 2 or h < 2 * radius + 2 then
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

-- **The lines of a message**, broken at the last space that fits, which is what the sheet of text did when the page had
-- one (docs/90).
local function wrap_lines(text, width, scale)
  local lines = {}
  for paragraph in (tostring(text or '') .. '\n'):gmatch('([^\n]*)\n') do
    local line = ''
    local any = false
    for word in paragraph:gmatch('%S+') do
      local trying = (line == '') and word or (line .. ' ' .. word)
      if line == '' or ui.text_width(trying, scale) <= width then
        line = trying
      else
        lines[#lines + 1] = line
        line = word
      end
      any = true
    end
    lines[#lines + 1] = any and line or ''
  end
  return lines
end

-- **What the conversation is tall on a canvas of this width**, and the lines of every bubble with it: the break
-- depends on the room the mark of who wrote leaves, and the room is what the band of the keyboard takes and gives back
-- (docs/90). **The group is the mark and the bubble beside it** —the person who wrote on the right, the phone that
-- answered on the left— and the bubble hugs its words: it is as wide as the widest line and no more (26/12/2026, the
-- owner: *«Si el missatge l'envía l'usuari s'alinea a la dreta i l'icona de la silueta a l'esquerra. Quan respon l' LLM
-- alineat a l'esquerra i l'icona del telefon movil»*) (docs/93, docs/94).
local function measure_log(width)
  local line_h = ui.line_height(kBody)
  local pad = kBubblePad + kBubbleStroke
  local room = width - kIcon - kIconGap
  local text_room = room - 2 * pad
  if text_room < 80 then text_room = 80 end
  local total = 0
  for i = 1, #messages do
    local one = messages[i]
    if one.lines == nil or one.lines_w ~= text_room then
      one.lines = wrap_lines(one.text, text_room, kBody)
      one.lines_w = text_room
    end
    local widest = 0
    for n = 1, #one.lines do
      local wpx = ui.text_width(one.lines[n], kBody)
      if wpx > widest then widest = wpx end
    end
    one.bw = widest + 2 * pad
    if one.bw > room then one.bw = room end
    if one.bw < kIcon then one.bw = kIcon end
    local tall = #one.lines * line_h
    if tall < kIcon then tall = kIcon end
    one.height = tall + 2 * pad
    total = total + one.height + kMsgGap
  end
  log_total = total + kBubblePad
  return log_total
end

local function the_far()
  local far = log_total - log_h
  if far < 0 then far = 0 end
  return far
end

-- **The canvas of the conversation paints itself**: one bubble per message with the mark of who says it beside it, and
-- the bubbles that fall in the window of the box (docs/30, docs/90, docs/94).
local function draw_log(self)
  if log_view == nil then return end
  local caps = log_view:caps()
  local height = caps.height
  local width = caps.width
  local line_h = ui.line_height(kBody)
  local pad = kBubblePad + kBubbleStroke
  local y = kBubblePad - log_skip
  for i = 1, #messages do
    local one = messages[i]
    local tall = one.height or kIcon
    local bw = one.bw or width
    if y + tall > 0 and y < height then
      -- **The mark of the person is behind the bubble and the phone in front of it** (26/12/2026, the owner: *«la
      -- icona del usuari ha d'anar a la dreta, rera la bombolla, no davant»*): the two groups point outwards.
      local mine = (one.who == 'you')
      local bx = mine and (width - kIcon - kIconGap - bw) or (kIcon + kIconGap)
      local ix = mine and (width - kIcon) or 0
      if bx < 0 then bx = 0 end
      round_fill(log_view, bx, y, bw, tall, kBubbleCorner, 0)
      round_fill(log_view, bx + kBubbleStroke, y + kBubbleStroke, bw - 2 * kBubbleStroke, tall - 2 * kBubbleStroke,
                 kBubbleCorner - kBubbleStroke, 15)
      if y >= 0 then
        local iy = y + pad + (line_h - kIcon) // 2
        if iy < y then iy = y end
        log_view:image(ix, iy, mine and kYouMark or kModelMark, kIcon, kIcon)
      end
      if one.lines ~= nil then
        for n = 1, #one.lines do
          local ly = y + pad + (n - 1) * line_h
          if ly + line_h > 0 and ly < height then
            log_view:text(bx + pad, ly, one.lines[n], kBody, 0)
          end
        end
      end
    end
    y = y + tall + kMsgGap
  end
end

local function paint_log()
  if log_view == nil then return end
  measure_log(log_w)
  local far = the_far()
  if log_follow then log_skip = far end
  if log_skip > far then log_skip = far end
  if log_skip < 0 then log_skip = 0 end
  log_view:clear(15)
  log_view:invalidate()
end

local function scroll_log(by)
  if log_view == nil or by == 0 then return end
  measure_log(log_w)
  local far = the_far()
  local next_skip = log_skip + by
  if next_skip < 0 then next_skip = 0 end
  if next_skip > far then next_skip = far end
  -- **A finger that comes back to the far end ties the window to it again**: from there on a taller log or a shorter
  -- window follows the last bubble by itself.
  log_follow = (next_skip >= far)
  if next_skip == log_skip then return end
  log_skip = next_skip
  log_view:invalidate()
  ui.present()
end

-- ---------------------------------------------------------------- the controls of the pages

-- **The controls are made once and only placed and sized again** (26/12/2026, the owner: *«no es veu el cursor i passen
-- coses rares. Al xat en quant toques la caixa, es desplaça sobre el teclat! Revisa com es redueix la vista del programa
-- per encabir el teclat i al amagar-se es restaura»*).
--
-- The band of the keyboard takes the bottom of the page and the system says it with `on_resize`: a page that throws its
-- controls away there throws away **the box that is being written into** —its block, its edit mode and the target of the
-- band go with it— and what is left is a box nobody types into, with no caret and a band that types nowhere. The editor
-- of this system does the same and for the same reason (docs/30, docs/90). **The canvas of the conversation is the one
-- thing that is made again**: it holds a buffer, and a canvas with a buffer refuses another size (docs/30).
--
-- **The page hands every control it makes to `keep`** —a list without holes, which is what this app got wrong when each
-- control was let go by its name and one of them was empty (docs/90).
local function keep(control)
  if control ~= nil then controls[#controls + 1] = control end
  return control
end

local function forget(control)
  for i = #controls, 1, -1 do
    if controls[i] == control then table.remove(controls, i) end
  end
end

local function a_label(wide, height, scale)
  local label = ui.label(wide, height)
  if label == nil then return nil end
  label.scale = scale
  label.align = 'left'
  label.color = 0
  label.background = 15
  return label
end

-- **A list with a nil in it is not a list**: `ipairs` stops at the first hole, so what was a table of names —with
-- `back_key` empty on the chat page and `send_key` empty on the settings page— released two controls and left the rest
-- of the page painted over the new one (found on the phone, 26/12/2026). The list of `keep` has no holes by
-- construction (docs/90).
local function give_back()
  for i = 1, #controls do
    local one = controls[i]
    if one ~= nil then pcall(one.release, one) end
  end
  -- **The canvas of the conversation is a child of the page and not one of the keys** (26/12/2026, the owner: *«La vista
  -- de Settings de Chat no neteja la vista abans de dibuixar els controls»*): it holds a buffer with the bubbles, and a
  -- page that only released the list left it alive as a child of the root —painting the conversation under the settings
  -- wherever no control covered it— (docs/30, docs/90).
  if log_view ~= nil then pcall(log_view.release, log_view) end
  controls = {}
  fields = {}
  plus_key, pick_key, gear, back_key, head_word, log_view, box, send_key, mic_key, said_label = nil, nil, nil, nil,
      nil, nil, nil, nil, nil, nil
  agent_box = nil
  tools_list, tools_label = nil, nil
  name_label, name_box, keep_key = nil, nil, nil
  ask_card, ask_id = nil, nil
  session_card, wanted, card_owes_the_ink = nil, nil, false
  log_h, log_w = 0, 0
end

local function invalidate_all(control)
  control:invalidate()
  local kids = control.children
  if kids == nil then return end
  for i = 1, #kids do invalidate_all(kids[i]) end
end

-- **The page painted again, whole**: the controls moved when the band of the keyboard took or gave back the bottom of
-- the glass, and what they leave where they were has to be washed — a present alone keeps the old words on the paper
-- (docs/30, docs/90).
repaint = function()
  ui.clear(15)
  if log_view ~= nil then log_view:clear(15) end
  invalidate_all(ui.root())
  ui.present()
end

local function a_key(what, wide, mark)
  local key = keep(ui.button(wide, kKeyH))
  if key == nil then return nil end
  -- **The key is the mark and nothing else** (26/12/2026, the owner: *«en quant als botons, de "+ nou xat", "settings",
  -- microfon i "enviar" fes-los sense vores»*): `framed = false` takes the border and the shadow away and the paper of
  -- the page is its face (docs/94).
  key.framed = false
  key.icon = mark
  key.background = 15
  key.border = 0
  key.color = 0
  key.on_click = function() asked = what end
  key.on_focus = function(self, on)
    if not on then return end
    focus_id = what
    save_state()
  end
  return key
end

-- **The head of a page that opens from another one**: the system's back key of nine millimetres at the top left and the
-- word next to it, sixteen pixels off the edge and twelve under the bar at scale 4 (docs/93 §5).
local function a_header(words)
  back_key = keep(ui.button(kKeyH, kKeyH))
  if back_key ~= nil then
    -- **The way back is a mark with no frame** (26/12/2026, the owner: *«A la vista Settings fes que el botó "back" no
    -- tingui vores»*): the paper of the page is its face and the ink is the chevron (docs/93, docs/94).
    back_key.framed = false
    back_key.icon = 'back'
    back_key.on_click = function()
      if fresh() then return end
      asked = 'back'
    end
  end
  head_word = keep(a_label(view.width - 2 * kMargin, kKeyH, kBody))
  if head_word ~= nil then
    head_word.text = words
    head_word.valign = 'middle'
  end
end

local function place_header()
  local wide = view.width - 2 * kMargin
  if back_key ~= nil then back_key:place(16, kTop) end
  if head_word ~= nil then
    head_word:place(16 + kKeyH + kGap, kTop)
    head_word:resize(wide - kKeyH - kGap, kKeyH)
  end
end

-- ---------------------------------------------------------------- the page of the chat

local function create_chat()
  local wide = view.width - 2 * kMargin
  -- **The row of the top is the chat**: the `+` of a clean one, the name of the one that is open —**the dropdown of the
  -- system**, a `ui.selector` that unfolds a `ui.picker` (26/12/2026, the owner: *«Per el desplegable, usa el control UI
  -- desplegable»*)— and the gear of the settings, with no frame any of the three (docs/93, docs/94).
  plus_key = keep(ui.button(kKeyH, kKeyH))
  if plus_key ~= nil then
    -- **A blank sheet and not a plus** (27/12/2026, the owner: *«Canvia l'icona del "+" per una icona d'una fulla en
    -- blanc, fes una ullada a fontawesome»*): the key starts a clean conversation, and `sheet` is the page with the
    -- corner folded of `tools/iconart.py` —a cross would say «close» next to the gear— (docs/45, docs/92).
    plus_key.icon = 'sheet'
    plus_key.framed = false
    plus_key.on_click = function()
      if fresh() then return end
      asked = 'new'
    end
  end
  pick_key = keep(ui.selector(wide - 2 * kKeyH - 2 * kGap, kKeyH))
  if pick_key ~= nil then
    pick_key.label = 'Session'
    pick_key.scale = kBody
    pick_key.on_open = function(self)
      wanted = the_list_of_chats
    end
    fill_the_selector()
  end
  gear = keep(ui.button(kKeyH, kKeyH))
  if gear ~= nil then
    gear.icon = 'settings'
    gear.framed = false
    gear.on_click = function()
      if fresh() then return end
      asked = 'settings'
    end
  end
  said_label = keep(a_label(wide, ui.line_height(kSmall) + 2, kSmall))
  -- **The box of the message and the two keys of the row**: the arrow that sends, the microphone, and the box between
  -- them, nine millimetres of ink each (docs/93).
  box = keep(ui.textbox(wide, kKeyH))
  if box ~= nil then
    box.scale = kBody
    box.color = 0
    box.background = 15
    box.border = 0
    box.on_change = function(self, text) message_now = text or '' end
    box.text = message_now or ''
    box.cursor = #(message_now or '')
  end
  send_key = a_key('send', kKeyH, llm_busy and 'stop' or 'send')
  if send_key ~= nil then
    -- **The key stops the model while it answers** (29/12/2026, the owner: *«afegeix un botó d'stop per parar l' LLM»*):
    -- the arrow is the square of the stop while the answer is on its way; putting it again sends a message (docs/30).
    send_key.on_click = function()
      if llm_busy then
        llm_stop = true
      else
        asked = 'send'
      end
    end
  end
  mic_key = a_key('mic', kKeyH, 'mic')
  console.print(string.format('chat: %d messages, %s', #messages, (key_now ~= '') and 'key there' or 'no key'))
end

place_chat = function()
  local wide = view.width - 2 * kMargin
  if plus_key ~= nil then
    plus_key:place(kMargin, kTop)
    plus_key:resize(kKeyH, kKeyH)
  end
  if pick_key ~= nil then
    pick_key:place(kMargin + kKeyH + kGap, kTop)
    pick_key:resize(wide - 2 * kKeyH - 2 * kGap, kKeyH)
  end
  if gear ~= nil then gear:place(view.width - kMargin - kKeyH, kTop) end
  local row = kKeyH + kGap
  local above = kTop + kKeyH + kGap
  local said_h = (said ~= '') and (ui.line_height(kSmall) + 2) or 0
  local room = view.height - above - row - said_h - kMargin
  if room < ui.line_height(kBody) * 3 then room = ui.line_height(kBody) * 3 end
  -- **The canvas of the conversation takes the room that is left**, and it is made again when that room changes: a
  -- canvas with a buffer refuses another size (docs/30).
  if log_view == nil or log_h ~= room or log_w ~= wide then
    if log_view ~= nil then log_view:release() end
    log_h, log_w = room, wide
    log_view = ui.canvas(wide, room)
    if log_view ~= nil then
      log_view.on_draw = draw_log
      log_view:place(kMargin, above)
    end
  else
    log_view:place(kMargin, above)
  end
  local y = above + room + 2
  if said_label ~= nil then
    said_label:place(kMargin, y)
    said_label:resize(wide, (said_h > 0) and said_h or 1)
    said_label.text = said
  end
  y = y + said_h
  if mic_key ~= nil then
    mic_key:place(kMargin, y)
    mic_key:resize(kKeyH, kKeyH)
  end
  if send_key ~= nil then
    send_key:place(view.width - kMargin - kKeyH, y)
    send_key:resize(kKeyH, kKeyH)
  end
  if box ~= nil then
    box:place(kMargin + kKeyH + kGap, y)
    box:resize(wide - 2 * kKeyH - 2 * kGap, kKeyH)
  end
  paint_log()
end

-- ---------------------------------------------------------------- the dropdown of the chats

-- **The field of the top says the conversation that is open**: the chats kept on the disk are its options and the one
-- that is open is the chosen one; a clean chat that has no file yet is the «none» of the field, which is a state of its
-- own and has a word (docs/30, docs/94).
fill_the_selector = function()
  kept = list_chats()
  if pick_key == nil then return end
  local names, at = {}, 0
  for i = 1, #kept do
    names[i] = kept[i].name
    if kept[i].id == chat_id then at = i end
  end
  pick_key.items = names
  pick_key.index = at
  pick_key.empty = chat_name
end

-- **What the field unfolds is a card of the app with its two keys on every row** (26/12/2026, the owner: *«Haviem quedat
-- que modificaves el desplegable de Sessions perqué inclogués a cada linia un botó de reanomenar i un d'esborrar (icones
-- de llapis i paperera) "NOM SESSIO ACTUAL [Llapis] [escombraríes]" a cada linia del desplegable»*): the `ui.picker` of
-- the system is a list of words and cannot carry a key per row, so the card is a `ui.canvas` with a frame of three rings
-- —the same drawing the cards of the system have— and a `modal = true` that takes the finger and the dial while it is up
-- (docs/30, docs/90, docs/94).
local kCardPad = 12
local kCardRings = 3

local function the_card_shape(count)
  local wide = view.width - 2 * kMargin
  if wide > 480 then wide = 480 end
  local tall = kCardPad + ui.line_height(kBody) + kCardPad + count * kKeyH + kCardPad
  local most = view.height - 2 * kMargin
  if tall > most then tall = most end
  return wide, tall
end

-- **How many rows fit**: the rows are keys of nine millimetres, one under the other, and a session that does not fit is
-- said in the title with its number and not cut in silence (docs/93).
local function how_many_rows_fit()
  local room = view.height - 2 * kMargin - 2 * kCardPad - ui.line_height(kBody) - kCardPad
  local fit = room // kKeyH
  if fit < 1 then fit = 1 end
  return fit
end

-- **The card paints itself**: paper and three rings of one pixel, which is what makes a corner of ink read as a card
-- (docs/92). The clear is done once: the keys are children and their pixels live in the same buffer, so a clear at every
-- draw would take them away (docs/30, docs/90).
local function draw_the_card(self)
  local caps = self:caps()
  if caps == nil or not card_owes_the_ink then return end
  card_owes_the_ink = false
  self:clear(15)
  for i = 0, kCardRings - 1 do
    self:frame(i, i, caps.width - 2 * i, caps.height - 2 * i, 0)
  end
end

local function drop_the_card()
  if session_card == nil then return end
  local card = session_card
  session_card = nil
  pcall(card.release, card)
  forget(card)
  if pick_key ~= nil then pick_key.choosing = false end
end

-- **A key of the card that is only a mark**: the pencil and the bin of a row, nine millimetres a side and with no frame
-- (docs/93, docs/94).
local function a_card_key(mark, at_x, at_y, what, id)
  local key = ui.button(kKeyH, kKeyH)
  if key == nil then return nil end
  key.framed = false
  key.icon = mark
  key.background = 15
  key.border = 0
  key.color = 0
  key.on_click = function()
    if fresh() then return end
    picked_id = id
    drop_the_card()
    repaint()
    asked = what
  end
  key:place(at_x, at_y)
  return key
end

the_list_of_chats = function()
  kept = list_chats()
  fill_the_selector()
  if session_card ~= nil then return end
  console.print(string.format('chat: chats %d', #kept))
  if #kept == 0 then
    ui.present()
    return
  end
  local fit = how_many_rows_fit()
  local shown = (#kept < fit) and #kept or fit
  local wide, tall = the_card_shape(shown)
  local card = ui.canvas(wide, tall)
  if card == nil then return end
  -- **A card is a stop of the walk like the cards of the system** (26/12/2026, the owner: *«Si l' usuari toca fora del
  -- recuadre de la llista de sessions, es tanca el desplegable»*): the rule that a finger outside the card is its
  -- `on_cancel` looks for the card among the stops of the page, and a canvas is not one of them unless it says so
  -- (docs/30, docs/90).
  card.modal = true
  card.focusable = true
  card_owes_the_ink = true
  card.on_draw = draw_the_card
  card.on_cancel = function(self)
    drop_the_card()
    repaint()
  end
  local inside = kCardPad + kCardRings
  local room = wide - 2 * inside
  local title = ui.label(room, ui.line_height(kBody))
  if title ~= nil then
    title.text = (#kept > shown) and string.format('Sessions (+%d)', #kept - shown) or 'Sessions'
    title.scale = kBody
    title.color = 0
    title.background = 15
    title.align = 'left'
    title:place(inside, kCardPad)
    card:add(title)
  end
  local name_w = room - 2 * kKeyH
  local first = nil
  for i = 1, shown do
    local one = kept[i]
    local id = one.id
    local y = kCardPad + ui.line_height(kBody) + kCardPad + (i - 1) * kKeyH
    -- **The name is the door of the session**: a key with no frame and the word at its left, because a centred name in a
    -- column of rows is a list that nobody reads (docs/93).
    local name_key = ui.button(name_w, kKeyH)
    if name_key ~= nil then
      name_key.framed = false
      name_key.background = 15
      name_key.border = 0
      name_key.on_click = function()
        if fresh() then return end
        picked_id = id
        drop_the_card()
        repaint()
        asked = 'open'
      end
      local words = ui.label(name_w, ui.line_height(kBody))
      if words ~= nil then
        words.text = one.name
        words.scale = kBody
        words.color = 0
        words.background = 15
        words.align = 'left'
        words.valign = 'middle'
        words:place(0, (kKeyH - ui.line_height(kBody)) // 2)
        name_key:add(words)
      end
      name_key:place(inside, y)
      card:add(name_key)
      if first == nil then first = name_key end
    end
    local pencil = a_card_key('pencil', inside + name_w, y, 'rename', id)
    if pencil ~= nil then card:add(pencil) end
    local bin = a_card_key('trash', inside + name_w + kKeyH, y, 'ask_delete', id)
    if bin ~= nil then card:add(bin) end
  end
  card:place((view.width - wide) // 2, (view.height - tall) // 2)
  session_card = keep(card)
  if pick_key ~= nil then pick_key.choosing = true end
  ui.root():add(card)
  card:invalidate()
  if first ~= nil then ui.focus(first) else ui.focus(card) end
  ui.present()
end

-- ---------------------------------------------------------------- the page of the settings

local function create_settings()
  local wide = view.width - 2 * kMargin
  a_header('Settings')

  local wants = {
    { id = 'url', name = 'URL' },
    { id = 'key', name = 'API key' },
    -- **The prompt is a box of several lines** (26/12/2026, the owner: *«El prompt ha de ser en un multiline»*): the
    -- sentence a model is given is a paragraph and not a line of a box of one, and the return of the keyboard makes a
    -- new line in it. The URL and the key stay one line, which is what they are (docs/30, docs/90).
    { id = 'prompt', name = 'Prompt', rows = kPromptRows },
  }
  fields = {}
  for i = 1, #wants do
    local one = wants[i]
    local name = keep(a_label(wide, ui.line_height(kSmall) + 2, kSmall))
    if name ~= nil then name.text = one.name end
    local tall = kKeyH
    local field = nil
    if one.rows ~= nil then
      tall = ui.line_height(kBody) * one.rows + 20
      field = keep(ui.textbox_multiline(wide, tall))
    else
      field = keep(ui.textbox(wide, tall))
    end
    if field ~= nil then
      field.scale = kBody
      field.color = 0
      field.background = 15
      field.border = 0
      -- **The key of the service is a password** (26/12/2026, the owner: *«Fes que el camp API key sigui un camp de
      -- contrasenya»*): the box paints a dot per letter and the app keeps reading the whole text (docs/30).
      if one.id == 'key' then field.mask = true end
      field.on_change = function(self, text) keep_setting(one.id, text or '') end
      if one.rows ~= nil then
        field.wrap = true
        field.on_swipe = function(self, rows) end
      end
    end
    fields[#fields + 1] = { id = one.id, box = field, name = name, tall = tall }
  end

  -- **What the person set is what the boxes show**: they live in `fs.data` and the page takes them from there when it
  -- is opened (docs/45, docs/70).
  for i = 1, #fields do
    local one = fields[i]
    local value = url_now
    if one.id == 'key' then value = key_now end
    if one.id == 'prompt' then value = prompt_now end
    if one.box ~= nil then
      one.box.text = value or ''
      one.box.cursor = #(value or '')
    end
  end
  -- **The switch of the agent** (26/12/2026, the owner: *«ara a settings vull un toggle que digui "Agent mode"»*): a
  -- `ui.checkbox` of nine millimetres with its word as a child, off by default, and a decision of the person that goes
  -- to `fs.data` with the other three settings and not to the state (docs/30, docs/45, docs/94).
  agent_box = keep(ui.checkbox(wide, kKeyH))
  if agent_box ~= nil then
    agent_box.background = 15
    agent_box.border = 0
    agent_box.checked = agent_now
    agent_box.on_change = function(self, on)
      keep_setting('agent', on)
      ui.present()
    end
    agent_box:place(kMargin, 0)
    local words = ui.label(wide - kKeyH, ui.line_height(kBody))
    if words ~= nil then
      words.text = 'Agent mode'
      words.scale = kBody
      words.color = 0
      words.background = 15
      words.align = 'left'
      words.valign = 'middle'
      words:place(kKeyH, (kKeyH - ui.line_height(kBody)) // 2)
      agent_box:add(words)
    end
  end
  -- **The strip of the tools** (28/12/2026, the owner: *«A l'app Chat vull una tira de toggles amb cadascuna de les
  -- tools exposades al Agent»*): a toggle of nine millimetres per tool of the catalog, with its name at scale 4 and
  -- what it does at scale 3, in the rows of a `ui.list` — eight rows of nine millimetres do not fit under the three
  -- boxes of the page, so the list turns the pages and its foot says which one (docs/30, docs/94).
  tools_label = keep(a_label(wide, ui.line_height(kSmall) + 2, kSmall))
  if tools_label ~= nil then tools_label.text = 'Agent tools' end
  tools_list = keep(ui.list(wide, kKeyH))
  if tools_list ~= nil then
    tools_list.row_height = kKeyH
    tools_list.background = 15
    tools_list.page = tools_page
    tools_list.on_page = function(self, page)
      tools_page = page
      save_state()
      console.print(string.format('chat: tools page %d', page))
    end
    for i = 1, #kAgentTools do
      local one = kAgentTools[i]
      local row = keep(ui.list_entry(wide, kKeyH))
      local toggle = keep(ui.checkbox(wide, kKeyH - 2))
      if row ~= nil and toggle ~= nil then
        toggle.background = 15
        toggle.border = 0
        toggle.checked = (tools_off[one.name] == nil)
        toggle.on_change = function(self, on)
          keep_tool(one.name, on)
          ui.present()
        end
        toggle:place(0, 0)
        local name = ui.label(wide - kKeyH, ui.line_height(kBody))
        if name ~= nil then
          name.text = one.name
          name.scale = kBody
          name.color = 0
          name.background = 15
          name.align = 'left'
          name:place(kKeyH, 2)
          toggle:add(name)
        end
        -- **One line of description and not two**: the face of the phone has a body of eleven pixels, so the two lines
        -- of scale three did not fit under the name and fell over the row below (docs/92, docs/94).
        local says = ui.label(wide - kKeyH, ui.line_height(kSmall))
        if says ~= nil then
          says.text = one.description
          says.scale = kSmall
          says.color = 0
          says.background = 15
          says.align = 'left'
          says:place(kKeyH, 2 + ui.line_height(kBody))
          toggle:add(says)
        end
        row:add(toggle)
      end
      if row ~= nil then tools_list:add(row) end
    end
  end
  console.print('chat: settings')
end

local function place_settings()
  local wide = view.width - 2 * kMargin
  place_header()
  local y = kHead
  for i = 1, #fields do
    local one = fields[i]
    local tall = one.tall or kKeyH
    if one.name ~= nil then
      one.name:place(kMargin, y)
      one.name:resize(wide, ui.line_height(kSmall) + 2)
    end
    y = y + ui.line_height(kSmall) + 2
    if one.box ~= nil then
      one.box:place(kMargin, y)
      one.box:resize(wide, tall)
    end
    y = y + tall + kGap
  end
  if agent_box ~= nil then
    agent_box:place(kMargin, y)
    agent_box:resize(wide, kKeyH)
    y = y + kKeyH + kGap
  end
  -- **The strip takes what is left of the page**: the list is given the room down to the bottom margin, and the rows it
  -- holds are the ones the system counts in that box —an app that measured them by hand would hold a different
  -- number than the one the foot says (docs/30, docs/90).
  if tools_list ~= nil then
    local tall = ui.line_height(kSmall) + 2
    if tools_label ~= nil then
      tools_label:place(kMargin, y)
      tools_label:resize(wide, tall)
    end
    y = y + tall
    local room = view.height - kMargin - y
    if room < kKeyH then room = kKeyH end
    tools_list:place(kMargin, y)
    tools_list:resize(wide, room)
  end
end

-- **The question before erasing a conversation is the card of the system** (`ui.dialog`): it takes the dial and the
-- finger while it is alive, a tap outside it is its own cancel, and the answer is read at the page's turn (docs/30).
local function ask_to_delete(id)
  if id == nil or ask_card ~= nil then return end
  local name = 'Chat ' .. tostring(id)
  for i = 1, #kept do
    if kept[i].id == id then name = kept[i].name end
  end
  local wide = view.width - 2 * kMargin
  local tall = math.min(380, view.height - 2 * kMargin)
  local card = ui.dialog(wide, tall)
  if card == nil then return end
  card.title = 'Delete ' .. name .. '?'
  card.text = 'The conversation goes and it cannot be undone.'
  card.accept = 'Delete'
  card.cancel = 'Keep'
  card.emphasis = 1
  card:place(kMargin, (view.height - tall) // 2)
  card.on_accept = function(self)
    self:release()
    forget(self)
    ask_card = nil
    asked = 'delete_now'
  end
  card.on_cancel = function(self)
    self:release()
    forget(self)
    ask_card = nil
    ui.clear(15)
    invalidate_all(ui.root())
    ui.present()
  end
  ask_id = id
  ask_card = keep(card)
  ui.root():add(card)
  ui.present()
end

-- ---------------------------------------------------------------- the page that renames

local function create_rename()
  local wide = view.width - 2 * kMargin
  a_header('Rename')
  name_label = keep(a_label(wide, ui.line_height(kSmall) + 2, kSmall))
  if name_label ~= nil then name_label.text = 'Name' end
  name_box = keep(ui.textbox(wide, kKeyH))
  if name_box ~= nil then
    name_box.scale = kBody
    name_box.color = 0
    name_box.background = 15
    name_box.border = 0
    name_box.text = renaming_name or ''
    name_box.cursor = #(renaming_name or '')
    name_box.on_change = function(self, text) renaming_name = text or '' end
    -- **The return of the band is the `Keep` key** (26/12/2026, the owner: *«Al fer rename del nom de sessió i polsa
    -- <enter> peta»*): the enter of a box of one line is the end of the edition and the system tells the app with
    -- `on_enter`, but it is not a press of any key of the page —and the app does not run a turn while the band is up—,
    -- so the wish has to be left here for the turn that comes when the band goes (docs/30, docs/90).
    name_box.on_enter = function(self)
      renaming_name = self.text or ''
      asked = 'keep_name'
    end
  end
  keep_key = keep(ui.button(wide, kKeyH))
  if keep_key ~= nil then
    keep_key.title = 'Keep'
    keep_key.scale = kBody
    keep_key.on_click = function()
      if fresh() then return end
      asked = 'keep_name'
    end
  end
  -- **The page opens with the band of the keyboard on the name** (26/12/2026, the owner: *«al usar "rename" del menú
  -- contextual has de deixar el focus a la caixa de text del nom»*): the page is opened to write a name, so the box has
  -- the ring and the band writes into it without a second finger (docs/30, docs/90).
  if name_box ~= nil then
    ui.focus(name_box)
    local kb = ui.keyboard()
    if kb ~= nil then
      kb.target = name_box
      kb:show('alpha')
    end
  end
  console.print('chat: rename ' .. tostring(renaming_id))
end

local function place_rename()
  local wide = view.width - 2 * kMargin
  place_header()
  local y = kHead
  if name_label ~= nil then
    name_label:place(kMargin, y)
    name_label:resize(wide, ui.line_height(kSmall) + 2)
  end
  y = y + ui.line_height(kSmall) + 2
  if name_box ~= nil then
    name_box:place(kMargin, y)
    name_box:resize(wide, kKeyH)
  end
  y = y + kKeyH + kGap
  if keep_key ~= nil then
    keep_key:place(kMargin, y)
    keep_key:resize(wide, kKeyH)
  end
end

-- ---------------------------------------------------------------- the app

keep_setting = function(id, value)
  if id == 'url' and value ~= '' then
    url_now = value
  elseif id == 'key' then
    key_now = value
  elseif id == 'prompt' and value ~= '' then
    prompt_now = value
  elseif id == 'agent' then
    agent_now = (value == true)
  end
  save_settings()
end

-- **The controls of this page**: made once and only placed again when the band of the keyboard takes the bottom of the
-- glass or gives it back (docs/30, docs/90).
local function build()
  give_back()
  -- **A present of its own to give the canvas of the conversation back** (found on the phone, 26/12/2026: the bubbles of
  -- the chat came out again under the page of the rename): the canvas holds a buffer and it is composed in the present
  -- where it is released, and only after that one is the buffer wiped (docs/30, docs/90). The wash of the page comes
  -- after it, and the page that is leaving goes with it.
  ui.present()
  if page_now == 'settings' then
    create_settings()
    place_settings()
  elseif page_now == 'rename' then
    create_rename()
    place_rename()
  else
    create_chat()
    place_chat()
  end
end

local function place()
  if page_now == 'settings' then
    place_settings()
  elseif page_now == 'rename' then
    place_rename()
  else
    place_chat()
  end
end

to_the_bottom = function()
  log_follow = true
  log_skip = 1.0e9  -- painted from the end, which is the message a person is looking at
end

the_name_of = function(id)
  for i = 1, #kept do
    if kept[i].id == id then return kept[i].name end
  end
  return 'Chat ' .. tostring(id)
end

local function do_what(what)
  if what == 'settings' then
    page_now = 'settings'
    focus_id = nil
  elseif what == 'back' then
    page_now = 'chat'
    focus_id = nil
  elseif what == 'new' then
    start_a_new_chat()
    page_now = 'chat'
    focus_id = nil
  elseif what == 'open' then
    if open_a_chat(picked_id) then
      page_now = 'chat'
      focus_id = nil
    end
  elseif what == 'rename' then
    renaming_id = picked_id
    renaming_name = the_name_of(picked_id)
    page_now = 'rename'
    focus_id = nil
  elseif what == 'keep_name' then
    if rename_a_chat(renaming_id, renaming_name) then
      page_now = 'chat'
      focus_id = nil
    end
  elseif what == 'ask_delete' then
    ask_to_delete(picked_id)
    return
  elseif what == 'delete_now' then
    local id = ask_id
    ask_id = nil
    if id ~= nil then
      fs.remove(chat_path(id))
      kept = list_chats()
      if id == chat_id then
        -- **The conversation that is open goes with the file**: what is on the glass is a clean one (docs/70).
        chat_id, chat_name, messages = next_id(), nil, {}
        chat_name = 'Chat ' .. chat_id
        log_skip = 0
        save_status()
      end
    end
  elseif what == 'mic' then
    mic_pressed()
    return
  elseif what == 'send' then
    local words = (box ~= nil) and (box.text or '') or message_now
    words = (words or ''):gsub('%s+$', '')
    if words == '' then
      said = 'Write something first.'
      place_chat()
      repaint()
      return
    end
    if key_now == '' then
      said = 'Write the API key of the service in the settings first.'
      append('model', said)
      to_the_bottom()
      place_chat()
      repaint()
      save_current()
      save_state()
      return
    end
    message_now = ''
    if box ~= nil then
      box.text = ''
      box.cursor = 0
    end
    append('you', words)
    said = 'the model is thinking'
    llm_stop = false
    the_stop_key(true)
    to_the_bottom()
    place_chat()
    repaint()
    save_current()
    -- **The wait is said on the page and the turn of the kernel keeps going**: the promise of `http.post` is what waits
    -- for the model (docs/30, docs/90). **With the agent mode on, the turn is a conversation of its own**: the model may
    -- ask to load a tool and call it before it says a word (docs/30, docs/50).
    if agent_now then run_the_agent(words) else send_the_message(words) end
    the_stop_key(false)
    llm_stop = false
    to_the_bottom()
    place_chat()
    repaint()
    save_current()
    save_state()
    return
  end
  build()
  save_state()
  -- **The whole page owes the glass its pixels again**: the canvas of the conversation that went away was composed one
  -- last time before its buffer was wiped, and a present that only damages the new controls would leave its bubbles on
  -- the paper of the page that comes (found on the phone, 26/12/2026) (docs/30, docs/90).
  repaint()
end

load_settings()
pcall(fs.mkdir, chats_dir())
kept = list_chats()
if not load_status() then
  -- **What comes back the first time is the newest conversation, or a clean one** (docs/30, docs/70).
  if #kept > 0 then
    local got = read_chat(kept[1].id)
    if got ~= nil then chat_id, chat_name, messages = kept[1].id, got.name, got.messages end
  else
    local id = next_id()
    chat_id, chat_name, messages = id, 'Chat ' .. id, {}
  end
  save_status()
else
  -- **And what the status names comes back with its words**: a conversation that was never written in has no file yet
  -- and is the clean one the person left (docs/30, docs/70).
  local got = read_chat(chat_id)
  if got ~= nil then chat_name, messages = got.name, got.messages end
end
load_state()
if log_skip < 0 then log_skip = (#messages > 0) and 1.0e9 or 0 end
built_at = sys.time_ms() or 0
build()
ui.present()

function on_resize(w, h)
  view = ui.caps()
  if ask_card ~= nil or session_card ~= nil then
    -- **A card is not dragged by a page that changed shape**: the card goes and the page is built again (docs/90).
    local cards = { ask_card, session_card }
    for i = 1, #cards do
      if cards[i] ~= nil then
        pcall(cards[i].release, cards[i])
        forget(cards[i])
      end
    end
    ask_card, ask_id, session_card = nil, nil, nil
    if pick_key ~= nil then pick_key.choosing = false end
    build()
  else
    place()
  end
  repaint()
end

-- **The app opens with the band of the keyboard on the box of the message** (26/12/2026, the owner: *«al obrir l'app
-- posa focus a la caixa de text»*): a page that is opened to write wants the box ready and the caret in it, and the
-- first page of the app is the conversation. **And it is asked for here and not inside the page**: the band takes the
-- bottom of the glass and the system answers with `on_resize`, which is the handler that is defined just above
-- (docs/30, docs/90).
if first_build and page_now == 'chat' and box ~= nil then
  ui.focus(box)
  local kb = ui.keyboard()
  if kb ~= nil then
    kb.target = box
    kb:show('alpha')
  end
end
first_build = false

function on_pause()
  save_current()
  save_status()
  save_state()
end
function on_save()
  save_current()
  save_status()
  save_state()
end
function on_close()
  save_current()
  save_status()
  save_state()
  give_back()
end

while true do
  if asked ~= nil then
    local what = asked
    asked = nil
    do_what(what)
  end
  -- **The card the field of the top asks for opens at the turn of the page** (docs/30): the system writes the field after
  -- the hook, and a card placed inside the hook stays below the field's row.
  if wanted ~= nil then
    local doing = wanted
    wanted = nil
    sys.delay(300):await()
    doing()
  end
  -- **The finger walks the conversation** (26/12/2026): a drag over the canvas of the bubbles moves the window, and a
  -- gesture never reaches a control — it is read here (docs/30, docs/90).
  local gesture = touch.gesture()
  while gesture do
    if gesture.kind == 'drag' and log_view ~= nil and page_now == 'chat' then
      local dy = gesture.dy or 0
      if dy <= -20 or dy >= 20 then scroll_log(-dy) end
    end
    gesture = touch.gesture()
  end
  -- **The microphone is read in every turn of the page**: what has been said since the last one, and at the ceiling the
  -- recording closes itself and goes to the service — so a person who forgets the key does not record for ever
  -- (docs/30, docs/86).
  if recording and mic ~= nil and mic.pump ~= nil then
    if mic.pump() >= kRecordMs then
      recording = false
      transcribe(mic.stop())
    end
  end
  sys.delay(50):await()
end
