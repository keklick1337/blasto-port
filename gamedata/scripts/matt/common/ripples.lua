-- Script ripples (OBJ) of the item COMMON in MATT.
-- Rings on the water around the player while he swims at the surface. The game starts it whenever he begins to float.
-- When he dives or leaves the water they stop, and begin again when he comes up.
script("ripples", "OBJ", function(self, s)
    -- The triggers that started it are not needed any more.
    self:remove_trigger(event.entered_water, at("ripples"))
    self:remove_trigger(event.at_water_surface, at("ripples"))
    self:on_event_while_running(part.on_dived, event.dived)
    self:on_event_while_running(part.on_dived, event.left_water)
    -- Only one at a time.
    self:stop_script("ripples")
    s:set_script_name("ripples")
    -- A new ring every 12 frames.
    while true do
        self:spawn(at("splish2"))
        s:wait(12)
    end
end)

-- He dived or left the water: no rings, but wait for the surface.
function part.on_dived(self, s)
    self:stop_script("ripples")
    -- There are no triggers of this kind for these two events; the lines find nothing.
    self:remove_trigger(event.entered_water, part.on_dived)
    self:remove_trigger(event.at_water_surface, part.on_dived)
    self:on_event_while_running(at("ripples"), event.at_water_surface)
    self:on_event_while_running(at("ripples"), event.entered_water)
    s:set_script_name("ripples")
    -- Has to stay: the two triggers above go away with the script that made them.
    while true do
        s:wait(1000)
    end
end
