-- Script SEESAWA (OBJ) of the item DESERT1 in MATT.
-- In spite of its name a boulder (model BIGRK35 in SPIRE1), the one for the see-saw of SEESAWB: just starts BIGROCK.
script("SEESAWA", "OBJ", function(self, s)
    self.script_int_d = 16 -- BIGROCK sets this anew before it uses it
    self:spawn("BIGROCK")
end)
