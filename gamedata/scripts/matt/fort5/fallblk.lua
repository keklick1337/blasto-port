-- Script fallblk (OBJ) of the item FORT5 in MATT.
-- A block of stone from the roof (byeRoof makes them): falls turning, bounces a few times and breaks to splinters when
-- it lies still, when it hits the player, or after some 8 seconds.
script("fallblk", "OBJ", function(self, s)
    self:replace_sense_flags(131072)
    -- Floor (2) and actors (4); it goes through walls.
    self.collision_mask = 6
    self.width = 900
    self.depth = 900
    -- By chance 1/8 to 8/8 of its size in x and in z.
    local eighths_x = i32(1 + game.random(8))
    self.script_short_a = eighths_x
    self.scale_x = self.scale_x * eighths_x
    self.scale_x = sar(self.scale_x, 3)
    local eighths_z = i32(1 + game.random(8))
    self.script_short_a = eighths_z
    self.scale_z = self.scale_z * eighths_z
    self.scale_z = sar(self.scale_z, 3)
    self:spawn(part.rotx, game.random(200) - 100)
    self:spawn(part.rotz, game.random(200) - 100)
    -- 64: a hazard; it costs 100 health.
    self.collision_kind = 64
    self.no_object_collision = 1
    self.damage = 100
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 0
    self.height = 400
    self.bottom_offset = 200
    self:attach_shadow()
    self:on_event(part.on_touched_ground, event.touched_ground)
    self:on_event(part.on_hit, event.hit)
    self:spawn(part.fall)
    -- script_int_a: how far it may jump aside at a bounce, less with each.
    self.script_int_a = 120
    s:wait(250)
    self:stop_script("fall")
    self:remove_trigger(event.hit)
    self:spawn(part.break_up)
end)

-- Falls faster and faster, up to 400 per tick. script_int_c is the speed of the last tick, script_int_b that of the one
-- before: at the landing vel_y is gone already, and the bounce needs it.
function part.fall(self, s)
    self:stop_script("fall")
    s:set_script_name("fall")
    while self.vel_y < 400 do
        self.script_int_b = self.script_int_c
        self.script_int_c = self.vel_y
        self.vel_y = self.vel_y + 20
        s:wait(1)
    end
end

-- Turns it about x by s[-1] per tick (4096 = a full turn).
function part.rotx(self, s)
    s:reserve(1)
    self:stop_script("rotX")
    s:set_script_name("rotX")
    while true do
        self.rot_x = self.rot_x + s[-1]
        s:wait(1)
    end
end

-- The same about z.
function part.rotz(self, s)
    s:reserve(1)
    self:stop_script("rotZ")
    s:set_script_name("rotZ")
    while true do
        self.rot_z = self.rot_z + s[-1]
        s:wait(1)
    end
end

-- It touched somebody, s[-1] and then object_a tell whom. On the player it breaks.
function part.on_hit(self, s)
    s:reserve(1)
    self.object_a = s[-1]
    if self.object_a == game.player then
        self:spawn(part.break_up)
    end
    s:wait(2)
    self:on_event(part.on_hit, event.hit)
end

-- The end: a crack (sound 4 with a pitch by chance), an explosion, brown splinters, and a short flash of the screen in
-- a dark colour by chance.
function part.break_up(self, s)
    self:spawn("randSnd", game.get_main_sound_bank(), 4, 10)
    game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y - 100, self.pos_z, 0), 120)
    game.set_emitter_color(game.create_emitter(8, self.pos_x, self.pos_y - 100, self.pos_z, 16, 0), 50, 30, 0)
    local flash_ticks = i32(3 + game.random(4))
    local flash_red = game.random(150)
    local flash_green = game.random(150)
    local flash_blue = game.random(150)
    local the_game = s:with(game)
    the_game:spawn(at("scrflsh"), flash_ticks, flash_red, flash_green, flash_blue, 1)
    local _ = s:end_with()
    self:remove_self_with_respawn(-1)
end

-- It lands: jumps up again with three quarters of its speed and a little to the side, or breaks when it is too slow.
function part.on_touched_ground(self, s)
    s:reserve(1)
    self.vel_y = -(sar(self.script_int_b, 2) * 3)
    self.vel_x = sar(self.vel_x, 1)
    self.vel_z = sar(self.vel_z, 1)
    if self.script_int_a > 0 then
        self.script_int_a = self.script_int_a - 20
    end
    -- The thud (sound 35) at half its volume; s[-1] keeps the usual one, which is set again at once.
    s[-1] = game.get_sound_volume("amfx", 35, -1)
    game.fade_sound_volume("amfx", 35, sar(s[-1], 1), 0, 2)
    self:play_sound("amfx", 35)
    game.fade_sound_volume("amfx", 35, s[-1], 0, 2)
    if i32(math.abs(self.vel_y)) < 30 or sar(self.script_int_a, 2) == 0 then
        self:spawn(part.break_up)
        return
    end
    self:spawn("randSnd", game.get_main_sound_bank(), 16, 10)
    -- From -script_int_a to +script_int_a in each direction.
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
