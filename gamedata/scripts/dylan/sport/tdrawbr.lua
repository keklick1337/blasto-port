-- Script TDRAWBR (TAGGED) of the item SPORT in DYLAN.
-- The floor before the drawbridge of SP3TOSWP: whoever steps on it lets the bridge down. The bridge ("DRAWBR") reads
-- the shared value TDRAWBR with the number of this floor: 0 = up, 1 = down.
-- script_int_a: the value at the start, not used.
script("TDRAWBR", "TAGGED", function(self, s)
    local found
    found, self.script_int_a = self:get_surface_shared_value("TDRAWBR", self.id)
    if found == 0 then
        self:create_surface_shared_value("TDRAWBR", self.id, 0)
    end
    self:on_event(part.on_message_received, event.message_received)
end)

-- s[-2]: kind of the message, s[-1]: number of the touched part.
function part.on_message_received(self, s)
    local got_message
    s:reserve(2)
    while true do
        got_message, s[-2], s[-1] = s:receive_message()
        if got_message == 0 then
            break
        end
        -- 4: someone touches it as floor or ceiling.
        if s[-2] == 4 then
            self:set_surface_shared_value("TDRAWBR", self.id, 1)
        end
    end
    self:on_event(part.on_message_received, event.message_received)
end
