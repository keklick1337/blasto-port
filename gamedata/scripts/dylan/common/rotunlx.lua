-- Script ROTUNLX (OBJ) of the item COMMON in DYLAN.
-- A piece of a turning tunnel or a turning disc. All with the same number in their names form a group and turn
-- together around the x axis; the script tunlcom of the group counts the angle. ROTUNL is the same for the z axis.
script("ROTUNLX", "OBJ", function(self, s)
    self.flags = self.flags | 256 -- nobody can hold on to its edges
    self:join_group("ROTUNLX", self:get_model_number(), "tunlcom")
    -- Bytes of the waypoints in the placement: 0 not 0 = turns the other way, 1 speed of the group.
    self.group.script_int_a = self:get_waypoint_id(1)
    self.script_int_a = self:get_waypoint_id(0)
    self:spawn_sibling(at("rtsn"))
    -- object_b of the group is no object but the angle, 0 to 4095.
    if self.script_int_a ~= 0 then
        while true do
            self.rot_x = 4096 - self.group.object_b
            s:wait(1)
        end
    else
        while true do
            self.rot_x = self.group.object_b
            s:wait(1)
        end
    end
end)
