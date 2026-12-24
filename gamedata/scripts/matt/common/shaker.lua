-- Script shaker (GLOBAL) of the item COMMON in MATT.
-- Shakes the camera for a moment: stronger after 5 frames, then weaker again. s[-1]: the strength.
script("shaker", "GLOBAL", function(self, s)
    s:reserve(1)
    game.shake_camera(s[-1])
    s:wait(5)
    game.shake_camera(s[-1] * 2)
    s:wait(5)
    game.shake_camera(s[-1])
    s:wait(5)
    -- Half of it at the end, but never nothing.
    game.shake_camera(1 + sar(s[-1], 1))
end)
