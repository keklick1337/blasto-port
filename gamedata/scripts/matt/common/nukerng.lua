-- Script nukerng (GLOBAL) of the item COMMON in MATT.
-- A ring of light that runs outwards from an exploding nuke, 19 frames long.
-- s[-5], s[-4], s[-3]: the place. s[-2]: counter. s[-1]: brightness.
script("nukerng", "GLOBAL", function(self, s)
    s:reserve(5)
    s[-2] = 1
    while true do
        local still_growing = b2i(s[-2] < 20)
        s[-2] = s[-2] + 1
        if still_growing == 0 then
            break
        end
        -- From 226 down to 10. A colour below 256 is a grey.
        s[-1] = 250 - 12 * s[-2]
        -- Inner radius 200 to 2000, 100 wide, 200 above the place; the outer edge stands up by 100.
        game.draw_energy_ring(100 * s[-2], 100, s[-1], s[-1], s[-5], s[-4] - 200, s[-3], 3, 100, 0)
        s:wait(1)
    end
end)

-- Started by nukefx: four such rings one above the other, each 200 higher, after 0, 2, 6 and 12 frames.
-- s[-3], s[-2], s[-1]: the place.
function part.stack_of_rings(self, s)
    s:reserve(3)
    self:spawn(at("nukerng"), s[-3], s[-2], s[-1])
    s:wait(2)
    self:spawn(at("nukerng"), s[-3], s[-2] - 200, s[-1])
    s:wait(4)
    self:spawn(at("nukerng"), s[-3], s[-2] - 400, s[-1])
    s:wait(6)
    self:spawn(at("nukerng"), s[-3], s[-2] - 600, s[-1])
end
