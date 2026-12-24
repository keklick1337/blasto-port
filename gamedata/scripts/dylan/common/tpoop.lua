-- Script TPOOP (TAGGED) of the item COMMON in DYLAN.
-- Only takes away the messages of its surface, and that only once. Purpose unknown; no level of the disc has one.
script("TPOOP", "TAGGED", function(self, s)
    self:on_event(at("TFLAREW", "on_message_received"), event.message_received)
end)
