-- The river room generator.
return function(room, E)
  room.w, room.h = 8 + E.rnd(4), 6 + E.rnd(3)
end
