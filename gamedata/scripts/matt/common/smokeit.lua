-- Script smokeIt (GLOBAL) of the item COMMON in MATT.
-- Smoke at a place for a second and a half: six puffs, 7 frames apart. s[-4], s[-3], s[-2]: the place.
-- s[-1]: puffs left.
script("smokeIt", "GLOBAL", function(self, s)
    s:reserve(4)
    s[-1] = 6
    while true do
        local puffs_left = s[-1]
        s[-1] = s[-1] - 1
        if puffs_left == 0 then
            break
        end
        game.create_emitter(9, s[-4], s[-3], s[-2], 10, 0)
        s:wait(7)
    end
end)
