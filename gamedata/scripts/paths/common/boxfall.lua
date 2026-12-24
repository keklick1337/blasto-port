-- Script BOXFALL (OBJ) of the item COMMON in PATHS.
-- A crate that cannot be broken and falls when nothing is below it (FORT1, SPORT1, SPORT2).
script("BOXFALL", "OBJ", function(self, s)
    self.draw_depth_offset = -32
    self:enable_sense_update()
    self.collision_kind = 1024 -- solid
    self.ceiling_bounce = -2000
    self.ignore_platform = 1
    self.collision_mask = 6 -- floors, other actors
    self:set_gravity(12)
    self:set_drag(1, 4096, 1) -- keeps its speed only up and down
    self:spawn_sibling(at("tdetect")) -- the falling and landing
end)
