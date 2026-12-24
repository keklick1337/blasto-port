-- Script STMUPT (OBJ) of the item DESERT1 in MATT.
-- A rock on steam that a switch controls: it stays down until the switch with its model number is on, then rises and
-- stays up. No object placed in the levels uses it.
script("STMUPT", "OBJ", function(self, s)
    self.param_a = 2 -- for STMDOWN: stays down
    self:spawn("STMROCK")
    -- STMROCK starts STMDOWN too, so it runs twice, this one before the heights are known. So it is on the disc.
    self:spawn("STMDOWN")
    return s:jump(part.on_shared_value_changed)
end)

-- Looks at the switch, at the start and whenever a shared value changes. param_b: the state of the switch.
-- param_a: 2 = stays down, 1 = rises and stays up.
function part.on_shared_value_changed(self, s)
    local found
    found, self.param_b = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.param_b == 0 then
            self.param_a = 2
        else
            self.param_a = 1
        end
    end
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
end
