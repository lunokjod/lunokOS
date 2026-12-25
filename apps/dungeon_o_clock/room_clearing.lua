-- The clearing room generator.
return function(room, E)
  room.w, room.h = 13 + E.rnd(3), 11 + E.rnd(3)
end
