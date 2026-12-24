-- Script chicken (OBJ) of the item KFCMAIN in PATHS.
-- The chicken out of an egg (script EGG). It flies by itself, like a guided shot. That of the player seizes an enemy
-- and carries it up into the sky; that of an enemy spins into the player and explodes.
-- script_int_c: 0 = chicken of the player, else of an enemy. object_a: its target.
script("chicken", "OBJ", function(self, s)
    self:enable_sense_update()
    -- 0x30000: runs its animation and stays when the player is far away.
    self:replace_sense_flags(196608)
    self.collision_mask = 0
    self.no_object_collision = 1
    if self.script_int_c ~= 0 then
        -- An enemy's chicken can be shot down.
        self.collision_mask = 4
        self.width = 200
        self.height = 200
        self.depth = 200
        self.collision_kind = 16384
        self.health = 66
        self:on_event(part.on_killed, event.killed)
    end
    -- All of its movement comes from local_vel_z, the speed forward: vel is lost at once with this drag.
    self.drag_x = 1
    self.drag_y = 1
    self.drag_z = 1
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    self.local_vel_z = 20
    self:set_anim(0)
    self:spawn(part.find_target)
end)

-- An enemy's chicken was shot: a puff of smoke in red and green.
function part.on_killed(self, s)
    game.create_emitter(2, self.pos_x, self.pos_y, self.pos_z, 16, 0)
    game.create_emitter(3, self.pos_x, self.pos_y, self.pos_z, 16, 0)
    self:remove_self_with_respawn(-1)
end

-- Looks for a target once at the start; without one it flies away.
function part.find_target(self, s)
    -- find_shot_target searches by the number of a shot: 1 = the player's pistol, for enemies; 22 = the egg of an
    -- enemy, for the player.
    if self.script_int_c == 0 then
        self.shot_code = 1
    else
        self.shot_code = 22
    end
    self:find_shot_target()
    if self.object_a ~= 0 then
        self:spawn(part.chase)
        return
    end
    self:spawn(part.fly_away)
end

-- Gets faster up to a speed. s[-2]: the speed to reach, s[-1]: how much it gains in a frame.
function part.accel(self, s)
    s:reserve(2)
    self:stop_script("accel")
    s:set_script_name("accel")
    while self.local_vel_z < s[-2] do
        self.local_vel_z = self.local_vel_z + s[-1]
        s:wait(1)
    end
    self.local_vel_z = s[-2]
end

-- Flies to the target; then the player's chicken carries it away, an enemy's goes over into attack_player.
-- s[-1]: speed upwards of the target while it is carried.
-- script_short_c: height to aim at, relative to the target. script_short_b: frames left of the carrying.
-- script_short_d: divisor for drawing near to the target.
function part.chase(self, s)
    s:reserve(1)
    self:spawn(part.accel, 120, 20)
    self:stop_script("attack")
    -- From now on it searches as a heat seeker (4).
    self.shot_code = 4
    -- 0x10: turns to its target.
    self:set_sense_flags(16)
    self:set_turn_divisor(4)
    -- First to a point 800 above the head of the target, until 2500 (squared: 6250000) are left.
    self.script_short_c = self.object_a.bottom_offset - self.object_a.height
    self.script_short_c = self.script_short_c - 800
    while 6250000 < self:distance_squared_to_point(self.object_a.pos_x, self.object_a.pos_y + self.script_short_c, self.object_a.pos_z) do
        if self.object_a.being_removed ~= 0 then
            -- The target is gone: another one, or away.
            if self:find_shot_target() == 0 then
                self:spawn(part.fly_away)
                return
            end
        end
        self:turn_to_point(self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
        self.pos_y = game.approach(self.pos_y, self.object_a.pos_y + self.script_short_c, 16)
        s:wait(1)
    end
    self.script_short_c = self.script_short_c + 800
    if self.script_int_c ~= 0 then
        self:spawn(part.attack_player)
        return
    end
    -- Then down to the head itself, until 500 (squared: 250000) are left.
    while 250000 < self:distance_squared_to_point(self.object_a.pos_x, self.object_a.pos_y + self.script_short_c, self.object_a.pos_z) do
        if self.object_a.being_removed ~= 0 then
            if self:find_shot_target() == 0 then
                self:spawn(part.fly_away)
                return
            end
        end
        self:turn_to_point(self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
        self.pos_y = game.approach(self.pos_y, self.object_a.pos_y + self.script_short_c, 8)
        s:wait(1)
    end
    -- Seized: the enemy is out of action from here on.
    local target = s:with(self.object_a)
    target:spawn("byeBye")
    target = s:end_with()
    self.script_short_b = 35
    self.script_short_d = 8
    self:clear_sense_flags(16)
    self.local_vel_z = 5
    -- For 35 frames both rise faster and faster (y grows downwards), the chicken on the target's head.
    while true do
        local frames_left = self.script_short_b
        self.script_short_b = self.script_short_b - 1
        if frames_left == 0 then
            break
        end
        if self.object_a.being_removed ~= 0 then
            if self:find_shot_target() ~= 0 then
                self:spawn(part.chase)
                return
            end
            self:spawn(part.fly_away)
            return
        end
        if self.script_short_d > 2 then
            self.script_short_d = self.script_short_d - 1
        end
        s[-1] = s[-1] - 10
        self.object_a.local_vel_y = s[-1]
        self.pos_y = game.approach(self.pos_y, self.object_a.pos_y + self.script_short_c, self.script_short_d)
        self.pos_x = game.approach(self.pos_x, self.object_a.pos_x, self.script_short_d)
        self.pos_z = game.approach(self.pos_z, self.object_a.pos_z, self.script_short_d)
        s:wait(1)
    end
    self.local_vel_y = 0
    -- 30: byeBye takes the enemy away.
    target = s:with(self.object_a)
    target:raise_event(30)
    target = s:end_with()
    self:remove_self_with_respawn(-1)
    game.chicken_count = game.chicken_count - 1
end

-- The end of the flight of an enemy's chicken: it drills itself into the player and explodes, damage 500.
-- s[-1]: how fast it spins, 50 more in each frame up to 500 (4096 = a full turn).
function part.attack_player(self, s)
    s:reserve(1)
    s[-1] = 50
    self.script_short_c = self.script_short_c + sar(self.height, 2)
    self:set_turn_divisor(1)
    self:play_sound("bl01", 61)
    -- Until 450 (squared: 202500) are left.
    while 202500 < self:distance_squared_to_point(self.object_a.pos_x, self.object_a.pos_y + self.script_short_c, self.object_a.pos_z) do
        if self.object_a.being_removed ~= 0 then
            if self:find_shot_target() == 0 then
                self:spawn(part.fly_away)
                return
            end
        end
        self.rot_z = self.rot_z + s[-1]
        if s[-1] < 500 then
            s[-1] = s[-1] + 50
        end
        self:turn_to_point(self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z)
        self.pos_y = game.approach(self.pos_y, self.object_a.pos_y + self.script_short_c, 8)
        game.create_emitter(10, self.pos_x, self.pos_y, self.pos_z, 2, 0)
        s:wait(1)
    end
    game.create_emitter(2, self.pos_x, self.pos_y, self.pos_z, 32, 0)
    local target = s:with(self.object_a)
    target:damage_self(500)
    target = s:end_with()
    self:remove_self_with_respawn(-1)
end

-- No target: rises for 100 frames and is gone. s[-1]: frames so far.
-- It counts chicken_count down for an enemy's chicken too, although only those of the player were counted up.
function part.fly_away(self, s)
    s:reserve(1)
    s[-1] = 0
    while true do
        local still_rising = b2i(s[-1] < 100)
        s[-1] = s[-1] + 1
        if still_rising == 0 then
            break
        end
        self.pos_y = self.pos_y - 40
        s:wait(1)
    end
    self:remove_self_with_respawn(-1)
    game.chicken_count = game.chicken_count - 1
end
