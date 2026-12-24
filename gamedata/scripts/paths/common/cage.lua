-- Script CAGE (OBJ) of the item COMMON in PATHS.
-- A hanging cage with a babe in it (SPORT1, SPORT2). It makes the babe; the swinging and the opening by a switch are
-- the script CAGEGO.
-- From the placement: script_int_a number of the babe, script_int_b her animation when saved (see BABE), param_b
-- number of the switch, param_c direction of the cage.
script("CAGE", "OBJ", function(self, s)
    local result, _
    s:reserve(1)
    self.hidden = 1
    self:stop_script("zoomup")
    -- Is this babe there already, let out of the cage? Then it stays invisible and nobody bumps into it.
    -- The name is in small letters here, but her model is called BABE, and the search minds that, in the original too:
    -- she is never found.
    result = game.find_actor_by_model("babe")
    self.object_a = result
    if result ~= 0 then
        if self.object_a.param_c == self.script_int_a then
            self.hidden = 1
            self.no_object_collision = 1
            return
        end
    end
    -- Shared value CAGE of the babe's number, for CAGEGO: 0, 1 = she was touched, 3 = she was left behind.
    -- s[-1]: its value, not used here.
    result, s[-1] = self:get_shared_value("CAGE", self.script_int_a)
    if result == 0 then
        self:create_shared_value("CAGE", self.script_int_a, 0)
    end
    if game.get_babe_saved(self.script_int_a) == 1 then
        self:remove_self_with_respawn(-1)
        return
    end
    _, self.vector_a_x, self.vector_a_y, self.vector_a_z = self:get_mark_of_model(0)
    self:on_event(part.on_model_loaded, event.model_loaded)
    self:request_model("BABE", 0)
end)

-- The model of the babe is there: hangs her (object_a) into the cage and lets both grow to their size.
function part.on_model_loaded(self, s)
    local babe
    self.object_a = self:spawn_attached_actor("BABE", "BABE", 48)
    self.object_a.param_b = 3 -- her animation in the cage
    self.object_a.param_c = self.script_int_a
    self.object_a.script_int_b = self.script_int_b
    s:load_module_item("PATHS", "CAGEGO", 1)
    s:wait(1)
    self.object_a.collision_mask = 0 -- no floor carries her (see BABE)
    s:wait(1)
    self:spawn("CAGEGO")
    babe = s:with(self.object_a)
    babe:spawn("zoomup")
    babe = s:end_with()
    self:spawn("zoomup")
    self.hidden = 0
end
