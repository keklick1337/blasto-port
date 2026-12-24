-- Script FLUSH (TAGGED) of the item COMMON in PATHS.
-- A piece of floor that sets the water around Blasto to its own height, the first time somebody steps on it.
-- No level of the game has one.
script("FLUSH", "TAGGED", function(self, s)
    game.debug_print("tagflshS")
    self:on_event(part.on_message_received, event.message_received)
end)

-- Something happened to it: waits for message 4, somebody stepped on it. Then "mesnull" throws all others away.
-- s[-5]: kind of the message, s[-4]: number of the part, s[-3] to s[-1]: the place, then the middle of the part.
function part.on_message_received(self, s)
    local got_message, _
    s:reserve(5)
    repeat
        got_message, s[-5], s[-4], s[-3], s[-2], s[-1] = s:receive_message()
        if got_message == 0 then
            self:on_event(part.on_message_received, event.message_received)
            return
        end
    until s[-5] == 4
    _, s[-3], s[-2], s[-1] = self:get_part_center(s[-4])
    self.object_a = game.player
    self.object_a.water_y = s[-2]
    self:on_event("mesnull", event.message_received)
    game.debug_print("tagflsh", s[-5], s[-4], s[-3], s[-2], s[-1])
end
