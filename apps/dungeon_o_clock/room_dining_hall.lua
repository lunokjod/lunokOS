-- The dining_hall room generator.
return function(room, E)
  room.w, room.h = 11 + E.rnd(3), 8 + E.rnd(3)
end
