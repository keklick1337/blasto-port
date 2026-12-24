-- Script SEESAWB (OBJ) of the item DESERT1 in MATT.
-- The see-saw in SPIRE1 (model TETER35) that the boulder of SEESAWA tips over. Turns it into place (-280 = 25 degrees
-- back) and goes on as SeSaRes.
script("SEESAWB", "OBJ", function(self, s)
    self.rot_y = self.rot_y - 280
    self.script_int_c = 1 -- for SeSaRes: 1 = tips about its z axis
    return s:become("SeSaRes")
end)
