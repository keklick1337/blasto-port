-- Script TFOAM (TAGGED) of the item COMMON in MATT.
-- Foam on the water or the like (DESERT1): the picture jumps between its four quarters every 3 frames. The id lets
-- neighbours show different quarters.
script("TFOAM", "TAGGED", function(self, s)
    -- Takes the messages and does nothing about them.
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
    while true do
        -- 2048 is half of the picture.
        self:scroll_part_texture(0, "", 2048 * (self.id + game.game_time & 1), 2048 * (sar(i32(self.id + game.game_time), 1) & 1), 4096, 4096)
        s:wait(3)
    end
end)
