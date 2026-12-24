-- Script rtsn (OBJ) of the item COMMON in DYLAN.
-- The sound of a turning tunnel (ROTUNL, ROTUNLX): on while the group turns, off while its switch holds it.
script("rtsn", "OBJ", function(self, s)
    while true do
        -- object_a of the group is no object: 1 = it turns, 0 = it stands still.
        local group_turns = self.group.object_a == 1
        local is_silent = self:get_loop_sound(2112) == 0
        if group_turns and is_silent then
            self:start_loop_sound("am01", 26, 2112)
            -- SPORT and DESERT levels: softer by 60 percent.
            if self.level.level_id < 12 then
                self:set_loop_sound_volume(2112, -60)
            end
        end
        local group_stands = self.group.object_a == 0
        local playing_voice = self:get_loop_sound(2112)
        if group_stands and playing_voice ~= 0 then
            self:stop_loop_sound(2112)
        end
        s:wait(5)
    end
end)
