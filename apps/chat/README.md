# Chat

**A conversation with a language model of DeepSeek**: the conversation in bubbles, one box to write in and the row of
the top with the chats of the person.

## The page

- **The row of the top is the chat** (26/12/2026, the owner: *«un croquis "[+][________\/][s]"»*): a **`+`**
  (`icon = 'plus'`, no frame) that starts a clean conversation, **the name of the one that is open** —**the dropdown of
  the system**, a `ui.selector` (`label = 'Session'`, the options are the conversations kept on the disk and the clean chat
  that has no file yet is the «none» of the field, which is a state of its own)— and **the gear** (`icon = 'settings'`,
  no frame) that opens the settings. The three are nine millimetres high (docs/30, docs/93, docs/94).
- **What the field unfolds is a card of the app with two keys on every row** (26/12/2026, the owner: *«Haviem quedat que
  modificaves el desplegable de Sessions perqué inclogués a cada linia un botó de reanomenar i un d'esborrar (icones de
  llapis i paperera) "NOM SESSIO ACTUAL [Llapis] [escombraríes]" a cada linia del desplegable»*): the `ui.picker` of the
  system is a list of words and carries no key per row, so the card is ours —a `ui.canvas` with `modal = true`, which
  takes the finger and the dial while it is up, twelve pixels of air, the title, twelve more and a row of nine
  millimetres per session— with **the name as the door of the session**, a **pencil** and a **bin** at the right end of
  each row (docs/30, docs/90, docs/94). **A finger outside the card closes it** (26/12/2026, the owner: *«Si l' usuari
  toca fora del recuadre de la llista de sessions, es tanca el desplegable»*): the card says `focusable = true` so it is a
  stop of the walk —the rule of the cards of the system looks for the card among the stops— and its `on_cancel` drops it.
- **The conversation** is a `ui.canvas` of the room that is left: **one bubble per message** —a frame with round
  corners of ink, `round_fill` of two bars and four discs, which is the rounded box this system has no primitive for—
  with **the group being the mark and the bubble beside it**: the message of the person is tied to the right with the
  silhouette behind it and the answer of the model to the left with **the robot** in front of it, and the bubble hugs its
  words (26/12/2026, the owner: *«la icona del usuari ha d'anar a la dreta, rera la bombolla, no davant»*) (docs/45,
  docs/93, docs/94). **The answer is a robot and not a mobile** (27/12/2026, the owner: *«Canvia l'icona de l'LLM (un
  movil negre) per un de mes simpàtic»*): a phone said «the board you are holding answered», and `robot` is the machine on
  the other side (docs/45, docs/92). The marks are `res/person.png` and `res/robot.png`, which
  are copies of the system's marks **in the room of the app**: a page that names `/res/icons/<name>.png` names its own
  `res/icons/` and there is nothing there, and a canvas that cannot read the picture draws nothing and says nothing
  (docs/70). The canvas paints the bubbles that fall in its
  window and the finger that walks it reads `touch.gesture()`: a drag of twenty pixels or more moves the window, and a
  message that comes in sends it to the far end. **When the log fills the window it follows the far end by itself**
  (27/12/2026, the owner: *«Quan el log es va quedant sense espai has de fer scroll del xat per deixar espai a la
  seguent interacció. Si una bombolla toca el fons de la vista, ha de pujar tot el xat per poder-hi cabre»*): a flag
  says the window is tied to the far end, so a taller conversation or a shorter window —the band of the keyboard takes
  the bottom of the glass— moves the whole chat up and the last bubble never ends under the edge; a finger that walks
  it away unties it, and one that comes back to the far end ties it again. The words are broken at the last space that fits the room the mark
  leaves.
- **The box** of the message is a `ui.textbox` of one line with the band of the keyboard of the system; **a paper plane
  to the right** (`icon = 'send'`) is the key that sends it and **a microphone** (`icon = 'mic'`) is the key of the left,
  both with no frame either (`framed = false`). **The plane and not the arrow** (27/12/2026, the owner: *«La fletxa
  d'enviar es massa bàsica, jo preferiria un avió de paper»*): `paper-plane` of the clipart says «this goes out», which is
  what the key does, and the solid microphone beside it is the same weight (docs/45, docs/92). The three are nine millimetres high. **The microphone records and the
  service writes the words down** (27/12/2026, the owner: *«Capturar audio amb el botó del micròfon. Un cop tinguis
  l'audio (mono) l'envíes a deepseek … mira bé la documentació per no enviar mes dades de les necessaries per obtenir la
  transcripció»*): the first press opens the recorder of the phone, the second closes it and asks DeepSeek's speech
  service, and the words land in the box with the caret behind them, where a person looks before sending. **The request
  is `POST /v1/tools/asr` with `multipart/form-data` and the sound in the `file` field** —the address comes from the base
  of the settings: the scheme and the host of the URL, plus that path—, and **what travels is the least a transcription
  needs**: only as long as the person spoke, and **Ogg Opus** on a phone of Android 10 and on —`mic.sound()` and
  `mic.caps().format`, twenty-four kilobits a second, forty-five kilobytes for fifteen seconds, the container of a voice
  note of WhatsApp or Telegram— or a WAV of sixteen thousand hertz when the phone is older, which is the wideband a
  recogniser is tuned for: eight thousand was tried first and the owner heard badly, because the consonants live above
  four thousand hertz. There is no language parameter:
  the service detects it from the audio (docs/30, docs/86). **The ceiling of one recording is fifteen seconds** —the
  sound after it is not read and the recording closes itself in the loop of the page, so a key that is forgotten does not
  record for ever— and that is what the half megabyte of a POST of the phone carries. **The service lists no Catalan**,
  so a phrase said in Catalan comes back as the nearest language it knows (docs/30, docs/86). **The words turn to the
  glass once** (29/12/2026, found on the phone as *«surten ? als accents»*): the `\u00e9` of the JSON is one `0xE9`
  before it joins the box, and turning it again —a byte that is not UTF-8— made every accent a `?` (docs/30).

**The key of the send is the square of the stop while the model answers** (29/12/2026, the owner: *«afegeix un botó
d'stop per parar l' LLM»*): while the page waits for the service —a message of the chat, a round of the agent or a
transcription— the paper plane becomes `icon = 'stop'` (`U+F04D` of the clipart, the mark of `tools/iconart.py` that
the games share with the pause and the play) and a finger on it puts the flag of the stop. Every wait of the service is
`await_the_service()`, which turns the page in pieces of fifty milliseconds and looks at the flag, because an `:await()`
of the whole request holds the page still until its last byte; the stop ends the wait without a bubble —the line says
`stopped` and the console `chat: the model was stopped`—, the request of the service finishes on its own, and a message
sent before it ends is refused `E_BUSY` with that said. In the agent the stop breaks the rounds and brings lunokOS back
to the front with the system's `back`; the wait of `android_open` asks the flag between its turns of four hundred
milliseconds, so a stop during it ends the wait too (docs/30, docs/86, docs/90).
  **The app opens with the band of the keyboard already on the box** (`kb.target`
  and `kb:show('alpha')` over `ui.focus(box)`), because a page that is opened to write wants the caret in it.
- **What goes out is UTF-8** (27/12/2026, the owner: *«pots mirar el log ? peta al enviar»*): the text of the glass is
  one byte a character —`é` is 0xE9— and the service reads UTF-8 JSON, and the phone's Java aborts an app that hands it
  a string that is not UTF-8, so `from_the_glass` turns every letter back into the bytes it came from (the marks of
  Windows-1252 with them): the text of this app is glass everywhere and `as_utf8` does not guess the encoding by how it
  looks —a Latin-1 text whose bytes happen to be valid UTF-8 went out as it was and the service read a letter of nobody—
  (28/12/2026, docs/30, docs/86).
- **The text of the network is UTF-8 and the glass is one byte per character**: the model answers `é` as `\u00e9`
  (which the JSON decoder of the kernel turns into the two bytes `c3 a9`), and a sheet that paints bytes paints `Ã©`.
  `to_the_glass` converts what goes into the log —ASCII, Latin-1, and the quotes, the dashes, the ellipsis and the bullet
  of Windows-1252— and a character the face has no glyph for becomes `?` (docs/45).
- **The canvas of the conversation is given back with the rest of the page** (26/12/2026, the owner: *«La vista de
  Settings de Chat no neteja la vista abans de dibuixar els controls»*): it is a child of the view and it is not one of
  the keys of the list, so a page that only released the list left it alive —holding its buffer with the bubbles— and it
  went on being composed under the settings wherever no control covered it. `give_back` releases it, and the page that
  comes washes the paper and asks every control for its pixels again (docs/30, docs/90).
- **The three taps of the screen do not close the app** (`touch.triple_tap_close(false)`): the finger that walks the
  conversation and the one that closes the band of the keyboard are the same hand, and three taps in a row ended a
  message the person was writing (26/12/2026, the owner). The door is the one the games and the reader close (docs/30,
  docs/90).
- **The key of a clean conversation is a blank sheet** (`icon = 'sheet'`) and not a plus (27/12/2026, the owner:
  *«Canvia l'icona del "+" per una icona d'una fulla en blanc, fes una ullada a fontawesome»*): the `file` of the
  clipart —the page with the corner folded— says «a new conversation», where a cross next to the gear would say «close»
  (docs/45, docs/92). **And the sheet is white with black edges, and the gear is its contour too** (27/12/2026, the owner:
  *«La fulla negra que representa una nova conversa es massa fosca, pots fer-la blanca amb vores negres?»* and *«L'icona de
  settings es massa fosc»*): the two were solid blotches of ink on the paper of the page, and the same two glyphs are drawn
  as their contour —`file` of the regular family of the clipart and the solid `cog` hollowed to a band— (docs/45, docs/92).
- **The way back of the settings is a mark with no frame** (`framed = false`), as the sheet, the gear, the microphone and
  the arrow of the row of the message (docs/93, docs/94).
- **The controls of a page are made once and only placed and sized again** (26/12/2026): the band of the keyboard takes
  the bottom of the glass and the system says it with `on_resize`, and throwing the box away there would throw away the
  box that is being written into —its caret, its edit mode and the target of the band— (docs/30, docs/90). `on_resize`
  places what is there, washes the page and presents it; when the band goes the rows come back the same way.

## The conversations

**Every conversation is a document** in `fs.data('chats')`, one text file per chat (`<id>.txt`): the name on the first
line and a message per line —`u` for the person, `a` for the model and `t` for a step of a tool, a tab, and the words
with their returns escaped as `\n`— (docs/45, docs/70).
A conversation is written to its file as it grows, and one that was never written in is not a file yet: it is the clean
chat of the `+`, and it is remembered in the `status` session with its name. **The room of a conversation is 512
kilobytes of text** (27/12/2026, the owner: *«Amplia el tamany del buffer a 512kb»*): past that the oldest messages are
let go, the same list being what the log of the glass and the session that travels to the model are read from.

**The three doors of a row** are the name, the pencil and the bin:

| Key | What it does |
|---|---|
| the name of the session | writes the one that is on the glass and opens the chosen one, walked to its far end |
| `pencil` | opens the page of the **rename**: a box of one line with the name and the key `Keep`, with the band of the keyboard already on the box and its caret on the name; **the return of the band is `Keep` too** (`on_enter`), and the back key leaves it as it was |
| `trash` | asks with the card of the system (`ui.dialog`: `Delete` / `Keep`) and then erases the file |

**Erasing the conversation that is open** leaves a clean one in its place. The order of the list is the newest write
first.

**The marks** `plus`, `down`, `pencil` and `trash` are the clipart of the system (docs/45); the `+` is not the `play`
of the games because here it adds a conversation and does not start anything.

## The settings

Three fields, on a page of their own with the **back key of the system** at the top left (docs/93 §5):

| Field | What it is | By default |
|---|---|---|
| `URL` | the address of the service | `https://api.deepseek.com/chat/completions` |
| `API key` | the key of the account, **a password box** (`mask = true`: one dot per letter and the app reads the whole text) | empty |
| `Prompt` | the system prompt of every question | `You are a helpful assistant. Answer in one short paragraph.` |
| `Agent mode` | the switch of the agent (`ui.checkbox`, off by default) | off |
| `Agent tools` | the strip of switches, one per tool of the catalog (see below) | all on |

**The prompt is a box of several lines** (four rows at scale 4): the sentence a model is given is a paragraph and not a
line of a box of one, and the return of the keyboard makes a new line in it. The URL and the key stay a box of one line,
which is what they are — **a long press on any of them pastes the clipboard of the phone at the caret**, which is the
gesture the system gives every box of text on the board that is a phone (docs/94 §5).

They are written into `fs.data('settings')` (a JSON of `url`, `key`, `prompt`, `agent` and `off`) as they change: **they
are decisions of the person and not the shape of the view**, so they are not in the state (docs/45, docs/70).

## The agent mode

**With the switch on the model may load and call tools.** It is a decision of the person and it goes to `fs.data` with
the other settings (`"agent":1` or `0`; the `json` table of this system reads whole numbers, so a boolean is written as
one) (docs/45, docs/70).

**The service it speaks to is the Responses API** (`POST https://api.deepseek.com/responses`), with the model
`deepseek-flash` and `reasoning: {effort: "none"}` — the Chat Completions API has no deferred loading at all, and
`tool_search` only exists in the Responses format (docs/30, docs/50). The app derives the address from the `URL` of the
settings: `/chat/completions` at the end becomes `/responses`, and a URL that is already one is used as it is.

**The tool it is given is `tool_search` and one is enough** (26/12/2026, the owner: *«Per defecte, només hi ha una sola
tool exposada»*): the client executes the search, and what the model gets is the definition of the tools that answer the
query, in a `tool_search_output` item. The catalog has two groups: eight tools over the **folder of the agent** —
`fs.data('agent')`, that is `/data/chat/agent` inside the ground of the app— and eight over **the phone**, through the
accessibility service of Android (docs/30, docs/85):

| Tool | What it does |
|---|---|
| `list_files(path)` | the names of a folder of the agent |
| `read_file(path)` | the text of a file, up to 400 bytes |
| `write_file(path, text)` | writes a file and leaves out what it had |
| `append_file(path, text)` | adds text at the end of a file |
| `trunc_file(path)` | empties a file and keeps it |
| `remove_file(path)` | removes a file |
| `mkdir(path)` | makes a folder, with the folders on the way |
| `rmdir(path)` | removes a folder that is empty — a file, or a folder that still holds something, is refused |
| `android_caps()` | the state of the accessibility service: present, enabled, bound, tree, screenshot |
| `android_ask()` | opens the accessibility settings of Android where the person turns the service on |
| `android_apps(query)` | the apps of the phone, `package: name`, filtered by a query |
| `android_open(package)` | starts an app of the phone and waits for its window to be in front |
| `android_tree(max)` | the tree of controls of the window in front: id, class, words, actions and rectangle |
| `android_act(id, what, text)` | click, long_click, set_text, scroll_forward, scroll_backward or focus on a control |
| `android_global(what)` | back, home, recents or notifications of the system |
| `android_return()` | the system back until lunokOS is the window in front again |

**The phone the agent controls is Android itself** (27/12/2026): the manifest asks for `access` and `launcher` in
`permissions` and for `accessibility` and `launcher` in `needs`, so the tables of the phone exist in this app (`access`
and `launcher`, the same doors `phoneui` proves). **The tree is read only while lunokOS is behind**: with lunokOS in
front the window of Android is this very app and an `id` would be a control of Chat — which is why `android_tree` and
`android_act` refuse to work until `android_global('home')` or `android_open(package)` puts lunokOS behind, and why an
`id` is valid only for the walk of the moment: the model reads the tree again after every action. The loop and the HTTP
of the model keep running behind another app (docs/86), so the rounds go on while the phone's screen is the other app,
and `android_return` — or the end of the turn, which calls it — brings the conversation back to the front with the
system's `back`. **An app started from the background is refused by Android**, so `android_open` is called while
lunokOS is in front, and from the phone's home screen only the person can bring lunokOS back (docs/86). **The words of
`set_text` go through `to_the_glass`** because the model answers in UTF-8 and the glass of this board is Latin-1, and
the tree comes back as glass bytes that go out through `as_utf8` like every tool result (docs/30, docs/50, docs/85).
**The names of the apps come from Java in UTF-8** (`launcher.apps()`), so `android_apps` turns the label to the glass
and the query with it, so the search still meets the letters of the answer.

**The search looks at the keywords of the tools and not only at their name** (27/12/2026, the owner: *«L'LLM no troba
totes les tools, només read file i list files ????»*): the name and the description are in English and a question asked
in Catalan —«crear una carpeta»— only met `list_files` and `read_file`, so the model never saw `mkdir`. Every tool
carries a `keywords` line with the words of the three languages it is asked in, the best ones come first, and **the
whole catalog is the answer when no keyword is in the query** — a search that answers with nothing leaves the model
with nothing to call. **How many definitions travel is the room of the body** of the next round (`kPostCap`, half a
megabyte on the phone): they
are added in order until the next one would not fit, and the dialogue of before is what gives way when the search
brings many (`the_agent_frame` is the two ends of that body, counted where the search is answered).

**A tool loaded once in the turn is not loaded again** (29/12/2026, found on the phone as *«the server said 400: Tool
names must be unique»*): the client keeps the names it has already answered in a `tool_search_output` of the turn and a
second search —or a second round— answers only the new tools, empty when there are none, because the service refuses a
body that names the same tool twice (`docs/30`).

**The strip of the tools is the catalog of the agent, switch by switch** (28/12/2026, the owner: *«A l'app Chat vull una
tira de toggles amb cadascuna de les tools exposades al Agent. L'usuari pot desactivar-les (no surten a les cerques de
tools i no les poden cridar si estan desactivades per toggle)»*): under the switch of the agent there is one row per tool
—a toggle of nine millimetres, the name at scale 4 and what it does at scale 3— inside a `ui.list` of entries, because
eight rows of nine millimetres do not fit under the three boxes of the page: the list turns the pages and its foot says
which one (docs/30, docs/94). **A tool that is off is out of the catalog for the agent**: the search answers with the
tools that are on —an answer of tools that do not include it— and a `function_call` that names it is answered with
`refused: <name> is switched off` and nothing is done on the disk. The names of the ones that are off travel in the
settings as `"off":"remove_file,rmdir"`, empty when all of them are on, which is a decision of the person and not a
shape.

**A file the agent writes is in the letters of the pages** (28/12/2026, the owner: *«l'LLM de Chat ha escrit un document
usant les seves tool call. Al obrir-lo amb l'editor veig accents malament»*): the service answers in UTF-8 —an `é` is
`\u00e9` in its JSON, and the decoder of the kernel turns it into the two bytes `c3 a9`— and the pages of this system
write **Latin-1, one byte a letter**, so `write_file` and `append_file` pass the text through `to_the_glass` before the
disk sees it: the file holds `0xE9`, the editor opens it as it is, and a person reads `café` and not `cafÃ©`. The way
back is the same door: `read_file` gives the bytes of the page and the answer of the tool goes out through `as_utf8`, so
the service receives the two bytes of the letter it wrote (docs/30, docs/50, docs/70).

**The path is filtered before the disk sees it**: no leading slash, no `..` anywhere, no backslash, no empty or `.`
piece, nothing but letters, digits, dot, dash and slash, and the answer is built under the folder of the agent and
checked against it. The VFS refuses a write outside the ground of the app as well — an app writes in `/data/<id>/`,
`/cfg/<id>`, `/rtc`, `/fram` and nowhere else— so this is the door that says why and not the only one (docs/30, docs/70).

**What the answer holds is told apart by the `type` of each item of `output`**, never by the words of the text:
`tool_search_call` (the query), `function_call` (name and arguments) and a `message` with its `output_text`. The `json`
table of this system has no tree, so the items are cut out of the answer with the strings respected and read one by one
inside their own slice — `json.get_string` finds the first key of the text it is given, and `id` at the top of a response
is the response's and not the call's (docs/30). The `arguments` of a `function_call` is a string with the quotes
escaped; in a `tool_search_call` the doc shows it as an object, and both are read.

**Every round carries the whole `input`**, because the Responses API keeps nothing on the server, and the number of
rounds has an end (`kAgentRounds = 12`, enough to search a tool, read the tree of the phone, press it and come back): a
model that asks for a tool for ever is a page that dies. Each round is a
`http.post` with the tools in the body, which is why the room of the body of a POST is counted here (`kPostCap`):
**half a megabyte** —524 288 bytes, the `LUNOK_POST_CAP` the kernel, the emulator and the APK are built with for
the phone (27/12/2026, docs/30, docs/86). What the model sees is the prompt, **the dialogue of before**, the message of the moment and the
calls of that turn.

**The dialogue of before travels in every request** (27/12/2026, the owner: *«Fes que l' LLM obtingui la sessió per
poder continuar fent bé la feina. i poder seguir una conversa»*): DeepSeek is stateless in both formats —its guide of
*Multi-round Conversation* says the client concatenates the history, and the Responses API answers
`previous_response_id` is *not supported (stateless API)*—, so the words of the person and the answers of the model are
put in front of the turn of now, newest last, as far as the body of a POST allows (half a megabyte, docs/30,
docs/86). **The
steps of the tools do not travel**: a tool is loaded only where its `tool_search_output` is, and an answer of before
that names one is a call the service refuses — the file of the conversation keeps them with an `a` of their own
(`t`) so a page that comes back reads them as steps again—.

**The steps are on the glass**: `tool_search("…") -> list_files, read_file` and `write_file {"path":…}` with `-> wrote
4 bytes` come as bubbles of the model, so a person reads what the page did before it says a word. **And the console
says the same line with the arguments**: `chat: tool mkdir {"path":"d"} -> made the folder` (27/12/2026, the owner:
*«el log mes inútil que he vist... diu que l'han usat pero no diu quin directori ? xD»*) — a line that named the tool and
its answer left out the one thing a person reads a log for.

## What goes out to the model

`http.post(url, {body =, headers =, ms = 18000})` with the JSON of the request and the two headers an API asks for:

```json
{"model":"deepseek-chat","stream":false,
 "messages":[{"role":"system","content":"<prompt>"},{"role":"user","content":"<the message>"}]}
```

```
Authorization: Bearer <the key>
Content-Type: application/json
```

**The body is the prompt, the dialogue of before and the message of the moment**, and it is a POST of this system:
**half a megabyte** on the phone —`LUNOK_POST_CAP`— (27/12/2026, docs/30, docs/86). What is said before is cut to fit —the newest messages are the ones
that go in, and a message that does not fit leaves the ones before it out rather than half a word—; a request that
does not fit even with no history is refused with `E_TOOBIG` and nothing is sent. The conversation stays whole on the
glass, in the file of the chat and in the state: what is shortened is only the copy that travels.

## What can go wrong, and where it is said

| What happens | What the page says |
|---|---|
| There is no key | `Write the API key of the service in the settings first.` |
| The network is off or the radio refuses | `the request did not go: E_NORADIO` (its code) |
| The server answers another code | `the server said 401: <the message of the JSON>` |
| The answer is not a conversation | `the answer was not a conversation` |
| The microphone records nothing | `Nothing was recorded.` |
| The microphone is not allowed | `the microphone of the phone is not allowed: give it the permission` |
| The board has no microphone | `This board has no microphone.` |

Nothing of that is swallowed: the line is under the log and it also goes into the log itself, and the console says it.

## The state session

`sys.session('state', 4096)` under `kLayout = 'v6'`, and **only the shape of the view**: the page (`chat`, `settings`
or `rename`), the key that had the focus, how far the conversation was walked, the page of the strip of the tools,
whether the window is tied to the far end and what is written in the box (docs/30, docs/45).

**Which conversation is open is not a shape**: it is a document and it lives in a session of its own,
`sys.session('status', 256)`, with the id and the name inside — the same door the editor uses for the file it has open
(docs/30). The settings are in `fs.data` and not here either.

A page that renames does not survive a restart: the conversation comes back, because a page that asks for a name needs
to know which conversation it is renaming and that is not the shape of a view.

## Files

- `chat.lua`
- `android.lua`: the tools of the phone for the agent —the tree of the window in front of Android, its events and the
  way back— in a file of its own because `chat.lua` reached the ceiling of 98 304 B of an app file (docs/30, docs/46 D6)
- `text.lua`: `to_the_glass` and `as_utf8`, the two letters of this app, in a module for the same reason
- `res/`: `icon-source.png`, `icon.png`, `person.png` and `robot.png` (the two marks of a message, **copies of
  `data/res/icons/` with their ink stretched to level 0**: the file of the system carries the ink at level 4, which is
  what a key of the page maps to ink when it draws a mark, and a canvas that copies the file paints its grey)

## Boards

It is installed on `android-device` and asks for `display`, `microphone`, `accessibility` and `launcher` in `needs`,
and for `access`, `console`, `fs`, `http`, `json`, `launcher`, `mic`, `sys`, `touch` and `ui` in `permissions`
(27/12/2026, the owner: *«aquesta app es per android-device»*): **it is an app of the phone**. A conversation is kept
whole up to half a megabyte of text and a message of the model can be a paragraph of thousands of bytes —the answer of a
service arrives decoded in one string—, which is memory the boards of paper do not have; the phone is also the board
whose keyboard is the band of the system this page is written for.
