-- Script BUTTONB (TAGGED) of the item COMMON in MATT.
-- The same switch as BUTTON, but its light is blue-green instead of red.
-- billboards: the light.
script("BUTTONB", "TAGGED", function(self, s)
    self.billboards = self:create_billboard(4, 0, 0, 0, 0)
    game.set_billboard_size(self.billboards, 80)
    game.set_billboard_color(self.billboards, 40, 160, 160)
    return s:jump(at("BUTTON", "begin_waiting"))
end)
