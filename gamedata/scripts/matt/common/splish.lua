-- Script splish (GLOBAL) of the item COMMON in MATT.
-- Rings on the water where a drop fell in: one that grows and shrinks, then a smaller one.
-- s[-5], s[-4], s[-3]: the place; its height s[-4] is not used, the ring lies on the water. s[-2]: radius in steps of
-- 12. s[-1]: brightness, a grey.
script("splish", "GLOBAL", function(self, s)
    s:reserve(5)
    s[-2] = 5
    s[-1] = 40
    -- First ring, from 72 to 120, brighter and brighter.
    while true do
        local still_growing = b2i(s[-2] < 10)
        s[-2] = s[-2] + 1
        if still_growing == 0 then
            break
        end
        local radius = i32(12 * s[-2])
        -- In spite of its name the command gives the height of the water.
        local water_height = game.get_ground_height(s[-5], s[-3])
        game.draw_energy_ring(radius, 10, s[-1], s[-1], s[-5], water_height, s[-3], 2, 10, 8)
        s[-1] = s[-1] + 4
        s:wait(1)
    end
    -- And back to 24, darker.
    while true do
        local still_shrinking = b2i(s[-2] > 2)
        s[-2] = s[-2] - 1
        if still_shrinking == 0 then
            break
        end
        local radius = i32(12 * s[-2])
        local water_height = game.get_ground_height(s[-5], s[-3])
        game.draw_energy_ring(radius, 10, s[-1], s[-1], s[-5], water_height, s[-3], 2, 10, 8)
        s[-1] = s[-1] - 7
        s:wait(1)
    end
    -- Second ring, from 36 to 60 and back.
    s[-1] = 15
    s[-2] = 2
    while true do
        local still_growing = b2i(s[-2] < 5)
        s[-2] = s[-2] + 1
        if still_growing == 0 then
            break
        end
        local radius = i32(12 * s[-2])
        local water_height = game.get_ground_height(s[-5], s[-3])
        game.draw_energy_ring(radius, 10, s[-1], s[-1], s[-5], water_height, s[-3], 2, 10, 8)
        s[-1] = s[-1] + 5
        s:wait(1)
    end
    while true do
        local still_shrinking = b2i(s[-2] > 1)
        s[-2] = s[-2] - 1
        if still_shrinking == 0 then
            break
        end
        local radius = i32(12 * s[-2])
        local water_height = game.get_ground_height(s[-5], s[-3])
        game.draw_energy_ring(radius, 10, s[-1], s[-1], s[-5], water_height, s[-3], 2, 10, 8)
        s[-1] = s[-1] - 7
        s:wait(1)
    end
end)
