-- Script BROBOT (OBJ) of the item FORT5 in MATT.
-- The platform (model BBOD) that lifts the large robot into the hall for the last fight. When the robot is destroyed it
-- also takes care of the change to the second hall, where the robot's head attacks.
--   object_a  the robot (ROBOTB), later its head (ROBOTH)
--   vector_a  point the platform rises to; later the point of the second hall
--   vector_b  the matching point of the first hall
--   vector_c, vector_d  where the player and the head are put in the second hall
script("BROBOT", "OBJ", function(self, s)
    self.hidden = 1
    self.draw_depth_offset = -150
    self:replace_sense_flags(131072)
    self:on_event(part.on_throne_gone, event.deflected)
end)

-- Event 30 from THRONE: Bosc and his throne have gone down, now it is the robot's turn.
function part.on_throne_gone(self, s)
    local _
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_mark_of_model(0)
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("ROBOTB", 0)
end

-- The robot is made and rises on the platform by 40 per tick.
function part.on_model_loaded(self, s)
    local _
    self.object_a = self:spawn_actor("ROBOTB", "ROBOTB")
    -- Place 4 of a cut scene is the robot.
    game.set_cutscene_actor(4, self.object_a)
    self.hidden = 0
    -- script_short_a: first counts the 16 waypoints, which are handed on to the robot, then the ticks.
    self.script_short_a = 0
    while self.script_short_a < 16 do
        local step = self.script_short_a
        local waypoint = self:get_waypoint_id_of(self.script_short_a)
        local robot = s:with(self.object_a)
        robot:set_waypoint_id(step, waypoint)
        _ = s:end_with()
        self.script_short_a = self.script_short_a + 1
    end
    self.script_short_a = 0
    game.start_music(0)
    self:start_loop_sound("enrb", 10, 2112)
    while i32(self.vector_a_y + 40) < self.pos_y do
        local time_for_camera = b2i(self.script_short_a == 15)
        self.script_short_a = self.script_short_a + 1
        if time_for_camera ~= 0 then
            -- After half a second the camera of the scene gets a cue (kind 5): 65 = action 1, look at the actor in
            -- place 2. The robot is in place 4, though.
            self:raise_event(event.cutscene_cue, 5, 65)
        end
        self.pos_y = self.pos_y - 40
        self.object_a.pos_y = self.object_a.pos_y - 40
        s:wait(1)
    end
    self.pos_y = self.vector_a_y
    self.object_a.pos_y = self.vector_a_y
    self:stop_loop_sound(2112)
    -- 65535 ends the scene for Blasto (kind 0) and for the camera (kind 5).
    self:raise_event(event.cutscene_cue, 0, 65535)
    self:raise_event(event.cutscene_cue, 5, 65535)
    -- ROBOTB does not wait for this event; it fights by itself after a while.
    local raised_robot = s:with(self.object_a)
    raised_robot:raise_event(30)
    _ = s:end_with()
    self:on_event(part.on_robot_destroyed, event.deflected)
end

-- Event 30 from the script death of the robot: moves the player and the robot's head to the second hall, behind a
-- flickering screen. Both keep their places relative to each other.
function part.on_robot_destroyed(self, s)
    local player, _
    s:reserve(2)
    _, self.vector_b_x, self.vector_b_y, self.vector_b_z = self:get_mark_of_model(0)
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_mark_of_model(1)
    while true do
        local head = game.find_actor_by_model("ROBOTH")
        self.object_a = head
        if head ~= 0 then
            break
        end
        s:wait(10)
    end
    self.object_b = game.player
    -- Nothing can hurt him for a while.
    player = s:with(self.object_b)
    player:spawn("lavaLiv")
    _ = s:end_with()
    player = s:with(self.object_b)
    player:spawn("fortExp")
    _ = s:end_with()
    -- From the first hall to the second is vector_a - vector_b. The player begins 350 higher and falls down.
    local player_x = i32(self.object_b.pos_x + (self.vector_a_x - self.vector_b_x))
    self.object_b.pos_x = player_x
    self.vector_c_x = player_x
    local player_y = i32(self.object_b.pos_y + (self.vector_a_y - self.vector_b_y))
    self.object_b.pos_y = player_y
    self.vector_c_y = player_y - 350
    local player_z = i32(self.object_b.pos_z + (self.vector_a_z - self.vector_b_z))
    self.object_b.pos_z = player_z
    self.vector_c_z = player_z
    local head_x = i32(self.object_a.pos_x + (self.vector_a_x - self.vector_b_x))
    self.object_a.pos_x = head_x
    self.vector_d_x = head_x
    local head_y = i32(self.object_a.pos_y + (self.vector_a_y - self.vector_b_y))
    self.object_a.pos_y = head_y
    self.vector_d_y = head_y
    local head_z = i32(self.object_a.pos_z + (self.vector_a_z - self.vector_b_z))
    self.object_a.pos_z = head_z
    self.vector_d_z = head_z
    -- For a moment he is above the middle of the second hall, so that a fall brings him back there and not to the
    -- first hall.
    self.object_b.pos_x = self.vector_a_x
    self.object_b.pos_y = self.vector_a_y - 1000
    self.object_b.pos_z = self.vector_a_z
    game.reset_safe_positions()
    self.object_c = self.object_b.jetpack
    if self.object_c ~= 0 then
        -- Event 34: he loses the jetpack.
        local jetpack = s:with(self.object_c)
        jetpack:raise_event(34)
        _ = s:end_with()
    end
    -- 4096: the camera is there at once.
    game.set_camera_speeds(4096, 4096, 4096, 4096)
    -- s[-2]: ticks it takes at least, s[-1]: the player's health, which is kept meanwhile. Both actors are held in
    -- their new places until the level is loaded there.
    s[-2] = 10
    s[-1] = self.object_b.health
    game.actors_ignore_push = 1
    while true do
        local ticks_left = s[-2]
        if ticks_left | game.is_disc_busy() == 0 then
            break
        end
        if s[-2] > 0 then
            s[-2] = s[-2] - 1
        end
        self.object_b.health = s[-1]
        -- A nearly white flash, a new one each tick.
        local flash_red = i32(230 + game.random(25))
        local flash_green = i32(230 + game.random(25))
        local flash_blue = i32(200 + game.random(55))
        local the_game = s:with(game)
        the_game:spawn(at("scrflsh"), 30, flash_red, flash_green, flash_blue, 1)
        _ = s:end_with()
        self.object_b.pos_x = self.vector_c_x
        self.object_b.pos_y = self.vector_c_y
        self.object_b.pos_z = self.vector_c_z
        player = s:with(self.object_b)
        player:set_anim(11)
        _ = s:end_with()
        self.object_a.pos_x = self.vector_d_x
        self.object_a.pos_y = self.vector_d_y
        self.object_a.pos_z = self.vector_d_z
        s:wait(1)
    end
    -- His six seconds begin anew, now that he can see something.
    player = s:with(self.object_b)
    player:stop_script("newborn")
    _ = s:end_with()
    player = s:with(self.object_b)
    player:spawn("lavaLiv")
    _ = s:end_with()
    game.actors_ignore_push = 0
    game.reset_camera_speeds()
    -- Tells the head the place where it will crash at the end (ROBOTH).
    _, self.object_a.work_vector_x, self.object_a.work_vector_y, self.object_a.work_vector_z = self:get_mark_of_model(2)
    self.hidden = 1
end
