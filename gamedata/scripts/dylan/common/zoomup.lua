-- Script zoomup (OBJ) of the item COMMON in DYLAN.
-- An object appears: it grows from nothing to full size (4096) in 8 ticks. The game starts it for every thing
-- with a rigid model that comes into range.
script("zoomup", "OBJ", function(self, s)
    s:set_script_name("zoomup")
    self.scale_x = 0
    self.scale_y = 0
    self.scale_z = 0
    while self.scale_x < 4096 do
        local scale = self.scale_z + 512
        self.scale_z = scale
        self.scale_x = scale
        self.scale_y = scale
        s:wait(1)
    end
end)
