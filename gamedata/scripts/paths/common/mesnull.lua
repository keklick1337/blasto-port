-- Script mesnull (TAGGED) of the item COMMON in PATHS.
-- Throws away all messages of a part of a level. A floor or wall that has done its work (ACTIVE, VORTEXP, FLUSH) sets
-- it on message_received, so that further touches do nothing and do not pile up.
script("mesnull", "TAGGED", function(self, s)
    -- s[-2]: kind of the message, s[-1]: its first number, the part that was touched. Nobody reads them.
    s:reserve(2)
    repeat
        local received
        received, s[-2], s[-1] = s:receive_message()
    until received == 0
end)
