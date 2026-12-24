-- Script swimjmp (OBJ) of the item COMMON in PATHS.
-- A way to fight for swimming enemies, chosen by param_a = 7 (DoChase): stops, shoots, darts to the left
-- or right of the player, turns to him, and again. While it darts and he is not under water himself, it cannot be hit.
script("swimjmp", "OBJ", function(self, s)
    -- s[-8]: animation of raising the gun, not used. s[-7]: animation of shooting.
    -- s[-6]: the square of a distance of 5500 to 7500, s[-5]: 1 = it is under water; both are never read.
    -- s[-4]: not used. s[-3]: the square of the distance it keeps. s[-2]: 0 or 1, the side it darts to.
    -- s[-1]: rounds of the swimming animation still to go.
    s:reserve(8)
    if self.water_y >= self.pos_y then
        s[-5] = 0
    else
        s[-5] = 1
    end
    s[-6] = 5500 + game.random(2000)
    -- 2500 squared: swimdst takes over when the player is nearer.
    s[-3] = 6250000
    self:spawn_sibling(at("swimdst"), s[-3], s[-7])
    s[-6] = s[-6] * s[-6]
    self:set_turn_divisor(6)
    self:turn_to_player()
    while true do
        -- script_short_b: step of the fight; 4 = stops and shoots.
        self.script_short_b = 4
        self.collision_mask = self.collision_mask & -2
        self.forward_speed = 0
        self:set_anim(s[-7])
        self:wait_anim_finished()
        -- shot_code only holds the new yaw: to the player, 300 (about 26 degrees) past him on the one or other side.
        local own_x = self.pos_x
        local from_player_x = i32(own_x - game.get_player_x())
        local own_z = self.pos_z
        self.shot_code = self:angle_to(from_player_x, own_z - game.get_player_z()) & 4095
        if s[-2] & 1 == 0 then
            self.shot_code = self.shot_code + 300 & 4095
        else
            self.shot_code = self.shot_code - 300 & 4095
        end
        s[-2] = s[-2] ~ 1
        self:turn_to_yaw(self.shot_code)
        self.collision_mask = self.collision_mask | 1
        self.forward_speed = 70
        -- Movement mode 4: the player is under water. If he is not, it is no enemy for shots (kind 0) for this time.
        if game.movement_mode ~= 4 then
            self:set_anim(16)
            s:wait(2)
            self.collision_kind = 0
        else
            self:set_anim(16)
        end
        -- Two rounds of the animation (status 3: finished), each ends early at a wall.
        s[-1] = 2
        while true do
            local rounds_left = s[-1]
            s[-1] = s[-1] - 1
            if rounds_left == 0 then
                break
            end
            while self.anim_status ~= 3 and self.wall_triangle == 0 do
                s:wait(1)
            end
            s:wait(1)
        end
        self:turn_to_player()
        self.forward_speed = 0
        -- Kind 2: an enemy again.
        self.collision_kind = 2
        s:wait(1)
    end
end)
