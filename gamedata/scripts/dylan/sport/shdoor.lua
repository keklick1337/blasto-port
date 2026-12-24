-- Script SHDOOR (OBJ) of the item SPORT in DYLAN.
-- A door that tips open when the switch with the number of its model is on: DOOR4 of SPORT3 with switch 4.
-- param_a: number of the switch, param_b: its value, param_c: a level flag to take back when it opens, 0 = none,
-- script_short_a: counts the opening.
script("SHDOOR", "OBJ", function(self, s)
    self.param_a = self:get_model_number()
    return s:jump(part.on_shared_value_changed)
end)

-- Looks at the switch, at the start and after each change of a shared value.
function part.on_shared_value_changed(self, s)
    local found
    found, self.param_b = self:get_shared_value("SWITCH", self.param_a)
    if found ~= 0 then
        if self.param_b ~= 0 then
            self:spawn(part.open_door)
            return
        end
    end
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
end

function part.open_door(self, s)
    if self.param_c ~= 0 then
        -- The actors that were there only because of this flag go away.
        self:clear_level_flag(self.param_c)
        game.remove_actors_without_flag()
    end
    -- 20 steps of 64 are about 112 degrees.
    while true do
        local steps_left = b2i(self.script_short_a < 20)
        self.script_short_a = self.script_short_a + 1
        if steps_left == 0 then
            break
        end
        self.rot_x = self.rot_x + 64
        s:wait(1)
    end
end
