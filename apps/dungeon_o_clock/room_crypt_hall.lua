-- The crypt_hall room generator.
return function(room, E)
  room.w, room.h = 8 + E.rnd(3), 6 + E.rnd(3)
end
