-- Script ROBOTH (OBJ) of the item FORT5 in MATT.
-- The flying head of the large robot, in the second half of the last fight. It flies at Blasto on two jets, brakes,
-- shoots, circles him sideways or flies off again. When it is beaten it staggers to the middle of the hall, crashes
-- there and leaves the floor (SAFPATH) on which the last scene begins.
--
-- What the fields hold here:
--   object_a        its own missile, for a moment (counter_missile)
--   object_b        the player
--   script_int_a    height given by ROBOTB; the head flies at most 3000 above it
--   script_int_b    during the crash: 1 when it lies on the ground
--   script_int_c    75 or -75: how much it turns per tick when it flies off, and to which side
--   script_int_d    1 while it speeds up, 0 while it brakes
--   script_short_a  extra length of the right jet's flame, script_short_c of the left one's, while it turns
--   script_short_b  ticks of the next turn
--   script_short_d  ticks until it looks at the player's height again
--   shot_code       loudness of the jets, 0 to 16
--   work_vector     the place where it will crash, given by BROBOT
-- Health up to 6660 is not real: at that value the head is beaten, and the crash begins.
script("ROBOTH", "OBJ", function(self, s)
    self:set_sense_flags(131072)
    self:spawn("setupAI")
    s:wait(1)
    -- The bar on the screen, with 6660 as its empty end.
    self:spawn("health", 6660, self.health)
    self.drag_x = 1
    self.drag_y = 1
    self.drag_z = 1
    self.gravity = 0
    self.width = 600
    self.height = 600
    self.depth = 600
    -- The loop sound of the jets: number 22 of the bank "bl01" (825257058); 666 is its number at this actor.
    self:spawn("SLINKO", 825257058, 22, 666)
    self.shot_code = 0
    -- Collides with walls (1), floor (2), actors (4) and 0x80.
    self.collision_mask = 135
    self:hold_texture("JET")
    self:hold_texture("JETPUFF")
    self:hold_texture("FIREGLOW")
    self:hold_texture("EXP_16BW")
    self:hold_texture("FIREBALL")
    -- 0x802: fire does nothing to it, and it dies by its own script only.
    self.flags = self.flags | 2050
    self.health = self.health + 6660
    self:on_event(part.crash_when_beaten, event.hit)
    self:spawn_sibling(part.draw_jets)
    s:wait(10)
    s:call(part.lift_off)
    self:set_turn_divisor(8)
    self:turn_to_player()
    self.object_b = game.player
    -- Clears a mark the player may still have, see counter_missile.
    self.object_b.flags = self.object_b.flags & -513
    self:spawn(part.counter_missile)
    self:spawn_sibling(part.follow_player_height, self.script_int_a - 3000)
    self.script_int_c = 75
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:spawn_sibling(part.reset_camera_later)
    return s:jump(part.fly_at_player)
end)

-- Flies at the player at full speed until it is within some 7000 of him, then either brakes and shoots or circles him.
function part.fly_at_player(self, s)
    s:set_script_name("main")
    -- The side of the next turn, by chance.
    if game.random(2) ~= 0 then
        self.script_int_c = self.script_int_c * -1
    end
    self:set_sense_flags(16)
    self:spawn_sibling(part.bank_into_turn)
    self:spawn(part.speed_up, 300, 35)
    -- 189000 * 256 = 6956 squared.
    while 189000 < sar(self.player_distance_squared, 8) do
        s:wait(3)
    end
    s:wait(1)
    self:stop_script("zrot")
    self:set_turn_divisor(4)
    self:spawn_sibling(part.level_roll)
    local attack = game.random(2)
    if attack == 0 then
        self:spawn(part.brake_and_shoot)
        return
    end
    if attack ~= 1 then
        return
    end
    -- 3: the side is drawn there.
    self:spawn(part.circle_player, 3)
end

-- Defence against heat seekers. When the player fires one at a single target the game sets the bit 512 of his flags.
-- The head then fires a missile of its own and lets the two fly at each other. s[-1]: one missile or the other.
function part.counter_missile(self, s)
    s:reserve(1)
    s:set_script_name("antiSkr")
    self.object_b = game.player
    while true do
        if self.object_b.flags & 512 ~= 0 then
            self.object_b.flags = self.object_b.flags & -513
            s:wait(5)
            local kept_object = self.object_a
            local players_missile = self:find_nuke_shot(4)
            s[-1] = players_missile
            s:hold(kept_object)
            if players_missile ~= 0 then
                self.object_a = self:fire_shot_from_bone_offset(0, 27, 0, -400, -100)
                if self.object_a ~= 0 then
                    -- object_a of a missile is its target. The bit 32 (leaving) keeps others from choosing it.
                    self.object_a.object_a = s[-1]
                    self.object_a.flags = self.object_a.flags | 32
                    s[-1] = self.object_a
                    self.object_a = self.object_a.object_a
                    if self.object_a ~= 0 then
                        self.object_a.flags = self.object_a.flags | 32
                        self.object_a.object_a = s[-1]
                    end
                end
            end
            self.object_a = s:take()
        end
        s:wait(1)
    end
end

-- First attack: brakes, fires once unless the player is invisible, and flies off.
function part.brake_and_shoot(self, s)
    s:set_script_name("main")
    self:spawn(part.slow_down, 125, 20)
    s:wait(3)
    if game.invisible == 0 then
        s:wait(5)
        self:spawn(part.fire, 0)
        s:wait(6)
    end
    s:wait(1)
    self:spawn(part.fly_away)
end

-- Turns to one side for 20 to 39 ticks while it gets faster, flies on a little and comes back.
function part.fly_away(self, s)
    s:set_script_name("main")
    self:set_turn_divisor(8)
    self:clear_sense_flags(16)
    self:spawn(part.speed_up, 240, 30)
    self.script_short_b = 20 + game.random(20)
    self:spawn(part.turn_away, self.script_int_c, self.script_short_b)
    local ticks_at_least = self.script_short_b + 10
    s:wait(ticks_at_least + game.random(15))
    self:spawn(part.slow_down, 180, 20)
    s:wait(4)
    self:spawn(part.fly_at_player)
end

-- Fires every 9 ticks until it is stopped. s[-1] goes to part fire.
function part.shoot(self, s)
    s:reserve(1)
    s:set_script_name("shoot")
    while true do
        s:wait(9)
        self:spawn(part.fire, s[-1])
    end
end

-- Second attack: stops, flies sideways round the player and shoots lasers at him all the time. Then flies off (one
-- time of three) or does the same to the other side. s[-2]: 0 to its left, 1 to its right, more: by chance.
-- s[-1]: how long, counted in steps of 2 ticks.
function part.circle_player(self, s)
    local steps_left
    s:reserve(2)
    s:set_script_name("main")
    if s[-2] > 1 then
        s[-2] = game.random(2)
    end
    self:set_turn_divisor(2)
    self:spawn(part.level_roll)
    self:spawn(part.slow_down, 0, 25)
    s:wait(4)
    -- 1: always looks straight at him.
    self:set_turn_divisor(1)
    self:spawn(part.shoot, 1)
    if s[-2] == 0 then
        self:spawn(part.roll_to_side, -1)
        self:spawn(part.strafe, -120, 15)
    else
        self:spawn(part.roll_to_side, 1)
        self:spawn(part.strafe, 120, 15)
    end
    s[-1] = 8 + game.random(7)
    while true do
        steps_left = s[-1]
        s[-1] = s[-1] - 1
        if steps_left == 0 then
            break
        end
        -- Backwards when he comes nearer than 2000.
        if self.player_distance_squared < 4000000 then
            self:spawn(part.slow_down, -100, 20)
        end
        s:wait(2)
    end
    self:spawn(part.strafe, 0, 50)
    self:spawn(part.level_roll)
    self:spawn(part.speed_up, 75, 8)
    self:clear_sense_flags(16)
    while self.local_vel_x ~= 0 do
        s:wait(2)
    end
    self:stop_script("shoot")
    if game.random(3) == 0 then
        self:spawn(part.fly_away)
        return
    end
    self:set_sense_flags(16)
    self:spawn(part.circle_player, b2i(s[-2] == 0))
end

-- Rolls by 32 per tick to an eighth of a turn (512). s[-2]: the side, -1 or 1; s[-1]: the angle to reach.
function part.roll_to_side(self, s)
    s:reserve(2)
    self:stop_script("zrot")
    s:set_script_name("zrot")
    s[-1] = s[-2] * 512
    if s[-1] <= 0 then
        while self.rot_z > s[-1] do
            self.rot_z = self.rot_z - 32
            s:wait(1)
        end
    else
        while self.rot_z < s[-1] do
            self.rot_z = self.rot_z + 32
            s:wait(1)
        end
    end
    self.rot_z = s[-1]
end

-- Brings the speed sideways to s[-2] (below 0 is to its left) by s[-1] per tick; a little up or down goes with it.
function part.strafe(self, s)
    s:reserve(2)
    self:stop_script("strafe")
    s:set_script_name("strafe")
    s[-1] = math.abs(s[-1])
    if s[-2] >= self.local_vel_x then
        while s[-2] > self.local_vel_x do
            self.local_vel_x = self.local_vel_x + s[-1]
            self.local_vel_y = -self.local_vel_x
            s:wait(1)
        end
    else
        while s[-2] < self.local_vel_x do
            self.local_vel_x = self.local_vel_x - s[-1]
            self.local_vel_y = self.local_vel_x
            s:wait(1)
        end
    end
    self.local_vel_x = s[-2]
end

-- The start: rises from the body for 15 ticks, faster and faster. s[-1]: ticks so far.
function part.lift_off(self, s)
    local still_rising
    s:reserve(1)
    s[-1] = 0
    self.script_int_d = 1
    while true do
        still_rising = b2i(s[-1] < 15)
        s[-1] = s[-1] + 1
        if still_rising == 0 then
            break
        end
        self.pos_y = self.pos_y - s[-1] * 5
        s:wait(1)
    end
    return s:ret(still_rising)
end

-- During the crash: at first it hardly turns to its target, then better and better. s[-1]: the turn divisor, halved
-- about once a second from 64 down to 2.
function part.tighten_turn(self, s)
    s:reserve(1)
    self:stop_script("lookie")
    s:set_script_name("lookie")
    s[-1] = 128
    while s[-1] > 2 do
        s[-1] = sar(s[-1], 1)
        self:set_turn_divisor(s[-1])
        s:wait(20 + game.random(10))
    end
end

-- During the crash: hits do nothing any more.
function part.keep_last_health(self, s)
    self.health = 6660
    self:on_event(part.keep_last_health, event.hit)
end

-- During the crash: rolls to and fro. s[-2]: the angle it goes to, up to 600 to each side; s[-1]: ticks until the next.
function part.roll_wildly(self, s)
    local ticks_left
    s:reserve(2)
    self:stop_script("zrot")
    s:set_script_name("zrot")
    while true do
        s[-1] = 10 + game.random(10)
        s[-2] = game.random(1200) - 600
        while true do
            ticks_left = s[-1]
            s[-1] = s[-1] - 1
            if ticks_left == 0 then
                break
            end
            self.rot_z = self.rot_z + sar(i32(s[-2] - self.rot_z), 4)
            s:wait(1)
        end
    end
end

-- During the crash: turns towards the point 2000 above the place of the crash.
function part.turn_to_crash_site(self, s)
    s:reserve(1)
    self:spawn(part.tighten_turn)
    self:set_turn_divisor(128)
    self:turn_to_point(self.work_vector_x, self.work_vector_y - 2000, self.work_vector_z)
end

-- The wreck smokes: every 3 ticks a cloud and some steam near it. s[-1]: the steam.
function part.smoke(self, s)
    s:reserve(1)
    while true do
        local wreck_x = self.pos_x
        local cloud_x = i32(wreck_x + game.random(200) - 100)
        local wreck_z = self.pos_z
        local cloud_y = i32(self.pos_y - 100)
        -- The 10 is probably meant to be 100, as everywhere else here.
        game.create_emitter(27, cloud_x, cloud_y, wreck_z + game.random(200) - 10, 8, 0)
        local steam_middle_x = self.pos_x
        local steam_x = i32(steam_middle_x + game.random(200) - 100)
        local steam_bottom_y = self.pos_y
        local steam_y = i32(steam_bottom_y - game.random(70))
        local steam_middle_z = self.pos_z
        s[-1] = game.create_emitter(5, steam_x, steam_y, steam_middle_z + game.random(200) - 100, 16, 0)
        game.set_emitter_frames_left(s[-1], 8)
        s:wait(3)
    end
end

-- During the crash: the jets work by fits and starts, fast and slow in turn.
function part.stutter(self, s)
    s:set_script_name("crazy")
    while true do
        local top_speed = i32(300 + game.random(300))
        self:spawn(part.speed_up, top_speed, 35 + game.random(35))
        s:wait(5 + game.random(10))
        self:spawn(part.slow_down, game.random(150), 50)
        s:wait(5 + game.random(10))
    end
end

-- During the crash: flies about 2000 above the place of the crash, up to 1024 higher while it speeds up and as much
-- lower while it brakes. s[-1]: angle for the sine, 1016 (sine nearly 1, below) to 3072 (sine -1, above);
-- s[-2]: the middle height.
function part.sway_above_crash_site(self, s)
    s:reserve(2)
    s:set_script_name("height")
    s[-1] = 1016
    s[-2] = self.work_vector_y - 2000
    self.script_short_d = -1
    while true do
        if self.script_int_d ~= 1 then
            if s[-1] > 1016 then
                s[-1] = s[-1] - 128
            end
        elseif s[-1] < 3072 then
            s[-1] = s[-1] + 128
        end
        local middle_y = s[-2]
        local wanted_y = i32(middle_y + sar(game.sine(s[-1]), 2))
        self.pos_y = game.approach(self.pos_y, wanted_y, 16)
        s:wait(1)
    end
end

-- It is hit. As long as more than 6660 health is left nothing else happens; below that it is beaten and crashes.
function part.crash_when_beaten(self, s)
    if self.health >= 6660 then
        self:on_event(part.crash_when_beaten, event.hit)
        return
    end
    -- First it staggers through the hall until it is near the point above the place of the crash.
    s:stop_other_scripts()
    self:remove_all_triggers()
    self:spawn(part.sway_above_crash_site)
    self.script_int_b = 0
    self.local_vel_x = 0
    self.local_vel_y = 0
    self.local_vel_z = 0
    s:wait(2)
    self:set_sense_flags(16)
    -- 4096 (0x1000): counts as a shot from now on.
    self.flags = self.flags | 4096
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:stop_script("health")
    self:on_event(part.keep_last_health, event.hit)
    self:spawn(part.turn_to_crash_site)
    self:spawn(part.stutter)
    self:spawn(part.roll_wildly)
    -- 4000000 = 2000 squared.
    while 4000000 < self:distance_squared_to_point(self.work_vector_x, self.work_vector_y - 2000, self.work_vector_z) do
        game.create_emitter(10, self.pos_x, self.pos_y - 500, self.pos_z, 4, 0)
        s:wait(1)
    end
    -- Then it stops, straightens itself and sinks: to 400 above the place, and down to it.
    self:spawn(part.slow_down, 0, 50)
    s:stop_other_scripts()
    s:wait(2)
    self:spawn(part.slow_down, 0, 50)
    self:spawn_sibling(part.level_roll)
    self:spawn_sibling(part.level_pitch)
    self:on_event(part.begin_last_scene, event.model_loaded)
    self:request_model("BOSCDIE", 0)
    s:wait(4)
    while self:move_to_position(self.work_vector_x, self.work_vector_y - 400, self.work_vector_z, 30) ~= 0 do
        game.create_emitter(10, self.pos_x, self.pos_y - 500, self.pos_z, 4, 0)
        s:wait(1)
    end
    while self:move_to_position(self.work_vector_x, self.work_vector_y, self.work_vector_z, 30) ~= 0 do
        game.create_emitter(10, self.pos_x, self.pos_y - 500, self.pos_z, 4, 0)
        s:wait(1)
    end
    self:stop_script("slinko")
    self:stop_loop_sound(666)
    -- It falls over: tilts by 800 (70 degrees).
    while self.rot_x < 800 do
        self.rot_x = self.rot_x + 50
        s:wait(1)
    end
    -- Variable 7 of the music: the fight with a boss, 1 = its first half.
    game.set_music_variable(7, 1)
    self:spawn(part.smoke)
    self.forward_speed = 0
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self:remove_all_triggers()
    s:wait(20)
    self.collision_kind = 0
    self.script_int_b = 1
end

-- The model of the dying Bosc is loaded. When the head lies on the ground, makes the shared value SAFPATH and waits
-- until the floor of that name sets it: Blasto stands still there. Then the last scene begins, and the head explodes.
function part.begin_last_scene(self, s)
    local _
    s:reserve(1)
    -- Kept by an actor nobody sees; 6517602 is the name "bsc".
    self:spawn_attached_actor("BOSCDIE", "hideIt", 6517602)
    while self.script_int_b == 0 do
        s:wait(5)
    end
    self:create_shared_value("SAFPATH", 0, 0)
    -- s[-1]: the shared value.
    s[-1] = 0
    while s[-1] == 0 do
        _, s[-1] = self:get_shared_value("SAFPATH", 0)
        s:wait(1)
    end
    self:spawn_actor("BOSCDIE", "BOSCDIE")
    game.controls_locked = 0
    local kept_object = self.object_a
    self.object_a = game.player
    self.object_a.vel_x = 0
    self.object_a.vel_y = 0
    self.object_a.vel_z = 0
    self.object_a.forward_speed = 0
    self.object_a.move_speed = 0
    game.controls_locked = 1
    self.object_a = kept_object
    self:spawn("death", 10)
end

-- Draws the flames of both jets in every tick. s[-1]: their length, up to 16 while it speeds up, back to 0 while it
-- brakes; half of it is used. The extra lengths of a turn go back by 1 per tick.
function part.draw_jets(self, s)
    s:reserve(1)
    while true do
        if self.script_int_d == 0 or s[-1] >= 16 then
            if s[-1] > 0 then
                s[-1] = s[-1] - 1
            end
        else
            s[-1] = s[-1] + 1
        end
        if self.script_short_a > 0 then
            self.script_short_a = self.script_short_a - 1
        end
        if self.script_short_c > 0 then
            self.script_short_c = self.script_short_c - 1
        end
        self:draw_jet_flame(sar(s[-1], 1) + self.script_short_a, 245, -210, -180)
        self:draw_jet_flame(sar(s[-1], 1) + self.script_short_c, -245, -210, -180)
        s:wait(1)
    end
end

-- Lets the right jet burn longer, for a turn to the left.
function part.boost_right_jet(self, s)
    local result
    result = b2i(self.script_short_a < 8)
    if result ~= 0 then
        result = self.script_short_a + 2
        self.script_short_a = result
    end
    return s:ret(result)
end

-- Lets the left jet burn longer, for a turn to the right.
function part.boost_left_jet(self, s)
    local result
    result = b2i(self.script_short_c < 8)
    if result ~= 0 then
        result = self.script_short_c + 2
        self.script_short_c = result
    end
    return s:ret(result)
end

-- Two seconds after the start: the camera goes back from the far place it had for the large robot (ROBOTB).
function part.reset_camera_later(self, s)
    s:wait(60)
    game.reset_camera_offsets()
end

-- Leans into the turn while it flies at the player, up to an eighth of a turn (512), then straightens itself.
-- s[-1]: the direction one tick ago.
function part.bank_into_turn(self, s)
    s:reserve(1)
    self:stop_script("zrot")
    s:set_script_name("zrot")
    s[-1] = self.rot_y
    s:wait(1)
    while math.abs(self.rot_z) < 512 do
        if i32(self.rot_y - s[-1]) >= 0 then
            self.rot_z = self.rot_z + 32
            s:call(part.boost_left_jet)
        else
            self.rot_z = self.rot_z - 32
            s:call(part.boost_right_jet)
        end
        s[-1] = self.rot_y
        s:wait(1)
    end
    self:spawn_sibling(part.level_roll)
end

-- Turns by s[-2] per tick (above 0 is to the right) for s[-1] ticks, and leans the more the faster it flies.
function part.turn_away(self, s)
    local ticks_left
    s:reserve(2)
    self:pause_script("zrot")
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        if s[-2] <= 0 then
            s:call(part.boost_right_jet)
        else
            s:call(part.boost_left_jet)
        end
        self.rot_y = self.rot_y + s[-2]
        if math.abs(self.rot_z) < 512 then
            self.rot_z = self.rot_z + sar(i32(s[-2] * self.forward_speed), 8)
        end
        s:wait(1)
    end
    self:resume_script("zrot")
    self:spawn_sibling(part.level_roll)
end

-- Rolls back to level by 64 per tick.
function part.level_roll(self, s)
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

-- It ran into a wall: breaks off for 18 ticks to turn away. s[-1]: its senses, to be put back. No script here is called
-- "jetup".
function part.on_touched_wall(self, s)
    s:reserve(1)
    self:pause_script("main")
    self:stop_script("jetup")
    self:stop_script("shoot")
    self:stop_script("strafe")
    self.vel_y = 0
    self.local_vel_x = 0
    s[-1] = self.sense_flags
    self:clear_sense_flags(16)
    self:spawn(part.turn_away, self.script_int_c, 15)
    s:wait(18)
    self:resume_script("main")
    self.sense_flags = s[-1]
    self:on_event(part.on_touched_wall, event.touched_wall)
end

-- The jets get louder and higher.
function part.louder_jets(self, s)
    s:set_script_name("sound")
    while self.shot_code < 16 do
        self.shot_code = self.shot_code + 1
        self:set_loop_sound_volume(666, self.shot_code)
        self:set_loop_sound_pitch(666, sar(self.shot_code, 2))
        s:wait(1)
    end
end

-- And softer and lower again.
function part.softer_jets(self, s)
    s:set_script_name("sound")
    while self.shot_code > 1 do
        self.shot_code = self.shot_code - 1
        self:set_loop_sound_volume(666, self.shot_code)
        self:set_loop_sound_pitch(666, sar(self.shot_code, 2))
        s:wait(1)
    end
end

-- Gets faster. s[-2]: the speed to reach, s[-1]: how much faster per tick. Its nose comes back to level.
function part.speed_up(self, s)
    s:reserve(2)
    self:stop_script("throttl")
    self:stop_script("sound")
    s:set_script_name("throttl")
    self:spawn_sibling(part.louder_jets)
    self.script_int_d = 1
    while self.forward_speed < s[-2] do
        s:wait(1)
        self.forward_speed = self.forward_speed + s[-1]
        if self.rot_x < 0 then
            self.rot_x = self.rot_x + 64
        end
    end
    self.forward_speed = s[-2]
end

-- Brakes. s[-3]: the speed to reach (below 0: backwards), s[-2]: how much slower per tick, s[-1]: how much it tilts per
-- tick meanwhile, the more the harder it brakes, up to an eighth of a turn.
function part.slow_down(self, s)
    s:reserve(3)
    self:stop_script("throttl")
    self:stop_script("sound")
    s:set_script_name("throttl")
    self:spawn_sibling(part.softer_jets)
    self.script_int_d = 0
    s[-1] = idiv(i32(64 * s[-2]), 50)
    while self.forward_speed > s[-3] do
        s:wait(1)
        self.forward_speed = self.forward_speed - s[-2]
        if -512 < self.rot_x then
            self.rot_x = self.rot_x - s[-1]
        end
    end
    self.forward_speed = s[-3]
    self:spawn_sibling(part.level_pitch)
end

-- Tilts back to level by 32 per tick.
function part.level_pitch(self, s)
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

-- Keeps to the player's height for the whole fight, up to 256 higher while it speeds up and lower while it brakes.
-- s[-3]: the height above which it does not go, s[-2]: the height it wants, taken anew every 15 ticks, s[-1]: angle for
-- the sine as in sway_above_crash_site.
function part.follow_player_height(self, s)
    local ticks_left
    s:reserve(3)
    s[-1] = 1016
    while true do
        s[-2] = self.object_b.pos_y - 250
        -- y grows downwards: smaller is higher.
        if s[-2] < s[-3] then
            s[-2] = s[-3]
        end
        self.script_short_d = 15
        while true do
            ticks_left = self.script_short_d
            self.script_short_d = self.script_short_d - 1
            if ticks_left == 0 then
                break
            end
            if self.script_int_d ~= 1 then
                if s[-1] > 1016 then
                    s[-1] = s[-1] - 128
                end
            elseif s[-1] < 3072 then
                s[-1] = s[-1] + 128
            end
            local middle_y = s[-2]
            local wanted_y = i32(middle_y + sar(game.sine(s[-1]), 4))
            self.pos_y = game.approach(self.pos_y, wanted_y, 16)
            s:wait(1)
        end
    end
end

-- Fires once. s[-5]: 1 = lasers only, else by chance. s[-1]: what it is, 0 two dark red lasers (-1778384885 =
-- 0x9600000B), 1 an orange fireball (-1940914163 = 0x8C50000D). The sound is played here, the shots are mute.
function part.fire(self, s)
    s:reserve(5)
    if s[-5] ~= 1 then
        s[-1] = game.random(2)
    else
        s[-1] = 0
    end
    local weapon = s[-1]
    if weapon == 0 then
        game.set_shots_muted(1)
        self:play_sound("enrb", 0)
        self:fire_shot_from_bone_point(-1778384885, -150, -200, 100, 0)
        self:fire_shot_from_bone_point(-1778384885, 150, -200, 100, 0)
        game.set_shots_muted(0)
    elseif weapon == 1 then
        game.set_shots_muted(1)
        self:play_sound("enrb", 1)
        self:fire_shot_from_bone_offset(0, -1940914163, 0, -300, 400)
        game.set_shots_muted(0)
    end
end
