-- Script fishin (OBJ) of the item COMMON in PATHS.
-- How a fish attacks: DoChase calls it. It swims off, comes back, swings from side to side and then shoots forward
-- until it has touched Blasto; over and over. It hurts only during that last part.
-- Arguments: two animations that are not used; they are in s[-5] and s[-4]. s[-3]: direction to swim off.
-- s[-2]: 1 only in the first round, s[-1]: how much its bite hurts.
-- script_short_c: how often it still turns while swimming off, script_short_d: 1 = has touched Blasto.
script("fishin", "OBJ", function(self, s)
    s:reserve(5)
    s[-2] = 1
    self:set_turn_divisor(6)
    self:turn_to_player()
    s:wait(4)
    self:on_event(part.on_touch, event.used, 1)
    s[-1] = self.damage
    self.damage = 0
    while true do
        -- The distance is never below 0: the first round is the short one at the end, all others attack.
        if 0 >= self.player_distance_squared or s[-2] == 0 then
            -- Swims off, away from where it looks (2048 = half a turn); every third time by chance up to 45 degrees
            -- to one side.
            s[-3] = self.rot_y + 2048 & 4095
            self:turn_to_yaw(s[-3])
            self.script_short_c = 8
            while true do
                local turns_left = self.script_short_c
                self.script_short_c = self.script_short_c - 1
                if turns_left == 0 then
                    break
                end
                if imod(self.script_short_c, 3) == 0 then
                    local yaw = self.rot_y
                    self:turn_to_yaw(4095 & yaw + game.random(1024) - 512)
                end
                self:set_anim(16)
                self:wait_anim_finished()
                s:wait(1)
            end
            -- Turns slowly to Blasto.
            self:set_turn_divisor(20)
            self:turn_to_player()
            s:wait(15)
            self:set_turn_divisor(6)
            self:set_anim(0)
            s:wait(5)
            -- Swings to one side, to the other and back.
            self.collision_mask = self.collision_mask | 1
            self.local_vel_x = 75
            s:wait(15)
            self.local_vel_x = -75
            s:wait(30)
            self.local_vel_x = 75
            s:wait(3)
            self:set_anim(16)
            self.forward_speed = 40
            s:wait(12)
            -- Attacks until it touches him.
            self.local_vel_x = 0
            self.script_short_d = 0
            self:turn_to_player()
            self.collision_mask = self.collision_mask | 1
            self.damage = s[-1]
            self:set_anim(16)
            self.forward_speed = 95
            while self.script_short_d == 0 do
                s:wait(1)
            end
            game.create_emitter(2, self.pos_x, self.pos_y, self.pos_z, 16, 0) -- a red cloud
            local sound_bank = game.get_enemy_sound_bank()
            self:play_sound(sound_bank, 7 + game.random(3))
            self.damage = 0
            self.forward_speed = 0
        else
            self.collision_mask = self.collision_mask | 1
            self:set_anim(16)
            self.forward_speed = 20
            s:wait(10)
            self.forward_speed = 0
        end
        s[-2] = 0
        s:wait(1)
    end
end)

-- Somebody touches it (s[-1]): Blasto has been bitten.
function part.on_touch(self, s)
    s:reserve(1)
    if s[-1] == game.player then
        self.script_short_d = 1
    end
end
