-- Script tspnrok (TAGGED) of the item SPIRE1 in MATT.
-- The polygons of a spinning rock (SPINROK). Shots that hit them turn the rock: part 0 one way, the others the other.
-- self.actor: the rock. TSPNROK in COMMON loads this item and starts it.
script("tspnrok", "TAGGED", function(self, s)
    self.active = 0
    if self.actor == 0 then
        return
    end
    self:on_event(part.on_message_received, event.message_received)
end)

-- Takes all messages that have come.
-- s[-6]: kind of the message, s[-5]: the part, s[-4], s[-3], s[-2]: the place, s[-1]: the actor that did it.
function part.on_message_received(self, s)
    local got, _
    s:reserve(6)
    if self.actor == 0 then
        return
    end
    while true do
        got, s[-6], s[-5], s[-4], s[-3], s[-2], s[-1] = s:receive_message()
        if got == 0 then
            break
        end
        self.object_a = s[-1]
        -- Kind 1: a shot hit it.
        if s[-6] == 1 and s[-1] ~= 0 then
            if s[-5] == 0 then
                local damage = self.object_a.damage
                local rock = s:with(self.actor)
                rock:spawn("rotccw", damage)
                _ = s:end_with()
            else
                local damage = self.object_a.damage
                local rock = s:with(self.actor)
                rock:spawn("rotcw", damage)
                _ = s:end_with()
            end
        end
    end
    self:on_event(part.on_message_received, event.message_received)
end
