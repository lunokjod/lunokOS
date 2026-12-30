-- **The news of the valley**: what the people of the house know of the day, the road and the work in hand. It is
-- asked of any person (`Ask the news`) and every trade has its own talk, chosen by the number of the person, so the
-- same man tells the same news and two men of the same trade do not.

local kMissions = require('missions')
local kDiary = require('diary')
local kMinimap = require('minimap')

local M = {}

M.label = 'Ask the news'

local kSeason = { autumnus = 'autumn', hiems = 'winter', ver = 'spring', aestas = 'summer' }

local kDay = { 'the first day', 'the second day', 'the third day', 'the fourth day', 'the fifth day',
               'the sixth day', 'the seventh day' }

-- The talk of the road: what is said anywhere in the valley, without knowing who says it.
local kRoad = {
  'They say the north road is watched at night.',
  'The ford is low and the stones are showing.',
  'A cart went by at Prime and did not stop.',
  'The bridge is mended and the toll is doubled.',
  'Two pilgrims came up from the coast this morning.',
  'Folk say the deep wood keeps its own roads after dark.',
  'A knight passed with a broken shield and no name.',
  'The market was slow on Thursday and the merchants are cross.',
  'A shepherd swears there is a city under the mountain.',
  'The river is lower than any of us remember.',
  'There is a dog at the gate that knows every face.',
  'The abbey bell was heard across the valley at Compline.',
}

-- The talk of each trade: three pieces of news of its own, so a smith does not speak like a gardener.
local kTrade = {
  farmer = {
    'The wheat is in and the barley is nearly cut.',
    'The sheep came down early and nobody knows why.',
    'We are short of hands and the light is going.',
  },
  farmwoman = {
    'The harvest is in and the barn is full to the rafters.',
    'The beds by the wall have done better than the field.',
    'The loom is busy and the winter will be warm.',
  },
  gardener = {
    'The herbs have done well in the wet spring.',
    'The roses are cut and the house smells of them.',
    'The well is cold and clear, and that is one mercy.',
  },
  blacksmith = {
    'The forge is hot and the iron is good this week.',
    'The captain wants blades and will not wait.',
    'I need a boy to mind the coals and nobody comes.',
  },
  merchant = {
    'Salt is dear and the road makes it dearer.',
    'The fair sells by the hour and I have no glass.',
    'A man of the market has gone missing and his stall is open.',
  },
  carpenter = {
    'The abbey wants beams and the wood is still growing.',
    'There is a bridge plank that will not last the winter.',
    'A roof in the village leaks and nobody will climb it.',
  },
  tavern_keeper = {
    'The brew is short and the fair is on Thursday.',
    'A guest went grey by the fire and came back to life.',
    'The sign hangs by a thread and nobody can find us.',
  },
  monk = {
    'The vigil is kept by guesswork without a glass.',
    'A page is missing from the chronicle and it is not lost.',
    'The cellar is short of grain and the abbot says nothing.',
  },
  nobleman = {
    'The court sits and the fines are paid in loose coin.',
    'The count has sent for his steward twice this week.',
    'The vault is counted again and someone is counting short.',
  },
  town_guard = {
    'The gate is shut at night since the last moon.',
    'The watch has lanterns and wants another sword.',
    'Something came up from the catacombs and went back down.',
  },
  castle_knight = {
    'The captain has no blade to swear on, and no one says so.',
    'The guard walks the wall twice a night and once in the dark.',
    'The hall is quiet, and a quiet hall is never a good sign.',
  },
  prisoner = {
    'The gaoler comes at Vespers and not before.',
    'The bread is counted and the key is not.',
    'There is masonry loose behind the bench, and something behind it.',
  },
}

local kAlias = { monk_fat = 'monk', monk_old = 'monk' }

local function one_of(list, n)
  if list == nil or #list == 0 then return nil end
  local i = (tonumber(n) or 1) % #list
  return list[i + 1]
end

local function hour_word(ctx)
  local hour = (ctx ~= nil) and tonumber(ctx.hour) or nil
  if hour == nil and kDiary.mini ~= nil then hour = tonumber(kDiary.mini.hour) end
  return kMinimap.hours[hour or 1] or kMinimap.hours[1]
end

local function day_word()
  local day = tonumber(kDiary.day_now()) or 1
  return kDay[day] or ('day ' .. tostring(day))
end

local function season_word()
  local mini = kDiary.mini
  if mini == nil then return 'autumn' end
  return kSeason[kMinimap.season(mini)] or 'autumn'
end

local function trade_of(kind)
  local name = kAlias[kind] or kind
  return kTrade[name], name
end

local function work_line(kind, m)
  if m ~= nil and m.state == 'offered' then
    local giver = tostring(m.giver_kind or 'neighbour'):gsub('_', ' ')
    local where = tostring(m.giver_name or 'valley')
    return string.format('They say the %s of the %s wants a word.', giver, where)
  end
  if m ~= nil and m.state == 'given' then
    return string.format('The chest of the %s waits for its key.', tostring(m.target_name or 'hall'))
  end
  if m ~= nil and m.state == 'done' then
    return string.format('The chest of the %s is open, and it is talked of.', tostring(m.target_name or 'hall'))
  end
  local trade = trade_of(kind)
  return one_of(trade, 2) or 'Nothing is said of the work today.'
end

-- **The news a person has to give**: a first line of the day, the work in hand and the talk of the road, each one a
-- short branch with its way out, so the panel stays small and the conversation is not a wall of words.
function M.node(kind, ctx, pick)
  local m = kMissions.current()
  local hour = hour_word(ctx)
  local seed = (tonumber(pick) or 1) + (tonumber(kDiary.day_now()) or 1) * 17 + hour:len() * 131
  local trade = trade_of(kind)
  local lead
  local style = seed % 4
  if style == 0 then
    lead = string.format('It is %s of %s, and %s has struck.', day_word(), season_word(), hour)
  elseif style == 1 then
    lead = string.format('The bell has struck %s on %s of %s.', hour, day_word(), season_word())
  elseif style == 2 then
    lead = one_of(trade, seed) or 'Nothing is said today.'
  else
    lead = one_of(kRoad, seed) or 'Nothing is said today.'
  end
  local road = {
    text = one_of(kRoad, seed + 5) or 'The road is quiet.',
    options = {
      { label = 'Ask of the work', next = { text = work_line(kind, m), options = { { label = 'Farewell' } } } },
      { label = 'Farewell' },
    },
  }
  local work = {
    text = work_line(kind, m),
    options = {
      { label = 'Ask of the road', next = road },
      { label = 'Farewell' },
    },
  }
  return {
    text = lead,
    options = {
      { label = 'Ask of the work', next = work },
      { label = 'Ask of the road', next = road },
      { label = 'Farewell' },
    },
  }
end

return M
