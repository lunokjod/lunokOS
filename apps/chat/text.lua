-- text: **the two letters of this app** (29/12/2026): UTF-8 of the service to the Latin-1 of the glass and back, in a
-- file of its own because `chat.lua` reached the ceiling of 98 304 B of an app file (docs/30, docs/46 D6).

local M = {}

-- **UTF-8 to the letters the face carries** (26/12/2026, the owner: *«Soluciona el problema de codificació UTF-8,
-- potser amb unaltre tipus de lletra?»*): the text of this system is one byte a character (docs/30) and a model answers
-- in UTF-8, so an `é` —two bytes— was drawn as two letters (`Ã©`). What has a byte of its own is translated to it —
-- Latin-1, and the marks of Windows-1252 that the system face carries (docs/92 §34)— and what has none —an emoji, the
-- alphabets of further away— is one `?` and not a pair of letters of rubbish.
local kTheMarks = {
  [0x2018] = 0x91, [0x2019] = 0x92, [0x201C] = 0x93, [0x201D] = 0x94,
  [0x2013] = 0x96, [0x2014] = 0x97, [0x2026] = 0x85, [0x2022] = 0x95,
}

function M.to_the_glass(text)
  local s = tostring(text or '')
  if not s:find('[\128-\255]') then return s end
  local out = {}
  local ok = pcall(function()
    for _, code in utf8.codes(s) do
      if code == 9 or code == 10 or code == 13 then
        out[#out + 1] = string.char(code)
      elseif code >= 32 and code < 127 then
        out[#out + 1] = string.char(code)
      elseif code >= 161 and code < 256 then
        out[#out + 1] = string.char(code)
      else
        local mark = kTheMarks[code]
        out[#out + 1] = (mark ~= nil) and string.char(mark) or '?'
      end
    end
  end)
  if not ok then return (s:gsub('[\128-\255]', '?')) end
  return table.concat(out)
end

-- **And the other way: what goes out to the service is UTF-8** (27/12/2026, the owner: *«pots mirar el log ? peta al
-- enviar»*): the text of the glass is one byte a character, the phone's Java takes a string of a page as Modified UTF-8
-- and **aborts the app** on a byte it cannot read —the `é` of a conversation is 0xE9—, and the service reads UTF-8
-- JSON. So every letter goes back to the bytes it came from, the marks of Windows-1252 with them: the text of this app
-- is glass everywhere —what the person writes, the prompt, the answers and the files of the agent— (docs/30, docs/50,
-- docs/85).
local kTheMarksBack = {}
for from, to in pairs(kTheMarks) do kTheMarksBack[to] = from end

function M.from_the_glass(text)
  local s = tostring(text or '')
  if not s:find('[\128-\255]') then return s end
  local out = {}
  for i = 1, #s do
    local b = s:byte(i)
    if b < 128 then
      out[#out + 1] = string.char(b)
    else
      out[#out + 1] = utf8.char(kTheMarksBack[b] or b)
    end
  end
  return table.concat(out)
end

-- **And no guess of the encoding by its looks** (28/12/2026): a text of the glass whose bytes happen to be valid
-- UTF-8 —an `é` followed by two letters of the marks— went out as it was and the service read a letter of nobody.
M.as_utf8 = M.from_the_glass


return M
