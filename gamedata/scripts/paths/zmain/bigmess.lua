-- Script bigMess (GLOBAL) of the item ZMAIN in PATHS.
-- Six clouds of particles around a place at once: the swamp boss bursts (script byeboss).
-- s[-7], s[-6], s[-5]: the place. s[-4]: how far to the sides, s[-3]: how high, s[-2]: size of the particles,
-- s[-1]: type of the emitter.
script("bigMess", "GLOBAL", function(self, s)
    s:reserve(7)
    -- Four at half the height, in the middle and at three corners, then two at the full height. y grows downwards.
    game.create_emitter(s[-1], s[-7], s[-6] - sar(s[-3], 1), s[-5], 30, s[-2])
    game.create_emitter(s[-1], s[-7] + s[-4], s[-6] - sar(s[-3], 1), s[-5] + s[-4], 30, s[-2])
    game.create_emitter(s[-1], s[-7] - s[-4], s[-6] - sar(s[-3], 1), s[-5] - s[-4], 30, s[-2])
    game.create_emitter(s[-1], s[-7] - s[-4], s[-6] - sar(s[-3], 1), s[-5] + s[-4], 30, s[-2])
    game.create_emitter(s[-1], s[-7], s[-6] - s[-3], s[-5] + s[-4], 30, s[-2])
    game.create_emitter(s[-1], s[-7] + s[-4], s[-6] - s[-3], s[-5], 30, s[-2])
end)
