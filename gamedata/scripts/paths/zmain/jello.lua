-- Script jello (OBJ) of the item ZMAIN in PATHS.
-- The bomb of the swamp boss (shot 24, JELLO): flies in an arc, bounces a few times, turning over, then blinks twice
-- and explodes with a ring of light and a blast around it.
-- script_int_a: 50, 10 less with each bounce: how far it jumps aside, and how loud the bounce is.
-- script_int_c, script_int_b: speed of the fall in the last frame and in the one before.
script("jello", "OBJ", function(self, s)
    self:enable_sense_update()
    self:replace_sense_flags(0)
    self.collision_mask = 2
    self.collision_kind = 0
    self.no_object_collision = 1
    self.width = 200
    self.height = 200
    self.depth = 200
    -- 4096 = 1.0: no speed is lost.
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 20
    self:attach_shadow()
    self:on_event(part.on_touched_ground, event.touched_ground)
    self.script_int_a = 50
    self.script_int_b = 300
end)

-- After a bounce: falls faster and faster, and remembers how fast, since the ground takes the speed away.
function part.fall(self, s)
    self:stop_script("fall")
    s:set_script_name("fall")
    while self.vel_y < 300 do
        self.script_int_b = self.script_int_c
        self.script_int_c = self.vel_y
        self.vel_y = self.vel_y + 20
        s:wait(1)
    end
end

-- Turns over forwards for ever. s[-1]: angle for each frame.
function part.rotx(self, s)
    s:reserve(1)
    self:stop_script("rotX")
    s:set_script_name("rotX")
    while true do
        self.rot_x = self.rot_x + s[-1]
        s:wait(1)
    end
end

-- Turns over sideways for ever. s[-1]: angle for each frame.
function part.rotz(self, s)
    s:reserve(1)
    self:stop_script("rotZ")
    s:set_script_name("rotZ")
    while true do
        self.rot_z = self.rot_z + s[-1]
        s:wait(1)
    end
end

-- Bounces up with half the speed it fell with, or goes over to explode when it is slow or has bounced five times.
function part.on_touched_ground(self, s)
    self.gravity = 0
    self.vel_y = -sar(self.script_int_b, 1)
    local sound_bank = game.get_main_sound_bank()
    game.play_sound_with_volume(sound_bank, 20, self.script_int_a + 70)
    -- 3/8 of the speed sideways is left.
    self.vel_x = sar(self.vel_x, 3)
    self.vel_z = sar(self.vel_z, 3)
    self.vel_x = self.vel_x * 3
    self.vel_z = self.vel_z * 3
    if self.script_int_a > 0 then
        self.script_int_a = self.script_int_a - 10
    end
    if i32(math.abs(self.vel_y)) < 90 or self.script_int_a == 0 then
        self:spawn(part.explode)
        return
    end
    -- And a little to somewhere else.
    local side_speed = game.random(self.script_int_a << 1)
    self.vel_x = self.vel_x + (side_speed - self.script_int_a)
    side_speed = game.random(self.script_int_a << 1)
    self.vel_z = self.vel_z + (side_speed - self.script_int_a)
    self:spawn(part.rotx, game.random(200) - 100)
    self:spawn(part.rotz, game.random(200) - 100)
    s:wait(2)
    self:on_event(part.on_touched_ground, event.touched_ground)
    self:spawn(part.fall)
end

-- Lies still and blinks, then explodes. script_int_a: counts the blinks.
-- s[-2]: the flare, then the frames of the explosion. s[-1]: colour of the ring.
function part.explode(self, s)
    s:reserve(2)
    self:stop_script("draw")
    self:stop_script("rotX")
    self:stop_script("rotZ")
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.script_int_a = 3
    s:wait(3)
    while true do
        self.script_int_a = self.script_int_a - 1
        if self.script_int_a == 0 then
            break
        end
        -- A flare that fades (5), and a sound that runs for 3 frames; 1234 is the number of this loop sound.
        local flare = self:create_billboard(5, self.pos_x, self.pos_y, self.pos_z, 0)
        s[-2] = flare
        game.set_billboard_size(flare, 80)
        game.set_billboard_color(s[-2], 0, 120, 120)
        self:start_loop_sound(game.get_main_sound_bank(), 60, 1234)
        s:wait(3)
        self:stop_loop_sound(1234)
        s:wait(9)
    end
    -- For this shot only the sound; the picture follows: an explosion (1), smoke (9), splinters (8).
    self:explode_shot()
    self.hidden = 1
    self.floor_found = 0
    self:stop_script("rotX")
    self:stop_script("rotZ")
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0), 100)
    game.set_emitter_color(game.create_emitter(9, self.pos_x, self.pos_y, self.pos_z, 16, 0), 50, 90, 115)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 32, 0), 28, 150, 56)
    -- A ring that grows by 200 and gets brighter in each of 10 frames. Its colour is 0xRRGGBB00.
    s[-2] = 0
    while true do
        local still_growing = b2i(s[-2] < 10)
        s[-2] = s[-2] + 1
        if still_growing == 0 then
            break
        end
        s[-1] = i32(s[-2] << 24) | i32(i32(s[-2] * 7) << 16) | i32(i32(s[-2] * 4) << 8)
        game.draw_energy_ring(200 * s[-2], 25, s[-1], s[-1], self.pos_x, self.pos_y - 100, self.pos_z, 2, 10, 0)
        s:wait(1)
    end
    -- The blast: for one frame it is an enemy's shot (8) of 2300 to each side with a damage of 1500.
    self.collision_kind = 8
    self.width = 2300
    self.height = 2300
    self.depth = 2300
    self.collision_mask = 4
    self.damage = 1500
    game.draw_energy_ring(150 * s[-2], 25, s[-1], s[-1], self.pos_x, self.pos_y - 100, self.pos_z, 2, 10, 0)
    s:wait(1)
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    self.collision_mask = 0
    self.collision_kind = 0
    self:remove_self()
end
