-- Script EPodCam (OBJ) of the item EpodCam in MATT.
-- The scene at the beginning of the desert: the escape capsule lies smoking in the sand, something knocks inside, the
-- hatch (model MATRULE) flies off, and Blasto climbs out and jumps to the ground. Cross skips it.
-- The object itself is not seen. It is the point the camera hangs on: it moves and turns, and the actor with ObjCam
-- follows it at the distance vector_a.
-- Marks of its model: 0 = Blasto in the capsule, 1 = the edge he climbs onto, 2 and 3 = way of the camera, 4 = the
-- smoke, 5 = where he lands.
-- object_a: the camera. object_b: the player, for a moment the hatch. vector_b: place of the camera as seen from here,
-- before it is turned (x, y, z). vector_c: the edge. vector_d: the smoke, later the landing point.
script("EPodCam", "OBJ", function(self, s)
    local _
    -- s[-1]: not used.
    s:reserve(1)
    self.hidden = 1
    self.object_b = game.player
    self:set_sense_flags(131072) -- 0x20000: stays when the player is far away
    -- During the flight the desert is there but not shown.
    while game.set_level_visible("DESERT1") ~= 1 do
        s:wait(1)
    end
    self.object_b = game.player
    _, self.object_b.pos_x, self.object_b.pos_y, self.object_b.pos_z = self:get_mark_of_model(0)
    self.rot_y = 3700
    -- The picture comes out of the haze: one sees farther by 60 in every tick.
    game.draw_distance = 0
    game.draw_distance_step = 60
    self:spawn(part.bypass)
    s:set_script_name("scene")
    game.set_player_yaw(1550)
    self.object_b.floor_found = 0
    game.controls_locked = 1
    self.object_b = game.player
    self.object_b.forward_speed = 0
    self.object_b.move_speed = 0
    self:spawn(part.smoke)
    _, self.object_b.pos_x, self.object_b.pos_y, self.object_b.pos_z = self:get_mark_of_model(0)
    _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(2)
    self.object_a = self:spawn_actor("", "ObjCam")
    -- First movement of the camera, along the capsule. Each part gets a value to reach and a step per tick.
    self.vector_b_x = -4000
    self.vector_b_y = 1500
    self.vector_b_z = -4000
    self:spawn(part.roty, 2900, 4)
    self:spawn(part.camy, 500, 13)
    self:spawn(part.camx, -600, 35)
    self:spawn(part.camz, -1000, 25)
    local camera = s:with(self.object_a)
    camera:spawn(at("adjXRot"), 0, 25) -- its pitch to 0
    _ = s:end_with()
    self:spawn(part.turn_camera_offset)
    self:spawn(part.knock_from_inside)
    while self:move_to_mark_of_model(3, 30) ~= 0 do
        self.object_b = game.player
        self.object_b.hidden = 1
        s:wait(1)
    end
    -- The hatch flies off, to a point 300 above the landing point (script EDoorSw).
    local hatch = game.find_actor_by_model("MATRULE")
    self.object_b = hatch
    if hatch ~= 0 then
        _, self.object_b.vector_a_x, self.object_b.vector_a_y, self.object_b.vector_a_z = self:get_mark_of_model(5)
        self.object_b.vector_a_y = self.object_b.vector_a_y - 300
        hatch = s:with(self.object_b)
        hatch:raise_event(30)
        _ = s:end_with()
    end
    s:wait(10)
    -- Second movement of the camera, to look at the opening.
    self:spawn(part.roty, 3100, 10)
    self:spawn(part.camz, -1965, 35)
    self:spawn(part.camx, 50, 25)
    self:spawn(part.camy, 900, 13)
    s:wait(15)
    -- Blasto appears and walks (animation 11) out to the edge.
    self.object_b = game.player
    self.object_b.hidden = 0
    self.object_b.draw_depth_offset = 512
    local player = s:with(self.object_b)
    player:set_anim(11)
    _ = s:end_with()
    _, self.vector_c_x, self.vector_c_y, self.vector_c_z = self:get_mark_of_model(1)
    self.vector_c_y = self.vector_c_y + 300
    self:spawn(part.play_step, 10)
    while true do
        local edge_x = self.vector_c_x
        local edge_y = i32(self.vector_c_y - 200)
        local edge_z = self.vector_c_z
        player = s:with(self.object_b)
        local ticks_to_go = player:move_to_position(edge_x, edge_y, edge_z, 40)
        _ = s:end_with()
        if ticks_to_go <= 10 then
            break
        end
        -- The camera shakes meanwhile.
        local shake = i32(game.random(60) - 30)
        self.pos_y = self.pos_y + shake
        s:wait(1)
    end
    self:spawn(part.play_step, 4)
    self.object_b.vel_x = 0
    self.object_b.vel_y = 0
    self.object_b.vel_z = 0
    player = s:with(self.object_b)
    player:set_anim(17) -- a jump from a run
    _ = s:end_with()
    -- The jump, 22 ticks: a 32nd of the way to mark 5 in each. script_int_c: speed up or down, from -80 (up) to 130.
    -- script_int_d and shot_code: speed along z and x.
    _, self.vector_d_x, self.vector_d_y, self.vector_d_z = self:get_mark_of_model(5)
    self.script_int_d = sar(i32(self.vector_d_z - self.object_b.pos_z), 5)
    self.shot_code = sar(i32(self.vector_d_x - self.object_b.pos_x), 5)
    self.script_int_c = -80
    while self.script_int_c < 140 do
        self.object_b.pos_y = self.object_b.pos_y + self.script_int_c
        self.object_b.pos_z = self.object_b.pos_z + self.script_int_d
        self.object_b.pos_x = self.object_b.pos_x + self.shot_code
        self.script_int_c = self.script_int_c + 10
        s:wait(1)
    end
    self:play_sound(game.get_main_sound_bank(), 14) -- he lands
    self:stop_script("bypass")
    s:wait(1)
    game.controls_locked = 0
    s[-1] = -1
    -- The camera stays until the player touches a button or a stick.
    while true do
        local buttons = game.get_buttons()
        if buttons | game.right_stick_x | game.right_stick_y | game.left_stick_x | game.left_stick_y ~= 0 then
            break
        end
        s:wait(1)
    end
    return s:jump(part.end_scene)
end)

-- Ends the scene, also a skipped one: event 30 removes the camera of the scene, and this object goes too.
function part.end_scene(self, s)
    local _
    self.object_b.draw_depth_offset = 0
    game.draw_distance_step = 10 -- the usual value
    local camera = s:with(self.object_a)
    camera:raise_event(30)
    _ = s:end_with()
    self:remove_self()
end

-- Runs beside the scene and waits until cross (0x40) is pressed. Then it puts everything where it would be at the end:
-- the hatch on the ground (event 31), the capsule open, Blasto at the landing point.
function part.bypass(self, s)
    local found, _
    -- s[-1]: the old shared value.
    s:reserve(1)
    s:set_script_name("bypass")
    s:wait(20)
    -- A button that is still held from before does not count.
    while game.get_buttons() & 64 ~= 0 do
        s:wait(1)
    end
    while game.get_buttons() & 64 == 0 do
        s:wait(1)
    end
    s:stop_other_scripts()
    local hatch = game.find_actor_by_model("MATRULE")
    self.object_b = hatch
    if hatch ~= 0 then
        _, self.object_b.vector_a_x, self.object_b.vector_a_y, self.object_b.vector_a_z = self:get_mark_of_model(5)
        hatch = s:with(self.object_b)
        hatch:raise_event(31)
        _ = s:end_with()
    end
    found, s[-1] = self:get_shared_value("EDOORSW", 0)
    if found ~= 0 then
        self:set_shared_value("EDOORSW", 0, 1)
    else
        self:create_shared_value("EDOORSW", 0, 1)
    end
    game.controls_locked = 0
    self.object_b = game.player
    _, self.object_b.pos_x, self.object_b.pos_y, self.object_b.pos_z = self:get_mark_of_model(5)
    self.object_b.hidden = 0
    return s:jump(part.end_scene)
end

-- Turns the view to a yaw, the shorter way round. s[-2]: the yaw, s[-1]: step per tick.
function part.roty(self, s)
    s:reserve(2)
    self:stop_script("rotY")
    s:set_script_name("rotY")
    while s[-2] < 0 do
        s[-2] = s[-2] + 4095
    end
    s[-1] = math.abs(s[-1])
    -- The step gets the sign of the direction.
    if s[-2] >= self.rot_y then
        if i32(self.rot_y + 4095 - s[-2]) < i32(s[-2] - self.rot_y) then
            s[-1] = s[-1] * -1
        end
    else
        s[-1] = s[-1] * -1
    end
    while i32(math.abs(s[-1])) < i32(math.abs(i32(self.rot_y - s[-2]))) do
        self.rot_y = self.rot_y + s[-1]
        self.rot_y = self.rot_y & 4095
        s:wait(1)
    end
end

-- Moves the camera up or down. s[-2]: value for vector_b_y, s[-1]: step per tick.
function part.camy(self, s)
    s:reserve(2)
    self:stop_script("camY")
    s:set_script_name("camY")
    s[-1] = math.abs(s[-1])
    while i32(math.abs(i32(self.vector_b_y - s[-2]))) > s[-1] do
        if s[-2] >= self.vector_b_y then
            self.vector_b_y = self.vector_b_y + s[-1]
        else
            self.vector_b_y = self.vector_b_y - s[-1]
        end
        s:wait(1)
    end
    self.vector_b_y = s[-2]
end

-- Moves the camera to the side. s[-2]: value for vector_b_x, s[-1]: step per tick.
function part.camx(self, s)
    s:reserve(2)
    self:stop_script("camX")
    s:set_script_name("camX")
    s[-1] = math.abs(s[-1])
    while i32(math.abs(i32(self.vector_b_x - s[-2]))) > s[-1] do
        if s[-2] >= self.vector_b_x then
            self.vector_b_x = self.vector_b_x + s[-1]
        else
            self.vector_b_x = self.vector_b_x - s[-1]
        end
        s:wait(1)
    end
    self.vector_b_x = s[-2]
end

-- Moves the camera nearer or farther. s[-2]: value for vector_b_z (negative = behind), s[-1]: step per tick.
function part.camz(self, s)
    s:reserve(2)
    self:stop_script("camZ")
    s:set_script_name("camZ")
    s[-1] = math.abs(s[-1])
    while i32(math.abs(i32(self.vector_b_z - s[-2]))) > s[-1] do
        if s[-2] >= self.vector_b_z then
            self.vector_b_z = self.vector_b_z + s[-1]
        else
            self.vector_b_z = self.vector_b_z - s[-1]
        end
        s:wait(1)
    end
    self.vector_b_z = s[-2]
end

-- Plays sound 16 after s[-1] ticks: once as he walks to the edge, once as he jumps.
function part.play_step(self, s)
    s:reserve(1)
    s:wait(s[-1])
    self:play_sound(game.get_main_sound_bank(), 16)
end

-- One knock against the hatch from inside: it jumps up by 60 and falls back by 45, with a bang.
function part.knock(self, s)
    local hatch = game.find_actor_by_model("MATRULE")
    self.object_b = hatch
    if hatch ~= 0 then
        self.object_b.pos_y = self.object_b.pos_y - 60
        s:wait(1)
        self.object_b.pos_y = self.object_b.pos_y + 45
    end
    s:wait(1)
    game.play_sound_with_volume(game.get_main_sound_bank(), 18, 127)
end

-- The sounds from the capsule before it opens: one after two seconds, then two knocks against the hatch.
function part.knock_from_inside(self, s)
    s:wait(57)
    game.play_sound_with_volume(game.get_main_sound_bank(), 15, 90)
    s:wait(28)
    self:spawn(part.knock)
    s:wait(19)
    self:spawn(part.knock)
end

-- Keeps vector_a, the distance ObjCam uses, up to date: vector_b turned the way this object looks.
function part.turn_camera_offset(self, s)
    while true do
        self:rotate_offset()
        s:wait(1)
    end
end

-- Smoke (27) from the capsule at mark 4, every 3 ticks, up to 30 beside it.
function part.smoke(self, s)
    local _
    s:wait(50)
    while true do
        _, self.vector_d_x, self.vector_d_y, self.vector_d_z = self:get_mark_of_model(4)
        local left_x = i32(self.vector_d_x - 30)
        local smoke_x = i32(left_x + game.random(60))
        local near_z = i32(self.vector_d_z - 30)
        local smoke_z = i32(near_z + game.random(60))
        game.create_emitter(27, smoke_x, self.vector_d_y, smoke_z, 16, 150)
        s:wait(3)
    end
end
