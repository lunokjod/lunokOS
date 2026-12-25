-- The corridor room generator.
return function(room, E)
  if E.rnd(2) == 0 then
    room.w, room.h, room.horizontal = 8 + E.rnd(5), 5 + E.rnd(2), true
  else
    room.w, room.h, room.horizontal = 5 + E.rnd(2), 8 + E.rnd(5), false
  end
end
