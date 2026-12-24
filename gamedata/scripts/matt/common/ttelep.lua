-- Script TTELEP (TAGGED) of the item COMMON in MATT.
-- The teleporter of SPORT3. The script tTELEP does the work; it is there only when the level has loaded its item.
script("TTELEP", "TAGGED", function(self, s)
    if s:is_script_loaded("tTELEP") ~= 0 then
        self:spawn("tTELEP")
    end
end)
