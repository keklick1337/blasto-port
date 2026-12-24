-- Script hover (OBJ) of the item COMMON in PATHS.
-- Lets a thing float up and down at the height where it was. No script starts it; hoverfl is used instead.
-- param_b: ten times the height it floats above its place. script_int_a: the height of its place.
-- s[-1] is not used.
script("hover", "OBJ", function(self, s)
    s:reserve(1)
    s:set_script_name("hover")
    self:set_drag(1, 4096, 1) -- keeps its speed only up and down
    self:set_gravity(0)
    self.bottom_offset = idiv(self.height, 2) -- its position is the middle of the body
    self.script_int_a = self.pos_y
    self.vel_y = 10
    while true do
        -- A little faster towards that height in every tick, at most 10: so it swings about it.
        self.vel_y = self.vel_y + sign(i32(-(self.pos_y - (self.script_int_a - idiv(self.param_b, 10)))))
        if self.vel_y > 10 then
            self.vel_y = 10
        end
        if self.vel_y < -10 then
            self.vel_y = -10
        end
        s:wait(1)
    end
end)
