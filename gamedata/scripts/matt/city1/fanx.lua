-- Script FANX (OBJ) of the item CITY1 in MATT.
-- A fan in a tunnel that runs along x: starts the script fan with this axis.
script("FANX", "OBJ", function(self, s)
    self.script_int_b = 1 -- the axis for fan: 1 = x
    self:spawn("fan")
end)
