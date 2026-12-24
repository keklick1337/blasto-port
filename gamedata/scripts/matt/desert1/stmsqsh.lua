-- Script STMSQSH (OBJ) of the item DESERT1 in MATT.
-- The falling rock of STMDOWN touched somebody or something: unless it is crushing him (bit 0x80 of the contacts) or
-- the player hangs on a ledge (mode 5), it stops 700 above its lowest point this time.
-- shot_code: the lowest height, script_int_a: the height STMDOWN falls to.
script("STMSQSH", "OBJ", function(self, s)
    if self.contact_flags & 128 == 0 and game.movement_mode ~= 5 then
        self.script_int_a = self.shot_code - 700
        self.pos_y = self.script_int_a
    end
end)
