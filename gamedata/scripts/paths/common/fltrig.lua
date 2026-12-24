-- Script FLTRIG (TAGGED) of the item COMMON in PATHS.
-- A piece of floor (SPORT3, DES2CIT) that switches a flag of the level, whose number is its own: part 0 switches it
-- on, every other part off. Doors and placed actors look at such flags.
script("FLTRIG", "TAGGED", function(self, s)
    self:on_event(part.on_message_received, event.message_received)
end)

-- Something happened to it: takes all messages. Only 4 counts, somebody stepped on it.
-- script_int_a: kind of the message, script_int_b: number of the part.
function part.on_message_received(self, s)
    local got_message
    while true do
        got_message, self.script_int_a, self.script_int_b = s:receive_message()
        if got_message == 0 then
            break
        end
        game.debug_print_value("trig1!!! ", self.id)
        game.debug_print_value("state ", self.script_int_a)
        game.debug_print_value("state ", self.script_int_b)
        if self.script_int_a == 4 then
            if self.script_int_b == 0 then
                self:set_surface_level_flag(self.id)
            else
                self:clear_surface_level_flag(self.id)
            end
        end
    end
    self:on_event(part.on_message_received, event.message_received)
end
