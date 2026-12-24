-- Script BWPLTSW (OBJ) of the item COMMON in MATT.
-- A platform that stands still until the switch with its number is pressed. Then it becomes the platform BWPPLAT, which
-- goes on moving between its marks.
-- param_b: state of the switch.
script("BWPLTSW", "OBJ", function(self, s)
    -- The number in the name of the model is that of the switch.
    local found
    found, self.param_b = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.param_b ~= 0 then
            return s:become("BWPPLAT")
        end
    end
    -- Not yet: looks again as soon as any shared value changes.
    self:on_event(at("BWPLTSW"), event.shared_value_changed)
end)
