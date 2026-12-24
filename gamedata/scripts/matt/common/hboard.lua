-- Script HBOARD (OBJ) of the item COMMON in MATT.
-- An alien on a flying hover board. He circles about his post or flies from waypoint to waypoint, bobbing up and down;
-- when he notices the player he attacks: slides sideways, shoots from afar or swoops down on him. The saucers use
-- the parts for the movements too.
-- work_vector: the place he flies to, at first 700 above his start. script_short_d: the direction he looked in there.
-- script_int_a: number of the next waypoint. script_int_b: 1 = on the way to a waypoint. script_int_d: a counter.
-- script_short_b: 0 = rising, 1 = sinking (part hover). object_a: the player. object_c: the player while the height
-- follows him, else 0. shot_code: 1 or -1, changes with every turn; nothing here reads it.
script("HBOARD", "OBJ", function(self, s)
    self:spawn("setupAI")
    self:hold_texture("eyeboss")
    -- 528 = 0x210: Blasto speaks about hits (0x200), gone without a pause when he loses his head (0x10, BYEHEAD).
    self.flags = self.flags | 528
    s:wait(1)
    self.work_vector_x = self.pos_x
    self.work_vector_y = self.pos_y
    self.work_vector_z = self.pos_z
    self.work_vector_y = self.work_vector_y - 700
    self.script_short_d = self.rot_y
    self.script_int_b = 0
    self.script_int_a = 0
    self.shot_code = 1
    self.bottom_offset = sar(self.height, 1)
    -- Mask 135 = 0x87: walls, floors, actors, moving platforms and doors. Senses 65555 = 0x10013: sees the player,
    -- notices him near, turns to its target, runs the animation. Kind 2048: a target for shots.
    self.collision_mask = 135
    self:replace_sense_flags(65555)
    self.collision_kind = 2048
    -- The hum of the board; 666 is the number of the loop.
    self:spawn("SLINKO", game.get_enemy_sound_bank(), 26, 666)
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    self.forward_speed = 0
    -- Keeps nearly all of its speed (4096 = all).
    self.drag_x = 4080
    self.drag_z = 4080
    self:spawn(part.idle)
    self:on_event(part.on_killed, event.killed)
    if game.scripts_blocked ~= 0 then
        return
    end
    self:on_event(part.on_sees_player, event.sees_player)
    self:on_event(part.on_sees_player, event.player_near)
    self:on_event(part.on_sees_player, event.hit)
    self:on_event(part.on_touched_wall, event.touched_wall)
end)

-- Ran into a wall: everything else pauses while he turns by about a quarter in 10 frames.
-- s[-2]: the senses to restore, s[-1]: frames left.
function part.on_touched_wall(self, s)
    s:reserve(2)
    self:pause_script("attack")
    self:pause_script("idle")
    s[-2] = self.sense_flags
    self:clear_sense_flags(16)
    s[-1] = 10
    while true do
        local frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        self.rot_y = self.rot_y + 100
        s:wait(1)
    end
    s:wait(2)
    self.sense_flags = s[-2]
    self:resume_script("attack")
    self:resume_script("idle")
    s:wait(15)
    self:on_event(part.on_touched_wall, event.touched_wall)
end

-- Changes the speed forward step by step. s[-2]: the speed to reach, negative = backwards, s[-1]: change per frame.
-- A new one ends the one before; the same holds for bank, roll, pitch, xvel and zvel.
function part.throtl(self, s)
    s:reserve(2)
    self:stop_script("throtl")
    s:set_script_name("throtl")
    s[-1] = math.abs(s[-1])
    if self.local_vel_z <= s[-2] then
        while self.local_vel_z < s[-2] do
            self.local_vel_z = self.local_vel_z + s[-1]
            s:wait(1)
        end
    else
        while self.local_vel_z > s[-2] do
            self.local_vel_z = self.local_vel_z - s[-1]
            s:wait(1)
        end
    end
    self.local_vel_z = s[-2]
end

-- Ends "idle" by force when it has not ended by itself after 3 frames, and lets the attack begin.
function part.dieidle(self, s)
    s:set_script_name("dieIdle")
    s:wait(3)
    self:stop_script("idle")
    self:signal_script("attack")
end

-- He sees the player, notices him near or is hit: the attack, which goes on until he is dead.
-- s[-4] to s[-2]: a point beside an invisible player, s[-1]: a counter.
function part.on_sees_player(self, s)
    local _
    s:reserve(4)
    self:stop_script("attack")
    s:set_script_name("attack")
    s:wait(1)
    self:clear_sense_flags(3)
    self:remove_trigger(event.sees_player)
    self:remove_trigger(event.player_near)
    self:remove_trigger(event.hit)
    -- "idle" ends at a good moment and signals back; "dieIdle" sees to it that this does not take long.
    self:signal_script("idle")
    self:spawn(part.dieidle)
    while s:take_signal() == 0 do
        s:wait(5)
    end
    self:stop_script("dieIdle")
    self:stop_script("origY")
    -- Sense 16: turns to its target.
    self:set_sense_flags(16)
    self:turn_to_player()
    self:set_turn_divisor(8)
    self.object_a = game.player
    -- 1200 above the player, up and down by a quarter of the sine (1024).
    self:spawn(part.hover, 0, 1200, 2, 256, 128, 461328)
    while true do
        if game.invisible == 0 then
            self:turn_to_player()
        else
            -- He cannot see him: turns to a point 600 to 1199 to the left or right of the player.
            s[-4] = 600 + game.random(600)
            if game.game_time & 1 ~= 0 then
                s[-4] = s[-4] * -1
            end
            s[-3] = 0
            s[-2] = 0
            local offset_x = s[-4]
            local offset_y = s[-3]
            local offset_z = s[-2]
            local player = s:with(self.object_a)
            -- The command writes its result back into the three values; while they are pushed all others lie deeper.
            s:push_ref(-4, offset_x)
            s:push_ref(-4, offset_y)
            s:push_ref(-4, offset_z)
            s:push(1)
            s[-4], s[-3], s[-2] = player:local_to_world(s[-4], s[-3], s[-2], s[-1])
            s:pop(4)
            _ = s:end_with()
            self:turn_to_point(s[-4], s[-3], s[-2])
        end
        self.shot_code = self.shot_code * -1
        -- Each round begins with a slide to one side.
        if game.random(2) == 0 then
            self:spawn(part.bank, 1500, 1, 512, 64, 9, 100)
        else
            self:spawn(part.bank, -1500, 1, 512, 64, 8, 100)
        end
        s:wait(18)
        if 16000000 >= self.player_distance_squared then
            -- Nearer than 4000: backs away and shoots (animation 12).
            self:spawn(part.throtl, -70, 20)
            self:set_anim(12)
            self:wait_anim_finished()
            self:set_anim(0)
            self:spawn(part.throtl, 0, 40)
        elseif game.random(3) ~= 0 then
            -- Farther off, two times of three: comes nearer and shoots once.
            self:spawn(part.throtl, 100, 20)
            self:spawn(part.play_anim_once, 12)
            s:wait(8)
            self:spawn(part.throtl, 0, 40)
            s:wait(5)
        else
            -- One time of three he swoops: waits for the highest point, then flies at the player, shooting three times.
            s:push(2)
            s:call(part.wait_until_rising, 1)
            s:push(2)
            s:call(part.wait_until_sinking, 1)
            self:spawn(part.throtl, 140, 20)
            self:spawn(part.shoot_three_times)
            if game.invisible == 0 then
                -- Until he is nearer than 1700, three seconds at most.
                s[-1] = 30
                while true do
                    local time_left = b2i(s[-1] > 0)
                    s[-1] = s[-1] - 1
                    local still_far = 2890000
                        < self:distance_squared_to_point(self.object_a.pos_x, self.pos_y, self.object_a.pos_z)
                    if time_left == 0 or not still_far then
                        break
                    end
                    s:wait(3)
                end
            else
                s:wait(10)
            end
            -- Turns off to one side: slides, leans and turns by a quarter within 15 frames.
            self:clear_sense_flags(16)
            if game.random(2) == 0 then
                self:spawn(part.bank, 2000, 0, 1024, 64, 9, 100)
                self.script_int_d = 15
                while true do
                    local frames_left = self.script_int_d
                    self.script_int_d = self.script_int_d - 1
                    if frames_left == 0 then
                        break
                    end
                    self.rot_y = self.rot_y + 70
                    s:wait(1)
                end
            else
                self:spawn(part.bank, -2000, 0, 1024, 64, 8, 100)
                self.script_int_d = 15
                while true do
                    local frames_left = self.script_int_d
                    self.script_int_d = self.script_int_d - 1
                    if frames_left == 0 then
                        break
                    end
                    self.rot_y = self.rot_y - 70
                    s:wait(1)
                end
            end
            s:wait(8)
            -- Brakes with a tilt of the board and turns to the player again.
            self:spawn(part.pitch, 256, 64, 32)
            self:spawn(part.throtl, 0, 40)
            self:set_sense_flags(16)
            s:wait(10)
        end
    end
end

-- Beside the swoop: the animation of shooting three times, then the usual one.
function part.shoot_three_times(self, s)
    self:stop_script("hbAnim")
    s:set_script_name("hbAnim")
    self:restart_anim(12)
    self:wait_anim_finished()
    self:restart_anim(12)
    self:wait_anim_finished()
    self:restart_anim(12)
    self:wait_anim_finished()
    self:set_anim(0)
end

-- As long as he has not noticed the player: slides to and fro and flies from waypoint to waypoint, if he has any.
function part.idle(self, s)
    self:stop_script("idle")
    s:set_script_name("idle")
    -- 200 above his post, up and down by an eighth of the sine (512).
    self:spawn(part.hover, -200, 0, 3, 256, 128, 461328)
    self:set_anim(0)
    repeat
        self.shot_code = self.shot_code * -1
        local arrived = self.script_int_b == 0
        local waypoint = self:get_waypoint_id(self.script_int_a)
        if arrived and waypoint ~= 0 then
            self.work_vector_x = self:get_waypoint_x(self.script_int_a)
            self.work_vector_z = self:get_waypoint_z(self.script_int_a)
            self.script_int_a = self.script_int_a + 1
            self.script_int_b = 1
        elseif self.script_int_b == 0 then
            -- That was the last one: begins again with the first in the next round.
            self.script_int_a = 0
        end
        self:spawn(part.bank, -1000, 1, 512, 64, 8, 100)
        s:call(part.wait_and_return)
        -- A signal: the attack wants to begin. Tells it that nothing is in its way.
        if s:take_signal() ~= 0 then
            self:signal_script("attack")
            return
        end
        self:spawn(part.bank, 1000, 1, 512, 64, 9, 100)
        s:call(part.wait_and_return)
    until s:take_signal() ~= 0
    self:signal_script("attack")
end

-- Subroutine: lets the slide end, then flies to the wanted place if that is farther away than 1000.
function part.wait_and_return(self, s)
    s:wait(50)
    local result = b2i(1000000 < self:distance_squared_to_point(self.work_vector_x, self.pos_y, self.work_vector_z))
    if result ~= 0 then
        s:call(part.fly_to_post)
        result = s.result
    end
    return s:ret(result)
end

-- Subroutine: flies towards work_vector. To his post it is only a short push, to a waypoint he goes all the way.
function part.fly_to_post(self, s)
    -- Only the last number used, carried over the waits by s.result; nobody needs it.
    local result
    self:stop_script("origY")
    if self.script_int_b == 0 then
        self:set_sense_flags(16)
        self:turn_to_point(self.work_vector_x, self.work_vector_y, self.work_vector_z)
        self:set_turn_divisor(8)
        s:wait(5)
        self:clear_sense_flags(16)
        self:spawn(part.throtl, 50, 10)
        s:wait(5)
        self:spawn(part.throtl, 0, 20)
        result = 20
        s.result = result
        s:wait(2)
        result = s.result
    else
        self:set_sense_flags(16)
        self:turn_to_point(self.work_vector_x, self.work_vector_y, self.work_vector_z)
        self:set_turn_divisor(8)
        s:wait(5)
        self:spawn(part.throtl, 50, 10)
        s:wait(2)
        -- Until he is nearer than 500.
        while 250000 < self:distance_squared_to_point(self.work_vector_x, self.pos_y, self.work_vector_z) do
            s:wait(3)
        end
        self.script_int_b = 0
        self:clear_sense_flags(16)
        self:spawn(part.throtl, 0, 20)
        result = 20
        s.result = result
        s:wait(2)
        result = s.result
    end
    self:spawn(part.origy)
    return s:ret(result)
end

-- Turns back slowly to the direction he looked in at the start, 1/128 of the way per frame.
function part.origy(self, s)
    self:stop_script("origY")
    s:set_script_name("origY")
    while math.abs(self.rot_y - self.script_short_d) > 100 do
        self.rot_y = game.turn_angle_toward(self.rot_y, self.script_short_d, 32)
        s:wait(1)
    end
end

-- Leans to one side and comes back. s[-3]: the angle, s[-2]: how fast it goes there, s[-1]: how fast back.
function part.roll(self, s)
    s:reserve(3)
    self:stop_script("roll")
    s:set_script_name("roll")
    if self.rot_z >= s[-3] then
        while self.rot_z > s[-3] do
            self.rot_z = self.rot_z - s[-2]
            s:wait(1)
        end
        while self.rot_z < 0 do
            self.rot_z = self.rot_z + s[-1]
            s:wait(1)
        end
    else
        while self.rot_z < s[-3] do
            self.rot_z = self.rot_z + s[-2]
            s:wait(1)
        end
        while self.rot_z > 0 do
            self.rot_z = self.rot_z - s[-1]
            s:wait(1)
        end
    end
    self.rot_z = 0
end

-- Plays an animation from its beginning to its end, then the usual one. s[-1]: number of the animation.
function part.play_anim_once(self, s)
    s:reserve(1)
    self:stop_script("hbAnim")
    s:set_script_name("hbAnim")
    self:restart_anim(s[-1])
    self:wait_anim_finished()
    self:set_anim(0)
end

-- Changes the speed along x of the world step by step. s[-2]: the speed to reach, s[-1]: change per frame.
function part.xvel(self, s)
    s:reserve(2)
    self:stop_script("xvel")
    s:set_script_name("xvel")
    s[-1] = math.abs(s[-1])
    if self.vel_x >= s[-2] then
        while self.vel_x > s[-2] do
            self.vel_x = self.vel_x - s[-1]
            s:wait(1)
        end
    else
        while self.vel_x < s[-2] do
            self.vel_x = self.vel_x + s[-1]
            s:wait(1)
        end
    end
    self.vel_x = s[-2]
end

-- The same for z.
function part.zvel(self, s)
    s:reserve(2)
    self:stop_script("zvel")
    s:set_script_name("zvel")
    s[-1] = math.abs(s[-1])
    if self.vel_z >= s[-2] then
        while self.vel_z > s[-2] do
            self.vel_z = self.vel_z - s[-1]
            s:wait(1)
        end
    else
        while self.vel_z < s[-2] do
            self.vel_z = self.vel_z + s[-1]
            s:wait(1)
        end
    end
    self.vel_z = s[-2]
end

-- Subroutine: waits until the bobbing goes down. s[-1]: frames between two looks.
function part.wait_until_sinking(self, s)
    local still_rising
    s:reserve(1)
    while true do
        still_rising = b2i(self.script_short_b == 0)
        if still_rising == 0 then
            break
        end
        s:wait(s[-1])
    end
    return s:ret(still_rising)
end

-- Subroutine: waits until the bobbing goes up. s[-1]: frames between two looks.
function part.wait_until_rising(self, s)
    local still_sinking
    s:reserve(1)
    while true do
        still_sinking = self.script_short_b
        if still_sinking == 0 then
            break
        end
        s:wait(s[-1])
    end
    return s:ret(still_sinking)
end

-- Slides sideways and leans into it. s[-10]: how far, the sign is the side, s[-9]: 1 = waits until the bobbing goes
-- down, s[-8]: angle of the leaning (0 = none), s[-7]: how fast it leans, s[-6]: animation (8 and 9 lean the body,
-- 0 = none), s[-5]: speed.
function part.bank(self, s)
    s:reserve(10)
    self:stop_script("bank")
    s:set_script_name("bank")
    s[-8] = math.abs(s[-8])
    s[-5] = math.abs(s[-5])
    if s[-9] ~= 0 then
        s:push(3)
        s:call(part.wait_until_sinking, 1)
    end
    if s[-8] ~= 0 then
        if s[-10] >= 0 then
            self:spawn(part.roll, s[-8], s[-7], sar(s[-7], 1))
        else
            self:spawn(part.roll, -s[-8], s[-7], sar(s[-7], 1))
        end
    end
    if s[-6] ~= 0 then
        self:spawn(part.play_anim_once, s[-6])
    end
    -- s[-3] to s[-1]: the velocity, at first in his own axes, then turned the way he looks.
    if s[-10] >= 0 then
        s[-3] = s[-5]
    else
        s[-3] = -s[-5]
    end
    s[-2] = 0
    s[-1] = 0
    s[-3], s[-2], s[-1] = self:local_to_world(s[-3], s[-2], s[-1], 0)
    -- s[-4]: frames it takes.
    s[-4] = idiv(i32(math.abs(s[-10])), s[-5])
    self:spawn(part.xvel, s[-3], sar(s[-3], 3))
    self:spawn(part.zvel, s[-1], sar(s[-1], 3))
    while true do
        local frames_left = s[-4]
        s[-4] = s[-4] - 1
        if frames_left == 0 then
            break
        end
        s:wait(1)
    end
    -- Brakes: leans to the other side, half as far.
    if s[-10] >= 0 then
        self:spawn(part.roll, -sar(s[-8], 1), sar(s[-7], 1), sar(s[-7], 2))
    else
        self:spawn(part.roll, sar(s[-8], 1), sar(s[-7], 1), sar(s[-7], 2))
    end
    self:spawn(part.xvel, 0, sar(s[-5], 4))
    self:spawn(part.zvel, 0, sar(s[-5], 4))
end

-- Tilts forward or back and comes back. s[-3]: the angle, s[-2]: how fast it goes there, s[-1]: how fast back.
function part.pitch(self, s)
    s:reserve(3)
    self:stop_script("pitch")
    s:set_script_name("pitch")
    if self.rot_x >= s[-3] then
        while self.rot_x > s[-3] do
            self.rot_x = self.rot_x - s[-2]
            s:wait(1)
        end
        while self.rot_x < 0 do
            self.rot_x = self.rot_x + s[-1]
            s:wait(1)
        end
    else
        while self.rot_x < s[-3] do
            self.rot_x = self.rot_x + s[-2]
            s:wait(1)
        end
        while self.rot_x > 0 do
            self.rot_x = self.rot_x - s[-1]
            s:wait(1)
        end
    end
    self.rot_x = 0
end

-- Runs all the time: holds the height and bobs up and down on a sine.
-- s[-11]: height above or below his post (negative = above), 0 = the height follows the player instead, s[-10]: how far
-- above the player, s[-9]: the sine (4096) is shifted right by this, s[-8]: tilt of the board in each direction,
-- s[-7]: change of the angle per frame, s[-6]: the lowest byte (16) says by which part of the way he comes nearer in a
-- frame; 461328 is 0x070A10, what the 7 and the 10 were for is unknown.
-- s[-5]: the middle height at the post, s[-4]: the angle, s[-3]: that byte.
function part.hover(self, s)
    s:reserve(11)
    s[-3] = s[-6] & 255
    -- One runs already: takes over when that one is at its lowest point, so that the movement does not jump.
    if self:signal_script("alt") ~= 0 then
        self:stop_script("waitAlt")
        s:set_script_name("waitAlt")
        s:push(10)
        s:call(part.wait_until_sinking, 1)
        s:push(2)
        s:call(part.wait_until_rising, 1)
    end
    self:stop_script("alt")
    s:set_script_name("alt")
    -- The angle goes between 1016 and 3072 (4096 = full turn): the sine from 1 to -1, and y grows downwards.
    s[-4] = 1016
    s[-8] = math.abs(s[-8])
    s[-7] = math.abs(s[-7])
    if s[-11] == 0 then
        self.object_c = game.player
    else
        s[-5] = self.work_vector_y + s[-11]
        self.object_c = 0
    end
    while true do
        -- Rising.
        self.script_short_b = 0
        if s[-8] ~= 0 then
            self:spawn(part.pitch, s[-8], sar(s[-8], 3), sar(s[-8], 4))
        end
        while s[-4] < 3072 do
            s[-4] = s[-4] + s[-7]
            if self.object_c == 0 then
                local middle_y = s[-5]
                local wave = game.sine(s[-4])
                local next_y = game.approach(self.pos_y, middle_y + sar(wave, s[-9]), s[-3])
                self.vel_y = next_y - self.pos_y
            else
                local middle_y = i32(self.object_c.pos_y - s[-10])
                local wave = game.sine(s[-4])
                local next_y = game.approach(self.pos_y, middle_y + sar(wave, s[-9]), s[-3])
                self.vel_y = next_y - self.pos_y
            end
            s:wait(1)
        end
        -- Sinking.
        self.script_short_b = 1
        if s[-8] ~= 0 then
            self:spawn(part.pitch, -s[-8], sar(s[-8], 3), sar(s[-8], 4))
        end
        while s[-4] > 1016 do
            s[-4] = s[-4] - s[-7]
            if self.object_c == 0 then
                local middle_y = s[-5]
                local wave = game.sine(s[-4])
                local next_y = game.approach(self.pos_y, middle_y + sar(wave, s[-9]), s[-3])
                self.vel_y = next_y - self.pos_y
            else
                local middle_y = i32(self.object_c.pos_y - s[-10])
                local wave = game.sine(s[-4])
                local next_y = game.approach(self.pos_y, middle_y + sar(wave, s[-9]), s[-3])
                self.vel_y = next_y - self.pos_y
            end
            s:wait(1)
        end
    end
end

-- Out of control before he explodes: tilts, leans and turns by chance, without end. s[-1]: frames until the next tilt.
function part.tumble(self, s)
    s:reserve(1)
    while true do
        self:spawn(part.pitch, game.random(512) - 256, 32, 32)
        self:spawn(part.roll, game.random(1024) - 512, 64, 64)
        s[-1] = 10 + game.random(5)
        while true do
            local frames_left = s[-1]
            s[-1] = s[-1] - 1
            if frames_left == 0 then
                break
            end
            local turn = i32(game.random(200) - 100)
            self.rot_y = self.rot_y + turn
            s:wait(1)
        end
    end
end

-- His health is gone. One time of six he tumbles about for 25 frames with a trail of smoke, then he explodes.
-- s[-1]: frames left.
function part.on_killed(self, s)
    s:reserve(1)
    self:stop_script("die")
    s:set_script_name("die")
    self:stop_script("attack")
    self:stop_script("idle")
    self:remove_all_triggers()
    s:wait(1)
    if game.random(6) == 0 then
        self:clear_sense_flags(16)
        self:spawn(part.tumble)
        self:spawn(part.throtl, 200, 25)
        self:set_anim(0)
        s[-1] = 25
        while true do
            local frames_left = s[-1]
            s[-1] = s[-1] - 1
            if frames_left == 0 then
                break
            end
            game.create_emitter(10, self.pos_x, self.pos_y, self.pos_z, 2, 0)
            s:wait(1)
        end
    end
    -- 20: the death of the hover board.
    self:spawn(at("death"), 20)
end
