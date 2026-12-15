--[[
Moonlight Installer :: store.lua — **the repository side** (0.200.0).

The shop has two sides and this is the one that speaks to github.com: the list of apps of
`lunokjod/lunokOS/apps`, the `manifest.json` of each one, the icon each manifest names, and the files an install
downloads. **It repeats what the `repo` command does** —the owner: *«Look at the "repo" command, we have to do the same
functions»*— with the doors an app has: `http.download` for the pages that are big and `http.get` for the small ones,
`fs` for its own ground, and the same order of steps: the listing is a download, every file of an app is a download,
and an app is in place only when the last of its files is (docs/30, docs/40, docs/70).

**Nothing here paints anything and nothing here awaits on its own**: every function that talks to the network is a
coroutine that the app's loop drives, and it says what it is doing through the `say` it is given, because a page that
takes a minute without a word is a page that looks dead (docs/30, docs/85).
]]

local json = require('json')

local M = {}

M.owner = 'lunokjod/lunokOS'
M.branch = 'main'
M.timeout = 20000

-- **The three folders of the cache, all inside the app's corner**: the index (one line per app, what the list wants
-- without opening anything), the whole manifests (what the details page wants) and the icons. Nothing that is downloaded is
-- downloaded again while the cache is there; the `Refresh` empties it and fills it again.
function M.index_path() return fs.data('repo/index.txt') end
function M.list_path() return fs.data('repo/listing.json') end
function M.manifest_path(id) return fs.data('repo/m/' .. id .. '.json') end
function M.icon_path(id) return fs.data('repo/i/' .. id .. '.png') end
--[[
**WHERE THE APPS REALLY LIVE** (0.200.0, and it had to be seen on the glass): the `/apps` of the tree is a **door** and not a
folder —`vfs::resolve` answers a name of it with the disk that already has that name, the flash first and the card after—, so
a folder that does not exist yet is a name nobody answers: `http.download` into `/apps/.moonlight/…` settles with
`E_UNAVAIL`, which is exactly what the log said (`a file of the app did not come: banner.lua (E_UNAVAIL)`).

The shell's `repo install` writes on the volume itself (`/sd/apps/.<id>.install`) and takes the name with a rename, and the
shop does the same: the disk where the apps live is what `sys.settings().unit` says, and the one that has the folder is the
one the door would answer from (docs/30, docs/70).
]]
local function apps_root()
  local unit = ''
  local settings = sys.settings()
  if type(settings) == 'table' and type(settings.unit) == 'string' then unit = settings.unit end
  local order
  if unit == 'sd' then
    order = { '/sd/apps', '/littlefs/apps' }
  elseif unit == 'littlefs' then
    order = { '/littlefs/apps', '/sd/apps' }
  else
    order = { '/littlefs/apps', '/sd/apps' }
  end
  for _, one in ipairs(order) do
    if fs.stat(one) ~= nil then return one end
  end
  return '/apps'      -- a board that says nothing keeps the door and whatever is there
end

function M.apps_root() return apps_root() end
function M.work_path(id) return apps_root() .. '/.moonlight/' .. id end

-- The corner of the app is already there (`fs.data()`), but the three folders of the cache are not, and a write into a folder
-- that is not there is not done (docs/70). All three are asked for every time: repeating it costs less than guessing which is missing.
function M.make_room()
  fs.mkdir(fs.data('repo'))
  fs.mkdir(fs.data('repo/m'))
  fs.mkdir(fs.data('repo/i'))
  return true
end

function M.list_url()
  return string.format('https://api.github.com/repos/%s/contents/apps?ref=%s', M.owner, M.branch)
end

-- **The index of the repository, which is one download and not forty** (1.0.6): the listing of the API gives the names of the folders and
-- nothing more, so knowing whether an app runs on this board would ask for forty manifests. The repository publishes `apps/index.txt`
-- —one line per app with the boards, the hardware and the tables—, and with that the shop can choose before downloading anything (docs/40, docs/41).
function M.index_url()
  return string.format('https://raw.githubusercontent.com/%s/%s/apps/index.txt', M.owner, M.branch)
end

function M.index_path() return fs.data('repo/index.txt') end

-- **The index, read and judged by the system**: `apps.judge_fields` is the same question the kernel asks for an app on the disk, so
-- the list and the card cannot say different things. What it returns is `id -> true` for the ones that run here, and the ones that do not
-- run are not there —which is what sifting means— (docs/30, docs/40, docs/41).
function M.compatible(say)
  if apps == nil or apps.judge_fields == nil then return nil end
  M.make_room()
  local into = M.index_path()
  fs.remove(into)
  local ok, answer = pcall(function() return http.download(M.index_url(), into, M.timeout):await() end)
  if not ok then return nil end
  local status = (type(answer) == 'table') and (answer.status or 0) or 0
  if status ~= 200 or fs.stat(into) == nil then return nil end
  local text = fs.read(into)
  if type(text) ~= 'string' or text == '' then return nil end
  local here, total = {}, 0
  for line in text:gmatch('[^\n]+') do
    local cells = {}
    for cell in line:gmatch('[^\t]*') do cells[#cells + 1] = cell end
    local id = cells[1]
    if id ~= nil and id ~= '' then
      total = total + 1
      local runs = apps.judge_fields(cells[4] or '', cells[5] or '', cells[6] or '')
      if runs then here[id] = true end
    end
  end
  if say ~= nil then say(string.format('%d of %d app(s) of the repository run here', M.count(here), total)) end
  return here
end

function M.count(one)
  local n = 0
  for _ in pairs(one or {}) do n = n + 1 end
  return n
end

local function raw_app(id)
  return string.format('https://raw.githubusercontent.com/%s/%s/apps/%s/', M.owner, M.branch, id)
end

local function api_app(id, inside)
  if inside == nil or inside == '' then
    return string.format('https://api.github.com/repos/%s/contents/apps/%s?ref=%s', M.owner, id, M.branch)
  end
  return string.format('https://api.github.com/repos/%s/contents/apps/%s/%s?ref=%s', M.owner, id, inside, M.branch)
end

-- ---------------------------------------------------------------- the versions

--[[
**TWO VERSIONS ARE COMPARED NUMBER BY NUMBER AND NOT AS STRINGS** (0.200.0): `"1.10.0"` is newer than `"1.9.0"` and a
comparison of texts would say the opposite. What is not a number counts as a zero, and what is left over wins if all that is
before it is equal (`1.2` and `1.2.0` are the same, and `1.2.1` is newer than both).
]]
function M.compare(a, b)
  local left, right = tostring(a or ''), tostring(b or '')
  if left == right then return 0 end
  local i, j = 1, 1
  while i <= #left or j <= #right do
    local x = left:sub(i):match('^(%d*)')
    local y = right:sub(j):match('^(%d*)')
    local nx = tonumber(x) or 0
    local ny = tonumber(y) or 0
    if nx ~= ny then return (nx < ny) and -1 or 1 end
    if x == '' and y == '' then break end
    i = i + #x
    if i <= #left and left:sub(i, i) == '.' then i = i + 1 end
    j = j + #y
    if j <= #right and right:sub(j, j) == '.' then j = j + 1 end
    if x == '' and y == '' then break end
  end
  return 0
end

-- ---------------------------------------------------------------- the text of the repository

--[[
**A MANIFEST IS UTF-8 AND THE FACE OF THE SYSTEM IS LATIN-1** (0.200.0, and it was seen on the glass): the card of `about` said
`Back â€”or a pinch, or three pressesâ€”` because the manifest's description is the JSON `\u2014` —an em dash in three
UTF-8 bytes— and the face draws bytes. So the store folds what it can back to Latin-1 (`C2`/`C3` plus one byte is one
Latin-1 byte: `·` is `C2 B7` in UTF-8 and `B7` on the glass), turns the punctuation a manifest really uses into ASCII,
and drops the rest instead of drawing three boxes (docs/30, docs/45).
]]
local kPunctuation = {
  ['\226\128\148'] = '--',  -- — em dash
  ['\226\128\147'] = '-',   -- – en dash
  ['\226\128\166'] = '...', -- … ellipsis
  ['\226\128\152'] = "'",   -- ‘
  ['\226\128\153'] = "'",   -- ’
  ['\226\128\156'] = '"',   -- “
  ['\226\128\157'] = '"',   -- ”
  ['\226\128\162'] = '*',   -- •
  ['\226\134\146'] = '->',  -- →
}

function M.plain(text)
  local said = tostring(text or '')
  for from, into in pairs(kPunctuation) do said = said:gsub(from, into) end
  said = said:gsub('\195([\128-\191])', function(c) return string.char(c:byte() + 64) end)
  said = said:gsub('\194([\128-\191])', function(c) return c end)
  said = said:gsub('[\224-\247][\128-\191][\128-\191][\128-\191]?', '')
  return said
end

-- ---------------------------------------------------------------- the index of the cache

-- One line per app and a tab between the four fields: `id`, `version`, `icon` and `title`. The title is cleaned of
-- tabs and of line breaks because one line is one app (docs/70).
local function clean(text)
  local said = tostring(text or ''):gsub('[\t\r\n]', ' ')
  return said
end

function M.load_index()
  local rows = {}
  local text = fs.read(M.index_path())
  if type(text) ~= 'string' then return rows end
  for line in text:gmatch('[^\r\n]+') do
    local id, version, icon, title = line:match('^([^\t]+)\t([^\t]*)\t([^\t]*)\t(.*)$')
    if id ~= nil and id ~= '' then
      rows[#rows + 1] = { id = id, version = version or '', icon = icon or '', title = title or id }
    end
  end
  table.sort(rows, function(a, b) return string.lower(a.id) < string.lower(b.id) end)
  return rows
end

function M.save_index(rows)
  M.make_room()
  local lines = {}
  for _, one in ipairs(rows) do
    lines[#lines + 1] = table.concat({ one.id, clean(one.version), clean(one.icon), clean(one.title) }, '\t')
  end
  return fs.write(M.index_path(), table.concat(lines, '\n') .. '\n') ~= nil
end

-- **The whole manifest is kept too**: the details page wants the description and the boards, and asking for it again to
-- show a card would be one download for every touch (docs/70).
function M.cached_manifest(id)
  local text = fs.read(M.manifest_path(id))
  if type(text) ~= 'string' then return nil end
  local data = json.decode(text)
  if type(data) ~= 'table' then return nil end
  return data
end

function M.forget_all()
  local folder = fs.list(fs.data('repo'))
  for _, one in ipairs(folder or {}) do
    local path = fs.data('repo/' .. one.name)
    if one.type == 'dir' then
      for _, inside in ipairs(fs.list(path) or {}) do fs.remove(path .. '/' .. inside.name) end
    end
    fs.remove(path)
  end
  return true
end

-- ---------------------------------------------------------------- the listing

--[[
**THE LIST OF FOLDERS, WITHOUT KEEPING IT IN MEMORY** (0.200.0): the answer of the contents API is thirty-one
kilobytes for forty apps, and a Lua string of thirty-one kilobytes next to the table of it is memory this board counts.
So the page goes to a file (`http.download` writes it as it arrives, docs/75) and the names are **scanned in pieces**: the
path of a folder is `"path": "apps/<id>"` —with the space of a pretty-printed page, which is how github answers— and a
name with a dot in it is a file and not an app.
]]
function M.list_ids(say)
  M.make_room()
  local path = M.list_path()
  fs.remove(path)
  local ok, answer = pcall(function() return http.download(M.list_url(), path, M.timeout):await() end)
  if not ok then return nil, tostring((type(answer) == 'table') and answer.code or answer) end
  local status = (type(answer) == 'table') and (answer.status or 0) or 0
  if status ~= 200 then return nil, string.format('HTTP %d', status) end
  local info = fs.stat(path)
  if info == nil or (info.size or 0) == 0 then return nil, 'the listing came empty' end

  local ids, seen = {}, {}
  local chunk = 2048
  local at, carry = 0, ''
  while at < info.size do
    local piece = fs.read_at(path, at, chunk)
    if type(piece) ~= 'string' or piece == '' then break end
    local text = carry .. piece
    for id in text:gmatch('"path"%s*:%s*"apps/([%w%-_%.]+)"') do
      if not id:find('%.') and not seen[id] then
        seen[id] = true
        ids[#ids + 1] = id
      end
    end
    carry = text:sub(-48)
    at = at + chunk
  end
  if say ~= nil then say(string.format('%d app(s) in the repository', #ids)) end
  return ids
end

-- ---------------------------------------------------------------- a manifest and an icon

-- **The manifest goes to the cache and is read from there** (0.200.0): a page of two kilobytes would fit in the heap, but the file is
-- the cache and the cache is the file —one download, no copy, and the second visit to a shop that has been visited
-- before costs nothing (docs/70, docs/75).
function M.fetch_manifest(id)
  M.make_room()
  local into = M.manifest_path(id)
  fs.remove(into)
  local ok, answer = pcall(function() return http.download(raw_app(id) .. 'manifest.json', into, M.timeout):await() end)
  if not ok then return nil, tostring((type(answer) == 'table') and answer.code or answer) end
  local status = (type(answer) == 'table') and (answer.status or 0) or 0
  if status ~= 200 then fs.remove(into) return nil, string.format('HTTP %d', status) end
  local text = fs.read(into)
  if type(text) ~= 'string' then return nil, 'the manifest did not arrive' end
  local data = json.decode(text)
  if type(data) ~= 'table' then fs.remove(into) return nil, 'the manifest cannot be read' end
  if data.title == nil then fs.remove(into) return nil, 'the manifest has no title' end
  return data
end

function M.fetch_icon(id, icon)
  if icon == nil or icon == '' then return false end
  M.make_room()
  local into = M.icon_path(id)
  fs.remove(into)
  local ok, answer = pcall(function() return http.download(raw_app(id) .. icon, into, M.timeout):await() end)
  if not ok then return false end
  return (type(answer) == 'table') and ((answer.status or 0) == 200) and ((answer.bytes or 0) > 0)
end

-- ---------------------------------------------------------------- the folders of an app

-- A folder of the repository, with the path it gets inside the app: what the contents listing says, which is the same
-- thing `repo install` walks (docs/30). **The answer goes to a file and is read from there**: a folder of twenty files
-- is five kilobytes and what is not done is reserving sixteen just in case (docs/75).
local function a_folder(id, inside)
  local into = fs.data('repo/ask.json')
  fs.remove(into)
  local ok, answer = pcall(function() return http.download(api_app(id, inside), into, M.timeout):await() end)
  if not ok then return nil, tostring((type(answer) == 'table') and answer.code or answer) end
  local status = (type(answer) == 'table') and (answer.status or 0) or 0
  if status ~= 200 then fs.remove(into) return nil, string.format('HTTP %d', status) end
  local entries = json.decode(fs.read(into) or '')
  if type(entries) ~= 'table' then return nil, 'that folder cannot be read' end
  local out = {}
  local prefix = 'apps/' .. id .. '/'
  for _, one in ipairs(entries) do
    if type(one) == 'table' and one.name ~= nil then
      local rel = tostring(one.path or '')
      if rel:sub(1, #prefix) == prefix then rel = rel:sub(#prefix + 1) end
      out[#out + 1] = {
        name = one.name,
        rel = rel,
        dir = (one.type == 'dir'),
        url = (one.download_url ~= nil) and tostring(one.download_url) or '',
        size = (type(one.size) == 'number') and one.size or 0,
      }
    end
  end
  return out
end

--[[
**AN APP ARRIVES WHOLE OR IT DOES NOT ARRIVE** (0.200.0, the same rule as `repo install`): every file goes into a work folder
under `/apps/.moonlight/<id>/` —which the launcher sees as a folder with no manifest and so as nothing—, and only when the
last of them is in does it take the app's name: the old folder goes and the work folder is renamed. A chain that dies
halfway leaves the app of before, untouched, and its folder of the work is thrown away (docs/30, docs/70).
]]
function M.install(id, say)
  if id == nil or id == '' then return false, 'which app?' end
  if id == 'moonlight' then return false, 'the shop does not overwrite itself while it runs' end
  --[[
  **THE CHAIN IS THE SYSTEM'S** (0.200.9, the owner: *«Is the repo command up to date and does it work like the Moonlight app? (the step of
  the download and the install, are they shared?)»*): `admin.install(id)` is exactly the chain of `repo install` —the listing of the API,
  the folders, the screenshots that are not part of the app, the work folder, the name taken in one go, the manifest that says that this
  is an app and the `.old` that brings back the one of before if the last step fails— and the page only waits for it, as it waits for a download. Two
  chains were two rules that could contradict each other: the prompt's did not ask for the manifest and this one did not bring back the app of before.

  The path below stays for a board with a kernel older than this app —a shop can be installed from the repository and
  start on a system of before— and it says the same thing the kernel would say (docs/30, docs/41).
  ]]
  if admin ~= nil and admin.install ~= nil then
    if say ~= nil then say('installing ' .. id) end
    local promise, refused = admin.install(id)
    if promise == nil then
      if type(refused) == 'table' then return false, tostring(refused.message or refused.code or 'refused') end
      return false, tostring(refused or 'refused')
    end
    local answered, answer = pcall(function() return promise:await() end)
    if not answered then
      if type(answer) == 'table' then return false, tostring(answer.message or answer.code or 'refused') end
      return false, tostring(answer)
    end
    if type(answer) ~= 'table' then return false, 'the system said nothing' end
    return true, nil, answer.files or 0, answer.folders or 0
  end
  local root = apps_root()
  local work = root .. '/.moonlight/' .. id
  local ok, why = pcall(function()
    fs.mkdir(root .. '/.moonlight')
    M.drop(work)
    fs.mkdir(work)
  end)
  if not ok then return false, 'the disk did not make room: ' .. tostring(why) end

  local files, folders = 0, 0

  --[[
  **A FILE THAT WAS THERE IS TAKEN OUT BEFORE DOWNLOADING IT** (0.200.0, and the owner allowed it: *«In case of installing or updating
  you have permission to erase preexisting files»*): a download that finds the name taken answers with a refusal and not with
  a page, and a folder of work left half done by an attempt of before is exactly a name taken —the first file that arrived
  and the second one, which never did—. What has to stay is what arrives now, and what was there before is worth nothing.

  **And when it fails it says why**: `HTTP 200, 0 B` and `HTTP 404, 0 B` are two very different things and the log of the board
  only had one of them, «a file of the app did not come», which does not say whether it is the network, the name or the disk (docs/30, docs/85).
  ]]
  local function save(url, into)
    if say ~= nil then say('...' .. into:match('([^/]+)$')) end
    fs.remove(into)
    local got, answer = pcall(function() return http.download(url, into, M.timeout):await() end)
    if not got then
      -- **A promise that breaks carries a table and not a sentence**: `tostring` of a table is `table: 0x…`, which says
      -- nothing, and what the door puts there is the code (`E_PERM`, `E_NOVOLUME`) and its message (docs/30).
      if type(answer) == 'table' then return false, tostring(answer.code or answer.message or 'refused') end
      return false, tostring(answer)
    end
    local status = (type(answer) == 'table') and (answer.status or 0) or 0
    local bytes = (type(answer) == 'table') and (answer.bytes or 0) or 0
    if status ~= 200 then return false, string.format('HTTP %d', status) end
    if bytes == 0 then return false, 'the file came empty' end
    return true
  end

  -- **The folders are walked to the bottom** (0.200.0): no app of the repository has more than one level of folder today, and an app
  -- that had two would install without the files of the second and nobody would see it until it started (docs/30).
  local function bring(inside)
    local listing, why_here = a_folder(id, inside)
    if listing == nil then return false, tostring(why_here) end
    for _, one in ipairs(listing) do
      -- **The screenshots are not downloaded** (0.200.5, the owner: *«The downloads of Moonlight have to ignore the directoy
      -- res/shoots of the apps (they are not downloaded nor counted for the size of the app)»*): `res/shots/` is the portrait of an app
      -- for whoever looks at it in the repository and not a part of the program; an install takes it whole or does not arrive, and nine
      -- megabytes of pictures inside an app of sixty kilobytes are not an app. The gallery asks the repository for them when somebody opens
      -- its page (docs/30, docs/41, docs/70).
      local is_shots = (one.rel == 'res/shots') or (one.rel == 'res/shoots')
      local is_decks = (one.rel == 'res/decks')
      if is_shots or is_decks then
        -- and nothing is done with this entry
      elseif one.dir then
        fs.mkdir(work .. '/' .. one.rel)
        folders = folders + 1
        local deeper, why_deeper = bring(one.rel)
        if not deeper then return false, why_deeper end
      elseif one.url ~= '' then
        local arrived, why_file = save(one.url, work .. '/' .. one.rel)
        if not arrived then
          return false, string.format('a file of the app did not come: %s (%s)', one.rel, tostring(why_file))
        end
        files = files + 1
      end
    end
    return true
  end

  local arrived, why_arrived = bring('')
  if not arrived then
    M.drop(work)
    return false, tostring(why_arrived)
  end

  if files == 0 then
    M.drop(work)
    return false, 'nothing came: is that an app of that repository?'
  end

  -- **And the manifest is what says that this is an app**: a folder of files with no manifest is a folder nobody can
  -- start, and this is the last door before it takes the name of an app (docs/30, docs/40).
  if fs.read(work .. '/manifest.json') == nil then
    M.drop(work)
    return false, 'the app came with no manifest.json'
  end

  -- **The name is taken in one go, as the kernel does** (0.200.9): the app of before goes to a `.old` and comes back if the last move
  -- fails, because an update that dies at the last step left the board without the old app and without the new one. It is the path below
  -- the door of the system and it says the same thing the door would say (docs/30, docs/70).
  local old = root .. '/.old'
  local had = fs.stat(root .. '/' .. id) ~= nil
  if had then
    M.drop(old)
    if not fs.rename(root .. '/' .. id, old) then
      M.drop(work)
      return false, 'the app of before could not be moved out of the way'
    end
  end
  local renamed, rename_why = fs.rename(work, root .. '/' .. id)
  if not renamed then
    if had then fs.rename(old, root .. '/' .. id) end
    M.drop(work)
    return false, 'the app could not be put in place: ' .. tostring(rename_why or 'the disk said no')
  end
  if had then M.drop(old) end
  return true, nil, files, folders
end

-- **A whole folder out**: the files first and then the folders, because a folder with things inside does not go
-- (docs/70). The `drop` of the kernel does the same since 0.189.157, and here it is done with what an app has.
--
-- **And the list of paths that can be emptied is short** (0.200.1): `drop` is the one function of this app that removes
-- files, and a path built from an empty name —`<root>/apps/` is the **door** and not a folder— would walk every app of the
-- board and empty them one by one (`/apps` answers nothing to `list` but the names a disk has, and each of those is a
-- folder). Only the work folder of an app and the folder of an app: `rest` is what is under the root of the apps.
local function droppable(path)
  if type(path) ~= 'string' then return false end
  local root = apps_root()
  if path:sub(1, #root + 1) ~= root .. '/' then return false end
  local rest = path:sub(#root + 2)
  return rest:match('^[%w%-_%.]+$') ~= nil or rest:match('^%.moonlight/[%w%-_%.]+$') ~= nil
end

local function empty(path)
  local entries = fs.list(path)
  if type(entries) ~= 'table' then return false end
  for _, one in ipairs(entries) do
    local into = path .. '/' .. one.name
    if one.type == 'dir' then
      empty(into)
    else
      fs.remove(into)
    end
  end
  return fs.remove(path) ~= nil
end

function M.drop(path)
  if not droppable(path) then return false end
  return empty(path)
end

--[[
**TAKING AN APP OUT IS THE WORK OF THE SYSTEM'S DOOR** (0.200.0): `admin.uninstall` takes the folder, the alarms the app
had left in the queue, its session cache and raises the generation of the list of apps —which is how the launcher
knows that its grid is of an app that is no longer there—, and the shop is an administrator app exactly for that. What
it does not touch is `/data/<id>` and `/cfg/<id>`, which are the person's (docs/30, docs/40, docs/70). The walk by hand stays for
the case of a board where the door is not there, and it says the same thing the door would say.
]]
function M.uninstall(id, say)
  if id == nil or id == '' then return false, 'which app?' end
  if id == 'moonlight' then return false, 'the shop does not take itself out' end
  if fs.stat('/apps/' .. id) == nil then return false, 'that app is not here' end
  if say ~= nil then say('taking ' .. id .. ' out') end
  if admin ~= nil and admin.uninstall ~= nil then
    local taken, why = admin.uninstall(id)
    if taken == nil then return false, tostring((why ~= nil and (why.message or why)) or 'the system said no') end
    -- **What it took away, said**: files, bytes, alarms and sessions are what the door returns and what a person wants
    -- to know when an app does not quite disappear (docs/30).
    return true, nil, taken
  end
  if not M.drop(apps_root() .. '/' .. id) then return false, 'the disk would not let go of a file of it' end
  return true
end

-- **How much an app takes and when it was published** (0.200.3, the owner: *«the size of the whole program is missing (Mb/Kb/b) and the date of
-- publication (ctime of the manifest.json file)»*): the folder of the app of this board walked once —the size a person sees is the
-- one the disk is spending, and not what a manifest promises— and the `mtime` of its `manifest.json`, which is the file the date
-- comes from. **A zero is not the first of January**: a memory that keeps no dates answers zero, and then there is no date to say
-- (docs/30, docs/70). An app that is not here has no size and no date, and that is what it returns: `nil`.
-- **And the folder is looked for where it is, not where it installs** (0.200.3, seen on the emulator: the card said `size: -`): `apps_root()`
-- answers the volume a **new** app goes to —the card first, then the flash— and on a board with a card that is not where the apps
-- are; a query that only reads has to ask the disk the app came from, which is what the door says of every name (docs/30, docs/70).
local function the_folder_of(id)
  local order = { '/littlefs/apps', '/sd/apps' }
  if apps_root() == '/sd/apps' then order = { '/sd/apps', '/littlefs/apps' } end
  for _, root in ipairs(order) do
    local path = root .. '/' .. id
    if type(fs.list(path)) == 'table' then return path end
  end
  return apps_root() .. '/' .. id
end

-- **The screenshots of an app** (0.200.5, the owner: *«open the gallery of screenshots. (Each app has its own)»*): the pictures of
-- `res/shots/` of the app **on this board**, in name order, which is the only place where they can be read without a download.
-- An app that brings none has none, and whoever asks says it with an empty table (docs/30, docs/70).
function M.shots(id)
  local found = {}
  if id == nil or id == '' then return found end
  -- **The two folders**: `res/shots` is the name of the manifest and `res/shoots` is where the real screenshots ended up, and a
  -- gallery that only looks at one of them is an empty gallery with the pictures at its edge (docs/30, docs/70).
  local names = {}
  for _, name in ipairs({ 'shots', 'shoots' }) do
    local entries = fs.list(the_folder_of(id) .. '/res/' .. name)
    if type(entries) == 'table' then
      for _, one in ipairs(entries) do
        if one.type ~= 'dir' and one.name:match('%.png$') then names[#names + 1] = name .. '/' .. one.name end
      end
    end
  end
  table.sort(names)
  for _, name in ipairs(names) do found[#found + 1] = the_folder_of(id) .. '/res/' .. name end
  return found
end

function M.footprint(id)
  if id == nil or id == '' then return nil end
  local root = the_folder_of(id)
  local bytes, files = 0, 0
  -- **The screenshots do not count either** (0.200.5, the owner: *«they are not downloaded nor counted for the size of the app»*): `size` is what
  -- the board spends on the app, and a folder of portraits that the install does not download is not part of it (docs/41).
  local function walk(path, name)
    local entries = fs.list(path)
    if type(entries) ~= 'table' then return end
    for _, one in ipairs(entries) do
      if one.type == 'dir' then
        if one.name ~= 'shots' and one.name ~= 'shoots' and one.name ~= 'decks' then
          walk(path .. '/' .. one.name, one.name)
        end
      else
        bytes = bytes + (tonumber(one.size) or 0)
        files = files + 1
      end
    end
  end
  walk(root, id)
  if files == 0 then return nil end
  local info = fs.stat(root .. '/manifest.json')
  local when = (info ~= nil and tonumber(info.mtime)) or 0
  if when < 0 then when = 0 end
  return { bytes = bytes, files = files, mtime = when }
end

-- **The screenshots the repository has** (0.200.5): `res/shots/` lives in the repository and does not travel to the board —neither in the image
-- nor with an install—, so the gallery has to ask for them when somebody wants them: the list is a folder of the API and each
-- picture is downloaded to the corner of this app the first time it is looked at (docs/30, docs/41, docs/70).
-- **And when the repository does not answer, it says so** (1.0.12): the gallery has to tell "this app brings no pictures" from "the repository
-- did not answer", which are two very different things to read on the glass. **A 404 is not a failure**: `res/shots/` is a
-- folder most apps do not have at all, and that is the empty gallery and not a broken one (docs/30, docs/41).
function M.repo_shots(id)
  local found = {}
  if id == nil or id == '' then return found, nil end
  local failed = nil
  for _, name in ipairs({ 'res/shots', 'res/shoots' }) do
    local listing, why = a_folder(id, name)
    if type(listing) == 'table' then
      for _, one in ipairs(listing) do
        if not one.dir and one.name:match('%.png$') and one.url ~= '' then
          found[#found + 1] = { name = (name .. '/' .. one.name):gsub('^res/', ''), url = one.url }
        end
      end
    elseif why ~= nil and why ~= 'HTTP 404' then
      failed = failed or why
    end
  end
  return found, failed
end

-- **The name in the cache is a number** (0.200.5): the name of a picture of the repository can go over the thirty-two characters a component
-- of this disk accepts —and a name that cannot be written is a screenshot that is never seen—, so what is kept is
-- `<n>.png`, where `n` is the place of the picture in the gallery: short, stable and with nothing to escape (docs/30, docs/70).
function M.shot_path(id, index)
  return fs.data('shots/' .. id .. '/' .. tostring(index) .. '.png')
end

-- **A picture of the repository on the disk of this board**, once: what it returns is the path or `nil` and the reason (docs/70).
function M.fetch_shot(id, index, url)
  if url == nil or url == '' then return nil, 'that picture has no address' end
  fs.mkdir(fs.data('shots'))
  fs.mkdir(fs.data('shots/' .. id))
  local into = M.shot_path(id, index)
  if fs.stat(into) ~= nil then return into end
  fs.remove(into)
  local ok, answer = pcall(function() return http.download(url, into, M.timeout):await() end)
  if not ok then
    if type(answer) == 'table' then return nil, tostring(answer.code or answer.message or 'refused') end
    return nil, tostring(answer)
  end
  local status = (type(answer) == 'table') and (answer.status or 0) or 0
  if status ~= 200 then return nil, string.format('HTTP %d', status) end
  if fs.stat(into) == nil then return nil, 'the picture did not stay' end
  return into
end

-- ---------------------------------------------------------------- who is here and who is not

-- What this board has installed, with the name and the version the manifest says: `apps.info` is the door of the system and no
-- manifest is read twice (docs/30).
function M.installed()
  local here = {}
  for _, id in ipairs(apps.list() or {}) do
    local info = apps.info(id)
    if info ~= nil then
      here[id] = { id = id, title = info.title or id, version = info.version or '',
                   icon = info.icon or '', works_here = info.works_here }
    end
  end
  return here
end

return M
