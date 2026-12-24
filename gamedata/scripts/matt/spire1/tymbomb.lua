-- Script tymbomb (OBJ) of the item SPIRE1 in MATT.
-- The time bomb a saucer drops (shot 23). It falls, bounces and rolls, lower each time. When it lies still it blinks
-- and beeps faster and faster, then it explodes.
-- script_int_a: how lively it still bounces, 50 at first and 10 less with every bounce; later the count of the fuse.
script("tymbomb", "OBJ", function(self, s)
    self:enable_sense_update()
    self:replace_sense_flags(0)
    self.collision_mask = 7 -- walls, floors and other actors stop it
    self.collision_kind = 16384 -- 0x4000: a mine
    self.no_object_collision = 1
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 0 -- part.fall does this
    self.height = 300
    self.bottom_offset = 150
    self.width = 300
    self.depth = 300
    self:attach_shadow()
    self:on_event(part.on_touched_ground, event.touched_ground)
    self:spawn(part.fall)
    self:spawn(part.draw)
    self.script_int_a = 50
end)

-- Draws the bomb's trail, as long as it moves.
function part.draw(self, s)
    s:set_script_name("draw")
    while true do
        self:update_shot_trail()
        s:wait(1)
    end
end

-- Falls faster by 20 in every tick. When it reaches 300 without meeting the ground it is removed.
-- script_int_c: speed of the tick before, script_int_b: of the one before that. The bounce needs them, as the speed
-- itself is lost at the moment it hits the ground.
function part.fall(self, s)
    self:stop_script("fall")
    s:set_script_name("fall")
    while self.vel_y < 300 do
        self.script_int_b = self.script_int_c
        self.script_int_c = self.vel_y
        self.vel_y = self.vel_y + 20
        s:wait(1)
    end
    self:remove_self()
end

-- Tumbles forward or back. s[-1]: angle per tick.
function part.rotx(self, s)
    s:reserve(1)
    self:stop_script("rotX")
    s:set_script_name("rotX")
    while true do
        self.rot_x = self.rot_x + s[-1]
        s:wait(1)
    end
end

-- Tumbles sideways. s[-1]: angle per tick.
function part.rotz(self, s)
    s:reserve(1)
    self:stop_script("rotZ")
    s:set_script_name("rotZ")
    while true do
        self.rot_z = self.rot_z + s[-1]
        s:wait(1)
    end
end

-- Bounces with three quarters of its speed, in a somewhat random direction. At the fifth touch, or when it is
-- too slow, it stays where it is and the fuse begins.
function part.on_touched_ground(self, s)
    self.vel_y = -(sar(self.script_int_b, 2) * 3)
    local bank = game.get_main_sound_bank()
    game.play_sound_with_volume(bank, 16, self.script_int_a + 70)
    self.vel_x = sar(self.vel_x, 1)
    self.vel_z = sar(self.vel_z, 1)
    if self.script_int_a > 0 then
        self.script_int_a = self.script_int_a - 10
    end
    if i32(math.abs(self.vel_y)) < 30 or self.script_int_a == 0 then
        self:spawn(part.burn_fuse)
        return
    end
    -- Up to script_int_a to either side.
    local push_x = game.random(self.script_int_a << 1)
    self.vel_x = self.vel_x + (push_x - self.script_int_a)
    local push_z = game.random(self.script_int_a << 1)
    self.vel_z = self.vel_z + (push_z - self.script_int_a)
    self:spawn(part.rotx, game.random(200) - 100)
    self:spawn(part.rotz, game.random(200) - 100)
    s:wait(2)
    self:on_event(part.on_touched_ground, event.touched_ground)
    self:spawn(part.fall)
end

-- The fuse: four flashes with a beep, in blue, cyan, yellow and red, the pauses between them 21, 13, 9 and 7 ticks.
-- s[-1]: the light of the present flash.
function part.burn_fuse(self, s)
    s:reserve(1)
    self:stop_script("draw")
    self:stop_script("rotX")
    self:stop_script("rotZ")
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.script_int_a = 5
    s:wait(3)
    while true do
        self.script_int_a = self.script_int_a - 1
        if self.script_int_a == 0 then
            break
        end
        local flash = self:create_billboard(5, self.pos_x, self.pos_y, self.pos_z, 0)
        s[-1] = flash
        game.set_billboard_size(flash, 80)
        local flashes_left = self.script_int_a
        if flashes_left ~= 4 then
            if flashes_left ~= 3 then
                if flashes_left ~= 2 then
                    if flashes_left ~= 1 then
                        game.set_billboard_color(s[-1], 150, 0, 0)
                    else
                        game.set_billboard_color(s[-1], 150, 0, 0)
                    end
                else
                    game.set_billboard_color(s[-1], 120, 120, 0)
                end
            else
                game.set_billboard_color(s[-1], 0, 120, 120)
            end
        else
            game.set_billboard_color(s[-1], 0, 0, 150)
        end
        self:start_loop_sound(game.get_main_sound_bank(), 60, 1234)
        s:wait(3)
        self:stop_loop_sound(1234)
        s:wait(5 + shl(1, self.script_int_a))
    end
    self:spawn(part.explode)
end

-- The explosion: a ring of light grows to 1650, hurts for one tick, and shrinks again twice as fast.
-- s[-2]: size of the ring in steps of 150, s[-1]: its colour.
function part.explode(self, s)
    s:reserve(2)
    self:explode_shot()
    self.hidden = 1
    self.floor_found = 0
    self:stop_script("rotX")
    self:stop_script("rotZ")
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0), 100)
    -- Puffs of smoke (9) and splinters (8), both bluish.
    game.set_emitter_color(game.create_emitter(9, self.pos_x, self.pos_y, self.pos_z, 16, 0), 50, 90, 115)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 32, 0), 28, 44, 56)
    s[-2] = 0
    s[-1] = 168436480 -- 0x0A0A2300: red 10, green 10, blue 35
    while true do
        local growing = b2i(s[-2] < 10)
        s[-2] = s[-2] + 1
        if growing == 0 then
            break
        end
        game.draw_energy_ring(150 * s[-2], 25, s[-1], s[-1], self.pos_x, self.pos_y - 100, self.pos_z, 2, 10, 0)
        s:wait(1)
    end
    -- For one tick it is an enemy's shot (8) with a box of 2300 to each side.
    self.collision_kind = 8
    self.width = 2300
    self.height = 2300
    self.depth = 2300
    self.damage = 3000
    game.draw_energy_ring(150 * s[-2], 25, s[-1], s[-1], self.pos_x, self.pos_y - 100, self.pos_z, 2, 10, 0)
    s:wait(1)
    self.collision_mask = 0
    self.collision_kind = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    while true do
        local ring_steps = i32(s[-2] - 2)
        s[-2] = ring_steps
        if ring_steps <= 0 then
            break
        end
        game.draw_energy_ring(150 * s[-2], 25, s[-1], s[-1], self.pos_x, self.pos_y - 100, self.pos_z, 2, 10, 0)
        s:wait(1)
    end
    self:remove_self()
end
