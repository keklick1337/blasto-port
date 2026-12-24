-- Script RANDBUB (OBJ) of the item COMMON in BUZZ.
-- Plays the bubbling sound (am02, 8) once, each time a little different. Mines, oxygen, misfires and the deaths of
-- enemies start it.

-- s[-2]: the pitch for this time, s[-1]: the volume.
script("RANDBUB", "OBJ", function(self, s)
    s:reserve(2)
    s[-2] = game.get_sound_pitch("am02", 8, -1) -- -1: the sound's own pitch
    local pitch_change = i32(game.random(14) - 4) -- 4 notes lower to 9 higher
    s[-2] = s[-2] + pitch_change
    game.slide_sound_pitch("am02", 8, s[-2], 0, 2) -- in 0 frames: at once
    s[-1] = game.get_sound_volume("am02", 8, -1)
    local softer_by = game.random(10)
    s[-1] = s[-1] - softer_by
    game.fade_sound_volume("am02", 8, s[-1], 0, 2)
    self:play_sound("am02", 8)
end)
