-- Script DRAWBR (OBJ) of the item SPORT in DYLAN.
-- The drawbridge of SP3TOSWP. The shared value TDRAWBR 1 says where it belongs: 0 up (rot_z 0), 1 down (rot_z 600,
-- about 53 degrees). The floor before the bridge ("TDRAWBR") lets it down, the scene of the capsule ("EPDCAM") up.
-- param_a: the shared value, s[-1]: -1 until Blasto has said his line about it.
script("DRAWBR", "OBJ", function(self, s)
    local found
    s:reserve(1)
    s[-1] = -1
    self.rot_y = 248
    while true do
        found, self.param_a = self:get_shared_value("TDRAWBR", 1)
        if found ~= 0 then
            -- Tried again in every frame until the line can be said.
            if s[-1] == -1 then
                s[-1] = game.play_event_line(57, game.get_player_yaw())
            end
            -- Sound 18 runs while the bridge moves (2112 is the name to stop it by), 22 when it stops.
            if self.param_a == 0 then
                if self.rot_z > 0 then
                    self.rot_z = self.rot_z - 80
                    if self:get_loop_sound(2112) == 0 then
                        self:start_loop_sound(game.get_ambient_sound_bank(), 18, 2112)
                    end
                elseif self:get_loop_sound(2112) ~= 0 then
                    self:play_sound(game.get_ambient_sound_bank(), 22)
                    self:stop_loop_sound(2112)
                end
            elseif self.rot_z < 600 then
                self.rot_z = self.rot_z + 40
                if self:get_loop_sound(2112) == 0 then
                    self:start_loop_sound(game.get_ambient_sound_bank(), 18, 2112)
                end
            elseif self:get_loop_sound(2112) ~= 0 then
                self:play_sound(game.get_ambient_sound_bank(), 22)
                self:stop_loop_sound(2112)
                game.play_sound_with_volume(game.get_main_sound_bank(), 45, 70)
            end
        end
        s:wait(1)
    end
end)
