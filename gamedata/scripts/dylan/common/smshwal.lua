-- Script SMSHWAL (TAGGED) of the item COMMON in DYLAN.
-- A wall whose parts break away when they are shot. Which ones are gone is kept in an array.
script("SMSHWAL", "TAGGED", function(self, s)
    -- The script itself is in the item SPORT: loads it and starts "smshwal" there.
    s:load_module_item("", "SPORT", 1)
    self:spawn("smshwal")
end)
