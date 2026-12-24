-- Script RUNLITE (TAGGED) of the item COMMON in DYLAN.
-- Running lights: a bright spot with a tail runs along the 14 parts of the marked surface, each time in another colour.
script("RUNLITE", "TAGGED", function(self, s)
    -- s[-3], s[-2], s[-1]: red, green, blue. The first run is black.
    s:reserve(3)
    s[-3] = 0
    s[-2] = 0
    s[-1] = 0
    self:on_event(part.on_message_received, event.message_received, 1)
    while true do
        s:wait(3)
        -- script_int_b: the part that is brightest, 0 to 13; the eight behind it are darker and darker.
        self.script_int_b = -1
        while true do
            local parts_left = b2i(self.script_int_b < 13)
            self.script_int_b = self.script_int_b + 1
            if parts_left == 0 then
                break
            end
            self:set_part_color_trail(self.script_int_b, s[-3], s[-2], s[-1])
            s:wait(1)
        end
        -- The next colour, each between 128 and 255.
        s[-3] = (s[-3] + 50 & 127) + 128
        s[-2] = (s[-2] + 25 & 127) + 128
        s[-1] = (s[-1] + 10 & 127) + 128
    end
end)

-- Takes all messages (touches, shots) and does nothing with them. s[-1]: type of the message.
function part.on_message_received(self, s)
    local received
    s:reserve(1)
    repeat
        received, s[-1] = s:receive_message()
    until received == 0
end
