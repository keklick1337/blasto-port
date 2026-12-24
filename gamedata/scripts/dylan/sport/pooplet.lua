-- Script pooplet (OBJ) of the item SPORT in DYLAN.
-- The secret way of SPORT2: runs beside "PEARIDL" on the pear in the lava. When SPORT1 was left without a living enemy
-- (cheat flag 1024) and the pear dances undisturbed until step 6 of its way, switch 177 lets a floor rise that leads
-- to DESRTANT.
-- script_short_b: the step of its way, counted by "DoIdle". s[-1]: the switch, not used.
script("pooplet", "OBJ", function(self, s)
    local found
    s:reserve(1)
    found, s[-1] = self:get_shared_value("SWITCH", 177)
    if found == 0 then
        self:create_shared_value("SWITCH", 177, 0)
    end
    if game.test_cheat_flags(1024) == 0 then
        return
    end
    repeat
        s:wait(10)
    until self.script_short_b == 6
    self:set_shared_value("SWITCH", 177, 1)
end)
