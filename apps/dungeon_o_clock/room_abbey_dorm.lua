-- The abbey_dorm room generator.
return function(room, E)
  room.w, room.h = 10 + E.rnd(3), 8 + E.rnd(3)
end
