-- Script SLINKT (TAGGED) of the item COMMON in BUZZ.
-- The same as SLINKO for a part of a level: starts a loop sound at it and tries again until it plays. Used by the
-- hazards THAZJET and TSEQHAZ.

-- Arguments: s[-3] bank, s[-2] sound, s[-1] number of the loop at this object. Tries twice a second.
script("SLINKT", "TAGGED", function(self, s)
    s:reserve(3)
    s:set_script_name("slinkt")
    while true do
        self:start_attached_sound(s[-3], s[-2], s[-1])
        if self:get_attached_sound(s[-1]) ~= 0 then
            break
        end
        s:wait(15)
    end
end)
