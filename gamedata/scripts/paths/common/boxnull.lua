-- Script BOXNULL (OBJ) of the item COMMON in PATHS.
-- A crate that nothing moves (FORT1): it is put back to its place in every tick, also in the air.
script("BOXNULL", "OBJ", function(self, s)
    self.draw_depth_offset = -32
    self.collision_kind = 1024 -- solid
    self.ignore_platform = 1
    self.collision_mask = 4 -- other actors
    self:set_gravity(0)
    self:set_drag(0, 0, 0)
    while true do
        self.pos_x = self.home_pos_x
        self.pos_y = self.home_pos_y
        self.pos_z = self.home_pos_z
        s:wait(1)
    end
end)
