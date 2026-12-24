-- Script tportgo (OBJ) of the item COMMON in PATHS.
-- Teleports an actor away: a sound, a flash, and it shrinks to nothing in 13 ticks. The ant wizard changes his
-- place with it.
script("tportgo", "OBJ", function(self, s)
    -- s[-1]: the flash.
    s:reserve(1)
    s:wait(1)
    -- 4096 = scale 1.0.
    self.scale_x = 4096
    self.scale_y = 4096
    self.scale_z = 4096
    self:play_sound(game.get_main_sound_bank(), 7)
    -- Billboard 8, a glow that turns and fades, in the middle of the body.
    s[-1] = self:create_billboard(8, self.pos_x, self.pos_y - idiv(self.height, 2) + self.bottom_offset, self.pos_z, 0)
    game.set_billboard_size(s[-1], 100)
    while self.scale_z > 0 do
        s:wait(1)
        -- Only z shrinks step by step. x and y go to 341 (1/12) at once and stay so, probably a mistake of the
        -- original.
        self.scale_x = 341
        self.scale_y = 341
        self.scale_z = self.scale_z - 341
    end
    self.hidden = 1
    self.scale_x = 0
    self.scale_y = 0
    self.scale_z = 0
end)
