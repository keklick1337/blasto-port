-- Script flshmap (TAGGED) of the item SPORT in DYLAN.
-- A blinking picture that belongs to the switch with its own number: it blinks fast until the switch is pressed and
-- slowly afterwards. The two halves of the texture are the two images.
-- script_int_a: state of the switch, script_int_b: frames of the first image; the second one stays half as long.
script("flshmap", "TAGGED", function(self, s)
    local _
    self:on_event(part.on_message_received, event.message_received, 1)
    while true do
        _, self.script_int_a = self:get_surface_shared_value("SWITCH", self.id)
        if self.script_int_a == 0 then
            self.script_int_b = 7
        else
            self.script_int_b = 40
        end
        self:scroll_part_texture(1, "", 0, 0, 4096, 4096)
        s:wait(self.script_int_b)
        self:scroll_part_texture(1, "", 2048, 0, 4096, 4096)
        s:wait(idiv(self.script_int_b, 2))
    end
end)

-- Throws the messages away (shots, touches), or they would pile up. This writes over script_int_a, which the loop above
-- reads anew before it needs it.
function part.on_message_received(self, s)
    local got_message
    repeat
        got_message, self.script_int_a = s:receive_message()
    until got_message == 0
end
