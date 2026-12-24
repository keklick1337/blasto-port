-- Script spawned (OBJ) of the item COMMON in MATT.
-- Lets an actor grow to its full size, 100 of 4096 per frame. The small alien of the xenomatic starts so.
script("spawned", "OBJ", function(self, s)
    self.rot_x = 0
    self.rot_y = 0
    self.rot_z = 0
    while self.scale_x < 4096 do
        self.scale_x = self.scale_x + 100
        self.scale_y = self.scale_y + 100
        self.scale_z = self.scale_z + 100
        s:wait(1)
    end
    self.scale_x = 4096
    self.scale_y = 4096
    self.scale_z = 4096
end)
