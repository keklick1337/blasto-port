-- Script killOff (OBJ) of the item COMMON in MATT.
-- Tells an actor that it ran into a wall. Shots end that way, so this is a means to get rid of one from outside.
-- No other script starts it, nor does the game itself.
script("killOff", "OBJ", function(self, s)
    self:raise_event(event.touched_wall)
end)
