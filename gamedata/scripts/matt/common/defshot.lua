-- Script defshot (OBJ) of the item COMMON in MATT.
-- A plain shot that flies straight on: the spear, the plasma and the sparks of enemies, and the player's mega cannon.
-- script_int_a: 1 = something is right before the muzzle. script_int_b: frames it lives. script_int_c: an emitter that
-- flies with it, 0 = none. shot_code: the weapon in the lowest byte.
script("defshot", "OBJ", function(self, s)
    if self.script_int_b == 0 then
        self.script_int_b = 20
    end
    self.no_object_collision = 1
    self.width = 250
    self.height = 50
    self.depth = 250
    -- A drag of 4096 keeps the whole speed.
    self.drag_x = 4096
    self.drag_y = 4096
    self.drag_z = 4096
    self.gravity = 0
    if self.script_int_a ~= 0 then
        -- A shot of the player (kind 4) explodes at once, one of an enemy is just gone.
        if self.collision_kind == 4 then
            return s:jump(part.on_touched_wall)
        end
        self:remove_self()
        return
    end
    self:spawn_sibling(part.end_after_lifetime)
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_touched_wall, event.touched_wall)
    s:set_script_name("main")
    if self.script_int_c ~= 0 then
        self:spawn_sibling(part.pixel)
    end
    -- Mask 4224 = 0x1080: tested along its way, moving platforms and doors count. The first step is made by hand, from
    -- the next frame on the game moves the shot.
    self:move_and_collide(4224)
    self:update_shot_trail()
    s:wait(1)
    self.collision_mask = 4224
    while true do
        self:update_shot_trail()
        s:wait(1)
    end
end)

-- Beside the flight: keeps the emitter alive and takes it along.
function part.pixel(self, s)
    while true do
        s:set_script_name("pixel")
        game.set_emitter_frames_left(self.script_int_c, 2)
        game.set_emitter_pos(self.script_int_c, self.pos_x, self.pos_y, self.pos_z)
        s:wait(1)
    end
end

-- A wall: the shot explodes there.
function part.on_touched_wall(self, s)
    s:set_script_name("hit")
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_wall)
    self:explode_shot()
    return s:jump(part.on_hit)
end

-- It hit an actor; what is to be seen there the game does itself.
function part.on_hit(self, s)
    self:stop_script("wait")
    return s:jump(part.end_flight)
end

-- The flight is over. All shots are gone now except that of the mega cannon (weapon 8).
function part.end_flight(self, s)
    self:stop_script("main")
    self:stop_script("pixel")
    if self.shot_code & 255 ~= 8 then
        self:remove_self()
        return
    end
    game.destroy_billboards(self.billboards)
    self.billboards = 0
    -- For one more frame it is a shot at its end (kind 4096); then it is not seen and touches nothing.
    self.collision_kind = 4096
    s:wait(1)
    self.collision_kind = 0
    self.hidden = 1
    self.collision_mask = 0
    self:spawn(part.rumble_and_fade)
end

-- Only the mega cannon: a bang and a rumble that becomes softer and deeper within a second. s[-1]: frames since then.
function part.rumble_and_fade(self, s)
    s:reserve(1)
    self:play_sound("amfx", 61)
    -- 2112 is the number of this loop, to change and stop it with.
    self:start_loop_sound("bl01", 41, 2112)
    s:wait(15)
    s[-1] = 0
    while s[-1] < 30 do
        self:set_loop_sound_volume(2112, -3 * s[-1])
        self:set_loop_sound_pitch(2112, idiv(i32(-s[-1]), 5))
        s[-1] = s[-1] + 1
        s:wait(1)
    end
    self:remove_self()
end

-- Beside the flight: ends the shot when it has hit nothing in its time.
function part.end_after_lifetime(self, s)
    s:set_script_name("wait")
    s:wait(self.script_int_b)
    return s:jump(part.end_flight)
end
