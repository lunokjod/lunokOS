-- The deep_wood room generator.
return function(room, E)
  room.w, room.h = 20 + E.rnd(3), 14 + E.rnd(3)
end
