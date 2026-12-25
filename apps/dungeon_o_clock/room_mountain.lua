-- The mountain room generator.
return function(room, E)
  room.w, room.h = 8 + E.rnd(4), 7 + E.rnd(3)
end
