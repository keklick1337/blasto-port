-- Script SCRTDOR (OBJ) of the item COMMON in DYLAN.
-- A door or wall that is gone for good once the switch with the number in its name is on.
script("SCRTDOR", "OBJ", function(self, s)
    -- script_short_a: value of the switch. Every change of a shared value starts the script anew.
    local switch_exists
    switch_exists, self.script_short_a = self:get_shared_value("SWITCH", self:get_model_number())
    if switch_exists ~= 0 then
        if self.script_short_a == 1 then
            self:remove_self_with_respawn(-1)
            return
        end
    end
    self:on_event(at("SCRTDOR"), event.shared_value_changed)
end)
