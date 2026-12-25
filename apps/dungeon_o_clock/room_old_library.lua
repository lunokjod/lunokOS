-- The old library room generator: the abandoned hall under the great library.
return function(room, E)
  room.w, room.h = 13 + E.rnd(3), 10 + E.rnd(2)
end
