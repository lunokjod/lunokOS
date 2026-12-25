-- The parterre room generator.
return function(room, E)
  room.w, room.h = 11 + E.rnd(4), 10 + E.rnd(3)
end
