-- Script swim (OBJ) of the item COMMON in PATHS.
-- Keeps a swimming enemy (SCUBA, FISH) at its height for as long as it lives: that of the player while it is after
-- him, that of its waypoint or its home while it is idle, but never out of the water.
script("swim", "OBJ", function(self, s)
    -- s[-2]: the height it should have. s[-1]: not used.
    s:reserve(2)
    s:set_script_name("hover")
    -- 1/4096 of the speed is left along x and z, all of it along y.
    self:set_drag(1, 4096, 1)
    self:set_gravity(0)
    -- pos is now the middle of the body, not the feet.
    self.bottom_offset = idiv(self.height, 2)
    -- script_int_a: height of what it follows.
    self.script_int_a = self.pos_y
    self.vel_y = 10
    while true do
        -- param_b, without its last digit: a tenth of it is how much higher it swims (y grows downwards).
        s[-2] = self.script_int_a - idiv(self.param_b, 10)
        -- At least its own height and 100 more below the surface.
        if s[-2] < i32(self.water_y + self.height + 100) then
            s[-2] = self.water_y + self.height + 100
        end
        -- script_short_a: 1 = idle (DoIdle), script_short_b: number of the waypoint it goes to.
        if self.script_short_a ~= 1 then
            self.script_int_a = game.get_player_y()
        elseif self:get_waypoint_id(self.script_short_b) == 0 then
            self.script_int_a = self.home_pos_y
        else
            self.script_int_a = self:get_waypoint_y(self.script_short_b)
        end
        -- One unit faster towards it in each tick, 15 at most: it goes softly up and down.
        self.vel_y = self.vel_y + sign(i32(-(self.pos_y - s[-2])))
        self.vel_y = math.min(math.max(-15, self.vel_y), 15)
        s:wait(1)
    end
end)
