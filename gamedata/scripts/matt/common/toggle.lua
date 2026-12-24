-- Script TOGGLE (TAGGED) of the item COMMON in MATT.
-- A blinking surface: the picture jumps between its two halves every 10 frames.
script("TOGGLE", "TAGGED", function(self, s)
    self.active = 0
    -- Takes the messages and does nothing about them.
    self:on_event(at("TFIREBL", "on_message_received"), event.message_received, 1)
    while true do
        self:scroll_part_texture(0, "", 0, 0, 4096, 4096)
        s:wait(10)
        self:scroll_part_texture(0, "", 2048, 0, 4096, 4096)
        s:wait(10)
    end
end)
