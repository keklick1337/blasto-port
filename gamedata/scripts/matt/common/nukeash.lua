-- Script nukeash (OBJ) of the item COMMON in MATT.
-- Started by a nuke on every enemy it reaches: the enemy becomes a stiff figure that the blast tears to pieces and
-- carries away. s[-9]: the nuke. s[-8]: 1 = turns white first. s[-7]: 1 = the costly way with flying pieces, for the
-- two nearest enemies in sight. s[-6]: the enemy is in the picture.
-- s[-5]: how fast the pieces sink and turn dark. s[-4], s[-3]: push away from the nuke in x and z. s[-2]: a counter.
-- s[-1]: the emitter of the cheap way.
script("nukeash", "OBJ", function(self, s)
    s:reserve(9)
    -- Flag 2: such a figure dies by its own script.
    if self.flags & 2 ~= 0 then
        self.health = 0
        self:raise_event(event.killed)
        return
    end
    self:pause_scripts()
    self:clear_sense_flags(16)
    -- Flag 0x10000: chgshot has given it the glows of a charged gun, which have to go.
    if self.flags & 65536 ~= 0 then
        game.destroy_billboards(self.billboards)
        self.billboards = 0
    end
    self.damage = 0
    -- Stays in its present direction.
    self:turn_to_yaw(self.rot_y)
    self.object_a = s[-9]
    -- The vector from the nuke to the enemy, made 20 times smaller, then turned round: 160 less that, times 4. So those
    -- near the nuke get the strongest push. In the direction x and z are treated apart.
    s[-4] = self.pos_x - self.object_a.pos_x
    s[-3] = self.pos_z - self.object_a.pos_z
    s[-4] = idiv(i32(140 * s[-4]), 2800)
    s[-3] = idiv(i32(140 * s[-3]), 2800)
    s[-4] = sign(s[-4]) * 160 - s[-4]
    s[-3] = sign(s[-3]) * 160 - s[-3]
    s[-4] = s[-4] << 2
    s[-3] = s[-3] << 2
    self:set_respawn_delay(-1)
    -- Takes the place of the enemy's own death.
    self:stop_script("die")
    s:set_script_name("die")
    self:stop_script("control")
    self:clear_sense_flags(65536)
    self.forward_speed = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self:set_drag(4096, 4096, 4096)
    self.vel_x = 0
    self.vel_z = 0
    -- The costly way: a stiff white ghost for 10 frames, then the pieces fly.
    if s[-7] ~= 0 then
        self:freeze_pose()
        if s[-8] ~= 0 then
            self:tint_model(255, 255, 255, 1)
        end
        s:wait(10)
        s[-2] = 2
        s[-5] = 0
        self.floor_found = 0
        -- One step at full push, which gets a quarter weaker ...
        while true do
            s[-2] = s[-2] - 1
            if s[-2] == 0 then
                break
            end
            self:shatter_model(2, s[-5], s[-4], s[-3])
            s[-4] = s[-4] - idiv(s[-4], 4)
            s[-3] = s[-3] - idiv(s[-3], 4)
            s:wait(1)
        end
        -- ... and three more, halved each time. s[-5] stays 0: the pieces do not sink yet and keep their colour.
        s[-2] = 4
        while true do
            s[-2] = s[-2] - 1
            if s[-2] == 0 then
                break
            end
            self:shatter_model(2, s[-5], s[-4], s[-3])
            s[-4] = s[-4] - idiv(s[-4], 2)
            s[-3] = s[-3] - idiv(s[-3], 2)
            s:wait(1)
        end
        -- Then, without a push, they sink and turn dark, quicker and quicker, for 10 frames.
        while s[-5] < 200 do
            local sink_speed = i32(s[-5] + 20)
            s[-5] = sink_speed
            self:shatter_model(2, sink_speed, 0, 0)
            s:wait(1)
        end
    elseif s[-6] ~= 0 then
        -- The cheap way for those in the picture: grey splinters for 20 frames, beside the place of the enemy.
        self.hidden = 1
        s[-1] = game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 16, 0)
        game.set_emitter_color(s[-1], 160, 160, 160)
        s[-2] = 20
        s[-4] = sar(s[-4], 2)
        s[-3] = sar(s[-3], 2)
        while true do
            local frames_left = s[-2]
            s[-2] = s[-2] - 1
            if frames_left == 0 then
                break
            end
            game.set_emitter_pos(s[-1], self.pos_x + s[-4], self.pos_y, self.pos_z + s[-3])
            s:wait(1)
        end
    end
    self:remove_self()
end)
