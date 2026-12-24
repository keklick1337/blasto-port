-- Script gunFX (OBJ) of the item FORT1 in MATT.
-- The glow at Evil Blasto's gun: three flat lights at one point of the gun, which move with it.
script("gunFX", "OBJ", function(self, s)
    -- s[-1]: the light just made. The field billboards collects the numbers of all three, one per byte, so that they
    -- go away together with the gun.
    s:reserve(1)
    -- Type 6 "charge", bluish grey.
    self.billboards = self:create_billboard(6, -10, 170, 25, 1)
    game.set_billboard_size(self.billboards, 12)
    game.set_billboard_color(self.billboards, 60, 60, 80)
    game.set_billboard_depth_bias(self.billboards, 0)
    -- Type 7 "charging", turquoise.
    s[-1] = self:create_billboard(7, -10, 170, 25, 1)
    game.set_billboard_size(s[-1], 10)
    game.set_billboard_color(s[-1], 0, 120, 100)
    game.set_billboard_depth_bias(s[-1], 0)
    self.billboards = self.billboards | i32(s[-1] << 8)
    -- Type 4 "flare", a larger blue halo.
    s[-1] = self:create_billboard(4, -10, 170, 25, 1)
    game.set_billboard_size(s[-1], 22)
    game.set_billboard_color(s[-1], 0, 30, 100)
    game.set_billboard_depth_bias(s[-1], 0)
    self.billboards = self.billboards | i32(s[-1] << 16)
end)
