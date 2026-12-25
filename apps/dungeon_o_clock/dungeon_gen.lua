-- The architect of the dungeon: the world plan the game reads. The work is done by `game_gen.lua`, which asks
-- the generator of every zone (`zone_gen.lua`) and the generator of every room (`room_gen.lua`).

local kGame = require('game_gen')

local M = {}
M.catacomb_floors = kGame.catacomb_floors

function M.make_world(the_seed, level) return kGame.make_world(the_seed, level) end
function M.make_catacombs(the_seed, level) return kGame.make_catacombs(the_seed, level) end
function M.make_old_library(the_seed, level) return kGame.make_old_library(the_seed, level) end
function M.under_seed(seed, floor) return kGame.under_seed(seed, floor) end
function M.zone_names() return kGame.zone_names() end
function M.requirements(seed, level) return kGame.requirements(seed, level) end

return M
