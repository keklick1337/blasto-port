-- Script BABANTM (OBJ) of the item BABANTM in PATHS.
-- Babe 16 of DESRTANT (model BABESPT), led by two ants to the ant wizard. While nobody disturbs them the ants are only
-- models that hang on her. When the player comes near or shoots, or when they arrive, two real ants take their place
-- and attack; on arrival the wizard also casts his spell on her ("ANTWIZM", "CHICKEM").
-- Shared value BABEANT: 0 = still on the way, then how many of the two real ants are left.
-- script_int_d and object_a: the first ant, shot_code and object_b: the second, script_int_b: 1 = she has arrived,
-- script_short_a: 2 = the ants are being set free, script_short_b: step of her way, counted by "DoIdle".
-- s[-1]: BABEANT.
script("BABANTM", "OBJ", function(self, s)
    local found
    s:reserve(1)
    self.hidden = 1
    found, s[-1] = self:get_shared_value("BABEANT", 0)
    if found == 0 then
        self:create_shared_value("BABEANT", 0, 0)
        s[-1] = 0
    end
    game.debug_print("babeanta res", s[-1])
    if s[-1] ~= 0 then
        -- The ants of an earlier visit are still there: try again in 3 seconds.
        self:remove_self_with_respawn(90)
        return
    end
    game.debug_print("babeantb res", s[-1])
    s:call(at("setupAI"))
    game.set_music_variable(7, 1) -- the music of a fight with a boss, first half
    self.flags = self.flags | 2 -- cannot be frozen or burnt to ashes
    self.script_int_b = 0
    self.script_int_d = 0
    self.shot_code = 0
    self.hidden = 1
    self:set_anim_now(11) -- walking
    self.collision_mask = 6 -- floors and actors
    self:set_sense_flags(458779) -- 0x7001B: sight, near, floor, turning, animation, stays, keeps to its ground
    self:turn_to_yaw(self.rot_y)
    self:on_event(part.attach_first_ant, event.model_loaded)
    self:request_model("BABANT1", 0)
    s:wait(1)
    self:stop_script("tportin") -- "setupAI" may have started it; she appears later together with the ants
end)

function part.attach_first_ant(self, s)
    local ant = self:spawn_attached_actor("BABANT1", "COPYCR", 97)
    self.script_int_d = ant
    self.object_a = ant
    self.object_a.hidden = 1
    self:on_event(part.attach_second_ant, event.model_loaded)
    self:request_model("BABANT2", 0)
end

-- Both ants are there: the three appear and start on their way.
function part.attach_second_ant(self, s)
    local _
    local ant = self:spawn_attached_actor("BABANT2", "COPYCR", 98)
    self.shot_code = ant
    self.object_b = ant
    self.object_b.hidden = 1
    self:on_event(part.on_too_far, event.too_far)
    s:wait(4)
    ant = s:with(self.object_a)
    ant:spawn("tportin")
    _ = s:end_with()
    ant = s:with(self.object_b)
    ant:spawn("tportin")
    _ = s:end_with()
    self:spawn("tportin")
    self:spawn_sibling(at("DoIdle"))
    self:on_event(part.on_player_near, event.player_near, 1)
    self:on_event(part.on_hit, event.hit, 1)
    -- An index from 8 on gives the action of a step: 17 marks the end of the way.
    while self:get_waypoint_id(self.script_short_b + 8) ~= 17 do
        s:wait(4)
    end
    self.script_int_b = 1
    s:call(part.on_hit)
end

-- The ants go with her, and the music goes back to normal.
function part.on_too_far(self, s)
    local _
    if self.script_int_d ~= 0 then
        self.object_a = self.script_int_d
        local ant = s:with(self.object_a)
        ant:remove_self()
        _ = s:end_with()
    end
    if self.shot_code ~= 0 then
        self.object_a = self.shot_code
        local ant = s:with(self.object_a)
        ant:remove_self()
        _ = s:end_with()
    end
    self.script_int_d = 0
    self.shot_code = 0
    game.set_music_variable(7, 0)
    self:remove_self()
end

function part.on_player_near(self, s)
    if game.invisible == 0 then
        s:call(part.on_hit)
    end
end

-- She was hit, the player came near, or she arrived: loads the real ants. Until they are there everybody stands still.
function part.on_hit(self, s)
    local already_done = b2i(self.script_short_a == 2)
    if already_done ~= 0 then
        return s:ret(already_done)
    end
    self.script_short_a = 2
    self:remove_trigger(event.player_near)
    self:remove_trigger(event.hit)
    s:wait(1)
    self:on_event(part.set_ants_free, event.model_loaded)
    self:request_model("ANT", 0)
    s:set_script_name("waitld")
    game.debug_print("wiz wait", self.script_int_a)
    while true do
        self.pos_x = self.prev_pos_x
        self.pos_y = self.prev_pos_y
        self.pos_z = self.prev_pos_z
        s:wait(1)
    end
end

-- Puts two real ants in the place of the models, then goes on as an ordinary babe.
function part.set_ants_free(self, s)
    local _
    game.debug_print("wiz a", self.script_int_a)
    self:stop_script("waitld")
    if self.script_int_d ~= 0 then
        self.object_a = self.script_int_d
        local ant_model = s:with(self.object_a)
        ant_model:remove_self()
        _ = s:end_with()
    end
    if self.shot_code ~= 0 then
        self.object_a = self.shot_code
        local ant_model = s:with(self.object_a)
        ant_model:remove_self()
        _ = s:end_with()
    end
    self.script_int_d = 0
    self.shot_code = 0
    self:set_shared_value("BABEANT", 0, 2)
    self.object_a = self:spawn_actor("ANT", "walker")
    self.object_b = self:spawn_actor("ANT", "walker")
    -- Each of them counts itself out when it is gone: 29 = event.too_far, 43 = event.removed.
    local ant = s:with(self.object_a)
    ant:on_event(part.count_ant_out, 29)
    _ = s:end_with()
    ant = s:with(self.object_a)
    ant:on_event(part.count_ant_out, 43)
    _ = s:end_with()
    ant = s:with(self.object_b)
    ant:on_event(part.count_ant_out, 29)
    _ = s:end_with()
    ant = s:with(self.object_b)
    ant:on_event(part.count_ant_out, 43)
    _ = s:end_with()
    -- One 700 units before her, one 700 behind her. With angles only the command turns work_vector itself.
    self.work_vector_z = -700
    self.work_vector_x = 0
    self.work_vector_y = 0
    self:rotate_vector(0, self.rot_y, 0)
    game.debug_print("wiz b", self.script_int_a)
    local ant_x = i32(self.object_a.pos_x + self.work_vector_x)
    self.object_a.pos_x = ant_x
    self.object_a.home_pos_x = ant_x
    local ant_z = i32(self.object_a.pos_z + self.work_vector_z)
    self.object_a.pos_z = ant_z
    self.object_a.home_pos_z = ant_z
    ant_x = i32(self.object_b.pos_x - self.work_vector_x)
    self.object_b.pos_x = ant_x
    self.object_b.home_pos_x = ant_x
    ant_z = i32(self.object_b.pos_z - self.work_vector_z)
    self.object_b.pos_z = ant_z
    self.object_b.home_pos_z = ant_z
    game.debug_print("wiz c", self.script_int_a)
    if self.script_int_b == 0 then
        -- She was saved from the walk in time: no spell, normal music.
        game.set_music_variable(7, 0)
    else
        game.debug_print("wiz1", self.script_int_a)
        game.set_music_variable(7, 2)
        local wizard = game.find_actor_by_model("ANTWIZ")
        self.object_c = wizard
        if wizard ~= 0 then
            local wizard_subject = s:with(self.object_c)
            wizard_subject:raise_event(30) -- event.deflected, here "cast the spell"
            _ = s:end_with()
        end
    end
    game.debug_print("wiz d", self.script_int_a)
    local babe_health = self.health
    ant = s:with(self.object_a)
    ant:spawn_sibling(part.start_ant_attack, babe_health)
    _ = s:end_with()
    babe_health = self.health
    ant = s:with(self.object_b)
    ant:spawn_sibling(part.start_ant_attack, babe_health)
    _ = s:end_with()
    self.home_pos_x = self.pos_x
    self.home_pos_z = self.pos_z
    self.param_b = 0
    self.script_int_b = 0
    self.width = 350
    s:call(at("BABE"))
end

-- Runs on each real ant: after half a second it behaves as if it had noticed the player. s[-1]: health of the babe,
-- not used.
function part.start_ant_attack(self, s)
    s:reserve(1)
    s:wait(15)
    game.debug_print("wiz0", self.script_int_a)
    game.debug_print("ants attack")
    self:raise_event(event.player_near)
end

-- Runs on a real ant that is killed or left behind: one less in BABEANT. The name "antBgo" and the removed triggers see
-- to it that it counts only once. s[-1]: BABEANT.
function part.count_ant_out(self, s)
    local _
    s:reserve(1)
    if self:signal_script("antBgo") ~= 0 then
        game.debug_print("antgo called", " twice", self:get_self())
        return
    end
    s:set_script_name("antBgo")
    self:remove_trigger(event.removed, part.count_ant_out)
    self:remove_trigger(event.too_far, part.count_ant_out)
    _, s[-1] = self:get_shared_value("BABEANT", 0)
    self:set_shared_value("BABEANT", 0, s[-1] - 1)
    s:wait(1)
end
