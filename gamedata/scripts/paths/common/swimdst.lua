-- Script swimdst (OBJ) of the item COMMON in PATHS.
-- Keeps a swimming enemy away from the player: when he comes too near, it stops what it does, turns away to one side,
-- swims off, turns back, shoots, and goes on where it was. Runs beside toside and swimjmp.
script("swimdst", "OBJ", function(self, s)
    -- s[-3]: the square of the distance that is too near. s[-2]: animation of shooting.
    -- s[-1]: 0 or 1, the side to which it turns away; changes each time.
    s:reserve(3)
    s:set_script_name("swimdst")
    while true do
        if self.player_distance_squared < s[-3] then
            -- Walls count now.
            self.collision_mask = self.collision_mask | 1
            self:pause_script("control")
            -- What is changed here is kept and put back below in the opposite order.
            -- script_short_b: step of the fight; 2 = swims away.
            s:hold(self.script_short_b)
            self:push_anim()
            self:push_turn_target()
            self.script_short_b = 2
            local old_forward_speed = self.forward_speed
            local old_collision_kind = self.collision_kind
            local old_hidden = self.hidden
            self:set_turn_divisor(3)
            local first_side = s[-1] & 1 == 0
            s:hold(old_forward_speed)
            s:hold(old_collision_kind)
            s:hold(old_hidden)
            -- shot_code only holds the new yaw: away from the player (half a turn, 2048) and 300 to 600 to the side.
            if first_side then
                local own_x = self.pos_x
                local from_player_x = i32(own_x - game.get_player_x())
                local own_z = self.pos_z
                self.shot_code = self:angle_to(from_player_x, own_z - game.get_player_z()) + 2048 & 4095
                local side_yaw = i32(self.shot_code + 300)
                self.shot_code = side_yaw + game.random(300) & 4095
            else
                local own_x = self.pos_x
                local from_player_x = i32(own_x - game.get_player_x())
                local own_z = self.pos_z
                self.shot_code = self:angle_to(from_player_x, own_z - game.get_player_z()) + 2048 & 4095
                local side_yaw = i32(self.shot_code - 300)
                self.shot_code = side_yaw - game.random(300) & 4095
            end
            self:turn_to_yaw(self.shot_code)
            -- Animation 16: swims fast. Movement mode 4: the player is under water.
            if game.movement_mode ~= 4 then
                self:set_anim(16)
                s:wait(2)
            else
                self:set_anim(16)
            end
            -- Away for three rounds of the animation, each ends early at a wall. script_short_c counts them.
            self.script_short_c = 3
            self.forward_speed = 70
            while true do
                local rounds_left = self.script_short_c
                self.script_short_c = self.script_short_c - 1
                if rounds_left == 0 then
                    break
                end
                -- Animation status 3: finished.
                while self.anim_status ~= 3 and self.wall_triangle == 0 do
                    s:wait(1)
                end
                s:wait(1)
            end
            self.forward_speed = 0
            s[-1] = s[-1] ~ 1
            -- Back to the player and a shot, while it drifts backwards (-10).
            self:set_turn_divisor(20)
            self:turn_to_player()
            s:wait(10)
            self:set_turn_divisor(3)
            self:set_anim(s[-2])
            s:push(-10)
            self:wait_anim_finished(0, s[-1])
            s:pop(1)
            self.hidden = s:take()
            self.collision_kind = s:take()
            self.forward_speed = s:take()
            self:pop_turn_target()
            self:pop_anim()
            self.script_short_b = s:take()
            self:resume_script("control")
        end
        s:wait(2)
    end
end)
