-- Script EYEBOTB (OBJ) of the item CITY1 in MATT.
-- The flying eye, the boss that guards the last part of Alienville (10000 health). It flies its round until it notices
-- Blasto, then attacks: it hovers above his height, flies up to him or slides sideways, and fires. Below 2000 health it
-- loses its gun and smokes. Its death sets the shared value SWITCH 99.
-- script_int_a: 1 once it has idled, never read here. script_int_b: which way the gun sweeps, 1 or -1.
-- script_int_c: angle per tick when it turns aside, 100 or -100. script_int_d: 1 = it is turning back into its area and
-- does not fire. script_short_b: 1 = it attacks, never read here. script_short_c: angle of the gun to the body.
-- shot_code: how many ticks it turns aside. vector_a_y: height it was placed at. vector_b: the middle of its area.
-- work_vector: the point of its round it flies to.
script("EYEBOTB", "OBJ", function(self, s)
    self:spawn("setupAI")
    s:wait(1)
    self:set_actor_flags(2) -- cannot be frozen or burnt to ashes
    self.bottom_offset = idiv(self.height, 2)
    self:hold_texture("EYEBOSS")
    self.vector_a_y = self.pos_y
    self:spawn("health", 0, self.health) -- the health bar of a boss
    self.collision_mask = 7 -- walls, floors and other actors stop it
    -- 0x30023: sees the player, notices him near, turns its gun, runs its animation, stays when he is far away.
    self:replace_sense_flags(196643)
    self.script_int_d = 0
    self:set_look_bone(3) -- bone 3 is the gun
    self:set_look_divisor(6)
    self.shot_parameter = 3
    self:set_turn_divisor(4)
    self.look_bone = 3
    self:spawn("SLINKO", 875589221, 41, 666) -- its hum: bank "en04" as a number, sound 41, id 666
    self:spawn(part.idle)
    self:spawn(part.navigar)
    if game.scripts_blocked ~= 0 then
        return
    end
    self:on_event(part.on_sees_player, event.sees_player)
    self:on_event(part.on_sees_player, event.player_near)
    self:on_event(part.on_sees_player, event.hit)
    self:spawn(at("deflect")) -- weak shots bounce off it; that raises script_40
    self:on_event(part.on_shot_bounced_off, event.script_40)
    self:on_event(part.on_removed, event.removed)
    self:on_event(part.on_too_far, event.too_far)
    self:on_event(part.on_killed, event.killed)
    self.script_short_b = 0
end)

-- A shot bounced off its armour: dark blue splinters where that was, in s[-3], s[-2], s[-1]. At most every 5 ticks.
function part.on_shot_bounced_off(self, s)
    s:reserve(3)
    game.set_emitter_color(game.create_emitter(8, s[-3], s[-2], s[-1], 16, 25), 16, 16, 30)
    s:wait(5)
    self:on_event(part.on_shot_bounced_off, event.script_40)
end

-- It noticed the player or was hit: ends its round, takes waypoint 7 as the middle of its area, and attacks.
function part.on_sees_player(self, s)
    self:remove_trigger(event.sees_player)
    self:remove_trigger(event.player_near)
    self:remove_trigger(event.hit)
    self:clear_sense_flags(3) -- needs not look for him any more
    self:stop_script("navigar")
    self:turn_to_player()
    self.script_short_b = 0
    self:spawn(at("deflect"))
    if self:get_waypoint_id(7) ~= 0 then
        self.vector_b_x = self:get_waypoint_x(7)
        self.vector_b_y = self:get_waypoint_y(7)
        self.vector_b_z = self:get_waypoint_z(7)
        self:spawn(part.boundry)
    end
    self:on_event(part.on_hit, event.hit)
    return s:jump(part.attack)
end

-- Keeps the boss in a ring around the middle of its area: nearer than 5000 it is turned away from the middle, farther
-- than 10000 back to it. s[-2]: square of the distance, s[-1]: ticks until it may turn to the player again.
function part.boundry(self, s)
    s:reserve(2)
    s:set_script_name("boundry")
    s[-1] = 0
    while true do
        -- Not while it is more than 5800 above the middle.
        if s[-1] == 0 and i32(self.vector_b_y - self.pos_y) < 5800 then
            s[-2] = self:distance_squared_to_point(self.vector_b_x, self.pos_y, self.vector_b_z)
            if s[-2] < 25000000 then
                self:turn_to_point(self.pos_x + (self.pos_x - self.vector_b_x), self.pos_y, self.pos_z + (self.pos_z - self.vector_b_z))
                self:set_turn_divisor(8)
                s[-1] = 5
                self.script_int_d = 1
                self:spawn(part.speed_up, 125, 12)
            elseif 100000000 < s[-2] then
                self:turn_to_point(self.vector_b_x, self.pos_y, self.vector_b_z)
                self:spawn(part.speed_up, 125, 12)
                s[-1] = 5
                self.script_int_d = 1
                self:set_turn_divisor(6)
            end
        end
        s:wait(1)
        if s[-1] ~= 0 then
            s[-1] = s[-1] - 1
            if s[-1] == 0 then
                self:spawn(part.slow_down, 0, 50)
                self.script_int_d = 0
                self:turn_to_player()
            end
        end
    end
end

-- On its round: goes to the height of the next point. A sine adds a speed of up to 64 up and
-- down, once in 32 ticks, so it bobs.
function part.height(self, s)
    self:stop_script("height")
    s:set_script_name("height")
    while true do
        local next_y = game.approach(self.pos_y, self.work_vector_y, 16)
        local climb = i32(next_y - self.pos_y)
        self.vel_y = climb + sar(game.sine(game.frame << 7), 6)
        s:wait(1)
    end
end

-- The round while nobody is there: flies from waypoint to waypoint, 0 to 6 at most, and begins anew.
-- s[-1]: number of the waypoint.
function part.navigar(self, s)
    s:reserve(1)
    s:set_script_name("navigar")
    s[-1] = 0
    if self:get_waypoint_id(0) == 0 then
        return
    end
    self:set_sense_flags(16) -- turns to its target
    while true do
        local no_such_waypoint = self:get_waypoint_id(s[-1]) == 0
        if no_such_waypoint or s[-1] >= 7 then
            s[-1] = 0
        end
        self.work_vector_x = self:get_waypoint_x(s[-1])
        self.work_vector_y = self:get_waypoint_y(s[-1])
        self.work_vector_z = self:get_waypoint_z(s[-1])
        self:turn_to_point(self.work_vector_x, self.work_vector_y, self.work_vector_z)
        self:spawn(part.speed_up, 80, 10)
        self:spawn(part.height)
        -- Until it is within 500 of the point.
        while 250000 < self:distance_squared_to_point(self.work_vector_x, self.work_vector_y, self.work_vector_z) do
            s:wait(3)
        end
        s[-1] = s[-1] + 1
    end
end

-- Rest between two attacks: animation 0 and a gun that looks around.
function part.idle(self, s)
    self:stop_script("idle")
    s:set_script_name("idle")
    self:set_anim(0)
    self.script_int_a = 1
    self:spawn(part.gun)
end

-- Sweeps the gun from side to side, 256 (22 degrees) each way.
function part.gun(self, s)
    self:stop_script("gun")
    s:set_script_name("gun")
    self.script_int_b = 1
    self:spawn(part.gunang)
    self:set_look_divisor(6)
    self:set_sense_flags(32) -- turns the look bone to its target
    self.script_short_c = 0
    while true do
        if math.abs(self.script_short_c) > 256 then
            self.script_int_b = self.script_int_b * -1
        end
        self.script_short_c = self.script_short_c + 32 * self.script_int_b
        self:look_at_yaw(4095 & self.rot_y + self.script_short_c)
        s:wait(1)
    end
end

-- Tilts the gun to a pitch of 250, the position of rest.
function part.gunang(self, s)
    self:stop_script("gunAng")
    s:set_script_name("gunAng")
    if self.look_rot_x >= 250 then
        return
    end
    while self.look_rot_x < 250 do
        self.look_rot_x = self.look_rot_x + 50
        s:wait(1)
    end
end

-- Brings the gun back to a pitch of 0, to fire.
function part.level_gun(self, s)
    self:stop_script("gunAng")
    s:set_script_name("gunAng")
    if self.look_rot_x <= 0 then
        return
    end
    while self.look_rot_x > 0 do
        self.look_rot_x = self.look_rot_x - 50
        s:wait(1)
    end
end

-- Holds the gun straight ahead, to fire.
function part.aim_gun_ahead(self, s)
    self:stop_script("gun")
    s:set_script_name("gun")
    self:spawn(part.level_gun)
    self:set_sense_flags(32)
    self:set_look_divisor(1)
    while true do
        self:look_at_yaw(self.rot_y)
        s:wait(1)
    end
end

-- Hit while it attacks. As soon as its health is below 2000 the gun breaks off: bone 3 is made invisible by a scale of
-- 0, splinters fly from where the shot is (s[-1]: who hit it), and from now on it smokes.
function part.on_hit(self, s)
    s:reserve(1)
    if self.health >= 2000 or self.scaled_bone == 3 then
        self:on_event(part.on_hit, event.hit)
        return
    end
    self.scaled_bone = 3
    self.bone_scale_x = 0
    self.bone_scale_y = 0
    self.bone_scale_z = 0
    self.object_a = s[-1]
    game.set_emitter_color(game.create_emitter(8, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z, 32, 0), 0, 0, 160)
    self:spawn(part.smoke)
end

-- Small puffs of smoke where the gun was, until the end.
function part.smoke(self, s)
    while true do
        game.create_emitter(10, self.pos_x, self.pos_y + sar(self.height, 1) + 300, self.pos_z, 4, 0)
        s:wait(1)
    end
end

-- The fight: one manoeuvre after the other, with a rest of 10 to 29 ticks between them.
function part.attack(self, s)
    s:set_script_name("attack")
    self:clear_sense_flags(3)
    self:remove_trigger(event.sees_player)
    self:remove_trigger(event.player_near)
    self:remove_trigger(event.hit)
    self:stop_script("idle")
    self:spawn(part.hover_above_player)
    self:spawn(part.slow_down, 0, 50)
    self:clear_sense_flags(16)
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:spawn(at("deflect"))
    self:on_event(part.on_hit, event.hit)
    self.script_short_b = 1
    self.script_int_c = 100
    while true do
        -- The camera looks up at it: tilted by 180, 1200 above Blasto and 2500 behind him.
        game.set_camera_offsets(180, 0, -1200, 0, -2500)
        self:clear_sense_flags(32)
        if 25000000 >= self.player_distance_squared then
            s:call(part.close_in_and_fire)
        else
            -- Farther than 5000: now and then it first turns aside.
            local manoeuvre = game.random(2)
            if manoeuvre ~= 0 then
                if manoeuvre == 1 then
                    s:call(part.close_in_and_fire)
                end
            else
                s:call(part.swerve_and_fire)
            end
        end
        self:spawn(part.idle)
        s:wait(10 + game.random(20))
        self:stop_script("idle")
    end
end

-- Flies a curve to one side, the next time to the other, then goes on as in close_in_and_fire.
function part.swerve_and_fire(self, s)
    self:spawn(part.gun)
    self:set_turn_divisor(8)
    self:clear_sense_flags(16) -- does not turn to the player meanwhile
    self:spawn(part.speed_up, 188, 25)
    self.shot_code = 5 + game.random(5)
    self:spawn(part.turn_by_steps, self.script_int_c, self.shot_code)
    local curve_ticks = i32(self.shot_code + 5)
    s:wait(curve_ticks + game.random(8))
    self.script_int_c = self.script_int_c * -1
    self:spawn(part.slow_down, 125, 25)
    s:wait(4)
    s:call(part.close_in_and_fire)
    local result = s.result
    return s:ret(result)
end

-- Brings the pitch of the body back to 0.
function part.xrot(self, s)
    self:stop_script("xrot")
    s:set_script_name("xrot")
    repeat
        if self.rot_x >= 0 then
            if self.rot_x > 0 then
                self.rot_x = self.rot_x - 32
            end
        else
            self.rot_x = self.rot_x + 32
        end
        s:wait(1)
    until math.abs(self.rot_x) <= 32
    self.rot_x = 0
end

-- Brings the roll of the body back to 0.
function part.zrot(self, s)
    self:stop_script("zrot")
    s:set_script_name("zrot")
    repeat
        if self.rot_z >= 0 then
            if self.rot_z > 0 then
                self.rot_z = self.rot_z - 64
            end
        else
            self.rot_z = self.rot_z + 64
        end
        s:wait(1)
    until math.abs(self.rot_z) <= 64
    self.rot_z = 0
end

-- Slides to a random side, leaning over, fires in the middle of it and comes to rest again. Within 5000 of the player
-- it also draws back. s[-2]: speed to the side, s[-1]: how far it leans.
function part.strafe_and_fire(self, s)
    s:reserve(2)
    s[-2] = 200
    s[-1] = 300
    if game.random(2) ~= 0 then
        s[-2] = s[-2] * -1
        s[-1] = s[-1] * -1
    end
    while math.abs(self.local_vel_x) < 200 do
        self.local_vel_x = game.approach(self.local_vel_x, s[-2], 8)
        self.rot_z = game.approach(self.rot_z, s[-1], 6)
        if self.player_distance_squared < 25000000 then
            self:spawn(part.slow_down, -50, 25)
        end
        s:wait(1)
    end
    self:spawn(part.zrot)
    self:spawn(part.fire)
    s:wait(8)
    -- Slows down and leans to the other side.
    while math.abs(self.local_vel_x) > 0 do
        self.local_vel_x = game.approach(self.local_vel_x, 0, 6)
        self.rot_z = game.approach(self.rot_z, sar(i32(-s[-1]), 1), 6)
        s:wait(1)
    end
    self:spawn(part.zrot)
    self.local_vel_x = 0
    return s:ret(0)
end

-- The usual attack. Within 5000 of the player it slides sideways and fires once; from farther away it flies at him,
-- for 30 ticks at most, stops and fires twice. s[-1]: how long it still flies, in steps of 3 ticks.
function part.close_in_and_fire(self, s)
    local result
    s:reserve(1)
    self:set_sense_flags(16)
    self:set_turn_divisor(4)
    self.object_c = game.player
    if 25000000 >= self:distance_squared_to_point(self.object_c.pos_x, self.pos_y, self.object_c.pos_z) then
        s:call(part.strafe_and_fire)
        result = s.result
        s.result = result -- keeps it over the wait
        s:wait(3)
        result = s.result
    else
        self:spawn_sibling(part.lean_into_turns)
        self:spawn(part.speed_up, 250, 25)
        s[-1] = 10
        while true do
            local steps_left = s[-1]
            s[-1] = s[-1] - 1
            local is_far =
                25000000 < self:distance_squared_to_point(self.object_c.pos_x, self.pos_y, self.object_c.pos_z)
            if steps_left == 0 or not is_far then
                break
            end
            s:wait(3)
        end
        self:stop_script("zrot")
        self:spawn_sibling(part.zrot)
        self:spawn(part.slow_down, 0, 50)
        s:wait(4)
        s:call(part.fire)
        s:wait(6)
        s:call(part.fire)
        result = s.result
    end
    s.result = result
    s:wait(1)
    result = s.result
    return s:ret(result)
end

-- One shot out of the gun, half as fast again as usual. s[-1]: the barrel, -1 = left, 1 = right (120 from the middle).
function part.fire_barrel(self, s)
    s:reserve(1)
    local kept_object_a = self.object_a
    -- 7902739 = 0x00789613: shot 19 in the lowest byte, its colour above.
    self.object_a = self:fire_shot_from_bone_offset(3, 7902739, s[-1] * 120, 0, 1000)
    self.object_a.vel_x = self.object_a.vel_x + sar(self.object_a.vel_x, 1)
    self.object_a.vel_y = self.object_a.vel_y + sar(self.object_a.vel_y, 1)
    local faster_z = i32(self.object_a.vel_z + sar(self.object_a.vel_z, 1))
    self.object_a.vel_z = faster_z
    self.object_a = kept_object_a
    return s:ret(faster_z)
end

-- A shot from each barrel, four ticks apart.
function part.fire_both_barrels(self, s)
    s:wait(4)
    s:push(-1)
    s:call(part.fire_barrel, 1)
    s:wait(4)
    s:push(1)
    s:call(part.fire_barrel, 1)
    local result = s.result
    return s:ret(result)
end

-- Without its gun: one shot from the body, twice as fast and with a damage of 6000, all the health Blasto can have
-- without the upgrade.
function part.fire_from_body(self, s)
    local kept_object_a = self.object_a
    -- -6881517 = 0xFF96FF13: shot 19 in another colour.
    self.object_a = self:fire_shot_from_bone_offset(0, -6881517, 0, -200, 750)
    self.object_a.flags = self.object_a.flags | 32 -- 0x20: what it does to this shot is unknown
    self.object_a.damage = 6000
    self.object_a.vel_x = self.object_a.vel_x * 2
    self.object_a.vel_y = self.object_a.vel_y * 2
    local faster_z = i32(self.object_a.vel_z * 2)
    self.object_a.vel_z = faster_z
    self.object_a = kept_object_a
    return s:ret(faster_z)
end

-- Two fireballs that follow the player (shot 13, script meatskr), one from each barrel.
function part.fire_fireballs(self, s)
    s:wait(4)
    self:fire_shot_from_bone_offset(3, 13, -120, 0, 1000)
    s:wait(4)
    return s:ret(self:fire_shot_from_bone_offset(3, 13, 120, 0, 1000))
end

-- Stops, points the gun ahead and fires: mostly two shots, in one of four cases two fireballs, and without a gun the
-- heavy shot. Nothing happens while the player is invisible; with the gun also not while it turns back into its area.
-- Runs beside another part or is called by one.
function part.fire(self, s)
    local result
    result = game.invisible
    if result ~= 0 then
        return s:ret(result)
    end
    self:spawn(part.slow_down, 0, 50)
    self:spawn(part.aim_gun_ahead)
    self:set_sense_flags(16)
    self:set_turn_divisor(2)
    if self.scaled_bone ~= 3 then
        result = b2i(self.script_int_d == 0)
        if result ~= 0 then
            if game.random(4) == 0 then
                s:call(part.fire_fireballs)
                result = s.result
            else
                s:call(part.fire_both_barrels)
                result = s.result
            end
        end
    else
        s:call(part.fire_from_body)
        result = s.result
    end
    self:spawn(part.gun)
    return s:ret(result)
end

-- In the fight: stays 2000 above the player and bobs a little. When he is more than 3500 above or below the height
-- the boss was placed at, it goes back to that height.
function part.hover_above_player(self, s)
    s:reserve(1)
    self:stop_script("height")
    s:set_script_name("height")
    self.object_b = game.player
    while true do
        if i32(math.abs(i32(self.object_b.pos_y - self.vector_a_y))) <= 3500 then
            local next_y = game.approach(self.pos_y, self.object_b.pos_y - 2000, 8)
            local climb = i32(next_y - self.pos_y)
            self.vel_y = climb + sar(game.sine(game.frame << 7), 6)
        else
            local next_y = game.approach(self.pos_y, self.vector_a_y, 16)
            local climb = i32(next_y - self.pos_y)
            self.vel_y = climb + sar(game.sine(game.frame << 7), 6)
        end
        s:wait(1)
    end
end

-- Turns for some ticks and leans over, the more the faster it flies. s[-2]: angle per tick, s[-1]: number of ticks.
function part.turn_by_steps(self, s)
    s:reserve(2)
    self:stop_script("zrot")
    while true do
        local ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self.rot_y = self.rot_y + s[-2]
        if math.abs(self.rot_z) < 512 then
            self.rot_z = self.rot_z + sar(i32(s[-2] * self.local_vel_z), 7)
        end
        s:wait(1)
    end
    self:spawn_sibling(part.zrot)
end

-- Leans to the side it is turning to, until 45 degrees are reached. s[-1]: its yaw a tick ago.
function part.lean_into_turns(self, s)
    s:reserve(1)
    self:stop_script("zrot")
    s:set_script_name("zrot")
    s[-1] = self.rot_y
    s:wait(1)
    while math.abs(self.rot_z) < 512 do
        if i32(self.rot_y - s[-1]) >= 0 then
            self.rot_z = self.rot_z + 32
        else
            self.rot_z = self.rot_z - 32
        end
        s[-1] = self.rot_y
        s:wait(1)
    end
    self:spawn_sibling(part.zrot)
end

-- Flies forward faster, up to a speed, and brings a negative pitch back to 0.
-- s[-2]: the speed, s[-1]: how much it gains per tick.
function part.speed_up(self, s)
    s:reserve(2)
    self:stop_script("throttl")
    self:stop_script("sound")
    s:set_script_name("throttl")
    while self.local_vel_z < s[-2] do
        s:wait(1)
        self.local_vel_z = self.local_vel_z + s[-1]
        if self.rot_x < 0 then
            self.rot_x = self.rot_x + 64
        end
    end
    self.local_vel_z = s[-2]
end

-- Slows down to a speed, below 0 it flies backwards. Meanwhile the pitch goes down to -512, then back to 0.
-- s[-2]: the speed, s[-1]: how much it loses per tick.
function part.slow_down(self, s)
    s:reserve(2)
    self:stop_script("throttl")
    self:stop_script("sound")
    s:set_script_name("throttl")
    while self.local_vel_z > s[-2] do
        s:wait(1)
        self.local_vel_z = self.local_vel_z - s[-1]
        if -512 < self.rot_x then
            self.rot_x = self.rot_x - 64
        end
    end
    self.local_vel_z = s[-2]
    self:spawn_sibling(part.xrot)
end

-- It ran into a wall: turns by 16 steps of 100 (140 degrees), flies away from it, and begins the attack anew.
function part.on_touched_wall(self, s)
    s:reserve(1)
    self:stop_script("attack")
    self.local_vel_x = 0
    self.rot_x = 0
    self.rot_z = 0
    self:clear_sense_flags(16)
    self:spawn(part.turn_by_steps, self.script_int_c, 16)
    self:spawn(part.speed_up, 200, 25)
    s:wait(26)
    self:spawn(part.attack)
end

-- The boss is gone for good: sets switch 99, and the camera goes back to its usual place.
function part.on_removed(self, s)
    local found
    found, self.script_short_a = self:get_shared_value("SWITCH", 99)
    if found ~= 0 then
        self:set_shared_value("SWITCH", 99, 1)
    else
        self:create_shared_value("SWITCH", 99, 1)
    end
    game.reset_camera_offsets()
end

-- Nobody is near any more: only the camera goes back to its usual place.
function part.on_too_far(self, s)
    game.reset_camera_offsets()
end

-- Its health is gone: everything stops, and the script death lets it explode (way 11).
function part.on_killed(self, s)
    self:pause_scripts()
    self.local_vel_z = 0
    self.local_vel_x = 0
    self.forward_speed = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self:spawn("death", 11)
end
