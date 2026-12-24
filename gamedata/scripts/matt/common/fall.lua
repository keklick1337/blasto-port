-- Script fall (OBJ) of the item COMMON in MATT.
-- Lets an actor drop to the ground: a frozen one, or one that burns to ashes in the air.
script("fall", "OBJ", function(self, s)
    -- The name in this spelling is what the other scripts stop it by.
    s:set_script_name("faLLing")
    self:set_gravity(12)
    -- 4096 keeps the whole speed; mask bit 2: floors carry it.
    self.drag_y = 4096
    self.collision_mask = self.collision_mask | 2
    self:on_event(part.on_touched_ground, event.touched_ground)
    self.forward_speed = 0
    self.vel_y = 0
end)

-- Landed. When it was moving upwards the contact does not count.
function part.on_touched_ground(self, s)
    if self.moved_y >= 0 then
        self.forward_speed = 0
        self.vel_x = 0
        self.vel_y = 0
        self.vel_z = 0
        self:set_gravity(0)
        self.collision_mask = self.collision_mask & -3
    else
        self:on_event(part.on_touched_ground, event.touched_ground)
    end
end
