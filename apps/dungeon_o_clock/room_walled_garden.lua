-- The walled_garden room generator: the royal garden before the castle, always the long garden and never the wide
-- one. The way that enters it from the clearing marks its long side, and the hall of the kings stands on the far
-- end of that side, so the room is wider than deep when the clearing lies to its left or to its right and taller
-- when it lies above it or below.
return function(room, E)
  local long, deep = 19 + E.rnd(3), 12 + E.rnd(2)
  local sides = E.sides or {}
  local function from_clearing(side)
    local n = sides[side]
    return n ~= nil and n.design == 'clearing'
  end
  if from_clearing('top') or from_clearing('bottom') then
    room.w, room.h = deep, long
  else
    room.w, room.h = long, deep
  end
end
