-- Script splish2 (OBJ) of the item COMMON in MATT.
-- One ring on the water around the swimming player, started again and again by ripples. It moves with him.
-- s[-2]: radius in steps of 12. s[-1]: brightness, a grey.
script("splish2", "OBJ", function(self, s)
    s:reserve(2)
    s[-2] = 14
    s[-1] = 20
    -- From 180 to 240, brighter and brighter.
    while true do
        local still_growing = b2i(s[-2] < 20)
        s[-2] = s[-2] + 1
        if still_growing == 0 then
            break
        end
        game.draw_energy_ring(12 * s[-2], 10, s[-1], s[-1], self.pos_x, self.water_y, self.pos_z, 2, 10, 8)
        s[-1] = s[-1] + 6
        s:wait(1)
    end
    -- And back to 168, darker.
    while true do
        local still_shrinking = b2i(s[-2] > 14)
        s[-2] = s[-2] - 1
        if still_shrinking == 0 then
            break
        end
        game.draw_energy_ring(12 * s[-2], 10, s[-1], s[-1], self.pos_x, self.water_y, self.pos_z, 2, 10, 8)
        s[-1] = s[-1] - 6
        s:wait(1)
    end
end)
