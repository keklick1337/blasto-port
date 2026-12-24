-- Script toside (OBJ) of the item COMMON in PATHS.
-- A way to fight, chosen by param_a = 8 or 13 (DoChase): comes up to the player, then shoots and dodges in turn to the
-- one and the other side. walkdst or swimdst, beside it, keep the distance. Goes on for ever.
script("toside", "OBJ", function(self, s)
    -- s[-7]: animation of raising the gun, s[-6]: animation of shooting.
    -- s[-5]: the square of the distance from which it shoots. s[-4]: 1 = it is under water.
    -- s[-3], s[-1]: not used. s[-2]: the square of the distance that is too near.
    s:reserve(7)
    if self.water_y >= self.pos_y then
        s[-4] = 0
    else
        s[-4] = 1
    end
    if s[-4] == 0 then
        -- On land: shoots from 2000 to 3000, nearer than 1700 is too near.
        s[-5] = 2000 + game.random(1000)
        s[-2] = 2890000
        self:spawn_sibling(at("walkdst"), s[-2], s[-6])
    else
        -- Under water: shoots from 5500 to 7500, nearer than 4500 is too near.
        s[-5] = 5500 + game.random(2000)
        s[-2] = 20250000
        self:spawn_sibling(at("swimdst"), s[-2], s[-6])
    end
    s[-5] = s[-5] * s[-5]
    self:set_turn_divisor(6)
    self:turn_to_player()
    while true do
        if self.player_distance_squared <= s[-5] then
            -- Four shots, after each a dodge: animations 8, 9, 9, 8, so that it ends about where it began. Walls (bit
            -- 1 of the mask) count only during the dodges. script_short_b: step of the fight; 4 = shoots.
            self.script_short_b = 4
            self.collision_mask = self.collision_mask & -2
            self.forward_speed = 0
            self:turn_to_player()
            self:set_anim(s[-7])
            self:wait_anim_finished()
            self:set_anim(s[-6])
            self:wait_anim_finished()
            self.collision_mask = self.collision_mask | 1
            self:set_anim(8)
            self:wait_anim_finished()
            self.collision_mask = self.collision_mask & -2
            self:set_anim(s[-7])
            self:wait_anim_finished()
            self:set_anim(s[-6])
            self:wait_anim_finished()
            self.collision_mask = self.collision_mask | 1
            self:set_anim(9)
            self:wait_anim_finished()
            self.collision_mask = self.collision_mask & -2
            self:set_anim(s[-7])
            self:wait_anim_finished()
            self:set_anim(s[-6])
            self:wait_anim_finished()
            self.collision_mask = self.collision_mask | 1
            self:set_anim(9)
            self:wait_anim_finished()
            self.collision_mask = self.collision_mask & -2
            self:set_anim(s[-7])
            self:wait_anim_finished()
            self:set_anim(s[-6])
            self:wait_anim_finished()
            self.collision_mask = self.collision_mask | 1
            self:set_anim(8)
            self:wait_anim_finished()
            self.collision_mask = self.collision_mask & -2
        else
            -- Too far away: runs to him (animation 16), after animation 4 when it stood before. Step 1.
            self.script_short_b = 1
            self.collision_mask = self.collision_mask | 1
            self.forward_speed = 0
            self:turn_to_player()
            if self.anim_id ~= 16 then
                self:set_anim(4)
                self:wait_anim_finished()
            end
            self:set_anim(16)
            s:wait(10)
        end
        s:wait(1)
    end
end)
