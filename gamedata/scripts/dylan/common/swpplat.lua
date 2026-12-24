-- Script SWPPLAT (OBJ) of the item COMMON in DYLAN.
-- The platforms of SPORT3 (MVPLT) that appear when the swamp boss is dead and lead to the way out. They then move as
-- WPPLAT.
script("SWPPLAT", "OBJ", function(self, s)
    self.hidden = 1
    -- The game lets every new object grow with "zoomup"; not this one.
    self:stop_script("zoomup")
    self.scale_x = 0
    self.scale_y = 0
    self.scale_z = 0
    self.no_object_collision = 1
    return s:jump(part.on_shared_value_changed)
end)

-- Runs at the beginning and whenever a shared value has changed. The boss creates SPHINCT when he dies.
function part.on_shared_value_changed(self, s)
    local boss_is_dead
    boss_is_dead, self.script_short_a = self:get_shared_value("SPHINCT", 0)
    if boss_is_dead == 0 then
        self:on_event(part.on_shared_value_changed, event.shared_value_changed)
        return
    end
    self.hidden = 0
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
    self.no_object_collision = 0
    return s:become("WPPLAT")
end
