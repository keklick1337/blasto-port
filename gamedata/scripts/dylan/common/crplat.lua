-- Script CRPLAT (OBJ) of the item COMMON in DYLAN.
-- A platform that begins to move (WPPLAT) when enough cryo pods of its number are destroyed. The pods (CRYMAIN) count
-- in the shared value CRYODIE. No level of the disc has one.
script("CRPLAT", "OBJ", function(self, s)
    -- param_b: how many pods; byte 0 of the waypoints in the placement, or 3.
    self.param_b = 3
    if self:get_waypoint_id(0) == 0 then
        return s:jump(part.on_shared_value_changed)
    end
    self.param_b = self:get_waypoint_id(0)
    return s:jump(part.on_shared_value_changed)
end)

-- Runs at the beginning and whenever a shared value has changed. param_a: how many pods are destroyed.
function part.on_shared_value_changed(self, s)
    local count_exists
    count_exists, self.param_a = self:get_shared_value("CRYODIE", self:get_model_number())
    if count_exists ~= 0 then
        if self.param_a == self.param_b then
            self.param_a = 0
            self.param_b = 0
            return s:become("WPPLAT")
        end
    end
    self:on_event(part.on_shared_value_changed, event.shared_value_changed)
end
