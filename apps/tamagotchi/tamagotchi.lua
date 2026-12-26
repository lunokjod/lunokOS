-- tamagotchi: a virtual pet that lives on electronic ink.
--
-- The pet is data in fs.data and the real clock counts the time the board is off, so a pet
-- comes back as old as the time that has passed. Every minute while the app runs is simulated
-- by the monotonic clock; the state session keeps only the focused button.

if (touch.triple_tap_close ~= nil) then touch.triple_tap_close(false) end

local Margin = 28
local BtnH = 83
local BtnGap = 8
local FileName = 'pet.txt'
local kSpeedFile = '/cfg/tamagotchi.txt'
local kSpeedMin, kSpeedMax, kSpeedStep = 25, 400, 25
local kGearW, kGearH = 84, 63
local kHeadX, kHeadY, kHeadKey = 16, 12, 84
local kSettingsSliderH = 64
local kVariants = { 'brotet', 'bruc', 'gota', 'mussoli', 'pip', 'rinxol', 'taca' }
local kCreatureNames = {
  brotet = 'Brotet', bruc = 'Bruc', gota = 'Gota', mussoli = 'Mussoli',
  pip = 'Pip', rinxol = 'Rinxol', taca = 'Taca',
}
local kDna = {
  'longevity', 'appetite', 'thirst', 'tiredness', 'sleep', 'odor',
  'sociability', 'digestion', 'immunity', 'talent', 'playfulness', 'boldness',
}
local kDnaLabels = {
  longevity = 'Longevity', appetite = 'Appetite', thirst = 'Thirst',
  tiredness = 'Tiredness', sleep = 'Sleep', odor = 'Odor',
  sociability = 'Sociability', digestion = 'Digestion', immunity = 'Immunity',
  talent = 'Talent', playfulness = 'Playfulness', boldness = 'Boldness',
}

-- Short timings while the game is being debugged.
local kEggMinutes = 1
local kBabyMinutes = 2
local kChildMinutes = 5
local kElderMinutes = 10
local kMemorialMinutes = 1
local kMaxOfflineMinutes = 7 * 24 * 60

local kPageMode = 'gld16'
local kAnimMode = 'gld16'
local kAnimPauseMs = 120

local function scale_for(line_px)
  local step = ui.line_height(1)
  if step <= 0 then step = 1 end

  return math.max(1, math.min(16, math.floor(line_px / step + 0.5)))
end

local kSmall = scale_for(33)
local kBody = scale_for(43)
local kMarkScale = 5

local Actions = {
  { id = 'feed', title = 'Feed', icon = 1 },
  { id = 'drink', title = 'Drink', icon = 2 },
  { id = 'play', title = 'Play', icon = 3 },
  { id = 'pet', title = 'Pet', icon = 4 },
  { id = 'bath', title = 'Bath', icon = 5 },
  { id = 'clean', title = 'Clean', icon = 6 },
  { id = 'toilet', title = 'Potty', icon = 7 },
  { id = 'medicine', title = 'Meds', icon = 8 },
  { id = 'train', title = 'Train', icon = 9 },
  { id = 'game', title = 'Game', icon = 11 },
  { id = 'sleep', title = 'Sleep', icon = 12 },
}

local kWakeIcon = 14
local kEggIcon = 15
local sleep_index = 1
for i = 1, #Actions do
  if Actions[i].id == 'sleep' then sleep_index = i end
end

local icons, icons_why = ui.load_font('/res/icons.ttf')
if icons == nil then
  local said = (type(icons_why) == 'table') and (icons_why.code or icons_why.message) or icons_why
  console.print('tamagotchi: /res/icons.ttf: ' .. tostring(said))
end

local Bars = {
  { key = 'fullness', label = 'Food' },
  { key = 'water', label = 'Water' },
  { key = 'energy', label = 'Power' },
  { key = 'hygiene', label = 'Clean' },
  { key = 'happiness', label = 'Joy' },
  { key = 'health', label = 'Life' },
  { key = 'toilet', label = 'Poo' },
  { key = 'skill', label = 'Skill' },
}

local pet = nil
local state = nil
local focused_name = 'feed'
local controls_mode = nil
local state_dirty = false
local help = ''
local wanted_action = nil
local wanted_new = false
local wanted_page = nil
local page = 'main'
local return_focus = nil
local time_speed = 100

local W, H = 0, 0
local lineB, lineS, rowH, barH = 0, 0, 0, 0
local colW, colGap, barsY = 0, 0, 0
local barLabelW, barW = 0, 0
local headerY, gearX, gearY = 0, 0, 0
local petCX, petCY, petR, petX, petY, petSide = 0, 0, 0, 0, 0, 0
local footerY = 0
local controlsTop = 0
local btnW = 0
local btnX, btnY = {}, {}
local newX, newY, newW, newH = 0, 0, 0, 0
local settingsNewY, settingsSliderY, settingsLabelY = 0, 0, 0
local settingsDnaY, settingsRowH, settingsDnaScale, settingsDnaLine = 0, 0, 0, 0
local action_btn = {}
local the_new = nil
local gear_btn = nil
local settings_back = nil
local settings_new = nil
local settings_speed = nil

local function clamp(v)
  if v < 0 then return 0 end
  if v > 100 then return 100 end
  return v
end

local function clamp01(v)
  if v < 0 then return 0 end
  if v > 1 then return 1 end
  return v
end

local function clamp_speed(v)
  v = math.floor(tonumber(v) or 100)
  v = math.floor((v + kSpeedStep / 2) / kSpeedStep) * kSpeedStep
  if v < kSpeedMin then v = kSpeedMin end
  if v > kSpeedMax then v = kSpeedMax end
  return v
end

local function read_speed()
  local text = fs.read(kSpeedFile)
  if text == nil then return end
  local v = tonumber(text:match('speed=(%d+)'))
  if v ~= nil then time_speed = clamp_speed(v) end
end

local function save_speed()
  local written, why = fs.write(kSpeedFile, 'speed=' .. tostring(time_speed) .. '\n')
  if written == nil then
    local said = (type(why) == 'table') and (why.code or why.message) or why
    console.print('[tamagotchi] could not save the speed: ' .. tostring(said))
  end
end

local function time_scale()
  return time_speed / 100
end

local function known_variant(name)
  for i = 1, #kVariants do
    if kVariants[i] == name then return name end
  end
  return nil
end

local function pick_variant(avoid)
  if #kVariants <= 1 then return kVariants[1] end
  local choices = {}
  for i = 1, #kVariants do
    if kVariants[i] ~= avoid then choices[#choices + 1] = kVariants[i] end
  end
  return choices[math.random(1, #choices)]
end

local function new_dna()
  local dna = {}
  for i = 1, #kDna do
    dna[kDna[i]] = math.random(10, 90) / 100
  end
  return dna
end

local function dna_of(key)
  local v = pet and pet.dna and pet.dna[key]
  if type(v) ~= 'number' then return 0.5 end
  return clamp01(v)
end

local function gene(key, low, high)
  return low + (high - low) * dna_of(key)
end

local function stage_limit(base)
  return math.max(1, math.floor(base * (0.75 + 0.5 * dna_of('longevity')) + 0.5))
end

local function now_epoch()
  if (time == nil) or (time.now == nil) then return 0 end
  local now = time.now()
  if (type(now) ~= 'number') or (now <= 0) then return 0 end
  return math.floor(now)
end

local function new_pet()
  local previous = pet and pet.variant
  pet = {
    variant = pick_variant(previous),
    dna = new_dna(),
    stage = 'egg',
    age = 0,
    fullness = 80,
    water = 80,
    energy = 80,
    hygiene = 80,
    happiness = 80,
    health = 100,
    toilet = 0,
    skill = 0,
    attention = 0,
    fear = false,
    poop = false,
    asleep = false,
    dead_age = 0,
    last = 0,
    message = '',
    reaction = '',
  }
  local now = now_epoch()
  if now > 0 then pet.last = now end
end

local function state_line()
  return string.format(
    '[tamagotchi] variant=%s stage=%s age=%d food=%.1f water=%.1f joy=%.1f power=%.1f clean=%.1f life=%.1f poo=%.1f skill=%.1f attention=%.1f fear=%d poop=%d asleep=%d dead=%d last=%d',
    pet.variant or kVariants[1], pet.stage, math.floor(pet.age), pet.fullness, pet.water, pet.happiness,
    pet.energy, pet.hygiene, pet.health, pet.toilet, pet.skill, pet.attention, pet.fear and 1 or 0,
    pet.poop and 1 or 0, pet.asleep and 1 or 0, math.floor(pet.dead_age or 0), math.floor(pet.last or 0))
end

local function live_minute()
  if pet == nil then return false end
  if pet.stage == 'dead' then
    if (pet.dead_age or 0) < kMemorialMinutes then
      pet.dead_age = (pet.dead_age or 0) + 1
      pet.message = ''
      return true
    end
    return false
  end

  if pet.stage == 'egg' then
    pet.reaction = ''
    pet.age = pet.age + 1
    if pet.age >= kEggMinutes then
      pet.stage = 'baby'
      pet.age = 0
      pet.fullness, pet.water, pet.energy, pet.hygiene, pet.happiness, pet.health = 80, 80, 80, 80, 80, 100
      pet.toilet, pet.skill, pet.attention = 0, 0, 0
      pet.fear, pet.poop, pet.asleep = false, false, false
      pet.message = 'It hatched!'
    else
      pet.message = ''
    end
    return true
  end

  local event = ''
  pet.reaction = ''
  pet.age = pet.age + 1
  if (pet.stage == 'baby') and (pet.age >= stage_limit(kBabyMinutes)) then
    pet.stage = 'child'
    event = 'It grew up!'
    pet.reaction = 'happy_arms_up'
  elseif (pet.stage == 'child') and (pet.age >= stage_limit(kChildMinutes)) then
    pet.stage = 'adult'
    event = 'It is all grown.'
    pet.reaction = 'happy_arms_up'
  end

  local asleep = pet.asleep
  local appetite = gene('appetite', 0.6, 1.4)
  local thirst = gene('thirst', 0.6, 1.4)
  local tiredness = gene('tiredness', 0.6, 1.4)
  local sleep_quality = gene('sleep', 0.6, 1.4)
  local odor = gene('odor', 0.6, 1.4)
  local social = gene('sociability', 0.6, 1.4)
  local digestion = gene('digestion', 0.6, 1.4)
  pet.fullness = clamp(pet.fullness - (asleep and 0.4 or 1.0) * appetite)
  pet.water = clamp(pet.water - (asleep and 0.5 or 1.2) * thirst)
  pet.energy = clamp(pet.energy + (asleep and 4.0 * sleep_quality or -0.8 * tiredness))
  pet.hygiene = clamp(pet.hygiene - (asleep and 0.2 or 0.6) * odor)
  pet.happiness = clamp(pet.happiness - (asleep and 0.2 or 0.7) * social)
  pet.toilet = clamp(pet.toilet + (asleep and 0.5 or 1.5) * digestion)
  pet.attention = clamp(pet.attention + (asleep and 0.3 or 1.2) * social)
  if pet.poop then
    pet.hygiene = clamp(pet.hygiene - 0.5 * odor)
    pet.happiness = clamp(pet.happiness - 0.2 * odor)
  end

  if asleep and (pet.energy >= 100) then
    pet.asleep = false
    event = 'It woke up.'
  end

  if pet.toilet >= 100 then
    pet.toilet = 0
    pet.poop = true
    pet.hygiene = clamp(pet.hygiene - 25)
    pet.happiness = clamp(pet.happiness - 10)
    event = 'It made a mess.'
  end

  local immune_loss = 1.4 - 0.8 * dna_of('immunity')
  local immune_gain = 0.5 + 1.0 * dna_of('immunity')
  local stressed = (pet.fullness <= 15) or (pet.water <= 15) or (pet.happiness <= 15)
      or (pet.hygiene <= 15)
  if stressed then
    pet.health = clamp(pet.health - 1.5 * immune_loss)
  elseif (not pet.asleep) and (pet.fullness >= 50) and (pet.water >= 50) and (pet.happiness >= 50)
      and (pet.hygiene >= 40) and (pet.energy >= 30) and (not pet.poop) then
    pet.health = clamp(pet.health + 0.5 * immune_gain)
  elseif pet.asleep and (pet.fullness >= 30) and (pet.water >= 30) and (pet.hygiene >= 30) then
    pet.health = clamp(pet.health + 0.5 * immune_gain)
  end

  if pet.health <= 0 then
    pet.health = 0
    pet.stage = 'dead'
    pet.asleep = false
    pet.dead_age = 0
    event = 'It is gone.'
  end

  pet.message = event
  return true
end

local function advance_minutes(n)
  local changed = false
  for _ = 1, n do
    if not live_minute() then break end
    changed = true
  end
  return changed
end

local function catch_up()
  local now = now_epoch()
  if now <= 0 then
    pet.last = 0
    return false
  end
  if pet.last <= 0 then
    pet.last = now
    return false
  end
  if now <= pet.last then
    pet.last = now
    return false
  end

  local scale = time_scale()
  local minutes = math.floor((now - pet.last) * scale / 60)
  if minutes <= 0 then return false end

  local capped = false
  if minutes > kMaxOfflineMinutes then
    minutes = kMaxOfflineMinutes
    capped = true
  end
  advance_minutes(minutes)
  if capped then
    pet.last = now
  else
    pet.last = pet.last + minutes * 60 / scale
  end
  return true
end

local function serialize_pet()
  local lines = {
    'v4',
    'variant=' .. (pet.variant or kVariants[1]),
    'stage=' .. pet.stage,
    'age=' .. tostring(math.floor(pet.age)),
    'fullness=' .. string.format('%.2f', pet.fullness),
    'water=' .. string.format('%.2f', pet.water),
    'happiness=' .. string.format('%.2f', pet.happiness),
    'energy=' .. string.format('%.2f', pet.energy),
    'hygiene=' .. string.format('%.2f', pet.hygiene),
    'health=' .. string.format('%.2f', pet.health),
    'toilet=' .. string.format('%.2f', pet.toilet),
    'skill=' .. string.format('%.2f', pet.skill),
    'attention=' .. string.format('%.2f', pet.attention),
    'fear=' .. (pet.fear and '1' or '0'),
    'poop=' .. (pet.poop and '1' or '0'),
    'asleep=' .. (pet.asleep and '1' or '0'),
    'dead_age=' .. tostring(math.floor(pet.dead_age or 0)),
    'last=' .. string.format('%.2f', pet.last or 0),
  }
  for i = 1, #kDna do
    local key = kDna[i]
    lines[#lines + 1] = 'dna_' .. key .. '=' .. string.format('%.2f', dna_of(key))
  end
  return table.concat(lines, '\n')
end

local function parse_pet(text)
  if (type(text) ~= 'string') or (text == '') then return nil end

  local fields = {}
  local version = nil
  local first = true
  for line in text:gmatch('[^\n]+') do
    if first then
      first = false
      if (line ~= 'v2') and (line ~= 'v3') and (line ~= 'v4') then return nil end
      version = line
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then fields[key] = value end
    end
  end
  if first then return nil end

  local stage = fields.stage
  if (stage ~= 'egg') and (stage ~= 'baby') and (stage ~= 'child') and (stage ~= 'adult') and (stage ~= 'dead') then
    return nil
  end

  local function num(key, default)
    local v = tonumber(fields[key])
    if v == nil then return default end
    return v
  end

  local dna = nil
  for i = 1, #kDna do
    local key = kDna[i]
    local v = tonumber(fields['dna_' .. key])
    if v ~= nil then
      if dna == nil then dna = {} end
      dna[key] = clamp01(v)
    end
  end
  local stale = (version ~= 'v4')
  if dna == nil then
    dna = new_dna()
    stale = true
  else
    for i = 1, #kDna do
      local key = kDna[i]
      if dna[key] == nil then
        dna[key] = 0.5
        stale = true
      end
    end
  end

  local p = {
    variant = known_variant(fields.variant) or kVariants[1],
    dna = dna,
    stage = stage,
    age = math.max(0, math.floor(num('age', 0))),
    fullness = clamp(num('fullness', 80)),
    water = clamp(num('water', 80)),
    happiness = clamp(num('happiness', 80)),
    energy = clamp(num('energy', 80)),
    hygiene = clamp(num('hygiene', 80)),
    health = clamp(num('health', 100)),
    toilet = clamp(num('toilet', 0)),
    skill = clamp(num('skill', 0)),
    attention = clamp(num('attention', 0)),
    fear = (fields.fear == '1'),
    poop = (fields.poop == '1'),
    asleep = (fields.asleep == '1'),
    dead_age = math.max(0, math.floor(num('dead_age', 0))),
    last = math.max(0, num('last', 0)),
    message = '',
    reaction = '',
  }
  if p.stage == 'dead' then
    p.health = 0
    p.asleep = false
    p.fear = false
  end
  if p.stage == 'egg' then
    p.asleep = false
    p.poop = false
    p.fear = false
  end

  return p, stale
end

local function load_pet()
  local text = fs.read(fs.data(FileName))
  if text == nil then return false end
  local p, stale = parse_pet(text)
  if p == nil then return false end
  pet = p
  return true, stale
end

local function save_pet()
  if pet == nil then return false end
  if (pet.last == nil) or (pet.last <= 0) then
    local now = now_epoch()
    if now > 0 then pet.last = now end
  end

  local ground = fs.data()
  if ground ~= nil then pcall(fs.mkdir, ground) end

  local written, why = fs.write(fs.data(FileName), serialize_pet())
  if written == nil then
    local said = (type(why) == 'table') and (why.code or why.message) or why
    help = 'Save failed: ' .. tostring(said)
    console.print('[tamagotchi] could not save: ' .. tostring(said))
    return false
  end
  help = ''
  return true
end

local function wake_noisy()
  pet.asleep = false
  if math.random() < 0.9 - 0.7 * dna_of('boldness') then
    pet.fear = true
    pet.message = 'You scared it!'
    return true, { 'scared_startle', 'scared_hide' }
  end
  pet.fear = false
  pet.message = 'It woke up grumpy.'
  return true, { 'wake_stretch', 'wake_awake' }
end

local function do_action(id)
  if (pet == nil) or (pet.stage == 'dead') then return false, nil end
  pet.reaction = ''
  if pet.stage == 'egg' then
    pet.message = 'It is still an egg.'
    return false, nil
  end

  if id == 'sleep' then
    if pet.asleep then
      pet.asleep = false
      pet.message = 'Good morning.'
      return true, { 'wake_stretch', 'wake_awake' }
    end
    pet.asleep = true
    pet.fear = false
    pet.message = 'Good night.'
    return true, nil
  end

  if pet.asleep then
    if (id == 'play') or (id == 'train') or (id == 'game') then
      return wake_noisy()
    end
    pet.message = 'It is asleep.'
    return false, nil
  end

  if id == 'feed' then
    local limit = 92 + 6 * dna_of('appetite')
    if (pet.fullness >= limit) or (pet.health < 25) then
      pet.message = (pet.health < 25) and 'It refuses food.' or 'Not hungry.'
      return false, { 'food_refuse', 'food_push_away' }
    end
    pet.fullness = clamp(pet.fullness + 20 + 20 * dna_of('appetite'))
    pet.happiness = clamp(pet.happiness + 5)
    pet.attention = clamp(pet.attention - 10)
    pet.message = 'Yum!'
    return true, { 'eat_hold', 'eat_chew', 'eat_satisfied' }
  end

  if id == 'drink' then
    local limit = 92 + 6 * dna_of('thirst')
    if pet.water >= limit then
      pet.message = 'Not thirsty.'
      return false, nil
    end
    pet.water = clamp(pet.water + 24 + 22 * dna_of('thirst'))
    pet.message = 'Refreshing!'
    return true, { 'drink_hold', 'drink_sip', 'drink_satisfied' }
  end

  if id == 'play' then
    if (pet.energy < 15) or (pet.health < 20) then
      pet.message = 'Too tired to play.'
      return false, nil
    end
    pet.happiness = clamp(pet.happiness + 25 * gene('playfulness', 0.6, 1.4))
    pet.energy = clamp(pet.energy - 10 * gene('tiredness', 0.6, 1.4))
    pet.water = clamp(pet.water - 2)
    pet.toilet = clamp(pet.toilet + 5 * gene('digestion', 0.6, 1.4))
    pet.attention = clamp(pet.attention - 30 * gene('sociability', 0.6, 1.4))
    pet.message = 'It loves it!'
    return true, { 'play_hold', 'play_throw', 'play_catch' }
  end

  if id == 'pet' then
    local social = gene('sociability', 0.6, 1.4)
    if pet.fear then
      pet.fear = false
      pet.happiness = clamp(pet.happiness + 15 * social)
      pet.attention = clamp(pet.attention - 40 * social)
      pet.message = 'It feels safe.'
      return true, { 'surprised', 'surprised_happy' }
    end
    pet.happiness = clamp(pet.happiness + 15 * social)
    pet.attention = clamp(pet.attention - 40 * social)
    pet.message = 'It likes that.'
    return true, { 'pet_approach', 'pet_touch', 'pet_happy' }
  end

  if id == 'bath' then
    if pet.hygiene >= 98 then
      pet.message = 'Already clean.'
      return false, nil
    end
    pet.hygiene = 100
    pet.happiness = clamp(pet.happiness - 3 * gene('odor', 0.6, 1.4))
    pet.attention = clamp(pet.attention - 10)
    pet.message = 'Squeaky clean!'
    return true, { 'dirty', 'bath', 'clean' }
  end

  if id == 'clean' then
    if not pet.poop then
      pet.message = 'Nothing to clean.'
      return false, nil
    end
    pet.poop = false
    pet.hygiene = clamp(pet.hygiene + 20)
    pet.happiness = clamp(pet.happiness + 5)
    pet.message = 'All clean!'
    return true, { 'poop_cleaning', 'poop_cleaned' }
  end

  if id == 'toilet' then
    if pet.toilet < 20 then
      pet.message = 'It does not need to go.'
      return false, nil
    end
    pet.toilet = 0
    pet.skill = clamp(pet.skill + 2)
    pet.happiness = clamp(pet.happiness + 5)
    pet.attention = clamp(pet.attention - 10)
    pet.message = 'Good job!'
    return true, { 'toilet_urge', 'toilet', 'toilet_done' }
  end

  if id == 'medicine' then
    if pet.health >= 90 then
      pet.message = 'Not sick.'
      return false, { 'medicine_refuse', 'medicine_push_away' }
    end
    pet.health = clamp(pet.health + 40 * gene('immunity', 0.5, 1.5))
    pet.happiness = clamp(pet.happiness - 5)
    pet.message = 'It feels better.'
    return true, { 'medicine_take', 'medicine_swallow', 'recovered' }
  end

  if id == 'train' then
    if (pet.energy < 20) or (pet.health < 20) then
      pet.message = 'Too tired to train.'
      return false, nil
    end
    pet.skill = clamp(pet.skill + 15 * gene('talent', 0.5, 1.5))
    pet.happiness = clamp(pet.happiness + 10)
    pet.energy = clamp(pet.energy - 10 * gene('tiredness', 0.6, 1.4))
    pet.attention = clamp(pet.attention - 20 * gene('sociability', 0.6, 1.4))
    pet.message = 'It learned something!'
    return true, { 'train_listen', 'train_perform', 'train_praise' }
  end

  if id == 'game' then
    if (pet.energy < 15) or (pet.health < 20) then
      pet.message = 'Too tired to play.'
      return false, nil
    end
    pet.energy = clamp(pet.energy - 10 * gene('tiredness', 0.6, 1.4))
    pet.attention = clamp(pet.attention - 20 * gene('sociability', 0.6, 1.4))
    local chance = 0.35 + pet.skill * 0.003 + pet.happiness * 0.002
        + (dna_of('talent') - 0.5) * 0.18
    if chance < 0.1 then chance = 0.1 elseif chance > 0.9 then chance = 0.9 end
    if math.random() < chance then
      pet.happiness = clamp(pet.happiness + 20 * gene('playfulness', 0.6, 1.4))
      pet.skill = clamp(pet.skill + 5 * gene('talent', 0.5, 1.5))
      pet.message = 'It won!'
      return true, { 'game_win_trophy', 'game_win_jump', 'game_win_rest' }
    end
    pet.happiness = clamp(pet.happiness - 10 * gene('playfulness', 0.6, 1.4))
    pet.message = 'It lost! Try again.'
    return true, { 'game_lose', 'game_retry' }
  end

  return false, nil
end

local kStateBytes = 1024
local kLayout = 'v4'

local function is_action_name(name)
  for i = 1, #Actions do
    if Actions[i].id == name then return true end
  end
  return false
end

local function the_state()
  if (state ~= nil) and (not state:alive()) then state = nil end
  if state == nil then
    local block = sys.session('state', kStateBytes)
    if block == nil then return nil end
    state = block
  end
  return state
end

local function save_state()
  local block = the_state()
  if block == nil then return false end
  block:clear()
  block:write(0, kLayout .. '\npage=' .. page .. '\nfocus=' .. focused_name)
  return true
end

local function load_state()
  local block = the_state()
  if block == nil then return nil end

  local body = block:read(0, kStateBytes) or ''
  local zero = body:find('\0', 1, true)
  if zero ~= nil then body = body:sub(1, zero - 1) end

  local now = {}
  local first = true
  for line in body:gmatch('[^\n]+') do
    if first then
      first = false
      if line ~= kLayout then return nil end
    else
      local key, value = line:match('^([%w_]+)=(.*)$')
      if key ~= nil then now[key] = value end
    end
  end
  if first then return nil end

  return now
end

local function fit_text(s, scale, maxw)
  if ui.text_width(s, scale) <= maxw then return s end
  local out = s
  while (#out > 1) and (ui.text_width(out .. '...', scale) > maxw) do
    out = out:sub(1, -2)
  end
  return out .. '...'
end

local function wait_for_ink()
  for _ = 1, 24 do
    if ui.idle() then return end
    sys.delay(40):await()
  end
end

local function format_age(minutes)
  minutes = math.max(0, math.floor(minutes or 0))
  if minutes < 60 then return tostring(minutes) .. ' min' end
  if minutes < 1440 then return string.format('%d h %02d', math.floor(minutes / 60), minutes % 60) end
  return string.format('%d d %d h', math.floor(minutes / 1440), math.floor((minutes % 1440) / 60))
end

local function stage_title()
  if pet.stage == 'egg' then return 'Egg' end
  if pet.stage == 'baby' then return 'Baby' end
  if pet.stage == 'child' then return 'Child' end
  if pet.stage == 'adult' then return 'Adult' end
  return 'Gone'
end

local function header_text()
  if pet.stage == 'egg' then
    local left = math.max(0, kEggMinutes - pet.age)
    return 'Egg  ' .. format_age(left) .. ' to go'
  end
  if pet.stage == 'dead' then return 'Gone  ' .. format_age(pet.age) end
  return stage_title() .. '  ' .. format_age(pet.age)
end

local function advice()
  if help ~= '' then return help end
  if pet.stage == 'dead' then return 'Tap New egg to start again.' end
  if pet.stage == 'egg' then return 'An egg is warming.' end
  if pet.asleep then return 'Shh. It is asleep.' end
  if pet.poop then return 'Clean the mess.' end
  if pet.health < 45 then return 'It is sick. Use Meds.' end
  if pet.toilet >= 70 then return 'It needs the toilet.' end
  if pet.fullness < 25 then return 'It is hungry.' end
  if pet.water < 25 then return 'It is thirsty.' end
  if pet.hygiene < 25 then return 'It needs a bath.' end
  if pet.energy < 20 then return 'It is tired.' end
  if pet.fear then return 'It is scared. Pet it.' end
  if pet.attention >= 70 then return 'It wants attention.' end
  if pet.happiness < 40 then return 'It wants to play.' end
  return 'It is happy.'
end

local function footer_text()
  if (pet.message ~= nil) and (pet.message ~= '') then return pet.message end
  return advice()
end

local kTiles = '/res/tiles/'
local kCardTiles = '/sd/data/tamagotchi/'
local kTileBase = {}
local kTileSize = 264
local tile_error = false

local function tile_pack(variant)
  local base = kTileBase[variant]
  if base == nil then
    base = kTiles
    if (fs == nil) or (fs.stat == nil) or (fs.stat(base .. variant .. '.tpk') == nil) then
      base = kCardTiles
    end
    kTileBase[variant] = base
  end
  return base .. variant .. '.tpk'
end

local function base_idle_frame()
  local m = pet.age % 6
  if m == 0 then return 'idle_blink' end
  if (m % 2) == 1 then return 'idle_breathe' end
  return 'idle'
end

local function stage_frame()
  if pet.stage == 'baby' then return 'baby' end
  if pet.stage == 'child' then return 'adult' end
  if pet.stage == 'adult' then
    if pet.age >= stage_limit(kElderMinutes) then return 'elder' end
    return base_idle_frame()
  end
  return base_idle_frame()
end

local function pet_frame()
  if pet.stage == 'dead' then
    if (pet.dead_age or 0) >= kMemorialMinutes then return 'memorial' end
    return 'dead'
  end
  if pet.stage == 'egg' then
    if kEggMinutes >= 3 then
      if pet.age >= kEggMinutes - 1 then return 'hatching' end
      if pet.age >= kEggMinutes - 2 then return 'egg_cracked' end
    elseif (kEggMinutes == 2) and (pet.age == 1) then
      return 'hatching'
    end
    local m = pet.age % 3
    if m == 1 then return 'egg_rock_left' end
    if m == 2 then return 'egg_rock_right' end
    return 'egg_intact'
  end
  if (pet.stage == 'baby') and (pet.age == 0) then return 'hatched' end
  if pet.asleep then
    return ((pet.age % 2) == 1) and 'sleep_breathe' or 'sleep'
  end
  if (pet.reaction ~= nil) and (pet.reaction ~= '') then return pet.reaction end
  if pet.health < 10 then return 'dying' end
  if pet.health < 25 then return 'very_sick' end
  if pet.health < 45 then return 'sick' end
  if pet.health < 60 then return 'fever' end
  if pet.fullness < 25 then return 'hungry' end
  if pet.water < 25 then return 'thirsty' end
  if (pet.hygiene < 25) or pet.poop then return 'dirty' end
  if pet.energy < 20 then return 'tired' end
  if pet.toilet >= 70 then return 'toilet_urge' end
  if pet.fear then
    return ((pet.age % 2) == 1) and 'scared_hide' or 'scared_startle'
  end
  if pet.attention >= 70 then
    return ((pet.age % 2) == 1) and 'attention_wave' or 'attention_call'
  end
  if pet.happiness < 10 then return 'angry' end
  if pet.happiness < 25 then return 'lonely' end
  if pet.happiness < 40 then return 'bored' end
  if pet.happiness < 55 then return 'sad' end
  if pet.happiness >= 80 then
    local m = pet.age % 3
    if m == 1 then return 'happy_arms_up' end
    if m == 2 then return 'happy_jump' end
    return 'happy'
  end
  return stage_frame()
end

local function show_pet_frame(name, mode)
  ui.rect(petX, petY, petSide, petSide, 15, mode)
  local variant = pet.variant or kVariants[1]
  local ok, why = ui.image(petX, petY, tile_pack(variant) .. '#' .. name, petSide, petSide, mode, true)
  if (not ok) and (not tile_error) then
    tile_error = true
    console.print('[tamagotchi] could not draw the tile: ' .. tostring(why))
  end
end

local function paint_pet(mode, name)
  show_pet_frame(name or pet_frame(), mode)
end

local function play_animation(frames)
  if frames == nil then return end
  for i = 1, #frames do
    show_pet_frame(frames[i], kAnimMode)
    ui.present(kAnimMode)
    wait_for_ink()
    if i < #frames then sys.delay(kAnimPauseMs):await() end
  end
end

local function measure(w, h)
  W, H = w, h
  lineB = ui.line_height(kBody)
  lineS = ui.line_height(kSmall)

  local headerH = math.max(lineB, kGearH)
  headerY = Margin + math.floor((headerH - lineB) / 2)
  gearX = W - Margin - kGearW
  gearY = Margin + math.floor((headerH - kGearH) / 2)

  colGap = 12
  colW = math.floor((W - 2 * Margin - colGap) / 2)
  barsY = Margin + headerH + 8
  rowH = lineB + 6
  barH = math.max(10, math.floor(lineB / 2))
  barLabelW = ui.text_width('Water', kBody)
  barW = colW - barLabelW - 8
  if barW < 20 then barW = 20 end

  controlsTop = H - Margin - lineS - 8 - (3 * BtnH + 2 * BtnGap)
  local minTop = barsY + 4 * rowH + 60
  if controlsTop < minTop then controlsTop = minTop end

  local petTop = barsY + 4 * rowH + 6
  local petBottom = controlsTop - 6
  petCX = math.floor(W / 2)
  petCY = math.floor((petTop + petBottom) / 2)
  local rH = math.floor((petBottom - petTop) / 2) - 6
  local rW = math.floor((W - 2 * Margin) / 3)
  petR = math.max(24, math.min(rH, rW))
  petSide = math.floor(math.min(kTileSize, petR * 2))
  if petSide < 32 then petSide = 32 end
  petX = petCX - math.floor(petSide / 2)
  petY = petCY - math.floor(petSide / 2)

  footerY = H - Margin - lineS

  btnW = math.floor((W - 2 * Margin - 3 * BtnGap) / 4)
  for i = 1, #Actions do
    local row, col, count
    if i <= 4 then
      row, col, count = 1, i, 4
    elseif i <= 8 then
      row, col, count = 2, i - 4, 4
    else
      row, col, count = 3, i - 8, #Actions - 8
    end
    local rowW = count * btnW + (count - 1) * BtnGap
    local startX = math.floor((W - rowW) / 2)
    btnX[i] = startX + (col - 1) * (btnW + BtnGap)
    btnY[i] = controlsTop + (row - 1) * (BtnH + BtnGap)
  end

  newX = Margin
  newY = controlsTop
  newW = W - 2 * Margin
  newH = 2 * BtnH + BtnGap

  settingsNewY = H - Margin - BtnH
  settingsSliderY = settingsNewY - 12 - kSettingsSliderH
  settingsLabelY = settingsSliderY - 8 - lineB
  settingsDnaY = kHeadY + kHeadKey + 8
  local dnaBottom = settingsLabelY - 12
  settingsRowH = math.max(1, math.floor((dnaBottom - settingsDnaY) / #kDna))
  local scale = kBody
  while (scale > 1) and (ui.line_height(scale) > settingsRowH) do
    scale = scale - 1
  end
  while (scale > 1) and (ui.text_width('Sociability 0.00', scale) > (W - 2 * Margin)) do
    scale = scale - 1
  end
  settingsDnaScale = scale
  settingsDnaLine = ui.line_height(scale)
end

local function with_mark(key, code, word)
  if key == nil then return nil end
  key.background = 15
  key.border = 0
  if icons ~= nil then
    key:font(icons)
    key.scale = kMarkScale
    key.color = 4
    key.title = string.char(code)
  else
    key.scale = kBody
    key.title = word
  end
  return key
end

local function make_action_button(i)
  local b = with_mark(ui.button(btnW, BtnH), Actions[i].icon, Actions[i].title)
  if b == nil then return nil end
  -- **The key of an action is its mark and nothing else** (26/12/2026, the owner: *«the action palette is made of buttons; make
  -- the button not show, only the icon»*): the paper of the page is the face of the eleven keys, and the box only goes to the
  -- ink with the finger on it or the focus (docs/30, `button.framed`).
  b.framed = false
  b.on_click = function() wanted_action = Actions[i].id end
  b.on_focus = function(self, on)
    if on then
      focused_name = Actions[i].id
      state_dirty = true
    end
  end
  return b
end

local function make_new_button()
  local b = with_mark(ui.button(newW, newH), kEggIcon, 'New egg')
  if b == nil then return nil end
  b.on_click = function() wanted_new = true end
  b.on_focus = function(self, on)
    if on then
      focused_name = 'new'
      state_dirty = true
    end
  end
  return b
end

local function make_settings_new_button()
  local b = with_mark(ui.button(W - 2 * Margin, BtnH), kEggIcon, 'New egg')
  if b == nil then return nil end
  b.on_click = function() wanted_new = true end
  b.on_focus = function(self, on)
    if on then
      focused_name = 'new'
      state_dirty = true
    end
  end
  return b
end

local function make_gear_button()
  local b = ui.button(kGearW, kGearH)
  if b == nil then return nil end
  b.icon = 'settings'
  b.on_click = function() wanted_page = 'settings' end
  b.on_focus = function(self, on)
    if on then
      focused_name = 'settings'
      state_dirty = true
    end
  end
  return b
end

local function make_back_button()
  local b = ui.button(kHeadKey, kHeadKey)
  if b == nil then return nil end
  b.icon = 'back'
  b.on_click = function() wanted_page = 'main' end
  b.on_focus = function(self, on)
    if on then
      focused_name = 'back'
      state_dirty = true
    end
  end
  return b
end

local function make_speed_slider()
  local s = ui.slider(W - 2 * Margin, kSettingsSliderH)
  if s == nil then return nil end
  s.min = kSpeedMin
  s.max = kSpeedMax
  s.step = kSpeedStep
  s.suffix = '%'
  s.scale = kBody
  s.value = time_speed
  s.on_focus = function(self, on)
    if on then
      focused_name = 'speed'
      state_dirty = true
    end
  end
  s.on_change = function(self, value)
    time_speed = clamp_speed(value)
    save_speed()
    ui.present(kPageMode)
  end
  return s
end

local function release_controls()
  for i = 1, #Actions do
    if action_btn[i] ~= nil then
      action_btn[i]:release()
      action_btn[i] = nil
    end
  end
  if the_new ~= nil then
    the_new:release()
    the_new = nil
  end
  if gear_btn ~= nil then
    gear_btn:release()
    gear_btn = nil
  end
  if settings_back ~= nil then
    settings_back:release()
    settings_back = nil
  end
  if settings_new ~= nil then
    settings_new:release()
    settings_new = nil
  end
  if settings_speed ~= nil then
    settings_speed:release()
    settings_speed = nil
  end
end

local function sync_sleep_icon()
  local b = action_btn[sleep_index]
  if b == nil then return end
  if icons ~= nil then
    b.title = string.char(pet.asleep and kWakeIcon or Actions[sleep_index].icon)
  else
    b.title = pet.asleep and 'Wake' or 'Sleep'
  end
end

local function focus_candidate(name)
  if page == 'settings' then
    if name == 'new' then return settings_new end
    if name == 'speed' then return settings_speed end
    return settings_back
  end
  if name == 'settings' then return gear_btn end
  if pet.stage == 'dead' then return the_new end
  for i = 1, #Actions do
    if Actions[i].id == name then return action_btn[i] end
  end
  return action_btn[1]
end

local function ensure_controls()
  local mode
  if page == 'settings' then
    mode = 'settings'
  elseif pet.stage == 'dead' then
    mode = 'dead'
  else
    mode = 'alive'
  end
  local rebuilt = false
  if mode ~= controls_mode then
    release_controls()
    controls_mode = mode
    rebuilt = true
    if mode == 'settings' then
      if (focused_name ~= 'back') and (focused_name ~= 'new') and (focused_name ~= 'speed') then
        focused_name = 'back'
      end
      settings_back = make_back_button()
      settings_new = make_settings_new_button()
      settings_speed = make_speed_slider()
    elseif mode == 'dead' then
      if (focused_name ~= 'new') and (focused_name ~= 'settings') then focused_name = 'new' end
      the_new = make_new_button()
      gear_btn = make_gear_button()
    else
      if (not is_action_name(focused_name)) and (focused_name ~= 'settings') then focused_name = 'feed' end
      for i = 1, #Actions do action_btn[i] = make_action_button(i) end
      gear_btn = make_gear_button()
    end
  end

  if mode == 'settings' then
    if settings_back ~= nil then
      settings_back:resize(kHeadKey, kHeadKey)
      settings_back:place(kHeadX, kHeadY)
    end
    if settings_speed ~= nil then
      settings_speed:resize(W - 2 * Margin, kSettingsSliderH)
      settings_speed:place(Margin, settingsSliderY)
      if settings_speed.value ~= time_speed then settings_speed.value = time_speed end
    end
    if settings_new ~= nil then
      settings_new:resize(W - 2 * Margin, BtnH)
      settings_new:place(Margin, settingsNewY)
    end
  elseif mode == 'dead' then
    if the_new ~= nil then
      the_new:resize(newW, newH)
      the_new:place(newX, newY)
    end
    if gear_btn ~= nil then
      gear_btn:resize(kGearW, kGearH)
      gear_btn:place(gearX, gearY)
    end
  else
    for i = 1, #Actions do
      if action_btn[i] ~= nil then
        action_btn[i]:resize(btnW, BtnH)
        action_btn[i]:place(btnX[i], btnY[i])
      end
    end
    if gear_btn ~= nil then
      gear_btn:resize(kGearW, kGearH)
      gear_btn:place(gearX, gearY)
    end
    sync_sleep_icon()
  end

  if rebuilt then
    local wanted = focus_candidate(focused_name)
    if wanted ~= nil then ui.focus(wanted) end
  end
end

local function switch_page(target)
  if target == page then return false end
  if target == 'settings' then
    return_focus = focused_name
    page = 'settings'
    focused_name = 'back'
  else
    page = 'main'
    focused_name = return_focus or 'feed'
    return_focus = nil
  end
  state_dirty = true
  return true
end

local function paint_page()
  ensure_controls()
  ui.clear(15)
  ui.rect(0, 0, W, H, 15, kPageMode)

  if page == 'settings' then
    local titleY = kHeadY + math.floor((kHeadKey - lineB) / 2)
    ui.text(kHeadX + kHeadKey + 12, titleY, 'Settings', kBody, 0, kPageMode)
    local who = kCreatureNames[pet.variant] or tostring(pet.variant or '')
    if who ~= '' then
      local titleW = ui.text_width('Settings', kBody)
      local whoW = ui.text_width(who, kBody)
      local whoX = W - Margin - whoW
      if kHeadX + kHeadKey + 12 + titleW + 16 <= whoX then
        ui.text(whoX, titleY, who, kBody, 0, kPageMode)
      end
    end
    for i = 1, #kDna do
      local key = kDna[i]
      local y = settingsDnaY + (i - 1) * settingsRowH
          + math.floor((settingsRowH - settingsDnaLine) / 2)
      ui.text(Margin, y, kDnaLabels[key] or key, settingsDnaScale, 0, kPageMode)
      local value = string.format('%.2f', dna_of(key))
      local vw = ui.text_width(value, settingsDnaScale)
      ui.text(W - Margin - vw, y, value, settingsDnaScale, 0, kPageMode)
    end
    ui.text(Margin, settingsLabelY, 'Time speed', kBody, 0, kPageMode)
  else
    local head = fit_text(header_text(), kBody, gearX - Margin - 12)
    ui.text(Margin, headerY, head, kBody, 0, kPageMode)

    for i = 1, #Bars do
      local b = Bars[i]
      local col = (i - 1) % 2
      local row = math.floor((i - 1) / 2)
      local x = Margin + col * (colW + colGap)
      local y = barsY + row * rowH
      ui.text(x, y, b.label, kBody, 0, kPageMode)
      local by = y + math.floor((lineB - barH) / 2)
      local bx = x + barLabelW + 8
      ui.rect(bx, by, barW, barH, 13, kPageMode)
      ui.frame(bx, by, barW, barH, 4, kPageMode)
      local v = pet[b.key] or 0
      if v < 0 then v = 0 elseif v > 100 then v = 100 end
      local fillW = math.floor((barW - 4) * v / 100)
      if fillW > 0 then ui.rect(bx + 2, by + 2, fillW, barH - 4, 0, kPageMode) end
    end

    paint_pet(kPageMode)

    local foot = fit_text(footer_text(), kSmall, W - 2 * Margin)
    ui.text(Margin, footerY, foot, kSmall, 0, kPageMode)
  end

  ui.present(kPageMode)
  wait_for_ink()
end

local shape = load_state()
if shape ~= nil then
  if shape.page == 'settings' then
    page = 'settings'
  elseif shape.page == 'main' then
    page = 'main'
  end
  if (shape.focus ~= nil) and (shape.focus ~= '') then
    focused_name = tostring(shape.focus)
  end
end

local asked = (app.args ~= nil) and tostring(app.args.path or '') or ''
local seed_arg = asked:match('seed=(%d+)')
if math.randomseed ~= nil then
  math.randomseed(seed_arg and tonumber(seed_arg) or sys.time_ms())
end

read_speed()
local loaded, stale = load_pet()
if asked == 'fresh' then
  new_pet()
elseif not loaded then
  new_pet()
elseif stale then
  save_pet()
end
catch_up()
local sim = asked:match('sim=(%d+)')
if sim ~= nil then
  local n = tonumber(sim) or 0
  advance_minutes(n)
  if (pet.last ~= nil) and (pet.last > 0) then
    pet.last = pet.last + n * 60 / time_scale()
  end
end

local start = ui.caps()
W, H = start.width, start.height
measure(W, H)
ensure_controls()

if asked == 'keys' then
  console.print(string.format('[tamagotchi] button %d,%d %dx%d, new %d,%d %dx%d, pet %d,%d r=%d',
    btnX[1], btnY[1], btnW, BtnH, newX, newY, newW, newH, petCX, petCY, petR))
end

paint_page()
console.print(state_line())

function on_pause() save_pet(); save_state() end
function on_save() save_pet(); save_state() end
function on_close() save_pet(); save_state() end

local last_mono = sys.time_ms()
local carry_ms = 0

while true do
  local view = ui.caps()
  if (view.width ~= W) or (view.height ~= H) then
    W, H = view.width, view.height
    measure(W, H)
    paint_page()
  end

  if wanted_page ~= nil then
    local target = wanted_page
    wanted_page = nil
    if switch_page(target) then paint_page() end
  end

  if wanted_new then
    wanted_new = false
    new_pet()
    if page ~= 'main' then
      page = 'main'
      return_focus = nil
    end
    focused_name = 'feed'
    state_dirty = true
    save_pet()
    console.print(state_line())
    paint_page()
  end

  if wanted_action ~= nil then
    local id = wanted_action
    wanted_action = nil
    local changed, frames = do_action(id)
    if changed then save_pet() end
    if frames ~= nil then play_animation(frames) end
    console.print(state_line())
    paint_page()
  end

  if state_dirty then
    state_dirty = false
    save_state()
  end

  local gesture = touch.gesture()
  while gesture do gesture = touch.gesture() end

  local now = sys.time_ms()
  local dt = now - last_mono
  last_mono = now
  if dt > 0 then
    local scale = time_scale()
    carry_ms = carry_ms + dt * scale
    local cap = kMaxOfflineMinutes * 60000
    if carry_ms > cap then carry_ms = cap end

    local changed = false
    local stage_before = pet.stage
    while carry_ms >= 60000 do
      carry_ms = carry_ms - 60000
      if not live_minute() then
        carry_ms = 0
        break
      end
      changed = true
      if (pet.last ~= nil) and (pet.last > 0) then pet.last = pet.last + 60 / scale end
    end

    if changed then
      if pet.stage ~= stage_before then console.print(state_line()) end
      paint_page()
    end
  end

  sys.delay(20):await()
end
