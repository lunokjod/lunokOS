-- The alchemist room generator.
return function(room, E)
  room.w, room.h = 8 + E.rnd(3), 7 + E.rnd(3)
end
