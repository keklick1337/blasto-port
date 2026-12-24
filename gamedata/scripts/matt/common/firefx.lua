-- Script fireFX (GLOBAL) of the item COMMON in MATT.
-- The explosion of a fire bomb (maltov): the player's one from the flame thrower with a yellow flash, a cloud of
-- explosions and rings of fire, that of an enemy without them. iceFX is the same for ice.
-- s[-6] to s[-4]: the place, s[-3]: 0 = large, 1 = small.
script("fireFX", "GLOBAL", function(self, s)
    s:reserve(6)
    -- s[-2]: rounds done, s[-1]: how many there are.
    s[-2] = 0
    if s[-3] == 0 then
        self:spawn(at("scrflsh"), 10, 250, 255, 0, 1)
        -- 1344471040 = 0x50230000: dark orange.
        self:spawn(at("bigBoom"), 1, s[-6], s[-5], s[-4], 700, 40, 10, 1344471040, 0, 2)
    end
    game.create_emitter(8, s[-6], s[-5], s[-4], 8, 0)
    self:spawn(part.fade_glow, s[-6], s[-5], s[-4])
    if s[-3] == 0 then
        s[-1] = 2
    else
        s[-1] = 1
    end
    while true do
        local goes_on = b2i(s[-2] < s[-1])
        s[-2] = s[-2] + 1
        if goes_on == 0 then
            break
        end
        game.set_billboard_size(self:create_billboard(1, s[-6], s[-5], s[-4], 0), 80)
        if s[-3] == 0 then
            self:spawn(at("firerng"), s[-6], s[-5], s[-4], 1)
        end
        -- A flying ball of fire with a trail.
        self:spawn(at("shrapnl"), 2, 0, 1, 2, s[-6], s[-5], s[-4], 2, 50, 50)
        s:wait(2)
    end
end)

-- Beside it: an orange disc of light that shrinks to nothing in 10 frames.
-- s[-4] to s[-2]: the place, s[-1]: frames left.
function part.fade_glow(self, s)
    s:reserve(4)
    s[-1] = 10
    while s[-1] > 0 do
        game.draw_glow_disc(s[-1] * 17, s[-4], s[-3], s[-2])
        s[-1] = s[-1] - 1
        s:wait(1)
    end
end
