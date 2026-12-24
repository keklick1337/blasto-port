-- Script CRYMAIN (OBJ) of the item CRYMAIN in PATHS.
-- A pod that hatches enemies, one after the other: the next one comes when the last one is dead. The pods with eyebots
-- (EYE101 to EYE103 in SPORT3) can be shot; when all are gone their switch is complete. "CRYOPOD" starts this.
-- param_b: what it makes: 0 EYEBOT, 1 PEAR1, 2 PEAR2, 3 PEAR3, 4 ELITE; param_c: how many, 0 = without end.
-- The number of the model is group * 100 + number of the pod. Shared value CRYOPOD of the pod: 1 = its creature lives.
-- script_int_b: -1 = destroyed; script_int_c: step of the work, 2 wait, 3 model loaded, 4 and 5 creature made;
-- script_int_d: switch that counts destroyed pods; script_short_a: 1 = each round makes the next stronger kind;
-- script_short_b: kind now; script_short_c: how many are left, -1 = without end; script_short_d: last smoke of a hit;
-- object_a: the creature.
script("CRYMAIN", "OBJ", function(self, s)
    local found
    s:reserve(1)
    self.health = 2400
    self:set_gravity(0)
    self.script_int_b = 0
    self.script_int_c = 0
    self.script_short_a = 0
    self.script_short_b = self.param_b
    self.script_short_c = self.param_c
    self.script_short_d = game.frame - 5
    if self.script_short_c < 1 then
        self.script_short_c = -1
    end
    if self.script_short_b == 1 then
        self.script_short_a = 1
    end
    if self.script_short_b == 0 then
        self:on_event(part.on_hit, event.hit, 1)
        self:on_event(part.on_hit, event.killed, 1)
    end
    -- The number lies on top of the values meanwhile: what goes to s[-2] is s[-1] behind the pop.
    local pod_number = imod(self:get_model_number(), 100)
    s:push(pod_number)
    found, s[-2] = self:get_shared_value("CRYOPOD", s[-1])
    s:pop(1)
    if found == 0 then
        self:create_shared_value("CRYOPOD", imod(self:get_model_number(), 100), 0)
        s:wait(60)
    end
    s:call(part.make_next)
end)

-- The pod was hit. s[-2] and object_b: the shot, s[-1]: a shared value that is counted up.
function part.on_hit(self, s)
    local found
    s:reserve(2)
    self.object_b = s[-2]
    -- Only shots of the player count (4).
    if self.health <= 0 or self.object_b.collision_kind ~= 4 then
        return
    end
    self.health = self.health - self.object_b.damage
    -- Not in the middle of making a creature.
    while self.script_int_c == 4 do
        s:wait(4)
    end
    if self.health <= 0 then
        -- Explosion, splinters (emitter 8), and the counters.
        game.set_billboard_size(self:create_billboard(1, self.pos_x, self.pos_y, self.pos_z, 0), 100)
        game.create_emitter(8, self.pos_x, self.pos_y, self.pos_z, 12, 0)
        self:play_sound(game.get_main_sound_bank(), 3)
        if self.script_int_b ~= -1 then
            if idiv(self:get_model_number(), 100) ~= 0 then
                -- CRYODIE: destroyed pods of the group. A platform "CRPLAT" with the number of the group waits for it.
                local group_number = idiv(self:get_model_number(), 100)
                s:push(group_number)
                found, s[-2] = self:get_shared_value("CRYODIE", s[-1])
                s:pop(1)
                if found == 0 then
                    self:create_shared_value("CRYODIE", idiv(self:get_model_number(), 100), 1)
                else
                    group_number = idiv(self:get_model_number(), 100)
                    s[-1] = s[-1] + 1
                    self:set_shared_value("CRYODIE", group_number, s[-1])
                end
                found, s[-1] = self:get_shared_value("SWITCH", self.script_int_d)
                if found == 0 then
                    self:create_shared_value("SWITCH", self.script_int_d, 1)
                else
                    s[-1] = s[-1] + 1
                    self:set_shared_value("SWITCH", self.script_int_d, s[-1])
                end
            end
        end
        self.script_int_b = -1
        self:remove_self_with_respawn(-1)
    elseif self.script_short_d < i32(game.frame + 5) then
        -- Steam, splinters and smoke where it was hit. The condition is always true: "at most every 5 frames" was
        -- probably meant.
        self.script_short_d = game.frame
        game.create_emitter(5, self.object_b.pos_x, self.object_b.pos_y, self.object_b.pos_z, 12, 0)
        game.create_emitter(8, self.object_b.pos_x, self.object_b.pos_y, self.object_b.pos_z, 12, 0)
        game.create_emitter(9, self.object_b.pos_x, self.object_b.pos_y - 80, self.object_b.pos_z, 12, 0)
    end
end

-- Runs on the creature when it is killed; its script_int_c is the number of its pod. The pod makes the next one.
function part.free_pod(self, s)
    game.debug_print("genDie")
    self:set_shared_value("CRYOPOD", self.script_int_c, 0)
end

-- Runs on the creature when it would be taken out of the level: it goes only when the player is 10000 units away, and
-- counts as dead then.
function part.leave_when_far(self, s)
    if 100000000 < self.player_distance_squared then
        game.debug_print("genRem")
        self:set_shared_value("CRYOPOD", self.script_int_c, 0)
        self:remove_self()
    end
end

-- Runs at the start and after each change of a shared value: is there no creature, loads the model of the next one.
-- s[-1]: CRYOPOD.
function part.make_next(self, s)
    local _
    s:reserve(1)
    self.script_int_c = 2
    local pod_number = imod(self:get_model_number(), 100)
    s:push(pod_number)
    _, s[-2] = self:get_shared_value("CRYOPOD", s[-1])
    s:pop(1)
    if s[-1] ~= 0 then
        local model_number = self:get_model_number()
        game.debug_print("already created", model_number, s[-1])
        self:on_event(part.make_next, event.shared_value_changed)
        return s:ret(model_number)
    end
    game.debug_print("cryo", self:get_model_number())
    s:wait(30)
    self:on_event(part.on_model_loaded, event.model_loaded)
    local kind = self.script_short_b
    if kind ~= 0 then
        if kind ~= 1 then
            if kind ~= 2 then
                if kind ~= 3 then
                    if kind == 4 then
                        self:request_model("ELITE", 0)
                    end
                else
                    self:request_model("PEAR3", 0)
                end
            else
                self:request_model("PEAR2", 0)
            end
        else
            self:request_model("PEAR1", 0)
        end
    else
        self:request_model("EYEBOT", 0)
    end
    return s:ret(kind)
end

-- Makes the creature, still without a script of its own, and lets it appear with the effect of a teleport.
function part.on_model_loaded(self, s)
    local _
    game.debug_print("gen2", self:get_model_number())
    self.script_int_c = 3
    if self.health <= 0 then
        return
    end
    local kind = self.script_short_b
    if kind ~= 0 then
        if kind ~= 1 then
            if kind ~= 2 then
                if kind ~= 3 then
                    if kind == 4 then
                        self.object_a = self:spawn_actor("ELITE", "")
                    end
                else
                    self.object_a = self:spawn_actor("PEAR3", "")
                end
            else
                self.object_a = self:spawn_actor("PEAR2", "")
            end
        else
            self.object_a = self:spawn_actor("PEAR1", "")
        end
    else
        self.object_a = self:spawn_actor("EYEBOT", "")
    end
    game.debug_print("just created", self:get_model_number())
    self:set_shared_value("CRYOPOD", imod(self:get_model_number(), 100), 1)
    self:on_event(part.make_next, event.shared_value_changed)
    local creature = s:with(self.object_a)
    creature:spawn("tportin", 1)
    _ = s:end_with()
    s:call(part.set_creature_up)
end

-- Counts, gives the creature the way of the pod and puts it on its place. s[-1]: 1 = its death makes room for another,
-- not used; s[-6]: step of the way, s[-5]: the glow, s[-4], s[-3], s[-2]: the place it shall look at.
function part.set_creature_up(self, s)
    local creature, _
    s:reserve(6)
    s[-1] = 0
    game.debug_print("gen3", self:get_model_number())
    self.script_int_c = 4
    self.object_a.script_int_c = imod(self:get_model_number(), 100)
    if self.script_short_c > 0 then
        self.script_short_c = self.script_short_c - 1
    end
    -- 2 = event.killed, 29 = event.too_far, 131072 = 0x20000: stays when the player is far away.
    if self.script_short_c ~= 0 then
        creature = s:with(self.object_a)
        creature:set_sense_flags(131072)
        _ = s:end_with()
        s[-1] = 1
        game.debug_print("setrr")
        creature = s:with(self.object_a)
        creature:on_event(part.free_pod, 2)
        _ = s:end_with()
        creature = s:with(self.object_a)
        creature:on_event(part.leave_when_far, 29, 1)
        _ = s:end_with()
    elseif self.script_short_a ~= 0 then
        -- The round is over: the same number again of the next kind, up to 4.
        self.script_short_b = self.script_short_b + 1
        if self.script_short_b < 5 then
            creature = s:with(self.object_a)
            creature:set_sense_flags(131072)
            _ = s:end_with()
            s[-1] = 1
            creature = s:with(self.object_a)
            creature:on_event(part.free_pod, 2)
            _ = s:end_with()
            creature = s:with(self.object_a)
            creature:on_event(part.leave_when_far, 29, 1)
            _ = s:end_with()
            self.script_short_c = self.param_c
        end
    end
    -- 8 points of the way and, from 8 on, their 8 actions.
    s[-6] = 0
    while s[-6] < 16 do
        local way_index = s[-6]
        local way_value = self:get_waypoint_id_of(s[-6])
        creature = s:with(self.object_a)
        creature:set_waypoint_id(way_index, way_value)
        _ = s:end_with()
        s[-6] = s[-6] + 1
    end
    if self:get_mark_count_of_model() ~= 0 then
        -- It stands at mark 0 of the pod and looks at mark 1.
        _, self.object_a.pos_x, self.object_a.pos_y, self.object_a.pos_z = self:get_mark_of_model(0)
        local goal_x, goal_y, goal_z
        _, goal_x, goal_y, goal_z = self:get_mark_of_model(1)
        s[-4] = goal_x
        s[-3] = goal_y
        s[-2] = goal_z
        s[-5] = self:create_billboard(5, self.object_a.pos_x, self.object_a.pos_y - 200, self.object_a.pos_z, 0)
        game.set_billboard_color(s[-5], 0, 170, 170)
        game.set_billboard_size(s[-5], 100)
        self.object_a.rot_y = self:angle_to(self.object_a.pos_x - s[-4], self.object_a.pos_z - s[-2])
        local kind = self.script_short_b
        creature = s:with(self.object_a)
        creature:spawn(part.climb_out, kind)
        _ = s:end_with()
    end
    self.script_int_c = 5
    local model_number = self:get_model_number()
    game.debug_print("genfin", model_number)
    return s:ret(model_number)
end

-- Runs on the creature: comes out of the pod, then becomes an ordinary enemy. s[-1]: its kind; in the last round of a
-- kind already the next one.
function part.climb_out(self, s)
    s:reserve(1)
    self:apply_character_defaults()
    self.collision_mask = 130 -- floors and moving platforms
    self:set_sense_flags(65536) -- 0x10000: the game runs its animation
    self:restart_anim(11)
    self:wait_anim_finished()
    self:restart_anim(0)
    self.home_pos_x = self.pos_x
    self.home_pos_y = self.pos_y - 1200
    self.home_pos_z = self.pos_z
    self.pos_y = self.pos_y + 700
    self.param_b = 7000 -- for "EYEBOT": hovers at a tenth of this
    self.script_int_d = self.script_int_d | 1 -- for "walker" and "EYEBOT": belongs on a platform
    if s[-1] ~= 0 then
        self:spawn("walker")
    else
        self:spawn("EYEBOT")
    end
end
