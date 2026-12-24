-- Script SPINPLT (TAGGED) of the item COMMON in DYLAN.
-- A marked surface of a turning object: who stands on it makes the object turn, the part says to which side.
-- SPINPL2, SPINPLT and SPINPLZ are all the same.
script("SPINPLT", "TAGGED", function(self, s)
    -- The script SPINMSG in the item SPORT takes the messages of the surface.
    s:load_module_item("", "SPORT", 1)
    self:on_event("SPINMSG", event.message_received)
end)
