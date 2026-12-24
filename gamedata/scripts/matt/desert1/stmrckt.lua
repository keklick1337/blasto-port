-- Script STMRCKT (OBJ) of the item DESERT1 in MATT.
-- A rock on steam that a switch controls: it rises and stays up until the switch with its model number is on, then
-- goes up and down like the others. No object placed in the levels uses it.
script("STMRCKT", "OBJ", function(self, s)
    self.param_a = 1 -- for STMUP and STMDOWN: stays up
    self:spawn("STMINIT")
    self:spawn("STMUP")
    return s:jump(part.on_shared_value_changed)
end)

-- Looks at the switch, at the start and whenever a shared value changes. param_b: the state of the switch.
-- param_a: 1 = stays up, 0 = up and down.
function part.on_shared_value_changed(self, s)
    local found
    found, self.param_b = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.param_b == 0 then
            self.param_a = 1
        else
            self.param_a = 0
        end
    end
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
end
