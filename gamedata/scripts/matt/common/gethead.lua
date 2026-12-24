-- Script getHead (OBJ) of the item COMMON in MATT.
-- Blasto's head is pumped up by the ray of a saucer: it swells push by push until it bursts, or shrinks again when he
-- gets away. All parts run on the player; the saucer starts them. This one only makes bone 18, the head, ready.
-- bone_scale: size of the head, 4096 = usual.
script("getHead", "OBJ", function(self, s)
    if self.scaled_bone ~= 18 then
        self.scaled_bone = 18
        self.bone_scale_x = 4096
        self.bone_scale_y = 4096
        self.bone_scale_z = 4096
    end
end)

-- The sound of one push, a little after its beginning.
function part.play_pump_sound(self, s)
    s:wait(11)
    self:play_sound("bl01", 32)
end

-- One push of 15 frames: the head becomes 1680 larger and wobbles. At four times its size it bursts, which kills him.
-- s[-4]: not 0 = only a wobble without a sound and without the end; the saucers always give 0 or nothing.
-- s[-3]: frames left, s[-2]: the size without the wobble, s[-1]: the wobble, -4 to 3.
function part.pump_up(self, s)
    s:reserve(4)
    -- Flag 8192 while his head is off: he cannot pick up the shield then.
    self.flags = self.flags & -8193
    self:stop_script("pumpHed")
    s:set_script_name("pumpHed")
    if game.invulnerable ~= 0 then
        return
    end
    s[-3] = 15
    s[-2] = self.bone_scale_x
    if s[-4] == 0 and self.bone_scale_y + 1680 < 16384 then
        self:spawn(part.play_pump_sound)
    end
    while true do
        local frames_left = s[-3]
        s[-3] = s[-3] - 1
        if frames_left == 0 or self.health <= 0 then
            break
        end
        -- Fast at first, slower towards the end: 14 + 13 + ... + 0 = 105 times 16.
        s[-2] = s[-2] + s[-3] * 16
        if s[-3] == 0 then
            s[-1] = 0
        else
            s[-1] = (game.game_time & 7) - 4
        end
        local head_size = i32(s[-2] + i32(s[-3] * s[-3]) * 16 + i32(i32(i32(s[-3] * s[-1]) * s[-1]) * 16) * 2)
        self.bone_scale_y = head_size
        self.bone_scale_z = head_size
        self.bone_scale_x = head_size
        s:wait(1)
    end
    if s[-4] ~= 0 then
        self:spawn(part.shrink_back)
        return
    end
    if self.health <= 0 then
        return
    end
    if 16384 > self.bone_scale_x or game.invulnerable | game.level_ending ~= 0 then
        self:spawn(part.shrink_back)
        return
    end
    -- It bursts: size 0 lets the head disappear, bits and red smoke fly about.
    self:play_sound("bl01", 37)
    self.bone_scale_x = 0
    self.bone_scale_y = 0
    self.bone_scale_z = 0
    game.set_emitter_color(game.create_emitter(12, self.pos_x, self.pos_y - 600, self.pos_z, 12, 0), 255, 0, 0)
    game.set_emitter_color(game.create_emitter(2, self.pos_x, self.pos_y - 600, self.pos_z, 32, 0), 130, 0, 0)
    game.create_emitter(2, self.pos_x, self.pos_y - 600, self.pos_z, 12, 0)
    -- He runs about without a head for about 4 seconds: every half second 750 health go, with a spurt of red drops.
    while self.health > 0 do
        self.flags = self.flags | 8192
        self.health = self.health - 750
        game.set_emitter_color(game.create_emitter(15, self.pos_x, self.pos_y - 600, self.pos_z, 32, 0), 130, 0, 0)
        s:wait(15)
    end
    self.flags = self.flags & -8193
    game.controls_locked = 1
    -- Animation 15: dies.
    self:restart_anim(15)
end

-- The head shrinks slowly to its usual size. Ended by the next push; the shield (godmode) starts it too.
function part.shrink_back(self, s)
    s:set_script_name("pumpHed")
    while self.bone_scale_x > 4096 do
        self.bone_scale_x = self.bone_scale_x - 32
        self.bone_scale_y = self.bone_scale_x
        self.bone_scale_z = self.bone_scale_x
        s:wait(1)
    end
    -- No bone is scaled any more.
    self.scaled_bone = 0
end
