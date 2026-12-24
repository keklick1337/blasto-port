-- Script S2BABE (OBJ) of the item SPORT in DYLAN.
-- The platform BABE10 of SPORT2 with babe 4 on it. It comes to the player when the switches 10 to 13 are pressed and
-- the robot policeman is dead; when she is saved it goes on and becomes an ordinary lift ("WPPLAT").
-- param_c: number of the babe, object_a: the babe, script_short_a: number of the first switch (that of the model),
-- script_short_b: the value read last.
script("S2BABE", "OBJ", function(self, s)
    if game.get_babe_saved(self.param_c) ~= 0 then
        return s:become("WPPLAT")
    end
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("BABE", 0)
    self.script_short_a = self:get_model_number()
    s:call(part.check_switches)
end)

-- Puts the babe on the platform.
function part.on_model_loaded(self, s)
    local _
    self.object_a = self:spawn_actor("BABE", "BABE")
    self.object_a.pos_x = self.pos_x
    self.object_a.pos_y = self.pos_y
    self.object_a.pos_z = self.pos_z
    self.object_a.param_c = self.param_c
    local babe = s:with(self.object_a)
    babe:set_sense_flags(131072) -- 0x20000: stays when the player is far away
    _ = s:end_with()
    babe = s:with(self.object_a)
    babe:on_event(part.tell_platform, 39) -- event.script_39: "BABE" raises it when she is saved
    _ = s:end_with()
    self:spawn_sibling(part.carry_babe)
    self:set_sense_flags(131072)
    self:on_event(part.on_too_far, event.too_far)
end

-- Keeps the babe at the height of the platform until she is gone.
function part.carry_babe(self, s)
    while self.object_a.being_removed == 0 do
        self.object_a.home_pos_y = self.pos_y
        self.object_a.pos_y = self.pos_y
        s:wait(1)
    end
    self.object_a = 0
end

-- The platform leaves the level and takes the babe with it.
function part.on_too_far(self, s)
    local _
    self:remove_self()
    if self.object_a ~= 0 then
        local babe = s:with(self.object_a)
        babe:remove_self()
        _ = s:end_with()
    end
end

-- Runs at the start and after each change of a shared value: are four switches in a row and COPDIE (set by the dying
-- policeman "COP") all there and not 0? Then the platform comes. The result is used by nobody.
function part.check_switches(self, s)
    local all_on, found, previous_value
    self:on_event(part.check_switches, event.shared_value_changed)
    all_on, self.script_short_b = self:get_shared_value("SWITCH", self.script_short_a)
    if all_on ~= 0 then
        previous_value = self.script_short_b
        found, self.script_short_b = self:get_shared_value("SWITCH", self.script_short_a + 1)
        all_on = b2i(previous_value ~= 0 and found ~= 0)
        if all_on ~= 0 then
            previous_value = self.script_short_b
            found, self.script_short_b = self:get_shared_value("SWITCH", self.script_short_a + 2)
            all_on = b2i(previous_value ~= 0 and found ~= 0)
            if all_on ~= 0 then
                previous_value = self.script_short_b
                found, self.script_short_b = self:get_shared_value("SWITCH", self.script_short_a + 3)
                all_on = b2i(previous_value ~= 0 and found ~= 0)
                if all_on ~= 0 then
                    previous_value = self.script_short_b
                    found, self.script_short_b = self:get_shared_value("COPDIE", 0)
                    all_on = b2i(previous_value ~= 0 and found ~= 0)
                    if all_on ~= 0 then
                        all_on = self.script_short_b
                        if all_on ~= 0 then
                            self:spawn(part.come_to_player)
                            self:remove_trigger(event.shared_value_changed)
                            return s:ret(all_on)
                        end
                    end
                end
            end
        end
    end
    return s:ret(all_on)
end

-- To mark 1 of the model, 50 units a frame.
function part.come_to_player(self, s)
    s:wait(self:move_to_mark_of_model(1, 50))
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
end

-- Runs on the babe when she is saved; her creator is the platform.
function part.tell_platform(self, s)
    local _
    local platform = s:with(self.creator)
    platform:spawn(part.go_on_as_lift)
    _ = s:end_with()
end

-- On the platform: to mark 2, then it goes between its marks for good.
function part.go_on_as_lift(self, s)
    s:wait(60)
    s:wait(self:move_to_mark_of_model(2, 50))
    self.vel_x = 0
    self.vel_y = 0
    self.vel_z = 0
    s:wait(100)
    self:spawn("WPPLAT")
end
