-- Script SAUCER (OBJ) of the item SPIRE1 in MATT.
-- A flying saucer of Alienville. There is only one at a time. It drifts between its waypoints until it notices Blasto,
-- then circles him: it shoots, and now and then flies over him and drops a time bomb. After nine rounds it catches him
-- in a ray that blows up his head until it bursts, unless he does a backflip or gets behind a wall.
-- script_int_a: from the placement; other than 0 = drops no bombs. script_int_b: 1 = has a waypoint to fly to.
-- script_int_c: 1 = touches a wall. script_int_d: 1 = touches the ground. script_short_a: number of the next waypoint.
-- script_short_b: full health. script_short_d: yaw it was placed with. shot_code: rounds of the attack.
-- vector_a: where it was placed. work_vector: the point it drifts to, 1200 above that at first.
script("SAUCER", "OBJ", function(self, s)
    self:hold_texture("eyeboss")
    self:join_group("sauCer", 0, "")
    -- object_a of the group is used as a number: how many saucers there are.
    if self.group.object_a > 0 then
        self:remove_self_with_respawn(30)
        return
    end
    self.group.object_a = self.group.object_a + 1
    self:spawn("setupAI")
    self.work_vector_x = self.pos_x
    self.work_vector_y = self.pos_y
    self.work_vector_z = self.pos_z
    self.work_vector_y = self.work_vector_y - 1200
    s:wait(1)
    self:spawn("SLINKO", game.get_enemy_sound_bank(), 11, 666) -- its hum: sound 11, id 666
    self.script_short_b = self.health
    -- 5122 = 0x1402: cannot be frozen or burnt to ashes, has a sound of its own when hit, counts as a shot.
    self.flags = self.flags | 5122
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    self.drag_x = 4080
    self.drag_z = 4080
    self.vector_a_x = self.pos_x
    self.vector_a_y = self.pos_y
    self.vector_a_z = self.pos_z
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("TYMBOMB", 1)
    self.script_short_d = self.rot_y
    self.bottom_offset = idiv(self.height, 2)
    self:spawn(part.begin_patrol)
end)

-- The model of the bomb is there: hangs a hidden one on the saucer. Probably that kept the model in memory.
function part.on_model_loaded(self, s)
    self:spawn_attached_actor("TYMBOMB", "hideIt", 7174516)
end

-- Watches how far it is from home. More than 20000 away it gives up, flies homewards for five seconds and is removed.
-- s[-1]: ticks of the way home.
function part.leave_when_far_from_home(self, s)
    s:reserve(1)
    while 400000000 >= self:distance_squared_to_point(self.vector_a_x, self.pos_y, self.vector_a_z) do
        s:wait(20)
    end
    s[-1] = 150
    self:stop_script("attack")
    while true do
        local ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self:set_sense_flags(16) -- turns to its target
        self:turn_to_point(self.vector_a_x, self.pos_y, self.vector_a_z)
        self:set_turn_divisor(2)
        s:wait(1)
    end
    self:remove_self()
end

-- (Re)starts its quiet life: at the beginning, and again when an attack has ended.
function part.begin_patrol(self, s)
    self:spawn("health", 0, self.script_short_b) -- the health bar of a boss
    self:spawn(part.leave_when_far_from_home)
    -- 0x30003: sees the player, notices him near, runs its animation, stays when he is far away.
    self:replace_sense_flags(196611)
    self.collision_mask = 135 -- 0x87: walls, floors, other actors and the polygons of platforms and doors
    self.collision_kind = 2048 -- 0x800: a target
    self.script_int_b = 0
    self.script_short_a = 0
    self.script_int_c = 0
    self.script_int_d = 0
    self.shot_code = 0
    self:spawn(part.idle)
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:on_event(part.on_touched_ground, event.touched_ground)
    self:spawn(at("deflect")) -- weak shots bounce off it
    if game.scripts_blocked ~= 0 then
        return
    end
    self:on_event(part.on_sees_player, event.sees_player)
    self:on_event(part.on_sees_player, event.player_near)
    self:on_event(part.on_sees_player, event.hit)
    self:on_event(part.on_too_far, event.too_far)
end

-- Nobody is near any more: makes room for another saucer and may come back after a second.
function part.on_too_far(self, s)
    self.group.object_a = self.group.object_a - 1
    self:remove_self_with_respawn(30)
end

-- Remembers for 10 ticks that it touches a wall.
function part.on_touched_wall(self, s)
    self.script_int_c = 1
    s:wait(10)
    self.script_int_c = 0
    self:on_event(part.on_touched_wall, event.touched_wall)
end

-- Remembers for 10 ticks that it touches the ground.
function part.on_touched_ground(self, s)
    self.script_int_d = 1
    s:wait(10)
    self.script_int_d = 0
    self:on_event(part.on_touched_ground, event.touched_ground)
end

-- At the beginning of a flight over the player: plays the animation of shooting, unless he is invisible.
function part.shoot_on_approach(self, s)
    s:wait(6)
    if game.invisible == 0 then
        self:spawn(at("HBOARD", "play_anim_once"), 12)
    end
end

-- It noticed the player or was hit: the attack. Each round it slides to one side of him, perhaps flies over him, and
-- shoots. It borrows its movements from HBOARD: bank(distance to the side, wait, roll, roll per tick, animation,
-- speed), pitch(angle, per tick, per tick back) and throtl(speed forward, change per tick).
function part.on_sees_player(self, s)
    self:stop_script("attack")
    s:set_script_name("attack")
    self:clear_sense_flags(3)
    self:remove_trigger(event.sees_player)
    self:remove_trigger(event.player_near)
    self:remove_trigger(event.hit)
    s:wait(1)
    self:spawn(at("deflect"))
    -- Lets the script "idle" finish its movement; it answers with a signal.
    self:signal_script("idle")
    while s:take_signal() == 0 do
        s:wait(5)
    end
    self:stop_script("origY")
    self:set_sense_flags(16)
    self:turn_to_player()
    self.object_a = game.player
    while true do
        self:spawn(part.alt, 0, 700 + game.random(400))
        if game.random(2) == 0 then
            self:spawn(at("HBOARD", "bank"), 3000, 0, 128, 32, 0, 200)
        else
            self:spawn(at("HBOARD", "bank"), -3000, 0, 128, 32, 0, 200)
        end
        s:wait(30)
        local wants_to_fly_over = game.random(3) == 0
        if wants_to_fly_over and 12250000 < self.player_distance_squared then
            -- From more than 3500 away: nose down, forward at full speed, and higher.
            self:spawn(at("HBOARD", "pitch"), -128, 64, 64)
            self:spawn(at("HBOARD", "throtl"), 300, 50)
            self:spawn(part.alt, 0, 1800 + game.random(300))
            s:wait(3)
            self:set_turn_divisor(4)
            self:spawn(part.shoot_on_approach)
            if self.script_int_a ~= 0 then
                -- Without bombs: up to 2500 from him.
                while true do
                    local way_is_free = self.script_int_c == 0
                    local is_far =
                        6250000 < self:distance_squared_to_point(self.object_a.pos_x, self.pos_y, self.object_a.pos_z)
                    if not way_is_free or not is_far then
                        break
                    end
                    s:wait(3)
                end
            else
                -- Up to 1800 from him, then the bomb (shot 23, script tymbomb) falls.
                while true do
                    local way_is_free = self.script_int_c == 0
                    local is_far =
                        3240000 < self:distance_squared_to_point(self.object_a.pos_x, self.pos_y, self.object_a.pos_z)
                    if not way_is_free or not is_far then
                        break
                    end
                    s:wait(3)
                end
                self:fire_shot_from_bone_offset(0, 23, 0, 400, 0)
            end
            while self.script_int_c ~= 0 do
                s:wait(5)
            end
            -- Nose up and backwards, until it is 3000 away from him again.
            self:spawn(at("HBOARD", "pitch"), 128, 64, 64)
            self:spawn(at("HBOARD", "throtl"), -300, 100)
            self:spawn(part.alt, 0, 700 + game.random(800))
            self:set_turn_divisor(8)
            if game.invisible == 0 then
                while true do
                    local way_is_free = self.script_int_c == 0
                    local is_near =
                        self:distance_squared_to_point(self.object_a.pos_x, self.pos_y, self.object_a.pos_z) < 9000000
                    if not way_is_free or not is_near then
                        break
                    end
                    s:wait(2)
                end
            end
            while self.script_int_c ~= 0 do
                s:wait(5)
            end
        end
        if game.invisible == 0 then
            self:set_anim(12) -- shoots at the frames of this animation
            self:wait_anim_finished()
        else
            -- It cannot see him any more: back to the quiet life. This script goes on all the same.
            s:stop_other_scripts()
            self:remove_all_triggers()
            self:clear_sense_flags(16)
            self:spawn(part.begin_patrol)
        end
        self:set_anim(0)
        self:spawn(at("HBOARD", "throtl"), 0, 100)
        if self.object_a.health < 0 then
            self.shot_code = 0
        end
        local had_enough_rounds = b2i(self.shot_code >= 8)
        self.shot_code = self.shot_code + 1
        if game.invisible == 0 and game.invulnerable == 0 and game.level_ending == 0 and had_enough_rounds ~= 0 then
            -- 0x2000 on the player: he is just losing his head (getHead).
            if self.object_a.flags & 8192 == 0 then
                break
            end
        end
    end
    self:spawn(part.attack)
end

-- Drifts from waypoint to waypoint, leaning to one side and the other. A signal from the attack ends it, and it
-- answers with a signal when it is ready.
function part.idle(self, s)
    self:stop_script("idle")
    s:set_script_name("idle")
    self:set_anim(0)
    repeat
        self:spawn(part.alt, 600 + game.random(400), 0)
        local needs_waypoint = self.script_int_b == 0
        local waypoint_id = self:get_waypoint_id(self.script_short_a)
        if needs_waypoint and waypoint_id ~= 0 then
            self.work_vector_x = self:get_waypoint_x(self.script_short_a)
            self.work_vector_z = self:get_waypoint_z(self.script_short_a)
            self.script_short_a = self.script_short_a + 1
            self.script_int_b = 1
        elseif self.script_int_b == 0 then
            -- After the last one: begins anew.
            self.script_short_a = 0
        end
        self:spawn(at("HBOARD", "bank"), -1000, 0, 128, 32, 0, 200)
        s:call(part.drift_on)
        if s:take_signal() ~= 0 then
            self:signal_script("attack")
            return
        end
        self:spawn(at("HBOARD", "bank"), 1000, 0, 128, 32, 0, 200)
        s:call(part.drift_on)
    until s:take_signal() ~= 0
    self:signal_script("attack")
end

-- Waits for the slide to the side, then flies on when the target is more than 1000 away.
function part.drift_on(self, s)
    s:wait(50)
    local result =
        b2i(1000000 < self:distance_squared_to_point(self.work_vector_x, self.work_vector_y, self.work_vector_z))
    if result ~= 0 then
        s:call(part.fly_to_waypoint)
        result = s.result
    end
    return s:ret(result)
end

-- Turns to work_vector and flies there; without a new waypoint only a little way, to get back to its place. In the end
-- it turns back to the yaw it was placed with.
function part.fly_to_waypoint(self, s)
    local result
    self:stop_script("origY")
    if self.script_int_b == 0 then
        self:set_sense_flags(16)
        self:turn_to_point(self.work_vector_x, self.work_vector_y, self.work_vector_z)
        self:set_turn_divisor(8)
        s:wait(5)
        self:clear_sense_flags(16)
        self:spawn(at("HBOARD", "throtl"), 50, 10)
        s:wait(5)
        self:spawn(at("HBOARD", "throtl"), 0, 50)
        result = 50
    else
        self:set_sense_flags(16)
        self:turn_to_point(self.work_vector_x, self.work_vector_y, self.work_vector_z)
        self:set_turn_divisor(8)
        s:wait(5)
        self:spawn(at("HBOARD", "throtl"), 100, 10)
        s:wait(2)
        -- Until it is within 800 of the point or meets a wall.
        while true do
            local way_is_free = self.script_int_c == 0
            local is_far = 640000 < self:distance_squared_to_point(self.work_vector_x, self.pos_y, self.work_vector_z)
            if not way_is_free or not is_far then
                break
            end
            s:wait(3)
        end
        while self.script_int_c ~= 0 do
            s:wait(5)
        end
        self.script_int_b = 0
        self:clear_sense_flags(16)
        self:spawn(at("HBOARD", "throtl"), 0, 50)
        result = 50
        s.result = result -- keeps it over the wait
        s:wait(2)
        result = s.result
    end
    self:spawn(at("HBOARD", "origy"))
    return s:ret(result)
end

-- The ray: a band of light from the saucer to the player that pumps up his head, again every 17 ticks, until it bursts
-- (script getHead). A backflip shakes it off; it also ends when the feeler meets a wall between the two.
-- s[-1]: ticks since the last pumping.
function part.attack(self, s)
    local _
    s:reserve(1)
    s:set_script_name("attack")
    self:spawn(part.alt, 0, 1000)
    self.object_a = game.player
    local player = s:with(self.object_a)
    player:spawn(at("getHead"))
    _ = s:end_with()
    self.shot_code = 100 -- lets update_shot_trail draw the band of light
    s:wait(2)
    s[-1] = 0
    if self:get_loop_sound(667) == 0 then
        self:start_loop_sound("en04", 40, 667)
    end
    self.object_b = self:spawn_actor("", "feeler")
    self.object_b.script_int_b = 0
    -- Animation 32 of the player is the backflip; a scale of 0 of his head means that it is gone.
    while game.invulnerable == 0 and self.object_a.health > 0 and self.object_a.anim_id ~= 32 and self.object_a.bone_scale_x ~= 0 and self.object_b.script_int_b == 0 do
        self:update_shot_trail()
        local time_to_pump = b2i(s[-1] == 16)
        s[-1] = s[-1] + 1
        if time_to_pump ~= 0 then
            player = s:with(self.object_a)
            player:spawn(at("getHead", "pump_up"), 0)
            _ = s:end_with()
            s[-1] = 0
        end
        s:wait(1)
    end
    local feeler = s:with(self.object_b)
    feeler:remove_self()
    _ = s:end_with()
    if self.object_a.anim_id == 32 then
        player = s:with(self.object_a)
        player:spawn(at("getHead", "pump_up"))
        _ = s:end_with()
    end
    self:stop_loop_sound(667)
    s:stop_other_scripts()
    self:remove_all_triggers()
    self:spawn(part.begin_patrol)
end

-- It touched the ground while it changed its height: bounces back for 9 ticks, then alt goes on with another height.
-- s[-5]: how far alt still had to go, more than 0 = down. s[-4], s[-3]: the two arguments of alt.
-- s[-2]: speed up or down, s[-1]: ticks left.
function part.bounce_off_ground(self, s)
    s:reserve(5)
    s[-1] = 6
    while true do
        local ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        if s[-5] >= 0 then
            s[-2] = s[-2] - 15
        else
            s[-2] = s[-2] + 15
        end
        self.vel_y = s[-2]
        s:wait(1)
    end
    s[-1] = 3
    while true do
        local ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        if s[-5] >= 0 then
            s[-2] = s[-2] + 15
        else
            s[-2] = s[-2] - 15
        end
        self.vel_y = s[-2]
        s:wait(1)
    end
    self.vel_y = 0
    -- The new height is 300 away from the old one. Over the player s[-3] counts upwards, so on the way down
    -- "- 300" makes the target even lower: probably a mistake of the original.
    if s[-5] >= 0 then
        if s[-4] == 0 then
            self:spawn(part.alt, 0, s[-3] - 300)
            return
        end
        self:spawn(part.alt, s[-4] - 300, 0)
        return
    end
    if s[-4] == 0 then
        self:spawn(part.alt, 0, s[-3] + 300)
        return
    end
    self:spawn(part.alt, s[-4] + 300, 0)
end

-- Goes to a height and keeps it.
-- s[-7]: the height below work_vector_y, or 0: then s[-6] is the height above the player, and it follows him.
-- s[-5]: the height as y. s[-4]: how far it is. s[-3]: not used. s[-2]: angle of the sine that makes the movement
-- soft at both ends. s[-1]: y at the beginning of the movement.
function part.alt(self, s)
    s:reserve(7)
    self:stop_script("alt")
    s:set_script_name("alt")
    if s[-7] == 0 then
        self.object_c = game.player
    else
        s[-5] = self.work_vector_y + s[-7]
        self.object_c = 0
    end
    repeat
        if self.object_c ~= 0 then
            s[-5] = self.object_c.pos_y - s[-6]
            -- The player is far above or below: back to the height where it was placed.
            if i32(math.abs(i32(self.object_c.pos_y - self.vector_a_y))) > 3000 then
                s[-5] = self.vector_a_y
            end
        end
        local distance = i32(s[-5] - self.pos_y)
        s[-4] = distance
        if distance == 0 then
            s:wait(10)
        else
            -- From 3072 (sine -1) to about 1024 (sine 1): sine + 4096, shifted by 13, goes from 0 to 1.
            s[-2] = 3072
            s[-1] = self.pos_y
            while self.script_int_d == 0 and s[-2] > 1016 do
                s[-2] = s[-2] - 64
                local start_y = s[-1]
                local whole_way = s[-4]
                local next_y = i32(start_y + sar(i32(whole_way * i32(game.sine(s[-2]) + 4096)), 13))
                self.vel_y = game.approach(0, next_y - self.pos_y, 4)
                s:wait(1)
            end
            if self.script_int_d ~= 0 then
                self:spawn(part.bounce_off_ground, s[-4], s[-7], s[-6])
                return
            end
        end
    until self.object_c == 0
    while true do
        self.vel_y = game.approach(0, s[-5] - self.pos_y, 4)
        s:wait(1)
    end
end

-- Its health is gone: it spins faster and faster for 50 ticks, smoking and howling, then explodes (way 13 of the
-- script death, which also makes room for the next saucer). s[-1]: ticks left.
function part.on_killed(self, s)
    s:reserve(1)
    self:stop_script("die")
    s:set_script_name("die")
    self:stop_script("attack")
    self:stop_script("idle")
    self:remove_all_triggers()
    s:wait(1)
    self:stop_loop_sound(667)
    self:clear_sense_flags(16)
    self:spawn(at("HBOARD", "throtl"), 100, 10)
    self:set_anim(0)
    s[-1] = 50
    while true do
        local ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        -- The hum gets louder and softer, higher and lower.
        self:set_loop_sound_volume(666, 100 - sar(i32(50 * game.sine(s[-1] * 800)), 12))
        self:set_loop_sound_pitch(666, sar(i32(20 * game.sine(s[-1] * 800)), 12) - 15)
        self.rot_y = self.rot_y + i32(55 - s[-1]) * 15
        game.create_emitter(10, self.pos_x, self.pos_y, self.pos_z, 2, 0)
        s:wait(1)
    end
    self:spawn(at("death"), 13)
end
