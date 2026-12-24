-- Script STOMP (OBJ) of the item COMMON in DYLAN.
-- A stamper of the SPORT levels: comes down again and again, hurts who is under it, and shakes the ground.
script("STOMP", "OBJ", function(self, s)
    -- The script itself is in the item SPORT: loads it and starts "stomp" there.
    s:load_module_item("", "SPORT", 1)
    self:spawn("stomp")
end)
