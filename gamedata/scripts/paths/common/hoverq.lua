-- Script hoverq (OBJ) of the item COMMON in PATHS.
-- The beginning of "hover" without its loop: the thing loses its weight and sinks slowly on. No script starts it.
-- s[-2] and s[-1] are not used.
script("hoverq", "OBJ", function(self, s)
    s:reserve(2)
    s:set_script_name("hover")
    self:set_drag(1, 4096, 1) -- keeps its speed only up and down
    self:set_gravity(0)
    self.bottom_offset = idiv(self.height, 2) -- its position is the middle of the body
    self.script_int_a = self.pos_y
    self.vel_y = 10
end)
