-- Script surface (OBJ) of the item COMMON in MATT.
-- On the player when he comes up, by way of the event at_water_surface: ends the script dive, which counts his air, and
-- gets ready for the next time he dives.
script("surface", "OBJ", function(self, s)
    -- Another one runs already.
    if self:signal_script("surface") ~= 0 then
        return
    end
    s:set_script_name("surface")
    s:wait(1)
    self:stop_script("dive")
    -- This stops the script itself; the lines below still run, up to the end.
    self:stop_script("surface")
    -- Triggers are not found by a name in quotes, so these two lines do nothing.
    self:remove_trigger(event.at_water_surface, "surface")
    self:remove_trigger(event.dived, "dive")
    self:on_event("dive", event.dived)
end)
