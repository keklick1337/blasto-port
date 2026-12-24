-- Script ZBODY (OBJ) of the item COMMON in PATHS.
-- The boss in the swamp of SPORT3. Only a stub: the script that does the work, ZMAIN, is loaded when he is needed.
script("ZBODY", "OBJ", function(self, s)
    self.hidden = 1
    -- He does not grow in like other objects of a level.
    self:stop_script("zoomup")
    s:load_module_item("PATHS", "ZMAIN", 1)
    -- Flag 2: not frozen, burnt or turned to ashes.
    self.flags = self.flags | 2
    self:spawn("ZMAIN")
end)
