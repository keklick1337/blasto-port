-- Script DESERT1 (LEVEL) of the item COMMON in LEVELS.
-- The level DESERT1, the first part of the desert. Blasto arrives in a capsule from SP3TOSWP: until the flight is over
-- the desert is loaded but not visible. Then come the scripts of the level and those of the chicken he can ride (KFC).

-- Runs when the level is loaded.
-- s[-1]: the shared value EDOORSW, 1 when the door of the capsule was opened. s[-2]: 0 or 1, whether SP3TOSWP is
-- visible, -1 when it is not loaded.
script("DESERT1", "LEVEL", function(self, s)
    s:reserve(2)
    -- The door of the capsule is closed again for the arrival.
    local door_known
    door_known, s[-1] = self:get_shared_value_of_self("EDOORSW", 0)
    if door_known ~= 0 then
        self:set_shared_value_of_self("EDOORSW", 0, 0)
    end
    s[-2] = game.set_level_visible("SP3TOSWP") -- without a second value it only asks
    if s[-2] ~= -1 then
        self.visible = 0 -- he comes by the capsule: hide the desert until he lands
    end
    s:load_module_item("MATT", "EpodCam", 1) -- the scene of the arrival
    -- Black sky and background until the level is shown.
    repeat
        s:wait(1)
        game.sky_brightness = 0
        game.background_red = 0
        game.background_green = 0
        game.background_blue = 0
    until self.visible ~= 0
    -- A level never gets left_ground. The triggers only count as users of the items, so that they stay with the level.
    s:load_module_item("PATHS", "KFCMAIN", 1)
    self:on_event("KFCMAIN", event.left_ground)
    s:load_module_item("MATT", "DESERT1", 1)
    self:on_event("stmrock", event.left_ground)
end)
