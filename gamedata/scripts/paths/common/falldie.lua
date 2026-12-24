-- Script falldie (OBJ) of the item COMMON in PATHS.
-- A flying thing (EYEBOT, JELLY) was hit: when it is dead it falls down. The event starts this only once, so it works
-- only when the first hit kills. It stops scripts named "hover"; hoverfl calls itself "hoverf" and goes on.
script("falldie", "OBJ", function(self, s)
    if self.health <= 0 then
        self.gravity = 12
        self:stop_script("hover")
    end
end)
