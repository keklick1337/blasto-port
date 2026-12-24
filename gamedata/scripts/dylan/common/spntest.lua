-- Script SPNTEST (OBJ) of the item COMMON in DYLAN.
-- Only for tests: with spawn_all_test every object of a level gets this script instead of its own and turns slowly.
script("SPNTEST", "OBJ", function(self, s)
    while true do
        self.rot_y = self.rot_y + 10 -- 4096 = a full turn: 14 seconds
        s:wait(1)
    end
end)
