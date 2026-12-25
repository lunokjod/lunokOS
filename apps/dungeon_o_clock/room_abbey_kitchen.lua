-- The abbey_kitchen room generator.
return function(room, E)
  room.w, room.h = 9 + E.rnd(3), 8 + E.rnd(3)
end
