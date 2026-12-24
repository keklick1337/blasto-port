-- Script chiklet (OBJ) of the item COMMON in DYLAN.
-- The secret way from DESRTANT to FORT1. Runs on the player when the babe has been turned into a chicken: switch 177
-- of the level is on for half a minute.
script("chiklet", "OBJ", function(self, s)
    -- s[-1]: value of the switch, not used further
    s:reserve(1)
    local switch_exists
    switch_exists, s[-1] = self:get_shared_value("SWITCH", 177)
    if switch_exists == 0 then
        self:create_shared_value("SWITCH", 177, 0)
    end
    -- 1024: SPORT1 was left without an enemy (newcont), 2048: he took the hidden exit of SPORT2 (ENDLEV). Both needed.
    if game.test_cheat_flags(3072) == 0 then
        return
    end
    self:set_shared_value("SWITCH", 177, 1)
    s:wait(900)
    self:set_shared_value("SWITCH", 177, 0)
end)
