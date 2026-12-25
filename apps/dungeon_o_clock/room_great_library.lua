-- The great_library room generator: the great library is the large hall of the castle.
return function(room, E)
  room.w, room.h = 19 + E.rnd(3), 13 + E.rnd(3)
end
