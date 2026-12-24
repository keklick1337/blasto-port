-- Script COP (OBJ) of the item SPIRE1 in BUZZ.
-- The robot policeman on wheels, a boss with a bar of health, once in SPORT2 and once in SPIRE1. He drives around the
-- middle of his arena, always about as far from it as the player is, and stops now and then to attack: from afar he
-- throws an ice grenade, near he rears up and drives into the player or strikes with his arm.
-- From the placement: script_int_a and script_int_b = the nearest and the farthest he goes from the middle of the
-- arena, in hundreds of units; waypoint 7 = that middle.
-- Kept while he lives: object_a = the player, vector_a = the middle of the arena, script_short_c = how much higher the
-- engine sounds now, script_short_d = the same for his present speed,
-- script_int_d = 1: he fights in earnest.

-- Runs when he appears: health bar, senses, triggers, engine and fight.
script("COP", "OBJ", function(self, s)
    self:spawn_sibling("setupAI")
    s:wait(1)
    self.object_a = game.player
    self:hold_texture("EYEBOSS") -- picture of the bits he bursts into
    self.flags = self.flags | 2 -- cannot be frozen or burnt to ashes
    self:spawn("health", 0, self.health)
    self:attach_shadow()
    self.collision_mask = 135 -- walls, floors, other actors, moving platforms
    -- 0x7001B: sees the player, notices him near, looks for the floor, turns to his target, animation runs, stays when
    -- the player is far away, keeps to his kind of ground.
    self:replace_sense_flags(458779)
    self:set_anim(0)
    self:on_event(part.on_removed, event.removed)
    self:on_event(part.on_killed, event.killed)
    self:on_event(part.on_too_far, event.too_far)
    self:spawn(part.engine_sound)
    self:spawn(part.start_fight)
end)

-- The sound of the engine, beside everything else: its pitch jumps up when he speeds up and sinks slowly.
-- s[-3]: the sound that was started, -1 = none. s[-2]: bank of the enemies. s[-1]: pitch of the loop now, in notes.
function part.engine_sound(self, s)
    s:reserve(3)
    s[-2] = game.get_enemy_sound_bank()
    -- 666: number of the loop at this actor. Tries twice a second until there is a voice for it.
    s[-3] = self:start_loop_sound(s[-2], 13, 666)
    while self:get_loop_sound(666) == 0 do
        s[-3] = self:start_loop_sound(s[-2], 13, 666)
        s:wait(15)
    end
    if s[-3] ~= -1 then
        local base_pitch = i32(game.get_sound_pitch(s[-2], s[-3], -1) - 6) -- six notes below its own
        game.slide_sound_pitch(s[-2], s[-3], base_pitch, 0, 2)
    end
    while true do
        -- Up by half of what is missing, down by one note a tick.
        if self.script_short_c > s[-1] then
            s[-1] = s[-1] + (1 + sar(i32(self.script_short_c - s[-1]), 1))
            self:set_loop_sound_pitch(666, s[-1])
        elseif self.script_short_c < s[-1] then
            s[-1] = s[-1] - 1
            self:set_loop_sound_pitch(666, s[-1])
        end
        -- The wanted pitch itself goes back to that of his speed.
        if self.script_short_c > self.script_short_d then
            self.script_short_c = self.script_short_c - 1
        end
        if self.script_short_c < self.script_short_d then
            self.script_short_c = self.script_short_c + 1
        end
        s:wait(1)
    end
end

-- Nobody is near any more: he goes, to appear again later. But not while the player is dead, has just come back or is
-- in a scene; then he asks again after a second.
function part.on_too_far(self, s)
    local kept_target = self.object_a
    self.object_a = game.player
    -- invulnerable 2: the player came back a moment ago
    local player_is_active = game.controls_locked | b2i(self.object_a.health <= 0) | b2i(game.invulnerable == 2) == 0
    s:hold(kept_target)
    if player_is_active then
        self.object_a = s:take()
        self:remove_self()
        return
    end
    self.object_a = s:take()
    s:wait(30)
    self:on_event(part.on_too_far, event.too_far)
end

-- His health is gone: everything stops, and he bursts.
function part.on_killed(self, s)
    self:remove_all_triggers()
    s:stop_other_scripts()
    self:spawn("death", 24) -- 24: way to die, an explosion in his colours
end

-- He is gone for good: notes it in the shared value COPDIE of the level. In SPORT2 S2BABE waits for it.
-- s[-1]: the old value, not used.
function part.on_removed(self, s)
    s:reserve(1)
    local found
    found, s[-1] = self:get_shared_value("COPDIE", 0)
    if found == 0 then
        self:create_shared_value("COPDIE", 0, 1)
    else
        self:set_shared_value("COPDIE", 0, 1)
    end
end

-- Plays one animation and goes on with another. Arguments: s[-2] the first, s[-1] the next, -1 = none.
function part.copanim(self, s)
    s:reserve(2)
    self:stop_script("copAnim")
    s:set_script_name("copAnim")
    self:set_anim(s[-2])
    if s[-1] ~= -1 then
        self:wait_anim_finished()
        self:set_anim(s[-1])
    end
end

-- The sound that goes with the dust of a quick start, a third of a second late and each time a little different.
-- s[-1]: its pitch.
function part.start_sound(self, s)
    s:reserve(1)
    s:wait(10)
    s[-1] = game.get_sound_pitch(game.get_enemy_sound_bank(), 49, -1)
    local pitch_change = i32(game.random(8) - 5) -- 5 notes lower to 2 higher
    s[-1] = s[-1] + pitch_change
    local enemy_bank = game.get_enemy_sound_bank()
    game.slide_sound_pitch(enemy_bank, 49, s[-1], 0, 2)
    self:play_sound(game.get_enemy_sound_bank(), 49)
end

-- Clouds of dust behind his wheels. Argument: s[-4] for how many ticks; every second tick makes one.
-- s[-3], s[-2], s[-1]: where the cloud comes up.
function part.dust(self, s)
    s:reserve(4)
    self:stop_script("dust")
    s:set_script_name("dust")
    self:spawn_sibling(part.start_sound)
    s[-4] = sar(s[-4], 1)
    while true do
        local clouds_left = s[-4]
        s[-4] = s[-4] - 1
        if clouds_left == 0 then
            break
        end
        s[-3] = 0
        s[-2] = 0
        s[-1] = -400 -- behind him; z is forward
        s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
        game.set_emitter_color(game.create_emitter(11, s[-3], s[-2], s[-1], 4, 450), 75, 70, 65) -- 11: dust
        s:wait(2)
    end
end

-- Sets how slowly he turns: the faster he drives, the quicker. Argument: s[-2] his speed. s[-1]: the divisor.
function part.set_turning_for_speed(self, s)
    s:reserve(2)
    s[-1] = 12
    local divisor = i32(s[-1] + sar(i32(300 - s[-2]), 4))
    s[-1] = divisor
    self:set_turn_divisor(s[-1])
    return s:ret(divisor)
end

-- Speeds up. Arguments: s[-4] the speed to reach, s[-3] by how much in a tick, s[-2] 1 = leave the animation as it is.
-- s[-1]: the animation for that speed.
function part.accelerate(self, s)
    s:reserve(4)
    self:stop_script("throttl")
    s:set_script_name("throttl")
    s:push(s[-4])
    s:call(part.set_turning_for_speed, 1)
    self.script_short_c = sar(s[-3], 1)
    self.script_short_d = sar(s[-4], 4) - 5
    if s[-2] == 0 then
        if s[-4] >= 130 then
            s[-1] = 16 -- driving fast
        else
            s[-1] = 11 -- driving slowly
        end
        if s[-3] < 40 then
            self:spawn(part.copanim, s[-1], -1)
        else
            -- A quick start: he rears up first and leaves dust behind.
            self:spawn(part.copanim, 2, s[-1])
            self:spawn(part.dust, 30)
        end
    end
    while self.local_vel_z < s[-4] do -- z: his own direction forward
        s:wait(1)
        self.local_vel_z = self.local_vel_z + s[-3]
    end
    self.local_vel_z = s[-4]
end

-- Slows down. Arguments: s[-3] the speed to reach, s[-2] by how much in a tick, s[-1] 1 = leave the animation as it is.
-- Has the same script name as accelerate, so that only one of the two runs.
function part.brake(self, s)
    s:reserve(3)
    self:stop_script("throttl")
    s:set_script_name("throttl")
    s:push(s[-3])
    s:call(part.set_turning_for_speed, 1)
    self.script_short_c = sar(i32(-s[-2]), 1)
    self.script_short_d = sar(s[-3], 4) - 5
    while self.local_vel_z > s[-3] do
        s:wait(1)
        self.local_vel_z = self.local_vel_z - s[-2]
    end
    self.local_vel_z = s[-3]
    if s[-1] == 0 then
        if s[-3] >= 130 then
            self:spawn(part.copanim, 16, -1)
        else
            self:spawn(part.copanim, 11, -1)
        end
    end
end

-- Begins the fight. script_int_d is set here only, so the calmer way that attack knows for 0 is never seen.
function part.start_fight(self, s)
    self.script_int_d = 1
    self:spawn(part.find_arena)
end

-- Takes waypoint 7 as the middle of his arena, at his own height. Without it he stands still for ever.
function part.find_arena(self, s)
    self:stop_script("navigar") -- no part has this name here, only in EYEBOTB
    if self:get_waypoint_id(7) == 0 then
        game.debug_print("no waypoint 7", " for cop")
        return
    end
    self.vector_a_x = self:get_waypoint_x(7)
    self.vector_a_y = self.pos_y
    self.vector_a_z = self:get_waypoint_z(7)
    self:spawn(part.attack)
end

-- Turns away from the middle: to the point as far behind him as the middle is before him.
function part.turn_away_from_middle(self, s)
    local away_z = i32(self.pos_z + (self.pos_z - self.vector_a_z))
    self:turn_to_point(self.pos_x + (self.pos_x - self.vector_a_x), self.pos_y, away_z)
    return s:ret(away_z)
end

-- Turns to the middle of the arena.
function part.turn_to_middle(self, s)
    local result_before = s.result
    self:turn_to_point(self.vector_a_x, self.pos_y, self.vector_a_z)
    return s:ret(result_before)
end

-- A blow reached the player. Arguments: s[-5], s[-4], s[-3] the place, s[-2] the damage, s[-1] 1 = he is crushed when
-- it kills him. If he is frozen he breaks to pieces instead.
function part.hurt_player(self, s)
    local player, outcome, _
    s:reserve(5)
    player = s:with(self.object_a)
    local player_frozen = player:signal_script("frozen") -- 1 when a script of this name runs on him
    _ = s:end_with()
    if player_frozen == 0 then
        outcome = b2i(game.invulnerable == 0)
        if outcome ~= 0 then
            s[-1] = b2i(s[-1] ~= 0 and self.object_a.health < s[-2])
            local damage = s[-2]
            player = s:with(self.object_a)
            player:damage_self(damage)
            _ = s:end_with()
            game.create_emitter(2, s[-5], s[-4], s[-3], 16, 0) -- 2: red smoke
            outcome = s[-1]
            if outcome ~= 0 then
                outcome = game.kill_player(0, 5) -- animation 5 of the usual set: crushed
            end
        end
    else
        player = s:with(self.object_a)
        player:raise_event(36) -- event.frozen
        _ = s:end_with()
        outcome = 36
    end
    return s:ret(outcome)
end

-- The fight, round after round: drive around the arena, slow down, then attack or spin once on the spot.
-- s[-5]: direction of the next spin, 1 or -1. s[-4]: ticks left of a phase. s[-3], s[-2], s[-1]: a point beside him.
function part.attack(self, s)
    local player, _
    s:reserve(5)
    self:stop_script("attack")
    s:set_script_name("attack")
    s[-5] = 1
    self:set_turn_divisor(16)
    while true do
        -- Phase 1: off he goes. script_int_d is always 1, so the slow drive never happens.
        if self.script_int_d == 0 then
            local slow_speed = i32(110 + game.random(220))
            self:spawn(part.accelerate, slow_speed, 10 + game.random(40), 0)
        else
            local fast_speed = i32(220 + game.random(110))
            self:spawn(part.accelerate, fast_speed, 30 + game.random(30), 0)
        end
        s[-5] = s[-5] * -1
        s[-4] = 10
        while true do
            local start_ticks_left = s[-4]
            s[-4] = s[-4] - 1
            if start_ticks_left == 0 then
                break
            end
            s:call(part.steer)
        end
        -- Phase 2: drives on for 50 to 139 ticks, or 20 to 49 when the placement has a nearest distance (script_int_a).
        -- Ends early when the player comes within 2200 or is frozen.
        if self.script_int_a == 0 then
            s[-4] = 50 + game.random(90)
        else
            s[-4] = 20 + game.random(30)
        end
        while true do
            local drive_ticks_left = s[-4]
            s[-4] = s[-4] - 1
            local drive_on = drive_ticks_left ~= 0 and 4840000 < self.player_distance_squared -- 2200 squared
            s:hold(b2i(drive_on))
            player = s:with(self.object_a)
            local frozen_meanwhile = player:signal_script("frozen")
            _ = s:end_with()
            local held_drive_on = s:take()
            if held_drive_on == 0 or frozen_meanwhile ~= 0 then
                break
            end
            s:call(part.steer)
        end
        -- Phase 3: slows down to walking pace, and rolls on a little unless the player is frozen.
        self:spawn(part.brake, 20, 10, 0)
        player = s:with(self.object_a)
        local player_frozen = player:signal_script("frozen")
        _ = s:end_with()
        if player_frozen == 0 then
            s[-4] = 10 + game.random(10)
            while true do
                local roll_ticks_left = s[-4]
                s[-4] = s[-4] - 1
                if roll_ticks_left == 0 then
                    break
                end
                s:call(part.steer)
            end
        end
        -- Phase 4: attacks a frozen player always, others five times out of six.
        player = s:with(self.object_a)
        player_frozen = player:signal_script("frozen")
        _ = s:end_with()
        local is_peaceful = self.script_int_d == 0
        local chance_missed = game.random(6) == 0
        if player_frozen ~= 0 or not is_peaceful and not chance_missed then
            self:set_turn_divisor(4)
            self:turn_to_player()
            local player_near = self.player_distance_squared < 6250000 -- 2500 squared
            s:hold(b2i(player_near))
            player = s:with(self.object_a)
            player_frozen = player:signal_script("frozen")
            _ = s:end_with()
            if s:take() | player_frozen == 0 then
                -- Far away and not frozen: an ice grenade.
                self:spawn(part.throw_ice_grenade)
                self:stop_script("copAnim")
                self:set_anim(12) -- swings his arm
                self:wait_anim_finished()
            else
                self:stop_script("copAnim")
                -- The place his arm reaches: 1200 beside him, at the height of the player.
                s[-3] = -1200
                s[-2] = 0
                s[-1] = 0
                s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
                local arm_x = s[-3]
                local player_y = self.object_a.pos_y
                local arm_z = s[-1]
                player = s:with(self.object_a)
                local arm_distance_squared = player:distance_squared_to_point(arm_x, player_y, arm_z)
                _ = s:end_with()
                if arm_distance_squared >= 810000 then -- 900 squared
                    -- Not beside him: rears up and drives at the player for up to half a second, until he is within
                    -- 1500. wheelie_strike looks whether the wheels hit him.
                    self:set_anim(2)
                    self:spawn(part.wheelie_strike)
                    s[-4] = 15
                    self:spawn(part.accelerate, 40, 40, 1)
                    while true do
                        local player_ahead = 2250000 < self.player_distance_squared -- 1500 squared
                        local charge_ticks_left = s[-4]
                        s[-4] = s[-4] - 1
                        if not player_ahead or charge_ticks_left == 0 then
                            break
                        end
                        s:wait(1)
                    end
                    self:spawn(part.brake, 0, 10, 1)
                    if s[-4] <= 0 then
                        s[-4] = 5
                    end
                    s:wait(s[-4])
                    self:stop_script("wheel")
                else
                    -- Beside him: strikes with the arm. The blow lands after 10 ticks, if the player is still there.
                    self:clear_sense_flags(16) -- 16: stops turning meanwhile
                    self:set_anim(12)
                    s:wait(10)
                    s[-3] = -1200
                    s[-2] = 0
                    s[-1] = 0
                    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
                    local blow_x = s[-3]
                    local target_y = self.object_a.pos_y
                    local blow_z = s[-1]
                    player = s:with(self.object_a)
                    local blow_distance_squared = player:distance_squared_to_point(blow_x, target_y, blow_z)
                    _ = s:end_with()
                    if blow_distance_squared < 810000 then
                        s:push(s[-3], s[-2], s[-1], 555, 0)
                        s:call(part.hurt_player, 5)
                    end
                    self:set_sense_flags(16)
                end
            end
            self:set_turn_divisor(16)
        else
            -- No attack: spins on the spot for half a second, a little more than half a turn (4096 is a full one), each
            -- round the other way.
            self:clear_sense_flags(16)
            s[-4] = 15
            while true do
                local spin_ticks_left = s[-4]
                s[-4] = s[-4] - 1
                if spin_ticks_left == 0 then
                    break
                end
                self.rot_y = self.rot_y + 150 * s[-5]
                s:wait(1)
            end
            self:set_sense_flags(16)
        end
    end
end

-- Runs beside the drive on the hind wheels. After 9 ticks he comes down: 1500 damage for a player within 800 of the
-- point before him, and crushed if that kills. The attack stops this script by its name when it ends sooner.
-- s[-3], s[-2], s[-1]: that point.
function part.wheelie_strike(self, s)
    local _
    s:reserve(3)
    s:set_script_name("wheel")
    s:wait(9)
    s[-3] = 0
    s[-2] = -700
    s[-1] = 900
    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 1)
    local strike_x = s[-3]
    local player_y = self.object_a.pos_y
    local strike_z = s[-1]
    local player = s:with(self.object_a)
    local distance_squared = player:distance_squared_to_point(strike_x, player_y, strike_z)
    _ = s:end_with()
    if distance_squared < 640000 then -- 800 squared
        s:push(s[-3], s[-2], s[-1], 1500, 1)
        s:call(part.hurt_player, 5)
    end
end

-- Throws an ice grenade (shot 26) out of the arm movement, higher the farther the player is: up to 3500, up to 5000,
-- and beyond. object_b: the grenade. y grows downwards, so less is higher.
function part.throw_ice_grenade(self, s)
    s:wait(12)
    self.object_b = self:fire_shot_from_bone_offset(0, 26, -750, -700, 400)
    if 12250000 >= self.player_distance_squared then
        self.object_b.vel_y = self.object_b.vel_y - 35
        return
    end
    if 25000000 >= self.player_distance_squared then
        self.object_b.vel_y = self.object_b.vel_y - 70
        return
    end
    self.object_b.vel_y = self.object_b.vel_y - 85
end

-- One tick of driving: keeps him as far from the middle of the arena as the player is, within the limits of the
-- placement. Too near to the middle he turns away from it, too far he turns to it; so he circles.
-- s[-3], s[-2]: squares of the nearest and the farthest distance allowed, s[-1]: square of the wanted one.
function part.steer(self, s)
    local _
    local outcome
    s:reserve(3)
    s[-3] = i32(self.script_int_a * self.script_int_a) * 10000
    s[-2] = i32(self.script_int_b * self.script_int_b) * 10000
    local middle_x = self.vector_a_x
    local player_y = self.object_a.pos_y
    local middle_z = self.vector_a_z
    local player = s:with(self.object_a)
    local player_to_middle_squared = player:distance_squared_to_point(middle_x, player_y, middle_z)
    _ = s:end_with()
    s[-1] = player_to_middle_squared
    if s[-1] >= s[-3] then
        if s[-1] > s[-2] then
            s[-1] = s[-2]
        end
    else
        s[-1] = s[-3]
    end
    local own_to_middle_squared = self:distance_squared_to_point(self.vector_a_x, self.pos_y, self.vector_a_z)
    local too_near = b2i(own_to_middle_squared < s[-1])
    if too_near == 0 then
        s.result = too_near
        s:call(part.turn_to_middle)
        outcome = s.result
    else
        s:call(part.turn_away_from_middle)
        outcome = s.result
    end
    s.result = outcome
    s:wait(1)
    outcome = s.result
    return s:ret(outcome)
end
