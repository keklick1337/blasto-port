-- Script TOWPSW (OBJ) of the item DESERTA in MATT.
-- A thing that goes to one of its marks once the switch with its model number is on, and stays there. No object placed
-- in the levels uses it.
-- param_b: the state of the switch. script_short_b: number of the mark, script_int_a: speed.
script("TOWPSW", "OBJ", function(self, s)
    local found
    found, self.param_b = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.param_b ~= 0 then
            while self:move_to_mark_of_model(self.script_short_b, self.script_int_a) ~= 0 do
                s:wait(1)
            end
            self.vel_x = 0
            self.vel_y = 0
            self.vel_z = 0
            return
        end
    end
    -- Not yet: looks again as soon as any shared value changes.
    self:on_event(at("TOWPSW"), event.shared_value_changed)
end)
