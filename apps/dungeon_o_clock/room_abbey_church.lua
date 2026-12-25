-- The abbey_church room generator.
return function(room, E)
  room.w, room.h = 10 + E.rnd(4), 9 + E.rnd(3)
end
