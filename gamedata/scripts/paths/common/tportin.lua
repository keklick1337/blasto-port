-- Script tportin (OBJ) of the item COMMON in PATHS.
-- Teleports an actor in: a flash, a sound, and it grows to its size in 4 ticks. Enemies of a level (setupAI), weapons
-- and other things appear with it.
script("tportin", "OBJ", function(self, s)
    -- s[-2]: which sound, 0 = number 8, else 7. s[-1]: the flash.
    s:reserve(2)
    s:set_script_name("tportin")
    s:wait(1)
    -- Billboard 8, a glow that turns and fades, in the middle of the body.
    s[-1] = self:create_billboard(8, self.pos_x, self.pos_y - idiv(self.height, 2) + self.bottom_offset, self.pos_z, 0)
    game.set_billboard_size(s[-1], 100)
    self.scale_x = 0
    self.scale_y = 0
    self.scale_z = 0
    if s[-2] == 0 then
        self:play_sound(game.get_main_sound_bank(), 8)
    else
        self:play_sound(game.get_main_sound_bank(), 7)
    end
    while self.scale_z < 4096 do
        s:wait(1)
        -- Only z grows step by step. x and y stay at 1024 (1/4) until the end, probably a mistake of the original.
        self.scale_x = 1024
        self.scale_y = 1024
        self.scale_z = self.scale_z + 1024
    end
    self.hidden = 0
    self.scale_x = 4096
    self.scale_y = 4096
    self.scale_z = 4096
    -- The placement can name a flag of the level that says that this actor has appeared.
    if self.level_flag ~= 0 then
        self:set_level_flag(self.level_flag)
    end
end)
