-- Script FANZ (OBJ) of the item CITY1 in MATT.
-- A fan in a tunnel that runs along z: starts the script fan with this axis.
script("FANZ", "OBJ", function(self, s)
    self.script_int_b = 0 -- the axis for fan: 0 = z
    self:spawn("fan")
end)
