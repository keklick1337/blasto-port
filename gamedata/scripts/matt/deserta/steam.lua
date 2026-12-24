-- Script steam (OBJ) of the item DESERTA in MATT.
-- Meant to let a puff of steam rise every 10 ticks at a point: s[-4], s[-3], s[-2] = x, y, z (s[-1] is not used).
-- But it starts itself again and again instead of stmpuff. So it is on the disc, and no script starts this one.
script("steam", "OBJ", function(self, s)
    s:reserve(4)
    s:set_script_name("steam")
    while true do
        self:spawn(at("steam"), s[-4], s[-3], s[-2])
        s:wait(10)
    end
end)
