-- Script ENDPLAT (OBJ) of the item COMMON in DYLAN.
-- A platform that is not there until the swamp boss of SPORT3 is dead (shared value SPHINCT). It grows and then goes on
-- as HOVPLAT. No level of the disc has one, and there is no script HOVPLAT on it.
script("ENDPLAT", "OBJ", function(self, s)
    -- Invisible, and nothing collides with it.
    self.scale_x = 0
    self.scale_y = 0
    self.scale_z = 0
    local old_mask = self.collision_mask
    self.collision_mask = 0
    self.no_object_collision = 1
    local old_kind = self.collision_kind
    self.collision_kind = 0
    s:hold(old_mask)
    s:hold(old_kind)
    -- The boss creates the shared value when he dies.
    while true do
        local boss_is_dead
        boss_is_dead, self.script_short_a = self:get_shared_value("SPHINCT", 0)
        if boss_is_dead ~= 0 then
            break
        end
        s:wait(10)
    end
    self.collision_kind = s:take()
    self.collision_mask = s:take()
    self.no_object_collision = 0
    -- Grows to full size (4096) in 16 ticks. script_short_a: ticks left.
    self.script_short_a = 16
    while true do
        local ticks_left = self.script_short_a
        self.script_short_a = self.script_short_a - 1
        if ticks_left == 0 then
            break
        end
        local scale = self.scale_z + 256
        self.scale_x = scale
        self.scale_y = scale
        self.scale_z = scale
        s:wait(1)
    end
    self.scale_x = 4096
    self.scale_y = 4096
    self.scale_z = 4096
    return s:become("HOVPLAT")
end)
