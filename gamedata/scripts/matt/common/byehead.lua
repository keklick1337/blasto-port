-- Script BYEHEAD (OBJ) of the item COMMON in MATT.
-- An enemy whose head (or another weak spot) was shot off by a charged pistol: he stays up without it, drops
-- spurt out of the place a few times, then he falls and is gone.
-- The game starts it with s[-6]: height of the place above his position, s[-5]: how often it spurts after the first
-- time, s[-4]: the bone, 0 = he bursts at once, s[-3]: colour of the drops (0xRRGGBB00) and type of their emitter.
script("BYEHEAD", "OBJ", function(self, s)
    local _
    s:reserve(6)
    self.health = 0
    self:pause_scripts()
    self:set_respawn_delay(-1)
    -- Nobody notices him any more. Flag 128: no second shot into the head; flag 1 (weak shots bounce off) goes away.
    self.collision_kind = 0
    self.flags = self.flags | 128
    self.flags = self.flags & -2
    -- Flag 65536: he was just charging a shot and has a glow for it (chgshot).
    if self.flags & 65536 ~= 0 then
        game.destroy_billboards(self.billboards)
        self.billboards = 0
    end
    self.floor_found = 0
    self.damage = 0
    -- Keeps the direction he looks in.
    self:turn_to_yaw(self.rot_y)
    if s[-4] == 0 then
        self:spawn(part.burst, s[-3])
    end
    -- Animation 18: still on his feet.
    self:set_anim(18)
    -- s[-2]: a small dark red explosion at the neck.
    s[-2] = self:create_billboard(28, self.pos_x, self.pos_y - s[-6], self.pos_z, 0)
    game.set_billboard_size(s[-2], 25)
    game.set_billboard_color(s[-2], 90, 20, 20)
    while true do
        if self.being_removed ~= 0 then
            return
        end
        -- Green drops, and the sound a little higher or lower each time. s[-1]: its pitch.
        game.create_emitter(15, self.pos_x, self.pos_y - s[-6], self.pos_z, 16, 0)
        s[-1] = game.get_sound_pitch("bl01", 36, -1)
        local pitch_change = i32(game.random(7) - 3)
        s[-1] = s[-1] + pitch_change
        game.slide_sound_pitch("bl01", 36, s[-1], 0, 2)
        self:play_sound("bl01", 36)
        local was_last = b2i(s[-5] <= 0)
        s[-5] = s[-5] - 1
        if was_last ~= 0 then
            break
        end
        s:wait(10)
    end
    -- Now he falls: the other scripts end, he collides with walls and floors only.
    self:remove_trigger(event.killed)
    self:stop_script("die")
    s:set_script_name("die")
    self:stop_script("control")
    self:stop_script("hit")
    self.collision_mask = self.collision_mask | 3
    s:wait(1)
    -- Sense 65536 runs the animation. 17: falls down.
    self:replace_sense_flags(65536)
    self.damage = 0
    self:set_anim(17, 1)
    self:wait_anim_finished()
    self.floor_found = 0
    -- Flag 16 (the hover board has it): gone without the pause.
    if self:get_actor_flags() & 16 == 0 then
        s:wait(10)
    end
    self:replace_sense_flags(0)
    self:set_respawn_delay(-1)
    local body_x = self.pos_x
    local body_y = self.pos_y
    local body_z = self.pos_z
    -- The effect belongs to the game, so it goes on when this actor is gone.
    local world = s:with(game)
    world:spawn(at("diefx"), body_x, body_y, body_z)
    _ = s:end_with()
    self:remove_self()
end)

-- The whole body bursts at once instead. s[-2]: colour and emitter as above, s[-1]: the billboard, then the emitter.
function part.burst(self, s)
    s:reserve(2)
    s[-1] = self:create_billboard(28, self.pos_x, self.pos_y - sar(self.height, 2), self.pos_z, 0)
    game.set_billboard_size(s[-1], 35)
    game.set_billboard_color(s[-1], 90, 20, 20)
    s[-1] = game.create_emitter(s[-2] & 255, self.pos_x, self.pos_y - sar(self.height, 1), self.pos_z, 16, 0)
    -- The emitter number alone makes this true as well, so without a colour the drops are black (except number 0).
    if s[-2] & 2147483647 ~= 0 then
        game.set_emitter_color(s[-1], sar(s[-2], 24) & 255, sar(s[-2], 16) & 255, sar(s[-2], 8) & 255)
    end
    self:play_sound("bl01", 36)
    self:remove_self()
end
