-- Script SWGPLAT (OBJ) of the item COMMON in DYLAN.
-- A platform that stands still until the switch with the number in its name is on, then goes on as GOPLAT.
script("SWGPLAT", "OBJ", function(self, s)
    -- script_int_d, from the placement: the value the switch must have, 1 if none is given.
    if self.script_int_d == 0 then
        self.script_int_d = 1
    end
    -- param_a: value of the switch now. Every change of a shared value starts the script anew.
    local switch_exists
    switch_exists, self.param_a = self:get_shared_value("SWITCH", self:get_model_number())
    if switch_exists ~= 0 then
        if self.param_a == self.script_int_d then
            return s:jump(at("GOPLAT"))
        end
    end
    self:on_event(at("SWGPLAT"), event.shared_value_changed)
end)
