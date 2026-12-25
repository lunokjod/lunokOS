-- The deep_catacomb room generator.
return function(room, E)
  room.w, room.h = 10 + E.rnd(3), 9 + E.rnd(3)
end
