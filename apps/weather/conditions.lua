--[[
weather: **the sky codes of OpenWeatherMap, kept here** (0.199.8, the owner: *«Keep the list of codes... I will go and find you
the icons»*, with https://openweathermap.org/api/weather-conditions#Weather-Condition-Codes-2 in hand).

The list is the one the service publishes and it is read **without a network**: every `weather[].id` that can arrive in a response, its
group —the `main` the service puts there—, the words the service itself uses for it, and **the icon it belongs to**.

The icons are **eighteen** —nine drawings and their night version— and they are **in the app's `res/`** with the name of the code: `01d.png`,
`01n.png`, `02d.png`, `02n.png`, `03d.png`, `03n.png`, `04d.png`, `04n.png`, `09d.png`, `09n.png`, `10d.png`, `10n.png`,
`11d.png`, `11n.png`, `13d.png`, `13n.png`, `50d.png` and `50n.png`. They are the service's (100 × 100, with alpha) and `file()` gives
the path `ui.image` wants. Nothing in this file draws anything yet: it says what a number means and which drawing it belongs to, and that is it.

**A code the table does not know is not an error**: the response always carries the `main`, the `description` and the `icon`, and the app says
the ones there are. This table is to be able to say the sky **without** depending on what the service has written.

| Code | Group | Words of the service | Icon |
|---|---|---|---|
| 200–232 | Thunderstorm | thunderstorm, with rain and drizzle of every kind | 11d |
| 300–321 | Drizzle | drizzle, from light to heavy, and its mixes with showers | 09d |
| 500–504 | Rain | light, moderate, heavy, very heavy i extreme rain | 10d |
| 511 | Rain | freezing rain | 13d |
| 520–531 | Rain | rain showers, from light to ragged | 09d |
| 600–622 | Snow | snow, sleet and its mixes with rain | 13d |
| 701–781 | Atmosphere | mist, smoke, haze, dust, fog, sand, ash, squalls i tornado | 50d |
| 800 | Clear | clear sky | 01d / 01n |
| 801–804 | Clouds | few, scattered, broken and overcast clouds | 02d / 03d / 04d |
]]

local M = {}

-- The code, the group, the service's words and the icon of the day. The night one is the same with `n` after it.
M.codes = {
  [200] = { 'Thunderstorm', 'thunderstorm with light rain', '11d' },
  [201] = { 'Thunderstorm', 'thunderstorm with rain', '11d' },
  [202] = { 'Thunderstorm', 'thunderstorm with heavy rain', '11d' },
  [210] = { 'Thunderstorm', 'light thunderstorm', '11d' },
  [211] = { 'Thunderstorm', 'thunderstorm', '11d' },
  [212] = { 'Thunderstorm', 'heavy thunderstorm', '11d' },
  [221] = { 'Thunderstorm', 'ragged thunderstorm', '11d' },
  [230] = { 'Thunderstorm', 'thunderstorm with light drizzle', '11d' },
  [231] = { 'Thunderstorm', 'thunderstorm with drizzle', '11d' },
  [232] = { 'Thunderstorm', 'thunderstorm with heavy drizzle', '11d' },

  [300] = { 'Drizzle', 'light intensity drizzle', '09d' },
  [301] = { 'Drizzle', 'drizzle', '09d' },
  [302] = { 'Drizzle', 'heavy intensity drizzle', '09d' },
  [310] = { 'Drizzle', 'light intensity drizzle rain', '09d' },
  [311] = { 'Drizzle', 'drizzle rain', '09d' },
  [312] = { 'Drizzle', 'heavy intensity drizzle rain', '09d' },
  [313] = { 'Drizzle', 'shower rain and drizzle', '09d' },
  [314] = { 'Drizzle', 'heavy shower rain and drizzle', '09d' },
  [321] = { 'Drizzle', 'shower drizzle', '09d' },

  [500] = { 'Rain', 'light rain', '10d' },
  [501] = { 'Rain', 'moderate rain', '10d' },
  [502] = { 'Rain', 'heavy intensity rain', '10d' },
  [503] = { 'Rain', 'very heavy rain', '10d' },
  [504] = { 'Rain', 'extreme rain', '10d' },
  [511] = { 'Rain', 'freezing rain', '13d' },
  [520] = { 'Rain', 'light intensity shower rain', '09d' },
  [521] = { 'Rain', 'shower rain', '09d' },
  [522] = { 'Rain', 'heavy intensity shower rain', '09d' },
  [531] = { 'Rain', 'ragged shower rain', '09d' },

  [600] = { 'Snow', 'light snow', '13d' },
  [601] = { 'Snow', 'snow', '13d' },
  [602] = { 'Snow', 'heavy snow', '13d' },
  [611] = { 'Snow', 'sleet', '13d' },
  [612] = { 'Snow', 'light shower sleet', '13d' },
  [613] = { 'Snow', 'shower sleet', '13d' },
  [615] = { 'Snow', 'light rain and snow', '13d' },
  [616] = { 'Snow', 'rain and snow', '13d' },
  [620] = { 'Snow', 'light shower snow', '13d' },
  [621] = { 'Snow', 'shower snow', '13d' },
  [622] = { 'Snow', 'heavy shower snow', '13d' },

  [701] = { 'Mist', 'mist', '50d' },
  [711] = { 'Smoke', 'smoke', '50d' },
  [721] = { 'Haze', 'haze', '50d' },
  [731] = { 'Dust', 'sand/dust whirls', '50d' },
  [741] = { 'Fog', 'fog', '50d' },
  [751] = { 'Sand', 'sand', '50d' },
  [761] = { 'Dust', 'dust', '50d' },
  [762] = { 'Ash', 'volcanic ash', '50d' },
  [771] = { 'Squall', 'squalls', '50d' },
  [781] = { 'Tornado', 'tornado', '50d' },

  [800] = { 'Clear', 'clear sky', '01d' },
  [801] = { 'Clouds', 'few clouds', '02d' },
  [802] = { 'Clouds', 'scattered clouds', '03d' },
  [803] = { 'Clouds', 'broken clouds', '04d' },
  [804] = { 'Clouds', 'overcast clouds', '04d' },
}

-- **The eighteen drawings and what they mean**, with the name of the file each one gets in the app's `res/`.
M.icons = {
  ['01d'] = 'clear sky', ['01n'] = 'clear sky',
  ['02d'] = 'few clouds', ['02n'] = 'few clouds',
  ['03d'] = 'scattered clouds', ['03n'] = 'scattered clouds',
  ['04d'] = 'broken clouds', ['04n'] = 'broken clouds',
  ['09d'] = 'shower rain', ['09n'] = 'shower rain',
  ['10d'] = 'rain', ['10n'] = 'rain',
  ['11d'] = 'thunderstorm', ['11n'] = 'thunderstorm',
  ['13d'] = 'snow', ['13n'] = 'snow',
  ['50d'] = 'mist', ['50n'] = 'mist',
}

-- The group of a code the table does not carry: the service's numbering is by hundreds and 80x is the cloud.
local Group = { [2] = 'Thunderstorm', [3] = 'Drizzle', [5] = 'Rain', [6] = 'Snow', [7] = 'Atmosphere',
                [8] = 'Clouds' }

-- The day or the night of an icon: `11d` at eleven in the morning and `11n` at eleven at night.
function M.at_night(icon)
  if icon == nil or #icon < 3 then return icon end
  return icon:sub(1, 2) .. 'n'
end

function M.at_day(icon)
  if icon == nil or #icon < 3 then return icon end
  return icon:sub(1, 2) .. 'd'
end

-- What is known about a code: the group, the words and the icon. `nil` only when the code is not even a number.
function M.of(id)
  local code = tonumber(id)
  if code == nil then return nil end
  local known = M.codes[code]
  if known ~= nil then
    return { main = known[1], description = known[2], icon = known[3] }
  end
  local group = Group[math.floor(code / 100)]
  if group == nil then return nil end
  return { main = group, description = nil, icon = nil }
end

-- The icon of a code set to the day or the night the response says (`sys.pod`, `d` or `n`).
function M.icon_of(id, pod)
  local what = M.of(id)
  if what == nil or what.icon == nil then return nil end
  if pod == 'n' then return M.at_night(what.icon) end
  return what.icon
end

-- **The path of the drawing**: an app's `res/` is `/apps/<id>/res/` and the manifest is public, so `ui.image` can
-- read it (docs/30, docs/70). The drawings are one hundred percent and with alpha: `ui.image` with a `mask` leaves the paper below.
M.folder = '/apps/weather/res/'

function M.file(icon)
  if icon == nil or icon == '' then return nil end
  return M.folder .. icon .. '.png'
end

return M
