-- Script SWROTY (OBJ) of the item COMMON in MATT.
-- A thing that begins to turn when its switch is used and never stops. The number in the name of its model is that of
-- the switch. script_short_a: 1 = the switch was used.
script("SWROTY", "OBJ", function(self, s)
    local found
    self.no_object_collision = 1
    -- 2: translucent, the colour is not used.
    self:tint_model(0, 0, 0, 2)
    found, self.script_short_a = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.script_short_a ~= 0 then
            self:spawn(part.turn)
            return
        end
    end
    -- Not yet: looks again when any shared value of the level changes.
    self:on_event(at("SWROTY"), event.shared_value_changed)
end)

-- Turns for ever, once around in 45 frames.
function part.turn(self, s)
    while true do
        self.rot_y = self.rot_y - 90
        s:wait(1)
    end
end
