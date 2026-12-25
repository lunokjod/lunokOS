-- The kings_hall room generator: the audience hall of the castle, the room that always comes after the royal
-- garden. The plan lays the garden on the left of the hall's cell, so the door of the garden is the way in, and
-- `check_plan` refuses a plan whose hall has no door to it.
return function(room, E)
  room.w, room.h = 14 + E.rnd(3), 12 + E.rnd(3)
end
