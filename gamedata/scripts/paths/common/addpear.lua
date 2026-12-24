-- Script addpear (OBJ) of the item COMMON in PATHS.
-- Puts an enemy (model PEAR1) on a platform. The platform script WPPLAT starts it. The last byte of the platform's
-- list of way points is used as a switch: 0 = no enemy.
script("addpear", "OBJ", function(self, s)
    if self:get_waypoint_id_of(7) ~= 0 then
        self:on_event(part.on_model_loaded, event.model_loaded)
        self:request_model("PEAR1", 0)
    end
end)

-- The model is there: makes the enemy. Its param_a = 2 lets it stand and shoot (see DoChase).
-- object_a of the platform is only borrowed and put back.
function part.on_model_loaded(self, s)
    local previous_object_a
    previous_object_a = self.object_a
    self.object_a = self:spawn_actor("PEAR1", "walker")
    self.object_a.param_a = 2
    self.object_a = previous_object_a
end
