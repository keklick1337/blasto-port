-- Script SPINMSG (TAGGED) of the item SPORT in DYLAN.
-- The surface of a wheel ("spin", "SPINZ") was touched: tells the actor whose model it is which side it was.
-- Runs once for each event message_received, takes all messages and sets the event up again.
-- script_int_a: kind of the message, s[-1]: number of the touched part, 0 = one side, others = the other side.
script("SPINMSG", "TAGGED", function(self, s)
    local got_message
    s:reserve(1)
    while true do
        got_message, self.script_int_a, s[-1] = s:receive_message()
        if got_message == 0 then
            break
        end
        -- 4: someone touches it as floor or ceiling.
        if self.script_int_a == 4 then
            self.actor.param_b = game.game_time
            if s[-1] == 0 then
                self.actor.param_a = 1
            else
                self.actor.param_a = -1
            end
        end
    end
    self:on_event(at("SPINMSG"), event.message_received)
end)
