-- Script FLRSW (TAGGED) of the item COMMON in MATT.
-- A switch in the floor: whoever steps on it sets the shared value "SWITCH" with its id to 1, like a BUTTON.
script("FLRSW", "TAGGED", function(self, s)
    -- Asleep until its piece of the level is loaded again.
    self.active = 0
    self:on_event(part.on_message_received, event.message_received, 1)
end)

-- Something happened to the floor. s[-2]: kind of the message, s[-1]: number of the part, then the old value.
function part.on_message_received(self, s)
    s:reserve(2)
    while true do
        local got
        got, s[-2], s[-1] = s:receive_message()
        if got == 0 then
            break
        end
        -- 4: touched as a floor.
        if s[-2] == 4 then
            local found
            found, s[-1] = self:get_surface_shared_value("SWITCH", self.id)
            if found ~= 0 then
                self:set_surface_shared_value("SWITCH", self.id, 1)
            else
                self:create_surface_shared_value("SWITCH", self.id, 1)
            end
        end
    end
end
