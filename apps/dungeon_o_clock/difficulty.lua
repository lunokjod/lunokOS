-- The difficulty of the run: what the generators do with the dungeon and its enemies.

local M = {}

M.values = { 'debug', 'easy', 'normal', 'hard', 'insane' }
M.labels = { 'Debug', 'Easy', 'Normal', 'Hard', 'Insane' }
M.default = 'normal'

local profiles = {
  debug = { enemy_delta = -10, enemy_min = 0, enemy_cap = 0, hearts_delta = 2, room_delta = -2, shape = 0.5 },
  easy = { enemy_delta = -1, enemy_min = 1, enemy_cap = 2, hearts_delta = 1, room_delta = -1, shape = 0.75 },
  normal = { enemy_delta = 0, enemy_min = 2, enemy_cap = 3, hearts_delta = 0, room_delta = 0, shape = 1.0 },
  hard = { enemy_delta = 1, enemy_min = 3, enemy_cap = 4, hearts_delta = -1, room_delta = 1, shape = 1.25 },
  insane = { enemy_delta = 2, enemy_min = 4, enemy_cap = 6, hearts_delta = -2, room_delta = 2, shape = 1.5 },
}

local current, plan = M.default, M.default

function M.normalize(value)
  for i = 1, #M.values do
    if M.values[i] == value then return value end
  end
  return M.default
end

function M.index_of(value)
  value = M.normalize(value)
  for i = 1, #M.values do
    if M.values[i] == value then return i end
  end
  return 3
end

function M.value_at(index)
  return M.values[index] or M.default
end

function M.current()
  return current
end

function M.set_current(value)
  current = M.normalize(value)
  return current
end

function M.plan()
  return plan
end

function M.set_plan(value)
  plan = M.normalize(value or M.default)
  return plan
end

function M.new_run()
  plan = current
  return plan
end

function M.save_line()
  return 'plan_difficulty=' .. plan
end

function M.load_save(v)
  plan = M.normalize(v.plan_difficulty or M.default)
  return plan
end

function M.profile(value)
  return profiles[M.normalize(value or current)]
end

function M.hearts(want)
  want = want + M.profile(current).hearts_delta
  if want < 0 then want = 0 end
  return want
end

return M
