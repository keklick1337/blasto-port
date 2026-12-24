-- Script EDoorSw (OBJ) of the item EpodCam in MATT.
-- The hatch of the escape capsule that has come down in the desert flies off: up in a curve, over in the air, and onto
-- the ground at vector_a. EPodCam sets that point and raises the event that starts this (see EDOORSW in COMMON).
-- script_short_b: how far above vector_a it aims at the moment. s[-1]: the old shared value.
script("EDoorSw", "OBJ", function(self, s)
    local found
    s:reserve(1)
    s:set_script_name("flyoff")
    self.script_short_b = 2000
    game.play_sound_with_volume(game.get_main_sound_bank(), 9, 90)
    game.play_sound_with_volume(game.get_main_sound_bank(), 19, 127)
    game.play_sound_with_volume(game.get_main_sound_bank(), 3, 61)
    -- Aims lower in every tick; so its way becomes a curve.
    while self:move_to_position(self.vector_a_x, self.vector_a_y - self.script_short_b, self.vector_a_z, 120) ~= 0 do
        self.rot_x = self.rot_x + 35
        if self.script_short_b > 0 then
            self.script_short_b = self.script_short_b - 100
        end
        s:wait(1)
    end
    -- It has struck the ground: falls over until it lies on its back.
    game.play_sound_with_volume(game.get_main_sound_bank(), 14, 119)
    game.play_sound_with_volume(game.get_main_sound_bank(), 35, 88)
    while self.rot_x < 2100 do
        if -600 < self.rot_y then
            self.rot_y = self.rot_y - 75
        end
        if -300 < self.rot_z then
            self.rot_z = self.rot_z - 50
        end
        self.rot_x = self.rot_x + 100
        s:wait(1)
    end
    game.play_sound_with_volume(game.get_main_sound_bank(), 14, 99)
    -- Notes that the capsule is open: EPODCAM does not start the scene again.
    found, s[-1] = self:get_shared_value("EDOORSW", 0)
    if found ~= 0 then
        self:set_shared_value("EDOORSW", 0, 1)
    else
        self:create_shared_value("EDOORSW", 0, 1)
    end
end)
