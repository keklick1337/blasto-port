-- Script spat (OBJ) of the item COMMON in MATT.
-- A flying mine that was shot out of an opening (SPITTER) or a turret (TURRET). It chases the player for ten seconds,
-- then spins up, and blows itself up. The placed mines (DEFMINE) use the parts below too.
-- object_a: the player. script_int_a: 1 or -1, to which side it turns at a wall. script_int_c: grade of the mine, 0 to
-- 2. script_short_a: angle of the bobbing. script_short_b: frames left. script_short_c: number of the mine in its row.
-- script_short_d: height of the bobbing in this frame.
script("spat", "OBJ", function(self, s)
    self:spawn(part.fly_out)
    -- 2: is not frozen or burnt, it dies by its own script.
    self.flags = self.flags | 2
    self.width = 400
    self.height = 200
    self.depth = 400
    self.bottom_offset = sar(self.height, 1)
    self:enable_sense_update()
    -- Walls and actors, but switched off again at once: collide_after_launch does it later, clear of the opening.
    self.collision_mask = 5
    self.no_object_collision = 1
    self.collision_mask = 0
    self:spawn_sibling(part.collide_after_launch)
    -- 16384: a mine. The player can shoot at it.
    self.collision_kind = 16384
    -- Next to no speed is kept from frame to frame: it flies where it looks.
    self.drag_x = 1
    self.drag_y = 1
    self.drag_z = 1
    self.gravity = 0
    self.health = 6660
    self:set_sense_flags(16)
    -- Each mine of a row bobs at another time.
    self.script_short_a = 256 * (game.game_time + self.script_short_c * 2 & 15)
    self.object_a = game.player
    self:on_event(part.on_hit, event.hit, 1)
    self:on_event(part.on_touched_wall, event.touched_wall)
    self:on_event(part.on_killed, event.killed)
    s:set_script_name("main")
    self.script_int_c = 0
    return s:jump(part.chase_player)
end)

-- The chase, 300 frames, then 20 frames of spinning up and the explosion. DEFMINE goes on here too.
function part.chase_player(self, s)
    self.script_int_a = 1
    self.script_short_b = 300
    -- The higher the grade, the sharper it turns.
    self:set_turn_divisor(32 - 8 * self.script_int_c)
    self:turn_to_player()
    self:spawn(part.accel)
    self:spawn(part.rotz, 0, 230)
    while true do
        local frames_left = self.script_short_b
        self.script_short_b = self.script_short_b - 1
        if frames_left == 0 then
            break
        end
        -- Up and down by 128, one wave in 16 frames, and it nods with it. Every frame it comes 1/16 of the way nearer
        -- to 400 above the player's position.
        self.script_short_d = sar(game.sine(self.script_short_a), 5)
        self.rot_x = sar(260 * self.script_short_d, 7)
        self.pos_y = game.approach(self.pos_y, self.object_a.pos_y - 400 + self.script_short_d, 16)
        self.script_short_a = self.script_short_a + 256
        s:wait(1)
    end
    -- The end: spins quicker, levels out, turns sharply.
    self:set_turn_divisor(4)
    self.script_short_b = 20
    self:spawn(part.rotz, 230, 350)
    while true do
        local frames_left = self.script_short_b
        self.script_short_b = self.script_short_b - 1
        if frames_left == 0 then
            break
        end
        self.rot_x = game.approach(self.rot_x, 0, 8)
        self.pos_y = game.approach(self.pos_y, self.object_a.pos_y - 400, 8)
        s:wait(1)
    end
    self:clear_sense_flags(16)
    -- The box becomes the blast.
    self.width = 1500
    self.height = 1500
    self.depth = 1500
    self.bottom_offset = sar(self.height, 1)
    return s:jump(part.on_killed)
end

-- The explosion: of itself, by a hit, or by a nuke.
function part.on_killed(self, s)
    self.health = 0
    self.billboards = self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0)
    game.set_billboard_size(self.billboards, 50)
    -- Not kept, or the picture would go away with the mine.
    self.billboards = 0
    self:remove_trigger(event.hit)
    self:remove_trigger(event.touched_wall)
    self:play_sound(game.get_main_sound_bank(), 3)
    self:remove_self_with_respawn(-1)
end

-- Beside the start: comes out quickly and gets slower within 9 frames.
function part.fly_out(self, s)
    self.local_vel_z = 400
    while self.local_vel_z > 50 do
        self.local_vel_z = self.local_vel_z - 40
        s:wait(1)
    end
    self.local_vel_z = 0
end

-- Beside the flight: turns around its length. s[-2]: speed at the start, 25 more in each frame. s[-1]: speed at the
-- end.
function part.rotz(self, s)
    s:reserve(2)
    self:stop_script("rotz")
    s:set_script_name("rotz")
    while s[-2] < s[-1] do
        s[-2] = s[-2] + 25
        self.rot_z = self.rot_z + s[-2]
        s:wait(1)
    end
    while true do
        self.rot_z = self.rot_z + s[-1]
        s:wait(1)
    end
end

-- Beside the flight: gets up speed. With grade 0 it has 120 at once; with grade 2 it gets to 240 and then falls back to
-- 120.
function part.accel(self, s)
    self:stop_script("accel")
    s:set_script_name("accel")
    while self.forward_speed < i32(120 * self.script_int_c) do
        self.forward_speed = self.forward_speed + 10 * self.script_int_c
        s:wait(1)
    end
    self.forward_speed = 120
end

-- It ran into a wall: turns by half a circle within 10 frames, the next time to the other side. s[-1]: frames left.
function part.on_touched_wall(self, s)
    local frames_left
    s:reserve(1)
    self:stop_script("hitwall")
    s:set_script_name("hitwall")
    self:clear_sense_flags(16)
    s[-1] = 10
    while true do
        frames_left = s[-1]
        s[-1] = s[-1] - 1
        if frames_left == 0 then
            break
        end
        self.rot_y = self.rot_y + 200 * self.script_int_a
        s:wait(1)
    end
    -- Turns to the player again.
    self:set_sense_flags(16)
    self:on_event(part.on_touched_wall, event.touched_wall)
    s:wait(5)
    self.script_int_a = self.script_int_a * -1
end

-- Beside the start: from the third frame on walls and actors count.
function part.collide_after_launch(self, s)
    s:wait(3)
    self.collision_mask = 5
end

-- Something hit it. s[-1]: who. Enemies (2), targets (2048) and other mines (16384) do it no harm, all else blows it
-- up.
function part.on_hit(self, s)
    s:reserve(1)
    self.object_b = s[-1]
    if s[-1] ~= 0 then
        if self.object_b.collision_kind & 18434 ~= 0 then
            return
        end
    end
    self:remove_trigger(event.hit)
    return s:jump(part.on_killed)
end
