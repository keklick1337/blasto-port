-- Script stmpuff (OBJ) of the item DESERT1 in MATT.
-- One puff of steam: rises from a point faster and faster, grows, and is gone when it reaches the lower edge of the
-- actor. No script starts it; steam was probably meant to.
-- s[-5], s[-4], s[-3]: x, y, z of the puff, s[-2]: its billboard, s[-1]: its age, 2 more in every tick.
script("stmpuff", "OBJ", function(self, s)
    s:reserve(5)
    s[-1] = 0
    s[-2] = self:create_billboard(21, s[-5], s[-4], s[-3], 0)
    game.set_billboard_size(s[-2], 20)
    while i32(self.pos_y + sar(self.height, 1)) < s[-4] do
        if self.being_removed ~= 0 then
            break
        end
        s[-4] = s[-4] - 25 * sar(s[-1], 3)
        game.set_billboard_pos(s[-2], s[-5], s[-4], s[-3])
        s[-1] = s[-1] + 2
        game.set_billboard_size(s[-2], s[-1] + 20)
        s:wait(1)
    end
    game.destroy_billboard(s[-2])
end)
