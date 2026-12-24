-- Script SeSaRes (OBJ) of the item DESERT1 in MATT.
-- What the see-saws of SEESAW and SEESAWB do: wait until the boulder with the same model number has fallen on them
-- (shared value SWITCH), then tip over by 700 (62 degrees) in 7 ticks. After that they stay so.
-- script_int_b: the shared value. script_int_a: ticks left. script_int_c: 0 = tips about the x axis, 1 = about z.
script("SeSaRes", "OBJ", function(self, s)
    local found
    found, self.script_int_b = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.script_int_b ~= 0 then
            self.script_int_a = 7
            while true do
                local ticks_left = self.script_int_a
                self.script_int_a = self.script_int_a - 1
                if ticks_left == 0 then
                    break
                end
                if self.script_int_c == 0 then
                    self.rot_x = self.rot_x - 100
                else
                    self.rot_z = self.rot_z - 100
                end
                s:wait(1)
            end
            return
        end
    end
    -- Not yet: looks again as soon as any shared value changes.
    self:on_event(at("SeSaRes"), event.shared_value_changed)
end)
