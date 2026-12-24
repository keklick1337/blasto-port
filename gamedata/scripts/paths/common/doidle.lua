-- Script DoIdle (OBJ) of the item COMMON in PATHS.
-- What an enemy does while he has not noticed Blasto: walks his way of up to 8 steps, over and over. Each step has a
-- point of the level (0 = none, he stays at home) and an action:
--    0      nothing special             1      from here the way goes on backwards
--    2      begin again with step 0     17     stay here for good
--    3-16   play an animation once      18     the action of the next step, which is then perhaps left out
--    64     only look where the point looks
--    65-71  start an animation, look where the point looks and go on at once
--    128 and more: not for idling, DoChase uses 253 and 254
-- The animations: 0 to 2 stand about, 7 shout, 8 and 9 jump aside, 10 take cover, 11 walk, 12 and 13 fire, 14 is hit,
-- 15 die, 16 run.
-- script_short_a: 1 = idles, 2 = attacks. script_short_b: the present step, for the scripts that set the height of
-- flying and swimming things. Bit 1 of script_int_d: he stands on a platform.
-- s[-9]: the step, s[-8]: 1 forwards, -1 backwards, 0 stays. s[-7]: point of the step, s[-6]: its action.
-- s[-4]: the step before, s[-2]: direction he looked at the start, s[-1]: a distance.
script("DoIdle", "OBJ", function(self, s)
    s:reserve(9)
    if self.script_short_a == 1 then
        return
    end
    if self.sense_results & 3 ~= 0 and self.script_short_a == 2 then
        return -- still sees Blasto or has him near
    end
    self:stop_script("control")
    s:set_script_name("control")
    self.script_short_a = 1
    if self.script_int_d & 1 ~= 0 then
        self.collision_mask = self.collision_mask | 128 -- floors of platforms carry him
    end
    self.collision_mask = self.collision_mask & -2 -- walls do not stop him
    self.collision_interval = 0
    self:set_turn_divisor(8)
    s[-4] = -1
    s[-2] = self.rot_y
    self:turn_to_yaw(s[-2])
    while true do
        s[-9] = 0
        s[-8] = 1
        while -1 < s[-9] and s[-9] < 8 do
            self.script_short_b = s[-9]
            s[-6] = self:get_waypoint_id(s[-9] + 8) -- 8 to 15 are the actions
            if s[-6] < 128 then
                if s[-6] == 18 then
                    -- Takes the action of the next step, and by chance also goes on to it.
                    s[-6] = self:get_waypoint_id(s[-9] + 8 + s[-8] & 15)
                    local steps_on = game.random(2)
                    s[-9] = s[-9] + i32(steps_on * s[-8])
                end
                s[-7] = self:get_waypoint_id(s[-9])
                if s[-7] == 0 then
                    -- No point: stays at home, or in the middle of the platform he stands on. The step is 1 / 2048 of
                    -- the way; nearer than 2048 units that is at once.
                    self:turn_to_yaw(s[-2])
                    if self.ground_actor ~= 0 then
                        self.object_b = self.ground_actor
                        self.pos_x = game.approach(self.pos_x, self.object_b.pos_x, 2048)
                        self.pos_z = game.approach(self.pos_z, self.object_b.pos_z, 2048)
                    else
                        self.pos_x = game.approach(self.pos_x, self.home_pos_x, 2048)
                        self.pos_z = game.approach(self.pos_z, self.home_pos_z, 2048)
                    end
                    s:wait(1)
                else
                    -- Walks there, unless the action is one of 64 and more, or he is there already.
                    local action_needs_walk = s[-6] & 64 == 0
                    local is_other_step = s[-9] ~= s[-4]
                    local distance_squared = self:distance_squared_to_waypoint(s[-9])
                    s[-1] = distance_squared
                    local is_far = game.get_far_distance() < distance_squared -- more than 200 units
                    if not action_needs_walk or (not is_other_step or (not is_far or s[-6] == 17)) then
                        self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                        s:wait(1)
                    else
                        self:turn_to_waypoint(s[-9])
                        self:set_anim(11)
                        s[-1] = 0
                        s:wait(1)
                        self:wait_near_waypoint(s[-9], s[-1])
                    end
                end
                if s[-6] >= 65 then
                    -- Starts the animation and goes on at once.
                    local action = s[-6]
                    if action == 65 then
                        self:set_anim(0)
                        self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                    elseif action == 66 then
                        self:set_anim(1)
                        self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                    elseif action == 67 then
                        self:set_anim(2)
                        self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                    elseif action == 68 then
                        self:set_anim(7)
                        self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                    elseif action == 69 then
                        self:set_anim(8)
                        self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                    elseif action == 70 then
                        self:set_anim(9)
                        self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                    elseif action == 71 then
                        self:set_anim(10)
                        self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                    end
                else
                    -- Plays the animation to its end.
                    local action = s[-6]
                    if action ~= 0 then
                        if action == 3 then
                            self:set_anim(0)
                            self:wait_anim_finished()
                        elseif action == 4 then
                            self:set_anim(1)
                            self:wait_anim_finished()
                        elseif action == 5 then
                            self:set_anim(2)
                            self:wait_anim_finished()
                        elseif action == 6 then
                            self:set_anim(7)
                            self:wait_anim_finished()
                        elseif action == 7 then
                            self:set_anim(8)
                            self:wait_anim_finished()
                        elseif action == 8 then
                            self:set_anim(9)
                            self:wait_anim_finished()
                        elseif action == 9 then
                            self:set_anim(10)
                            self:wait_anim_finished()
                        elseif action == 10 then
                            self:set_anim(16)
                            self:wait_anim_finished()
                        elseif action == 11 then
                            self:set_anim(0)
                            self:wait_anim_finished()
                        elseif action == 12 then
                            self:set_anim(12)
                            self:wait_anim_finished()
                        elseif action == 13 then
                            self:set_anim(13)
                            self:wait_anim_finished()
                        elseif action == 14 then
                            self:set_anim(15)
                            self:wait_anim_finished()
                        elseif action == 15 then
                            self:set_anim(14)
                            self:wait_anim_finished()
                        elseif action == 16 then
                            self:set_anim(11)
                            self:wait_anim_finished()
                        elseif action ~= 1 then
                            if action == 2 then
                                s[-8] = 1
                                s[-9] = -1 -- the addition below makes it step 0
                            elseif action ~= 64 then
                                if action == 17 then
                                    -- Stays: goes to the point and comes back to this step again and again.
                                    s[-8] = 0
                                    local point_x = self:get_waypoint_x(s[-9])
                                    self.pos_x = game.approach(self.pos_x, point_x, 2048)
                                    local point_z = self:get_waypoint_z(s[-9])
                                    self.pos_z = game.approach(self.pos_z, point_z, 2048)
                                    self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                                    self:wait_anim_finished()
                                end
                            else
                                self:turn_to_yaw(self:get_waypoint_value(s[-9]))
                            end
                        else
                            s[-8] = -s[-8]
                        end
                    elseif s[-7] == 0 then
                        self:set_anim(0)
                        self:wait_anim_finished()
                    end
                end
            end
            s[-4] = s[-9]
            s[-9] = s[-9] + s[-8]
        end
        s:wait(1)
    end
end)
