-- Script meatskr (OBJ) of the item COMMON in MATT.
-- The fireballs of enemies (shots 13 and 14) that follow the player ("meat seeker"). They tumble on their way, can be
-- shot down, and explode when they hit something or when their time is over.
-- object_a: whom it follows. script_short_a: frames left to fly. script_int_c, script_int_b: how strongly it tumbles
-- sideways and up and down. script_int_d: direction and strength of the present tumble, -3 to 3.
script("meatskr", "OBJ", function(self, s)
    self.script_int_c = 8 + game.random(6)
    self.script_int_b = game.random(3)
    self.script_int_d = game.random(7) - 3
    self.width = 300
    self.height = 200
    self.depth = 300
    -- It can be hit, but no hit counts by its health: on_hit ends it at once.
    self.health = 6660
    self:on_event(part.on_hit, event.hit, 1)
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:on_event(part.on_touched_wall, event.touched_ground)
    s:set_script_name("main")
    self.rot_x = 0
    self:enable_sense_update()
    self:replace_sense_flags(0)
    -- 4096: one test along the way, for flying things; 4: actors. The kind 16384 is a mine: the player can shoot at it.
    self.collision_mask = 4100
    self.collision_kind = 16384
    -- The sound of the flight: "bl01" as a number, sound 15, our number 666 for it.
    self:spawn("SLINKO", 825257058, 15, 666)
    self.object_a = game.player
    self:set_turn_divisor(4)
    self.forward_speed = 150
    self.no_object_collision = 1
    -- Turns to the target.
    self:replace_sense_flags(16)
    -- Next to no speed is kept from frame to frame: it flies where it looks.
    self.drag_x = 1
    self.drag_y = 1
    self.drag_z = 1
    self.gravity = 0
    self.script_short_a = 20
    return s:jump(part.fly_to_target)
end)

-- The flight. Begins anew when the target is gone and another one was found.
function part.fly_to_target(self, s)
    while true do
        -- One frame more for each 128 units to the target.
        self.script_short_a = self.script_short_a + sar(sar(i32(math.abs(i32(self.object_a.pos_x - self.pos_x)) + math.abs(i32(self.object_a.pos_z - self.pos_z))), 1), 6)
        while true do
            local frames_left = self.script_short_a
            self.script_short_a = self.script_short_a - 1
            if frames_left == 0 then
                break
            end
            -- The target is gone: 10 frames and the way to a new one, or the end.
            if self.object_a.being_removed ~= 0 then
                if self:find_shot_target() == 0 then
                    return s:jump(part.give_up)
                end
                self.script_short_a = 10
                return s:jump(part.fly_to_target)
            end
            -- Three frames of four it is pushed aside, in the fourth it aims again and takes another direction to
            -- tumble.
            if self.script_short_a & 3 ~= 0 then
                self.vel_y = self.vel_y + i32(self.script_int_b * self.script_int_d)
                self.vel_x = self.vel_x + i32(self.script_int_c * self.script_int_d)
                self.vel_z = self.vel_z + i32(self.script_int_c * self.script_int_d)
            else
                -- In the last second it flies straight on.
                if self.script_short_a <= 30 then
                    self:clear_sense_flags(16)
                else
                    self:turn_to_point(self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
                end
                self.script_int_d = game.random(7) - 3
            end
            -- Comes to the height of the target's middle by 1/16 per frame.
            self.pos_y = game.approach(self.pos_y, self.object_a.pos_y - sar(self.object_a.height, 1) + self.object_a.bottom_offset, 16)
            self:update_shot_trail()
            s:wait(1)
        end
        break
    end
    return s:jump(part.explode)
end

-- No target left: ends. The 20 is not used any more.
function part.give_up(self, s)
    self.script_short_a = 20
    return s:jump(part.explode)
end

-- Something hit it. s[-1]: who. Counts only when it is the player (1), a shot of his (4) or a spent shot (4096), or
-- when nobody is given.
function part.on_hit(self, s)
    s:reserve(1)
    self.object_c = s[-1]
    if self.object_c ~= 0 and self.object_c.collision_kind & 4101 == 0 then
        self.object_c = 0
        return
    end
    self.object_c = 0
    self:remove_trigger(event.hit)
    self:spawn(part.on_touched_wall)
end

-- The end of every way: explosion, shaking picture.
function part.explode(self, s)
    self:explode_shot()
    s:call(part.shake_camera_when_near)
    self:remove_self()
end

-- Subroutine: shakes the picture when the player is nearer than 8000, the more the nearer, 200 at most.
-- The result is the strength, 0 when he is too far; nobody uses it.
function part.shake_camera_when_near(self, s)
    local shake_strength, _
    -- The squares are divided by 64 to keep the numbers below small enough: 1000000 is 8000 * 8000 / 64.
    shake_strength = b2i(sar(self.player_distance_squared, 6) < 1000000)
    if shake_strength ~= 0 then
        shake_strength = idiv(i32(200 * (1000000 - sar(self.player_distance_squared, 6))), 1000000)
        local game_object = s:with(game)
        game_object:spawn(at("shaker"), shake_strength)
        _ = s:end_with()
    end
    return s:ret(shake_strength)
end

-- It ran into something, or on_hit started it: stops the flight and explodes.
function part.on_touched_wall(self, s)
    self:stop_script("main")
    return s:jump(part.explode)
end
