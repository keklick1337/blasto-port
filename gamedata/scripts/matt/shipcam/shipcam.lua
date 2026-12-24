-- Script ShipCam (OBJ) of the item ShipCam in MATT.
-- The camera of the first scene of the game (SPORT1), begun by theShip: it looks at the landing place while the rocket
-- comes down, then goes along with Blasto as he gets out, runs to the start of the level and says his first line.
-- The cross button skips it.
--   object_a      the actor the picture is seen from (script ObjCam): it takes over place and yaw of this one
--   object_b      the player
--   vector_c      where Blasto gets out, given by theShip
--   vector_b      how far beside this actor the camera is (0 here); rotate_offset turns it into vector_a for ObjCam
--   script_int_a  the draw distance before, not used again
script("ShipCam", "OBJ", function(self, s)
    self:replace_sense_flags(131072)
    self:on_event(part.on_ship_landed, event.deflected)
    self.script_int_a = game.draw_distance
    game.draw_distance = 12000
    game.controls_locked = 1
    -- The player waits unseen, without a shadow, at the place where he will get out.
    self.object_b = game.player
    self.object_b.hidden = 1
    self.object_b.forward_speed = 0
    self.object_b.move_speed = 0
    self.object_b.floor_found = 0
    self.object_b = game.player
    self.object_b.pos_x = self.vector_c_x
    self.object_b.pos_y = self.vector_c_y
    self.object_b.pos_z = self.vector_c_z
    self.object_a = self:spawn_actor("", "ObjCam")
    self.vector_b_x = 0
    self.vector_b_y = 0
    self.vector_b_z = 0
    self:spawn(part.bypass)
    self:spawn(part.update_offset)
    s:wait(1)
    -- The first place of the camera, with a view of the landing. Yaw 494 of 4096.
    self.pos_x = -31949
    self.pos_y = -1531
    self.pos_z = -18972
    self.rot_y = 494
    self.object_a.rot_x = 50
end)

-- Moves it along x. s[-3]: where to, s[-2]: in how many ticks, s[-1]: the step per tick. The parts ypos, zpos, yrot
-- and camxrot are the same for other numbers, and all of them may run at once.
function part.xpos(self, s)
    s:reserve(3)
    self:stop_script("xpos")
    s:set_script_name("xpos")
    s[-1] = s[-3] - self.pos_x
    s[-1] = idiv(s[-1], s[-2])
    if s[-1] > 0 then
        while self.pos_x < s[-3] do
            self.pos_x = self.pos_x + s[-1]
            s:wait(1)
        end
    end
    if s[-1] < 0 then
        while self.pos_x > s[-3] do
            self.pos_x = self.pos_x + s[-1]
            s:wait(1)
        end
    end
    self.pos_x = s[-3]
end

-- Moves it along y, as xpos.
function part.ypos(self, s)
    s:reserve(3)
    self:stop_script("ypos")
    s:set_script_name("ypos")
    s[-1] = s[-3] - self.pos_y
    s[-1] = idiv(s[-1], s[-2])
    if s[-1] > 0 then
        while self.pos_y < s[-3] do
            self.pos_y = self.pos_y + s[-1]
            s:wait(1)
        end
    end
    if s[-1] < 0 then
        while self.pos_y > s[-3] do
            self.pos_y = self.pos_y + s[-1]
            s:wait(1)
        end
    end
    self.pos_y = s[-3]
end

-- Moves it along z, as xpos.
function part.zpos(self, s)
    s:reserve(3)
    self:stop_script("zpos")
    s:set_script_name("zpos")
    s[-1] = s[-3] - self.pos_z
    s[-1] = idiv(s[-1], s[-2])
    if s[-1] > 0 then
        while self.pos_z < s[-3] do
            self.pos_z = self.pos_z + s[-1]
            s:wait(1)
        end
    end
    if s[-1] < 0 then
        while self.pos_z > s[-3] do
            self.pos_z = self.pos_z + s[-1]
            s:wait(1)
        end
    end
    self.pos_z = s[-3]
end

-- Turns it sideways, as xpos.
function part.yrot(self, s)
    s:reserve(3)
    self:stop_script("yrot")
    s:set_script_name("yrot")
    s[-1] = s[-3] - self.rot_y
    s[-1] = idiv(s[-1], s[-2])
    if s[-1] > 0 then
        while self.rot_y < s[-3] do
            self.rot_y = self.rot_y + s[-1]
            s:wait(1)
        end
    end
    if s[-1] < 0 then
        while self.rot_y > s[-3] do
            self.rot_y = self.rot_y + s[-1]
            s:wait(1)
        end
    end
    self.rot_y = s[-3]
end

-- Turns the picture up or down, as xpos. Runs on the actor in object_a, as ObjCam does not take over the pitch.
function part.camxrot(self, s)
    s:reserve(3)
    self:stop_script("camxrot")
    s:set_script_name("camxrot")
    s[-1] = s[-3] - self.rot_x
    s[-1] = idiv(s[-1], s[-2])
    if s[-1] > 0 then
        while self.rot_x < s[-3] do
            self.rot_x = self.rot_x + s[-1]
            s:wait(1)
        end
    end
    if s[-1] < 0 then
        while self.rot_x > s[-3] do
            self.rot_x = self.rot_x + s[-1]
            s:wait(1)
        end
    end
    self.rot_x = s[-3]
end

-- Event 30 from theShip: the rocket has landed. Blasto gets out, and the camera goes to its place behind the start in
-- two steps of 110 and 50 ticks.
function part.on_ship_landed(self, s)
    s:wait(10)
    self:spawn(part.get_out)
    self:spawn(part.xpos, -26695, 110)
    self:spawn(part.ypos, -907, 110)
    self:spawn(part.zpos, -5131, 110)
    self:spawn(part.yrot, 994, 60)
    s:wait(110)
    self:spawn(part.xpos, -22039, 50)
    self:spawn(part.zpos, -4837, 50)
    local view = s:with(self.object_a)
    view:spawn(part.camxrot, -100, 50)
    local _ = s:end_with()
end

-- Keeps the offset for ObjCam right while this actor turns.
function part.update_offset(self, s)
    s:set_script_name("csetup")
    while true do
        self:rotate_offset()
        s:wait(1)
    end
end

-- Blasto gets out: drops from the rocket, runs to the start of the level and turns into the direction of play.
-- s[-3]: -1 until his first line (50) could be said, s[-2]: how fast he runs, later the angle he turns per tick,
-- s[-1]: ticks left.
function part.get_out(self, s)
    local ticks_left, blasto, _
    s:reserve(3)
    game.set_player_yaw(30)
    self.object_b.pos_x = self.vector_c_x
    self.object_b.pos_y = self.vector_c_y
    self.object_b.pos_z = self.vector_c_z
    self.object_b.pos_y = self.object_b.pos_y - 500
    self.object_b.hidden = 0
    self.object_b.gravity = 12
    s:wait(40)
    s[-3] = -1
    s[-2] = 32
    -- Animation 11: runs. move_speed is the speed the animation is to have, forward_speed is added to it.
    blasto = s:with(self.object_b)
    blasto:set_anim(11)
    _ = s:end_with()
    while s[-2] < 128 do
        if s[-3] == -1 then
            s[-3] = game.play_event_line(50, game.get_player_yaw())
        end
        s[-2] = s[-2] + 32
        self.object_b.move_speed = s[-2] << 1
        self.object_b.forward_speed = sar(s[-2], 1)
        s:wait(1)
    end
    s[-1] = 106
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        self.object_b.move_speed = s[-2] << 1
        self.object_b.forward_speed = sar(s[-2], 1)
        s:wait(1)
    end
    while s[-2] > 32 do
        if s[-3] == -1 then
            s[-3] = game.play_event_line(50, game.get_player_yaw())
        end
        s[-2] = s[-2] - 32
        self.object_b.move_speed = s[-2] << 1
        self.object_b.forward_speed = sar(s[-2], 1)
        s:wait(1)
    end
    self.object_b.move_speed = 0
    self.object_b.forward_speed = 0
    -- Turns from 30 to 994 (difference 964) in 20 ticks.
    s[-1] = 20
    s[-2] = idiv(964, s[-1])
    -- Probably a mistake of the original: animation 24 and the speed are meant for Blasto (object_b), but they are
    -- given to the actor of the camera, which has no model.
    local view = s:with(self.object_a)
    view:set_anim(24)
    _ = s:end_with()
    self.object_a.move_speed = 256
    while true do
        ticks_left = s[-1]
        s[-1] = s[-1] - 1
        if ticks_left == 0 then
            break
        end
        game.set_player_yaw(994 - i32(s[-1] * s[-2]))
        s:wait(1)
    end
    blasto = s:with(self.object_b)
    blasto:set_anim(0)
    _ = s:end_with()
    self:stop_script("bypass")
    s:wait(1)
    game.controls_locked = 0
    return s:jump(part.end_scene)
end

-- The end of the scene, also when it was skipped: Blasto stands still, and both actors of the camera go.
function part.end_scene(self, s)
    local blasto = s:with(self.object_b)
    blasto:set_anim(0)
    local _ = s:end_with()
    self.object_b.move_speed = 0
    self.object_b.forward_speed = 0
    self:stop_script("csetup")
    -- Event 30: ObjCam stops and removes itself.
    local view = s:with(self.object_a)
    view:raise_event(30)
    _ = s:end_with()
    self:remove_self()
end

-- Skips the scene when cross (64) is pressed, from 20 ticks after its beginning on. If it was held before it has to be
-- let go first.
function part.bypass(self, s)
    local found, _
    s:reserve(1)
    s:set_script_name("bypass")
    s:wait(20)
    while game.get_buttons() & 64 ~= 0 do
        s:wait(1)
    end
    while game.get_buttons() & 64 == 0 do
        s:wait(1)
    end
    s:stop_other_scripts()
    -- The roar of the engine.
    game.stop_sound("bl01", 40)
    -- Event 30 puts the rocket down at its landing place (script SHIP).
    local rocket = game.find_actor_by_model("ROCKET1")
    self.object_b = rocket
    if rocket ~= 0 then
        local landing_rocket = s:with(self.object_b)
        landing_rocket:raise_event(30)
        _ = s:end_with()
    end
    self.object_b = game.player
    self.object_b.hidden = 0
    game.controls_locked = 0
    found, s[-1] = self:get_shared_value("BLASTO", 0)
    if found == 0 then
        self:create_shared_value("BLASTO", 0, 1)
    end
    -- Blasto stands at once where he would have run to.
    game.set_player_yaw(994)
    self.object_b.pos_x = -22039
    self.object_b.pos_y = -107
    self.object_b.pos_z = -4837
    game.play_event_line(50, game.get_player_yaw())
    return s:jump(part.end_scene)
end
