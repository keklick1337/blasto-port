-- Script heatskr (OBJ) of the item COMMON in MATT.
-- A rocket that finds its way to its target: the player's heat seeker, the small rockets it splits into, and those of
-- enemies. It staggers a little on its way and explodes near the target.
-- object_a, object_b, object_c: the targets the player had locked. script_int_a: 1 = something is right before the
-- muzzle. script_short_b: its collision_kind, script_short_c: its damage, both kept for the explosion.
-- script_short_d: from the target's position to its middle. script_short_a: frames left.
-- The staggering: script_int_d is its direction and strength (-3 to 3), script_int_c (8 to 13) counts sideways and
-- script_int_b (0 to 2) up and down.
script("heatskr", "OBJ", function(self, s)
    -- The model NUKE2, half as thick and twice as long (4096 = 1).
    self.scale_z = 8192
    self.scale_x = 2048
    self.scale_y = 2048
    self.script_short_b = self.collision_kind
    self.script_int_c = 8 + game.random(6)
    self.script_int_b = game.random(3)
    self.script_int_d = game.random(7) - 3
    self.width = 100
    self.height = 10
    self.depth = 100
    if self.script_int_a ~= 0 then
        return s:jump(part.on_hit)
    end
    self:on_event(part.on_hit, event.hit)
    self:on_event(part.on_touched_wall, event.touched_wall)
    s:set_script_name("main")
    self.rot_x = 0
    self:enable_sense_update()
    -- Sense 131072: stays when the player is far away. Mask 4224 = 0x1080: tested along its way, moving platforms and
    -- doors count.
    self:replace_sense_flags(131072)
    self.collision_mask = 4224
    self.no_object_collision = 1
    -- The sound of its flight. 825257058 are the letters "bl01", 666 is the number of the loop.
    self:spawn("SLINKO", 825257058, 15, 666)
    if self.object_a | self.object_b | self.object_c == 0 then
        -- No target. A drag of 0 in x and z means that nothing slows it down.
        self.drag_x = 0
        self.drag_y = 0
        self.drag_z = 0
        self.gravity = 0
        -- Has no effect: the part sets 13.
        self.script_short_a = 25
        return s:jump(part.stagger_on)
    end
    self.drag_x = 3500
    self.drag_y = 3500
    self.drag_z = 3500
    self.gravity = 0
    -- On its way nobody notices it.
    self.collision_kind = 0
    self.script_short_a = 0
    self.script_short_c = self.damage
    if self.object_b | self.object_c == 0 then
        return s:jump(part.chase_target)
    end
    self:spawn(at("heatsk2"))
end)

-- Flies to object_a: first staggering, from 1200 units on straight, and explodes 380 units before it. When the target
-- is gone it looks for another one.
function part.chase_target(self, s)
    while true do
        -- Sense 16: turns to the target, by a quarter of what is left per frame.
        self:set_sense_flags(16)
        self:set_turn_divisor(4)
        self.local_vel_z = 300
        self.script_short_d = self.object_a.bottom_offset - sar(self.object_a.height, 1)
        -- 1440000 = 1200 squared.
        while 1440000 < self:distance_squared_to_point(self.object_a.pos_x, self.object_a.pos_y + self.script_short_d, self.object_a.pos_z) do
            if self.object_a.being_removed ~= 0 then
                if self:find_shot_target() == 0 then
                    return s:jump(part.stagger_on)
                end
                -- Flag 32 off: the mark on the target is drawn again.
                self.flags = self.flags & -33
                return s:jump(part.chase_target)
            end
            -- Three frames of staggering, in the fourth it looks for its direction again.
            if game.game_time & 3 ~= 0 then
                self.vel_y = self.vel_y + i32(self.script_int_b * self.script_int_d)
                self.vel_x = self.vel_x + i32(self.script_int_c * self.script_int_d)
                self.vel_z = self.vel_z + i32(self.script_int_c * self.script_int_d)
            else
                self:turn_to_point(self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
                self.script_int_d = game.random(7) - 3
            end
            -- The turning is only sideways, so the height is brought near by hand.
            self.pos_y = game.approach(self.pos_y, self.object_a.pos_y + self.script_short_d, 16)
            self:update_shot_trail()
            s:wait(1)
        end
        self:set_turn_divisor(1)
        -- 144400 = 380 squared, sideways only.
        while 144400 < self:distance_squared_to_point(self.object_a.pos_x, self.pos_y, self.object_a.pos_z) do
            if self.object_a.being_removed ~= 0 then
                if self:find_shot_target() == 0 then
                    return s:jump(part.stagger_on)
                end
                return s:jump(part.chase_target)
            end
            self:turn_to_point(self.object_a.pos_x, self.object_a.pos_y + self.script_short_d, self.object_a.pos_z)
            self.pos_y = game.approach(self.pos_y, self.object_a.pos_y + self.script_short_d, 8)
            self:update_shot_trail()
            s:wait(1)
        end
        break
    end
    return s:jump(part.blast)
end

-- No target: staggers on for 13 frames and explodes.
function part.stagger_on(self, s)
    self.script_short_a = 13
    self:clear_sense_flags(16)
    while true do
        local frames_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if frames_left == 0 then
            return s:jump(part.on_touched_wall)
        end
        self.vel_y = self.vel_y + i32(self.script_int_b * self.script_int_d)
        self.vel_x = self.vel_x + i32(self.script_int_c * self.script_int_d)
        self.vel_z = self.vel_z + i32(self.script_int_c * self.script_int_d)
        self:update_shot_trail()
        if self.script_short_a & 3 == 0 then
            self.script_int_d = game.random(7) - 3
        end
        s:wait(1)
    end
end

-- The explosion to be seen and heard, at a wall or after the blast.
function part.on_touched_wall(self, s)
    self:explode_shot()
    s:call(part.shake_if_near)
    self:remove_self()
end

-- Subroutine: shakes the camera when the player is nearer than 8000, up to a strength of 200 right beside him.
function part.shake_if_near(self, s)
    local _
    local result = b2i(sar(self.player_distance_squared, 6) < 1000000)
    if result ~= 0 then
        result = idiv(i32(200 * (1000000 - sar(self.player_distance_squared, 6))), 1000000)
        local world = s:with(game)
        world:spawn(at("shaker"), result)
        _ = s:end_with()
    end
    return s:ret(result)
end

-- It touched an actor.
function part.on_hit(self, s)
    self:stop_script("main")
    return s:jump(part.blast)
end

-- The damage of the explosion: for one frame the rocket is a large box that hurts everybody in it.
function part.blast(self, s)
    self:remove_all_triggers()
    self.width = 1000
    self.height = 2000
    self.depth = 1000
    self.bottom_offset = 1000
    -- Mask 4: only actors.
    self.collision_mask = 4
    self.collision_kind = self.script_short_b
    self.local_vel_z = 0
    self.damage = self.script_short_c
    s:wait(1)
    self.collision_mask = 0
    self:spawn(part.on_touched_wall)
end
