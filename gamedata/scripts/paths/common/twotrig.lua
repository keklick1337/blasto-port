-- Script TWOTRIG (TAGGED) of the item COMMON in PATHS.
-- A floor that sets two flags of the level when somebody steps on it: the one with its own number and the one with the
-- number of the part that was touched. Actors that wait for these flags then appear.
script("TWOTRIG", "TAGGED", function(self, s)
    self:on_event(part.on_message_received, event.message_received)
end)

-- Takes all messages that have come. script_int_a: kind of the message, script_int_b: the part.
function part.on_message_received(self, s)
    while true do
        local received
        received, self.script_int_a, self.script_int_b = s:receive_message()
        if received == 0 then
            break
        end
        game.debug_print_value("trig2a!!!", self.id)
        game.debug_print_value("trig2b!!!", self.script_int_b)
        -- 4: touched as a floor.
        if self.script_int_a == 4 then
            self:set_surface_level_flag(self.id)
            self:set_surface_level_flag(self.script_int_b)
        end
    end
    self:on_event(part.on_message_received, event.message_received)
end
