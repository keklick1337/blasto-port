-- Script float (OBJ) of the item COMMON in PATHS.
-- Something floats along its way of up to 8 points and waits at each. At a point with the action 17 it stays, comes
-- down after three seconds, and goes on when it touches the ground. No script starts it.
-- param_a: ticks it waits at a point. script_int_a: the height it hovers at.
-- script_short_b, script_short_c: step and direction to go on with after a stay.
-- s[-4]: the step, s[-3]: 1 forwards, -1 backwards. s[-5]: the step before, not used. s[-2]: action of the step.
-- s[-1]: a distance, without effect.
script("float", "OBJ", function(self, s)
    s:reserve(5)
    self.forward_speed = 0
    game.debug_print("floating!")
    self:replace_sense_flags(16) -- only turns
    s[-4] = self.script_short_b
    s[-3] = self.script_short_c
    if self:get_waypoint_id(0) == 0 then
        s[-4] = -2 -- has no way
    end
    while -1 < s[-4] and s[-4] < 8 do
        self.script_int_a = self:get_waypoint_y(s[-4])
        self:turn_to_waypoint(s[-4])
        self.forward_speed = 40
        s[-1] = self:distance_squared_to_waypoint(s[-4])
        self:wait_near_waypoint(s[-4], s[-1])
        self.forward_speed = 0
        s:wait(self.param_a + 1)
        if i32(math.abs(i32(self.pos_y - self.script_int_a))) > 400 then
            s:wait(4) -- still far too high or low
        end
        s[-2] = self:get_waypoint_id(s[-4] + 8) -- 8 to 15 are the actions
        if s[-2] < 128 then
            local action = s[-2]
            if action ~= 1 then
                if action == 2 then -- begin again
                    s[-3] = 1
                    s[-4] = -1
                elseif action == 17 then -- stay: makes the step -2, which ends the loop
                    self.script_short_c = s[-3]
                    self.script_short_b = s[-4] + s[-3]
                    s[-4] = -2 - s[-3]
                end
            else -- 1: go back
                s[-3] = -s[-3]
            end
        end
        s[-5] = s[-4]
        s[-4] = s[-4] + s[-3]
        if s[-4] == -1 then
            s[-4] = 0
            s[-3] = -s[-3]
        end
        s:wait(1)
    end
    s:wait(90)
    self:on_event(at("float"), event.touched_ground)
end)
