-- The shrine room generator.
return function(room, E)
  room.w, room.h = 7 + E.rnd(3), 7 + E.rnd(3)
end
