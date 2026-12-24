-- Script SEESAW (OBJ) of the item DESERT1 in MATT.
-- The see-saw in the desert that a falling boulder (BIGROCK) tips over. Turns it into place (739 = 65 degrees) and
-- goes on in SeSaRes.
script("SEESAW", "OBJ", function(self, s)
    self.rot_y = self.rot_y + 739
    self.script_int_c = 0 -- for SeSaRes: 0 = tips about its x axis
    self:spawn("SeSaRes")
end)
