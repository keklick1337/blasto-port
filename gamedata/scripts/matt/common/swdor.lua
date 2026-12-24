-- Script SWDOR (OBJ) of the item COMMON in MATT.
-- A door that a switch opens for good: switch 8 belongs to SDOR8B, by the number in the name of the model.
-- script_short_a: 1 = the switch was used. s[-1]: speed.
script("SWDOR", "OBJ", function(self, s)
    -- 2: translucent, the colour is not used.
    self:tint_model(0, 0, 0, 2)
    self.no_object_collision = 1
    return s:jump(part.on_shared_value_changed)
end)

-- Looks whether the switch was used. Comes again whenever any shared value of the level changes, until it was.
function part.on_shared_value_changed(self, s)
    local found
    s:reserve(1)
    found, self.script_short_a = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.script_short_a ~= 0 then
            -- Goes to its mark in the level, quicker in each frame.
            s[-1] = 10
            while self:move_to_mark_of_model(0, s[-1]) ~= 0 do
                s[-1] = s[-1] + 10
                s:wait(1)
            end
            return
        end
    end
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
end
