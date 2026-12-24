-- Script hoverfl (OBJ) of the item COMMON in PATHS.
-- Sets the height a flying enemy (EYEBOT, JELLY, CHICKEM) hovers at; the sense 0x100000 then moves it there. While it
-- idles that is above the point of its way or above its place, while it attacks above the player.
-- Arguments: s[-4] 1 = follows the height of the player, s[-3] how far above, 0 = 500.
-- s[-2]: how far above, s[-1]: from the floor up to the wanted height.
-- script_int_a: the wanted height. script_short_a, script_short_b: 1 = idles, and the step of its way (see DoIdle).
script("hoverfl", "OBJ", function(self, s)
    s:reserve(4)
    s:set_script_name("hoverf")
    self.bottom_offset = idiv(self.height, 2) -- its position is the middle of the body
    local given_height = s[-3]
    s[-2] = s[-3]
    if given_height == 0 then
        s[-2] = 500
    end
    self.pos_y = self.pos_y - s[-2]
    while true do
        -- y grows downwards. Not nearer to the floor than that; but what comes next mostly sets the height anew.
        local height_above_floor = i32(self.floor_y - self.script_int_a)
        s[-1] = height_above_floor
        if height_above_floor < s[-2] then
            self.script_int_a = self.script_int_a - (s[-2] - s[-1])
        end
        if self.script_short_a ~= 1 then
            if s[-4] == 1 then
                local player_y = game.get_player_y()
                self.script_int_a = player_y - s[-2]
            end
        elseif self:get_waypoint_id(self.script_short_b) == 0 then
            self.script_int_a = self.home_pos_y - s[-2]
        else
            local point_y = self:get_waypoint_y(self.script_short_b)
            self.script_int_a = point_y - s[-2]
        end
        s:wait(4)
    end
end)
