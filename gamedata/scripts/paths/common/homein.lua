-- Script homein (OBJ) of the item COMMON in PATHS.
-- The usual attack: runs after the target until it is near enough, stops, shoots, and moves aside after some shots
-- (RunOff). DoChase calls it, hopleft starts it. It does not end by itself.
-- Arguments: s[-14] animation that raises the weapon, s[-13] the one that fires it, s[-12] the target.
-- Bits of script_int_d: 2 lives in water, shoots from further away. 4 = moves aside in a fixed way instead of by
-- chance; then 8 = after every shot, else after every second one, and 16 = takes cover (move 7), else to the two
-- sides in turn (moves 0 and 1).
-- s[-10]: square of the distance to shoot from. s[-7]: 1 = shoots though the target is further away.
-- s[-5]: shots until it moves aside. s[-3]: the move for RunOff, -1 = any. s[-2]: speed at a shot, negative is
-- backwards. s[-1]: what changes s[-3] each time. s[-11], s[-9], s[-8], s[-6] are not used.
script("homein", "OBJ", function(self, s)
    s:reserve(14)
    -- s[-4] is always 0 here: every shot pushes back by 20.
    if s[-4] == 0 then
        s[-2] = -20
    else
        s[-2] = -50
    end
    self:set_turn_divisor(3)
    self:turn_to_actor(s[-12])
    s:wait(2)
    self:set_anim(s[-14])
    self:wait_anim_finished()
    self:set_anim(s[-13])
    self:wait_anim_finished(0, s[-2])
    self:set_turn_divisor(6)
    s[-10] = 3000 + game.random(2000)
    local lives_in_water = self.script_int_d & 2
    s[-4] = lives_in_water
    if lives_in_water ~= 0 then
        s[-10] = s[-10] + 4000
    end
    s[-10] = s[-10] * s[-10]
    s[-11] = 1
    s:wait(10)
    s[-1] = 0
    if self.script_int_d & 4 == 0 then
        s[-3] = -1
        s[-5] = 2 + game.random(4)
    else
        s[-5] = (self.script_int_d & 8) >> 3 ~ 1 -- 0 with bit 8, else 1
        if self.script_int_d & 16 == 0 then
            s[-3] = 0
            s[-1] = 1 -- moves 0 and 1 in turn
        else
            s[-3] = 7
        end
    end
    s[-7] = 0
    while true do
        local distance_squared = self:distance_squared_to_actor(s[-12])
        if distance_squared <= s[-10] or s[-7] ~= 0 then
            -- Near enough: stops and shoots.
            self.forward_speed = 0
            if self.anim_id ~= s[-13] then
                self:set_anim(s[-14])
                self:wait_anim_finished()
            end
            self:set_anim(s[-13])
            s:wait(7)
            self:turn_to_yaw(self.rot_y) -- does not follow the target while it fires
            local distance_now = self:distance_squared_to_actor(s[-12])
            -- The second condition is always true: script_value_194 is 50000000.
            if distance_now >= i32(s[-10] - 2250000) and self.script_value_194 >= i32(self.depth * self.depth * 3) then
                self.collision_mask = self.collision_mask & -2 -- without walls
                self:wait_anim_finished()
            else
                self.collision_mask = self.collision_mask | 1 -- with walls, as the shot pushes it back
                self:wait_anim_finished(0, s[-2])
            end
            self:turn_to_actor(s[-12])
            s[-5] = s[-5] - 1
            if s[-5] < 0 then
                if -1 >= s[-3] then
                    s[-5] = 2 + game.random(4)
                else
                    s[-5] = (self.script_int_d & 8) >> 3 ~ 1
                    s[-3] = s[-3] ~ s[-1]
                end
                s:take_signal()
                self:spawn_child("RunOff", s[-3])
                s:wait_signal()
            end
            local distance_after_shot = self:distance_squared_to_actor(s[-12])
            if distance_after_shot < s[-10] then
                s[-7] = 0
            end
        else
            -- Too far: runs after the target.
            self.collision_mask = self.collision_mask | 1
            self:turn_to_actor(s[-12])
            self.forward_speed = 0
            self:set_anim(16)
            s:wait(15)
            if self.sense_results & 262144 ~= 0 then
                s[-7] = 1 -- cannot follow, its ground (or water) ends here: shoots from where it is
            end
        end
        s:wait(1)
    end
end)
