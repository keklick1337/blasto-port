-- Script ACTIVE (TAGGED) of the item COMMON in PATHS.
-- A piece of floor (SPORT3 has some) that notes the first step on it in the shared value ACTIVE of its number.
-- No script of the game reads that value.
-- script_int_a: the value that was there before; not used any further.
script("ACTIVE", "TAGGED", function(self, s)
    local found
    found, self.script_int_a = self:get_surface_shared_value("ACTIVE", self.id)
    if found == 0 then
        self.script_int_a = 0
        self:create_surface_shared_value("ACTIVE", self.id, 0)
    end
    self:on_event(part.on_message_received, event.message_received, 1)
end)

-- Something happened to the floor: takes all messages. The first step on it (message 4) sets the shared value to the
-- number of the part that was stepped on; from then on "mesnull" throws the messages away.
-- s[-2]: kind of the message, s[-1]: number of the part.
function part.on_message_received(self, s)
    local got_message
    s:reserve(2)
    while true do
        got_message, s[-2], s[-1] = s:receive_message()
        if got_message == 0 then
            break
        end
        if s[-2] == 4 then
            self:set_surface_shared_value("ACTIVE", self.id, s[-1])
            game.debug_print("tryact", s[-2], s[-1])
            self:remove_trigger(event.message_received, part.on_message_received)
            self:on_event("mesnull", event.message_received, 1)
        end
    end
end
