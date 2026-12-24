-- Script BOXBOOM (OBJ) of the item COMMON in PATHS.
-- A crate that can be shot to pieces and falls when nothing is below it (FORT1, SPORT1, SPORT2).
script("BOXBOOM", "OBJ", function(self, s)
    self.draw_depth_offset = -32
    self.ignore_platform = 1
    self.ceiling_bounce = -2000
    self.collision_mask = 6 -- floors, other actors
    self.collision_kind = 1024 -- solid
    self:set_gravity(12)
    self:set_drag(1, 4096, 1) -- keeps its speed only up and down
    self:on_event(part.on_hit, event.hit, 1)
    self:spawn_sibling(at("tdetect")) -- the falling and landing
end)

-- Something touched it (s[-1], kept in object_a): only a shot, of the player (4) or of an enemy (8), breaks it.
function part.on_hit(self, s)
    s:reserve(1)
    self.object_a = s[-1]
    if self.object_a.collision_kind & 12 == 0 then
        return
    end
    self:set_body_size(0, 0, 0) -- nobody can stand on it any more
    self:spawn("death", 23) -- bursts into splinters
end
