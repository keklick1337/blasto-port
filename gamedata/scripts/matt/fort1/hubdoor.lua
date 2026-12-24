-- Script HUBDOOR (TAGGED) of the item FORT1 in MATT.
-- One of the eleven doors in the hall of the fortress that lead back into the levels. They are dark and shut until Evil
-- Blasto is dead (shared value 666DEAD); then they glow, and whoever runs into one is taken to its level.
script("HUBDOOR", "TAGGED", function(self, s)
    -- script_int_a: 0 while the door is shut, then its brightness, 0 to 255.
    self.script_int_a = 0
    self:on_event(part.on_message_received, event.message_received, 1)
    self.active = 0
    s:call(part.glow_when_open)
end)

-- Looks whether the doors are open. If not, it is started again by the next change of a shared value; if so, the door
-- pulses for ever.
function part.glow_when_open(self, s)
    local found
    found, self.script_int_a = self:get_surface_shared_value("666DEAD", 0)
    local is_open = b2i(found ~= 0 and self.script_int_a ~= 0)
    if is_open == 0 then
        self:on_event(part.glow_when_open, event.shared_value_changed)
        return s:ret(is_open)
    end
    -- By the number of the door, so that the doors do not pulse in step.
    self.script_int_a = 10 * self.id
    while true do
        if self.script_int_a >= 256 then
            self.script_int_a = 0
        end
        -- Brighter up to 128, then darker again.
        if self.script_int_a > 128 then
            self:set_part_color(0, 256 - self.script_int_a, 256 - self.script_int_a, 256 - self.script_int_a)
        else
            self:set_part_color(0, self.script_int_a, self.script_int_a, self.script_int_a)
        end
        self.script_int_a = self.script_int_a + 4
        s:wait(1)
    end
end

-- Something happened to the door. s[-3]: kind of the message, s[-2]: who did it, s[-1]: the z of the place, not used.
function part.on_message_received(self, s)
    local received, _
    s:reserve(3)
    -- Kind 3: touched as a wall. Goes on only when the player does it and the door is open.
    repeat
        received, s[-3], _, _, _, s[-1], s[-2] = s:receive_message()
        if received == 0 then
            return
        end
    until self.script_int_a ~= 0 and (s[-3] == 3 and s[-2] == game.player)
    -- The id of these polygons is the number of the level.
    game.next_level = self.id
end
