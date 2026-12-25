-- The tower room generator.
return function(room, E)
  room.w, room.h = 6 + E.rnd(3), 8 + E.rnd(4)
end
