-- Script megafx (GLOBAL) of the item COMMON in MATT.
-- Explosion of the mega blast (weapon 8), started by the game where the shot hits: six bursts, 4 frames apart.
-- s[-6], s[-5], s[-4]: the place. s[-3]: bursts left. s[-2] and s[-1] are not used.
script("megafx", "GLOBAL", function(self, s)
    s:reserve(6)
    s[-3] = 6
    while true do
        local bursts_left = s[-3]
        s[-3] = s[-3] - 1
        if bursts_left == 0 then
            break
        end
        -- Each burst is up to 200 beside the place, always towards larger x, y and z.
        local place_x = s[-6]
        local burst_x = i32(place_x + game.random(200))
        local place_y = s[-5]
        local burst_y = i32(place_y + game.random(200))
        local place_z = s[-4]
        self:spawn(part.burst, burst_x, burst_y, place_z + game.random(200))
        -- The picture shakes, 50 at first and less with each burst.
        self:spawn(at("shaker"), s[-3] * 10)
        s:wait(4)
    end
end)

-- One burst of four pictures. s[-4], s[-3], s[-2]: the place. s[-1]: the billboard made last.
function part.burst(self, s)
    s:reserve(4)
    -- Grey explosion in brown.
    s[-1] = self:create_billboard(28, s[-4], s[-3], s[-2], 0)
    game.set_billboard_color(s[-1], 100, 50, 30)
    game.set_billboard_size(s[-1], 150)
    -- Force field in yellow.
    s[-1] = self:create_billboard(25, s[-4], s[-3], s[-2], 0)
    game.set_billboard_color(s[-1], 100, 100, 50)
    game.set_billboard_size(s[-1], 170)
    -- Two lightnings, one behind and one before the rest; scaleIt shrinks them to nothing.
    s[-1] = self:create_billboard(30, s[-4], s[-3], s[-2], 0)
    game.set_billboard_size(s[-1], 200)
    self:spawn(at("scaleIt"), s[-1], -8)
    s[-1] = self:create_billboard(31, s[-4], s[-3], s[-2], 0)
    game.set_billboard_size(s[-1], 210)
    self:spawn(at("scaleIt"), s[-1], -8)
end
