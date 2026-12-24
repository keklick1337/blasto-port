-- Script SCRTPLT (OBJ) of the item COMMON in DYLAN.
-- A platform with two places: its mark 0 while the switch with the number in its name is off, mark 1 when it is on.
script("SCRTPLT", "OBJ", function(self, s)
    -- script_short_b: number of the switch, script_short_a: its value when the platform was last moved, -1 = never
    self.script_short_b = self:get_model_number()
    local switch_exists
    switch_exists, self.script_short_a = self:get_shared_value("SWITCH", self.script_short_b)
    if switch_exists == 0 then
        self:create_shared_value("SWITCH", self.script_short_b, 0)
    end
    self.script_short_a = -1
    s:call(part.follow_switch)
end)

-- Puts the platform where the switch wants it. Runs again whenever a shared value has changed.
-- script_short_c: value of the switch now.
function part.follow_switch(self, s)
    local _
    _, self.script_short_c = self:get_shared_value("SWITCH", self.script_short_b)
    local answer = b2i(self.script_short_a ~= self.script_short_c)
    if answer ~= 0 then
        if self.script_short_c == 0 then
            _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(0)
        else
            _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(1)
        end
        -- In DESERT1 (level 7) a sound at the player tells that something has happened.
        if self.level ~= 0 then
            if self.level.level_id == 7 and self.script_short_c == 1 then
                self.object_a = game.player
                local player = s:with(self.object_a)
                player:play_sound(858811745, 45) -- the bank "am03" as a number
                _ = s:end_with()
            end
        end
        self:spawn("zoomup")
        self.script_short_a = self.script_short_c
        answer = self.script_short_c
    end
    self:on_event(part.follow_switch, event.shared_value_changed)
    return s:ret(answer)
end
