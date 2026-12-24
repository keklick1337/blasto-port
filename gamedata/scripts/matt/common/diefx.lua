-- Script diefx (GLOBAL) of the item COMMON in MATT.
-- A dead body vanishes: a flash, a glow, sparks and smoke at its place. It runs on the game because the actor is
-- removed at the same time.
-- s[-4] to s[-2]: the position, s[-1]: the billboard.
script("diefx", "GLOBAL", function(self, s)
    s:reserve(4)
    -- A little above the ground.
    s[-3] = s[-3] - 50
    local flash = self:create_billboard(27, s[-4], s[-3], s[-2], 0)
    s[-1] = flash
    game.set_billboard_size(flash, 100)
    game.set_billboard_color(s[-1], 150, 150, 150)
    local glow = self:create_billboard(26, s[-4], s[-3], s[-2], 0)
    s[-1] = glow
    game.set_billboard_size(glow, 70)
    game.set_billboard_color(s[-1], 90, 90, 90)
    -- Emitter 1: sparks, 27: smoke.
    game.create_emitter(1, s[-4], s[-3], s[-2], 20, 0)
    game.create_emitter(27, s[-4], s[-3], s[-2], 20, 0)
end)
