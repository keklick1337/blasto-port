-- Script BIGROCK (OBJ) of the item DESERT1 in MATT.
-- A boulder that rocks on its edge. When Blasto stands near and hits it, it falls down onto a see-saw (script SeSaRes)
-- in a little scene with its own camera, and the see-saw tips over.
-- The shared value SWITCH with the number of the model is 1 when it has fallen; the see-saw has the same number.
-- vector_b: the point beside the boulder where it has to be hit. vector_a: where it falls to (mark 1).
-- script_int_c: its height in the fall. script_short_b: speed of the fall. object_b: the camera of the scene.
script("BIGROCK", "OBJ", function(self, s)
    local found, _
    -- 600 to its side, as a point in the world.
    self.vector_b_x = -600
    self.vector_b_y = 0
    self.vector_b_z = 0
    self.vector_b_x, self.vector_b_y, self.vector_b_z = self:local_to_world(self.vector_b_x, self.vector_b_y, self.vector_b_z, 1)
    found, self.param_b = self:get_shared_value("SWITCH", self:get_model_number())
    if found ~= 0 then
        if self.param_b ~= 0 then
            -- It fell down on an earlier visit: lies there at once.
            _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(1)
            return
        end
    else
        self:create_shared_value("SWITCH", self:get_model_number(), 0)
    end
    self.collision_kind = 1024 -- 0x400: a solid thing
    self:on_event(part.on_hit, event.hit)
    s:set_script_name("rock")
    -- Rocks about both axes between -32 and 32 (3 degrees), 2 per tick.
    self.rot_x = -32
    self.rot_z = -32
    while true do
        if self.rot_x >= 32 then
            while -32 < self.rot_x do
                self.rot_z = self.rot_z - 2
                self.rot_x = self.rot_z
                s:wait(1)
            end
        else
            self.rot_z = self.rot_z + 2
            self.rot_x = self.rot_z
            s:wait(1)
        end
    end
end)

-- Hit by someone, s[-1]. If it was from the right place it falls: the player is locked and protected, the camera
-- watches from the side, and in the end the boulder lies at mark 1.
function part.on_hit(self, s)
    local _
    s:reserve(1)
    self.object_a = s[-1]
    self.object_b = game.player
    -- Not when the player is more than 3500 away, or 1500 above or below.
    if 12250000 < self.player_distance_squared or i32(math.abs(i32(self.object_b.pos_y - self.pos_y))) > 1500 then
        self:on_event(part.on_hit, event.hit)
        return
    end
    -- Was to let only the player (1), his shots (4) and the kind 0x1000 through. But & comes before |, here and on the
    -- disc, so this is never 0 and everybody passes.
    if self.object_a.collision_kind & 1 | 4100 == 0 then
        self:on_event(part.on_hit, event.hit)
        return
    end
    -- The player himself has to touch it about 1000 below its middle.
    if self.object_a == game.player and i32(math.abs(i32(self.object_a.pos_y - self.pos_y - 1000))) > 500 then
        self:on_event(part.on_hit, event.hit)
        return
    end
    local side_x = self.vector_b_x
    local hitter_y = self.object_a.pos_y
    local side_z = self.vector_b_z
    local hitter = s:with(self.object_a)
    local distance_squared = hitter:distance_squared_to_point(side_x, hitter_y, side_z)
    _ = s:end_with()
    -- What hit it has to be within 700 of the point at its side.
    if 490000 < distance_squared then
        self:on_event(part.on_hit, event.hit)
        return
    end
    -- The scene begins.
    game.controls_locked = 1
    self.object_a = game.player
    self.object_a.move_speed = 0
    local player = s:with(self.object_a)
    player:set_anim(0) -- he stands
    _ = s:end_with()
    if game.invulnerable == 0 then
        player = s:with(self.object_a)
        player:spawn("shield")
        _ = s:end_with()
    end
    self:stop_script("rock")
    self.script_short_b = -3
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_mark_of_model(1)
    self.script_int_c = self.pos_y
    self.object_c = game.player
    -- 0x8020: enemies' guns fail near him, and he counts as leaving.
    self.object_c.flags = self.object_c.flags | 32800
    local game_scripts = s:with(game)
    game_scripts:spawn("scrflsh", 5, 0, 0, 0, 0) -- covers the cut with 5 black pictures
    _ = s:end_with()
    -- The camera of the scene, half way between the boulder and where it will lie.
    self.object_b = self:spawn_actor("", "RockCam")
    self.object_b.pos_x = sar(i32(self.vector_a_x + self.pos_x), 1)
    self.object_b.pos_y = sar(i32(self.pos_y + self.vector_a_y), 1)
    self.object_b.pos_z = sar(i32(self.vector_a_z + self.pos_z), 1)
    self:play_sound("am03", 45)
    -- Rolls to mark 1 with 80 per tick; its height follows a curve until 20 ticks before the end.
    while self:move_to_mark_of_model(1, 80) > 20 do
        self.rot_x = self.rot_x + 10
        self.rot_z = self.rot_z + 40
        s:call(part.fall_faster)
        s:wait(1)
    end
    local ambient_bank = game.get_ambient_sound_bank()
    local rock_camera = s:with(self.object_b)
    rock_camera:play_sound(ambient_bank, 8)
    _ = s:end_with()
    -- The rest of the way in a straight line. script_int_d: at so many ticks before the end the see-saw is told; the
    -- loop begins below that, so it is at once.
    self.script_int_d = 22
    while true do
        local ticks_to_go = self:move_to_mark_of_model(1, 80)
        self.shot_code = ticks_to_go
        if ticks_to_go == 0 then
            break
        end
        self.rot_x = self.rot_x + 10
        self.rot_z = self.rot_z + 40
        if self.shot_code <= self.script_int_d then
            self.script_int_d = -10 -- only once
            self:set_shared_value("SWITCH", self:get_model_number(), 1)
            rock_camera = s:with(self.object_b)
            rock_camera:play_sound(2019978593, 45) -- bank "amfx" as a number
            _ = s:end_with()
        end
        s:wait(1)
    end
    self:set_shared_value("SWITCH", self:get_model_number(), 1)
    _, self.pos_x, self.pos_y, self.pos_z = self:get_mark_of_model(1)
    ambient_bank = game.get_ambient_sound_bank()
    rock_camera = s:with(self.object_b)
    rock_camera:play_sound(ambient_bank, 9)
    _ = s:end_with()
    s:wait(10)
    -- The scene ends: black again, the camera goes, the player is free.
    game_scripts = s:with(game)
    game_scripts:spawn("scrflsh", 5, 0, 0, 0, 0)
    _ = s:end_with()
    rock_camera = s:with(self.object_b)
    rock_camera:remove_self()
    _ = s:end_with()
    s:wait(1)
    self.object_c = game.player
    self.object_c.flags = self.object_c.flags & -32801 -- takes away 0x8020
    game.set_camera_speeds(4096, 4096, 4096, 4096) -- 4096 = the camera is behind the player at once
    game.controls_locked = 0
    s:wait(9)
    game.reset_camera_speeds()
end

-- One tick of the fall: first a little up, then down faster by 5 in every tick.
function part.fall_faster(self, s)
    self.script_short_b = self.script_short_b + 1
    self.pos_y = self.script_int_c + self.script_short_b * 5
    self.script_int_c = self.pos_y
    return s:ret(self.pos_y)
end
