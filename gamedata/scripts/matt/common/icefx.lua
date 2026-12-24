-- Script iceFX (GLOBAL) of the item COMMON in MATT.
-- The explosion of an ice bomb (maltov): a light blue flash over the picture, a cloud of blue explosions, a disc of
-- light, rings and splinters. fireFX is the same for fire.
-- s[-5] to s[-3]: the place, s[-2]: rounds done, s[-1]: a billboard.
script("iceFX", "GLOBAL", function(self, s)
    s:reserve(5)
    s[-2] = 0
    self:spawn(at("scrflsh"), 10, 150, 150, 255, 1)
    -- 336893440 = 0x14149600: blue.
    self:spawn(at("bigBoom"), 1, s[-5], s[-4], s[-3], 700, 40, 10, 336893440, 0, 2)
    self:spawn(part.fade_glow, s[-5], s[-4], s[-3])
    game.create_emitter(8, s[-5], s[-4], s[-3], 16, 0)
    -- Two rounds.
    while true do
        local goes_on = b2i(s[-2] < 2)
        s[-2] = s[-2] + 1
        if goes_on == 0 then
            break
        end
        local explosion = self:create_billboard(1, s[-5], s[-4], s[-3], 0)
        s[-1] = explosion
        game.set_billboard_size(explosion, 80)
        game.set_billboard_color(s[-1], 0, 0, 80)
        self:spawn(at("firerng"), s[-5], s[-4], s[-3], 2)
        -- 6579350 = 0x646496: light blue. The 4 behind it: a trail of blue sparks.
        self:spawn(at("shrapnl"), 6, 6579350, 4, 5, s[-5], s[-4], s[-3], 2, 50, 50)
        s:wait(2)
    end
end)

-- Beside it: a disc of light that shrinks to nothing in 10 frames. The highest bit of the radius makes it blue.
-- s[-4] to s[-2]: the place, s[-1]: frames left.
function part.fade_glow(self, s)
    s:reserve(4)
    s[-1] = 10
    while s[-1] > 0 do
        game.draw_glow_disc(i32(s[-1] * 17) | -0x80000000, s[-4], s[-3], s[-2])
        s[-1] = s[-1] - 1
        s:wait(1)
    end
end
