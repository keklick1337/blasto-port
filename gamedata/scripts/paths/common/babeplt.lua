-- Script BABEPLT (OBJ) of the item COMMON in PATHS.
-- A platform that a switch moves (see SCRTPLT) with a babe who sinks towards it: when she comes down on it she can
-- wait there, else she is lost. No level of the game has one.
script("BABEPLT", "OBJ", function(self, s)
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("BABE", 0)
end)

-- The model is there: makes the babe (object_a) and lets her sink from mark 3 of the platform down to 100 below
-- mark 2. There she vanishes in a red flare.
-- s[-4], s[-3]: y and z of mark 2, z not used. s[-2]: the flare.
function part.on_model_loaded(self, s)
    local new_y, babe, _
    s:reserve(4)
    s:set_script_name("control")
    self:on_event(part.on_babe_landed, event.deflected, 1)
    self.object_a = self:spawn_actor("BABE", "BABE")
    self.object_a.param_b = 1
    s:wait(1)
    babe = s:with(self.object_a)
    babe:on_event(part.tell_platform, 6) -- when she touches the ground
    babe = s:end_with()
    self.object_a.collision_mask = self.object_a.collision_mask | 130 -- floors, also those of platforms
    self:spawn_sibling("SCRTPLT")
    _, self.object_a.home_pos_x, self.object_a.home_pos_y, self.object_a.home_pos_z = self:get_mark_of_model(3)
    _, _, s[-4], s[-3] = self:get_mark_of_model(2)
    while true do
        new_y = i32(self.object_a.home_pos_y + 3)
        self.object_a.home_pos_y = new_y
        if new_y >= i32(s[-4] + 100) then
            break
        end
        s:wait(1)
    end
    babe = s:with(self.object_a)
    babe:remove_self()
    babe = s:end_with()
    s[-2] = self:create_billboard(5, self.object_a.pos_x, self.object_a.pos_y - 200, self.object_a.pos_z, 0)
    game.set_billboard_color(s[-2], 200, 0, 0)
    game.set_billboard_size(s[-2], 100)
end

-- She stands on something: ends the sinking, and she gets another waiting animation.
function part.on_babe_landed(self, s)
    self:stop_script("control")
    self.object_a.param_b = 3
end

-- Runs on the babe when she touches the ground: tells the platform that made her. From then on (or no longer, it
-- is switched over) floors of platforms count for her.
function part.tell_platform(self, s)
    local platform
    if self.creator ~= 0 then
        platform = s:with(self.creator)
        platform:raise_event(30) -- "deflected", see on_babe_landed
        platform = s:end_with()
    end
    self.collision_mask = self.collision_mask ~ 128
end
