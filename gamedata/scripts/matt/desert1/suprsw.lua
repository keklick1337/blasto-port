-- Script SUPRSW (OBJ) of the item DESERT1 in MATT.
-- A springboard (SUPRSTM) that works only while the switch with its model number is on. It looks at the switch at the
-- start and whenever a shared value changes. param_b: the state of the switch.
script("SUPRSW", "OBJ", function(self, s)
    local found
    found, self.param_b = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.param_b ~= 0 then
            self:on_event(at("SUPRSW"), event.shared_value_changed)
            return s:become("SUPRSTM")
        end
        self:stop_script("spring")
    end
    self:on_event(at("SUPRSW"), event.shared_value_changed)
end)
